#include "dvd/Hats.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dvd
{
namespace
{
#include "HatRom.inc"

constexpr double kRomRate = 32000.0;
constexpr float kSqrtHalf = 0.7071f;
constexpr int kSilentSamples = 512;

/** 1 / RMS of the first 100 ms of every take, so that all of them come out equally loud. */
template <int Size>
std::array<float, 3> makeGains (const int8_t (&rom)[3][Size])
{
    std::array<float, 3> g {};
    for (size_t k = 0; k < 3; ++k)
    {
        double e = 0.0;
        const int n = std::min (Size, 3200);
        for (int i = 0; i < n; ++i)
            e += static_cast<double> (rom[k][i]) * rom[k][i];
        g[k] = static_cast<float> (127.0 / std::sqrt (e / n));
    }
    return g;
}
const std::array<float, 3> kRingGain = makeGains (kRing);
const std::array<float, 3> kBodyGain = makeGains (kBody);

float sine (float phase) { return std::sin (kTwoPi * phase); }

float step (float& phase, float hz, double sr)
{
    phase += hz / static_cast<float> (sr);
    phase -= std::floor (phase);
    return phase;
}

/** Rounds off the jump of a square wave. */
float blep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
} // namespace

void HatVoice::prepare (double sampleRate, uint32_t seed)
{
    sr_ = sampleRate;
    rng_.seed (seed * 31u + 7u);
    active_ = false;
    for (auto& ph : sq_)
        ph = 0.5f + 0.5f * rng_.bipolar();
    // WHIP: a room of forty reflections within 75 ms, always the same one
    room_.assign (static_cast<size_t> (0.08 * sr_) + 2, 0.0f);
    Rng r;
    r.seed (99);
    for (size_t k = 0; k < taps_.size(); ++k)
    {
        taps_[k] = 1 + static_cast<int> ((static_cast<double> (k) + 0.5 + 0.45 * r.bipolar()) / static_cast<double> (taps_.size()) * 0.075 * sr_);
        tapGain_[k] = (r.bipolar() < 0.0f ? -1.0f : 1.0f) / std::sqrt (static_cast<float> (taps_.size()));
    }
    slice_.assign (static_cast<size_t> (0.09 * sr_) + 2, 0.0f);
    toneCoef_ = 1.0f - std::exp (-kTwoPi * 5000.0f / static_cast<float> (sr_));
    set (variant_, p_);
}

void HatVoice::set (int variant, const std::array<float, kNumSynParams>& p)
{
    if (variant != variant_)
        active_ = false;
    variant_ = variant;
    p_ = p;
    tune_ = std::exp2 ((p[0] - 64.0f) / 31.5f);                       // two octaves both ways
    stretch_ = std::exp2 ((p[1] - 64.0f) / 32.0f);
    const float o = p[2];
    open_ = o >= 64.0f;
    if (variant == Ride)
        tail_ = 0.25f + 0.75f * std::min (o, 127.0f) / 100.0f;        // from a hand on the ride to letting it ring
    else
        stretch_ *= open_ ? 0.35f + 0.65f * (o - 64.0f) / 63.0f : 1.0f + 2.0f * o / 64.0f; // closed .. pedal .. half open .. open
    bright_ = std::exp2 ((p[3] - 64.0f) / 32.0f);
    character_ = p[4] / 64.0f;
    strike_ = p[5] / 64.0f;
    steps_ = p[6] >= 126.0f ? 0.0f : std::exp2 (2.0f + 6.0f * p[6] / 127.0f) - 1.0f; // 64 = six bits
    drive_ = norm127 (p[7]);
}

void HatVoice::trigger (float velocity, float pitchMul)
{
    vel_ = velocity;
    pitchMul_ = pitchMul;
    active_ = true;
    n_ = 0;
    time_ = scaled_ = 0.0f;
    romAt_ = 0.0;
    silent_ = 0;
    wobble_ = 1.0f + 0.003f * rng_.bipolar();
    take_ = (take_ + 1) % 3;
    toneState_ = smear_ = 0.0f;
    for (auto& f : f_)
        f.reset();
    for (auto& f : moving_)
        f.reset();
    for (auto& ph : fm_)
        ph = 0.5f + 0.5f * rng_.bipolar();
    std::fill (room_.begin(), room_.end(), 0.0f);
    roomAt_ = 0;
    sliceLen_ = 0;

    auto cut = [this] (int k, float hz, float q) { f_[static_cast<size_t> (k)].setCutoff (sr_, std::min (hz, static_cast<float> (sr_) * 0.45f), q); };
    const float tune = std::clamp (tune_ * pitchMul_, 0.25f, 4.0f);
    // 0..2 the squares, 3 stroke noise, 4 stroke ping, 5/6 darken, 7..11 the variant's own
    cut (0, 7100.0f * std::sqrt (tune), 1.6f);
    cut (1, 7400.0f, 0.9f);
    cut (2, 4200.0f, 0.8f);
    cut (3, 7000.0f, kSqrtHalf);
    cut (4, 3300.0f, 1.5f);
    cut (5, 7000.0f, kSqrtHalf);
    cut (6, variant_ == Glass ? 8500.0f : 9500.0f, 0.6f);
    cut (7, 6500.0f, kSqrtHalf);
    cut (8, 6500.0f, kSqrtHalf);
    cut (9, 420.0f, kSqrtHalf);
    switch (variant_)
    {
        case Glass: cut (7, open_ ? 3800.0f : 4200.0f, 0.8f); cut (8, open_ ? 2300.0f : 2500.0f, kSqrtHalf); break;
        case Error: cut (9, 500.0f, kSqrtHalf); break;
        case Whip:  cut (7, 5000.0f, kSqrtHalf); cut (8, 4300.0f, 0.9f); cut (9, 400.0f, kSqrtHalf); cut (10, 900.0f, kSqrtHalf); cut (11, 5200.0f, kSqrtHalf); break;
        case Ride:  cut (9, 350.0f, kSqrtHalf); break;
        default: break;
    }
}

float HatVoice::rom (const int8_t* data, int size, int loop, double at) const
{
    if (at >= size - 1)
    {
        if (loop < 0)
            return 0.0f;
        at = loop + std::fmod (at - loop, static_cast<double> (size - 1 - loop));
    }
    const auto i = static_cast<int> (at);
    const auto f = static_cast<float> (at - i);
    return (crush (data[i] / 127.0f) * (1.0f - f) + crush (data[i + 1] / 127.0f) * f);
}

float HatVoice::body (int take)
{
    const auto k = static_cast<size_t> (take);
    // stepped at the recording's own rate while there are few bits: that edge is part of the sound
    return rom (kBody[k], kBodySize, 0, steps_ > 0.0f ? std::floor (romAt_) : romAt_) * kBodyGain[k];
}

float HatVoice::ringing (int take)
{
    const auto k = static_cast<size_t> (take);
    return rom (kRing[k], kRingSize, kRingSize / 2, romAt_) * kRingGain[k];
}

float HatVoice::squares (bool open)
{
    static constexpr std::array<float, 6> hz { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float x = 0.0f;
    for (size_t k = 0; k < hz.size(); ++k)
    {
        const float f = std::min (hz[k] * tune_ * pitchMul_ * fmMul_, 6000.0f), dt = f / static_cast<float> (sr_), ph = step (sq_[k], f, sr_);
        x += (ph < 0.5f ? 1.0f : -1.0f) + blep (ph, dt) - blep (ph < 0.5f ? ph + 0.5f : ph - 0.5f, dt);
    }
    float l, b, h;
    f_[0].tick (x / 6.0f, l, b, h);
    const float e = plateau (0.004f, (open ? 0.115f : 0.013f) * stretch_ * (0.8f + 0.3f * vel_));
    // the gate only lets one half of the wave through: that is where the hiss between the lines comes from
    const float y = std::tanh (1.6f * std::max (b * f_[0].k * e * (2.0f + 3.0f * vel_) * std::max (0.1f, variant_ == Squares ? character_ : 1.0f), 0.0f));
    return f_[2].highpass (f_[1].highpass (y));
}

float HatVoice::darken (float x)
{
    const float w = std::exp (-scaled_ / (variant_ == Glass ? 0.06f : 0.05f));
    return w * (x + 0.2f * f_[5].highpass (x)) + (1.0f - w) * 1.05f * f_[6].lowpass (x);
}

float HatVoice::stroke()
{
    float l, b, h;
    f_[4].tick (n_ == 0 ? static_cast<float> (sr_ / 48000.0) : 0.0f, l, b, h);
    return vel_ * strike_ * (0.5f * f_[3].highpass (rng_.bipolar() * 1.7f) * std::exp (-time_ / 0.0012f) + 7.0f * b * f_[4].k);
}

/** A band-pass that travels: hz[] at times[] (seconds), straight lines in between. */
float HatVoice::sweep (float x, const float* times, const float* hz, int n, float q, int band)
{
    auto& f = moving_[static_cast<size_t> (band)];
    if (n_ % 16 == 0)
    {
        int k = 0;
        while (k < n - 2 && scaled_ >= times[k + 1])
            ++k;
        const float u = std::clamp ((scaled_ - times[k]) / (times[k + 1] - times[k]), 0.0f, 1.0f), t = std::sqrt (tune_ * pitchMul_);
        f.setCutoff (sr_, std::clamp ((hz[k] + u * (hz[k + 1] - hz[k])) * t, 100.0f, static_cast<float> (sr_) * 0.42f), q);
    }
    float l, b, h;
    f.tick (x, l, b, h);
    return b * f.k;
}

float HatVoice::room (float x)
{
    const int n = static_cast<int> (room_.size());
    room_[static_cast<size_t> (roomAt_)] = x;
    float y = 0.0f;
    for (size_t k = 0; k < taps_.size(); ++k)
    {
        int i = roomAt_ - taps_[k];
        y += tapGain_[k] * room_[static_cast<size_t> (i < 0 ? i + n : i)];
    }
    if (++roomAt_ >= n)
        roomAt_ = 0;
    return 2.3f * f_[11].lowpass (f_[10].highpass (y)); // the two filters take most of it away
}

float HatVoice::closed()
{
    const float soft = 0.75f + 0.25f * vel_;
    switch (variant_)
    {
        case Squares:
            return squares (false) * 1.3f + (strike_ - 1.0f) * 0.2f * stroke();
        case Metal:
        case Error:
        {
            const float z = body (0) * 0.45f, edge = 0.25f * vel_ * strike_ * z * std::max (0.0f, 1.0f - time_ / 0.002f);
            const float y = f_[9].highpass (z) * plateau (0.013f * stretch_, 0.019f * stretch_ * soft) + edge;
            return variant_ == Error ? std::tanh (1.5f * y) * 0.9f : y;
        }
        case Glass:
        {
            static constexpr std::array<std::array<float, 3>, 5> ops { { { 3180.0f, 1.414f, 0.7f }, { 3910.0f, 1.873f, 0.7f }, { 4730.0f, 1.732f, 0.8f }, { 5870.0f, 1.291f, 0.7f }, { 6890.0f, 0.618f, 0.5f } } };
            smear_ += 0.11f * (rng_.bipolar() - smear_); // a slow random push on every operator: no line stands still
            const float index = (3.0f + 2.0f * vel_) * (0.5f + 0.5f * std::exp (-scaled_ / 0.018f)) * character_, t = tune_ * pitchMul_ * fmMul_;
            float y = 0.0f;
            for (size_t k = 0; k < ops.size(); ++k)
            {
                const float hz = ops[k][0] * t, m2 = sine (step (fm_[k * 3], hz * ops[k][1] * 0.37f + 137.0f, sr_));
                const float m = std::sin (kTwoPi * step (fm_[k * 3 + 1], hz * ops[k][1], sr_) + 2.2f * m2 + 4.0f * smear_);
                y += ops[k][2] * std::sin (kTwoPi * step (fm_[k * 3 + 2], hz, sr_) + index * m);
            }
            return 0.3f * f_[8].highpass (f_[7].highpass (y * 0.92f + 0.8f * body (1))) * plateau (0.010f * stretch_, 0.018f * stretch_) + (strike_ - 1.0f) * 0.1f * stroke();
        }
        case Voice:
        {
            static constexpr std::array<float, 3> at { 0.0f, 0.018f, 0.05f }, low { 2300.0f, 1500.0f, 1250.0f }, high { 5200.0f, 3600.0f, 3000.0f };
            const float metal = body (2) * 0.45f, x = metal * 1.1f + 1.6f * squares (true);
            const float mouth = sweep (x, at.data(), low.data(), 3, 3.2f, 0) + 0.9f * sweep (x, at.data(), high.data(), 3, 4.0f, 1);
            const float y = (character_ * mouth + 0.1f * f_[7].highpass (x) + std::max (0.0f, 1.0f - character_) * 0.35f * x) * plateau (0.022f * stretch_, 0.012f * stretch_ * (0.7f + 0.4f * vel_));
            return std::tanh (1.8f * y) + 0.22f * strike_ * f_[8].highpass (metal) * plateau (0.006f, 0.012f);
        }
        default: // WHIP
        {
            static constexpr std::array<float, 5> at { 0.0f, 0.006f, 0.016f, 0.034f, 0.07f }, hz { 9000.0f, 6200.0f, 4000.0f, 2500.0f, 1700.0f };
            std::array<float, 5> dive = hz;
            for (auto& f : dive)
                f = 9000.0f * std::pow (f / 9000.0f, character_);
            const float x = body (1) * 0.45f + squares (true);
            float y = 2.2f * sweep (x, at.data(), dive.data(), 5, 2.6f, 0) + 0.18f * f_[7].highpass (x);
            y = std::tanh (3.2f * y * plateau (0.014f * stretch_, 0.014f * stretch_ * (0.7f + 0.4f * vel_))) + 0.35f * vel_ * strike_ * f_[3].highpass (rng_.bipolar()) * std::exp (-time_ / 0.0011f);
            float l, b, h;
            f_[8].tick (y, l, b, h);
            y -= 0.45f * b * f_[8].k;
            const float gate = scaled_ < 0.085f ? 1.0f : std::exp (-(scaled_ - 0.085f) / 0.004f);
            return 0.6f * f_[9].highpass (y + 0.55f * room (y) * gate);
        }
    }
}

float HatVoice::open()
{
    const float d = stretch_;
    switch (variant_)
    {
        case Squares:
            return squares (true) * 1.3f + (strike_ - 1.0f) * 0.2f * stroke();
        case Metal:
        {
            float x = ringing (0);
            if (character_ > 1.0f) // a second pair, a hair faster: the lines beat
                x = (x + (character_ - 1.0f) * rom (kRing[0], kRingSize, kRingSize / 2, romAt_ * 1.0061) * kRingGain[0]) / character_;
            else
                x = character_ * x + (1.0f - character_) * body (0);
            return 0.2f * f_[9].highpass (darken (x)) * fall (0.045f * d, 0.135f * d, 0.55f) + 0.10f * stroke();
        }
        case Glass:
        {
            static constexpr std::array<std::array<float, 3>, 6> ops { { { 3180.0f, 1.414f, 0.6f }, { 3910.0f, 1.873f, 0.7f }, { 4730.0f, 1.732f, 0.9f }, { 5870.0f, 1.291f, 0.8f }, { 6890.0f, 0.618f, 0.7f }, { 8230.0f, 1.55f, 0.5f } } };
            const float index = (1.1f + 0.5f * std::exp (-scaled_ / 0.03f)) * character_, t = tune_ * pitchMul_ * fmMul_;
            float y = 0.0f;
            for (size_t k = 0; k < ops.size(); ++k)
                for (size_t j = 0; j < 2; ++j) // steady pairs that beat against each other
                {
                    const float hz = std::min (ops[k][0] * t * (j ? 1.0037f : 1.0f), static_cast<float> (sr_) * 0.45f);
                    y += ops[k][2] * std::sin (kTwoPi * step (fm_[k * 4 + j * 2 + 1], hz, sr_) + index * sine (step (fm_[k * 4 + j * 2], std::min (hz * ops[k][1], static_cast<float> (sr_) * 0.45f), sr_)));
                }
            const float x = f_[8].highpass (f_[7].highpass (y * 0.575f + 1.1f * ringing (1)));
            return 0.2f * darken (x) * fall (0.045f * d, 0.13f * d, 0.5f) + 0.03f * stroke();
        }
        case Voice:
        {
            static constexpr std::array<float, 3> at { 0.0f, 0.05f, 0.16f }, low { 1900.0f, 1450.0f, 1250.0f }, high { 4600.0f, 3500.0f, 3000.0f };
            const float x = ringing (2);
            const float mouth = 1.75f * (sweep (x, at.data(), low.data(), 3, 3.2f, 0) + 0.9f * sweep (x, at.data(), high.data(), 3, 4.0f, 1) + 0.1f * f_[7].highpass (x));
            return 0.2f * 0.75f * (darken (x) + character_ * mouth) * fall (0.045f * d, 0.13f * d, 0.55f) + 0.08f * stroke();
        }
        case Error:
        {
            const auto sr = static_cast<float> (sr_);
            const float y = 0.2f * darken (ringing (0));
            const int stick = std::min (static_cast<int> (0.075f * std::min (1.1f, std::max (0.4f, d)) * sr), static_cast<int> (slice_.size()) - 1); // here the laser gets stuck
            const int len = static_cast<int> (0.0215f * sr / std::clamp (tune_, 0.7f, 2.0f));
            if (n_ < stick)
            {
                slice_[static_cast<size_t> (n_)] = y;
                return y * fall (0.05f * d, 0.14f * d, 0.5f) + 0.10f * stroke();
            }
            const auto since = static_cast<int> (n_ - stick);
            const int round_ = since / len, i = since % len, reps = static_cast<int> (std::lround (5.0f * character_));
            float out = y * fall (0.05f * d, 0.14f * d, 0.5f) * 0.25f * std::exp (-static_cast<float> (since) / sr / 0.03f);
            if (round_ < reps && stick > len) // the same slice again, every second time read with one bit less
            {
                const float edge = std::min (1.0f, static_cast<float> (std::min (i, len - 1 - i)) / 48.0f), q = std::exp2 (5.0f - static_cast<float> (std::min (round_ / 2, 3)));
                const float x = slice_[static_cast<size_t> (stick - len + i)] * edge;
                out += std::round (x / 0.7f * q) / q * 0.7f * 0.75f * std::pow (0.82f, static_cast<float> (round_)) * std::exp (-static_cast<float> (i) / (0.012f * sr));
            }
            return out;
        }
        default: // WHIP
        {
            static constexpr std::array<float, 4> at { 0.0f, 0.018f, 0.05f, 0.12f }, hz { 8500.0f, 6200.0f, 4400.0f, 3300.0f };
            std::array<float, 4> dive = hz;
            for (auto& f : dive)
                f = 8500.0f * std::pow (f / 8500.0f, character_);
            const float x = ringing (1);
            float y = 0.32f * std::tanh (1.1f * (0.55f * darken (x) + 0.8f * 1.9f * sweep (x, at.data(), dive.data(), 4, 2.0f, 0)) * fall (0.045f * d, 0.10f * d, 0.55f));
            const float gate = scaled_ < 0.1f ? 1.0f : std::exp (-(scaled_ - 0.1f) / 0.005f);
            return f_[9].highpass (y + 0.3f * room (y) * gate) + 0.16f * stroke();
        }
    }
}

float HatVoice::ride()
{
    const auto k = static_cast<size_t> (take_);
    const double at = steps_ > 0.0f ? std::floor (romAt_) : romAt_;
    float x = rom (kRide[k], kRideSize, kRideLoop, at);
    if (character_ > 1.0f)
        x = (x + (character_ - 1.0f) * rom (kRide[k], kRideSize, kRideLoop, at * 1.0043)) / character_;
    const float e = 0.55f * std::exp (-time_ / 0.045f) + 0.45f * tail_ * std::exp (-time_ / (0.34f * stretch_));
    const float stick = romAt_ < kStickSize - 1 ? rom (kStick[k], kStickSize, -1, romAt_) * std::exp (-time_ / 0.006f) : 0.0f;
    return f_[9].highpass (x * e) + 0.25f * strike_ * stick;
}

float HatVoice::process (float fmMul)
{
    if (! active_)
        return 0.0f;
    fmMul_ = fmMul;
    time_ = static_cast<float> (static_cast<double> (n_) / sr_);
    scaled_ = time_ / std::max (0.25f, stretch_);
    float y = variant_ == Ride ? ride() : open_ ? open() : closed();
    romAt_ += kRomRate / sr_ * static_cast<double> (tune_ * pitchMul_ * fmMul_ * wobble_);
    ++n_;

    if (bright_ != 1.0f)
    {
        toneState_ += toneCoef_ * (y - toneState_);
        y = toneState_ * std::min (1.0f, 1.0f / std::sqrt (bright_)) + (y - toneState_) * std::min (bright_, 2.5f);
    }
    if (drive_ > 0.0f)
    {
        const float g = 1.0f + 9.0f * drive_ * drive_;
        y = std::tanh (g * y) / std::sqrt (g);
    }
    y *= variant_ == Ride ? vel_ : 0.25f + 0.75f * vel_;
    silent_ = std::abs (y) < 1.0e-5f ? silent_ + 1 : 0;
    if (silent_ > kSilentSamples && time_ > 0.12f)
        active_ = false;
    return y;
}
} // namespace dvd
