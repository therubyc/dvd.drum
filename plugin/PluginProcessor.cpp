#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String voicePrefix (int voice) { return "v" + juce::String (voice + 1) + "_"; }
juce::String machineId (int voice) { return voicePrefix (voice) + "machine"; }
juce::String typeId (int voice) { return voicePrefix (voice) + "type"; }
juce::String synId (int voice, int index) { return voicePrefix (voice) + "syn" + juce::String (index + 1); }
juce::String chainId (int voice, int index)
{
    return voicePrefix (voice) + dvd::chainParamInfo (static_cast<dvd::ChainParam> (index)).id;
}

const juce::String kOscEnabledId = "osc_enabled";
const std::array<const char*, 11> kMasterIds { "master_mode", "master_polish", "master_drive", "master_glue", "master_air", "master_width", "master_volume", "master_cut", "master_res", "circuit_os", "master_space" };
const juce::String kOscPortId = "osc_port";
} // namespace

DvdDrumProcessor::DvdDrumProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "DVDMachine", createLayout())
{
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        auto& p = pointers[static_cast<size_t> (v)];
        p.machine = state.getRawParameterValue (machineId (v));
        p.type = state.getRawParameterValue (typeId (v));
        for (int i = 0; i < dvd::kNumSynParams; ++i)
            p.syn[static_cast<size_t> (i)] = state.getRawParameterValue (synId (v, i));
        for (int i = 0; i < dvd::kNumChainParams; ++i)
            p.chain[static_cast<size_t> (i)] = state.getRawParameterValue (chainId (v, i));
    }
    for (size_t i = 0; i < kMasterIds.size(); ++i)
        masterPtrs[i] = state.getRawParameterValue (kMasterIds[i]);
    oscEnabled = state.getRawParameterValue (kOscEnabledId);
    seqOn = state.getRawParameterValue ("seq_on");
    twMode = state.getRawParameterValue ("tw_mode");
    setPattern (dvd::makeStyle (0)); // a pattern is ready; the sequencer stays off until seq_on
    for (int k = 0; k < 6; ++k)
    {
        twOn[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_on" + juce::String (k + 1));
        twDepth[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_d" + juce::String (k + 1));
        twGate[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_g" + juce::String (k + 1));
        twExtra[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_x" + juce::String (k + 1));
    }
    twAlle = state.getRawParameterValue ("tw_alle");
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        twVoiceOn[static_cast<size_t> (v)] = state.getRawParameterValue ("tw_v" + juce::String (v + 1) + "_on");
        twVoiceAmt[static_cast<size_t> (v)] = state.getRawParameterValue ("tw_v" + juce::String (v + 1) + "_amt");
    }
    for (int k = 0; k < dvd::kNumLinks; ++k)
    {
        const auto n = juce::String (k + 1);
        linkPtrs[static_cast<size_t> (k)] = { state.getRawParameterValue ("pt_src" + n), state.getRawParameterValue ("pt_dst" + n),
                                              state.getRawParameterValue ("pt_type" + n), state.getRawParameterValue ("pt_amt" + n) };
    }
    oscPort = state.getRawParameterValue (kOscPortId);
    lifePtr = state.getRawParameterValue ("life");
    dnaPtr = state.getRawParameterValue ("dna");
    for (int v = 0; v < dvd::kNumVoices; ++v)
        useFactorySample (v);
}

juce::AudioProcessorValueTreeState::ParameterLayout DvdDrumProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto kit = dvd::defaultKit();

    juce::StringArray machineNames;
    for (int m = 0; m < dvd::kNumMachines; ++m)
        machineNames.add (dvd::machineInfo (static_cast<dvd::MachineType> (m)).name);

    const auto range = juce::NormalisableRange<float> (0.0f, 127.0f, 1.0f);

    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const auto& defaults = kit[static_cast<size_t> (v)];
        const auto& info = dvd::machineInfo (defaults.machine);
        const juce::String name = "V" + juce::String (v + 1) + " ";

        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "voice" + juce::String (v + 1), "Voice " + juce::String (v + 1), "|");

        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { machineId (v), 1 }, name + "Machine", machineNames, static_cast<int> (defaults.machine)));
        group->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { typeId (v), 1 }, name + "Type", 0, dvd::kMaxVariants - 1, defaults.variant));

        for (int i = 0; i < dvd::kNumSynParams; ++i)
        {
            // Synth parameter meaning depends on the machine;
            // the label shows what it means for this voice's default machine.
            juce::String label = name + "Syn " + juce::String (i + 1);
            if (*info.paramNames[static_cast<size_t> (i)] != '\0')
                label << " (" << info.paramNames[static_cast<size_t> (i)] << ")";
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { synId (v, i), 1 }, label, range, defaults.syn[static_cast<size_t> (i)]));
        }

        for (int i = 0; i < dvd::kNumChainParams; ++i)
        {
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { chainId (v, i), 1 },
                name + dvd::chainParamInfo (static_cast<dvd::ChainParam> (i)).name, range,
                defaults.chain[static_cast<size_t> (i)]));
        }

        layout.add (std::move (group));
    }

    {
        auto master = std::make_unique<juce::AudioProcessorParameterGroup> ("master", "Master", "|");
        juce::StringArray modes;
        for (int m = 0; m < dvd::kNumMasterModes; ++m)
            modes.add (dvd::masterModeName (static_cast<dvd::MasterMode> (m)));
        const auto unit = juce::NormalisableRange<float> (0.0f, 1.0f);
        master->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kMasterIds[0], 1 }, "Master Mode", modes, static_cast<int> (dvd::MasterMode::Console)));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[1], 1 }, "Polish", unit, 0.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[2], 1 }, "Master Drive", unit, 0.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[3], 1 }, "Glue", unit, 0.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[4], 1 }, "Air", unit, 0.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[5], 1 }, "Width", unit, 0.5f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[6], 1 }, "Master Volume", juce::NormalisableRange<float> (0.0f, 2.0f), 1.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[7], 1 }, "Bus Filter Cutoff", unit, 1.0f));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[8], 1 }, "Bus Filter Resonance", unit, 0.0f));
        master->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kMasterIds[9], 1 }, "Circuit Oversampling", juce::StringArray { "2x", "4x" }, 0));
        master->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMasterIds[10], 1 }, "Space Amount", unit, 0.5f));
        layout.add (std::move (master));
    }

    {
        auto twist = std::make_unique<juce::AudioProcessorParameterGroup> ("twist", "Twist", "|");
        const char* names[] = { "Fill", "Shatter", "Ratchet", "Ghost", "Drop", "Madness" };
        const int depths[] = { 4, 5, 3, 4, 3, 2 };
        for (int k = 0; k < 6; ++k)
        {
            twist->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "tw_on" + juce::String (k + 1), 1 }, juce::String ("Twist ") + names[k], false));
            twist->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "tw_d" + juce::String (k + 1), 1 }, juce::String ("Twist ") + names[k] + " Depth", 1, 10, depths[k]));
        }
        for (int k = 0; k < 6; ++k) // bar gate: bit b = the mode may act in bar b of a 4-bar cycle
            twist->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "tw_g" + juce::String (k + 1), 1 }, juce::String ("Twist ") + names[k] + " Bars", 0, 15, 15));
        twist->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tw_alle", 1 }, "Twist All", juce::NormalisableRange<float> (0.0f, 2.0f), 1.0f));
        // one TWIST mode at a time: the mode picks what acts, the tw_on switches of older projects are ignored
        twist->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tw_mode", 1 }, "Twist Mode",
                                                                        juce::StringArray { "Off", "Fill", "Shatter", "Ratchet", "Ghost", "Drop", "Madness" }, 0));
        for (int k = 0; k < 6; ++k) // extra depth from the performance controls (RIBBON, MORPH corners), 0..10
            twist->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tw_x" + juce::String (k + 1), 1 }, juce::String ("Twist ") + names[k] + " Push", juce::NormalisableRange<float> (0.0f, 10.0f), 0.0f));
        for (int v = 1; v <= dvd::kNumVoices; ++v)
        {
            twist->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "tw_v" + juce::String (v) + "_on", 1 }, "Twist Voice " + juce::String (v), true));
            twist->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tw_v" + juce::String (v) + "_amt", 1 }, "Twist Voice " + juce::String (v) + " Amount", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
        }
        layout.add (std::move (twist));
    }

    {
        auto patch = std::make_unique<juce::AudioProcessorParameterGroup> ("patch", "Patch", "|");
        for (int k = 1; k <= dvd::kNumLinks; ++k)
        {
            const auto n = juce::String (k);
            patch->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "pt_src" + n, 1 }, "Patch " + n + " Source", 1, dvd::kNumVoices, 1));
            patch->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "pt_dst" + n, 1 }, "Patch " + n + " Target", 1, dvd::kNumVoices, 2));
            patch->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "pt_type" + n, 1 }, "Patch " + n + " Type",
                juce::StringArray { "Off", "Trig", "Choke", "Duck", "XMod", "FM", "Sync", "LFO", "Steal" }, 0));
            patch->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pt_amt" + n, 1 }, "Patch " + n + " Amount", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
        }
        layout.add (std::move (patch));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kOscEnabledId, 1 }, "OSC Out", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "seq_on", 1 }, "Sequencer", false));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { kOscPortId, 1 }, "OSC Port", 1024, 65535, 7000));
    // variation from hit to hit: LIFE = the player, DNA = the machine
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "life", 1 }, "Life", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dna", 1 }, "DNA", juce::NormalisableRange<float> (0.0f, 1.0f), 0.2f));

    return layout;
}

void DvdDrumProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    numPending = 0;
    pullParameters();
    engine.prepare (sampleRate);
    lifeVariation.prepare (sampleRate);
    wasPlaying = false;
}

bool DvdDrumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DvdDrumProcessor::applyVoice (int v)
{
    const auto& p = pointers[static_cast<size_t> (v)];
    dvd::VoiceParams params;
    params.machine = static_cast<dvd::MachineType> (
        juce::jlimit (0, dvd::kNumMachines - 1, static_cast<int> (p.machine->load())));
    params.variant = juce::jlimit (0, dvd::numVariants (params.machine) - 1, static_cast<int> (p.type->load()));
    for (int i = 0; i < dvd::kNumSynParams; ++i)
        params.syn[static_cast<size_t> (i)] = juce::jlimit (0.0f, 127.0f, p.syn[static_cast<size_t> (i)]->load() + modOffset[static_cast<size_t> (v)][static_cast<size_t> (i)] + moveOffset[static_cast<size_t> (v)][static_cast<size_t> (i)]);
    for (int i = 0; i < dvd::kNumChainParams; ++i)
    {
        const float off = moveOffset[static_cast<size_t> (v)][static_cast<size_t> (dvd::kNumSynParams + i)], x = p.chain[static_cast<size_t> (i)]->load();
        params.chain[static_cast<size_t> (i)] = juce::exactlyEqual (off, 0.0f) ? x : juce::jlimit (0.0f, 127.0f, x + off);
    }
    engine.setVoiceParams (v, params);
}

void DvdDrumProcessor::pullParameters()
{
    for (int v = 0; v < dvd::kNumVoices; ++v)
        applyVoice (v);

    for (int k = 0; k < dvd::kNumLinks; ++k)
    {
        const auto& lp = linkPtrs[static_cast<size_t> (k)];
        auto& l = links[static_cast<size_t> (k)];
        l.source = juce::jlimit (1, dvd::kNumVoices, static_cast<int> (lp.src->load())) - 1;
        l.target = juce::jlimit (1, dvd::kNumVoices, static_cast<int> (lp.dst->load())) - 1;
        l.type = static_cast<dvd::LinkType> (juce::jlimit (0, static_cast<int> (dvd::LinkType::Count) - 1, static_cast<int> (lp.type->load())));
        l.amount = lp.amt->load();
    }
    engine.setLinks (links);

    dvd::MasterParams mp;
    mp.mode = static_cast<dvd::MasterMode> (juce::jlimit (0, dvd::kNumMasterModes - 1, static_cast<int> (masterPtrs[0]->load())));
    mp.polish = masterPtrs[1]->load();
    mp.drive = masterPtrs[2]->load();
    mp.glue = masterPtrs[3]->load();
    mp.air = masterPtrs[4]->load();
    mp.width = masterPtrs[5]->load();
    mp.volume = masterPtrs[6]->load();
    mp.cutoff = masterPtrs[7]->load();
    mp.resonance = masterPtrs[8]->load();
    mp.space = masterPtrs[10]->load();
    // 2x or 4x live; always 4x when the host renders offline
    mp.oversampling = (masterPtrs[9]->load() > 0.5f || isNonRealtime()) ? 4 : 2;
    engine.setMasterParams (mp);

    lifeVariation.set (lifePtr->load(), dnaPtr->load());

    osc.setEnabled (oscEnabled->load() > 0.5f);
    osc.setPort (static_cast<int> (oscPort->load()));
}

void DvdDrumProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullParameters();

    const int numSamples = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (buffer.getNumChannels() > 1 ? 1 : 0);

    // pads in the editor: played at the start of the block
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const int vel = uiTriggers[static_cast<size_t> (v)].exchange (0, std::memory_order_acq_rel);
        if (vel > 0)
        {
            playVoice (v, static_cast<float> (vel) / 127.0f, 0.0f, 0);
            hits[static_cast<size_t> (v)].fetch_add (1, std::memory_order_relaxed);
            osc.pushTrigger (v, static_cast<float> (vel) / 127.0f);
        }
    }

    double bpm = 120.0;
    bool hostPlaying = true; // without a host transport (standalone) the sequencer runs on its own clock
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = juce::jlimit (30.0, 300.0, *b);
            hostPlaying = pos->getIsPlaying();
        }
    sixteenth = sampleRateHz * 60.0 / bpm / 4.0;
    // bar position in sixteenths at block start (4/4): from the host if it knows, else from our own clock
    barStart = static_cast<double> (sampleClock) / sixteenth;
    bool hostHasPosition = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto q = pos->getPpqPosition())
            {
                barStart = *q * 4.0;
                hostHasPosition = true;
            }

    synced = hostPlaying && hostHasPosition;
    if (synced && ! wasPlaying)
        lifeVariation.reset(); // every start of the song begins with a rested machine
    wasPlaying = synced;

    struct Ev { int pos; int voice; float vel; bool primary; float semis; };
    std::array<Ev, 512> evs {};
    int numEvs = 0;
    for (int i = 0; i < numPending;) // scheduled hits that fall into this block
    {
        if (pending[static_cast<size_t> (i)].time < sampleClock + numSamples)
        {
            const auto& pe = pending[static_cast<size_t> (i)];
            if (numEvs < static_cast<int> (evs.size()))
                evs[static_cast<size_t> (numEvs++)] = { static_cast<int> (std::max<int64_t> (0, pe.time - sampleClock)), pe.voice, pe.vel, false, pe.semis };
            pending[static_cast<size_t> (i)] = pending[static_cast<size_t> (--numPending)];
        }
        else
            ++i;
    }
    // HIT roll: hits on the host grid (multiples of `div` sixteenths since song start)
    if (const int rv = rollVoice.load(); rv >= 0 && rv < dvd::kNumVoices)
    {
        const double grid = juce::jmax (0.25, static_cast<double> (rollDiv.load())); // in sixteenths
        double k = std::ceil (barStart / grid - 1.0e-9);
        for (double at = k * grid; numEvs < static_cast<int> (evs.size()); at += grid)
        {
            const int pos = static_cast<int> ((at - barStart) * sixteenth);
            if (pos >= numSamples)
                break;
            evs[static_cast<size_t> (numEvs++)] = { juce::jmax (0, pos), rv, rollVel.load(), false, 0.0f };
        }
    }
    // SEQUENCER: every sixteenth in this block, the off-beats pushed late by the swing
    if (kSequencerEnabled && seqOn != nullptr && seqOn->load() > 0.5f && hostPlaying)
    {
        const double end = barStart + static_cast<double> (numSamples) / sixteenth, sw = 0.5 * static_cast<double> (seqSwing.load());
        for (auto k = static_cast<int64_t> (std::floor (barStart)) - 1; k <= static_cast<int64_t> (std::ceil (end)); ++k)
        {
            const double at = static_cast<double> (k) + (((k % 2) + 2) % 2 == 1 ? sw : 0.0);
            if (at < barStart || at >= end)
                continue;
            const int pos = juce::jlimit (0, numSamples - 1, static_cast<int> ((at - barStart) * sixteenth));
            for (int v = 0; v < dvd::kNumVoices && numEvs < static_cast<int> (evs.size()); ++v)
            {
                const int n = juce::jlimit (1, dvd::kMaxSteps, seqLen[static_cast<size_t> (v)].load (std::memory_order_relaxed));
                const auto vel = seqVel[static_cast<size_t> (v)][static_cast<size_t> (((k % n) + n) % n)].load (std::memory_order_relaxed);
                if (vel > 0)
                    evs[static_cast<size_t> (numEvs++)] = { pos, v, static_cast<float> (vel) / 127.0f, true, 0.0f };
            }
        }
        const auto now = static_cast<int64_t> (std::floor (barStart));
        seqStep.store (static_cast<int> (((now % dvd::kMaxSteps) + dvd::kMaxSteps) % dvd::kMaxSteps), std::memory_order_relaxed);
    }
    else
    {
        // parked: only the host's position goes to the panel, so recorded MORPH moves stay on the bar
        const auto now = static_cast<int64_t> (std::floor (barStart));
        seqStep.store (hostPlaying && hostHasPosition ? static_cast<int> (((now % dvd::kMaxSteps) + dvd::kMaxSteps) % dvd::kMaxSteps) : -1, std::memory_order_relaxed);
    }
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        const int voice = message.getNoteNumber() - 36;
        if (! message.isNoteOn() || voice < 0 || voice >= dvd::kNumVoices || numEvs >= static_cast<int> (evs.size()))
            continue;
        evs[static_cast<size_t> (numEvs++)] = { juce::jlimit (0, numSamples, metadata.samplePosition), voice, message.getFloatVelocity(), true, 0.0f };
    }
    std::stable_sort (evs.begin(), evs.begin() + numEvs, [] (const Ev& x, const Ev& y) { return x.pos < y.pos; });

    // MOVES follow the song, or our own clock while the host stands still; they are updated every 128 samples
    const double moveStart = synced || ! hostHasPosition ? barStart : static_cast<double> (sampleClock) / sixteenth;
    auto renderTo = [&] (int from, int to)
    {
        while (from < to)
        {
            const int n = moves.size() > 0 ? juce::jmin (to - from, 128 - from % 128) : to - from;
            if (moves.size() > 0 && from % 128 == 0)
                advanceMoves (moveStart + static_cast<double> (from) / sixteenth);
            engine.render (left + from, right + from, n);
            from += n;
        }
    };
    advanceMoves (moveStart);

    int position = 0;
    for (int e = 0; e < numEvs; ++e)
    {
        const auto& ev = evs[static_cast<size_t> (e)];
        if (ev.pos > position)
        {
            renderTo (position, ev.pos);
            position = ev.pos;
        }
        triggerHit (ev.voice, ev.vel, ev.pos, ev.primary, numSamples, ev.semis);
    }

    renderTo (position, numSamples);
    sampleClock += numSamples;

    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const float level = engine.voiceLevel (v);
        osc.setLevel (v, level);
        levels[static_cast<size_t> (v)].store (level, std::memory_order_relaxed);
    }
}

float DvdDrumProcessor::twistAmount (int mode) const
{
    const auto k = static_cast<size_t> (mode);
    const auto v = static_cast<size_t> (twVoice);
    const bool on = twMode != nullptr && static_cast<int> (twMode->load()) == mode + 1;
    const float extra = on ? twExtra[k]->load() : 0.0f;
    if ((! on && extra <= 0.0f) || twVoiceOn[v]->load() < 0.5f || ((static_cast<int> (twGate[k]->load()) >> twBar) & 1) == 0)
        return 0.0f;
    const float depth = (on ? twDepth[k]->load() * twAlle->load() : 0.0f) + extra;
    return juce::jlimit (0.0f, 1.0f, depth / 10.0f * twVoiceAmt[v]->load());
}

void DvdDrumProcessor::triggerHit (int voice, float vel, int offset, bool primary, int numSamples, float semis)
{
    juce::ignoreUnused (numSamples);
    const int bank = voice / dvd::kBankSize;
    twVoice = juce::jlimit (0, dvd::kNumVoices - 1, voice);
    twBar = static_cast<int> (std::floor ((barStart + static_cast<double> (offset) / sixteenth) / 16.0)) & 3;
    if (primary)
    {
        // DROP: takes banks away from the top (D first), bank A always stays
        const float drop = twistAmount (4);
        if (drop > 0.0f && bank > 0 && bank >= 4 - juce::roundToInt (drop * 3.0f))
        {
            fire (4);
            return;
        }
        // MADNESS: now and then the hit lands on another voice of the same bank, with a random velocity
        const float mad = twistAmount (5);
        if (mad > 0.0f && rng.nextFloat() < mad * 0.6f)
        {
            voice = bank * dvd::kBankSize + rng.nextInt (dvd::kBankSize);
            vel = 0.4f + 0.6f * rng.nextFloat();
            fire (5);
        }
    }

    if (silenced (voice))
        return;

    // MOD: on a played hit the voice takes the values of the current step (plus its random spread)
    int modRepeats = 0;
    if (primary && voice >= 0 && voice < dvd::kNumVoices && modActive[static_cast<size_t> (voice)])
    {
        const juce::SpinLock::ScopedTryLockType lock (modLock);
        if (lock.isLocked())
        {
            const auto& m = mods[static_cast<size_t> (voice)];
            const int step = static_cast<int> (std::floor (barStart + static_cast<double> (offset) / sixteenth)) & 15;
            for (size_t k = 0; k < 8; ++k)
                modOffset[static_cast<size_t> (voice)][k] = (m.steps[k][static_cast<size_t> (step)] * 0.4f + (rng.nextFloat() - 0.5f) * m.rnd[k] * 0.8f) * 127.0f;
            modRepeats = juce::jlimit (1, 4, m.rat[static_cast<size_t> (step)]) - 1;
            applyVoice (voice);
        }
    }
    const int played = playVoice (voice, vel, semis, offset);
    if (played < 0)
        return;
    osc.pushTrigger (played, vel);
    hits[static_cast<size_t> (played)].fetch_add (1, std::memory_order_relaxed);

    if (! primary)
        return;
    auto schedule = [this] (int64_t time, int v, float velocity, float st = 0.0f)
    {
        if (numPending < static_cast<int> (pending.size()))
            pending[static_cast<size_t> (numPending++)] = { time, v, velocity, st };
    };
    const int64_t now = sampleClock + offset;
    for (int r = 1; r <= modRepeats; ++r) // MOD step ratchet
        schedule (now + static_cast<int64_t> (sixteenth * r / (modRepeats + 1)), played, vel * std::pow (0.85f, static_cast<float> (r)));
    // PATCH event links: TRIG plays the target, CHOKE cuts it. Only from played hits, so links never loop.
    for (const auto& k : links)
    {
        if (k.source != played || k.source == k.target || k.amount <= 0.0f || (k.type == dvd::LinkType::Trig && silenced (k.target)))
            continue;
        if (k.type == dvd::LinkType::Choke)
            engine.chokeVoice (k.target);
        else if (k.type == dvd::LinkType::Trig)
        {
            const float tv = juce::jlimit (0.05f, 1.0f, vel * k.amount);
            if (playVoice (k.target, tv, 0.0f, offset) >= 0)
            {
                osc.pushTrigger (k.target, tv);
                hits[static_cast<size_t> (k.target)].fetch_add (1, std::memory_order_relaxed);
            }
        }
    }
    // RATCHET: the hit repeats 2..5 times inside a sixteenth, getting quieter
    const float rat = twistAmount (2);
    if (rat > 0.0f && rng.nextFloat() < 0.3f + rat * 0.5f)
    {
        const int n = 1 + juce::roundToInt (rat * 4.0f);
        fire (2);
        for (int r = 1; r <= n; ++r)
            schedule (now + static_cast<int64_t> (sixteenth * r / (n + 1)), played, vel * std::pow (0.8f, static_cast<float> (r)));
    }
    // GHOST: quiet in-between hits on skins and hats, an eighth or a sixteenth later
    const float ghost = twistAmount (3);
    if (ghost > 0.0f && (bank == 1 || bank == 2) && rng.nextFloat() < ghost * 0.5f && (fire (3), true))
        schedule (now + static_cast<int64_t> (sixteenth * (rng.nextBool() ? 1.0 : 2.0)), played, 0.22f + 0.15f * rng.nextFloat());
    // FILL: in the last quarter of the bar extra hits, getting louder towards the bar end; depth = density
    const float fill = twistAmount (0);
    const double barPos = std::fmod (barStart + static_cast<double> (offset) / sixteenth, 16.0);
    if (fill > 0.0f && barPos >= 12.0 && rng.nextFloat() < 0.25f + fill * 0.6f)
    {
        const int n = 1 + juce::roundToInt (fill * 3.0f);
        fire (0);
        for (int k = 1; k <= n; ++k)
        {
            const double at = barPos + 0.5 * k;
            if (at >= 16.0)
                break;
            const float rise = static_cast<float> ((at - 12.0) / 4.0);
            schedule (now + static_cast<int64_t> (sixteenth * 0.5 * k), played, juce::jlimit (0.1f, 1.0f, vel * (0.5f + 0.6f * rise)));
        }
    }
    // SHATTER: the hit breaks into stutters across a few sixteenths: gaps shrink, velocity falls.
    // Pitch falls with every repeat (per-hit semitone offset), deeper with higher depth.
    const float shat = twistAmount (1);
    if (shat > 0.0f && rng.nextFloat() < 0.2f + shat * 0.5f)
    {
        const int n = 2 + juce::roundToInt (shat * 5.0f);
        fire (1);
        double gap = 0.6, t = 0.0;
        for (int r = 1; r <= n; ++r)
        {
            t += gap;
            gap *= 0.75;
            schedule (now + static_cast<int64_t> (sixteenth * t), played, vel * std::pow (0.82f, static_cast<float> (r)), -1.5f * static_cast<float> (r) * (0.5f + shat));
        }
    }
}

int DvdDrumProcessor::playVoice (int voice, float velocity, float semitones, int offset)
{
    const double at = barStart + static_cast<double> (offset) / sixteenth;
    return engine.noteOn (36 + voice, velocity, semitones, lifeVariation.hit (voice, velocity, at, synced, sampleClock + offset));
}

void DvdDrumProcessor::advanceMoves (double sixteenths)
{
    std::array<bool, dvd::kNumVoices> on {};
    std::array<std::array<float, Moves::kSlots>, dvd::kNumVoices>& off = moveOffset;
    for (size_t v = 0; v < off.size(); ++v)
        if (moveOn[v])
            off[v].fill (0.0f);
    moves.advance (sixteenths,
        [this] (int v, int slot) {
            const auto& p = pointers[static_cast<size_t> (v)];
            return slot < dvd::kNumSynParams ? p.syn[static_cast<size_t> (slot)]->load() : p.chain[static_cast<size_t> (slot - dvd::kNumSynParams)]->load();
        },
        [&] (int v, int slot, float x) { off[static_cast<size_t> (v)][static_cast<size_t> (slot)] = x; on[static_cast<size_t> (v)] = true; });
    for (size_t v = 0; v < off.size(); ++v)
    {
        if (on[v] || moveOn[v]) // once more after the last move is gone
            applyVoice (static_cast<int> (v));
        moveOn[v] = on[v];
    }
}

namespace
{
    // "v3_syn1" -> voice 2, slot 0; slots after the machine's knobs are the chain
    bool parseMoveId (const juce::String& id, int& voice, int& slot)
    {
        voice = id.substring (1).getIntValue() - 1;
        const auto name = id.fromFirstOccurrenceOf ("_", false, false);
        if (! id.startsWithChar ('v') || voice < 0 || voice >= dvd::kNumVoices)
            return false;
        for (slot = 0; slot < Moves::kSlots; ++slot)
            if (DvdDrumProcessor::moveId (voice * Moves::kSlots + slot) == id)
                return true;
        return false;
    }
}

juce::String DvdDrumProcessor::moveId (int target)
{
    const int v = target / Moves::kSlots, slot = target % Moves::kSlots;
    return slot < dvd::kNumSynParams ? synId (v, slot) : chainId (v, slot - dvd::kNumSynParams);
}

bool DvdDrumProcessor::recordMove (const juce::String& id, float value, int bars)
{
    int v = 0, slot = 0;
    return parseMoveId (id, v, slot) && moves.record (v, slot, value, bars);
}

void DvdDrumProcessor::clearMove (const juce::String& id)
{
    int v = 0, slot = 0;
    if (parseMoveId (id, v, slot))
        moves.clear (v, slot);
}

void DvdDrumProcessor::copySample (int from, int to)
{
    if (from < 0 || from >= dvd::kNumVoices || to < 0 || to >= dvd::kNumVoices || from == to)
        return;
    const auto& file = sampleFiles[static_cast<size_t> (from)];
    if (file.getSize() > 0)
        loadSample (to, file.getData(), file.getSize(), sampleNames[static_cast<size_t> (from)]);
    else
        useFactorySample (to);
}

void DvdDrumProcessor::queueTrigger (int voice, float velocity)
{
    if (voice < 0 || voice >= dvd::kNumVoices)
        return;
    uiTriggers[static_cast<size_t> (voice)].store (juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f)), std::memory_order_release);
}

void DvdDrumProcessor::loadMachine (int voice, int machine)
{
    if (voice < 0 || voice >= dvd::kNumVoices)
        return;
    machine = juce::jlimit (0, dvd::kNumMachines - 1, machine);
    const auto& info = dvd::machineInfo (static_cast<dvd::MachineType> (machine));
    moves.clear (voice, -1, true); // its knobs mean something else now

    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };
    set (machineId (voice), static_cast<float> (machine));
    set (typeId (voice), 0.0f);
    for (int i = 0; i < dvd::kNumSynParams; ++i)
        set (synId (voice, i), info.defaults[static_cast<size_t> (i)]);
}

namespace
{
const char* const kRoles[] = { "KICK", "SNARE", "CLAP", "HAT", "TOM", "PERC", "CYM", "FX" };
// role of each voice by its place: A kick, sub, snare | B clap, tom, perc | C hat, open hat, cymbal | D cymbal, perc, fx
const int kVoiceRole[dvd::kNumVoices] = { 0, 0, 1, 2, 4, 5, 3, 3, 6, 6, 5, 7 };
std::unique_ptr<juce::PropertiesFile> settingsFile()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "dvd.drum";
    o.filenameSuffix = "settings";
    o.folderName = "dvd.drum";
    o.osxLibrarySubFolder = "Application Support";
    return std::make_unique<juce::PropertiesFile> (o);
}
} // namespace

const char* DvdDrumProcessor::roleName (int role) { return kRoles[juce::jlimit (0, kNumRoles - 1, role)]; }
int DvdDrumProcessor::voiceRole (int voice) { return kVoiceRole[juce::jlimit (0, dvd::kNumVoices - 1, voice)]; }

juce::File DvdDrumProcessor::sampleFolder (int role) const
{
    const auto path = settingsFile()->getValue (juce::String ("folder_") + roleName (role));
    return path.isEmpty() ? juce::File() : juce::File (path);
}

void DvdDrumProcessor::setSampleFolder (int role, const juce::File& dir)
{
    auto f = settingsFile();
    f->setValue (juce::String ("folder_") + roleName (role), dir.getFullPathName());
    f->saveIfNeeded();
}

bool DvdDrumProcessor::loadSampleFile (int voice, const juce::File& file)
{
    juce::MemoryBlock mb;
    if (! file.existsAsFile() || ! file.loadFileAsData (mb) || ! loadSample (voice, mb.getData(), mb.getSize(), file.getFileName()))
        return false;
    if (auto* p = state.getParameter (machineId (voice)))
        if (static_cast<int> (p->convertFrom0to1 (p->getValue())) != static_cast<int> (dvd::MachineType::Sample))
            loadMachine (voice, static_cast<int> (dvd::MachineType::Sample));
    return true;
}

bool DvdDrumProcessor::loadRandomSample (int voice)
{
    const auto dir = sampleFolder (voiceRole (voice));
    if (! dir.isDirectory())
        return false;
    auto files = dir.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    for (int tries = 0; tries < 6 && ! files.isEmpty(); ++tries)
    {
        const int i = juce::Random::getSystemRandom().nextInt (files.size());
        if (loadSampleFile (voice, files[i]))
            return true;
        files.remove (i); // not readable: try another one
    }
    return false;
}

bool DvdDrumProcessor::loadSample (int voice, const void* data, size_t size, const juce::String& name)
{
    if (voice < 0 || voice >= dvd::kNumVoices || data == nullptr || size == 0 || size > 64u * 1024u * 1024u)
        return false;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, size, true)));
    if (reader == nullptr || reader->lengthInSamples <= 1 || reader->sampleRate <= 0.0)
        return false;
    const auto frames = static_cast<int> (std::min<juce::int64> (reader->lengthInSamples, static_cast<juce::int64> (reader->sampleRate * 30.0))); // up to 30 s
    juce::AudioBuffer<float> buf (static_cast<int> (reader->numChannels), frames);
    reader->read (&buf, 0, frames, 0, true, true);
    auto sd = std::make_shared<dvd::SampleData>();
    sd->rate = reader->sampleRate;
    sd->data.resize (static_cast<size_t> (frames));
    for (int c = 0; c < buf.getNumChannels(); ++c) // mono mix
        for (int i = 0; i < frames; ++i)
            sd->data[static_cast<size_t> (i)] += buf.getSample (c, i) / static_cast<float> (buf.getNumChannels());

    const auto v = static_cast<size_t> (voice);
    const double now = juce::Time::getMillisecondCounterHiRes();
    retiredSamples.erase (std::remove_if (retiredSamples.begin(), retiredSamples.end(), [now] (const auto& r) { return now - r.first > 30000.0; }), retiredSamples.end());
    if (samples[v] != nullptr)
        retiredSamples.push_back ({ now, samples[v] }); // a hit may still be playing the old buffer
    samples[v] = sd;
    engine.setSample (voice, sd.get());
    sampleFiles[v].replaceAll (data, size);
    sampleNames[v] = name;
    return true;
}

void DvdDrumProcessor::useFactorySample (int voice)
{
    const auto v = static_cast<size_t> (voice);
    if (samples[v] != nullptr)
        retiredSamples.push_back ({ juce::Time::getMillisecondCounterHiRes(), samples[v] });
    samples[v] = std::shared_ptr<const dvd::SampleData> (&dvd::factorySample (voice), [] (const dvd::SampleData*) {}); // lives as long as the program
    engine.setSample (voice, samples[v].get());
    sampleFiles[v].reset();
    sampleNames[v] = juce::String ("BUILT-IN ") + dvd::roleName (voice);
}

std::vector<float> DvdDrumProcessor::samplePeaks (int voice, int n) const
{
    std::vector<float> out;
    const auto& sd = samples[static_cast<size_t> (juce::jlimit (0, dvd::kNumVoices - 1, voice))];
    if (sd == nullptr || sd->data.empty() || n <= 0)
        return out;
    out.resize (static_cast<size_t> (n));
    const size_t len = sd->data.size();
    float mx = 1.0e-6f;
    for (int k = 0; k < n; ++k)
    {
        float pk = 0.0f;
        for (size_t i = len * static_cast<size_t> (k) / static_cast<size_t> (n); i < len * static_cast<size_t> (k + 1) / static_cast<size_t> (n); ++i)
            pk = std::max (pk, std::abs (sd->data[i]));
        out[static_cast<size_t> (k)] = pk;
        mx = std::max (mx, pk);
    }
    for (auto& x : out)
        x /= mx;
    return out;
}

void DvdDrumProcessor::setMod (int voice, const VoiceMod& m)
{
    if (voice < 0 || voice >= dvd::kNumVoices)
        return;
    const juce::SpinLock::ScopedLockType lock (modLock);
    auto& d = mods[static_cast<size_t> (voice)];
    d = m;
    bool active = false;
    for (auto& r : d.rat) { r = juce::jlimit (1, 4, r); active = active || r > 1; }
    for (size_t k = 0; k < 8; ++k)
    {
        active = active || d.rnd[k] > 0.0f;
        for (float x : d.steps[k]) active = active || x != 0.0f;
    }
    modActive[static_cast<size_t> (voice)] = active;
    if (! active)
        modOffset[static_cast<size_t> (voice)].fill (0.0f);
}

DvdDrumProcessor::VoiceMod DvdDrumProcessor::getMod (int voice) const
{
    const juce::SpinLock::ScopedLockType lock (modLock);
    return mods[static_cast<size_t> (juce::jlimit (0, dvd::kNumVoices - 1, voice))];
}

void DvdDrumProcessor::loadKit (int index)
{
    currentKit = juce::jlimit (0, dvd::kNumKits - 1, index);
    for (int v = 0; v < dvd::kNumVoices; ++v)
        moves.clear (v, -1, true);
    const auto kit = dvd::makeKit (currentKit);
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const auto& vp = kit.voices[static_cast<size_t> (v)];
        set (machineId (v), static_cast<float> (static_cast<int> (vp.machine)));
        set (typeId (v), static_cast<float> (vp.variant));
        for (int i = 0; i < dvd::kNumSynParams; ++i)
            set (synId (v, i), vp.syn[static_cast<size_t> (i)]);
        for (int i = 0; i < dvd::kNumChainParams; ++i)
            set (chainId (v, i), vp.chain[static_cast<size_t> (i)]);
    }
    for (int k = 0; k < dvd::kNumLinks; ++k)
    {
        const auto n = juce::String (k + 1);
        const bool used = k < static_cast<int> (kit.links.size());
        const dvd::KitLink l = used ? kit.links[static_cast<size_t> (k)] : dvd::KitLink { 0, 1, 0, 1.0f };
        set ("pt_src" + n, static_cast<float> (l.source + 1));
        set ("pt_dst" + n, static_cast<float> (l.target + 1));
        set ("pt_type" + n, static_cast<float> (l.type));
        set ("pt_amt" + n, l.amount);
    }
    {
        int mode = 0; // the first mode the kit switches on
        for (int k = 5; k >= 0; --k)
            if (kit.twistOn[static_cast<size_t> (k)])
                mode = k + 1;
        if (auto* tm = state.getParameter ("tw_mode"))
            tm->setValueNotifyingHost (tm->convertTo0to1 (static_cast<float> (mode)));
    }
    for (int k = 0; k < 6; ++k)
    {
        set ("tw_on" + juce::String (k + 1), kit.twistOn[static_cast<size_t> (k)] ? 1.0f : 0.0f);
        set ("tw_d" + juce::String (k + 1), static_cast<float> (kit.twistDepth[static_cast<size_t> (k)]));
        set ("tw_g" + juce::String (k + 1), 15.0f);
    }
    for (int v = 1; v <= dvd::kNumVoices; ++v)
    {
        set ("tw_v" + juce::String (v) + "_on", 1.0f);
        set ("tw_v" + juce::String (v) + "_amt", 1.0f);
    }
    set ("master_mode", static_cast<float> (kit.masterMode));
}

juce::AudioProcessorEditor* DvdDrumProcessor::createEditor()
{
    if (DvdEditor::isSupported())
        return new DvdEditor (*this);
    return new juce::GenericAudioProcessorEditor (*this); // no web view on this system
}

void DvdDrumProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    juce::ValueTree modTree ("MODS");
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const auto m = getMod (v);
        juce::StringArray a;
        for (auto& row : m.steps) for (float x : row) a.add (juce::String (x, 3));
        for (float x : m.rnd) a.add (juce::String (x, 3));
        for (int r : m.rat) a.add (juce::String (r));
        modTree.setProperty ("v" + juce::String (v), a.joinIntoString (" "), nullptr);
    }
    tree.removeChild (tree.getChildWithName ("MODS"), nullptr);
    tree.appendChild (modTree, nullptr);
    juce::ValueTree smpTree ("SAMPLES"); // SAMPLE machine: the original files travel with the project
    for (int v = 0; v < dvd::kNumVoices; ++v)
        if (sampleFiles[static_cast<size_t> (v)].getSize() > 0)
        {
            juce::ValueTree e ("S");
            e.setProperty ("voice", v, nullptr);
            e.setProperty ("name", sampleNames[static_cast<size_t> (v)], nullptr);
            e.setProperty ("data", sampleFiles[static_cast<size_t> (v)].toBase64Encoding(), nullptr);
            smpTree.appendChild (e, nullptr);
        }
    tree.removeChild (tree.getChildWithName ("SAMPLES"), nullptr);
    tree.appendChild (smpTree, nullptr);
    juce::ValueTree seqTree ("SEQ"); // SEQUENCER: steps (hex velocity), lengths, swing, style and MORPH moves
    {
        const auto pat = getPattern();
        juce::String hex, lens;
        for (const auto& row : pat.vel) for (auto v : row) hex << juce::String::toHexString (static_cast<int> (v)).paddedLeft ('0', 2);
        for (int n : pat.len) lens << juce::String (n) << " ";
        juce::StringArray mv;
        for (int b = 0; b < 4; ++b) { mv.add (pat.morphOn[static_cast<size_t> (b)] ? "1" : "0"); for (const auto& m : pat.morph[static_cast<size_t> (b)]) { mv.add (juce::String (m[0], 3)); mv.add (juce::String (m[1], 3)); } }
        seqTree.setProperty ("steps", hex, nullptr);
        seqTree.setProperty ("len", lens.trim(), nullptr);
        seqTree.setProperty ("swing", pat.swing, nullptr);
        seqTree.setProperty ("style", seqStyle, nullptr);
        seqTree.setProperty ("variation", static_cast<juce::int64> (seqVariation), nullptr);
        seqTree.setProperty ("morph", mv.joinIntoString (" "), nullptr);
    }
    tree.removeChild (tree.getChildWithName ("SEQ"), nullptr);
    tree.appendChild (seqTree, nullptr);
    juce::ValueTree moveTree ("MOVES");
    for (int l = 0; l < Moves::kLanes; ++l)
        if (moves.target (l) >= 0)
        {
            juce::ValueTree e ("M");
            e.setProperty ("id", moveId (moves.target (l)), nullptr);
            e.setProperty ("bars", moves.bars (l), nullptr);
            juce::StringArray d; // value and how often it repeats
            for (int i = 0, n = moves.bars (l) * 16 * Moves::kPerStep; i < n;)
            {
                int k = i;
                while (k < n && moves.cell (l, k) == moves.cell (l, i))
                    ++k;
                d.add (juce::String (moves.cell (l, i)) + "*" + juce::String (k - i));
                i = k;
            }
            e.setProperty ("data", d.joinIntoString (" "), nullptr);
            moveTree.appendChild (e, nullptr);
        }
    tree.removeChild (tree.getChildWithName ("MOVES"), nullptr);
    tree.appendChild (moveTree, nullptr);
    tree.setProperty ("mutes", mutes.load(), nullptr);
    tree.setProperty ("solos", solos.load(), nullptr);
    tree.setProperty ("kit", currentKit, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void DvdDrumProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto modTree = tree.getChildWithName ("MODS");
            for (int v = 0; v < dvd::kNumVoices; ++v)
            {
                VoiceMod m;
                m.rat.fill (1);
                juce::StringArray a;
                a.addTokens (modTree.getProperty ("v" + juce::String (v)).toString(), " ", "");
                if (a.size() == 8 * 16 + 8 + 16)
                {
                    int i = 0;
                    for (auto& row : m.steps) for (auto& x : row) x = a[i++].getFloatValue();
                    for (auto& x : m.rnd) x = a[i++].getFloatValue();
                    for (auto& r : m.rat) r = a[i++].getIntValue();
                }
                setMod (v, m);
            }
            tree.removeChild (modTree, nullptr);
            const auto smpTree = tree.getChildWithName ("SAMPLES");
            for (int v = 0; v < dvd::kNumVoices; ++v)
                useFactorySample (v);
            for (const auto& e : smpTree)
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding (e.getProperty ("data").toString()))
                    loadSample (static_cast<int> (e.getProperty ("voice")), mb.getData(), mb.getSize(), e.getProperty ("name").toString());
            }
            tree.removeChild (smpTree, nullptr);
            const auto seqTree = tree.getChildWithName ("SEQ");
            if (seqTree.isValid())
            {
                dvd::Pattern pat;
                const auto hex = seqTree.getProperty ("steps").toString();
                if (hex.length() == dvd::kNumVoices * dvd::kMaxSteps * 2)
                    for (int i = 0; i < dvd::kNumVoices * dvd::kMaxSteps; ++i)
                        pat.vel[static_cast<size_t> (i / dvd::kMaxSteps)][static_cast<size_t> (i % dvd::kMaxSteps)] = static_cast<uint8_t> (hex.substring (i * 2, i * 2 + 2).getHexValue32());
                juce::StringArray lens; lens.addTokens (seqTree.getProperty ("len").toString(), " ", "");
                for (int v = 0; v < dvd::kNumVoices && v < lens.size(); ++v) pat.len[static_cast<size_t> (v)] = juce::jlimit (1, dvd::kMaxSteps, lens[v].getIntValue());
                pat.swing = static_cast<float> (seqTree.getProperty ("swing", 0.0));
                juce::StringArray mv; mv.addTokens (seqTree.getProperty ("morph").toString(), " ", "");
                if (mv.size() == 4 * 33)
                    for (int b = 0, i = 0; b < 4; ++b) { pat.morphOn[static_cast<size_t> (b)] = mv[i++] == "1"; for (auto& m : pat.morph[static_cast<size_t> (b)]) { m[0] = mv[i++].getFloatValue(); m[1] = mv[i++].getFloatValue(); } }
                setPattern (pat);
                seqStyle = static_cast<int> (seqTree.getProperty ("style", 0));
                seqVariation = static_cast<uint32_t> (static_cast<juce::int64> (seqTree.getProperty ("variation", 0)));
            }
            tree.removeChild (seqTree, nullptr);
            moves.stop();
            moves.clearAll();
            const auto moveTree = tree.getChildWithName ("MOVES");
            for (int l = 0; l < moveTree.getNumChildren(); ++l)
            {
                const auto e = moveTree.getChild (l);
                int v = 0, slot = 0, i = 0;
                std::array<int16_t, Moves::kCells> d {};
                juce::StringArray runs; runs.addTokens (e.getProperty ("data").toString(), " ", "");
                for (const auto& r : runs)
                    for (int k = r.fromFirstOccurrenceOf ("*", false, false).getIntValue(); k > 0 && i < Moves::kCells; --k)
                        d[static_cast<size_t> (i++)] = static_cast<int16_t> (juce::jlimit (-12700, 12700, r.getIntValue()));
                if (parseMoveId (e.getProperty ("id").toString(), v, slot))
                    moves.restore (l, v * Moves::kSlots + slot, static_cast<int> (e.getProperty ("bars")), d);
            }
            tree.removeChild (moveTree, nullptr);
            setMutes (static_cast<int> (tree.getProperty ("mutes", 0)), static_cast<int> (tree.getProperty ("solos", 0)));
            currentKit = juce::jlimit (0, dvd::kNumKits - 1, static_cast<int> (tree.getProperty ("kit", 0)));
            for (const char* id : { "life", "dna" }) // projects from before LIFE and DNA stay exactly as they were
                if (! tree.getChildWithProperty ("id", id).isValid())
                    tree.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", 0.0f } }), nullptr);
            state.replaceState (tree);
        }
}

void DvdDrumProcessor::setSeqStep (int voice, int step, int vel)
{
    if (voice >= 0 && voice < dvd::kNumVoices && step >= 0 && step < dvd::kMaxSteps)
        seqVel[static_cast<size_t> (voice)][static_cast<size_t> (step)].store (static_cast<uint8_t> (juce::jlimit (0, 127, vel)));
}

void DvdDrumProcessor::setSeqLength (int voice, int len)
{
    if (voice >= 0 && voice < dvd::kNumVoices)
        seqLen[static_cast<size_t> (voice)].store (juce::jlimit (1, dvd::kMaxSteps, len));
}

void DvdDrumProcessor::setPattern (const dvd::Pattern& p)
{
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        for (int s = 0; s < dvd::kMaxSteps; ++s)
            seqVel[static_cast<size_t> (v)][static_cast<size_t> (s)].store (p.vel[static_cast<size_t> (v)][static_cast<size_t> (s)]);
        setSeqLength (v, p.len[static_cast<size_t> (v)]);
    }
    setSeqSwing (p.swing);
    seqMorphOn = p.morphOn;
    seqMorph = p.morph;
}

dvd::Pattern DvdDrumProcessor::getPattern() const
{
    dvd::Pattern p;
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        for (int s = 0; s < dvd::kMaxSteps; ++s)
            p.vel[static_cast<size_t> (v)][static_cast<size_t> (s)] = seqVel[static_cast<size_t> (v)][static_cast<size_t> (s)].load();
        p.len[static_cast<size_t> (v)] = seqLen[static_cast<size_t> (v)].load();
    }
    p.swing = seqSwing.load();
    p.morphOn = seqMorphOn;
    p.morph = seqMorph;
    return p;
}

void DvdDrumProcessor::loadStyle (int index, uint32_t variation)
{
    seqStyle = ((index % dvd::kNumStyles) + dvd::kNumStyles) % dvd::kNumStyles;
    seqVariation = variation;
    setPattern (dvd::makeStyle (seqStyle, variation));
    if (kSequencerEnabled)
        if (auto* p = state.getParameter ("seq_on"))
            p->setValueNotifyingHost (1.0f);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DvdDrumProcessor();
}
