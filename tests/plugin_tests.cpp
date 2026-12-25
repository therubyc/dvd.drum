// Host-side smoke test for the plugin processor: MIDI in -> audio out, parameters, state.

#include "../plugin/PluginProcessor.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (! ok)
        ++failures;
}

float renderPeak (DvdDrumProcessor& p, int note, int blocks, int blockSize = 512)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    float peak = 0.0f;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0 && note >= 0)
            midi.addEvent (juce::MidiMessage::noteOn (10, note, static_cast<juce::uint8> (127)), 100);
        p.processBlock (buffer, midi);
        peak = std::max (peak, buffer.getMagnitude (0, blockSize));
    }
    return peak;
}
// --preview FILE: writes the editor's "full" message (parameters + machine table) as JSON, so the
// front panel can be opened in a browser with real data (window.__DVD_PREVIEW__).
void writePreview (DvdDrumProcessor& p, const char* path)
{
    auto* o = new juce::DynamicObject();
    juce::Array<juce::var> machines, fx, modes, list;
    for (int m = 0; m < dvd::kNumMachines; ++m)
    {
        const auto type = static_cast<dvd::MachineType> (m);
        const auto& info = dvd::machineInfo (type);
        auto* e = new juce::DynamicObject();
        juce::Array<juce::var> names, defaults, variants;
        for (int i = 0; i < dvd::kNumSynParams; ++i) { names.add (juce::String (info.paramNames[static_cast<size_t> (i)])); defaults.add (info.defaults[static_cast<size_t> (i)]); }
        for (int v = 0; v < dvd::numVariants (type); ++v) variants.add (juce::String (dvd::variantName (type, v)));
        e->setProperty ("id", info.id); e->setProperty ("name", info.name); e->setProperty ("params", names); e->setProperty ("defaults", defaults);
        e->setProperty ("variants", variants); e->setProperty ("pitch", info.pitchIndex); e->setProperty ("decay", info.decayIndex); e->setProperty ("modify", info.modifyIndex);
        machines.add (juce::var (e));
    }
    for (int i = 0; i < dvd::kNumFxTypes; ++i) fx.add (juce::String (dvd::fxTypeName (static_cast<dvd::FxType> (i))));
    for (int i = 0; i < dvd::kNumMasterModes; ++i) modes.add (juce::String (dvd::masterModeName (static_cast<dvd::MasterMode> (i))));
    for (auto* param : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            auto* e = new juce::DynamicObject();
            const auto& range = r->getNormalisableRange();
            e->setProperty ("id", r->getParameterID()); e->setProperty ("v", r->convertFrom0to1 (r->getValue()));
            e->setProperty ("min", range.start); e->setProperty ("max", range.end); e->setProperty ("def", r->convertFrom0to1 (r->getDefaultValue()));
            list.add (juce::var (e));
        }
    o->setProperty ("machines", machines); o->setProperty ("fxTypes", fx); o->setProperty ("masterModes", modes);
    o->setProperty ("params", list); o->setProperty ("voices", dvd::kNumVoices);
    {
        juce::Array<juce::var> kits;
        for (int k = 0; k < dvd::kNumKits; ++k)
            kits.add (juce::String (dvd::makeKit (k).name));
        o->setProperty ("kits", kits);
    }
    juce::File (juce::File::getCurrentWorkingDirectory().getChildFile (path)).replaceWithText (juce::JSON::toString (juce::var (o)));
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc == 3 && juce::String (argv[1]) == "--preview")
    {
        DvdDrumProcessor pp;
        writePreview (pp, argv[2]);
        return 0;
    }
    std::printf ("dvd.drum plugin tests\n");

    DvdDrumProcessor p;
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    check (p.getParameters().size() == dvd::kNumVoices * (2 + dvd::kNumSynParams + dvd::kNumChainParams) + 11 + 14 + 6 + 6 + 2 * dvd::kNumVoices + 3 + 10 * dvd::kNumLinks + 3 + dvd::kNumVoices,
           "parameter count matches 12 voices + master + twist + patch + OSC + sequencer + outputs");
    check (renderPeak (p, -1, 10) == 0.0f, "silent without MIDI");
    check (renderPeak (p, 36, 10) > 0.1f, "C1 plays voice 1");
    renderPeak (p, -1, 600); // let the long kick ring out (~6 s)
    check (renderPeak (p, 60, 10) < 1.0e-4f, "unmapped note (C3) stays silent");

    // Change a parameter, save state, change it again, restore: the saved value must return.
    auto* srr = p.getState().getParameter ("v1_srr");
    srr->setValueNotifyingHost (0.5f); // snaps to an integer step (64 of 127)
    const float savedValue = srr->getValue();
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    srr->setValueNotifyingHost (0.0f);
    p.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (savedValue > 0.4f && std::abs (srr->getValue() - savedValue) < 1.0e-6f,
           "state save/restore keeps parameter values");

    // Machine OFF must silence the voice.
    p.getState().getParameter ("v1_machine")->setValueNotifyingHost (0.0f);
    renderPeak (p, -1, 50); // let tails ring out
    check (renderPeak (p, 36, 10) == 0.0f, "machine OFF is silent");

    // Pads in the editor: a queued trigger plays the voice and counts as a hit.
    const auto hitsBefore = p.hitCount (4);
    p.queueTrigger (4, 1.0f);
    check (renderPeak (p, -1, 10) > 0.05f, "editor pad plays voice 5");
    check (p.hitCount (4) == hitsBefore + 1, "editor pad is counted as a hit");
    check (p.hitCount (5) == 0, "other voices are not counted");

    // Switching a machine from the editor loads the machine's defaults.
    p.getState().getParameter ("v2_type")->setValueNotifyingHost (1.0f);
    p.loadMachine (1, static_cast<int> (dvd::MachineType::Chip));
    const auto& chip = dvd::machineInfo (dvd::MachineType::Chip);
    check (static_cast<int> (p.getState().getRawParameterValue ("v2_machine")->load()) == static_cast<int> (dvd::MachineType::Chip)
               && p.getState().getRawParameterValue ("v2_type")->load() == 0.0f
               && std::abs (p.getState().getRawParameterValue ("v2_syn8")->load() - chip.defaults[7]) < 0.5f,
           "loadMachine sets machine, type 0 and the machine's default synth parameters");

    // TWIST: RATCHET at full depth repeats a hit; DROP takes bank D away.
    auto setP = [&p] (const char* id, float v) { auto* q = p.getState().getParameter (id); if (q == nullptr) { std::fprintf (stderr, "no param %s\n", id); std::abort(); } q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    p.loadMachine (10, static_cast<int> (dvd::MachineType::Chip));
    renderPeak (p, -1, 200);
    const auto before = p.hitCount (10);
    setP ("tw_mode", 3.0f); setP ("tw_d3", 10.0f);
    for (int k = 0; k < 8; ++k) renderPeak (p, 46, 20);
    check (p.hitCount (10) > before + 8, "RATCHET adds repeats to played hits");
    check (p.twistFired (2) > 0, "RATCHET reports that it acted (for the editor)");
    setP ("tw_mode", 0.0f);
    // SHATTER: one hit breaks into several repeats
    setP ("tw_mode", 2.0f); setP ("tw_d2", 10.0f);
    const auto beforeSh = p.hitCount (10);
    for (int k = 0; k < 8; ++k) renderPeak (p, 46, 20);
    check (p.hitCount (10) > beforeSh + 8, "SHATTER adds stutter repeats");
    setP ("tw_mode", 0.0f);
    // FILL: over several bars, hits in the last quarter get extra hits, so more than one per played hit
    setP ("tw_mode", 1.0f); setP ("tw_d1", 10.0f);
    const auto beforeFill = p.hitCount (10);
    for (int k = 0; k < 160; ++k) renderPeak (p, 46, 20);
    check (p.hitCount (10) > beforeFill + 190, "FILL adds extra hits towards the bar end");
    setP ("tw_mode", 0.0f);
    // bar gate: RATCHET only in bar 1 of 4 -> far fewer repeats than in every bar
    setP ("tw_mode", 3.0f); setP ("tw_d3", 10.0f);
    auto ratchetHits = [&] { const auto b0 = p.hitCount (10); for (int k = 0; k < 64; ++k) renderPeak (p, 46, 8); return p.hitCount (10) - b0; };
    const auto everyBar = ratchetHits();
    setP ("tw_g3", 1.0f);
    const auto firstBar = ratchetHits();
    check (firstBar < everyBar - 20, "TWIST bar gate: a mode acts only in the bars whose dot is on");
    setP ("tw_g3", 15.0f);
    // per voice: TWIST off for voice 11 -> no repeats at all
    setP ("tw_v11_on", 0.0f);
    renderPeak (p, -1, 50); // repeats of the last hit that are still on their way
    check (ratchetHits() == 64, "TWIST per voice: switched off, the voice plays only its own hits");
    setP ("tw_v11_on", 1.0f); setP ("tw_mode", 0.0f);
    // one mode at a time: the old per-mode switches do nothing, only the selected mode acts
    setP ("tw_on3", 1.0f); setP ("tw_d3", 10.0f);
    check (ratchetHits() == 64, "TWIST: with no mode selected nothing acts, even if an old switch is on");
    setP ("tw_on3", 0.0f);
    // push (RIBBON / MORPH) drives the selected mode harder
    setP ("tw_mode", 3.0f); setP ("tw_d3", 1.0f);
    const auto gentle = ratchetHits();
    setP ("tw_x3", 10.0f);
    check (ratchetHits() > gentle + 20, "TWIST push: RIBBON/MORPH drive the selected mode harder");
    setP ("tw_x3", 0.0f); setP ("tw_mode", 0.0f); setP ("tw_d3", 10.0f);
    setP ("tw_mode", 5.0f); setP ("tw_d5", 10.0f);
    renderPeak (p, -1, 300);
    const auto beforeDrop = p.hitCount (10);
    check (renderPeak (p, 46, 20) < 1.0e-4f && p.hitCount (10) == beforeDrop, "DROP silences bank D");
    setP ("tw_mode", 0.0f);

    // PATCH: TRIG (voice 1 plays voice 10), CHOKE (cuts it again), DUCK (voice 1 pulls voice 11 down)
    setP ("pt_src1", 1.0f); setP ("pt_dst1", 10.0f); setP ("pt_type1", 1.0f);
    const auto beforeTrig = p.hitCount (9);
    renderPeak (p, 36, 20);
    check (p.hitCount (9) == beforeTrig + 1, "PATCH TRIG: a hit on the source plays the target");
    setP ("pt_type1", 2.0f);
    renderPeak (p, 45, 4); // voice 10 rings
    renderPeak (p, 36, 40); // voice 1 chokes it
    check (renderPeak (p, -1, 40) < 1.0e-3f, "PATCH CHOKE: the target is cut");
    setP ("pt_type1", 0.0f);
    // DUCK: voice 1 pulls voice 11 down while it sounds
    auto duckPeak = [&] (bool duck)
    {
        setP ("pt_src2", 3.0f); setP ("pt_dst2", 11.0f); setP ("pt_type2", duck ? 3.0f : 0.0f); setP ("pt_amt2", 1.0f);
        renderPeak (p, -1, 300);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (10, 38, static_cast<juce::uint8> (127)), 0); // source, muted in the mix
        midi.addEvent (juce::MidiMessage::noteOn (10, 46, static_cast<juce::uint8> (127)), 0);
        p.processBlock (buf, midi);
        buf.clear();
        juce::MidiBuffer none; p.processBlock (buf, none); // second block: the duck has settled
        return buf.getMagnitude (0, 512);
    };
    setP ("v3_vol", 0.0f); // the source drives the duck envelope but is not heard itself
    const float plain = duckPeak (false);
    const float ducked = duckPeak (true);
    check (ducked < plain * 0.9f, "PATCH DUCK: the source pulls the target down");
    setP ("pt_type2", 0.0f);
    // HIT roll: 1/16 at 120 bpm (6000 samples) over 48000 samples = 8 hits, on the grid
    {
        const auto r0 = p.hitCount (10);
        p.setRoll (10, 1.0f, 0.7f);
        renderPeak (p, -1, 94); // 94 * 512 = 48128 samples
        p.setRoll (-1, 1.0f, 0.7f);
        const auto n = p.hitCount (10) - r0;
        check (n >= 8 && n <= 9, "HIT roll repeats on the 1/16 grid");
    }

    // MOD: a step ratchet of 4 on every step -> 4 hits per played hit; survives save/restore
    {
        DvdDrumProcessor::VoiceMod m; m.rat.fill (4);
        p.setMod (10, m);
        const auto m0 = p.hitCount (10);
        for (int k = 0; k < 8; ++k) renderPeak (p, 46, 20);
        check (p.hitCount (10) - m0 >= 30, "MOD step ratchet repeats played hits");
        juce::MemoryBlock blk; p.getStateInformation (blk);
        p.setMod (10, DvdDrumProcessor::VoiceMod {});
        p.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        check (p.getMod (10).rat[3] == 4, "MOD data is saved with the plugin state");
        p.setMod (10, DvdDrumProcessor::VoiceMod {});
    }

    // SAMPLE: a WAV in memory loads, plays and survives save/restore
    {
        juce::MemoryBlock wavOut;
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::MemoryOutputStream (wavOut, false), 44100.0, 1, 16, {}, 0));
            juce::AudioBuffer<float> b (1, 22050);
            for (int i = 0; i < 22050; ++i) b.setSample (0, i, 0.5f * std::sin (2.0f * 3.14159265f * 220.0f * static_cast<float> (i) / 44100.0f));
            w->writeFromAudioSampleBuffer (b, 0, 22050);
        }
        const bool ok = p.loadSample (6, wavOut.getData(), wavOut.getSize(), "sine.wav");
        p.loadMachine (6, static_cast<int> (dvd::MachineType::Sample));
        check (ok && renderPeak (p, 42, 10) > 0.05f, "SAMPLE: a dropped WAV loads and plays");
        juce::MemoryBlock blk; p.getStateInformation (blk);
        DvdDrumProcessor p2; p2.setPlayConfigDetails (0, 2, 48000.0, 512); p2.prepareToPlay (48000.0, 512);
        p2.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        check (p2.sampleName (6) == "sine.wav" && renderPeak (p2, 42, 10) > 0.05f, "SAMPLE: the file is saved with the project");
        p2.releaseResources();
        p.loadMachine (6, static_cast<int> (dvd::MachineType::Skin));
    }

    {
        // OUTPUTS: a voice leaves the mix for its own output, but only when the host listens to it
        DvdDrumProcessor q;
        auto layout = q.getBusesLayout();
        check (q.getBusCount (false) == 1 + dvd::kNumVoices && q.getTotalNumOutputChannels() == 2, "OUTPUTS: one mix, and one bus per voice that starts switched off");
        const auto run = [] (DvdDrumProcessor& d, int bus) {
            juce::AudioBuffer<float> buf (d.getTotalNumOutputChannels(), 700); // odd size: crosses the inner chunks
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (10, 38, static_cast<juce::uint8> (127)), 100);
            for (int c = 0; c < buf.getNumChannels(); ++c)
                juce::FloatVectorOperations::fill (buf.getWritePointer (c), 0.7f, 700); // what is left in a host's buffer
            d.processBlock (buf, midi);
            return bus < d.getBusCount (false) && d.getChannelCountOfBus (false, bus) > 0 ? d.getBusBuffer (buf, false, bus).getMagnitude (0, 700) : -1.0f;
        };
        auto* own = q.getState().getParameter ("out_3");
        own->setValueNotifyingHost (1.0f);
        q.prepareToPlay (48000.0, 700);
        check (run (q, 0) > 0.05f && q.connectedOuts() == 0, "OUTPUTS: without a listening host the voice stays in the mix");
        for (int b = 1; b < layout.outputBuses.size(); ++b)
            layout.outputBuses.getReference (b) = juce::AudioChannelSet::stereo();
        const bool allowed = q.setBusesLayout (layout);
        q.prepareToPlay (48000.0, 700);
        check (allowed && run (q, 3) > 0.05f && q.connectedOuts() == 0xfff, "OUTPUTS: the voice comes out of its own bus");
        q.prepareToPlay (48000.0, 700);
        check (run (q, 0) < 1.0e-5f, "OUTPUTS: and is gone from the mix");
        own->setValueNotifyingHost (0.0f);
        q.prepareToPlay (48000.0, 700);
        check (run (q, 3) == 0.0f, "OUTPUTS: switched back, its bus is silent");
        q.prepareToPlay (48000.0, 700);
        check (run (q, 0) > 0.05f, "OUTPUTS: and the voice is back in the mix");
    }

    {
        // EXPORT: the last whole bars of one voice, exactly on the bar lines, and a single hit
        struct Head : juce::AudioPlayHead
        {
            double ppq = 0.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo i;
                i.setBpm (120.0);
                i.setIsPlaying (true);
                i.setPpqPosition (ppq);
                i.setTimeSignature (TimeSignature { 4, 4 });
                i.setPpqPositionOfLastBarStart (4.0 * std::floor (ppq / 4.0));
                return i;
            }
        } head;
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.setPlayHead (&head);
        q.prepareToPlay (48000.0, 512);
        q.getState().getParameter ("life")->setValueNotifyingHost (0.0f);
        const int bar = 96000;
        juce::AudioBuffer<float> buf (2, 512);
        const auto play = [&] (int64_t from, int64_t to) {
            for (int64_t at = from; at < to; at += 512)
            {
                head.ppq = static_cast<double> (at) / 24000.0;
                juce::MidiBuffer midi;
                for (int k = 0; k < 512; ++k)
                    if ((at + k) % bar == 0)
                        midi.addEvent (juce::MidiMessage::noteOn (10, 38, static_cast<juce::uint8> (100)), k);
                q.processBlock (buf, midi);
            }
        };
        play (0, bar - 2048);
        check (q.barsReady() == 0 && q.exportVoice (2, 1) == juce::File(), "EXPORT: nothing to export before the first bar is over");
        q.prepareToPlay (48000.0, 512);
        play (0, 2 * static_cast<int64_t> (bar) + 5120);
        check (q.barsReady() == 2, "EXPORT: two whole bars are ready");
        const auto file = q.exportVoice (2, 2), empty = q.exportVoice (0, 1), hit = q.exportVoice (2, 0);
        const auto load = [] (const juce::File& f) {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
            juce::AudioBuffer<float> a (2, r != nullptr ? static_cast<int> (r->lengthInSamples) : 0);
            if (r != nullptr)
                r->read (&a, 0, a.getNumSamples(), 0, true, true);
            return a;
        };
        const auto a = load (file), h = load (hit), e = load (empty);
        check (a.getNumSamples() == 2 * bar, "EXPORT: two bars are exactly two bars long");
        check (a.getNumSamples() == 2 * bar && a.getMagnitude (0, 480) > 0.02f && a.getMagnitude (bar, 480) > 0.02f && a.getMagnitude (bar - 480, 480) < 0.002f, "EXPORT: the hits sit on the bar lines");
        check (e.getNumSamples() == bar && e.getMagnitude (0, bar) == 0.0f, "EXPORT: only the chosen voice is in the file");
        check (h.getNumSamples() > 2000 && h.getNumSamples() < 12 * 48000 && h.getMagnitude (0, 480) > 0.02f, "EXPORT: one hit is written with its tail");
        for (const auto& f : { file, empty, hit })
            f.deleteFile();
    }

    // KIT: the family kits load their voices; FM is FM all the way
    p.loadKit (1);
    check (p.getState().getRawParameterValue ("v1_machine")->load() == static_cast<float> (dvd::MachineType::FmDrum)
               && dvd::familyOf (dvd::MachineType::FmDrum, 0) == dvd::Family::Fm,
           "kit FM loads FM voices");
    {
        bool allOk = true;
        for (int k = 0; k < dvd::kNumKits; ++k) { p.loadKit (k); const float pk = renderPeak (p, 36, 20); allOk = allOk && std::isfinite (pk) && std::string (dvd::makeKit (k).name).size() > 0; }
        check (allOk && dvd::kNumKits >= 8, "every family kit loads and plays");
    }
    {
        // every pad of every kit is audible through the whole plugin, SMPL without any file included
        juce::String silent;
        DvdDrumProcessor q; q.setPlayConfigDetails (0, 2, 48000.0, 512); q.prepareToPlay (48000.0, 512);
        for (int k = 0; k < dvd::kNumKits; ++k)
        {
            q.loadKit (k);
            for (int v = 0; v < dvd::kNumVoices; ++v)
                if (renderPeak (q, 36 + v, 30) < 0.02f)
                    silent << " " << dvd::makeKit (k).name << "/" << dvd::roleName (v);
            renderPeak (q, -1, 200);
        }
        check (silent.isEmpty(), ("KIT: every pad of every kit sounds" + silent).toRawUTF8());
    }
    {
        // LIFE and DNA: on in a new instance, off in projects that were saved before they existed
        DvdDrumProcessor q;
        auto raw = [] (DvdDrumProcessor& d, const char* id) { return d.getState().getRawParameterValue (id)->load(); };
        const bool fresh = raw (q, "life") > 0.3f && raw (q, "dna") > 0.1f;
        auto tree = q.getState().copyState();
        for (const char* id : { "life", "dna", "hat_cut" })
            tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
        juce::MemoryBlock blk;
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), blk);
        q.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        check (fresh && raw (q, "life") == 0.0f && raw (q, "dna") == 0.0f && raw (q, "hat_cut") == 0.0f, "LIFE, DNA and the hat cut are off in older projects");
    }
    {
        p.loadKit (3);
        juce::MemoryBlock blk; p.getStateInformation (blk);
        DvdDrumProcessor r; r.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        check (p.kitIndex() == 3 && r.kitIndex() == 3, "KIT: the chosen kit is saved with the project");
    }
    p.loadKit (0);
    check (p.getState().getRawParameterValue ("pt_type1")->load() == 0.0f && p.getState().getRawParameterValue ("tw_mode")->load() < 0.5f,
           "kit ANLG clears links and TWIST");
    p.releaseResources();
    // MOVES: a recorded movement keeps playing over the knob, is saved with the project, and can be forgotten
    {
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        q.loadKit (0);
        const auto lanes = [] (const DvdDrumProcessor& d) { return d.getMoves().size(); };
        check (lanes (q) == 0, "MOVES: none at first");
        const float knob = q.getState().getRawParameterValue ("v1_syn1")->load();
        for (int i = 0; i < 100; ++i) // about one bar at 120 BPM
        {
            q.recordMove ("v1_syn1", static_cast<float> (i % 50) * 2.0f, 1);
            renderPeak (q, -1, 2);
        }
        q.stopMove();
        int lane = -1, moved = 0;
        for (int l = 0; l < Moves::kLanes; ++l)
            if (q.getMoves().target (l) >= 0)
                lane = l;
        if (lane >= 0)
            for (int c = 0; c < 128; ++c)
                moved += q.getMoves().cell (lane, c) != 0 ? 1 : 0;
        check (lanes (q) == 1 && moved > 90 && q.getState().getRawParameterValue ("v1_syn1")->load() == knob, "MOVES: the movement is recorded and the knob stays where it was");
        juce::MemoryBlock blk;
        q.getStateInformation (blk);
        DvdDrumProcessor r;
        r.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        int lane2 = -1, same = 0;
        for (int l = 0; l < Moves::kLanes; ++l)
            if (r.getMoves().target (l) >= 0)
                lane2 = l;
        if (lane >= 0 && lane2 >= 0)
            for (int c = 0; c < 128; ++c)
                same += r.getMoves().cell (lane2, c) == q.getMoves().cell (lane, c) ? 1 : 0;
        check (lanes (r) == 1 && same == 128, "MOVES: saved with the project");
        q.clearMove ("v1_syn1");
        check (lanes (q) == 0, "MOVES: X clears it");
    }
    // LFOS: turn a knob without moving it, repeat with the song, are saved, and go away with the machine
    {
        auto fresh = [] (DvdDrumProcessor& d) { d.setPlayConfigDetails (0, 2, 48000.0, 512); d.prepareToPlay (48000.0, 512); d.loadKit (0); };
        DvdDrumProcessor q;
        fresh (q);
        const float knob = q.getState().getRawParameterValue ("v1_syn1")->load();
        auto walk = [] (DvdDrumProcessor& d, int blocks) { std::vector<float> o; for (int i = 0; i < blocks; ++i) { renderPeak (d, -1, 1); o.push_back (d.getLfos().offset (0)); } return o; };
        check (q.setLfo ("v1_syn1", Lfos::SampleHold, 100.0f, 6) && q.getLfos().size() == 1, "LFO: one more knob moves");
        const auto a = walk (q, 200);
        int steps = 0;
        float peak = 0.0f;
        for (size_t i = 1; i < a.size(); ++i) { steps += a[i] != a[i - 1] ? 1 : 0; peak = std::max (peak, std::abs (a[i])); }
        check (steps >= 15 && steps <= 18 && peak > 20.0f && peak <= 50.0f, "LFO: S+H jumps once per sixteenth and stays inside its depth");
        check (q.getState().getRawParameterValue ("v1_syn1")->load() == knob, "LFO: the knob itself stays");
        DvdDrumProcessor r;
        fresh (r);
        juce::MemoryBlock blk;
        q.getStateInformation (blk);
        r.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        check (r.getLfos().size() == 1 && walk (r, 200) == a, "LFO: saved with the project, and the same song sounds the same");
        q.setLfo ("v1_syn1", Lfos::EnvFirst + 3, 127.0f, 6);
        renderPeak (q, -1, 200);
        const float still = q.getLfos().offset (0);
        renderPeak (q, 39, 3);
        check (std::abs (still) < 0.5f && q.getLfos().offset (0) > 2.0f, "LFO: ENV follows the loudness of another pad");
        q.setLfo ("master_cut", Lfos::Sine, -127.0f, 4);
        q.recordMove ("tw_alle", 1.5f, 1);
        q.stopMove();
        check (q.getLfos().size() == 2 && q.getMoves().size() == 1, "MOVES and LFO: also on the knobs of the whole kit");
        q.recordMove ("v1_syn1", 80.0f, 1);
        q.stopMove();
        q.clearMoves (0);
        check (q.getLfos().size() == 1 && q.getMoves().size() == 1, "MOTION: clearing a pad takes its moves and LFOs");
        check (q.restoreMove() && q.getLfos().size() == 2 && q.getMoves().size() == 2 && ! q.restoreMove(), "MOTION: undo brings them back");
        q.loadMachine (0, static_cast<int> (dvd::MachineType::Chip));
        check (q.getLfos().size() == 1 && q.getMoves().size() == 1, "LFO: another machine starts without them");
    }
    // PATCH rules: EVERY, CHANCE, DELAY, LENGTH, and cables that turn a knob
    {
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        q.loadKit (0);
        auto set = [&q] (const char* id, float v) { auto* x = q.getState().getParameter (id); x->setValueNotifyingHost (x->convertTo0to1 (v)); };
        set ("life", 0.0f); set ("dna", 0.0f);
        set ("pt_src1", 1.0f); set ("pt_dst1", 10.0f); set ("pt_type1", 1.0f); set ("pt_amt1", 1.0f);
        auto twelve = [&q] { const auto n = q.hitCount (9); for (int i = 0; i < 12; ++i) renderPeak (q, 36, 12); return static_cast<int> (q.hitCount (9) - n); };
        const int all = twelve();
        set ("pt_every1", 3.0f);
        const int third = twelve();
        check (all == 12 && third == 4 && q.linkHits (0) == 24, "PATCH EVERY: only every third hit passes");
        set ("pt_every1", 1.0f); set ("pt_chance1", 0.0f);
        const int never = twelve();
        set ("pt_chance1", 0.5f);
        int some = 0;
        for (int i = 0; i < 8; ++i) some += twelve();
        check (never == 0 && some > 20 && some < 76, "PATCH CHANCE: some of the hits pass");
        set ("pt_chance1", 1.0f); set ("pt_delay1", 4.0f); // two sixteenths = 12000 samples = 23.4 blocks
        auto n0 = q.hitCount (9);
        renderPeak (q, 36, 22);
        const bool waits = q.hitCount (9) == n0;
        renderPeak (q, -1, 3);
        check (waits && q.hitCount (9) == n0 + 1, "PATCH DELAY: the target follows two sixteenths later");
        set ("pt_delay1", 0.0f);
        q.queueTrigger (0, 1.0f);
        n0 = q.hitCount (9);
        renderPeak (q, -1, 1);
        check (q.hitCount (9) == n0 + 1, "PATCH: cables also work when a pad is clicked");
        // LENGTH: a long cymbal is cut after a 16th
        q.setMutes (0, 0);
        set ("v1_vol", 0.0f);
        renderPeak (q, -1, 500);
        renderPeak (q, 36, 20);
        const float rings = renderPeak (q, -1, 4);
        renderPeak (q, -1, 500);
        set ("pt_len1", 2.0f / 7.0f);
        renderPeak (q, 36, 20);
        const float cut = renderPeak (q, -1, 4);
        check (rings > 0.002f && cut < rings * 0.05f, "PATCH LENGTH: the target ends after its length");
        // RAND and ENV on a knob: the target sounds different although its own knob stays
        auto body = [&q] (int note) { juce::AudioBuffer<float> b (2, 512); double e = 0.0; for (int i = 0; i < 40; ++i) { juce::MidiBuffer m; if (i == 0) { m.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (127)), 0); m.addEvent (juce::MidiMessage::noteOn (1, note, static_cast<juce::uint8> (127)), 0); } b.clear(); q.processBlock (b, m); e += b.getRMSLevel (0, 0, 512); } renderPeak (q, -1, 300); return e; };
        set ("pt_dst1", 7.0f); set ("pt_len1", 0.0f); set ("pt_type1", 0.0f);
        const double plain1 = body (42), plain2 = body (42);
        set ("pt_type1", 10.0f); set ("pt_knob1", 0.0f);
        double lo = 1.0e9, hi = 0.0;
        for (int i = 0; i < 8; ++i) { const double e = body (42); lo = std::min (lo, e); hi = std::max (hi, e); }
        check (std::abs (plain1 - plain2) < plain1 * 0.05 && hi > lo * 1.2, "PATCH RAND: every source hit throws the knob somewhere else");
        set ("pt_type1", 9.0f); set ("pt_amt1", 0.0f); set ("pt_len1", 0.6f);
        const double pulled = body (42);
        set ("pt_amt1", 0.5f);
        const double none = body (42);
        check (pulled < plain1 * 0.7 && std::abs (none - plain1) < plain1 * 0.1, "PATCH ENV: pulls the knob down, and does nothing in the middle");
        q.loadKit (0);
        check (q.getState().getRawParameterValue ("pt_len1")->load() == 0.0f && q.getState().getRawParameterValue ("pt_curve1")->load() == 0.5f, "PATCH: a kit starts with plain cables");
    }
    // MUTE and SOLO silence the notes from the host
    {
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        q.loadKit (0);
        q.getState().getParameter ("master_mode")->setValueNotifyingHost (0.0f);
        q.setMutes (1, 0);
        const float muted = renderPeak (q, 36, 10);
        q.setMutes (0, 2);
        const float other = renderPeak (q, 36, 10);
        q.setMutes (0, 0);
        const float open = renderPeak (q, 36, 10);
        check (muted < 0.001f && other < 0.001f && open > 0.05f, "MUTE and SOLO: only the pads that may play do");
    }
    // SEQUENCER: plays the steps on its own clock (no host here), loops each voice over its length, saves with the project
    {
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        dvd::Pattern pat;
        pat.vel[0][0] = 127; pat.vel[0][4] = 100; pat.len[0] = 8;
        pat.vel[2][3] = 90; pat.len[2] = 16;
        q.setPattern (pat);
        check (renderPeak (q, -1, 20) == 0.0f && q.seqPosition() == -1, "SEQ: silent while seq_on is off");
        q.getState().getParameter ("seq_on")->setValueNotifyingHost (1.0f);
        const auto k0 = q.hitCount (0);
        renderPeak (q, -1, 188);
        check (q.hitCount (0) == k0, "SEQ: the internal sequencer is parked, the host sequences");
        q.setSeqStep (5, 9, 64);
        juce::MemoryBlock blk; q.getStateInformation (blk);
        DvdDrumProcessor r;
        r.setStateInformation (blk.getData(), static_cast<int> (blk.getSize()));
        const auto back = r.getPattern();
        check (back.vel[5][9] == 64 && back.len[0] == 8 && back.vel[0][4] == 100, "SEQ: steps and lengths are saved with the project");
        r.loadStyle (6);
        check (r.getPattern().len[0] == 3 && r.styleIndex() == 6, "SEQ: a style still loads into the parked pattern");
    }

    // SAMPLE folders: RND picks a file from the voice's role folder and turns the voice into a SAMPLE voice
    {
        DvdDrumProcessor q;
        q.setPlayConfigDetails (0, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dvd-drum-test-kicks");
        dir.createDirectory();
        juce::AudioBuffer<float> wavBuf (1, 4410);
        for (int i = 0; i < 4410; ++i) wavBuf.setSample (0, i, 0.5f * std::sin (0.05f * static_cast<float> (i)));
        {
            juce::WavAudioFormat wav;
            const auto f = dir.getChildFile ("kick_01.wav");
            f.deleteFile();
            if (auto out = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (out.release(), 44100.0, 1, 16, {}, 0)))
                    w->writeFromAudioSampleBuffer (wavBuf, 0, 4410);
        }
        const auto before = q.sampleFolder (0);
        q.setSampleFolder (0, dir);
        check (q.loadRandomSample (0) && q.sampleName (0) == "kick_01.wav", "SAMPLE RND: a file from the KICK folder loads into voice 1");
        check (DvdDrumProcessor::voiceRole (2) == 1 && ! q.loadRandomSample (2) == ! q.sampleFolder (1).isDirectory(), "SAMPLE RND: each voice uses its own role folder");
        q.setSampleFolder (0, before);
        dir.deleteRecursively();
    }

    std::printf (failures == 0 ? "all tests passed\n" : "%d test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
