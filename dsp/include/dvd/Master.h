#pragma once

#include "dvd/Chain.h"
#include "dvd/Circuit.h"
#include "dvd/Common.h"

#include <array>
#include <cstring>
#include <vector>

namespace dvd
{
enum class MasterMode : int
{
    Clean = 0, // transparent
    Tape,      // soft saturation, gentle high roll-off, slow wow
    Console,   // asymmetric drive, glue, analog weight
    Bit,       // 12-bit, reduced sample rate
    Space,     // a small room around everything
    Riot,      // brutal: hard clip, pumping compression, dirt
    Pure,      // CIRCUIT (dvd.bass): clean mixer with headroom, analog ladder and VCA
    Iron,      // CIRCUIT: biased mixer, even harmonics, warm
    Fault,     // CIRCUIT: low-headroom overload with supply sag
    Count
};

constexpr int kNumMasterModes = static_cast<int> (MasterMode::Count);
const char* masterModeName (MasterMode mode);

/** Master parameters, all 0..1 except mode. POLISH is the one-move finishing chain. */
struct MasterParams
{
    MasterMode mode = MasterMode::Clean;
    float polish = 0.0f, drive = 0.0f, glue = 0.0f, air = 0.0f, width = 0.5f, volume = 1.0f;
    float cutoff = 1.0f, resonance = 0.0f;
    float space = 0.5f; // SPACE reverb amount 0..1 (0.5 = the original level) // bus filter (dvd.bass ladder); cutoff 1 = open, no filter
    int oversampling = 2;                  // CIRCUIT internal rate factor: 2 or 4
    bool operator== (const MasterParams& o) const { return std::memcmp (this, &o, sizeof (MasterParams)) == 0; } // exact, also for floats
    bool operator!= (const MasterParams& o) const { return ! (*this == o); }
};

/** The master bus: character (mode) -> glue compressor -> air shelf -> width -> polish limiter -> volume.
    With the defaults (CLEAN, everything neutral) it passes the signal through unchanged. */
class Master
{
public:
    void prepare (double sampleRate);
    void setParams (const MasterParams& params);
    void process (float* left, float* right, int numSamples);

private:
    float character (float x, int channel);
    float saturate (float x, int channel);
    bool circuitMode() const { return p_.mode == MasterMode::Pure || p_.mode == MasterMode::Iron || p_.mode == MasterMode::Fault; }
    std::array<circuit::Channel, 2> circuit_;
    float busHz_ = 20000.0f;
    bool busOn_ = false;
    int osFactor_ = 2;

    double sampleRate_ = 48000.0;
    MasterParams p_;
    bool neutral_ = true;

    // derived
    float driveGain_ = 1.0f, satMakeup_ = 1.0f, satMix_ = 0.0f, circLevel_ = 1.0f, spaceWet_ = 0.9f, knee_ = 0.5f;
    float compThresh_ = 1.0f, compRatio_ = 1.0f, compAtt_ = 0.0f, compRel_ = 0.0f, compMakeup_ = 1.0f, compEnv_ = 0.0f;
    Biquad airL_, airR_;
    bool airOn_ = false;
    float sideGain_ = 1.0f, ceiling_ = 1.0f, outGain_ = 1.0f;
    bool limit_ = false;

    // TAPE
    std::array<float, 2> tapeLp_ {};
    float tapeCoef_ = 1.0f, wowPhase_ = 0.0f;
    // BIT
    std::array<float, 2> held_ {};
    float bitPhase_ = 0.0f;
    // SPACE: four combs and two all-passes per channel
    std::array<std::vector<float>, 8> comb_;
    std::array<int, 8> combPos_ {};
    std::array<float, 8> combLp_ {};
    std::array<std::vector<float>, 4> ap_;
    std::array<int, 4> apPos_ {};
};

} // namespace dvd
