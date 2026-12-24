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
        { "fm-drum", "FM DRUM", { "PTCH", "DEC", "RATI", "INDX", "IDEC", "NOIS", "FDBK", "SWEP" }, { 50, 60, 40, 60, 40, 0, 0, 60 }, 0, 1, 3 },
        { "plate", "PLATE", { "PTCH", "DEC", "STRK", "MATR", "POS", "BEND", "INHR", "NOIS" }, { 50, 60, 90, 60, 40, 30, 20, 30 }, 0, 1, 3 },
        { "rom12", "ROM12", { "PTCH", "DEC", "STRT", "BITS", "RATE", "TONE", "GRIT", "DRIV" }, { 64, 127, 0, 127, 0, 127, 0, 0 }, 0, 1, 3 },
        { "disc", "DISC", { "PTCH", "DEC", "RATE", "ERR", "SERV", "BODY", "RTRY", "DRIV" }, { 50, 50, 64, 20, 30, 64, 0, 0 }, 0, 1, 3 },
        { "mod", "MOD", { "PTCH", "DEC", "WAVE", "LFOR", "LFOD", "RND", "FM", "PENV" }, { 64, 40, 0, 60, 30, 40, 0, 64 }, 0, 1, 4 },
        { "volt", "VOLT", { "PTCH", "DEC", "WAVE", "BEND", "BTIM", "FM", "FMF", "ATTK" }, { 45, 60, 20, 90, 50, 0, 50, 50 }, 0, 1, 3 },
        { "volt-noise", "VOLT NOISE", { "PTCH", "DEC", "MIX", "CUT", "RES", "BEND", "ATTK", "SPRG" }, { 60, 50, 64, 90, 40, 64, 40, 0 }, 0, 1, 3 },
    } };

    // Variants per machine, in MachineType order. Empty strings end the list.
    const std::array<std::array<const char*, kMaxVariants>, kNumMachines> kVariants { {
        { "-" }, { "-" }, { "-" }, { "-" }, { "-" },
        { "ANALOG", "SOFT", "RISE", "EURO", "SUB", "CL", "DIODE" },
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
        { "BD", "SD", "CP", "CH", "OH", "CY", "RS", "TOM" },
        { "BD", "RS", "CH", "OH", "CY", "BAR", "CP", "PLUCK" },
        { "BD", "SD", "CP", "CH", "OH", "CY", "RS", "TOM" },
        { "BD", "SD", "CP", "CH", "OH", "CY", "RS", "NS" },
        { "BLIP", "BLOP", "WOBBLE", "S&H", "CHAOS", "ZAP", "BUBBLE", "DRONE" },
        { "KICK", "DRUM", "MULTI" },
        { "SNARE", "CLAP", "CLOSED", "OPEN", "CYMBAL" },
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
        { "amr", "AM RATIO", 0.0f },
        { "noise", "NOISE", 0.0f },
        { "ncol", "N COLOR", 0.0f },
        { "ndec", "N DEC", 40.0f },
        { "acut", "CUTOFF", 127.0f },
        { "ares", "RESO", 0.0f },
        { "aenv", "F ENV", 64.0f },
        { "adec", "F DEC", 50.0f },
        { "amdl", "F MODEL", 0.0f },
        { "vdec", "VCA DEC", 127.0f },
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
// FAMILY KITS. Every kit is one family: all twelve voices are made the same way, tuned together.
// Slots keep their roles in every kit: A BD B2 SD | B CP TM PC | C CH OH RD | D CY CB FX.
constexpr std::array<const char*, kNumVoices> kRoles { "BD", "B2", "SD", "CP", "TM", "PC", "CH", "OH", "RD", "CY", "CB", "FX" };
constexpr std::array<const char*, kNumFamilies> kFamilyNames { "ANLG", "FM", "PHYS", "BIT", "SMPL", "DISC", "MOD", "VOLT", "GND" };

Kit buildKit (int index)
{
    Kit kit;
    auto set = [&kit] (int v, MachineType m, int variant, std::initializer_list<std::pair<const char*, float>> values) {
        auto& p = kit.voices[static_cast<size_t> (v)];
        p = VoiceParams();
        p.setMachine (m);
        p.variant = variant;
        for (const auto& kv : values)
            kit.badKeys += setParamByName (p, kv.first, kv.second) ? 0 : 1;
    };
    using M = MachineType;

    switch (index)
    {
        default:
        case 0: // ANLG: modelled analog drum machine voices, hats and cymbals the classic way
            kit.name = "ANLG";
            set (0, M::DeepKick, 6, { { "ptch", 41 }, { "dec", 108 }, { "bend", 78 }, { "btim", 88 }, { "hold", 22 }, { "driv", 45 }, { "clik", 45 }, { "tone", 78 } });
            set (1, M::Boom, 0, { { "ptch", 40 }, { "dec", 80 }, { "tone", 115 }, { "driv", 85 }, { "clik", 60 }, { "vol", 80 } });
            set (2, M::Skin, 7, { { "ptch", 60 }, { "dec", 92 }, { "buzz", 70 }, { "noise", 40 }, { "ncol", 30 }, { "ndec", 30 } });
            set (3, M::Clap, 0, { { "acut", 110 }, { "ares", 30 }, { "amdl", 0 }, { "dec", 83 } });
            set (4, M::Circuit, 1, { { "ptch", 40 }, { "dec", 71 }, { "noise", 25 }, { "ndec", 30 } });
            set (5, M::Circuit, 1, { { "ptch", 70 }, { "dec", 56 }, { "vol", 85 } });
            set (6, M::Six, 3, { { "dec", 70 }, { "vol", 78 } });
            set (7, M::Six, 4, { { "dec", 95 }, { "vol", 72 } });
            set (8, M::Cym, 3, { { "vol", 66 } });
            set (9, M::Cym, 4, { { "vol", 64 } });
            set (10, M::Skin, 7, { { "ptch", 127 }, { "dec", 70 }, { "buzz", 0 }, { "dist", 60 } });
            set (11, M::Circuit, 2, { { "ptch", 84 }, { "dec", 75 }, { "driv", 60 }, { "vol", 70 } });
            break;

        case 1: // FM: two-operator FM all the way, glassy hats, tonal snare
            kit.name = "FM";
            set (0, M::FmDrum, 0, { { "ptch", 46 }, { "dec", 72 }, { "rati", 40 }, { "indx", 85 }, { "idec", 66 }, { "swep", 104 } });
            set (1, M::FmDrum, 0, { { "ptch", 34 }, { "dec", 90 }, { "rati", 40 }, { "indx", 70 }, { "idec", 85 }, { "swep", 30 }, { "vol", 85 } });
            set (2, M::FmDrum, 1, { { "ptch", 50 }, { "dec", 77 }, { "rati", 60 }, { "indx", 70 }, { "idec", 30 }, { "nois", 70 }, { "swep", 50 } });
            set (3, M::FmDrum, 2, { { "ptch", 55 }, { "dec", 89 }, { "indx", 90 }, { "fdbk", 100 }, { "vol", 90 } });
            set (4, M::FmDrum, 7, { { "ptch", 45 }, { "dec", 77 }, { "indx", 40 }, { "swep", 60 } });
            set (5, M::Metal, 2, { { "ptch", 70 }, { "dec", 40 }, { "vol", 75 } });
            set (6, M::FmDrum, 3, { { "ptch", 70 }, { "dec", 95 }, { "rati", 90 }, { "indx", 90 }, { "idec", 60 }, { "vol", 70 } });
            set (7, M::FmDrum, 4, { { "ptch", 70 }, { "dec", 71 }, { "rati", 90 }, { "indx", 90 }, { "idec", 80 }, { "vol", 62 } });
            set (8, M::FmDrum, 5, { { "ptch", 80 }, { "dec", 20 }, { "rati", 70 }, { "indx", 40 }, { "idec", 40 }, { "vol", 60 } });
            set (9, M::FmDrum, 5, { { "ptch", 55 }, { "dec", 70 }, { "rati", 100 }, { "indx", 90 }, { "idec", 90 }, { "fdbk", 60 }, { "nois", 40 }, { "vol", 58 } });
            set (10, M::Metal, 1, { { "ptch", 75 }, { "dec", 59 }, { "indx", 14 }, { "vol", 75 } });
            set (11, M::FmDrum, 6, { { "ptch", 60 }, { "dec", 60 }, { "rati", 110 }, { "indx", 60 }, { "vol", 75 } });
            break;

        case 2: // PHYS: struck membranes, wood, metal plates, a string
            kit.name = "PHYS";
            set (0, M::Plate, 0, { { "ptch", 52 }, { "dec", 60 }, { "strk", 127 }, { "matr", 45 }, { "pos", 30 }, { "bend", 70 }, { "nois", 20 } });
            set (1, M::Skin, 5, { { "ptch", 40 }, { "dec", 80 }, { "vol", 85 } });
            set (2, M::Skin, 1, { { "ptch", 62 }, { "dec", 59 }, { "strk", 127 }, { "pos", 70 }, { "buzz", 120 } });
            set (3, M::Plate, 6, { { "ptch", 50 }, { "dec", 101 }, { "matr", 30 }, { "nois", 110 } });
            set (4, M::Skin, 0, { { "ptch", 36 }, { "dec", 60 }, { "bend", 40 } });
            set (5, M::Plate, 5, { { "ptch", 60 }, { "dec", 50 }, { "strk", 110 }, { "matr", 50 }, { "nois", 0 }, { "vol", 85 } });
            set (6, M::Plate, 2, { { "ptch", 60 }, { "dec", 107 }, { "strk", 127 }, { "matr", 110 }, { "inhr", 60 }, { "nois", 90 }, { "vol", 72 } });
            set (7, M::Plate, 3, { { "ptch", 60 }, { "dec", 55 }, { "strk", 127 }, { "matr", 120 }, { "inhr", 60 }, { "nois", 90 }, { "vol", 64 } });
            set (8, M::Plate, 4, { { "ptch", 90 }, { "dec", 20 }, { "strk", 127 }, { "matr", 120 }, { "pos", 20 }, { "inhr", 40 }, { "nois", 10 }, { "vol", 60 } });
            set (9, M::Plate, 4, { { "ptch", 60 }, { "dec", 60 }, { "strk", 100 }, { "matr", 125 }, { "inhr", 80 }, { "nois", 70 }, { "vol", 56 } });
            set (10, M::Plate, 1, { { "ptch", 70 }, { "dec", 95 }, { "strk", 120 }, { "matr", 40 }, { "nois", 0 }, { "vol", 80 } });
            set (11, M::Plate, 7, { { "ptch", 50 }, { "dec", 60 }, { "strk", 70 }, { "matr", 70 }, { "vol", 75 } });
            break;

        case 3: // BIT: our own 12-bit ROM, read raw, plus chip voices
            kit.name = "BIT";
            set (0, M::Rom12, 0, { { "ptch", 60 }, { "bits", 110 }, { "rate", 20 } });
            set (1, M::Chip, 2, { { "ptch", 40 }, { "dec", 70 }, { "filt", 70 }, { "vol", 80 } });
            set (2, M::Rom12, 1, { { "ptch", 66 }, { "bits", 100 }, { "rate", 30 } });
            set (3, M::Rom12, 2, { { "ptch", 64 }, { "bits", 100 }, { "rate", 20 }, { "vol", 90 } });
            set (4, M::Rom12, 7, { { "ptch", 60 }, { "bits", 110 }, { "rate", 25 } });
            set (5, M::Rom12, 7, { { "ptch", 96 }, { "dec", 60 }, { "bits", 90 }, { "rate", 25 }, { "vol", 80 } });
            set (6, M::Rom12, 3, { { "ptch", 64 }, { "bits", 90 }, { "rate", 40 }, { "vol", 75 } });
            set (7, M::Rom12, 4, { { "ptch", 64 }, { "dec", 70 }, { "bits", 90 }, { "rate", 40 }, { "vol", 66 } });
            set (8, M::Rom12, 5, { { "ptch", 80 }, { "dec", 50 }, { "bits", 90 }, { "rate", 30 }, { "vol", 58 } });
            set (9, M::Rom12, 5, { { "ptch", 60 }, { "bits", 100 }, { "rate", 30 }, { "vol", 56 } });
            set (10, M::Chip, 0, { { "ptch", 80 }, { "dec", 35 }, { "arp", 40 }, { "vol", 62 } });
            set (11, M::Chip, 1, { { "ptch", 64 }, { "dec", 50 }, { "vol", 62 } });
            break;

        case 4: // SMPL: your samples (built-in recordings until you load some) through the Jomox chain
            kit.name = "SMPL";
            for (int v = 0; v < kNumVoices; ++v)
            {
                const bool low = v < 2, metal = v >= 6 && v <= 9;
                set (v, M::Sample, 0, { { "noise", v == 2 || v == 3 ? 50.0f : 0.0f }, { "ncol", metal ? 110.0f : 30.0f }, { "ndec", 35 },
                                        { "acut", low ? 78.0f : metal ? 82.0f : 92.0f }, { "ares", metal ? 20.0f : 40.0f },
                                        { "aenv", metal ? 64.0f : 90.0f }, { "adec", 40 }, { "amdl", metal ? 120.0f : 0.0f } });
            }
            break;

        case 5: // DISC: the player itself - spindle, servos, the EFM bit stream and its read errors
            kit.name = "DISC";
            set (0, M::Disc, 0, { { "ptch", 45 }, { "dec", 55 }, { "rate", 50 }, { "serv", 40 }, { "body", 100 } });
            set (1, M::Disc, 0, { { "ptch", 38 }, { "dec", 90 }, { "rate", 45 }, { "serv", 100 }, { "body", 127 }, { "vol", 80 } });
            set (2, M::Disc, 1, { { "ptch", 55 }, { "dec", 83 }, { "rate", 60 }, { "err", 50 }, { "body", 70 } });
            set (3, M::Disc, 2, { { "ptch", 50 }, { "dec", 89 }, { "rate", 60 }, { "rtry", 40 }, { "vol", 85 } });
            set (4, M::Disc, 0, { { "ptch", 95 }, { "dec", 71 }, { "rate", 40 }, { "serv", 60 }, { "body", 110 } });
            set (5, M::Disc, 6, { { "ptch", 50 }, { "dec", 60 }, { "rate", 70 }, { "body", 90 }, { "vol", 80 } });
            set (6, M::Disc, 3, { { "ptch", 64 }, { "dec", 95 }, { "rate", 80 }, { "err", 30 }, { "vol", 72 } });
            set (7, M::Disc, 4, { { "ptch", 64 }, { "dec", 55 }, { "rate", 80 }, { "err", 80 }, { "vol", 62 } });
            set (8, M::Disc, 5, { { "ptch", 70 }, { "dec", 47 }, { "rate", 60 }, { "err", 20 }, { "vol", 56 } });
            set (9, M::Disc, 5, { { "ptch", 60 }, { "dec", 60 }, { "rate", 70 }, { "err", 60 }, { "vol", 54 } });
            set (10, M::Disc, 6, { { "ptch", 100 }, { "dec", 107 }, { "rate", 90 }, { "body", 127 }, { "vol", 70 } });
            set (11, M::Disc, 7, { { "ptch", 50 }, { "dec", 70 }, { "rate", 40 }, { "serv", 80 }, { "vol", 66 } });
            break;

        case 6: // MOD: modular bleeps - LFO on the VCO pitch, sample and hold, cross FM, the Jomox filter behind
            kit.name = "MOD";
            set (0, M::Mod, 5, { { "ptch", 20 }, { "dec", 60 }, { "wave", 0 }, { "lfod", 0 }, { "rnd", 0 }, { "penv", 110 } });
            set (1, M::Mod, 1, { { "ptch", 15 }, { "dec", 70 }, { "wave", 85 }, { "lfod", 0 }, { "rnd", 0 }, { "penv", 64 }, { "vol", 80 } });
            set (2, M::Mod, 2, { { "ptch", 70 }, { "dec", 35 }, { "wave", 40 }, { "lfor", 110 }, { "lfod", 20 }, { "rnd", 0 },
                                 { "noise", 100 }, { "ncol", 20 }, { "ndec", 40 }, { "acut", 112 }, { "amdl", 45 } });
            set (3, M::Mod, 3, { { "ptch", 80 }, { "dec", 47 }, { "wave", 127 }, { "lfor", 120 }, { "lfod", 60 }, { "rnd", 0 },
                                 { "noise", 80 }, { "ndec", 45 }, { "acut", 95 }, { "ares", 40 }, { "amdl", 70 }, { "vol", 85 } });
            set (4, M::Mod, 1, { { "ptch", 40 }, { "dec", 45 }, { "wave", 85 }, { "lfod", 0 }, { "rnd", 50 } });
            set (5, M::Mod, 0, { { "ptch", 80 }, { "dec", 25 }, { "lfor", 100 }, { "lfod", 20 }, { "rnd", 70 }, { "vol", 80 } });
            set (6, M::Mod, 3, { { "ptch", 110 }, { "dec", 41 }, { "wave", 127 }, { "lfor", 127 }, { "lfod", 50 }, { "rnd", 40 },
                                 { "acut", 100 }, { "ares", 70 }, { "amdl", 127 }, { "vol", 62 } });
            set (7, M::Mod, 4, { { "ptch", 115 }, { "dec", 71 }, { "wave", 127 }, { "lfor", 110 }, { "lfod", 60 }, { "fm", 90 },
                                 { "acut", 105 }, { "amdl", 127 }, { "vol", 55 } });
            set (8, M::Mod, 6, { { "ptch", 70 }, { "dec", 40 }, { "lfor", 85 }, { "lfod", 40 }, { "rnd", 30 }, { "vol", 62 } });
            set (9, M::Mod, 7, { { "ptch", 100 }, { "dec", 85 }, { "wave", 60 }, { "lfor", 40 }, { "lfod", 8 }, { "fm", 70 },
                                 { "acut", 80 }, { "amdl", 120 }, { "vol", 50 } });
            set (10, M::Mod, 0, { { "ptch", 95 }, { "dec", 53 }, { "wave", 20 }, { "lfor", 95 }, { "lfod", 30 }, { "rnd", 20 }, { "vol", 70 } });
            set (11, M::Mod, 2, { { "ptch", 60 }, { "dec", 90 }, { "wave", 60 }, { "lfor", 50 }, { "lfod", 70 }, { "fm", 40 },
                                  { "acut", 80 }, { "ares", 90 }, { "aenv", 100 }, { "adec", 70 }, { "vol", 62 } });
            break;

        case 7: // VOLT: one oscillator per drum, sine to square, needle attack; noise through a resonant low-pass and a spring
            kit.name = "VOLT";
            set (0, M::Volt, 0, { { "ptch", 40 }, { "dec", 72 }, { "wave", 14 }, { "bend", 122 }, { "btim", 50 }, { "attk", 60 } });
            set (1, M::Volt, 1, { { "ptch", 32 }, { "dec", 90 }, { "wave", 70 }, { "bend", 76 }, { "btim", 60 }, { "attk", 20 } });
            set (2, M::VoltNoise, 0, { { "ptch", 55 }, { "dec", 62 }, { "mix", 54 }, { "cut", 96 }, { "res", 45 }, { "bend", 84 }, { "attk", 70 }, { "sprg", 40 } });
            set (3, M::VoltNoise, 1, { { "ptch", 55 }, { "dec", 62 }, { "mix", 100 }, { "cut", 84 }, { "res", 70 }, { "attk", 60 }, { "sprg", 34 } });
            set (4, M::Volt, 1, { { "ptch", 36 }, { "dec", 78 }, { "wave", 18 }, { "bend", 92 }, { "btim", 82 }, { "attk", 40 } });
            set (5, M::Volt, 1, { { "ptch", 88 }, { "dec", 52 }, { "wave", 24 }, { "bend", 72 }, { "btim", 50 }, { "fm", 44 }, { "fmf", 84 }, { "attk", 50 } });
            set (6, M::VoltNoise, 2, { { "ptch", 70 }, { "dec", 88 }, { "mix", 70 }, { "cut", 108 }, { "res", 62 }, { "attk", 50 } });
            set (7, M::VoltNoise, 3, { { "ptch", 70 }, { "dec", 82 }, { "mix", 66 }, { "cut", 108 }, { "res", 62 }, { "attk", 50 } });
            set (8, M::VoltNoise, 4, { { "ptch", 64 }, { "dec", 44 }, { "mix", 58 }, { "cut", 110 }, { "res", 30 }, { "attk", 90 } });
            set (9, M::VoltNoise, 4, { { "ptch", 62 }, { "dec", 76 }, { "mix", 84 }, { "cut", 106 }, { "res", 40 }, { "attk", 40 } });
            set (10, M::Volt, 2, { { "ptch", 66 }, { "dec", 50 }, { "wave", 70 }, { "bend", 64 }, { "fm", 37 }, { "fmf", 0 }, { "attk", 50 } });
            set (11, M::Volt, 2, { { "ptch", 62 }, { "dec", 74 }, { "wave", 40 }, { "bend", 118 }, { "btim", 74 }, { "fm", 40 }, { "fmf", 100 }, { "attk", 30 } });
            break;
    }

    // levels, measured voice by voice (peak per role: BD -6 dBFS ... hats -13, cymbals -15),
    // and never louder in the 2 to 9 kHz band than an ear-weighted cap per role: that band is what hurts
    static constexpr std::array<std::array<float, kNumVoices>, kNumKits> kVol { {
        { 99, 89, 98, 122, 87, 84, 78, 68, 47, 47, 69, 75 },   // ANLG
        { 101, 90, 83, 84, 90, 49, 73, 68, 49, 55, 72, 88 },    // FM
        { 119, 61, 55, 74, 84, 97, 44, 45, 93, 38, 89, 58 },     // PHYS
        { 105, 93, 90, 87, 95, 86, 52, 65, 80, 49, 80, 59 },    // BIT
        { 123, 109, 104, 99, 109, 96, 56, 46, 61, 53, 87, 82 }, // SMPL (built-in recordings)
        { 103, 88, 68, 54, 92, 94, 68, 61, 51, 54, 50, 89 },    // DISC
        { 87, 83, 120, 119, 95, 73, 49, 52, 53, 82, 78, 55 },   // MOD
        { 100, 89, 61, 43, 89, 79, 48, 45, 46, 45, 63, 40 },    // VOLT
    } };
    const auto& vols = kVol[static_cast<size_t> (std::clamp (index, 0, kNumKits - 1))];
    for (int v = 0; v < kNumVoices; ++v)
        kit.voices[static_cast<size_t> (v)][ChainParam::Vol] = vols[static_cast<size_t> (v)];
    return kit;
}
} // namespace

Family familyOf (MachineType type, int variant)
{
    using M = MachineType;
    switch (type)
    {
        case M::GndSine: case M::GndNoise: case M::GndImpulse: case M::Off: return Family::Gnd;
        case M::Skin: return variant == 7 ? Family::Anlg : Family::Phys;
        case M::Metal: case M::FmDrum: return Family::Fm;
        case M::Plate: return Family::Phys;
        case M::Tin: case M::Chip: case M::Rom12: return Family::Bit;
        case M::Sample: return Family::Smpl;
        case M::Disc: return Family::Disc;
        case M::Mod: return Family::Mod;
        case M::Volt: case M::VoltNoise: return Family::Volt;
        default: return Family::Anlg; // PULSE, DEEP, BOOM, CIRCUIT, SIX, CYM, CLAP
    }
}

const char* familyName (Family f)
{
    const int i = std::clamp (static_cast<int> (f), 0, kNumFamilies - 1);
    return kFamilyNames[static_cast<size_t> (i)];
}

const char* roleName (int voice)
{
    return kRoles[static_cast<size_t> (std::clamp (voice, 0, kNumVoices - 1))];
}

std::array<VoiceParams, kNumVoices> defaultKit()
{
    return buildKit (0).voices;
}

Kit makeKit (int index)
{
    return buildKit (index);
}

} // namespace dvd
