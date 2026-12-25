#pragma once

#include "dvd/Chain.h"
#include "dvd/Life.h"
#include "dvd/Machine.h"
#include "dvd/Master.h"

namespace dvd
{
/** PATCH link types (source voice -> target voice, with an amount 0..1):
    TRIG   triggers along: a source hit also plays the target (event, host processor; amount = velocity scale)
    CHOKE  chokes: a source hit cuts the target (event, host processor)
    DUCK   ducks away: the source's envelope pulls the target's level down (amount = depth)
    LFO    wobbles the target: a parameter of the target swings in time with the source's hits - one cycle per
           hit interval, restarted by every hit (amount = depth; for now the parameter is the target's level)
    XMOD   ring-modulates the target's output with the source's machine signal (amount = depth)
    FM     frequency-modulates the target with the source's machine signal (amount = index, up to +-2 octaves)
    SYNC   hard sync: a source hit resets the target's oscillator phases, without a new envelope
    STEAL  borrows the FX chain: the source additionally runs through the target's chain (audio link; amount = send)
    ENV    moves a knob of the target with the source's envelope (host processor; amount 0.5 = none)
    RAND   every source hit throws a knob of the target to a new place (host processor; amount = how far) */
enum class LinkType { Off = 0, Trig, Choke, Duck, XMod, FM, Sync, LFO, Steal, Env, Rand, Count };
constexpr int kNumLinks = 8;
struct PatchLink
{
    int source = 0, target = 1;
    LinkType type = LinkType::Off;
    float amount = 1.0f;
    bool open = true;    // the last source hit let this cable through (EVERY, CHANCE)
    float env = -1.0f;   // 0..1 = an envelope of its own scales the amount, < 0 = none
    float shape = 1.0f;  // exponent on the source's envelope (DUCK)
};
using PatchLinks = std::array<PatchLink, kNumLinks>;

/** One drum voice: machine -> declick -> chain. */
class Voice
{
public:
    void prepare (double sampleRate, uint32_t seed);
    void setParams (const VoiceParams& params);
    const VoiceParams& params() const { return params_; }

    void trigger (float velocity, float semitones = 0.0f, const HitShape& shape = {});

    /** False once the machine has finished and the chain has rung out. */
    bool isAwake() const { return silentSamples_ < silentLimit_ || pendingDeclick_; }
    void sleep() { follower_ = 0.0f; }
    void setFm (float mul) { machine_.setFm (mul); }
    void syncPhase() { machine_.syncPhase(); }
    void setSample (const SampleData* s) { machine_.setSample (s); }
    /** Ends the voice at once (the engine fades it out first). */
    void kill() { silentSamples_ = silentLimit_; pendingDeclick_ = false; follower_ = 0.0f; }

    /** Per-sample processing in two steps, so every voice can see every machine (XMOD). */
    float machineSample();
    void chainSample (float machineOut, const float* sources, float& left, float& right);

    /** Output peak follower (0..~1), e.g. for driving visuals. */
    float level() const { return follower_; }

private:
    double sampleRate_ = 48000.0;
    VoiceParams params_;
    MachineVoice machine_;
    Chain chain_;

    // Retriggering a ringing voice jumps the waveform; this offset fades the jump out.
    bool pendingDeclick_ = false;
    float lastMachineOut_ = 0.0f, declick_ = 0.0f, declickCoef_ = 0.0f;

    // LIFE / DNA: what this hit has of its own
    void applySynth();
    HitShape shape_;
    float tiltState_ = 0.0f, tiltCoef_ = 0.3f;

    float follower_ = 0.0f, followerCoef_ = 0.0f;
    int silentSamples_ = 0, silentLimit_ = 0;
};

/** The instrument: eight voices, triggered by MIDI notes C1..G1 (36..43). */
class Engine
{
public:
    static constexpr int kBaseNote = 36;

    Engine();

    void prepare (double sampleRate);
    void setVoiceParams (int voice, const VoiceParams& params);
    const VoiceParams& voiceParams (int voice) const;

    /** Returns the triggered voice index, or -1 if the note is not mapped. */
    int noteOn (int note, float velocity, float semitones = 0.0f, const HitShape& shape = {});
    void triggerVoice (int voice, float velocity, float semitones = 0.0f, const HitShape& shape = {});
    /** CHOKE: fades the voice out in a few milliseconds. */
    void chokeVoice (int voice);
    /** SAMPLE machine: the audio for one voice; the caller keeps it alive while it may still be playing. */
    void setSample (int voice, const SampleData* s) { if (voice >= 0 && voice < kNumVoices) voices_[static_cast<size_t> (voice)].setSample (s); }
    /** The closed hat (voice 7) ends a ringing open hat (voice 8), as on a real pair. */
    void setHatCut (bool on) { hatCut_ = on; }
    static constexpr int kClosedHat = 6, kOpenHat = 7;
    void setLinks (const PatchLinks& links) { links_ = links; }

    /** Every voice on its own, before the master: L1 R1 L2 R2 ... A voice in `own` is left out of the mix. */
    struct VoiceOuts
    {
        std::array<float*, kNumVoices * 2> channels {};
        std::array<bool, kNumVoices> own {};
    };

    /** Overwrites left/right with the mix of all voices, and the voice outputs if there are any. */
    void render (float* left, float* right, int numSamples, const VoiceOuts* outs = nullptr);

    float voiceLevel (int voice) const;

    /** Linear gain on the summed output. Default -6 dB leaves headroom for eight full-scale voices. */
    void setMasterGain (float gain) { masterGain_ = gain; }

    /** Master bus (mode, POLISH, drive, glue, air, width, volume). Default: CLEAN and neutral. */
    void setMasterParams (const MasterParams& params) { if (params != masterParams_) { masterParams_ = params; master_.setParams (params); } }

private:
    std::array<Voice, kNumVoices> voices_;
    float masterGain_ = 0.5f;
    PatchLinks links_ {};
    bool hatCut_ = true;
    std::array<float, kNumVoices> duckEnv_ {}, chokeGain_ {}, prevSource_ {};
    std::array<double, kNumLinks> lfoPhase_ {}, lfoInc_ {};
    std::array<float, kNumLinks> linkGain_ {}; // open and env of every link, smoothed
    float linkSmooth_ = 0.02f;
    std::array<int64_t, kNumVoices> lastHit_ {};
    int64_t clock_ = 0;
    double sampleRate_ = 48000.0;
    std::array<bool, kNumVoices> choking_ {};
    float duckAttack_ = 0.01f, duckRelease_ = 0.0005f, chokeStep_ = 0.01f;
    Master master_;
    MasterParams masterParams_;
};

} // namespace dvd
