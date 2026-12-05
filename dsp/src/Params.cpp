#include <string>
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
        { "deep-bd", "DEEP BD", { "PTCH", "DEC", "BEND", "BTIM", "HOLD", "DRIV", "CLIK", "TONE" }, { 39, 60, 78, 88, 50, 24, 10, 100 }, 0, 1, 2 },
        { "metal", "METAL", { "PTCH", "DEC", "RATI", "INDX", "IDEC", "FDBK", "SPRD", "SWEP" }, { 70, 40, 53, 60, 40, 20, 0, 64 }, 0, 1, 3 },
        { "skin", "SKIN", { "PTCH", "DEC", "STRK", "POS", "BEND", "DAMP", "INHR", "BUZZ" }, { 40, 55, 80, 40, 30, 60, 0, 0 }, 0, 1, 4 },
        { "boom", "BOOM", { "PTCH", "DEC", "SLID", "ACNT", "TONE", "HOLD", "DRIV", "CLIK" }, { 30, 90, 40, 50, 90, 20, 14, 20 }, 0, 1, 2 },
        { "six", "SIX", { "PTCH", "DEC", "TONE", "BPF", "SPRD", "METL", "CHOK", "DRIV" }, { 64, 40, 90, 80, 40, 90, 0, 0 }, 0, 1, 5 },
        { "cym", "CYM", { "PTCH", "DEC", "BELL", "SPRD", "SHIM", "TONE", "CHOK", "DRIV" }, { 64, 100, 40, 60, 50, 80, 0, 0 }, 0, 1, 4 },
        { "clap", "CLAP", { "TONE", "DEC", "GAP", "CNT", "SPRD", "ROOM", "NOIS", "DRIV" }, { 64, 50, 50, 64, 40, 60, 60, 0 }, 0, 1, 2 },
        { "chip", "CHIP", { "PTCH", "DEC", "PWM", "WAVE", "ARP", "SPD", "RING", "FILT" }, { 64, 50, 40, 0, 60, 64, 0, 110 }, 0, 1, 2 },
        { "circuit", "CIRCUIT", { "PTCH", "DEC", "RES", "PENV", "PDEC", "EXC", "DRIV", "PROF" }, { 40, 60, 118, 70, 40, 30, 20, 64 }, 0, 1, 3 },
        { "tin", "TIN", { "PTCH", "DEC", "TONE", "BPF", "", "BITS", "CHOK", "DRIV" }, { 64, 40, 90, 80, 0, 90, 0, 0 }, 0, 1, 5 },
        { "sample", "SAMPLE", { "PTCH", "DEC", "STRT", "LEN", "TONE", "BITS", "", "DRIV" }, { 64, 127, 0, 127, 127, 127, 0, 0 }, 0, 1, 2 },
    } };

    // Variants per machine, in MachineType order. Empty strings end the list.
    const std::array<std::array<const char*, kMaxVariants>, kNumMachines> kVariants { {
        { "-" }, { "-" }, { "-" }, { "-" }, { "-" },
        { "ANALOG", "SOFT", "RISE", "EURO", "SUB", "CL" },
        { "FM", "COWBELL", "TONG", "TICK" },
        { "TOM", "SNARE", "CONGA", "BONGO", "TABLA", "TIMPANI", "FRAME", "SYNTH" },
        { "SUB", "LONG" },
        { "CLOSED", "PEDAL", "OPEN", "CL CLOSED", "CL OPEN" },
        { "RIDE", "CRASH", "BELL", "CL RIDE", "CL CRASH" },
        { "CLAP", "SNAP", "CROWD" },
        { "ARP", "ZAP", "BASS" },
        { "KICK", "TOM", "ZAP", "PING" },
        { "CLOSED", "OPEN" },
        { "FORWARD", "REVERSE" },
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

namespace
{
// Kits are written in the older 16-voice layout and folded into 12 voices (see kKeep).
constexpr int kBuild = 16;
struct KitBuild
{
    const char* name = "";
    std::array<VoiceParams, kBuild> voices;
    std::vector<KitLink> links;
    std::array<bool, 6> twistOn {};
    std::array<int, 6> twistDepth { 4, 5, 3, 4, 3, 2 };
    int masterMode = 0;
    int badKeys = 0;
};
// which of the 16 build voices survive, in their new order: A kick, sub, snare | B clap, tom, tabla | C hat, open, ride | D crash, bell, chip
constexpr std::array<int, kNumVoices> kKeep { 0, 2, 3, 4, 5, 7, 8, 9, 10, 11, 13, 14 };

std::array<VoiceParams, kBuild> defaultKit16()
{
    // The CLASSIC kit: a straight, classic drum machine kit, no links, nothing in the way.
    std::array<VoiceParams, kBuild> kit;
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

KitBuild makeKit16 (int index)
{
    // Banks keep their roles in every kit: A low end, B skins/claps, C hats/cymbals, D metal and bits.
    KitBuild kit;
    kit.voices = defaultKit16();
    auto set = [&kit] (int v, MachineType m, int variant, std::initializer_list<std::pair<const char*, float>> values) {
        auto& p = kit.voices[static_cast<size_t> (v)];
        p.setMachine (m);
        p.variant = variant;
        for (const auto& kv : values)
            kit.badKeys += setParamByName (p, kv.first, kv.second) ? 0 : 1;
    };
    auto tweak = [&kit] (int v, std::initializer_list<std::pair<const char*, float>> values) {
        for (const auto& kv : values)
            kit.badKeys += setParamByName (kit.voices[static_cast<size_t> (v)], kv.first, kv.second) ? 0 : 1;
    };
    // FX slot (1 or 2) with a type and its A/B values
    auto fx = [&kit] (int v, int slot, FxType type, float a, float b) {
        auto& p = kit.voices[static_cast<size_t> (v)];
        const float t = (static_cast<float> (type) + 0.5f) * 128.0f / static_cast<float> (kNumFxTypes);
        setParamByName (p, slot == 1 ? "fx1t" : "fx2t", t);
        setParamByName (p, slot == 1 ? "fx1a" : "fx2a", a);
        setParamByName (p, slot == 1 ? "fx1b" : "fx2b", b);
    };
    auto twist = [&kit] (std::array<bool, 6> on, std::array<int, 6> depth) { kit.twistOn = on; kit.twistDepth = depth; };
    constexpr int TRIG = 1, CHOKE = 2, DUCK = 3, XMOD = 4, FM = 5, SYNC = 6, LFO = 7, STEAL = 8;
    using M = MachineType;

    switch (index)
    {
        default:
        case 0: // straight, classic drum machine kit: no links, nothing in the way
            kit.name = "CLASSIC";
            break;

        case 1: // analog-ish voices wired together, TWIST on
            kit.name = "MODULAR SWAMP";
            set (0, M::Circuit, 0, {});
            set (1, M::DeepKick, 0, { { "vol", 85 } });
            set (2, M::Boom, 0, { { "vol", 80 } });
            set (5, M::Circuit, 1, {});
            set (6, M::Metal, 0, { { "vol", 70 } });
            set (7, M::Chip, 0, { { "vol", 60 } });
            kit.links = { { 0, 2, DUCK, 0.8f }, { 1, 2, DUCK, 0.7f }, { 0, 14, DUCK, 0.6f }, { 3, 15, TRIG, 0.8f },
                          { 8, 9, CHOKE, 1.0f }, { 4, 13, TRIG, 0.5f }, { 13, 14, TRIG, 0.6f } };
            twist ({ true, true, true, true, false, true }, { 4, 3, 3, 4, 3, 2 });
            break;

        case 2: // everything pinged through the ladder
            kit.name = "CIRCUIT LAB";
            set (0, M::Circuit, 0, { { "ptch", 34 }, { "dec", 70 }, { "res", 120 } });
            set (1, M::Circuit, 0, { { "ptch", 50 }, { "dec", 45 }, { "driv", 80 } });
            set (2, M::Circuit, 3, { { "ptch", 30 }, { "dec", 90 } });
            set (5, M::Circuit, 1, { { "ptch", 44 } });
            set (6, M::Circuit, 1, { { "ptch", 62 }, { "dec", 40 } });
            set (7, M::Circuit, 2, { { "ptch", 70 } });
            set (15, M::Circuit, 3, { { "ptch", 96 }, { "dec", 30 }, { "vol", 70 } });
            kit.links = { { 0, 2, DUCK, 0.7f }, { 7, 15, SYNC, 1.0f }, { 5, 6, FM, 0.3f } };
            kit.masterMode = 7; // IRON
            break;

        case 3: // long kicks, rumble, tight hats
            kit.name = "DEEP TECHNO";
            set (0, M::DeepKick, 4, { { "ptch", 30 }, { "dec", 80 }, { "driv", 70 } });
            set (1, M::DeepKick, 0, { { "ptch", 36 }, { "dec", 50 } });
            set (2, M::Boom, 1, { { "ptch", 26 }, { "dec", 110 }, { "vol", 75 } });
            fx (2, 2, FxType::Echo, 70, 90);
            set (3, M::Skin, 7, { { "ptch", 60 }, { "dec", 30 }, { "buzz", 70 } });
            tweak (8, { { "dec", 25 }, { "vol", 70 } });
            kit.links = { { 0, 2, DUCK, 1.0f }, { 0, 9, DUCK, 0.5f }, { 8, 9, CHOKE, 1.0f } };
            twist ({ false, false, true, true, false, false }, { 3, 3, 2, 5, 3, 2 });
            kit.masterMode = 2; // CONSOLE
            break;

        case 4: // punchy synthetic kit with a zap and a cowbell
            kit.name = "ELECTRO 82";
            set (0, M::PulseKick, 0, { { "ptch", 42 }, { "dec", 70 }, { "clip", 50 } });
            set (3, M::Skin, 7, { { "ptch", 70 }, { "buzz", 100 }, { "damp", 50 } });
            set (4, M::Clap, 0, { { "room", 80 } });
            set (7, M::Chip, 1, { { "vol", 70 } });
            set (13, M::Metal, 1, { { "ptch", 80 }, { "vol", 75 } });
            kit.links = { { 3, 4, TRIG, 0.6f }, { 8, 9, CHOKE, 1.0f } };
            twist ({ true, false, false, false, false, false }, { 5, 3, 3, 3, 3, 2 });
            kit.masterMode = 1; // TAPE
            break;

        case 5: // chip voices through crushers
            kit.name = "BIT CRUSH";
            set (0, M::Chip, 2, { { "ptch", 30 }, { "dec", 60 } });
            set (3, M::Chip, 1, { { "ptch", 70 } });
            set (6, M::Chip, 0, { { "arp", 90 } });
            set (12, M::Chip, 0, { { "ptch", 90 }, { "wave", 100 } });
            for (int v : { 3, 4, 8, 9 })
                fx (v, 1, FxType::Crush, 90, 60);
            kit.links = { { 0, 3, SYNC, 1.0f }, { 8, 9, CHOKE, 1.0f } };
            twist ({ false, false, true, false, false, true }, { 3, 3, 5, 3, 3, 4 });
            kit.masterMode = 3; // BIT
            break;

        case 6: // FM metal and plates in a room
            kit.name = "METAL WORKS";
            set (6, M::Metal, 2, { { "ptch", 60 } });
            set (7, M::Metal, 3, { { "ptch", 90 } });
            set (12, M::Metal, 0, { { "ptch", 50 }, { "fdbk", 70 } });
            set (13, M::Metal, 1, {});
            set (14, M::Metal, 2, { { "ptch", 75 }, { "swep", 100 } });
            fx (14, 2, FxType::Comb, 60, 90);
            fx (12, 1, FxType::Ring, 50, 70);
            kit.links = { { 13, 14, FM, 0.5f }, { 6, 7, XMOD, 0.4f }, { 8, 9, CHOKE, 1.0f } };
            twist ({ false, true, false, false, false, false }, { 3, 4, 3, 3, 3, 2 });
            kit.masterMode = 4; // SPACE
            break;

        case 7: // hand drums that talk
            kit.name = "TALKING SKINS";
            set (4, M::Skin, 2, { { "ptch", 64 }, { "bend", 50 } });
            set (5, M::Skin, 3, { { "ptch", 72 } });
            set (6, M::Skin, 4, { { "ptch", 50 }, { "bend", 110 } });
            set (7, M::Skin, 6, { { "ptch", 48 } });
            set (2, M::Skin, 5, { { "ptch", 30 }, { "dec", 80 } });
            kit.links = { { 6, 4, FM, 0.25f }, { 5, 7, TRIG, 0.4f } };
            twist ({ false, false, false, true, false, false }, { 3, 3, 3, 6, 3, 2 });
            kit.masterMode = 1;
            break;

        case 8: // broken beats, voices jump around
            kit.name = "GLITCH HOP";
            set (3, M::Skin, 1, { { "ptch", 66 }, { "buzz", 90 } });
            fx (3, 2, FxType::Crush, 70, 40);
            fx (4, 1, FxType::Ring, 70, 60);
            set (15, M::GndImpulse, 0, { { "fltq", 120 } });
            kit.links = { { 4, 15, TRIG, 0.7f }, { 0, 4, DUCK, 0.5f } };
            twist ({ false, true, true, false, false, true }, { 3, 6, 4, 3, 3, 5 });
            kit.masterMode = 2;
            break;

        case 9: // echoes and space, wobbling hats
            kit.name = "DUB SPACE";
            fx (3, 2, FxType::Echo, 90, 100);
            fx (4, 2, FxType::Echo, 60, 80);
            set (7, M::Skin, 0, { { "ptch", 40 }, { "dec", 70 } });
            fx (7, 2, FxType::Echo, 100, 110);
            kit.links = { { 0, 8, LFO, 0.6f }, { 0, 9, LFO, 0.5f }, { 3, 7, STEAL, 0.5f } };
            twist ({ false, false, false, true, false, false }, { 3, 3, 3, 4, 3, 2 });
            kit.masterMode = 4;
            break;

        case 10: // folded, distorted, sagging
            kit.name = "IRON FACTORY";
            for (int v : { 0, 3, 4, 13 })
                fx (v, 1, FxType::Fold, 80, 70);
            set (14, M::Metal, 2, { { "ptch", 40 }, { "fdbk", 90 } });
            set (15, M::GndImpulse, 0, { { "fltf", 40 }, { "fltq", 125 }, { "dist", 90 } });
            kit.links = { { 0, 14, XMOD, 0.6f }, { 3, 15, TRIG, 1.0f } };
            twist ({ false, false, true, false, true, false }, { 3, 3, 4, 3, 2, 2 });
            kit.masterMode = 8; // FAULT
            break;

        case 11: // clicks and ticks, short decays
            kit.name = "MINIMAL CLICK";
            set (0, M::DeepKick, 1, { { "dec", 35 } });
            set (3, M::GndImpulse, 0, { { "len", 4 }, { "fltf", 80 }, { "fltq", 100 } });
            set (4, M::Metal, 3, { { "dec", 20 } });
            tweak (8, { { "dec", 15 } });
            set (12, M::GndImpulse, 0, { { "len", 1 }, { "fltf", 100 }, { "fltq", 90 } });
            kit.links = { { 8, 9, CHOKE, 1.0f } };
            twist ({ false, false, false, true, false, false }, { 3, 3, 3, 3, 3, 2 });
            kit.masterMode = 6; // PURE
            break;

        case 12: // subs and booms
            kit.name = "BOOM ROOM";
            set (0, M::DeepKick, 2, { { "ptch", 32 } });
            set (1, M::Boom, 0, { { "ptch", 28 }, { "dec", 100 } });
            set (2, M::Boom, 1, { { "ptch", 22 }, { "slid", 80 } });
            set (3, M::Skin, 1, {});
            kit.links = { { 0, 1, DUCK, 0.8f }, { 0, 2, DUCK, 0.8f }, { 1, 2, CHOKE, 1.0f } };
            kit.masterMode = 2;
            break;

        case 13: // soft kit, lots of ghost notes and fills
            kit.name = "GHOST GROOVE";
            set (3, M::Skin, 1, { { "strk", 60 }, { "buzz", 60 } });
            set (4, M::Clap, 1, {});
            tweak (8, { { "vol", 60 } });
            twist ({ true, false, false, true, false, false }, { 5, 3, 3, 7, 3, 2 });
            kit.masterMode = 1;
            break;

        case 14: // everything too loud
            kit.name = "RIOT";
            for (int v : { 0, 1, 3, 4, 8 })
                tweak (v, { { "dist", 80 } });
            fx (3, 1, FxType::Fuzz, 90, 80);
            kit.links = { { 0, 8, DUCK, 0.8f } };
            twist ({ false, false, true, false, false, true }, { 3, 3, 5, 3, 3, 4 });
            kit.masterMode = 5; // RIOT
            break;

        case 15: // a showcase for event links
            kit.name = "CHOKE CHAIN";
            kit.links = { { 8, 9, CHOKE, 1.0f }, { 9, 10, CHOKE, 1.0f }, { 10, 11, CHOKE, 1.0f }, { 11, 12, CHOKE, 1.0f },
                          { 0, 13, TRIG, 0.5f }, { 3, 4, TRIG, 0.7f }, { 4, 15, TRIG, 0.5f } };
            break;

        case 16: // voices modulating each other
            kit.name = "FM FOREST";
            set (6, M::Metal, 0, { { "ptch", 55 } });
            set (12, M::GndSine, 0, { { "ptch", 70 }, { "dec", 70 } });
            set (13, M::GndSine, 0, { { "ptch", 82 }, { "dec", 60 } });
            kit.links = { { 0, 12, FM, 0.6f }, { 12, 13, FM, 0.5f }, { 4, 6, FM, 0.4f }, { 13, 14, XMOD, 0.5f } };
            twist ({ false, true, false, false, false, false }, { 3, 3, 3, 3, 3, 2 });
            kit.masterMode = 4;
            break;

        case 17: // hard sync and ring mod everywhere
            kit.name = "SYNC STORM";
            set (12, M::Chip, 2, {});
            set (13, M::Circuit, 2, {});
            set (14, M::Chip, 1, {});
            kit.links = { { 0, 12, SYNC, 1.0f }, { 3, 13, SYNC, 1.0f }, { 8, 14, XMOD, 0.7f }, { 0, 14, SYNC, 1.0f } };
            twist ({ false, false, true, false, false, true }, { 3, 3, 4, 3, 3, 3 });
            kit.masterMode = 2;
            break;

        case 18: // warm toms, crowd clap, tape
            kit.name = "TAPE SOUL";
            set (0, M::DeepKick, 1, { { "dec", 55 } });
            set (3, M::Skin, 1, { { "ptch", 58 }, { "buzz", 60 }, { "strk", 80 } });
            set (4, M::Clap, 2, { { "room", 90 } });
            set (5, M::Skin, 0, { { "ptch", 28 }, { "dec", 70 } });
            set (6, M::Skin, 0, { { "ptch", 40 }, { "dec", 60 } });
            set (7, M::Skin, 0, { { "ptch", 52 }, { "dec", 55 } });
            twist ({ true, false, false, true, false, false }, { 4, 3, 3, 4, 3, 2 });
            kit.masterMode = 1;
            break;

        case 19: // arcade zaps and arps
            kit.name = "ZAP ARCADE";
            set (2, M::Chip, 1, { { "ptch", 50 } });
            set (6, M::Circuit, 2, { { "ptch", 80 } });
            set (7, M::Chip, 0, { { "arp", 110 } });
            set (12, M::Chip, 1, { { "ptch", 100 } });
            set (13, M::Chip, 0, { { "wave", 60 } });
            set (15, M::Circuit, 3, { { "ptch", 110 } });
            kit.links = { { 4, 7, TRIG, 0.5f }, { 12, 15, TRIG, 0.6f } };
            twist ({ false, true, true, false, false, false }, { 3, 4, 3, 3, 3, 2 });
            kit.masterMode = 3;
            break;

        case 21: // classic drum machine: CL kicks and cymbals, synthetic snare and toms, choked hats
            kit.name = "OLD SCHOOL";
            set (0, M::DeepKick, 5, { { "ptch", 40 }, { "dec", 55 }, { "bend", 70 }, { "btim", 30 }, { "clik", 70 }, { "driv", 40 } });
            set (1, M::DeepKick, 5, { { "ptch", 46 }, { "dec", 35 }, { "bend", 60 }, { "btim", 22 }, { "clik", 90 } });
            set (3, M::Skin, 7, { { "ptch", 64 }, { "dec", 35 }, { "strk", 90 }, { "buzz", 90 }, { "damp", 40 } });
            set (4, M::Clap, 0, { { "room", 60 } });
            set (5, M::Skin, 7, { { "ptch", 26 }, { "dec", 60 }, { "bend", 30 }, { "buzz", 10 }, { "damp", 10 } });
            set (6, M::Skin, 7, { { "ptch", 38 }, { "dec", 55 }, { "bend", 30 }, { "buzz", 10 }, { "damp", 10 } });
            set (7, M::Skin, 7, { { "ptch", 50 }, { "dec", 50 }, { "bend", 30 }, { "buzz", 10 }, { "damp", 10 } });
            set (8, M::Tin, 0, {});
            set (9, M::Tin, 1, {});
            set (10, M::Cym, 3, {});
            set (11, M::Cym, 4, {});
            set (12, M::Metal, 1, {});
            kit.links = { { 8, 9, CHOKE, 1.0f } };
            kit.masterMode = 2;
            break;

        case 20: // ring mod, crushed, overloaded
            kit.name = "BROKEN RADIO";
            for (int v : { 3, 8, 13 })
                tweak (v, { { "srr", 70 } });
            fx (4, 1, FxType::Ring, 90, 80);
            fx (9, 1, FxType::XMod, 20, 90);
            kit.links = { { 0, 3, XMOD, 0.5f }, { 3, 8, STEAL, 0.6f }, { 8, 13, XMOD, 0.6f } };
            twist ({ false, true, false, false, true, true }, { 3, 4, 3, 3, 2, 3 });
            kit.masterMode = 8;
            break;
        // ---- ELECTRO ----------------------------------------------------------------------------------
        case 22: // the classic electro box: long boomy kick, snappy snare, cowbell, choked hats
            kit.name = "ELECTRO BOOGIE";
            set (0, M::DeepKick, 5, { { "ptch", 34 }, { "dec", 95 }, { "bend", 60 }, { "btim", 40 }, { "clik", 60 } });
            set (2, M::Boom, 1, { { "ptch", 28 }, { "dec", 115 }, { "vol", 70 } });
            set (3, M::Skin, 7, { { "ptch", 70 }, { "dec", 30 }, { "buzz", 110 }, { "damp", 40 } });
            set (4, M::Clap, 0, { { "room", 40 }, { "dec", 40 } });
            set (5, M::Skin, 7, { { "ptch", 30 }, { "dec", 70 }, { "bend", 50 }, { "buzz", 0 } });
            set (7, M::Metal, 1, { { "ptch", 66 }, { "dec", 40 } });
            set (8, M::Six, 3, {});
            set (9, M::Six, 4, {});
            set (13, M::Metal, 3, { { "ptch", 90 }, { "dec", 20 } });
            set (14, M::Chip, 1, { { "ptch", 80 }, { "dec", 30 } });
            kit.links = { { 8, 9, CHOKE, 1.0f } };
            kit.masterMode = 2;
            break;
        case 23: // Detroit: dry machine funk, a zap lead, FM bell
            kit.name = "DETROIT WIRE";
            set (0, M::PulseKick, 0, { { "ptch", 38 }, { "dec", 60 }, { "clip", 40 }, { "harm", 20 } });
            set (2, M::Circuit, 0, { { "ptch", 30 }, { "dec", 80 }, { "res", 100 } });
            set (3, M::Circuit, 2, { { "ptch", 70 }, { "dec", 25 } });
            set (4, M::Clap, 1, { { "tone", 80 } });
            set (5, M::Circuit, 1, { { "ptch", 46 } });
            set (7, M::Chip, 0, { { "arp", 90 }, { "spd", 80 } });
            set (13, M::Metal, 0, { { "ptch", 74 }, { "indx", 80 }, { "dec", 50 } });
            set (14, M::Chip, 1, { { "ptch", 100 } });
            kit.links = { { 0, 2, DUCK, 0.7f }, { 3, 14, TRIG, 0.4f } };
            twist ({ false, false, true, false, false, false }, { 4, 3, 3, 3, 3, 2 });
            kit.masterMode = 1;
            break;
        case 24: // Miami bass: a sub kick that rings, rattling hats
            kit.name = "MIAMI BASS";
            set (0, M::DeepKick, 4, { { "ptch", 26 }, { "dec", 120 }, { "hold", 70 } });
            set (2, M::Boom, 1, { { "ptch", 22 }, { "dec", 127 }, { "slid", 80 } });
            set (3, M::Skin, 7, { { "ptch", 76 }, { "dec", 25 }, { "buzz", 120 } });
            set (4, M::Clap, 0, { { "room", 30 }, { "cnt", 90 } });
            set (8, M::Tin, 0, {});
            set (9, M::Tin, 1, {});
            set (14, M::Chip, 1, { { "ptch", 60 }, { "dec", 70 } });
            kit.links = { { 8, 9, CHOKE, 1.0f }, { 0, 2, CHOKE, 1.0f } };
            kit.masterMode = 5;
            break;
        // ---- IDM ---------------------------------------------------------------------------------------
        case 25: // shards: ticks, pings and crushed impulses, voices clocking each other
            kit.name = "IDM SHARDS";
            set (0, M::Circuit, 0, { { "ptch", 34 }, { "dec", 40 }, { "res", 120 }, { "penv", 110 } });
            set (2, M::GndImpulse, 0, { { "len", 3 }, { "fltf", 90 }, { "fltq", 120 } });
            set (3, M::Metal, 3, { { "ptch", 100 }, { "dec", 15 } });
            set (4, M::GndNoise, 0, { { "tone", 110 }, { "dec", 15 }, { "srr", 60 } });
            set (5, M::Circuit, 3, { { "ptch", 90 }, { "dec", 20 } });
            set (7, M::Metal, 2, { { "ptch", 60 }, { "dec", 30 } });
            set (8, M::Tin, 0, { { "bits", 30 } });
            set (13, M::Chip, 0, { { "arp", 120 }, { "spd", 120 }, { "dec", 20 } });
            set (14, M::Chip, 1, { { "ptch", 110 }, { "dec", 15 } });
            fx (3, 1, FxType::Crush, 90, 70);
            kit.links = { { 0, 5, SYNC, 1.0f }, { 3, 13, XMOD, 0.5f }, { 7, 14, TRIG, 0.5f } };
            twist ({ false, true, false, false, false, true }, { 3, 6, 3, 3, 3, 4 });
            kit.masterMode = 3;
            break;
        case 26: // glass: FM tongs, frame drum, bells in a room
            kit.name = "IDM GLASS";
            set (0, M::DeepKick, 1, { { "ptch", 40 }, { "dec", 50 }, { "clik", 30 } });
            set (2, M::Skin, 6, { { "ptch", 50 }, { "dec", 70 }, { "inhr", 80 } });
            set (3, M::Metal, 2, { { "ptch", 80 }, { "dec", 40 }, { "indx", 70 } });
            set (4, M::Clap, 1, { { "tone", 100 } });
            set (5, M::Skin, 5, { { "ptch", 60 }, { "dec", 60 } });
            set (7, M::Metal, 0, { { "ptch", 96 }, { "dec", 70 }, { "ratI", 70 } });
            set (13, M::Metal, 0, { { "ptch", 60 }, { "dec", 90 }, { "indx", 40 } });
            set (14, M::Chip, 0, { { "arp", 60 }, { "filt", 70 } });
            fx (7, 1, FxType::Echo, 60, 70);
            kit.links = { { 3, 7, FM, 0.4f }, { 0, 13, LFO, 0.3f } };
            twist ({ false, false, false, true, false, false }, { 3, 3, 3, 4, 3, 2 });
            kit.masterMode = 4;
            break;
        case 27: // broken FM: everything modulates everything, a circuit bus that frays
            kit.name = "BROKEN FM";
            set (0, M::PulseKick, 0, { { "ptch", 44 }, { "dec", 45 }, { "harm", 60 } });
            set (2, M::Metal, 0, { { "ptch", 30 }, { "dec", 60 }, { "fdbk", 90 } });
            set (3, M::Skin, 7, { { "ptch", 64 }, { "buzz", 80 } });
            set (5, M::Metal, 2, { { "ptch", 50 }, { "fdbk", 60 } });
            set (7, M::Chip, 2, { { "ptch", 40 } });
            set (13, M::Metal, 3, { { "ptch", 110 }, { "dec", 10 } });
            kit.links = { { 0, 2, FM, 0.6f }, { 2, 5, FM, 0.5f }, { 5, 7, XMOD, 0.5f }, { 3, 13, SYNC, 1.0f } };
            twist ({ false, true, true, false, false, true }, { 3, 4, 3, 3, 3, 3 });
            kit.masterMode = 8;
            break;
        // ---- HOUSE -------------------------------------------------------------------------------------
        case 28: // deep house: soft round kick, roomy clap, congas, shaker
            kit.name = "DEEP HOUSE";
            set (0, M::DeepKick, 1, { { "ptch", 36 }, { "dec", 70 }, { "clik", 40 } });
            set (2, M::Boom, 0, { { "ptch", 30 }, { "dec", 80 }, { "vol", 65 } });
            set (3, M::Skin, 1, { { "ptch", 58 }, { "dec", 40 }, { "buzz", 60 } });
            set (4, M::Clap, 0, { { "room", 110 }, { "dec", 70 } });
            set (5, M::Skin, 2, { { "ptch", 54 }, { "dec", 45 } });
            set (7, M::GndNoise, 0, { { "tone", 100 }, { "dec", 12 }, { "vol", 60 } });
            set (8, M::Six, 3, { { "dec", 30 } });
            set (9, M::Six, 4, {});
            set (13, M::Metal, 1, { { "ptch", 70 }, { "vol", 60 } });
            kit.links = { { 8, 9, CHOKE, 1.0f }, { 0, 2, DUCK, 0.5f } };
            kit.masterMode = 1;
            break;
        case 29: // Chicago: punchy drum machine kick, claps, ride, choked hats
            kit.name = "CHICAGO JACK";
            set (0, M::DeepKick, 5, { { "ptch", 44 }, { "dec", 55 }, { "clik", 80 }, { "driv", 50 } });
            set (3, M::Skin, 7, { { "ptch", 66 }, { "dec", 35 }, { "buzz", 90 } });
            set (4, M::Clap, 0, { { "room", 60 } });
            set (5, M::Skin, 7, { { "ptch", 40 }, { "dec", 50 }, { "buzz", 0 } });
            set (8, M::Tin, 0, {});
            set (9, M::Tin, 1, {});
            set (10, M::Cym, 3, {});
            kit.links = { { 8, 9, CHOKE, 1.0f } };
            twist ({ false, false, false, true, false, false }, { 3, 3, 3, 3, 3, 2 });
            kit.masterMode = 2;
            break;
        case 30: // UK garage: shuffled rim and snap, short hats, sub
            kit.name = "GARAGE SHUFFLE";
            set (0, M::DeepKick, 0, { { "ptch", 38 }, { "dec", 50 }, { "driv", 30 } });
            set (2, M::Boom, 0, { { "ptch", 26 }, { "dec", 90 } });
            set (3, M::Skin, 1, { { "ptch", 72 }, { "dec", 28 }, { "strk", 120 } });
            set (4, M::Clap, 1, { { "tone", 70 } });
            set (5, M::Metal, 3, { { "ptch", 80 }, { "dec", 12 } });
            set (7, M::Skin, 3, { { "ptch", 70 } });
            set (8, M::Six, 0, { { "dec", 20 } });
            set (9, M::Six, 2, { { "dec", 50 } });
            kit.links = { { 8, 9, CHOKE, 1.0f } };
            kit.masterMode = 2;
            break;
        case 31: // lo-fi perc: frame drums, bongos, noise shakers through tape
            kit.name = "LO-FI PERC";
            set (0, M::Skin, 6, { { "ptch", 26 }, { "dec", 60 } });
            set (2, M::Skin, 5, { { "ptch", 36 }, { "dec", 80 } });
            set (3, M::Skin, 1, { { "ptch", 60 }, { "srr", 40 } });
            set (4, M::Clap, 2, { { "room", 70 } });
            set (5, M::Skin, 3, { { "ptch", 66 } });
            set (7, M::Skin, 2, { { "ptch", 50 } });
            set (8, M::GndNoise, 0, { { "tone", 90 }, { "dec", 8 } });
            set (9, M::GndNoise, 0, { { "tone", 70 }, { "dec", 30 } });
            set (13, M::Metal, 2, { { "ptch", 70 } });
            for (int v : { 0, 2, 3, 5, 7 })
                tweak (v, { { "srr", 30 } });
            kit.masterMode = 1;
            break;
    }
    // cymbals: every kit gets its own ride / crash / third cymbal instead of the defaults
    struct CymSet { const char* kit; int voice, variant; std::initializer_list<std::pair<const char*, float>> values; };
    static const CymSet cymbals[] {
        { "MODULAR SWAMP", 10, 0, { { "ptch", 54 }, { "dec", 80 }, { "bell", 70 }, { "shim", 20 } } },
        { "MODULAR SWAMP", 11, 1, { { "ptch", 58 }, { "dec", 110 }, { "tone", 70 }, { "shim", 70 } } },
        { "MODULAR SWAMP", 12, 1, { { "ptch", 50 }, { "dec", 60 }, { "sprd", 127 } } },
        { "CIRCUIT LAB", 10, 2, { { "ptch", 80 }, { "dec", 60 }, { "bell", 110 } } },
        { "CIRCUIT LAB", 11, 1, { { "ptch", 76 }, { "dec", 70 }, { "tone", 100 }, { "chok", 110 } } },
        { "CIRCUIT LAB", 12, 1, { { "ptch", 40 }, { "dec", 40 }, { "tone", 60 }, { "sprd", 127 } } },
        { "DEEP TECHNO", 10, 0, { { "ptch", 70 }, { "dec", 50 }, { "bell", 30 }, { "tone", 100 }, { "sprd", 20 } } },
        { "DEEP TECHNO", 11, 1, { { "ptch", 60 }, { "dec", 127 }, { "shim", 90 }, { "tone", 60 } } },
        { "DEEP TECHNO", 12, 1, { { "ptch", 72 }, { "dec", 50 }, { "chok", 110 } } },
        { "ELECTRO 82", 10, 5, { { "dec", 60 } } },
        { "ELECTRO 82", 11, 6, { { "dec", 90 } } },
        { "ELECTRO 82", 12, 1, { { "ptch", 70 }, { "dec", 50 }, { "sprd", 127 } } },
        { "BIT CRUSH", 10, 0, { { "ptch", 80 }, { "dec", 40 }, { "bell", 90 }, { "tone", 110 } } },
        { "BIT CRUSH", 11, 1, { { "ptch", 90 }, { "dec", 90 }, { "chok", 110 } } },
        { "METAL WORKS", 10, 2, { { "ptch", 58 }, { "dec", 90 }, { "bell", 127 } } },
        { "METAL WORKS", 11, 1, { { "ptch", 44 }, { "dec", 120 }, { "sprd", 127 }, { "shim", 100 } } },
        { "TALKING SKINS", 10, 0, { { "ptch", 60 }, { "dec", 70 }, { "bell", 50 }, { "tone", 70 } } },
        { "TALKING SKINS", 11, 1, { { "ptch", 52 }, { "dec", 100 }, { "tone", 60 }, { "shim", 30 } } },
        { "TALKING SKINS", 12, 1, { { "ptch", 46 }, { "dec", 80 }, { "tone", 55 }, { "sprd", 127 } } },
        { "GLITCH HOP", 10, 0, { { "ptch", 84 }, { "dec", 35 }, { "bell", 60 }, { "tone", 110 } } },
        { "GLITCH HOP", 11, 1, { { "ptch", 80 }, { "dec", 60 }, { "chok", 110 } } },
        { "GLITCH HOP", 12, 1, { { "ptch", 66 }, { "dec", 35 }, { "sprd", 127 } } },
        { "DUB SPACE", 10, 0, { { "ptch", 50 }, { "dec", 127 }, { "bell", 30 }, { "shim", 80 }, { "tone", 60 } } },
        { "DUB SPACE", 11, 1, { { "ptch", 48 }, { "dec", 127 }, { "shim", 110 }, { "tone", 50 } } },
        { "DUB SPACE", 12, 1, { { "ptch", 40 }, { "dec", 100 }, { "shim", 90 }, { "sprd", 127 } } },
        { "IRON FACTORY", 10, 0, { { "ptch", 46 }, { "dec", 90 }, { "bell", 100 }, { "sprd", 110 } } },
        { "IRON FACTORY", 11, 1, { { "ptch", 44 }, { "dec", 110 }, { "sprd", 127 } } },
        { "IRON FACTORY", 12, 1, { { "ptch", 34 }, { "dec", 70 }, { "sprd", 127 } } },
        { "MINIMAL CLICK", 10, 0, { { "ptch", 90 }, { "dec", 30 }, { "bell", 50 }, { "tone", 120 } } },
        { "MINIMAL CLICK", 11, 1, { { "ptch", 100 }, { "dec", 40 }, { "tone", 120 }, { "chok", 110 } } },
        { "BOOM ROOM", 10, 0, { { "ptch", 56 }, { "dec", 100 }, { "bell", 60 }, { "tone", 70 } } },
        { "BOOM ROOM", 11, 1, { { "ptch", 50 }, { "dec", 127 }, { "tone", 60 }, { "shim", 60 } } },
        { "BOOM ROOM", 12, 1, { { "ptch", 44 }, { "dec", 90 }, { "sprd", 127 } } },
        { "GHOST GROOVE", 10, 0, { { "ptch", 66 }, { "dec", 75 }, { "bell", 45 }, { "shim", 30 }, { "tone", 75 } } },
        { "GHOST GROOVE", 11, 1, { { "ptch", 62 }, { "dec", 90 }, { "tone", 70 } } },
        { "GHOST GROOVE", 12, 1, { { "ptch", 74 }, { "dec", 60 }, { "tone", 70 }, { "chok", 110 } } },
        { "RIOT", 10, 1, { { "ptch", 60 }, { "dec", 60 }, { "sprd", 127 } } },
        { "RIOT", 11, 1, { { "ptch", 70 }, { "dec", 127 }, { "tone", 127 }, { "sprd", 120 } } },
        { "RIOT", 12, 1, { { "ptch", 56 }, { "dec", 90 }, { "sprd", 127 } } },
        { "CHOKE CHAIN", 10, 0, { { "dec", 90 }, { "chok", 60 } } },
        { "CHOKE CHAIN", 11, 1, { { "ptch", 60 }, { "dec", 127 }, { "chok", 40 } } },
        { "CHOKE CHAIN", 12, 1, { { "ptch", 52 }, { "dec", 80 }, { "chok", 80 }, { "sprd", 127 } } },
        { "FM FOREST", 10, 2, { { "ptch", 72 }, { "dec", 100 }, { "bell", 120 }, { "shim", 40 } } },
        { "FM FOREST", 11, 1, { { "ptch", 66 }, { "dec", 110 }, { "shim", 90 }, { "sprd", 90 } } },
        { "SYNC STORM", 10, 0, { { "ptch", 76 }, { "dec", 50 }, { "bell", 80 } } },
        { "SYNC STORM", 11, 1, { { "ptch", 84 }, { "dec", 70 }, { "chok", 110 } } },
        { "TAPE SOUL", 10, 0, { { "ptch", 58 }, { "dec", 90 }, { "bell", 40 }, { "tone", 55 }, { "shim", 20 } } },
        { "TAPE SOUL", 11, 1, { { "ptch", 54 }, { "dec", 110 }, { "tone", 50 } } },
        { "TAPE SOUL", 12, 1, { { "ptch", 48 }, { "dec", 70 }, { "tone", 50 }, { "sprd", 127 } } },
        { "ZAP ARCADE", 10, 0, { { "ptch", 96 }, { "dec", 45 }, { "bell", 80 }, { "tone", 110 } } },
        { "ZAP ARCADE", 11, 1, { { "ptch", 110 }, { "dec", 60 }, { "chok", 110 } } },
        { "BROKEN RADIO", 10, 0, { { "ptch", 70 }, { "dec", 60 }, { "bell", 20 }, { "sprd", 127 }, { "tone", 90 } } },
        { "BROKEN RADIO", 11, 1, { { "ptch", 64 }, { "dec", 90 }, { "sprd", 127 } } },
        { "BROKEN RADIO", 12, 1, { { "ptch", 58 }, { "dec", 70 }, { "shim", 120 }, { "sprd", 127 } } },
    };
    for (const auto& c : cymbals)
    {
        auto& p = kit.voices[static_cast<size_t> (c.voice)];
        if (std::string (c.kit) != kit.name || p.machine != MachineType::Cym)
            continue;
        p.variant = c.variant;
        for (const auto& kv : c.values)
            kit.badKeys += setParamByName (p, kv.first, kv.second) ? 0 : 1;
    }
    return kit;
}
} // namespace

std::array<VoiceParams, kNumVoices> defaultKit()
{
    const auto k16 = defaultKit16();
    std::array<VoiceParams, kNumVoices> kit;
    for (int v = 0; v < kNumVoices; ++v)
        kit[static_cast<size_t> (v)] = k16[static_cast<size_t> (kKeep[static_cast<size_t> (v)])];
    return kit;
}

Kit makeKit (int index)
{
    const auto b = makeKit16 (index);
    Kit kit;
    kit.name = b.name;
    std::array<int, kBuild> newIndex;
    newIndex.fill (-1);
    for (int v = 0; v < kNumVoices; ++v)
    {
        const int old = kKeep[static_cast<size_t> (v)];
        kit.voices[static_cast<size_t> (v)] = b.voices[static_cast<size_t> (old)];
        newIndex[static_cast<size_t> (old)] = v;
    }
    for (const auto& l : b.links) // a cable survives when both ends do
        if (l.source >= 0 && l.source < kBuild && l.target >= 0 && l.target < kBuild && newIndex[static_cast<size_t> (l.source)] >= 0 && newIndex[static_cast<size_t> (l.target)] >= 0)
            kit.links.push_back ({ newIndex[static_cast<size_t> (l.source)], newIndex[static_cast<size_t> (l.target)], l.type, l.amount });
    kit.twistOn = b.twistOn;
    kit.twistDepth = b.twistDepth;
    kit.masterMode = b.masterMode;
    kit.badKeys = b.badKeys;
    return kit;
}

} // namespace dvd
