#include "dvd/Params.h"

#include "dvd/Common.h"

#include <cctype>
#include <initializer_list>
#include <utility>

namespace dvd
{
namespace
{
    const std::array<MachineInfo, kNumMachines> kMachines { {
        { "off", "OFF", { "", "", "", "", "", "", "", "" }, { 0, 0, 0, 0, 0, 0, 0, 0 }, -1, -1, -1 },
        { "gnd-sin", "GND SIN", { "PTCH", "DEC", "RAMP", "RDEC", "", "", "", "" }, { 48, 40, 0, 40, 0, 0, 0, 0 }, 0, 1, 2 },
        { "gnd-noise", "GND NOISE", { "TONE", "DEC", "", "", "", "", "", "" }, { 127, 30, 0, 0, 0, 0, 0, 0 }, 0, 1, -1 },
        { "gnd-imp", "GND IMP", { "LEN", "", "", "", "", "", "", "" }, { 0, 0, 0, 0, 0, 0, 0, 0 }, -1, -1, 0 },
        { "pulse-bd", "PULSE BD", { "PTCH", "DEC", "RAMP", "RDEC", "STRT", "NOIS", "HARM", "CLIP" }, { 40, 64, 64, 64, 0, 20, 0, 16 }, 0, 1, 2 },
        { "deep-bd", "DEEP BD", { "PTCH", "DEC", "BEND", "BTIM", "HOLD", "DRIV", "CLIK", "TONE" }, { 39, 60, 78, 88, 50, 50, 10, 100 }, 0, 1, 2 },
        { "metal", "METAL", { "PTCH", "DEC", "RATI", "INDX", "IDEC", "FDBK", "SPRD", "SWEP" }, { 70, 40, 53, 60, 40, 20, 0, 64 }, 0, 1, 3 },
        { "skin", "SKIN", { "PTCH", "DEC", "STRK", "POS", "BEND", "DAMP", "INHR", "BUZZ" }, { 40, 55, 80, 40, 30, 60, 0, 0 }, 0, 1, 4 },
        { "boom", "BOOM", { "PTCH", "DEC", "SLID", "ACNT", "TONE", "HOLD", "DRIV", "CLIK" }, { 30, 90, 40, 50, 90, 20, 30, 20 }, 0, 1, 2 },
        { "six", "SIX", { "PTCH", "DEC", "TONE", "BPF", "SPRD", "METL", "CHOK", "DRIV" }, { 64, 40, 90, 80, 40, 90, 0, 0 }, 0, 1, 5 },
        { "cym", "CYM", { "PTCH", "DEC", "BELL", "SPRD", "SHIM", "TONE", "CHOK", "DRIV" }, { 64, 100, 40, 60, 50, 80, 0, 0 }, 0, 1, 4 },
        { "clap", "CLAP", { "TONE", "DEC", "GAP", "CNT", "SPRD", "ROOM", "NOIS", "DRIV" }, { 64, 50, 50, 64, 40, 60, 60, 0 }, 0, 1, 2 },
        { "chip", "CHIP", { "PTCH", "DEC", "PWM", "WAVE", "ARP", "SPD", "RING", "FILT" }, { 64, 50, 40, 0, 60, 64, 0, 110 }, 0, 1, 2 },
        { "circuit", "CIRCUIT", { "PTCH", "DEC", "RES", "PENV", "PDEC", "EXC", "DRIV", "PROF" }, { 40, 60, 118, 70, 40, 30, 40, 64 }, 0, 1, 3 },
    } };

    // Variants per machine, in MachineType order. Empty strings end the list.
    const std::array<std::array<const char*, kMaxVariants>, kNumMachines> kVariants { {
        { "-" }, { "-" }, { "-" }, { "-" }, { "-" },
        { "ANALOG", "SOFT", "RISE", "EURO", "SUB" },
        { "FM", "COWBELL", "TONG", "TICK" },
        { "TOM", "SNARE", "CONGA", "BONGO", "TABLA", "TIMPANI", "FRAME", "SYNTH" },
        { "SUB", "LONG" },
        { "CLOSED", "PEDAL", "OPEN" },
        { "RIDE", "CRASH", "CHINA", "SPLASH", "BELL" },
        { "CLAP", "SNAP", "CROWD" },
        { "ARP", "ZAP", "BASS" },
        { "KICK", "TOM", "ZAP", "PING" },
    } };

    const std::array<ChainParamInfo, kNumChainParams> kChain { {
        { "amd", "AMD", 0.0f },
        { "amf", "AMF", 64.0f },
        { "eqf", "EQF", 64.0f },
        { "eqg", "EQG", 64.0f },
        { "fltf", "FLTF", 0.0f },
        { "fltw", "FLTW", 127.0f },
        { "fltq", "FLTQ", 0.0f },
        { "srr", "SRR", 0.0f },
        { "dist", "DIST", 0.0f },
        { "vol", "VOL", 100.0f },
        { "pan", "PAN", 64.0f },
        { "fx1t", "FX1 TYPE", 0.0f },
        { "fx1a", "FX1 A", 64.0f },
        { "fx1b", "FX1 B", 64.0f },
        { "fx2t", "FX2 TYPE", 0.0f },
        { "fx2a", "FX2 A", 64.0f },
        { "fx2b", "FX2 B", 64.0f },
    } };

    const std::array<const char*, kNumFxTypes> kFxNames { "OFF", "DRIVE", "FUZZ", "FOLD", "CRUSH", "COMB", "RING", "ECHO", "XMOD" };

    bool equalsIgnoreCase (std::string_view a, std::string_view b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::tolower (static_cast<unsigned char> (a[i])) != std::tolower (static_cast<unsigned char> (b[i])))
                return false;
        return true;
    }
} // namespace

const MachineInfo& machineInfo (MachineType type)
{
    const int i = static_cast<int> (type);
    return kMachines[static_cast<size_t> ((i >= 0 && i < kNumMachines) ? i : 0)];
}

bool machineFromId (std::string_view id, MachineType& out)
{
    for (int i = 0; i < kNumMachines; ++i)
    {
        if (equalsIgnoreCase (id, kMachines[static_cast<size_t> (i)].id))
        {
            out = static_cast<MachineType> (i);
            return true;
        }
    }
    return false;
}

FxType fxTypeFromValue (float v127)
{
    const int i = static_cast<int> (clampf (v127, 0.0f, 127.0f) * static_cast<float> (kNumFxTypes) / 128.0f);
    return static_cast<FxType> (std::min (i, kNumFxTypes - 1));
}

float fxTypeToValue (FxType type)
{
    return std::floor ((static_cast<float> (type) + 0.5f) * 128.0f / static_cast<float> (kNumFxTypes));
}

const char* fxTypeName (FxType type)
{
    const int i = static_cast<int> (type);
    return kFxNames[static_cast<size_t> ((i >= 0 && i < kNumFxTypes) ? i : 0)];
}

bool fxTypeFromName (std::string_view name, FxType& out)
{
    for (int i = 0; i < kNumFxTypes; ++i)
    {
        if (equalsIgnoreCase (name, kFxNames[static_cast<size_t> (i)]))
        {
            out = static_cast<FxType> (i);
            return true;
        }
    }
    return false;
}

int numVariants (MachineType type)
{
    const auto& v = kVariants[static_cast<size_t> (std::clamp (static_cast<int> (type), 0, kNumMachines - 1))];
    int n = 0;
    while (n < kMaxVariants && v[static_cast<size_t> (n)] != nullptr && *v[static_cast<size_t> (n)] != '\0')
        ++n;
    return std::max (1, n);
}

const char* variantName (MachineType type, int variant)
{
    const int n = numVariants (type);
    const int i = std::clamp (variant, 0, n - 1);
    const char* name = kVariants[static_cast<size_t> (std::clamp (static_cast<int> (type), 0, kNumMachines - 1))][static_cast<size_t> (i)];
    return name != nullptr ? name : "-";
}

bool variantFromName (MachineType type, std::string_view name, int& out)
{
    for (int i = 0; i < numVariants (type); ++i)
    {
        if (equalsIgnoreCase (name, variantName (type, i)))
        {
            out = i;
            return true;
        }
    }
    return false;
}

const ChainParamInfo& chainParamInfo (ChainParam p)
{
    return kChain[static_cast<size_t> (p)];
}

VoiceParams::VoiceParams()
{
    for (int i = 0; i < kNumChainParams; ++i)
        chain[static_cast<size_t> (i)] = kChain[static_cast<size_t> (i)].defaultValue;
    setMachine (MachineType::PulseKick);
}

void VoiceParams::setMachine (MachineType type)
{
    machine = type;
    variant = 0;
    syn = machineInfo (type).defaults;
}

bool VoiceParams::operator== (const VoiceParams& other) const
{
    return machine == other.machine && variant == other.variant && syn == other.syn && chain == other.chain;
}

bool setParamByName (VoiceParams& params, std::string_view key, float value)
{
    for (int i = 0; i < kNumChainParams; ++i)
    {
        if (equalsIgnoreCase (key, kChain[static_cast<size_t> (i)].id))
        {
            params.chain[static_cast<size_t> (i)] = value;
            return true;
        }
    }

    if (key.size() == 4 && equalsIgnoreCase (key.substr (0, 3), "syn") && key[3] >= '1' && key[3] <= '8')
    {
        params.syn[static_cast<size_t> (key[3] - '1')] = value;
        return true;
    }

    const auto& info = machineInfo (params.machine);
    for (int i = 0; i < kNumSynParams; ++i)
    {
        const std::string_view name = info.paramNames[static_cast<size_t> (i)];
        if (! name.empty() && equalsIgnoreCase (key, name))
        {
            params.syn[static_cast<size_t> (i)] = value;
            return true;
        }
    }
    return false;
}

std::array<VoiceParams, kNumVoices> defaultKit()
{
    // The CLASSIC kit: a straight, classic drum machine kit, no links, nothing in the way.
    std::array<VoiceParams, kNumVoices> kit;
    auto set = [&kit] (int v, MachineType m, int variant, std::initializer_list<std::pair<const char*, float>> values) {
        auto& p = kit[static_cast<size_t> (v)];
        p.setMachine (m);
        p.variant = variant;
        for (const auto& kv : values)
            setParamByName (p, kv.first, kv.second);
    };

    set (0, MachineType::DeepKick, 0, {});
    set (1, MachineType::PulseKick, 0, { { "ptch", 46 }, { "dec", 45 }, { "vol", 90 } });
    set (2, MachineType::Boom, 0, { { "vol", 85 } });
    set (3, MachineType::Skin, 1, { { "ptch", 62 }, { "dec", 40 }, { "strk", 110 }, { "pos", 70 }, { "buzz", 80 }, { "vol", 90 } });
    set (4, MachineType::Clap, 0, { { "vol", 85 } });
    set (5, MachineType::Skin, 0, { { "ptch", 32 }, { "dec", 60 }, { "bend", 40 } });
    set (6, MachineType::Skin, 2, { { "ptch", 60 }, { "dec", 35 }, { "strk", 100 }, { "vol", 85 } });
    set (7, MachineType::Skin, 4, { { "ptch", 52 }, { "dec", 50 }, { "bend", 90 }, { "vol", 85 } });
    set (8, MachineType::Six, 0, { { "vol", 75 } });
    set (9, MachineType::Six, 2, { { "vol", 70 } });
    set (10, MachineType::Cym, 0, { { "vol", 70 } });
    set (11, MachineType::Cym, 1, { { "vol", 70 } });
    set (12, MachineType::Cym, 2, { { "vol", 65 } });
    set (13, MachineType::Metal, 1, { { "ptch", 75 }, { "dec", 45 }, { "indx", 14 }, { "vol", 80 } });
    set (14, MachineType::Chip, 0, { { "vol", 70 } });
    set (15, MachineType::GndImpulse, 0, { { "len", 2 }, { "fltf", 70 }, { "fltw", 12 }, { "fltq", 115 }, { "vol", 55 } });
    return kit;
}

Kit makeKit (int index)
{
    Kit kit;
    kit.voices = defaultKit();
    if (index != 1)
    {
        kit.name = "CLASSIC";
        return kit;
    }

    // MODULAR SWAMP: analog-ish voices wired together. Kicks duck the low end, the snare pings the
    // impulse, the closed hat chokes the open hat, clap -> metal -> chip is a trigger chain; TWIST is on.
    kit.name = "MODULAR SWAMP";
    auto set = [&kit] (int v, MachineType m, int variant, std::initializer_list<std::pair<const char*, float>> values) {
        auto& p = kit.voices[static_cast<size_t> (v)];
        p.setMachine (m);
        p.variant = variant;
        for (const auto& kv : values)
            setParamByName (p, kv.first, kv.second);
    };
    set (0, MachineType::Circuit, 0, {});
    set (1, MachineType::DeepKick, 0, { { "vol", 85 } });
    set (2, MachineType::Boom, 0, { { "vol", 80 } });
    set (5, MachineType::Circuit, 1, {});
    set (6, MachineType::Metal, 0, { { "vol", 70 } });
    set (7, MachineType::Chip, 0, { { "vol", 60 } });
    kit.links = { { 0, 2, 3, 0.8f }, { 1, 2, 3, 0.7f }, { 0, 14, 3, 0.6f }, { 3, 15, 1, 0.8f },
                  { 8, 9, 2, 1.0f }, { 4, 13, 1, 0.5f }, { 13, 14, 1, 0.6f } };
    kit.twistOn = { true, true, true, true, false, true };
    kit.twistDepth = { 4, 3, 3, 4, 3, 2 };
    return kit;
}

} // namespace dvd
