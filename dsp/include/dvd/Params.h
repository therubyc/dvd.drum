#pragma once

#include <vector>

#include <array>
#include <string_view>

namespace dvd
{
constexpr int kNumSynParams = 8;

/** The sound sources a voice slot can hold. Order is part of the saved state: only append. */
enum class MachineType : int
{
    Off = 0,
    GndSine,    // tuned sine with pitch ramp
    GndNoise,   // white noise with tone control
    GndImpulse, // single click, for pinging the filter
    PulseKick,  // PULSE BD: hard synthetic kick
    DeepKick,   // DEEP BD: analog-style kick with a slow linear-Hz sweep
    Metal,      // METAL: FM percussion, feedback modulator, two carriers, bipolar sweep
    Skin,       // SKIN: struck membrane, six modal resonators, tension bend, buzz
    Boom,       // BOOM: long sub with slide, accent, hold and drive
    Six,        // SIX: hi-hats from six detuned squares through a band-pass
    Cym,        // CYM: cymbals - squares, bell partials, noise, shimmer (ride/crash/china/splash/bell)
    Clap,       // CLAP: noise bursts plus room tail (clap/snap/crowd)
    Chip,       // CHIP: SID-ish pulse/tri/saw/noise with PWM, chord arp, ring mod, low-pass
    Circuit,    // CIRCUIT: an excitation pings the nonlinear four-pole ladder from dvd.bass (analog kicks, toms, zaps)
    Tin,        // TIN: hi-hats from a 6-bit, 32 kHz metal ROM through an analog-style VCA (closed / open)
    Sample,     // SAMPLE: plays a loaded audio file (forward / reverse), with start, length, tone, bits
    FmDrum,     // FM DRUM: two-operator FM drum kit (BD, SD, CP, CH, OH, CY, RS, TOM)
    Plate,      // PLATE: modal resonators struck by a mallet or noise (membranes, wood, metal plates, strings)
    Rom12,      // ROM12: our own 12-bit drum ROM played raw, without interpolation (BIT family)
    Disc,       // DISC: sounds from the disc player itself - EFM bit stream, servo, spindle, read errors
    Mod,        // MOD: modular bleeps - VCO with LFO on pitch, S&H, cross FM, random pitch per hit
    Volt,       // VOLT: voltage-controlled oscillator bending from sine to square, FM, needle attack, three-oscillator MULTI
    VoltNoise,  // VOLT NOISE: body or oscillators against noise, resonant low-pass, small spring (snare, clap, hats, cymbal)
    HatRide,    // HAT RIDE: six ways to make a hi-hat, closed to open on one knob, and a recorded ride
    Count
};

constexpr int kNumMachines = static_cast<int> (MachineType::Count);

struct MachineInfo
{
    const char* id;   // stable identifier, e.g. "pulse-bd"
    const char* name; // display name, e.g. "PULSE BD"
    std::array<const char*, kNumSynParams> paramNames; // "" = unused
    std::array<float, kNumSynParams> defaults;
    int pitchIndex;  // which synth parameter the front-panel PITCH knob controls (-1 = none)
    int decayIndex;  // ... DECAY knob
    int modifyIndex; // ... MODIFY knob (the machine's most characteristic parameter)
};

const MachineInfo& machineInfo (MachineType type);
bool machineFromId (std::string_view id, MachineType& out);

/** Variants ("types") of a machine, e.g. SKIN: TOM, SNARE, CONGA ... Variant 0 is the default. */
constexpr int kMaxVariants = 8;
int numVariants (MachineType type);
const char* variantName (MachineType type, int variant);
bool variantFromName (MachineType type, std::string_view name, int& out);

/** Per-voice processing chain: FX1, AM, EQ, filter, FX2, sample-rate reduction, distortion, volume/pan. */
enum class ChainParam : int
{
    Amd,  // amplitude modulation depth
    Amf,  // amplitude modulation frequency
    Eqf,  // EQ frequency
    Eqg,  // EQ gain (64 = 0 dB)
    Fltf, // filter base (high-pass cutoff)
    Fltw, // filter width (low-pass sits this far above the base)
    Fltq, // filter resonance
    Srr,  // sample-rate reduction
    Dist, // distortion
    Vol,  // volume (100 = 0 dB)
    Pan,  // pan (64 = centre)
    Fx1Type, Fx1A, Fx1B, // effect slot 1: right after the machine
    Fx2Type, Fx2A, Fx2B, // effect slot 2: after the filter
    // ANALOG section (the Jomox-style chain after the machine): noise in, analog filter with its own envelope, VCA
    Amr,  // AM frequency mode: < 64 fixed Hz (AMF), >= 64 a ratio to the voice's pitch
    Nois, // noise mixed in before the filter
    Ncol, // noise colour: white -> pink -> metallic
    Ndec, // noise envelope decay
    Acut, // analog filter cutoff (127 = open; with RES 0 and ENV 64 the section is bypassed)
    Ares, // analog filter resonance
    Aenv, // filter envelope amount (64 = none, above opens, below closes)
    Adec, // filter envelope decay
    Amdl, // filter model: 0..31 LADDER 24 dB low-pass, then the 12 dB state-variable morph LP -> BP -> HP
    Vdec, // VCA decay after the filter (127 = off)
    Count
};

/** Effect types for the two FX slots. The 0..127 type parameter is split into equal ranges. */
enum class FxType : int
{
    Off = 0,
    Drive,
    Fuzz,
    Fold,
    Crush,
    Comb,
    Ring,
    Echo,
    XMod,
    Count
};

constexpr int kNumFxTypes = static_cast<int> (FxType::Count);
FxType fxTypeFromValue (float v127);
float fxTypeToValue (FxType type); // centre of the type's range
const char* fxTypeName (FxType type);
bool fxTypeFromName (std::string_view name, FxType& out);

constexpr int kNumChainParams = static_cast<int> (ChainParam::Count);

struct ChainParamInfo
{
    const char* id;   // lower-case key, e.g. "srr"
    const char* name; // display name, e.g. "SRR"
    float defaultValue;
};

const ChainParamInfo& chainParamInfo (ChainParam p);

/** Everything that defines one voice. All values are 0..127. */
/** Audio data for the SAMPLE machine (mono). Owned by the host, shared read-only with the voice. */
struct SampleData
{
    std::vector<float> data;
    double rate = 44100.0;
};

struct VoiceParams
{
    MachineType machine = MachineType::PulseKick;
    int variant = 0;
    std::array<float, kNumSynParams> syn {};
    std::array<float, kNumChainParams> chain {};

    VoiceParams();

    float& operator[] (ChainParam p) { return chain[static_cast<size_t> (p)]; }
    float operator[] (ChainParam p) const { return chain[static_cast<size_t> (p)]; }

    /** Switches the machine and loads its default synth parameters. */
    void setMachine (MachineType type);

    bool operator== (const VoiceParams& other) const;
    bool operator!= (const VoiceParams& other) const { return ! (*this == other); }
};

/** Sets a parameter by name. Accepts chain ids ("srr"), "syn1".."syn8", or a synth parameter
    name of the current machine ("ramp"). Case-insensitive. Returns false for unknown keys. */
bool setParamByName (VoiceParams& params, std::string_view key, float value);

/** The default kit: twelve voices in four banks of three (A low end, B skins, C hats / cymbals, D metal and bits). */
constexpr int kNumVoices = 12;
constexpr int kBankSize = 3;
std::array<VoiceParams, kNumVoices> defaultKit();

/** A kit: 12 voices plus PATCH links and TWIST settings. Kit 0 is CLASSIC (no links, TWIST off). */
struct KitLink { int source, target, type; float amount; }; // 0-based voices; type = LinkType index (1 TRIG, 2 CHOKE, 3 DUCK)
struct Kit
{
    const char* name = "";
    std::array<VoiceParams, kNumVoices> voices;
    std::vector<KitLink> links;
    std::array<bool, 6> twistOn {};                    // FILL, SHATTER, RATCHET, GHOST, DROP, MADNESS
    std::array<int, 6> twistDepth { 4, 5, 3, 4, 3, 2 };
    int masterMode = 0; // MasterMode index
    int badKeys = 0;    // parameter names the kit uses that do not exist (kept at 0 by a test)
};
constexpr int kNumKits = 8;
Kit makeKit (int index);

/** Families: every machine (and variant) belongs to one. A voice is named FAMILY·ROLE, the role comes from its slot. */
enum class Family : int { Anlg = 0, Fm, Phys, Bit, Smpl, Disc, Mod, Volt, Gnd, Count };
constexpr int kNumFamilies = static_cast<int> (Family::Count);
Family familyOf (MachineType type, int variant);
const char* familyName (Family f);
/** Role of a voice slot: A BD B2 LT, B SD CP RS, C CH OH CY, D CB PC NS. */
const char* roleName (int voice);

} // namespace dvd
