#include "dvd/Master.h"

namespace dvd
{
namespace
{
    const std::array<const char*, kNumMasterModes> kModeNames { "CLEAN", "TAPE", "CONSOLE", "BIT", "SPACE", "RIOT", "PURE", "IRON", "FAULT" };
    constexpr std::array<int, 4> kCombLen { 1116, 1188, 1277, 1356 };  // Freeverb lengths at 44.1 kHz
    constexpr std::array<int, 2> kApLen { 556, 441 };
} // namespace

const char* masterModeName (MasterMode mode)
{
    const int i = static_cast<int> (mode);
    return kModeNames[static_cast<size_t> ((i >= 0 && i < kNumMasterModes) ? i : 0)];
}

void Master::prepare (double sampleRate)
{
    sampleRate_ = sampleRate;
    const double scale = sampleRate / 44100.0;
    for (int c = 0; c < 8; ++c)
    {
        comb_[static_cast<size_t> (c)].assign (static_cast<size_t> (kCombLen[static_cast<size_t> (c % 4)] * scale) + static_cast<size_t> (c >= 4 ? 23 : 0) + 1, 0.0f);
        combPos_[static_cast<size_t> (c)] = 0;
        combLp_[static_cast<size_t> (c)] = 0.0f;
    }
    for (int a = 0; a < 4; ++a)
    {
        ap_[static_cast<size_t> (a)].assign (static_cast<size_t> (kApLen[static_cast<size_t> (a % 2)] * scale) + static_cast<size_t> (a >= 2 ? 17 : 0) + 1, 0.0f);
        apPos_[static_cast<size_t> (a)] = 0;
    }
    compEnv_ = 0.0f;
    tapeLp_.fill (0.0f);
    held_.fill (0.0f);
    airL_.reset();
    airR_.reset();
    osFactor_ = 0; // force the CIRCUIT channels to be prepared in setParams
    setParams (p_);
}

void Master::setParams (const MasterParams& params)
{
    p_ = params;
    const float sr = static_cast<float> (sampleRate_);
    const MasterMode m = p_.mode;
    const float pol = clampf (p_.polish, 0.0f, 1.0f);

    // character drive: each mode leans in its own direction
    const float modeDrive = m == MasterMode::Riot ? 8.0f : m == MasterMode::Console ? 2.0f : m == MasterMode::Tape ? 1.6f : 1.0f;
    driveGain_ = dbToGain (p_.drive * 24.0f + pol * 3.0f) * (m == MasterMode::Clean ? 1.0f : modeDrive);
    satMakeup_ = 1.0f / std::sqrt (driveGain_);

    // glue compressor (RIOT pumps hard)
    const float glue = clampf (p_.glue + pol * 0.4f + (m == MasterMode::Console ? 0.25f : 0.0f) + (m == MasterMode::Riot ? 0.7f : 0.0f), 0.0f, 1.0f);
    compThresh_ = dbToGain (-glue * 24.0f);
    compRatio_ = 1.0f + glue * (m == MasterMode::Riot ? 12.0f : 3.0f);
    compAtt_ = 1.0f - std::exp (-1.0f / ((m == MasterMode::Riot ? 0.001f : 0.01f) * sr));
    compRel_ = 1.0f - std::exp (-1.0f / ((m == MasterMode::Riot ? 0.08f : 0.15f) * sr));
    compMakeup_ = 1.0f + glue * (m == MasterMode::Riot ? 2.0f : 0.8f);

    // air: high shelf up to +8 dB at 9 kHz, approximated with a broad peak
    const float airDb = (p_.air + pol * 0.4f) * 8.0f;
    airOn_ = airDb > 0.05f;
    if (airOn_)
    {
        airL_.setPeaking (sampleRate_, std::min (11000.0f, sr * 0.45f), 0.5f, airDb);
        airR_.setPeaking (sampleRate_, std::min (11000.0f, sr * 0.45f), 0.5f, airDb);
    }

    sideGain_ = clampf (p_.width, 0.0f, 1.0f) * 2.0f;
    limit_ = true; // whenever the master does anything at all, keep it under the ceiling
    ceiling_ = dbToGain (-0.3f);
    outGain_ = clampf (p_.volume, 0.0f, 2.0f);
    tapeCoef_ = 1.0f - std::exp (-kTwoPi * 12000.0f / sr);

    busOn_ = p_.cutoff < 0.995f;
    busHz_ = 20.0f * std::exp2 (clampf (p_.cutoff, 0.0f, 1.0f) * 10.0f);
    const int os = p_.oversampling >= 4 ? 4 : 2;
    if (os != osFactor_)
    {
        osFactor_ = os;
        for (auto& c : circuit_)
            c.prepare (os);
    }

    neutral_ = ! busOn_ && m == MasterMode::Clean && p_.drive <= 0.0f && glue <= 0.0f && ! airOn_ && std::abs (sideGain_ - 1.0f) < 1.0e-6f && pol <= 0.0f && outGain_ == 1.0f;
}

float Master::character (float x, int ch)
{
    switch (p_.mode)
    {
        case MasterMode::Clean:
            return p_.drive > 0.0f ? std::tanh (x * driveGain_) * satMakeup_ * 1.5f : x;
        case MasterMode::Tape:
        {
            const float s = std::tanh (x * driveGain_ + 0.05f) - std::tanh (0.05f);
            tapeLp_[static_cast<size_t> (ch)] += tapeCoef_ * (s - tapeLp_[static_cast<size_t> (ch)]);
            return tapeLp_[static_cast<size_t> (ch)] * satMakeup_ * 1.5f;
        }
        case MasterMode::Console:
        {
            const float d = x * driveGain_;
            return std::tanh (d + 0.15f * d * d) * satMakeup_ * 1.4f;
        }
        case MasterMode::Bit:
        {
            const float q = std::round (std::tanh (x * driveGain_) * 2047.0f) / 2047.0f;
            return q;
        }
        case MasterMode::Space:
            return std::tanh (x * driveGain_ * 0.8f) * satMakeup_ * 1.5f;
        case MasterMode::Riot:
            return clampf (x * driveGain_, -1.0f, 1.0f) * 0.7f + std::tanh (x * driveGain_ * 3.0f) * 0.3f;
        case MasterMode::Pure:
        case MasterMode::Iron:
        case MasterMode::Fault:
        case MasterMode::Count:
            break;
    }
    return x;
}

void Master::process (float* left, float* right, int numSamples)
{
    if (neutral_)
        return;

    const float sr = static_cast<float> (sampleRate_);
    for (int i = 0; i < numSamples; ++i)
    {
        float l, r;
        if (circuitMode() || busOn_)
        {
            // CIRCUIT: the dvd.bass mixer -> ladder -> VCA, also the bus filter for the classic modes
            const auto prof = p_.mode == MasterMode::Iron ? circuit::Profile::Iron : p_.mode == MasterMode::Fault ? circuit::Profile::Fault : circuit::Profile::Pure;
            const float drv = circuitMode() ? clampf (p_.drive + clampf (p_.polish, 0.0f, 1.0f) * 0.2f, 0.0f, 1.0f) : 0.0f;
            const float inL = circuitMode() ? left[i] : character (left[i], 0), inR = circuitMode() ? right[i] : character (right[i], 1);
            l = circuit_[0].process (inL, prof, drv, busHz_, busOn_, p_.resonance, sr, osFactor_);
            r = circuit_[1].process (inR, prof, drv, busHz_, busOn_, p_.resonance, sr, osFactor_);
        }
        else
        {
            l = character (left[i], 0);
            r = character (right[i], 1);
        }

        if (p_.mode == MasterMode::Bit)
        {
            bitPhase_ += 26000.0f / sr; // sample-and-hold at 26 kHz
            if (bitPhase_ >= 1.0f) { bitPhase_ -= 1.0f; held_[0] = l; held_[1] = r; }
            l = held_[0];
            r = held_[1];
        }
        if (p_.mode == MasterMode::Tape)
        {
            wowPhase_ += 0.6f / sr; // slow wow as a tiny level wobble
            if (wowPhase_ >= 1.0f) wowPhase_ -= 1.0f;
            const float w = 1.0f + 0.01f * std::sin (kTwoPi * wowPhase_);
            l *= w;
            r *= w;
        }
        if (p_.mode == MasterMode::Space)
        {
            const float in = (l + r) * 0.015f;
            float outs[2] = { 0.0f, 0.0f };
            for (int c = 0; c < 8; ++c)
            {
                auto& buf = comb_[static_cast<size_t> (c)];
                auto& pos = combPos_[static_cast<size_t> (c)];
                const float y = buf[static_cast<size_t> (pos)];
                combLp_[static_cast<size_t> (c)] += 0.6f * (y - combLp_[static_cast<size_t> (c)]);
                buf[static_cast<size_t> (pos)] = in + combLp_[static_cast<size_t> (c)] * 0.82f;
                pos = (pos + 1) % static_cast<int> (buf.size());
                outs[c / 4] += y;
            }
            for (int a = 0; a < 4; ++a)
            {
                auto& buf = ap_[static_cast<size_t> (a)];
                auto& pos = apPos_[static_cast<size_t> (a)];
                const int ch = a / 2;
                const float bo = buf[static_cast<size_t> (pos)];
                buf[static_cast<size_t> (pos)] = outs[ch] + bo * 0.5f;
                outs[ch] = bo - outs[ch];
                pos = (pos + 1) % static_cast<int> (buf.size());
            }
            l += outs[0] * 0.9f;
            r += outs[1] * 0.9f;
        }

        // glue compressor, stereo linked
        if (compRatio_ > 1.0f)
        {
            const float level = std::max (std::abs (l), std::abs (r));
            compEnv_ += (level > compEnv_ ? compAtt_ : compRel_) * (level - compEnv_);
            float g = 1.0f;
            if (compEnv_ > compThresh_)
                g = std::pow (compEnv_ / compThresh_, 1.0f / compRatio_ - 1.0f);
            l *= g * compMakeup_;
            r *= g * compMakeup_;
        }

        if (airOn_)
        {
            l = airL_.process (l);
            r = airR_.process (r);
        }

        if (std::abs (sideGain_ - 1.0f) > 1.0e-6f)
        {
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * sideGain_;
            l = mid + side;
            r = mid - side;
        }

        l *= outGain_;
        r *= outGain_;
        if (limit_)
        {
            // soft ceiling just under 0 dBFS
            l = ceiling_ * std::tanh (l / ceiling_);
            r = ceiling_ * std::tanh (r / ceiling_);
        }
        left[i] = l;
        right[i] = r;
    }
}

} // namespace dvd
