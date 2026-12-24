#include "dvd/Families.h"

#include <algorithm>

namespace dvd
{
namespace
{
    constexpr float kQuiet = 1.0e-5f;

    inline float sat (float x) { return std::tanh (x); }
    inline float semis (float s) { return std::exp2 (s * (1.0f / 12.0f)); }
    inline float bip (float v127) { return (clampf (v127, 0.0f, 127.0f) - 64.0f) / 63.0f; } // 64 = 0, -1..+1
    inline float wrap (double& ph, double inc) { ph += inc; ph -= std::floor (ph); return static_cast<float> (ph); }

    //==========================================================================
    // ROM12: our own drum ROM, synthesised once at 24 kHz and stored at 12 bits.
    constexpr double kRomRate = 24000.0;
    std::vector<float> makeRom12 (int which)
    {
        const double len[] = { 0.9, 0.5, 0.6, 0.25, 1.2, 2.0, 0.2, 1.0 };
        const int n = static_cast<int> (len[std::clamp (which, 0, 7)] * kRomRate);
        std::vector<float> x (static_cast<size_t> (n));
        uint32_t s = 0x2545f491u + static_cast<uint32_t> (which) * 7919u;
        auto noise = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<double> (static_cast<int32_t> (s)) / 2147483648.0; };
        double ph = 0.0, ph2 = 0.0, lp = 0.0, hp = 0.0, prev = 0.0, bpL = 0.0, bpB = 0.0;
        // one simple SVF for band-passed noise
        auto bp = [&] (double in, double f, double q) {
            const double g = std::tan (3.14159265 * f / kRomRate), k = 1.0 / q;
            const double hpv = (in - (g + k) * bpB - bpL) / (1.0 + g * (g + k));
            const double b = g * hpv + bpB; const double l = g * b + bpL;
            bpB = g * hpv + b; bpL = g * b + l; return b;
        };
        double peak = 1.0e-9;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / kRomRate;
            double v = 0.0;
            switch (which)
            {
                case 0: { // BD: falling sine, a short click
                    const double f = 46.0 + 120.0 * std::exp (-t / 0.03);
                    ph += f / kRomRate;
                    v = std::sin (6.2831853 * ph) * std::exp (-t / 0.32) + noise() * std::exp (-t / 0.0015) * 0.5;
                    break; }
                case 1: { // SD: two tones and noise
                    ph += 182.0 / kRomRate; ph2 += 331.0 / kRomRate;
                    const double tone = (std::sin (6.2831853 * ph) + 0.6 * std::sin (6.2831853 * ph2)) * std::exp (-t / 0.09);
                    const double nz = noise(); hp = 0.85 * (hp + nz - prev); prev = nz;
                    v = 0.5 * tone + 0.8 * hp * std::exp (-t / 0.16);
                    break; }
                case 2: { // CP: four bursts and a tail through a band
                    const double bursts[] = { 0.0, 0.011, 0.020, 0.031 };
                    double e = 0.0;
                    for (double b : bursts) if (t >= b) e = std::max (e, std::exp (-(t - b) / 0.006));
                    if (t >= 0.031) e = std::max (e, 0.55 * std::exp (-(t - 0.031) / 0.14));
                    v = bp (noise(), 1150.0, 1.6) * e * 2.2;
                    break; }
                case 3: case 4: { // CH / OH: high noise rung against three squares
                    double sq = 0.0;
                    const double fr[] = { 3310.0, 4790.0, 6120.0 };
                    for (int k = 0; k < 3; ++k) sq += std::fmod (fr[k] * t + 0.31 * k, 1.0) < 0.5 ? 1.0 : -1.0;
                    const double nz = noise(); hp = 0.6 * (hp + nz - prev); prev = nz;
                    v = (0.7 * hp + 0.12 * sq * nz) * std::exp (-t / (which == 3 ? 0.035 : 0.32)) * std::min (1.0, t / 0.0008);
                    break; }
                case 5: { // CY: noise and a cloud of high sines
                    double sum = 0.0;
                    for (int k = 0; k < 14; ++k) sum += std::sin (6.2831853 * (3100.0 + 690.0 * k + 37.0 * k * k) * t + k);
                    const double nz = noise(); hp = 0.7 * (hp + nz - prev); prev = nz;
                    v = (0.6 * hp + 0.05 * sum * (0.5 + 0.5 * nz)) * std::exp (-t / 0.9) * std::min (1.0, t / 0.003);
                    break; }
                case 6: { // RS: high ping and a click
                    ph += 1710.0 / kRomRate; ph2 += 497.0 / kRomRate;
                    v = (std::sin (6.2831853 * ph) + 0.7 * std::sin (6.2831853 * ph2)) * std::exp (-t / 0.018) + noise() * std::exp (-t / 0.001);
                    break; }
                default: { // TOM: falling sine with a breath of noise
                    const double f = 112.0 + 60.0 * std::exp (-t / 0.06);
                    ph += f / kRomRate;
                    lp += 0.2 * (noise() - lp);
                    v = std::sin (6.2831853 * ph) * std::exp (-t / 0.28) + 0.15 * lp * std::exp (-t / 0.05);
                    break; }
            }
            x[static_cast<size_t> (i)] = static_cast<float> (v);
            peak = std::max (peak, std::abs (v));
        }
        for (auto& v : x) // 12 bits
            v = std::round (v / static_cast<float> (peak) * 2047.0f) / 2047.0f;
        return x;
    }
    const std::vector<float>& rom12 (int which)
    {
        static const std::array<std::vector<float>, 8> roms { makeRom12 (0), makeRom12 (1), makeRom12 (2), makeRom12 (3),
                                                              makeRom12 (4), makeRom12 (5), makeRom12 (6), makeRom12 (7) };
        return roms[static_cast<size_t> (std::clamp (which, 0, 7))];
    }

    //==========================================================================
    // PLATE mode tables
    using ModeTable = std::array<float, 20>;
    constexpr ModeTable kMembrane { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.600f, 4.060f, 4.154f, 4.601f };
    // hats and cymbals: many close, uneven modes, so no single one whistles
    constexpr ModeTable kSheet { 1.0f, 1.31f, 1.73f, 2.09f, 2.41f, 2.88f, 3.17f, 3.62f, 4.03f, 4.37f, 4.91f, 5.28f, 5.83f, 6.31f, 6.77f, 7.42f, 7.96f, 8.71f, 9.38f, 10.3f };
    constexpr ModeTable kWood { 1.0f, 2.76f, 5.40f, 8.93f, 13.34f };
    constexpr ModeTable kBar { 1.0f, 3.93f, 9.61f, 16.4f };
    constexpr ModeTable kHands { 1.0f, 1.71f, 2.33f, 3.12f };
} // namespace

void FamilyVoice::prepare (double sampleRate, uint32_t seed)
{
    for (int k = 0; k < 8; ++k)
        (void) rom12 (k); // never build ROMs on the audio thread
    sr_ = sampleRate;
    rng_.seed (seed ^ 0xa5a5a5a5u);
    prepareDecimator();
    line_.assign (static_cast<size_t> (sampleRate / 20.0) + 4, 0.0f);
    static constexpr double loops[5] { 0.0371, 0.0437, 0.0533, 0.0067, 0.0021 };
    for (size_t k = 0; k < spring_.size(); ++k)
        spring_[k].assign (static_cast<size_t> (sampleRate * loops[k]) + 1, 0.0f);
    springPos_.fill (0);
    springLp_.fill (0.0f);
    springLeft_ = 0;
    active_ = false;
    derive();
}

void FamilyVoice::prepareDecimator()
{
    // sixth-order Butterworth just under the top of the band
    static constexpr float q[3] { 0.518f, 0.707f, 1.932f };
    const auto hz = std::min (16000.0f, static_cast<float> (sr_) * 0.36f);
    for (int k = 0; k < 3; ++k)
    {
        dec_[static_cast<size_t> (k)].setCutoff (sr_ * kOver, hz, q[k]);
        dec_[static_cast<size_t> (k)].reset();
    }
}

float FamilyVoice::decimate (float x)
{
    for (auto& d : dec_)
        x = d.lowpass (x);
    return x;
}

void FamilyVoice::set (MachineType type, int variant, const std::array<float, kNumSynParams>& p)
{
    if (type == type_ && variant == variant_ && p == p_)
        return;
    if (type != type_)
        active_ = false;
    type_ = type;
    variant_ = variant;
    p_ = p;
    derive();
}

void FamilyVoice::derive()
{
    const auto& p = p_;
    const double sr = sr_;
    const auto fs = static_cast<float> (sr);
    const float nyq = fs * 0.45f;
    const int v = variant_;
    drive_ = norm127 (p[7]);

    switch (type_)
    {
        case MachineType::FmDrum:
        {
            // PTCH DEC RATI INDX IDEC NOIS FDBK SWEP
            struct R { float lo, hi, dlo, dhi, rmul, imax, swp, noiseHz, noiseQ, hpHz; bool metal; int bursts; float gain; };
            static constexpr std::array<R, 8> rs { {
                { 30.0f, 130.0f, 0.10f, 1.6f, 1.0f, 4.0f, 36.0f, 3500.0f, 0.7f, 0.0f, false, 0, 1.0f },     // BD
                { 110.0f, 420.0f, 0.05f, 0.7f, 1.41f, 6.0f, 12.0f, 4800.0f, 0.8f, 0.0f, false, 0, 0.9f },  // SD
                { 500.0f, 2600.0f, 0.06f, 0.6f, 2.71f, 10.0f, 0.0f, 1300.0f, 1.2f, 300.0f, false, 4, 1.0f }, // CP
                { 320.0f, 1500.0f, 0.015f, 0.25f, 1.0f, 7.0f, 0.0f, 11000.0f, 0.6f, 5000.0f, true, 0, 1.3f }, // CH
                { 320.0f, 1500.0f, 0.12f, 1.6f, 1.0f, 7.0f, 0.0f, 11000.0f, 0.6f, 5000.0f, true, 0, 1.2f },  // OH
                { 240.0f, 1200.0f, 0.6f, 4.5f, 1.0f, 8.0f, 0.0f, 10000.0f, 0.6f, 2800.0f, true, 0, 1.2f },   // CY
                { 700.0f, 3200.0f, 0.008f, 0.12f, 3.5f, 3.0f, 0.0f, 6000.0f, 1.0f, 200.0f, false, 0, 1.0f }, // RS
                { 55.0f, 420.0f, 0.10f, 1.4f, 1.0f, 2.5f, 14.0f, 2500.0f, 0.7f, 0.0f, false, 0, 1.0f },     // TOM
            } };
            const auto& r = rs[static_cast<size_t> (std::clamp (v, 0, 7))];
            hz_ = expMap (p[0], r.lo, r.hi);
            const float dec = r.dlo * std::pow (r.dhi / r.dlo, norm127 (p[1]));
            ampCoef_ = decayCoef (dec, sr);
            ratio_ = expMap (p[2], 0.5f, 8.0f) * r.rmul;
            index_ = norm127 (p[3]) * r.imax;
            env2Coef_ = decayCoef (expMap (p[4], 0.002f, 1.0f), sr); // index envelope
            noise_ = norm127 (p[5]);
            env3Coef_ = decayCoef (dec * (v == 1 ? 0.8f : 0.35f), sr); // noise envelope
            fdbk_ = norm127 (p[6]) * 1.4f;
            sweep_ = norm127 (p[7]) * r.swp;
            drive_ = 0.0f;
            metal_ = r.metal;
            bursts_ = r.bursts;
            f1_.setCutoff (sr, std::min (r.noiseHz, nyq), r.noiseQ);
            f2_.setCutoff (sr, std::min (std::max (r.hpHz, 20.0f), nyq), 0.7f);
            gain_ = r.gain;
            break;
        }

        case MachineType::Plate:
        {
            // PTCH DEC STRK MATR POS BEND INHR NOIS
            const ModeTable* tab = &kSheet;
            float lo = 300.0f, hi = 3000.0f, dlo = 0.05f, dhi = 3.0f;
            switch (v)
            {
                case 0: tab = &kMembrane; lo = 32.0f; hi = 140.0f; dlo = 0.12f; dhi = 1.8f; modes_ = 10; break; // BD
                case 1: tab = &kWood; lo = 350.0f; hi = 2400.0f; dlo = 0.02f; dhi = 0.3f; modes_ = 5; break;    // RS
                case 2: lo = 800.0f; hi = 2600.0f; dlo = 0.02f; dhi = 0.3f; modes_ = 20; break;                   // CH
                case 3: lo = 800.0f; hi = 2600.0f; dlo = 0.2f; dhi = 2.0f; modes_ = 20; break;                    // OH
                case 4: lo = 300.0f; hi = 1600.0f; dlo = 1.0f; dhi = 6.0f; modes_ = 20; break;                     // CY
                case 5: tab = &kBar; lo = 90.0f; hi = 1400.0f; dlo = 0.08f; dhi = 2.0f; modes_ = 4; break;        // BAR
                case 6: tab = &kHands; lo = 600.0f; hi = 2200.0f; dlo = 0.03f; dhi = 0.35f; modes_ = 4; break;     // CP
                default: lo = 40.0f; hi = 1200.0f; dlo = 0.2f; dhi = 6.0f; modes_ = 0; break;                     // PLUCK
            }
            hz_ = expMap (p[0], lo, hi);
            const float dec = dlo * std::pow (dhi / dlo, norm127 (p[1]));
            const float matr = norm127 (p[3]); // 0 wood (high modes die fast) .. 1 metal (all ring)
            const float pos = 0.05f + 0.45f * norm127 (p[4]);
            const float inh = norm127 (p[6]);
            drive_ = 0.0f; // the eighth knob is NOIS here, not DRIV
            bend_ = norm127 (p[5]) * (v == 0 ? 14.0f : 5.0f);
            noiseExc_ = norm127 (p[7]);
            strikeLen_ = 1 + static_cast<int> ((1.0f - norm127 (p[2])) * 0.004f * fs);
            env2Coef_ = decayCoef (0.06f, sr); // bend
            env3Coef_ = decayCoef (v == 6 ? 0.008f : v >= 2 && v <= 4 ? 0.02f : 0.006f, sr); // noise excitation
            const bool sheet = v >= 2 && v <= 4;
            top_.setCutoff (sr, std::min (11000.0f, nyq), 0.6f);
            float norm = 0.0f;
            for (int k = 0; k < kModes; ++k)
            {
                const auto ks = static_cast<size_t> (k);
                const float base = k < modes_ ? (*tab)[ks] : 0.0f;
                mRatio_[ks] = base > 0.0f ? std::pow (base, 1.0f + inh * 0.25f) : 0.0f;
                const float t = dec / (1.0f + (1.0f - matr) * 1.5f * (mRatio_[ks] - 1.0f));
                mR_[ks] = decayCoef (std::max (0.004f, t), sr);
                mG_[ks] = base > 0.0f ? std::abs (std::sin (kPi * static_cast<float> (k + 1) * pos)) / (1.0f + 0.25f * static_cast<float> (k)) : 0.0f;
                if (sheet && base > 0.0f) // even strengths, only the lowest modes held back: a wash, not a note
                    mG_[ks] = (0.35f + 0.65f * mG_[ks] * (1.0f + 0.25f * static_cast<float> (k))) * std::min (1.0f, 0.25f + 0.2f * static_cast<float> (k));
                norm += mG_[ks];
            }
            for (auto& g : mG_)
                g /= std::max (norm, 0.1f);
            if (v == 7)
            {
                damp_ = 0.35f + 0.64f * matr;
                ampCoef_ = decayCoef (dec, sr);
            }
            static constexpr std::array<float, 8> gains { 2.5f, 1.6f, 2.0f, 1.6f, 1.6f, 1.6f, 2.4f, 1.0f };
            gain_ = gains[static_cast<size_t> (std::clamp (v, 0, 7))];
            // noise keeps feeding the ringing modes, so it gets loud fast: NOIS changes the colour, not the level
            gain_ /= 1.0f + noiseExc_ * (v == 6 ? 7.0f : v == 7 ? 0.0f : 1.0f);
            break;
        }

        case MachineType::Rom12:
        {
            // PTCH DEC STRT BITS RATE TONE GRIT DRIV
            romData_ = &rom12 (v);
            hz_ = 100.0f;
            romInc_ = kRomRate / sr * static_cast<double> (expMap (p[0], 0.5f, 2.0f));
            ampCoef_ = p[1] >= 127.0f ? 1.0f : decayCoef (expMap (p[1], 0.02f, 3.0f), sr);
            steps_ = std::exp2 (3.0f + 9.0f * norm127 (p[3]) - 1.0f) - 1.0f;
            holdInc_ = std::exp2 (-norm127 (p[4]) * 3.0);
            toneCoef_ = p[5] >= 127.0f ? 1.0f : 1.0f - std::exp (-kTwoPi * expMap (p[5], 300.0f, 16000.0f) / fs);
            grit_ = norm127 (p[6]);
            gain_ = 0.9f;
            break;
        }

        case MachineType::Disc:
        {
            // PTCH DEC RATE ERR SERV BODY RTRY DRIV
            struct R { float lo, hi, dlo, dhi, rlo, rhi, bpHz, bpQ; };
            static constexpr std::array<R, 8> rs { {
                { 35.0f, 120.0f, 0.12f, 1.5f, 1500.0f, 12000.0f, 2500.0f, 0.8f },   // BD
                { 140.0f, 360.0f, 0.06f, 0.6f, 4000.0f, 30000.0f, 3800.0f, 0.9f },  // SD
                { 600.0f, 2000.0f, 0.06f, 0.5f, 3000.0f, 24000.0f, 1300.0f, 1.4f }, // CP
                { 3000.0f, 9000.0f, 0.015f, 0.25f, 12000.0f, 44000.0f, 7000.0f, 0.7f }, // CH
                { 3000.0f, 9000.0f, 0.12f, 1.4f, 12000.0f, 44000.0f, 7000.0f, 0.7f }, // OH
                { 1500.0f, 6000.0f, 0.6f, 4.0f, 6000.0f, 40000.0f, 4500.0f, 0.6f },  // CY
                { 1500.0f, 4000.0f, 0.006f, 0.08f, 8000.0f, 40000.0f, 3000.0f, 1.0f }, // RS
                { 60.0f, 600.0f, 0.2f, 3.0f, 2000.0f, 20000.0f, 1500.0f, 0.7f },     // NS
            } };
            const auto& r = rs[static_cast<size_t> (std::clamp (v, 0, 7))];
            hz_ = expMap (p[0], r.lo, r.hi);
            ampCoef_ = decayCoef (r.dlo * std::pow (r.dhi / r.dlo, norm127 (p[1])), sr);
            rate_ = expMap (p[2], r.rlo, r.rhi);
            err_ = norm127 (p[3]);
            servo_ = norm127 (p[4]);
            body_ = norm127 (p[5]);
            retries_ = v == 2 ? 2 + static_cast<int> (norm127 (p[6]) * 4.0f) : static_cast<int> (norm127 (p[6]) * 3.0f);
            retryLen_ = static_cast<int> ((v == 2 ? 0.007f : 0.004f) * fs);
            retryGap_ = static_cast<int> ((v == 2 ? 0.010f : 0.006f) * fs);
            env2Coef_ = decayCoef (v == 0 ? 0.05f : v == 7 ? 1.0f : 0.02f, sr); // pitch / brake
            env3Coef_ = decayCoef (v == 0 ? 0.004f : 0.15f, sr);               // EFM burst
            f1_.setCutoff (sr, std::min (r.bpHz, nyq), r.bpQ);
            f2_.setCutoff (sr, std::min (v >= 3 && v <= 5 ? 4500.0f : 60.0f, nyq), 0.7f);
            top_.setCutoff (sr, std::min (9500.0f, nyq), 0.6f);
            gain_ = v == 7 ? 2.2f : 1.0f;
            break;
        }

        case MachineType::Mod:
        {
            // PTCH DEC WAVE LFOR LFOD RND FM PENV
            hz_ = expMap (p[0], 30.0f, 3000.0f);
            ampCoef_ = decayCoef (expMap (p[1], 0.02f, 4.0f), sr);
            wave_ = norm127 (p[2]) * 3.0f;
            lfoHz_ = expMap (p[3], 0.3f, 80.0f);
            lfoDepth_ = norm127 (p[4]) * 36.0f;
            rnd_ = norm127 (p[5]) * 24.0f;
            fmIdx_ = norm127 (p[6]) * 5.0f;
            penv_ = bip (p[7]) * 48.0f;
            env2Coef_ = decayCoef (expMap (p[1], 0.01f, 1.5f), sr); // pitch / filter envelope
            drive_ = 0.0f;
            gain_ = 1.4f;
            break;
        }

        case MachineType::Volt:
        {
            // PTCH DEC WAVE BEND BTIM FM FMF ATTK (MULTI: FM and FMF are the second and third oscillator)
            struct R { float lo, hi, dlo, dhi, knee, click; };
            static constexpr std::array<R, 3> rs { {
                { 28.0f, 130.0f, 0.10f, 2.2f, 0.7f, 0.0006f },   // KICK
                { 32.0f, 900.0f, 0.06f, 2.0f, 1.6f, 0.0008f },   // DRUM
                { 60.0f, 4000.0f, 0.05f, 2.0f, 0.25f, 0.0004f }, // MULTI
            } };
            const auto& r = rs[static_cast<size_t> (std::clamp (v, 0, 2))];
            hz_ = expMap (p[0], r.lo, r.hi);
            knee_ = r.knee;
            ampCoef_ = std::exp (-1.0f / (expMap (p[1], r.dlo, r.dhi) * fs));
            wave_ = norm127 (p[2]);
            bend_a_ = bip (p[3]) * (v == 2 ? 30.0f : 34.0f);
            env2Coef_ = std::exp (-1.0f / (expMap (p[4], 0.006f, 0.35f) * fs));
            fmIdx_ = v == 2 ? 0.0f : norm127 (p[5]) * norm127 (p[5]) * 3.5f;
            ratio_ = expMap (p[6], 0.25f, 9.0f);
            ratio2_ = semis (std::round (norm127 (p[5]) * 24.0f * 2.0f) * 0.5f);
            ratio3_ = semis (std::round (norm127 (p[6]) * 24.0f * 2.0f) * 0.5f);
            attack_ = norm127 (p[7]);
            pulseCoef_ = std::exp (-1.0f / (r.click * fs));
            drive_ = 0.0f;
            gain_ = v == 2 ? 0.8f : 1.0f;
            break;
        }

        case MachineType::VoltNoise:
        {
            // PTCH DEC MIX CUT RES BEND ATTK SPRG
            struct R { float lo, hi, dlo, dhi, knee, clo, chi, hp; };
            static constexpr std::array<R, 5> rs { {
                { 90.0f, 420.0f, 0.05f, 0.9f, 0.5f, 400.0f, 15000.0f, 60.0f },    // SNARE
                { 60.0f, 160.0f, 0.05f, 0.9f, 0.4f, 500.0f, 12000.0f, 380.0f },   // CLAP (PTCH: speed of the bursts)
                { 260.0f, 1600.0f, 0.03f, 0.5f, 1.8f, 900.0f, 17000.0f, 900.0f }, // CLOSED
                { 260.0f, 1600.0f, 0.12f, 2.2f, 1.8f, 900.0f, 17000.0f, 900.0f }, // OPEN
                { 200.0f, 1400.0f, 0.4f, 4.0f, 0.3f, 900.0f, 16000.0f, 1100.0f }, // CYMBAL
            } };
            const auto& r = rs[static_cast<size_t> (std::clamp (v, 0, 4))];
            hz_ = expMap (p[0], r.lo, r.hi);
            knee_ = r.knee;
            const float dec = expMap (p[1], r.dlo, r.dhi);
            ampCoef_ = std::exp (-1.0f / (dec * fs));
            env3Coef_ = std::exp (-1.0f / (std::min (dec * 0.55f, 0.16f) * fs)); // the body of the snare is shorter than its noise
            mix_ = norm127 (p[2]);
            f1_.setCutoff (sr, std::min (expMap (p[3], r.clo, r.chi), nyq), 0.6f + 5.0f * norm127 (p[4]) * norm127 (p[4]));
            f2_.setCutoff (sr, std::min (r.hp, nyq), 0.7f);
            top_.setCutoff (sr, std::min (15000.0f, nyq), 0.6f);
            bend_a_ = bip (p[5]) * 18.0f;
            env2Coef_ = std::exp (-1.0f / (0.022f * fs));
            attack_ = norm127 (p[6]);
            pulseCoef_ = std::exp (-1.0f / (0.0007f * fs));
            springMix_ = norm127 (p[7]);
            springFb_ = 0.62f + 0.24f * springMix_;
            drive_ = 0.0f;
            gain_ = 1.2f - 0.35f * norm127 (p[4]);
            break;
        }

        default:
            break;
    }
}

void FamilyVoice::trigger (float velocity, float pitchMul)
{
    vel_ = clampf (velocity, 0.0f, 1.0f);
    pitchMul_ = pitchMul;
    active_ = true;
    t_ = 0;
    amp_ = vel_;
    env2_ = env3_ = 1.0f;
    pulse_ = 1.0f;
    if (type_ == MachineType::Volt || type_ == MachineType::VoltNoise)
        amp_ = 1.0f; // the velocity is applied after the curve
    ph_.fill (0.0);
    prevMod_ = prevMod2_ = 0.0f;
    y1_.fill (0.0f);
    y2_.fill (0.0f);
    strikeState_ = 0.0f;
    toneState_ = romHeld_ = 0.0f;
    romPos_ = 0.0;
    holdPhase_ = 1.0;
    held_ = 0.0f;
    drop_ = 0;
    prevOut_ = 0.0f;
    hitSeed_ = static_cast<uint32_t> (rng_.bipolar() * 2147483647.0f) | 1u;
    efmRng_ = { hitSeed_, hitSeed_ * 2654435761u | 1u };
    efmLeft_ = { 0.0f, 0.0f };
    efmLevel_ = { 1.0f, 1.0f };
    lfoPh_ = 0.0;
    sh_ = shTarget_ = shSmooth_ = 0.0f;

    if (type_ == MachineType::Plate && variant_ == 7)
    {
        // pluck: fill the string with a burst, softened by STRK
        lineLen_ = std::clamp (static_cast<int> (sr_ / (hz_ * pitchMul)), 2, static_cast<int> (line_.size()) - 1);
        float lp = 0.0f;
        const float soft = 0.15f + 0.85f * norm127 (p_[2]);
        for (int i = 0; i < lineLen_; ++i)
        {
            lp += soft * (rng_.bipolar() - lp);
            line_[static_cast<size_t> (i)] = lp * vel_;
        }
        linePos_ = 0;
        lineLp_ = 0.0f;
    }
    if (type_ == MachineType::Mod)
    {
        // random pitch per hit, on semitones
        hitSemis_ = std::round (rng_.bipolar() * rnd_);
        if (variant_ == 3)
            sh_ = std::round (rng_.bipolar() * lfoDepth_);
    }
    if (type_ == MachineType::Rom12 && romData_ != nullptr)
        romPos_ = norm127 (p_[2]) * 0.8 * static_cast<double> (romData_->size());
    if (type_ == MachineType::FmDrum && bursts_ > 0)
        amp_ = vel_;
}

float FamilyVoice::process (float fmMul)
{
    if (! active_)
        return 0.0f;
    fmMul_ = fmMul;
    float y = 0.0f;
    switch (type_)
    {
        case MachineType::FmDrum: y = fm(); break;
        case MachineType::Plate: y = plate(); break;
        case MachineType::Rom12: y = rom(); break;
        case MachineType::Disc: y = disc(); break;
        case MachineType::Mod: y = mod(); break;
        case MachineType::Volt: y = volt(); break;
        case MachineType::VoltNoise: y = voltNoise(); break;
        default: active_ = false; break;
    }
    if (drive_ > 0.0f)
    {
        const float k = 1.0f + drive_ * drive_ * 8.0f;
        y = sat (k * y) / (sat (k) * (1.0f + drive_)); // the tails come up a lot, so the whole comes down
    }
    ++t_;
    return y;
}

//==============================================================================
float FamilyVoice::fm()
{
    const auto fs = static_cast<float> (sr_);
    const float hz = hz_ * pitchMul_ * fmMul_ * (sweep_ > 0.0f ? semis (sweep_ * env2_ * env2_) : 1.0f);
    const float ix = index_ * env2_;
    float s;
    if (metal_)
    {
        // two inharmonic FM pairs, their sum high-passed: glassy, not square-ish
        // Both modulators drive both carriers, so the sidebands are many and close; the index never falls to
        // zero, because that would leave two bare sines ringing on as a whistle.
        const float im = index_ * (0.45f + 0.55f * env2_) + 0.8f;
        const float osr = fs * static_cast<float> (kOver);
        s = 0.0f;
        for (int o = 0; o < kOver; ++o)
        {
            const float m1 = std::sin (kTwoPi * wrap (ph_[1], hz * ratio_ * 1.47f / osr) + fdbk_ * prevMod_);
            prevMod_ = m1;
            const float m2 = std::sin (kTwoPi * wrap (ph_[3], hz * ratio_ * 2.13f / osr));
            const float c1 = std::sin (kTwoPi * wrap (ph_[0], hz / osr) + im * (m1 + 0.6f * m2));
            const float c2 = std::sin (kTwoPi * wrap (ph_[2], hz * 1.53f / osr) + im * (0.8f * m2 - 0.5f * m1));
            s = decimate (0.5f * (c1 + c2));
        }
        const float n = rng_.bipolar() * (0.12f + noise_ * 0.5f);
        s = f1_.lowpass (f2_.highpass (s + n)) * 0.7f;
    }
    else
    {
        const float osr = fs * static_cast<float> (kOver);
        s = 0.0f;
        for (int o = 0; o < kOver; ++o)
        {
            const float m = std::sin (kTwoPi * wrap (ph_[1], hz * ratio_ / osr) + fdbk_ * 0.5f * (prevMod_ + prevMod2_));
            prevMod2_ = prevMod_;
            prevMod_ = m;
            s = decimate (std::sin (kTwoPi * wrap (ph_[0], hz / osr) + ix * m));
        }
        if (noise_ > 0.0f)
        {
            float l, b, h;
            f1_.tick (rng_.bipolar(), l, b, h);
            s = s * (1.0f - 0.5f * noise_) + b * noise_ * 2.0f * env3_;
            env3_ *= env3Coef_;
        }
        if (bursts_ > 0)
            s = f2_.highpass (s);
    }
    env2_ *= env2Coef_;

    float a = amp_;
    if (bursts_ > 0)
    {
        // clap: three short re-hits before the tail
        const int ms = static_cast<int> (static_cast<double> (t_) * 1000.0 / sr_);
        if (ms < 30)
        {
            const float local = static_cast<float> (std::fmod (static_cast<double> (t_) * 1000.0 / sr_, 10.0));
            a = vel_ * std::exp (-local / 3.0f);
        }
    }
    amp_ *= ampCoef_;
    if (amp_ < kQuiet)
        active_ = false;
    return s * a * gain_;
}

float FamilyVoice::plate()
{
    const auto fs = static_cast<float> (sr_);
    if (variant_ == 7) // Karplus-Strong string
    {
        const int n = lineLen_;
        const int next = (linePos_ + 1) % n;
        const float a = line_[static_cast<size_t> (linePos_)], b = line_[static_cast<size_t> (next)];
        const float out = a;
        float avg = 0.5f * (a + b);
        lineLp_ += damp_ * (avg - lineLp_);
        line_[static_cast<size_t> (linePos_)] = lineLp_ * 0.999f;
        linePos_ = next;
        amp_ *= ampCoef_;
        if (amp_ < kQuiet || t_ > static_cast<int64_t> (sr_ * 8.0))
            active_ = false;
        return out * gain_ * std::min (1.0f, amp_ / std::max (vel_, 0.01f) * 4.0f);
    }

    // excitation: a mallet pulse (shorter = harder) plus a noise burst
    float exc = 0.0f;
    if (t_ < strikeLen_)
    {
        const float u = static_cast<float> (t_) / static_cast<float> (strikeLen_);
        exc = 0.5f - 0.5f * std::cos (kTwoPi * u);
        exc *= 2.0f / static_cast<float> (strikeLen_);
    }
    if (noiseExc_ > 0.0f && env3_ > 1.0e-4f)
    {
        float n = rng_.bipolar() * noiseExc_ * env3_;
        if (variant_ == 6) // clap: hands hit four times
        {
            const int ms = static_cast<int> (static_cast<double> (t_) * 1000.0 / sr_);
            if (ms < 32 && (ms % 10) < 4)
                n = rng_.bipolar() * noiseExc_;
        }
        exc += n;
        env3_ *= env3Coef_;
    }
    exc *= vel_;

    const float bendMul = bend_ > 0.0f ? semis (bend_ * env2_) : 1.0f;
    env2_ *= env2Coef_;
    const float base = hz_ * pitchMul_ * fmMul_ * bendMul;
    float out = 0.0f, energy = 0.0f;
    if ((t_ & 15) == 0 || fmMul_ != 1.0f) // the bend is slow: new coefficients every 16 samples are plenty
        for (int k = 0; k < modes_; ++k)
        {
            const auto ks = static_cast<size_t> (k);
            const float w = kTwoPi * std::min (base * mRatio_[ks], fs * 0.45f) / fs;
            mCos_[ks] = std::cos (w);
            mSin_[ks] = std::sin (w);
        }
    for (int k = 0; k < modes_; ++k)
    {
        const auto ks = static_cast<size_t> (k);
        const float f = base * mRatio_[ks];
        if (f >= fs * 0.45f || mG_[ks] <= 0.0f)
            continue;
        const float r = mR_[ks];
        const float c = 2.0f * r * mCos_[ks];
        const float y = c * y1_[ks] - r * r * y2_[ks] + exc * mG_[ks] * mSin_[ks];
        y2_[ks] = y1_[ks];
        y1_[ks] = y;
        out += y;
        energy = std::max (energy, std::abs (y));
    }
    if (t_ > strikeLen_ + static_cast<int64_t> (0.05 * sr_) && energy < kQuiet * 0.1f)
        active_ = false;
    if (variant_ >= 2 && variant_ <= 4)
        out = top_.lowpass (out);
    return out * gain_;
}

float FamilyVoice::rom()
{
    if (romData_ == nullptr || romData_->empty())
    {
        active_ = false;
        return 0.0f;
    }
    const auto& d = *romData_;
    // RATE: the DAC holds each value a little longer (sample-and-hold below the ROM rate)
    holdPhase_ += holdInc_;
    if (holdPhase_ >= 1.0)
    {
        holdPhase_ -= std::floor (holdPhase_);
        const auto i = static_cast<size_t> (romPos_); // no interpolation: the raw, aliased read
        if (i >= d.size())
        {
            active_ = false;
            return 0.0f;
        }
        float s = d[i];
        if (grit_ > 0.0f) // DAC with a bent transfer: mid-scale steps and some crossover hash
            s = s + grit_ * 0.25f * std::sin (s * 40.0f) * std::abs (s);
        romHeld_ = std::round (s * steps_) / steps_;
    }
    romPos_ += romInc_ * static_cast<double> (pitchMul_ * fmMul_);
    if (romPos_ >= static_cast<double> (d.size()))
        active_ = false;
    float s = romHeld_;
    if (toneCoef_ < 1.0f)
    {
        toneState_ += toneCoef_ * (s - toneState_);
        s = toneState_;
    }
    const float y = s * amp_ * gain_;
    amp_ *= ampCoef_;
    if (amp_ < kQuiet)
        active_ = false;
    return y;
}

float FamilyVoice::efm (int k, float rate)
{
    const auto kk = static_cast<size_t> (k);
    efmLeft_[kk] -= rate / static_cast<float> (sr_);
    if (efmLeft_[kk] <= 0.0f)
    {
        // next run: 3T..11T, short runs are the most common
        uint32_t& s = efmRng_[kk];
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const uint32_t r = s % 100u;
        const int run = r < 30 ? 3 : r < 52 ? 4 : r < 68 ? 5 : r < 80 ? 6 : r < 88 ? 7 : r < 93 ? 8 : r < 96 ? 9 : r < 98 ? 10 : 11;
        efmLeft_[kk] += static_cast<float> (run);
        efmLevel_[kk] = -efmLevel_[kk];
    }
    return efmLevel_[kk];
}

float FamilyVoice::disc()
{
    const auto fs = static_cast<float> (sr_);
    const int v = variant_;
    const float tsec = static_cast<float> (static_cast<double> (t_) / sr_);

    // read retries: the same fragment of the bit stream is read again (seed reset), with gaps between
    if (retries_ > 0)
    {
        const int cycle = retryLen_ + retryGap_;
        const int idx = static_cast<int> (t_ / cycle);
        if (idx < retries_ && (t_ % cycle) == 0)
        {
            efmRng_ = { hitSeed_, hitSeed_ * 2654435761u | 1u };
            env3_ = 1.0f;
        }
    }

    // servo hunting: a decaying wobble on the pitch
    const float wob = servo_ > 0.0f ? 1.0f + servo_ * 0.25f * std::sin (kTwoPi * 23.0f * tsec) * env2_ : 1.0f;
    float hz = hz_ * pitchMul_ * fmMul_ * wob;
    if (v == 0) hz *= 1.0f + 3.0f * env2_ * env2_;        // spindle brake: the thump falls
    if (v == 7) hz *= 0.2f + 0.8f * (1.0f - env2_);         // spin-up
    env2_ *= env2Coef_;

    float bits = efm (0, rate_ * pitchMul_);
    if (v == 5) bits *= efm (1, rate_ * 1.37f * pitchMul_); // two streams XOR-ed

    // C2 errors: dropouts where the player holds the last value
    if (drop_ > 0)
    {
        --drop_;
        bits = held_;
    }
    else if (err_ > 0.0f && rng_.bipolar() > 1.0f - err_ * 0.004f)
    {
        drop_ = static_cast<int> ((0.001f + 0.008f * (0.5f + 0.5f * rng_.bipolar())) * fs);
        held_ = bits * (rng_.bipolar() > 0.0f ? 1.0f : 0.0f);
    }

    float noise;
    {
        float l, b, h;
        f1_.tick (bits, l, b, h);
        noise = (v >= 3 && v <= 5) ? top_.lowpass (f2_.highpass (bits)) * 0.6f : b;
    }

    float tone = 0.0f;
    switch (v)
    {
        case 0: tone = std::sin (kTwoPi * wrap (ph_[0], hz / fs)); break;
        case 1: tone = 0.6f * std::sin (kTwoPi * wrap (ph_[0], hz / fs)) + 0.4f * std::sin (kTwoPi * wrap (ph_[1], hz * 1.62f / fs)); break;
        case 6: tone = std::sin (kTwoPi * wrap (ph_[0], hz / fs)) * std::exp (-tsec / 0.012f); break;
        case 7: { const float saw = 2.0f * wrap (ph_[0], hz / fs) - 1.0f; tone = 0.5f * saw + 0.5f * std::sin (kTwoPi * wrap (ph_[1], hz * 2.0f / fs)); break; }
        default: tone = 0.0f; break;
    }

    float burst = env3_;
    if (retries_ > 0)
    {
        const int cycle = retryLen_ + retryGap_;
        const int idx = static_cast<int> (t_ / cycle);
        if (idx < retries_)
            burst = (t_ % cycle) < retryLen_ ? 1.0f : 0.0f;
    }
    env3_ *= env3Coef_;

    float s;
    switch (v)
    {
        case 0: s = tone * (0.5f + 0.5f * body_) + noise * burst * 0.6f; break;
        case 1: s = tone * body_ * 0.8f + noise * 1.3f; break;
        case 2: s = noise * 1.6f * (burst + 0.35f * (1.0f - burst)); break;
        case 6: s = tone * (0.4f + 0.6f * body_) + noise * (t_ < static_cast<int64_t> (0.002 * sr_) ? 1.0f : 0.0f); break;
        case 7: s = tone * (0.3f + 0.7f * body_) * 0.6f + noise * 0.15f; break;
        default: s = noise; break; // hats and cymbal: the bit stream itself
    }
    const float y = s * amp_ * gain_;
    amp_ *= ampCoef_;
    if (amp_ < kQuiet)
        active_ = false;
    return y;
}

float FamilyVoice::mod()
{
    const auto fs = static_cast<float> (sr_);
    const int v = variant_;
    // LFO on pitch
    const float lp = wrap (lfoPh_, lfoHz_ / fs);
    float lfo;
    switch (v)
    {
        case 0: lfo = lp < 0.5f ? 1.0f : 0.0f; break;                              // BLIP: trill up and back
        case 3: {                                                                  // S&H: stepped random notes
            if (lfoPh_ < lfoHz_ / fs) sh_ = std::round (rng_.bipolar() * lfoDepth_);
            lfo = sh_ / std::max (1.0f, lfoDepth_); break; }
        case 4: {                                                                  // CHAOS: smooth random
            if (lfoPh_ < lfoHz_ / fs) shTarget_ = rng_.bipolar();
            shSmooth_ += 0.002f * (shTarget_ - shSmooth_); lfo = shSmooth_; break; }
        case 5: lfo = 1.0f - 4.0f * std::abs (lp - 0.5f); break;                   // ZAP: triangle
        case 6: lfo = lp; break;                                                   // BUBBLE: rising ramp
        default: lfo = std::sin (kTwoPi * lp); break;                              // BLOP, WOBBLE, DRONE
    }
    const float pitch = hitSemis_ + lfo * lfoDepth_ + penv_ * env2_ * (v == 5 ? env2_ : 1.0f);
    float hz = hz_ * pitchMul_ * fmMul_ * semis (pitch);
    hz = std::min (hz, 5000.0f); // sweeps and LFOs stop where they would only hurt

    // FM / cross FM from a second oscillator
    const float ratio = v == 4 ? 1.414f : v == 7 ? 1.003f : 2.0f;
    const int w0 = std::min (2, static_cast<int> (wave_));
    const float fr = clampf (wave_ - static_cast<float> (w0), 0.0f, 1.0f);
    const float osr = fs * static_cast<float> (kOver);
    float s = 0.0f;
    for (int o = 0; o < kOver; ++o)
    {
        const float m = std::sin (kTwoPi * wrap (ph_[1], hz * ratio / osr) + (v == 4 ? fmIdx_ * 0.5f * prevOut_ : 0.0f));
        const float ph = wrap (ph_[0], hz / osr);
        const float phm = ph + (fmIdx_ * m) / kTwoPi;
        const float x = phm - std::floor (phm);
        // morphing waveform: sine -> triangle -> saw -> square
        const float shapes[4] = { std::sin (kTwoPi * x), 1.0f - 4.0f * std::abs (x - 0.5f), 2.0f * x - 1.0f, x < 0.5f ? 1.0f : -1.0f };
        float w = shapes[w0] + fr * (shapes[w0 + 1] - shapes[w0]);
        if (v == 7) w = 0.5f * (w + std::sin (kTwoPi * wrap (ph_[2], hz * 1.007f / osr))); // DRONE: a second, detuned voice
        prevOut_ = w;
        s = decimate (w);
    }

    if (v == 1) // BLOP: a resonant low-pass that falls with the envelope - the squelch
    {
        f1_.setCutoff (sr_, std::min (hz * (1.0f + 10.0f * env2_), fs * 0.45f), 5.0f);
        s = sat (f1_.lowpass (s) * 0.8f);
    }
    env2_ *= env2Coef_;

    // a 1 ms attack against clicks
    const float att = std::min (1.0f, static_cast<float> (t_) / (0.001f * fs));
    const float y = s * amp_ * att * gain_;
    amp_ *= ampCoef_;
    if (amp_ < kQuiet)
        active_ = false;
    return y;
}

//==============================================================================
// VOLT. The signal path of a purely analog, all-oscillator drum module: a triangle core shaped to a sine and pushed
// into a square, pitch falling exponentially in volts, linear FM from a second oscillator, a needle pulse mixed in
// behind the VCA. Our own circuit, tuned against recordings.
float FamilyVoice::volt()
{
    const auto fs = static_cast<float> (sr_);
    const int v = variant_;
    const float osr = fs * static_cast<float> (kOver);
    const float hz = std::min (hz_ * pitchMul_ * fmMul_ * semis (bend_a_ * env2_), 7000.0f);
    env2_ *= env2Coef_;

    const float push = 0.35f + wave_ * wave_ * 24.0f, norm = 1.0f / sat (push * 1.05f);
    auto shape = [push, norm] (float s) { return sat (push * (s + 0.05f)) * norm; }; // the offset leaves some second harmonic
    float s = 0.0f;
    for (int o = 0; o < kOver; ++o)
    {
        const float m = fmIdx_ > 0.0f ? std::sin (kTwoPi * wrap (ph_[1], hz_ * ratio_ / osr)) : 0.0f;
        float w = shape (std::sin (kTwoPi * wrap (ph_[0], hz * std::max (0.0f, 1.0f + fmIdx_ * m) / osr)));
        if (v == 2)
        {
            w += shape (std::sin (kTwoPi * wrap (ph_[2], std::min (hz * ratio2_, 9000.0f) / osr)));
            w += shape (std::sin (kTwoPi * wrap (ph_[3], std::min (hz * ratio3_, 9000.0f) / osr)));
            w *= 0.45f;
        }
        s = decimate (w);
    }
    const float curve = std::max (0.0f, (1.0f + knee_) * amp_ - knee_);
    amp_ *= ampCoef_;
    const float open = std::min (1.0f, static_cast<float> (t_ + 1) / (0.0004f * fs));
    float y = s * curve * curve * open + pulse_ * attack_ * 0.55f;
    pulse_ *= pulseCoef_;
    if (curve <= 0.0f || curve * curve < kQuiet)
        active_ = false;
    return y * gain_ * vel_;
}

float FamilyVoice::spring (float x)
{
    // three damped loops into two all-passes: small, metallic, dark
    float sum = 0.0f;
    for (size_t k = 0; k < 3; ++k)
    {
        auto& d = spring_[k];
        auto& pos = springPos_[k];
        const float out = d[static_cast<size_t> (pos)];
        springLp_[k] += 0.42f * (out - springLp_[k]);
        d[static_cast<size_t> (pos)] = x + springLp_[k] * springFb_ + 1.0e-20f;
        pos = pos + 1 < static_cast<int> (d.size()) ? pos + 1 : 0;
        sum += out;
    }
    sum *= 0.4f;
    for (size_t k = 3; k < 5; ++k)
    {
        auto& d = spring_[k];
        auto& pos = springPos_[k];
        const float del = d[static_cast<size_t> (pos)], in = sum + 0.6f * del;
        d[static_cast<size_t> (pos)] = in;
        sum = del - 0.6f * in;
        pos = pos + 1 < static_cast<int> (d.size()) ? pos + 1 : 0;
    }
    return sum;
}

float FamilyVoice::voltNoise()
{
    const auto fs = static_cast<float> (sr_);
    const int v = variant_;
    const float bent = pitchMul_ * fmMul_ * semis (bend_a_ * env2_);
    env2_ *= env2Coef_;
    float curve = std::max (0.0f, (1.0f + knee_) * amp_ - knee_);
    curve *= curve;
    amp_ *= ampCoef_;
    const float noise = rng_.bipolar();
    float s = 0.0f;
    const float needle = pulse_ * attack_;
    pulse_ *= pulseCoef_;

    if (v == 0) // SNARE: a drum body next to low-passed noise
    {
        const float hz = std::min (hz_ * bent, 3000.0f);
        const float body = 0.75f * std::sin (kTwoPi * wrap (ph_[0], hz / fs)) + 0.35f * std::sin (kTwoPi * wrap (ph_[1], hz * 1.83f / fs));
        const float lowCurve = std::max (0.0f, 1.4f * env3_ - 0.4f);
        env3_ *= env3Coef_;
        s = body * lowCurve * std::min (1.0f, 2.0f * (1.0f - mix_)) + f2_.highpass (f1_.lowpass (noise * curve * 1.5f + needle)) * std::min (1.0f, 2.0f * mix_) + needle * 0.35f;
    }
    else if (v == 1) // CLAP: a few saw-shaped bursts, then the tail; MIX sets how much of the tail is left
    {
        const float ms = static_cast<float> (t_) / fs, gap = 1.0f / (hz_ * pitchMul_);
        const float n = ms / gap;
        const float e = n < 3.0f ? std::exp (-(n - std::floor (n)) * 2.6f) : curve * (0.25f + 0.75f * mix_);
        s = f2_.highpass (f1_.lowpass (noise * e * 1.6f + needle)) * 1.3f;
        if (n < 3.0f)
            amp_ = 1.0f;
    }
    else // CLOSED, OPEN, CYMBAL: six square waves against noise
    {
        static constexpr std::array<float, 6> hat { 1.0f, 1.342f, 1.231f, 1.654f, 1.936f, 2.536f };
        const float osr = fs * static_cast<float> (kOver);
        for (int o = 0; o < kOver; ++o)
        {
            float w = 0.0f;
            for (size_t k = 0; k < hat.size(); ++k)
                w += wrap (ph_[k], std::min (hz_ * bent * hat[k] * (v == 4 ? 1.09f : 1.0f), 6000.0f) / osr) < 0.5f ? 1.0f : -1.0f;
            s = decimate (w * 0.3f);
        }
        s = top_.lowpass (f1_.lowpass (f2_.highpass (s * (1.0f - mix_) * 1.2f + noise * mix_ * 1.2f)));
        s = s * curve * (v == 4 ? 0.45f + 0.55f * env3_ : 1.0f) + needle * 0.25f;
        if (v == 4) env3_ *= env3Coef_;
    }
    s *= gain_ * vel_;
    if (springMix_ > 0.0f)
    {
        if (curve > kQuiet)
            springLeft_ = static_cast<int> (fs * (0.25f + 1.6f * springMix_));
        s += spring (s) * springMix_ * 0.9f;
    }
    if (curve < kQuiet && (springMix_ <= 0.0f || --springLeft_ <= 0))
        active_ = false;
    return s;
}

} // namespace dvd
