#pragma once

// HAT RIDE: hi-hats that all differ in what makes the metal - six squares, a recorded pair of cymbals in few bits,
// smeared FM - and three that carry a trait of their own (a vowel, a read error, a falling crack), plus a ride.

#include "dvd/Chain.h"
#include "dvd/Common.h"
#include "dvd/Params.h"

#include <array>
#include <vector>

namespace dvd
{
class HatVoice
{
public:
    enum Variant { Squares = 0, Metal, Glass, Voice, Error, Whip, Ride };

    void prepare (double sampleRate, uint32_t seed);
    void set (int variant, const std::array<float, kNumSynParams>& p);
    void trigger (float velocity, float pitchMul);
    float process (float fmMul);
    bool isActive() const { return active_; }
    void stop() { active_ = false; }
    void syncPhase() { sq_.fill (0.0f); fm_.fill (0.0f); }

private:
    float squares (bool open);          // six free-running squares through the gate, steep high-pass
    float rom (const int8_t* data, int size, int loop, double at) const;
    float body (int take);              // closed hats: the pressed recording, stepped at its own rate
    float ringing (int take);           // open hats: the recording with its lines, few bits, rounded off again
    float darken (float x);             // the top goes first
    float stroke();
    float sweep (float x, const float* times, const float* hz, int n, float q, int band);
    float room (float x);
    float closed();
    float open();
    float ride();
    float crush (float x) const { return steps_ > 0.0f ? std::round (x * steps_) / steps_ : x; }
    /** Stays up for `hold` seconds, then falls: the plateau is the body of a hat. */
    float plateau (float hold, float tau) const { return std::exp (-std::max (time_ - hold, 0.0f) / tau) * (1.0f - std::exp (-time_ / 0.0003f)); }
    /** An open hat: falls fast, then rings on quietly. */
    float fall (float fast, float slow, float mix) const
    {
        const float t = std::max (time_ - 0.016f, 0.0f);
        return (mix * std::exp (-t / fast) + (1.0f - mix) * std::exp (-t / slow)) * (1.0f - std::exp (-time_ / 0.0004f));
    }

    double sr_ = 48000.0;
    int variant_ = 0;
    std::array<float, kNumSynParams> p_ {};
    bool active_ = false, open_ = false;
    float vel_ = 1.0f, pitchMul_ = 1.0f, fmMul_ = 1.0f, tune_ = 1.0f, stretch_ = 1.0f, character_ = 1.0f, strike_ = 1.0f, bright_ = 1.0f, steps_ = 31.0f, drive_ = 0.0f, tail_ = 1.0f;
    Rng rng_;
    int64_t n_ = 0;
    float time_ = 0.0f, scaled_ = 0.0f; // seconds since the hit
    double romAt_ = 0.0;
    float wobble_ = 1.0f, quiet_ = 0.0f, toneState_ = 0.0f, toneCoef_ = 0.5f, smear_ = 0.0f;
    int take_ = 0, silent_ = 0;

    std::array<float, 6> sq_ {};
    std::array<float, 24> fm_ {};
    std::array<Svf, 12> f_ {};
    std::array<Svf, 2> moving_ {};
    std::vector<float> room_, slice_;
    std::array<int, 40> taps_ {};
    std::array<float, 40> tapGain_ {};
    int roomAt_ = 0, sliceLen_ = 0;
};
} // namespace dvd
