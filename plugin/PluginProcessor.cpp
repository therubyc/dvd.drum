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
// the knobs of the whole kit that MOVES and LFOS can turn; the order is saved nowhere, projects keep the ids
enum Global { gPolish = 0, gDrive, gGlue, gAir, gWidth, gVolume, gCut, gRes, gSpace, gTwistAll, gLife, gDna, gTwistDepth, gTwistVoice = gTwistDepth + 6 };
juce::String globalId (int index)
{
    static const char* const ids[] = { "master_polish", "master_drive", "master_glue", "master_air", "master_width", "master_volume", "master_cut", "master_res", "master_space", "tw_alle", "life", "dna" };
    if (index < gTwistDepth)
        return ids[index];
    return index < gTwistVoice ? "tw_d" + juce::String (index - gTwistDepth + 1) : "tw_v" + juce::String (index - gTwistVoice + 1) + "_amt";
}
} // namespace

juce::AudioProcessor::BusesProperties DvdDrumProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    for (int v = 0; v < dvd::kNumVoices; ++v)
        b = b.withOutput (juce::String (v + 1).paddedLeft ('0', 2) + " " + dvd::roleName (v), juce::AudioChannelSet::stereo(), false);
    return b;
}

DvdDrumProcessor::DvdDrumProcessor()
    : AudioProcessor (makeBuses()),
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
    hatCut = state.getRawParameterValue ("hat_cut");
    seqOn = state.getRawParameterValue ("seq_on");
    twMode = state.getRawParameterValue ("tw_mode");
    setPattern (dvd::makeStyle (0)); // a pattern is ready; the sequencer stays off until seq_on
    for (int k = 0; k < 6; ++k)
    {
        twOn[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_on" + juce::String (k + 1));
        twGate[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_g" + juce::String (k + 1));
        twExtra[static_cast<size_t> (k)] = state.getRawParameterValue ("tw_x" + juce::String (k + 1));
    }
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        twVoiceOn[static_cast<size_t> (v)] = state.getRawParameterValue ("tw_v" + juce::String (v + 1) + "_on");
    }
    for (int k = 0; k < dvd::kNumLinks; ++k)
    {
        const auto n = juce::String (k + 1);
        linkPtrs[static_cast<size_t> (k)] = { state.getRawParameterValue ("pt_src" + n), state.getRawParameterValue ("pt_dst" + n),
                                              state.getRawParameterValue ("pt_type" + n), state.getRawParameterValue ("pt_amt" + n),
                                              state.getRawParameterValue ("pt_knob" + n), state.getRawParameterValue ("pt_every" + n),
                                              state.getRawParameterValue ("pt_chance" + n), state.getRawParameterValue ("pt_delay" + n),
                                              state.getRawParameterValue ("pt_len" + n), state.getRawParameterValue ("pt_curve" + n) };
    }
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        ownOut[static_cast<size_t> (v)] = state.getRawParameterValue ("out_" + juce::String (v + 1));
        lastVelocity[static_cast<size_t> (v)].store (1.0f);
    }
    oscPort = state.getRawParameterValue (kOscPortId);
    static_assert (gTwistVoice + dvd::kNumVoices == kNumGlobals && kNumGlobals <= Moves::kSlots);
    for (int i = 0; i < kNumGlobals; ++i)
    {
        globalPtrs[static_cast<size_t> (i)] = state.getRawParameterValue (globalId (i));
        globalRanges[static_cast<size_t> (i)] = state.getParameterRange (globalId (i));
    }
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
                juce::StringArray { "Off", "Trig", "Choke", "Duck", "XMod", "FM", "Sync", "LFO", "Steal", "Env", "Rand" }, 0));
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
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "hat_cut", 1 }, "Closed Hat Cuts Open", true));
    {
        // what a PATCH cable does with the hits of its source. The defaults are the plain cable of older projects
        auto rules = std::make_unique<juce::AudioProcessorParameterGroup> ("patchrules", "Patch Rules", "|");
        const auto unit = juce::NormalisableRange<float> (0.0f, 1.0f);
        for (int k = 1; k <= dvd::kNumLinks; ++k)
        {
            const auto n = juce::String (k), name = "Patch " + n + " ";
            rules->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "pt_knob" + n, 1 }, name + "Knob", 0, dvd::kNumSynParams + static_cast<int> (kLinkKnobs.size()), 0));
            rules->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "pt_every" + n, 1 }, name + "Every", 1, 16, 1));
            rules->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pt_chance" + n, 1 }, name + "Chance", unit, 1.0f));
            rules->addChild (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "pt_delay" + n, 1 }, name + "Delay", 0, 32, 0)); // in 1/32 notes
            rules->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pt_len" + n, 1 }, name + "Length", unit, 0.0f));
            rules->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pt_curve" + n, 1 }, name + "Curve", unit, 0.5f));
        }
        layout.add (std::move (rules));
    }

    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("outs", "Outputs", "|");
        for (int v = 1; v <= dvd::kNumVoices; ++v)
            group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "out_" + juce::String (v), 1 }, "V" + juce::String (v) + " Own Output", false));
        layout.add (std::move (group));
    }
    return layout;
}

void DvdDrumProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    numPending = 0;
    pullParameters();
    engine.prepare (sampleRate);
    lifeVariation.prepare (sampleRate);
    voiceBuffer.setSize (dvd::kNumVoices * 2, kChunk);
    voiceBuffer.clear();
    capture.prepare (sampleRate);
    wasPlaying = false;
}

bool DvdDrumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b)
        if (const auto& set = layouts.outputBuses.getReference (b); ! set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

dvd::VoiceParams DvdDrumProcessor::paramsOf (int v, bool moving) const
{
    const auto& p = pointers[static_cast<size_t> (v)];
    dvd::VoiceParams params;
    params.machine = static_cast<dvd::MachineType> (
        juce::jlimit (0, dvd::kNumMachines - 1, static_cast<int> (p.machine->load())));
    params.variant = juce::jlimit (0, dvd::numVariants (params.machine) - 1, static_cast<int> (p.type->load()));
    for (int i = 0; i < dvd::kNumSynParams; ++i)
        params.syn[static_cast<size_t> (i)] = juce::jlimit (0.0f, 127.0f, p.syn[static_cast<size_t> (i)]->load() + (moving ? modOffset[static_cast<size_t> (v)][static_cast<size_t> (i)] + moveOffset[static_cast<size_t> (v)][static_cast<size_t> (i)] : 0.0f));
    for (int i = 0; i < dvd::kNumChainParams; ++i)
    {
        const float off = ! moving ? 0.0f : moveOffset[static_cast<size_t> (v)][static_cast<size_t> (dvd::kNumSynParams + i)], x = p.chain[static_cast<size_t> (i)]->load();
        params.chain[static_cast<size_t> (i)] = juce::exactlyEqual (off, 0.0f) ? x : juce::jlimit (0.0f, 127.0f, x + off);
    }
    return params;
}

void DvdDrumProcessor::applyVoice (int v)
{
    engine.setVoiceParams (v, paramsOf (v, true));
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
        auto& u = rules[static_cast<size_t> (k)];
        const int knob = juce::jlimit (0, dvd::kNumSynParams + static_cast<int> (kLinkKnobs.size()), static_cast<int> (lp.knob->load()));
        u.slot = knob == 0 ? dvd::kNumSynParams + static_cast<int> (dvd::ChainParam::Vol) : knob <= dvd::kNumSynParams ? knob - 1
                                                                                          : dvd::kNumSynParams + static_cast<int> (kLinkKnobs[static_cast<size_t> (knob - dvd::kNumSynParams - 1)]);
        u.every = juce::jmax (1, static_cast<int> (lp.every->load()));
        u.chance = lp.chance->load();
        u.delay = lp.delay->load() * 0.5f;
        const float len = lp.length->load();
        u.length = len < 0.005f ? 0.0f : 0.25f * std::exp2 (len * 7.0f); // a 64th to two bars, in sixteenths
        l.shape = std::exp2 ((lp.curve->load() - 0.5f) * 5.0f);
        if (u.every == 1 && u.chance >= 1.0f && u.delay <= 0.0f)
            l.open = true;
        if (u.length <= 0.0f)
            l.env = -1.0f;
    }
    engine.setLinks (links);
    applyMaster();

    osc.setEnabled (oscEnabled->load() > 0.5f);
    osc.setPort (static_cast<int> (oscPort->load()));
}

float DvdDrumProcessor::global (int index) const
{
    const auto i = static_cast<size_t> (index);
    const auto& r = globalRanges[i];
    return juce::jlimit (r.start, r.end, globalPtrs[i]->load() + globalOffset[i] * (r.end - r.start) / 127.0f);
}

void DvdDrumProcessor::applyMaster()
{
    dvd::MasterParams mp;
    mp.mode = static_cast<dvd::MasterMode> (juce::jlimit (0, dvd::kNumMasterModes - 1, static_cast<int> (masterPtrs[0]->load())));
    mp.polish = global (gPolish);
    mp.drive = global (gDrive);
    mp.glue = global (gGlue);
    mp.air = global (gAir);
    mp.width = global (gWidth);
    mp.volume = global (gVolume);
    mp.cutoff = global (gCut);
    mp.resonance = global (gRes);
    mp.space = global (gSpace);
    // 2x or 4x live; always 4x when the host renders offline
    mp.oversampling = (masterPtrs[9]->load() > 0.5f || isNonRealtime()) ? 4 : 2;
    engine.setMasterParams (mp);

    lifeVariation.set (global (gLife), global (gDna));
    engine.setHatCut (hatCut->load() > 0.5f);
}

void DvdDrumProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullParameters();

    const int numSamples = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (buffer.getNumChannels() > 1 ? 1 : 0);

    dvd::Engine::VoiceOuts outs; // the separate outputs; a voice stays in the mix while the host does not listen to its output
    std::array<float*, dvd::kNumVoices * 2> aux {};
    int connected = 0;
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const auto vi = static_cast<size_t> (v);
        outs.channels[vi * 2] = voiceBuffer.getWritePointer (v * 2);
        outs.channels[vi * 2 + 1] = voiceBuffer.getWritePointer (v * 2 + 1);
        if (v + 1 < getBusCount (false) && getChannelCountOfBus (false, v + 1) == 2)
        {
            const int first = getChannelIndexInProcessBlockBuffer (false, v + 1, 0);
            if (first + 1 < buffer.getNumChannels())
            {
                aux[vi * 2] = buffer.getWritePointer (first);
                aux[vi * 2 + 1] = buffer.getWritePointer (first + 1);
                connected |= 1 << v;
                outs.own[vi] = ownOut[vi]->load() > 0.5f;
            }
        }
    }
    outMask.store (connected, std::memory_order_relaxed);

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
    if (synced && ! wasPlaying) // every start of the song begins with a rested machine, and cables count from one
    {
        lifeVariation.reset();
        for (auto& u : rules)
            u.count = 0;
    }
    wasPlaying = synced;
    songBpm.store (bpm, std::memory_order_relaxed);
    if (synced) // where the bars begin, for the export
    {
        double perBar = 4.0, line = 0.0;
        if (auto pos = getPlayHead()->getPosition())
        {
            if (auto sig = pos->getTimeSignature(); sig && sig->numerator > 0 && sig->denominator > 0)
                perBar = 4.0 * sig->numerator / sig->denominator;
            line = pos->getPpqPositionOfLastBarStart().orFallback (0.0);
        }
        capture.barLines (barStart / 4.0, line, perBar, sixteenth * 4.0, numSamples);
    }
    // MOVES and LFOS follow the song, or our own clock while the host stands still
    modStart = synced || ! hostHasPosition ? barStart : static_cast<double> (sampleClock) / sixteenth;
    advanceMoves (0);

    // pads in the editor: played at the start of the block, with their PATCH cables but without TWIST
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const int vel = uiTriggers[static_cast<size_t> (v)].exchange (0, std::memory_order_acq_rel);
        if (vel > 0)
        {
            const float velocity = static_cast<float> (vel) / 127.0f;
            linksBefore (v, velocity, 0);
            playVoice (v, velocity, 0.0f, 0);
            hits[static_cast<size_t> (v)].fetch_add (1, std::memory_order_relaxed);
            osc.pushTrigger (v, velocity);
            linksAfter (v, velocity, 0);
        }
    }

    struct Ev { int pos; int voice; float vel; bool primary; float semis; Act act = Act::Hit; };
    std::array<Ev, 512> evs {};
    int numEvs = 0;
    for (int i = 0; i < numPending;) // scheduled hits that fall into this block
    {
        if (pending[static_cast<size_t> (i)].time < sampleClock + numSamples)
        {
            const auto& pe = pending[static_cast<size_t> (i)];
            if (numEvs < static_cast<int> (evs.size()))
                evs[static_cast<size_t> (numEvs++)] = { static_cast<int> (std::max<int64_t> (0, pe.time - sampleClock)), pe.voice, pe.vel, false, pe.semis, pe.act };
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
    // at the same moment: first what cuts or opens, then the pads whose cables turn knobs of other pads, then the rest
    auto rank = [this] (const Ev& e) {
        if (e.act != Act::Hit)
            return 0;
        for (const auto& k : links)
            if (k.source == e.voice && movesKnob (k.type))
                return 1;
        return 2;
    };
    std::stable_sort (evs.begin(), evs.begin() + numEvs, [&rank] (const Ev& x, const Ev& y) { return x.pos != y.pos ? x.pos < y.pos : rank (x) < rank (y); });

    auto renderTo = [&] (int from, int to)
    {
        while (from < to)
        {
            const bool on = modulating(); // knobs that move are set every 128 samples
            const int n = juce::jmin (to - from, on ? 128 - from % 128 : kChunk);
            if (on && from % 128 == 0)
                advanceMoves (from);
            engine.render (left + from, right + from, n, &outs);
            for (size_t c = 0; c < aux.size(); ++c)
                if (aux[c] != nullptr)
                {
                    if (outs.own[c / 2])
                        std::copy_n (outs.channels[c], n, aux[c] + from);
                    else
                        std::fill_n (aux[c] + from, n, 0.0f);
                }
            capture.write (voiceBuffer.getArrayOfReadPointers(), n);
            from += n;
        }
    };
    int position = 0;
    for (int e = 0; e < numEvs; ++e)
    {
        const auto& ev = evs[static_cast<size_t> (e)];
        if (ev.pos > position)
        {
            renderTo (position, ev.pos);
            position = ev.pos;
        }
        if (ev.act == Act::Choke)
            engine.chokeVoice (ev.voice);
        else if (ev.act == Act::Open)
            openLink (ev.voice, ev.vel, sampleClock + ev.pos);
        else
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
    const float depth = (on ? global (gTwistDepth + mode) * global (gTwistAll) : 0.0f) + extra;
    return juce::jlimit (0.0f, 1.0f, depth / 10.0f * global (gTwistVoice + twVoice));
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
    if (primary)
        linksBefore (voice, vel, offset);
    if (modulating())
        advanceMoves (offset); // the hit gets what its knobs are right now, not up to 128 samples ago
    const int played = playVoice (voice, vel, semis, offset);
    if (played < 0)
        return;
    osc.pushTrigger (played, vel);
    hits[static_cast<size_t> (played)].fetch_add (1, std::memory_order_relaxed);

    if (! primary)
        return;
    const int64_t now = sampleClock + offset;
    for (int r = 1; r <= modRepeats; ++r) // MOD step ratchet
        schedule (now + static_cast<int64_t> (sixteenth * r / (modRepeats + 1)), played, vel * std::pow (0.85f, static_cast<float> (r)));
    linksAfter (played, vel, offset);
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
    lastVelocity[static_cast<size_t> (voice)].store (velocity, std::memory_order_relaxed);
    return engine.noteOn (36 + voice, velocity, semitones, lifeVariation.hit (voice, velocity, at, synced, sampleClock + offset));
}

// ---- PATCH: which hits pass a cable, when it acts and for how long ----------------------------------------------
// Only from played hits, so cables never loop.
void DvdDrumProcessor::linksBefore (int voice, float vel, int offset)
{
    bool changed = false;
    const int64_t now = sampleClock + offset;
    for (size_t k = 0; k < links.size(); ++k)
    {
        auto& l = links[k];
        auto& u = rules[k];
        if (l.source != voice || l.source == l.target || l.type == dvd::LinkType::Off)
            continue;
        u.pass = u.count % u.every == 0 && (u.chance >= 1.0f || rng.nextFloat() < u.chance);
        ++u.count;
        linkSeen[k].store (u.count, std::memory_order_relaxed);
        linkPassed[k].store ((linkPassed[k].load (std::memory_order_relaxed) << 1 | (u.pass ? 1 : 0)) & 0xffff, std::memory_order_relaxed);
        changed = true;
        if (l.type == dvd::LinkType::Trig || l.type == dvd::LinkType::Choke)
            continue;
        if (l.type == dvd::LinkType::Sync || l.type == dvd::LinkType::LFO)
            l.open = u.pass;
        else if (u.pass && u.delay <= 0.0f)
            openLink (static_cast<int> (k), vel, now);
        else
        {
            if (l.type != dvd::LinkType::Rand) // RAND keeps its last value until a hit passes
                l.open = false;
            if (u.pass)
                schedule (now + static_cast<int64_t> (sixteenth * u.delay), static_cast<int> (k), vel, 0.0f, Act::Open);
        }
    }
    if (changed)
        engine.setLinks (links);
}

void DvdDrumProcessor::openLink (int link, float vel, int64_t time)
{
    auto& u = rules[static_cast<size_t> (link)];
    links[static_cast<size_t> (link)].open = true;
    u.start = time;
    u.vel = vel;
    u.value = rng.nextFloat() * 2.0f - 1.0f;
    engine.setLinks (links);
}

void DvdDrumProcessor::linksAfter (int voice, float vel, int offset)
{
    const int64_t now = sampleClock + offset;
    for (size_t k = 0; k < links.size(); ++k)
    {
        const auto& l = links[k];
        const auto& u = rules[k];
        if (l.source != voice || l.source == l.target || l.amount <= 0.0f || ! u.pass)
            continue;
        const int64_t at = now + static_cast<int64_t> (sixteenth * u.delay);
        if (l.type == dvd::LinkType::Choke)
        {
            if (u.delay <= 0.0f)
                engine.chokeVoice (l.target);
            else
                schedule (at, l.target, 0.0f, 0.0f, Act::Choke);
        }
        else if (l.type == dvd::LinkType::Trig && ! silenced (l.target))
        {
            const float tv = juce::jlimit (0.05f, 1.0f, (juce::exactlyEqual (l.shape, 1.0f) ? vel : std::pow (vel, l.shape)) * l.amount);
            if (u.delay > 0.0f)
                schedule (at, l.target, tv);
            else
            {
                if (modulating())
                    advanceMoves (offset);
                if (playVoice (l.target, tv, 0.0f, offset) >= 0)
                {
                    osc.pushTrigger (l.target, tv);
                    hits[static_cast<size_t> (l.target)].fetch_add (1, std::memory_order_relaxed);
                }
            }
            if (u.length > 0.0f) // LENGTH ends the hit; the end of an earlier one must not cut this one
            {
                for (int i = 0; i < numPending;)
                    if (const auto& e = pending[static_cast<size_t> (i)]; e.act == Act::Choke && e.voice == l.target && e.vel > 0.0f && e.time >= at)
                        pending[static_cast<size_t> (i)] = pending[static_cast<size_t> (--numPending)];
                    else
                        ++i;
                schedule (at + static_cast<int64_t> (sixteenth * u.length), l.target, 1.0f, 0.0f, Act::Choke);
            }
        }
    }
}

bool DvdDrumProcessor::modulating() const
{
    if (moves.size() > 0 || lfos.size() > 0)
        return true;
    for (size_t k = 0; k < links.size(); ++k)
        if (links[k].type != dvd::LinkType::Off && (movesKnob (links[k].type) || rules[k].length > 0.0f))
            return true;
    return false;
}

float DvdDrumProcessor::baseOf (int v, int slot) const
{
    if (v >= dvd::kNumVoices)
    {
        const auto i = static_cast<size_t> (juce::jlimit (0, kNumGlobals - 1, slot));
        return (globalPtrs[i]->load() - globalRanges[i].start) / (globalRanges[i].end - globalRanges[i].start) * 127.0f;
    }
    const auto& p = pointers[static_cast<size_t> (v)];
    return slot < dvd::kNumSynParams ? p.syn[static_cast<size_t> (slot)]->load() : p.chain[static_cast<size_t> (slot - dvd::kNumSynParams)]->load();
}

void DvdDrumProcessor::advanceMoves (int offset)
{
    const double at = modStart + static_cast<double> (offset) / sixteenth;
    std::array<bool, dvd::kNumVoices> on {};
    auto& off = moveOffset;
    for (size_t v = 0; v < off.size(); ++v)
        if (moveOn[v])
            off[v].fill (0.0f);
    globalOffset.fill (0.0f);
    auto add = [&] (int v, int slot, float x) {
        if (v < dvd::kNumVoices)
        {
            off[static_cast<size_t> (v)][static_cast<size_t> (slot)] += x;
            on[static_cast<size_t> (v)] = true;
        }
        else if (slot < kNumGlobals)
            globalOffset[static_cast<size_t> (slot)] += x;
    };
    moves.advance (at, [this] (int v, int slot) { return baseOf (v, slot); }, add);
    lfos.advance (at, [this] (int pad) { return engine.voiceLevel (pad); }, add);

    bool envelopes = false;
    for (size_t k = 0; k < links.size(); ++k)
    {
        auto& l = links[k];
        const auto& u = rules[k];
        if (l.type == dvd::LinkType::Off || l.source == l.target)
            continue;
        float env = 1.0f; // the cable's own envelope: starts with a hit that passed, falls over LENGTH
        if (u.length > 0.0f)
        {
            const double t = u.start < 0 ? 1.0 : static_cast<double> (sampleClock + offset - u.start) / (sixteenth * static_cast<double> (u.length));
            env = std::pow (juce::jlimit (0.0f, 1.0f, 1.0f - static_cast<float> (t)), l.shape);
            l.env = env;
            envelopes = true;
        }
        if (l.type == dvd::LinkType::Env)
        {
            const float x = u.length > 0.0f ? env * u.vel : l.open ? std::pow (juce::jmin (1.0f, engine.voiceLevel (l.source) * 1.4f), l.shape) : 0.0f;
            add (l.target, u.slot, x * (l.amount * 2.0f - 1.0f) * 127.0f);
        }
        else if (l.type == dvd::LinkType::Rand && u.start >= 0)
            add (l.target, u.slot, u.value * env * l.amount * 63.5f);
    }
    if (envelopes)
        engine.setLinks (links);

    for (size_t v = 0; v < off.size(); ++v)
    {
        if (on[v] || moveOn[v]) // once more after the last move is gone
            applyVoice (static_cast<int> (v));
        moveOn[v] = on[v];
    }
    applyMaster(); // does nothing if no value changed
}

namespace
{
    // "v3_syn1" -> voice 2, slot 0; slots after the machine's knobs are the chain
    bool parseMoveId (const juce::String& id, int& voice, int& slot)
    {
        voice = id.substring (1).getIntValue() - 1;
        for (int i = 0; i < Moves::kSlots; ++i) // the whole kit's own knobs
            if (DvdDrumProcessor::moveId (dvd::kNumVoices * Moves::kSlots + i) == id && id.isNotEmpty())
            {
                voice = dvd::kNumVoices;
                slot = i;
                return true;
            }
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
    if (v >= dvd::kNumVoices)
        return slot < kNumGlobals ? globalId (slot) : juce::String();
    return slot < dvd::kNumSynParams ? synId (v, slot) : chainId (v, slot - dvd::kNumSynParams);
}

float DvdDrumProcessor::moveOffsetInUnits (int target, float offset) const
{
    if (target / Moves::kSlots < dvd::kNumVoices)
        return offset;
    const auto& r = globalRanges[static_cast<size_t> (juce::jlimit (0, kNumGlobals - 1, target % Moves::kSlots))];
    return offset * (r.end - r.start) / 127.0f;
}

bool DvdDrumProcessor::recordMove (const juce::String& id, float value, int bars)
{
    int v = 0, slot = 0;
    if (! parseMoveId (id, v, slot))
        return false;
    if (v == dvd::kNumVoices)
    {
        const auto& r = globalRanges[static_cast<size_t> (slot)];
        value = (value - r.start) / (r.end - r.start) * 127.0f;
    }
    return moves.record (v, slot, value, bars);
}

bool DvdDrumProcessor::setLfo (const juce::String& id, int source, float depth, int rate)
{
    int v = 0, slot = 0;
    if (! parseMoveId (id, v, slot))
        return false;
    if (std::abs (depth) < 0.5f) // no depth = no LFO; a recorded move stays
    {
        lfos.clear (v, slot);
        return true;
    }
    return lfos.set (v * Moves::kSlots + slot, source, depth, rate);
}

void DvdDrumProcessor::forget (int voice, int slot)
{
    std::vector<Forgotten> all;
    for (int s = 0; s < Moves::kSlots; ++s)
    {
        if (slot >= 0 && s != slot)
            continue;
        const int target = voice * Moves::kSlots + s, m = moves.find (target), l = lfos.find (target);
        if (m < 0 && l < 0)
            continue;
        Forgotten f;
        f.target = target;
        if (m >= 0)
        {
            f.bars = moves.bars (m);
            for (int i = 0; i < Moves::kCells; ++i)
                f.cells[static_cast<size_t> (i)] = static_cast<int16_t> (moves.cell (m, i));
        }
        if (l >= 0)
        {
            f.source = lfos.source (l);
            f.depth = lfos.depth (l);
            f.rate = lfos.rate (l);
        }
        all.push_back (f);
    }
    if (all.empty())
        return;
    forgotten.push_back (std::move (all));
    if (forgotten.size() > 20)
        forgotten.erase (forgotten.begin());
    moves.clear (voice, slot);
    lfos.clear (voice, slot);
}

void DvdDrumProcessor::clearMove (const juce::String& id)
{
    int v = 0, slot = 0;
    if (parseMoveId (id, v, slot))
        forget (v, slot);
}

void DvdDrumProcessor::clearMoves (int voice)
{
    if (voice >= 0 && voice < Moves::kGroups)
        forget (voice, -1);
}

bool DvdDrumProcessor::restoreMove()
{
    if (forgotten.empty())
        return false;
    for (const auto& f : forgotten.back())
    {
        if (f.bars > 0)
        {
            const int lane = moves.find (f.target);
            moves.restore (lane >= 0 ? lane : moves.find (-1), f.target, f.bars, f.cells);
        }
        if (f.source >= 0)
            lfos.set (f.target, f.source, f.depth, f.rate);
    }
    forgotten.pop_back();
    return true;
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
    lfos.clear (voice, -1, true);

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

juce::AudioBuffer<float> DvdDrumProcessor::renderHit (int voice) const
{
    voice = juce::jlimit (0, dvd::kNumVoices - 1, voice);
    const auto v = static_cast<size_t> (voice);
    auto one = std::make_unique<dvd::Engine>();
    one->prepare (sampleRateHz);
    one->setSample (voice, samples[v].get());
    one->setVoiceParams (voice, paramsOf (voice, false));
    juce::AudioBuffer<float> all (dvd::kNumVoices * 2, kChunk), out (2, static_cast<int> (sampleRateHz * 12.0));
    out.clear();
    dvd::Engine::VoiceOuts outs;
    for (int c = 0; c < all.getNumChannels(); ++c)
        outs.channels[static_cast<size_t> (c)] = all.getWritePointer (c);
    std::array<float, kChunk> l {}, r {};
    one->triggerVoice (voice, juce::jmax (0.05f, lastVelocity[v].load()));
    int end = 0;
    for (int at = 0; at + kChunk <= out.getNumSamples(); at += kChunk)
    {
        one->render (l.data(), r.data(), kChunk, &outs);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, at, all, voice * 2 + c, 0, kChunk);
        if (out.getMagnitude (at, kChunk) > 1.0e-4f) // -80 dB
            end = at + kChunk;
        else if (at - end > static_cast<int> (sampleRateHz)) // a second of silence: over, also for echoes
            break;
    }
    out.setSize (2, end, true);
    return out;
}

juce::File DvdDrumProcessor::exportVoice (int voice, int bars)
{
    auto audio = bars > 0 ? capture.read (voice, bars) : renderHit (voice);
    if (audio.getNumSamples() == 0)
        return {};
    const int fade = juce::jmin (64, audio.getNumSamples()); // ends without a click
    audio.applyGainRamp (audio.getNumSamples() - fade, fade, 1.0f, 0.0f);
    if (audio.getMagnitude (0, 1) > 0.001f) // the bar line cuts into a tail
        audio.applyGainRamp (0, juce::jmin (16, audio.getNumSamples()), 0.0f, 1.0f);

    const auto folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("dvd.drum");
    if (! folder.createDirectory())
        return {};
    juce::String name = juce::String (dvd::makeKit (currentKit).name) + " " + dvd::roleName (voice);
    name << (bars > 0 ? " " + juce::String (bars) + (bars == 1 ? " bar " : " bars ") + juce::String (juce::roundToInt (songBpm.load())) + " bpm" : juce::String (" hit"));
    const auto file = folder.getNonexistentChildFile (name, ".wav", false);
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return {};
    auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (sampleRateHz).withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
        return {};
    return file;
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
    {
        moves.clear (v, -1, true);
        lfos.clear (v, -1, true);
    }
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
        for (const auto& [id, plain] : { std::pair<const char*, float> { "pt_knob", 0.0f }, { "pt_every", 1.0f }, { "pt_chance", 1.0f }, { "pt_delay", 0.0f }, { "pt_len", 0.0f }, { "pt_curve", 0.5f } })
            set (id + n, plain);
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
    juce::ValueTree lfoTree ("LFOS");
    for (int l = 0; l < Lfos::kLanes; ++l)
        if (lfos.target (l) >= 0)
            lfoTree.appendChild (juce::ValueTree ("L", { { "id", moveId (lfos.target (l)) }, { "source", lfos.source (l) }, { "depth", lfos.depth (l) }, { "rate", lfos.rate (l) } }), nullptr);
    tree.removeChild (tree.getChildWithName ("LFOS"), nullptr);
    tree.appendChild (lfoTree, nullptr);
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
            lfos.clearAll();
            const auto lfoTree = tree.getChildWithName ("LFOS");
            for (const auto& e : lfoTree)
                setLfo (e.getProperty ("id").toString(), static_cast<int> (e.getProperty ("source")), static_cast<float> (e.getProperty ("depth")), static_cast<int> (e.getProperty ("rate")));
            tree.removeChild (lfoTree, nullptr);
            forgotten.clear();
            setMutes (static_cast<int> (tree.getProperty ("mutes", 0)), static_cast<int> (tree.getProperty ("solos", 0)));
            currentKit = juce::jlimit (0, dvd::kNumKits - 1, static_cast<int> (tree.getProperty ("kit", 0)));
            for (const char* id : { "life", "dna", "hat_cut" }) // projects from before these stay exactly as they were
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
