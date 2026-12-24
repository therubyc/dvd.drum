#include "dvd/Life.h"

#include <algorithm>
#include <cmath>

namespace dvd
{
namespace
{
constexpr uint32_t kSeed = 4287;
constexpr int kStepsPerBar = 16;

uint32_t mix (uint32_t h)
{
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return h ^ (h >> 16);
}

/** -1..1, always the same for the same place and lane. */
float noise (uint32_t seed, int64_t place, int lane)
{
    const uint32_t h = mix (mix (seed + 0x9e3779b9u * static_cast<uint32_t> (place)) + 0x85ebca6bu * static_cast<uint32_t> (lane + 1));
    return static_cast<float> (h & 0xffffffu) / 8388607.5f - 1.0f;
}

/** A new target per unit of x, joined smoothly. */
float slow (uint32_t seed, double x, int lane)
{
    const double base = std::floor (x);
    auto f = static_cast<float> (x - base);
    f = f * f * (3.0f - 2.0f * f);
    const float a = noise (seed, static_cast<int64_t> (base), lane), b = noise (seed, static_cast<int64_t> (base) + 1, lane);
    return a + f * (b - a);
}

/** Two bars of dynamics: strong beats, light sixteenths in between, a small lift at the turn. */
float accentAt (int64_t sixteenth)
{
    const int s = static_cast<int> (((sixteenth % (2 * kStepsPerBar)) + 2 * kStepsPerBar) % (2 * kStepsPerBar));
    const int step = s % kStepsPerBar, beat = step / 4, sub = step % 4;
    float a = sub == 0 ? (beat % 2 ? 1.4f : 1.0f) : sub == 2 ? 0.2f : -1.1f;
    if (sub == 3 && beat % 2)
        a += 0.3f;
    if (s >= 2 * kStepsPerBar - 4 && sub)
        a += 0.35f;
    return a;
}

float accent (double sixteenth)
{
    const double base = std::floor (sixteenth);
    const auto f = static_cast<float> (sixteenth - base);
    const float a = accentAt (static_cast<int64_t> (base)), b = accentAt (static_cast<int64_t> (base) + 1);
    return a + f * (b - a);
}
} // namespace

void Life::prepare (double sampleRate)
{
    sampleRate_ = sampleRate;
    reset();
}

void Life::reset()
{
    memory_.fill ({});
    count_ = 0;
}

HitShape Life::hit (int voice, float velocity, double sixteenth, bool synced, int64_t clock)
{
    HitShape shape;
    if (voice < 0 || voice >= kNumVoices)
        return shape;

    auto& mem = memory_[static_cast<size_t> (voice)];
    const double gapMs = mem.last >= 0 && clock >= mem.last ? 1000.0 * static_cast<double> (clock - mem.last) / sampleRate_ : 1.0e9;
    mem.last = clock;
    mem.charge *= std::exp (-gapMs / 180.0);
    const auto charge = static_cast<float> (mem.charge);
    mem.charge = std::min (1.0, mem.charge + 0.45);
    ++count_;

    // a place is 1/24 of a sixteenth while the host runs, the running number of the hit otherwise
    const int64_t place = synced ? std::llround (sixteenth * 24.0) : count_;
    const double bar = synced ? sixteenth / kStepsPerBar : static_cast<double> (clock) / sampleRate_ * 0.5;
    const uint32_t own = kSeed + static_cast<uint32_t> (voice + 1) * 7919u;
    float db = 0.0f, cents = 0.0f, stretch = 0.0f;

    if (life_ > 0.0f)
    {
        const float acc = synced ? accent (sixteenth) : 0.0f;
        const auto dense = static_cast<float> (std::exp (-gapMs / 180.0));
        db += life_ * (2.25f * acc + 1.4f * slow (kSeed, bar, 8) + noise (own, place, 0) - 0.8f * dense);
        cents += life_ * (8.0f * slow (kSeed, bar, 9) + 7.0f * noise (own, place, 1));
        stretch += life_ * (0.24f * slow (kSeed, bar, 10) + 0.18f * noise (own, place, 2) - 0.15f * dense);
        shape.tilt += life_ * (0.12f * acc + 0.16f * slow (kSeed, bar, 11) + 0.3f * noise (own, place, 3) - 0.12f * dense);
    }
    if (dna_ > 0.0f)
    {
        static constexpr std::array<float, 8> kFatigue { 0.24f, 0.18f, 0.12f, 0.22f, 0.17f, 0.25f, 0.16f, 0.16f };
        const float worn = charge * kFatigue[static_cast<size_t> (voice % 8)];
        const float n = noise (own, place, 4), wander = 0.65f * slow (own, bar * 1.25, 5), part = noise (own, 0, 6);
        const float level = 1.0f + dna_ * (0.30f * n + 0.18f * wander - 0.65f * worn);
        db += 20.0f * std::log10 (std::max (0.05f, level)) + (velocity >= 0.79f ? 0.6f * dna_ : 0.0f);
        cents += dna_ * (22.0f * n + 34.0f * wander + 18.0f * part);
        stretch += dna_ * (0.42f * n + 0.10f * wander - 0.85f * worn);
        shape.tilt += dna_ * (0.28f * n + 0.25f * wander + 0.15f * part - worn);
    }
    shape.gain = std::pow (10.0f, db / 20.0f);
    shape.semitones = std::clamp (cents, -75.0f, 75.0f) / 100.0f;
    shape.decay = std::clamp (std::exp (stretch), 0.35f, 2.2f);
    shape.tilt = std::clamp (shape.tilt, -0.6f, 0.6f);
    return shape;
}
} // namespace dvd
