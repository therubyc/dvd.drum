#pragma once

#include "dvd/Circuit.h"
#include "dvd/Common.h"
#include "dvd/Fx.h"
#include "dvd/Params.h"

namespace dvd
{
/** RBJ biquad, used for the peaking EQ. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void setPeaking (double sampleRate, float hz, float q, float gainDb);
    void reset() { z1 = z2 = 0; }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

/** Topology-preserving state-variable filter (12 dB/oct). */
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1;
    float ic1 = 0, ic2 = 0;

    void setCutoff (double sampleRate, float hz, float q);
    void reset() { ic1 = ic2 = 0; }

    void tick (float x, float& low, float& band, float& high)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        low = v2;
        band = v1;
        high = x - k * v1 - v2;
    }

    float lowpass (float x) { float l, b, h; tick (x, l, b, h); return l; }
    float highpass (float x) { float l, b, h; tick (x, l, b, h); return h; }
};

/** The per-voice chain: FX1 -> AMD -> ANALOG (noise in, analog filter with envelope, VCA) -> EQ -> FILTER -> FX2
    -> SRR -> DIST -> VOL/PAN. */
class Chain
{
public:
    void prepare (double sampleRate);
    void setParams (const std::array<float, kNumChainParams>& chain);

    /** Called on every trigger: restarts the AM oscillator and the ANALOG envelopes so each hit sounds the same.
        pitchHz: the machine's pitch for this hit (AM RATIO). */
    void trigger (float velocity = 1.0f, float pitchHz = 0.0f)
    {
        amPhase_ = 0.0f;
        if (amRatio_ && pitchHz > 0.0f)
            amInc_ = std::min (pitchHz * amRatioMul_ / static_cast<float> (sampleRate_), 0.45f);
        noiseEnv_ = velocity;
        fEnv_ = 1.0f;
        vca_ = 1.0f;
        fx1_.trigger();
        fx2_.trigger();
    }

    /** `sources`: current machine sample of every voice (for XMOD), or null. */
    void process (float x, const float* sources, float& left, float& right)
    {
        if (fx1_.isOn())
            x = fx1_.process (x, sources);

        if (amDepth_ > 0.0f)
        {
            const float m = std::sin (kTwoPi * amPhase_);
            amPhase_ += amInc_;
            if (amPhase_ >= 1.0f)
                amPhase_ -= 1.0f;
            x *= (1.0f - amDepth_) + amDepth_ * m;
        }

        if (analogOn_)
            x = analog (x);

        if (eqOn_)
            x = eq_.process (x);
        if (hpOn_)
            x = hp_.highpass (x);
        if (lpOn_)
            x = lp_.lowpass (x);

        if (fx2_.isOn())
            x = fx2_.process (x, sources);

        if (srrOn_)
        {
            srrPhase_ += srrRate_;
            if (srrPhase_ >= 1.0f)
            {
                srrPhase_ -= 1.0f;
                held_ = x;
            }
            x = held_;
        }

        if (distOn_)
            x = std::tanh (distDrive_ * x) * distMakeup_;

        left = x * gainL_;
        right = x * gainR_;
    }

private:
    void updateDerived();
    float analog (float x);
    float noiseSample();

    double sampleRate_ = 48000.0;
    std::array<float, kNumChainParams> p_ {};
    bool hasParams_ = false;

    float amDepth_ = 0, amInc_ = 0, amPhase_ = 0;
    bool eqOn_ = false;
    Biquad eq_;
    bool hpOn_ = false, lpOn_ = false;
    Svf hp_, lp_;
    bool srrOn_ = false;
    float srrRate_ = 1, srrPhase_ = 0, held_ = 0;
    bool distOn_ = false;
    float distDrive_ = 1, distMakeup_ = 1;
    float gainL_ = 1, gainR_ = 1;
    FxSlot fx1_, fx2_;

    // ANALOG
    bool analogOn_ = false, amRatio_ = false, noiseOn_ = false, filterOn_ = false, vcaOn_ = false, ladder_ = true;
    float amRatioMul_ = 1.0f;
    float noiseAmt_ = 0.0f, noiseEnv_ = 0.0f, noiseCoef_ = 0.0f, colour_ = 0.0f;
    float pink_[3] {}, metalPh_[3] {}, metalInc_[3] {};
    Rng rng_;
    float cut_ = 18000.0f, res_ = 0.0f, envOct_ = 0.0f, fEnv_ = 0.0f, fCoef_ = 0.0f, morph_ = 0.0f;
    float vca_ = 1.0f, vcaCoef_ = 1.0f;
    circuit::Ladder lad_;
    float aIc1_ = 0.0f, aIc2_ = 0.0f;
};

} // namespace dvd
