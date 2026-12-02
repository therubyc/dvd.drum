#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dvd
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float clampf (float x, float lo, float hi) { return std::min (std::max (x, lo), hi); }

/** All user parameters use the range 0..127 (like MIDI controllers). */
inline float norm127 (float v) { return clampf (v, 0.0f, 127.0f) / 127.0f; }

/** Exponential mapping of a 0..127 parameter onto [lo, hi] (lo, hi > 0). */
inline float expMap (float v127, float lo, float hi) { return lo * std::pow (hi / lo, norm127 (v127)); }

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

/** Per-sample multiplier that makes a signal fall by 60 dB in `seconds`. */
inline float decayCoef (float seconds, double sampleRate)
{
    const double s = std::max (static_cast<double> (seconds), 1.0e-4);
    return static_cast<float> (std::exp (std::log (0.001) / (s * sampleRate)));
}

/** Small, fast, deterministic noise source (xorshift32). */
struct Rng
{
    uint32_t state = 0x12345678u;

    void seed (uint32_t s) { state = (s != 0) ? s : 0x9e3779b9u; }

    /** White noise in [-1, 1). */
    float bipolar()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float> (static_cast<int32_t> (state)) * (1.0f / 2147483648.0f);
    }
};

} // namespace dvd
