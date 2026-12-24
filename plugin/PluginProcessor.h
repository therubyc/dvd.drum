#pragma once

#include "Moves.h"
#include "OscBridge.h"
#include "dvd/Engine.h"
#include "dvd/Factory.h"
#include "dvd/Sequencer.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

class DvdDrumProcessor : public juce::AudioProcessor
{
public:
    DvdDrumProcessor();
    ~DvdDrumProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() { return state; }

    /** For the editor (any thread): play a voice as if its note came in. */
    void queueTrigger (int voice, float velocity);
    /** Counts every hit of a voice (MIDI or UI); the editor watches it to animate. */
    /** How often each TWIST mode actually acted (FILL, SHATTER, RATCHET, GHOST, DROP, MADNESS), for the editor. */
    uint32_t twistFired (int mode) const { return fired[static_cast<size_t> (mode)].load (std::memory_order_relaxed); }
    uint32_t hitCount (int voice) const { return hits[static_cast<size_t> (voice)].load (std::memory_order_relaxed); }
    float uiLevel (int voice) const { return levels[static_cast<size_t> (voice)].load (std::memory_order_relaxed); }
    /** Switches a voice's machine: type back to 0, synth parameters to the machine's defaults. Message thread. */
    void loadMachine (int voice, int machine);
    /** HIT roll from the editor: repeats `voice` on the host grid every `div` sixteenths; voice -1 stops. */
    void setRoll (int voice, float div, float velocity) { rollDiv.store (div); rollVel.store (velocity); rollVoice.store (voice); }
    /** MOD page: per-step parameter variation of one voice. steps[param][step] -1..1, rnd[param] 0..1, rat[step] 1..4. */
    struct VoiceMod { std::array<std::array<float, 16>, 8> steps {}; std::array<float, 8> rnd {}; std::array<int, 16> rat {}; };
    void setMod (int voice, const VoiceMod& m);
    VoiceMod getMod (int voice) const;
    /** MOVES: recorded knob movements per voice. Message thread; id = a voice parameter such as "v3_syn1". */
    bool recordMove (const juce::String& id, float value, int bars);
    void stopMove() { moves.stop(); }
    void clearMove (const juce::String& id);
    void clearMoves (int voice) { moves.clear (voice, -1); }
    const Moves& getMoves() const { return moves; }
    static juce::String moveId (int target);
    /** Bit masks, voice 0 = bit 0. Muted voices ignore notes, not the pads of the editor. */
    void setMutes (int muteMask, int soloMask) { mutes.store (muteMask & 0xfff); solos.store (soloMask & 0xfff); }
    int muteMask() const { return mutes.load(); }
    int soloMask() const { return solos.load(); }
    /** Copies the audio file of one voice to another. */
    void copySample (int from, int to);
    /** SAMPLE machine: decodes an audio file (WAV/AIFF/FLAC/...) for one voice; false if it cannot be read.
        Message thread only. The file is kept and saved with the plugin state. */
    bool loadSample (int voice, const void* data, size_t size, const juce::String& name);
    juce::String sampleName (int voice) const { return sampleNames[static_cast<size_t> (juce::jlimit (0, dvd::kNumVoices - 1, voice))]; }
    /** Peak outline of a voice's sample (n points, 0..1) for the editor; empty without a sample. */
    std::vector<float> samplePeaks (int voice, int n) const;
    /** SAMPLE folders: one folder per sound role (KICK, SNARE, ...), kept in the user settings for every project.
        Each voice has a fixed role by its place in the banks. Message thread. */
    static constexpr int kNumRoles = 8;
    static const char* roleName (int role);
    static int voiceRole (int voice);
    juce::File sampleFolder (int role) const;
    void setSampleFolder (int role, const juce::File& dir);
    /** Loads an audio file into a voice and switches it to the SAMPLE machine. */
    bool loadSampleFile (int voice, const juce::File& file);
    /** RND: a random audio file from the voice's role folder; false if there is none. */
    bool loadRandomSample (int voice);
    /** Loads a kit: all voices, PATCH links and TWIST settings. */
    void loadKit (int index);

    /** SEQUENCER (any thread for the setters; the audio thread reads the steps lock-free).
        Plays while the host transport runs (or always without a host) and seq_on is set. */
    void setSeqStep (int voice, int step, int vel);
    void setSeqLength (int voice, int len);
    void setSeqSwing (float swing) { seqSwing.store (juce::jlimit (0.0f, 1.0f, swing)); }
    void setPattern (const dvd::Pattern& p);
    dvd::Pattern getPattern() const;
    /** Loads one of the styles: steps, lengths, swing and the 4-bar MORPH moves; switches the sequencer on. Message thread. */
    void loadStyle (int index, uint32_t variation = 0);
    int styleIndex() const { return seqStyle; }
    int kitIndex() const { return currentKit; } // the family kit loaded last (saved with the project)
    uint32_t styleVariation() const { return seqVariation; }
    /** The step under the playhead (absolute sixteenth modulo 64), -1 while the sequencer is stopped. */
    int seqPosition() const { return seqStep.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pullParameters();

    struct VoiceParamPointers
    {
        std::atomic<float>* machine = nullptr;
        std::atomic<float>* type = nullptr;
        std::array<std::atomic<float>*, dvd::kNumSynParams> syn {};
        std::array<std::atomic<float>*, dvd::kNumChainParams> chain {};
    };

    juce::AudioProcessorValueTreeState state;
    std::array<VoiceParamPointers, dvd::kNumVoices> pointers;
    std::atomic<float>* oscEnabled = nullptr;
    std::atomic<float>* oscPort = nullptr;
    std::array<std::atomic<float>*, 11> masterPtrs {};

    // TWIST: modes that act on every hit (0 FILL, 1 SHATTER, 2 RATCHET, 3 GHOST, 4 DROP, 5 MADNESS).
    // FILL (bar end) and SHATTER (stutter) schedule extra hits through the pending queue.
    struct Pending { int64_t time; int voice; float vel; float semis; };
    void triggerHit (int voice, float vel, int offset, bool primary, int numSamples, float semis = 0.0f);
    float twistAmount (int mode) const;
    std::array<std::atomic<float>*, 6> twOn {}, twDepth {}, twGate {}, twExtra {};
    std::array<std::atomic<float>*, dvd::kNumVoices> twVoiceOn {}, twVoiceAmt {};
    std::atomic<float>* twAlle = nullptr;
    std::atomic<float>* twMode = nullptr; // 0 off, 1..6 = FILL .. MADNESS (one mode at a time)
    static constexpr bool kSequencerEnabled = false; // the internal sequencer is parked for now (the host sequences)
    int twVoice = 0, twBar = 0; // voice and bar (0..3 of a 4-bar cycle) of the hit being processed
    std::array<Pending, 256> pending {};
    int numPending = 0;
    int64_t sampleClock = 0;
    /** Plays one hit with its share of LIFE and DNA; offset = samples into the block. Returns the voice or -1. */
    int playVoice (int voice, float velocity, float semitones, int offset);
    dvd::Life lifeVariation;
    std::atomic<float>* lifePtr = nullptr;
    std::atomic<float>* dnaPtr = nullptr;
    bool synced = false, wasPlaying = false;
    /** The SAMPLE machine's built-in sound for a voice without a file. */
    void useFactorySample (int voice);
    struct LinkPtrs { std::atomic<float>* src; std::atomic<float>* dst; std::atomic<float>* type; std::atomic<float>* amt; };
    std::array<LinkPtrs, dvd::kNumLinks> linkPtrs {};
    dvd::PatchLinks links {};
    double barStart = 0.0; // sixteenths since song start at block start
    double sampleRateHz = 48000.0, sixteenth = 6000.0;
    juce::Random rng;
    std::array<std::shared_ptr<const dvd::SampleData>, dvd::kNumVoices> samples {};
    std::array<juce::MemoryBlock, dvd::kNumVoices> sampleFiles {};
    std::array<juce::String, dvd::kNumVoices> sampleNames {};
    std::vector<std::pair<double, std::shared_ptr<const dvd::SampleData>>> retiredSamples; // kept alive a while after a swap
    std::array<VoiceMod, dvd::kNumVoices> mods {};
    std::array<bool, dvd::kNumVoices> modActive {};
    std::array<std::array<float, 8>, dvd::kNumVoices> modOffset {}; // current per-voice offsets, 0..127 units
    Moves moves;
    std::array<std::array<float, Moves::kSlots>, dvd::kNumVoices> moveOffset {};
    std::array<bool, dvd::kNumVoices> moveOn {};
    void advanceMoves (double sixteenths);
    std::atomic<int> mutes { 0 }, solos { 0 };
    bool silenced (int voice) const { const int s = solos.load (std::memory_order_relaxed), b = 1 << voice; return s != 0 ? (s & b) == 0 : (mutes.load (std::memory_order_relaxed) & b) != 0; }
    juce::SpinLock modLock;
    void applyVoice (int voice); // pushes one voice's parameters (plus MOD offsets) to the engine
    std::array<std::array<std::atomic<uint8_t>, dvd::kMaxSteps>, dvd::kNumVoices> seqVel {};
    std::array<std::atomic<int>, dvd::kNumVoices> seqLen {};
    std::atomic<float> seqSwing { 0.0f };
    std::atomic<int> seqStep { -1 };
    std::atomic<float>* seqOn = nullptr;
    int seqStyle = 0;
    int currentKit = 0;
    uint32_t seqVariation = 0;
    std::array<bool, 4> seqMorphOn {};
    std::array<std::array<std::array<float, 2>, 16>, 4> seqMorph {};
    std::atomic<int> rollVoice { -1 };
    std::atomic<float> rollDiv { 1.0f }, rollVel { 0.7f };

    std::array<std::atomic<int>, dvd::kNumVoices> uiTriggers {};  // pending velocity 1..127, 0 = none
    std::array<std::atomic<uint32_t>, dvd::kNumVoices> hits {};
    std::array<std::atomic<uint32_t>, 6> fired {};
    void fire (int mode) { fired[static_cast<size_t> (mode)].fetch_add (1, std::memory_order_relaxed); }
    std::array<std::atomic<float>, dvd::kNumVoices> levels {};

    dvd::Engine engine;
    OscBridge osc;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DvdDrumProcessor)
};
