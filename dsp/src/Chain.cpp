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

    fx1_.set (fxTypeFromValue (get (ChainParam::Fx1Type)), get (ChainParam::Fx1A), get (ChainParam::Fx1B));
    fx2_.set (fxTypeFromValue (get (ChainParam::Fx2Type)), get (ChainParam::Fx2A), get (ChainParam::Fx2B));
}

} // namespace dvd
