#pragma once

// The machines of the newer families (FM, PHYS, BIT, DISC, MOD). Each family has its own way of making
// sound; every machine has variants for the roles of a kit (BD, SD, CP, CH, OH, CY, RS ...).

#include "dvd/Chain.h"
#include "dvd/Common.h"
#include "dvd/Params.h"

#include <array>
#include <vector>

namespace dvd
{
class FamilyVoice
{
public:
    void prepare (double sampleRate, uint32_t seed);
    void set (MachineType type, int variant, const std::array<float, kNumSynParams>& p);
    void trigger (float velocity, float pitchMul);
    float process (float fmMul);
    bool isActive() const { return active_; }
    void stop() { active_ = false; }
    /** Base pitch of the current hit in Hz (for AM RATIO). */
    float pitchHz() const { return hz_ * pitchMul_; }
    void syncPhase() { ph_.fill (0.0); }

private:
    void derive();
    float fm();
    float plate();
    float rom();
    float disc();
    float mod();
    float volt();
    float voltNoise();
    float spring (float x);
    void prepareDecimator();
    float decimate (float x); // one step at kOver times the sample rate
    float efm (int k, float rate); // EFM bit stream k (two streams), run lengths 3T..11T

    double sr_ = 48000.0;
    MachineType type_ = MachineType::Off;
    int variant_ = 0;
    std::array<float, kNumSynParams> p_ {};
    bool active_ = false;
    float vel_ = 1.0f, pitchMul_ = 1.0f, fmMul_ = 1.0f;
    Rng rng_;
    uint32_t hitSeed_ = 1;
    int64_t t_ = 0; // samples since the hit

    // shared
    float hz_ = 100.0f, amp_ = 0.0f, ampCoef_ = 0.0f, env2_ = 0.0f, env2Coef_ = 0.0f, env3_ = 0.0f, env3Coef_ = 0.0f;
    float gain_ = 1.0f, drive_ = 0.0f;
    std::array<double, 6> ph_ {};
    Svf f1_, f2_, top_; // top_: rounds off the very top of hats and cymbals

    // FM and MOD oscillators run oversampled: their sidebands would fold back as whistling tones otherwise
    static constexpr int kOver = 4;
    std::array<Svf, 3> dec_ {};

    // FM
    float ratio_ = 1.0f, index_ = 0.0f, fdbk_ = 0.0f, noise_ = 0.0f, sweep_ = 0.0f, prevMod_ = 0.0f, prevMod2_ = 0.0f;
    bool metal_ = false;
    int bursts_ = 0;

    // PLATE: up to 20 two-pole resonators, or a Karplus-Strong string
    static constexpr int kModes = 20;
    int modes_ = 0;
    std::array<float, kModes> mRatio_ {}, mW_ {}, mR_ {}, mG_ {}, y1_ {}, y2_ {}, mCos_ {}, mSin_ {};
    float bend_ = 0.0f, strike_ = 1.0f, strikeState_ = 0.0f, noiseExc_ = 0.0f;
    int strikeLen_ = 1;
    std::vector<float> line_;
    int lineLen_ = 100, linePos_ = 0;
    float damp_ = 0.5f, lineLp_ = 0.0f;

    // ROM12
    const std::vector<float>* romData_ = nullptr;
    double romPos_ = 0.0, romInc_ = 1.0, holdPhase_ = 0.0, holdInc_ = 1.0;
    float romHeld_ = 0.0f, steps_ = 2047.0f, grit_ = 0.0f, toneCoef_ = 1.0f, toneState_ = 0.0f;

    // DISC
    std::array<float, 2> efmLevel_ { 1.0f, 1.0f }, efmLeft_ {};
    std::array<uint32_t, 2> efmRng_ {};
    float rate_ = 8000.0f, err_ = 0.0f, servo_ = 0.0f, body_ = 0.5f, held_ = 0.0f;
    int retries_ = 0, retryLen_ = 0, retryGap_ = 0, drop_ = 0;

    // MOD
    float wave_ = 0.0f, lfoHz_ = 2.0f, lfoDepth_ = 0.0f, rnd_ = 0.0f, fmIdx_ = 0.0f, penv_ = 0.0f;
    float hitSemis_ = 0.0f, sh_ = 0.0f, shTarget_ = 0.0f, shSmooth_ = 0.0f, prevOut_ = 0.0f;
    double lfoPh_ = 0.0;

    // VOLT: the VCA closes like a transistor, not like a pure exponential: (1 + knee) e^-t/tau - knee, squared
    float knee_ = 1.0f, bend_a_ = 0.0f, attack_ = 0.0f, mix_ = 0.5f, body2_ = 1.0f, burstHz_ = 90.0f, springMix_ = 0.0f;
    float pulse_ = 0.0f, pulseCoef_ = 0.0f, ratio2_ = 1.0f, ratio3_ = 1.0f;
    std::array<std::vector<float>, 5> spring_ {}; // three loops and two all-passes
    std::array<int, 5> springPos_ {};
    std::array<float, 3> springLp_ {};
    float springFb_ = 0.7f;
    int springLeft_ = 0;
};

} // namespace dvd
