#include "dvd/Chain.h"

namespace dvd
{
void Biquad::setPeaking (double sampleRate, float hz, float q, float gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * 3.141592653589793 * hz / sampleRate;
    const double alpha = std::sin (w0) / (2.0 * q);
    const double cosw = std::cos (w0);
    const double a0 = 1.0 + alpha / A;

    b0 = static_cast<float> ((1.0 + alpha * A) / a0);
    b1 = static_cast<float> ((-2.0 * cosw) / a0);
    b2 = static_cast<float> ((1.0 - alpha * A) / a0);
    a1 = static_cast<float> ((-2.0 * cosw) / a0);
    a2 = static_cast<float> ((1.0 - alpha / A) / a0);
}

void Svf::setCutoff (double sampleRate, float hz, float q)
{
    const double g = std::tan (3.141592653589793 * hz / sampleRate);
    k = 1.0f / q;
    a1 = static_cast<float> (1.0 / (1.0 + g * (g + k)));
    a2 = static_cast<float> (g * a1);
    a3 = static_cast<float> (g * a2);
}

void Chain::prepare (double sampleRate)
{
    sampleRate_ = sampleRate;
    eq_.reset();
    hp_.reset();
    lp_.reset();
    amPhase_ = srrPhase_ = held_ = 0.0f;
    lad_.reset();
    aIc1_ = aIc2_ = 0.0f;
    noiseEnv_ = fEnv_ = 0.0f;
    vca_ = 1.0f;
    fx1_.prepare (sampleRate);
    fx2_.prepare (sampleRate);
    if (hasParams_)
        updateDerived();
}

void Chain::setParams (const std::array<float, kNumChainParams>& chain)
{
    if (hasParams_ && chain == p_)
        return;
    p_ = chain;
    hasParams_ = true;
    updateDerived();
}

void Chain::updateDerived()
{
    const auto get = [this] (ChainParam p) { return p_[static_cast<size_t> (p)]; };
    const double sr = sampleRate_;
    const float nyquistGuard = static_cast<float> (sr * 0.45);

    // AMD / AMF
    amDepth_ = norm127 (get (ChainParam::Amd));
    amInc_ = expMap (get (ChainParam::Amf), 1.0f, 4000.0f) / static_cast<float> (sr);

    // EQ: peaking bell, +-18 dB around EQG = 64
    const float eqDb = (clampf (get (ChainParam::Eqg), 0.0f, 127.0f) - 64.0f) / 64.0f * 18.0f;
    eqOn_ = std::abs (eqDb) > 0.01f;
    if (eqOn_)
        eq_.setPeaking (sr, std::min (expMap (get (ChainParam::Eqf), 30.0f, 16000.0f), nyquistGuard), 1.0f, eqDb);

    // FILTER: high-pass at the base, low-pass FLTW (0..10 octaves) above it
    const float q = 0.5f * std::pow (40.0f, norm127 (get (ChainParam::Fltq)));
    const float base = expMap (get (ChainParam::Fltf), 20.0f, 18000.0f);
    const float top = base * std::exp2 (norm127 (get (ChainParam::Fltw)) * 10.0f);
    hpOn_ = get (ChainParam::Fltf) > 0.0f;
    lpOn_ = top < std::min (18000.0f, nyquistGuard);
    if (hpOn_)
        hp_.setCutoff (sr, std::min (base, nyquistGuard), q);
    if (lpOn_)
        lp_.setCutoff (sr, std::min (top, nyquistGuard), q);

    // SRR: hold each sample for up to 128 samples
    srrOn_ = get (ChainParam::Srr) > 0.0f;
    srrRate_ = std::exp2 (-norm127 (get (ChainParam::Srr)) * 7.0f);

    // DIST: tanh drive with partial level compensation
    const float d = norm127 (get (ChainParam::Dist));
    distOn_ = d > 0.0f;
    distDrive_ = 1.0f + d * d * 60.0f;
    distMakeup_ = 1.0f / (1.0f + 0.1f * std::log2 (distDrive_));

    // VOL (100 = 0 dB) and equal-power PAN (64 = centre)
    const float vol = clampf (get (ChainParam::Vol), 0.0f, 127.0f) / 100.0f;
    const float gain = vol * vol;
    const float pan = (clampf (get (ChainParam::Pan), 0.0f, 127.0f) - 64.0f) / 63.0f; // -1..+1 (approx.)
    const float angle = (clampf (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    // Normalised so that the centre position is 0 dB on both sides.
    gainL_ = gain * std::cos (angle) * 1.41421356f;
    gainR_ = gain * std::sin (angle) * 1.41421356f;

    // ANALOG: AM RATIO, noise in, analog filter with its own envelope, VCA
    amRatio_ = get (ChainParam::Amr) >= 64.0f;
    amRatioMul_ = expMap (get (ChainParam::Amf), 0.25f, 8.0f);
    noiseAmt_ = norm127 (get (ChainParam::Nois));
    noiseOn_ = noiseAmt_ > 0.0f;
    colour_ = norm127 (get (ChainParam::Ncol));
    noiseCoef_ = decayCoef (expMap (get (ChainParam::Ndec), 0.005f, 2.0f), sr);
    static constexpr float metalHz[3] { 3135.0f, 4287.0f, 5703.0f };
    for (int k = 0; k < 3; ++k)
        metalInc_[k] = metalHz[k] / static_cast<float> (sr);
    filterOn_ = get (ChainParam::Acut) < 127.0f || get (ChainParam::Ares) > 0.0f || std::abs (get (ChainParam::Aenv) - 64.0f) > 0.5f;
    cut_ = expMap (get (ChainParam::Acut), 30.0f, 18000.0f);
    res_ = norm127 (get (ChainParam::Ares));
    envOct_ = (clampf (get (ChainParam::Aenv), 0.0f, 127.0f) - 64.0f) / 63.0f * 7.0f;
    fCoef_ = decayCoef (expMap (get (ChainParam::Adec), 0.005f, 3.0f), sr);
    ladder_ = get (ChainParam::Amdl) < 32.0f;
    morph_ = clampf ((get (ChainParam::Amdl) - 32.0f) / 95.0f, 0.0f, 1.0f);
    vcaOn_ = get (ChainParam::Vdec) < 127.0f;
    vcaCoef_ = decayCoef (expMap (get (ChainParam::Vdec), 0.01f, 4.0f), sr);
    analogOn_ = noiseOn_ || filterOn_ || vcaOn_;
    if (! amRatio_)
        amInc_ = expMap (get (ChainParam::Amf), 1.0f, 4000.0f) / static_cast<float> (sr);

    fx1_.set (fxTypeFromValue (get (ChainParam::Fx1Type)), get (ChainParam::Fx1A), get (ChainParam::Fx1B));
    fx2_.set (fxTypeFromValue (get (ChainParam::Fx2Type)), get (ChainParam::Fx2A), get (ChainParam::Fx2B));
}

float Chain::noiseSample()
{
    const float w = rng_.bipolar();
    // pink (Paul Kellet's economy filter)
    pink_[0] = 0.99765f * pink_[0] + w * 0.0990460f;
    pink_[1] = 0.96300f * pink_[1] + w * 0.2965164f;
    pink_[2] = 0.57000f * pink_[2] + w * 1.0526913f;
    const float pink = (pink_[0] + pink_[1] + pink_[2] + w * 0.1848f) * 0.25f;
    if (colour_ <= 0.5f)
    {
        const float u = colour_ * 2.0f;
        return w + u * (pink - w);
    }
    // metallic: three squares rung against the noise
    float sq = 1.0f;
    for (int k = 0; k < 3; ++k)
    {
        metalPh_[k] += metalInc_[k];
        if (metalPh_[k] >= 1.0f)
            metalPh_[k] -= 1.0f;
        sq *= metalPh_[k] < 0.5f ? 1.0f : -1.0f;
    }
    const float metal = 0.3f * sq + 0.7f * w * sq; // mostly rung noise: the bare squares whistle
    const float u = (colour_ - 0.5f) * 2.0f;
    return pink + u * (metal - pink);
}

float Chain::analog (float x)
{
    if (noiseOn_ && noiseEnv_ > 1.0e-5f)
    {
        x += noiseSample() * noiseAmt_ * noiseEnv_;
        noiseEnv_ *= noiseCoef_;
    }

    if (filterOn_)
    {
        const auto fs = static_cast<float> (sampleRate_);
        float hz = cut_ * std::exp2 (envOct_ * fEnv_);
        fEnv_ *= fCoef_;
        // resonance eases off above 1.5 kHz, where a full peak only screams
        const float res = res_ * (hz > 1500.0f ? 1.0f - 0.5f * (1.0f - 1500.0f / hz) : 1.0f);
        if (ladder_)
        {
            // the dvd.bass ladder, twice oversampled; drive in, level made up for the resonance
            hz = clampf (hz, 20.0f, fs * 0.19f);
            const float in = x * 0.7f;
            float z = lad_.process (in, hz, fs * 2.0f, res * 0.98f, 0.012f);
            z += lad_.process (in, hz, fs * 2.0f, res * 0.98f, 0.012f);
            x = z * 0.5f * (1.0f + res * 1.6f) / 0.7f;
        }
        else
        {
            // 12 dB state-variable filter with soft saturation, morphing LP -> BP -> HP
            hz = clampf (hz, 20.0f, fs * 0.45f);
            const float g = std::tan (kPi * hz / fs);
            const float k = 2.0f - 1.96f * res;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float in = std::tanh (x * 0.8f) / 0.8f;
            const float v3 = in - aIc2_;
            const float v1 = a1 * aIc1_ + a2 * v3;
            const float v2 = aIc2_ + a2 * aIc1_ + a3 * v3;
            aIc1_ = 2.0f * v1 - aIc1_;
            aIc2_ = 2.0f * std::tanh (v2) - aIc2_;
            const float lp = v2, bp = v1, hp = in - k * v1 - v2;
            x = morph_ < 0.5f ? lp + morph_ * 2.0f * (bp - lp) : bp + (morph_ - 0.5f) * 2.0f * (hp - bp);
        }
    }

    if (vcaOn_)
    {
        x *= vca_;
        vca_ *= vcaCoef_;
    }
    return x;
}

} // namespace dvd
