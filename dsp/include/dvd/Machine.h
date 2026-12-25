#pragma once

#include "dvd/Chain.h"
#include "dvd/Circuit.h"
#include "dvd/Common.h"
#include "dvd/Families.h"
#include "dvd/Hats.h"
#include "dvd/Params.h"

#include <atomic>

namespace dvd
{
/** The sound source of one voice. Holds the state for every machine type and runs the selected one. */
class MachineVoice
{
public:
    void prepare (double sampleRate, uint32_t seed);

    /** Switching machines silences the voice. */
    void setMachine (MachineType type);
    MachineType machine() const { return type_; }

    /** Can be called at any time; changes apply to a sound that is already ringing. */
    void setParams (const std::array<float, kNumSynParams>& syn);

    /** Machine variant ("type"), e.g. SKIN: TOM / SNARE / CONGA ... */
    void setVariant (int variant);

    /** semitones: pitch offset for this hit only (oscillator/modal/metal machines; noise-based ones ignore it). */
    void trigger (float velocity, float semitones = 0.0f);
    float process();
    bool isActive() const { return active_; }
    /** Pitch of the current hit in Hz, roughly (for AM RATIO in the chain). */
    float pitchHz() const;
    /** PATCH FM: pitch multiplier applied on top of the per-hit pitch (1 = none). */
    void setFm (float mul) { fmMul_ = mul; }
    /** PATCH SYNC: restarts the oscillator phases without a new envelope. */
    /** SAMPLE: the audio to play (may be swapped at any time; a ringing hit keeps its buffer). */
    void setSample (const SampleData* s) { sample_.store (s, std::memory_order_release); }
    void syncPhase() { fam_.syncPhase(); hat_.syncPhase(); phase_ = modPhase_ = car2Phase_ = ringPhase_ = 0.0; sqPhase_.fill (0.0); bellPhase_.fill (0.0); }

private:
    void updateDerived();
    static bool isFamily (MachineType t) { return t >= MachineType::FmDrum && t < MachineType::HatRide; }
    FamilyVoice fam_;
    HatVoice hat_;

    double sampleRate_ = 48000.0;
    MachineType type_ = MachineType::Off;
    int variant_ = 0;
    std::array<float, kNumSynParams> syn_ {};
    bool active_ = false;
    float velocity_ = 1.0f, pitchMul_ = 1.0f, fmMul_ = 1.0f;
    Rng rng_;

    // amplitude envelope
    float amp_ = 0.0f, ampCoef_ = 0.0f;

    // oscillator + pitch ramp
    double phase_ = 0.0;
    float baseHz_ = 50.0f, rampSemis_ = 0.0f, pitchEnv_ = 0.0f, pitchEnvCoef_ = 0.0f, startPhase_ = 0.0f;

    // PULSE extras
    float noiseAmount_ = 0.0f, noiseEnv_ = 0.0f, noiseCoef_ = 0.0f;
    float harmK_ = 1.0f, harmNorm_ = 1.0f;
    float clipDrive_ = 1.0f, clipNorm_ = 1.0f;

    // GND NOISE tone filter, DEEP tone filter
    float toneCoef_ = 1.0f, toneState_ = 0.0f;
    bool toneOpen_ = true;

    // DEEP: linear-Hz sweep, hold stage, drive, click
    float bendRatio_ = 1.0f, sweep_ = 0.0f, sweepCoef_ = 0.0f;
    int holdSamples_ = 0, holdRemaining_ = 0;
    float driveK_ = 1.0f, driveNorm_ = 1.0f;
    float clickAmount_ = 0.0f, clickEnv_ = 0.0f, clickCoef_ = 0.0f;
    int preSamples_ = 0; // DIODE: the trigger pulse before the oscillator is reset
    // CIRCUIT: excitation -> mixer -> dvd.bass ladder (2x) -> VCA
    circuit::Ladder ladder_;
    float circRes_ = 0.0f, circPenv_ = 0.0f, circPdecCoef_ = 0.0f, circExc_ = 0.0f, circDrive_ = 1.0f, circColour_ = 0.39f;
    int circProfile_ = 1, circBurst_ = 0;
    float circPrevIn_ = 0.0f;

    // GND IMP
    int impulseLength_ = 1, impulseRemaining_ = 0;

    // METAL
    double modPhase_ = 0.0, car2Phase_ = 0.0;
    float ratio_ = 1.0f, index_ = 0.0f, indexEnv_ = 0.0f, indexCoef_ = 0.0f;
    float feedback_ = 0.0f, prevMod_ = 0.0f, prevMod2_ = 0.0f;
    float spread_ = 0.0f, spreadRatio_ = 1.0f, sweepSemis_ = 0.0f;

    // SKIN: six modal resonators
    static constexpr int kModes = 6;
    std::array<float, kModes> modeRatio_ {}, modeWeight_ {}, modeR_ {}, modeY1_ {}, modeY2_ {};
    float skinBendSemis_ = 0.0f, skinBendEnv_ = 0.0f, skinBendCoef_ = 0.0f;
    int strikeLength_ = 1, strikeRemaining_ = 0;
    float strikeCoef_ = 1.0f, strikeState_ = 0.0f, strikeGain_ = 1.0f;
    // BOOM
    float accent_ = 0.0f;

    // SIX / CYM: six squares, bell partials, shimmer, filters
    std::array<double, 6> sqPhase_ {};
    std::array<float, 6> sqInc_ {};
    std::array<double, 3> bellPhase_ {};
    std::array<float, 3> bellInc_ {};
    Svf bp_, hp_, bp2_;
    bool classic_ = false; // SIX CL CLOSED / CL OPEN: two bands, click, 6-bit grit
    // TIN CLOSED / OPEN: a 6-bit, 32 kHz metal sample (made once, our own) through an analog VCA
    bool rom_ = false, romOpen_ = false;
    // SAMPLE
    std::atomic<const SampleData*> sample_ { nullptr };
    const SampleData* playing_ = nullptr;
    double smpPos_ = 0.0, smpEnd_ = 0.0, smpPitch_ = 1.0, smpStartFrac_ = 0.0, smpLenFrac_ = 1.0;
    float smpSteps_ = 0.0f;
    double romPos_ = 0.0, romInc_ = 1.0;
    float romSteps_ = 31.0f, romGain_ = 1.0f;
    float metal_ = 1.0f, bellAmp_ = 0.0f, bellEnv_ = 0.0f, bellCoef_ = 0.0f, shimInc_ = 0.0f, shimDepth_ = 0.0f, shimPhase_ = 0.0f;
    float attackEnv_ = 1.0f, attackCoef_ = 0.0f, metalGain_ = 1.0f;
    bool china_ = false;
    // CYM (non-classic): body band + wash band with their own envelopes, ring products, stick click, bloom
    bool cymNew_ = false;
    float envB_ = 0.0f, envW_ = 0.0f, coefB_ = 1.0f, coefW_ = 1.0f, cymRing_ = 0.0f, cymNoise_ = 0.0f, cymClick_ = 0.0f, gainB_ = 1.0f, gainW_ = 1.0f;

    // CLAP
    int burstCount_ = 4, burstIndex_ = 0, burstCounter_ = 0, nextBurst_ = 0, burstGap_ = 400;
    float burstEnv_ = 0.0f, burstCoef_ = 0.0f, tailEnv_ = 0.0f, tailCoef_ = 0.0f, tailLevel_ = 0.5f, jitter_ = 0.0f, color_ = 0.5f;
    bool tailStarted_ = false;

    // CHIP
    float duty_ = 0.5f, ringRatio_ = 1.0f, ringAmt_ = 0.0f, zapEnv_ = 0.0f, zapCoef_ = 0.0f, zapSemis_ = 0.0f, held_ = 0.0f;
    int wave_ = 0, arpLen_ = 1, arpIdx_ = 0, arpSamples_ = 1000, arpCounter_ = 0;
    std::array<float, 4> arp_ {};
    double ringPhase_ = 0.0;

    float skinGain_ = 1.0f, buzz_ = 0.0f, buzzHp_ = 0.0f, buzzPrev_ = 0.0f, skinEnv_ = 0.0f, skinEnvCoef_ = 0.0f;
};

} // namespace dvd
