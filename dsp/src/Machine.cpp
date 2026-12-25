#include "dvd/Machine.h"

#include <vector>

namespace dvd
{

namespace
{
// Machine drive: linear up to 0.6, then a soft knee towards 1. Drive 0 leaves the sound clean.
inline float softSat (float x)
{
    const float a = std::abs (x);
    if (a <= 0.6f)
        return x;
    const float y = 0.6f + 0.4f * std::tanh ((a - 0.6f) / 0.4f);
    return x < 0.0f ? -y : y;
}
} // namespace

namespace
{
    constexpr float kSilence = 1.0e-5f; // -100 dB: voice is considered finished

    float decayTime (float v127) { return expMap (v127, 0.02f, 8.0f); }

    // The ROM of the SIX ROM hats: like the classic drum machines, a short metal sample stored at
    // 6 bits / 32 kHz and played back raw; the envelope comes later, from an analog-style VCA.
    // The sample is our own: inharmonic square partials (cymbal-like ratios) plus resonant noise,
    // made once and deterministically.
    constexpr double kRomRate = 32000.0;
    // RBJ biquad in double, only for building the ROM
    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        static Bq make (int kind, double f, double q, double gainDb = 0.0) // 0 HP, 1 LP, 2 peak
        {
            const double w = 2.0 * 3.14159265358979 * f / kRomRate, c = std::cos (w), al = std::sin (w) / (2.0 * q), A = std::pow (10.0, gainDb / 40.0);
            Bq r; double a0 = 1;
            if (kind == 0) { r.b0 = (1 + c) / 2; r.b1 = -(1 + c); r.b2 = (1 + c) / 2; a0 = 1 + al; r.a1 = -2 * c; r.a2 = 1 - al; }
            else if (kind == 1) { r.b0 = (1 - c) / 2; r.b1 = 1 - c; r.b2 = (1 - c) / 2; a0 = 1 + al; r.a1 = -2 * c; r.a2 = 1 - al; }
            else { r.b0 = 1 + al * A; r.b1 = -2 * c; r.b2 = 1 - al * A; a0 = 1 + al / A; r.a1 = -2 * c; r.a2 = 1 - al / A; }
            r.b0 /= a0; r.b1 /= a0; r.b2 /= a0; r.a1 /= a0; r.a2 /= a0; return r;
        }
        double tick (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    // The ROMs of the TIN hats: a short metal texture stored at 6 bits / 32 kHz and played back raw;
    // the envelope comes later, from an analog-style VCA.
    std::vector<float> makeRom (bool open)
    {
        const int n = static_cast<int> (kRomRate); // 1 s
        std::vector<float> x (static_cast<size_t> (n));
        uint32_t seed = 0x9e3779b9u;
        auto noise = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<double> (seed >> 8) / 8388608.0 - 1.0; };
        double peak = 0.0;
        if (! open)
        {
            // closed: mostly noise plus weak inharmonic squares, broad 1-6 kHz body, soft 2 ms attack
            static constexpr std::array<double, 16> f { 1210, 1630, 2050, 2470, 2910, 3390, 3870, 4420, 5010, 5630, 6290, 7040, 7810, 8690, 9620, 10700 };
            Bq eq[] = { Bq::make (0, 850.0, 0.7), Bq::make (0, 850.0, 0.7), Bq::make (1, 10500.0, 0.6), Bq::make (2, 3150.0, 1.2, 2.0), Bq::make (2, 6300.0, 1.5, 1.5) };
            for (int i = 0; i < n; ++i)
            {
                const double t = i / kRomRate;
                double metal = 0.0;
                for (size_t k = 0; k < f.size(); ++k)
                {
                    const double ph = std::fmod (f[k] * t + 0.137 * static_cast<double> (k * k), 1.0);
                    metal += (ph < 0.5 ? 1.0 : -1.0) * std::exp (-t / (0.6 - 0.025 * static_cast<double> (k)));
                }
                double v = (0.035 * metal + noise()) * std::exp (-t / 0.45) * std::min (1.0, t / 0.002);
                for (auto& q : eq)
                    v = q.tick (v);
                x[static_cast<size_t> (i)] = static_cast<float> (v);
                peak = std::max (peak, std::abs (v));
            }
        }
        else
        {
            // open: a steady metal texture (the VCA shapes it later): 40 modes plus a dense wash of
            // random sines whose level follows a band curve
            static constexpr std::array<std::array<double, 2>, 40> modes { {
                { 951.3, 0.06456 }, { 1440.9, 0.14512 }, { 2161.0, 0.05070 }, { 2453.7, 0.04324 }, { 3047.0, 0.04930 }, { 3538.4, 0.14058 }, { 3663.6, 0.16091 }, { 3726.9, 0.15982 },
                { 4075.3, 0.04316 }, { 4634.5, 0.05486 }, { 4861.3, 0.05546 }, { 5058.6, 0.08366 }, { 5387.9, 0.10384 }, { 5483.4, 0.10082 }, { 5581.5, 0.07873 }, { 5777.2, 0.08859 },
                { 6456.3, 0.03357 }, { 6646.4, 0.10248 }, { 6891.1, 0.07428 }, { 7137.5, 0.03319 }, { 7464.9, 0.09201 }, { 7531.8, 0.02833 }, { 7710.4, 0.03374 }, { 7927.4, 0.05037 },
                { 8251.0, 0.04931 }, { 8444.1, 0.03605 }, { 8552.9, 0.05993 }, { 9027.4, 0.04258 }, { 9621.0, 0.02944 }, { 10075.3, 0.04929 }, { 10306.0, 0.03970 }, { 10651.0, 0.03758 },
                { 11132.6, 0.02687 }, { 11665.4, 0.02136 }, { 12292.0, 0.02475 }, { 12466.8, 0.02942 }, { 12724.7, 0.02166 }, { 13038.3, 0.02970 }, { 14387.7, 0.01570 }, { 14923.5, 0.01524 } } };
            static constexpr std::array<std::array<double, 2>, 13> wash { {
                { 785.7, 0.006035 }, { 989.9, 0.004457 }, { 1247.3, 0.011440 }, { 1571.5, 0.009939 }, { 1979.9, 0.008646 }, { 2494.5, 0.011948 }, { 3142.9, 0.013637 },
                { 3959.8, 0.012770 }, { 4989.0, 0.022426 }, { 6285.8, 0.026091 }, { 7919.6, 0.020985 }, { 9978.0, 0.027226 }, { 12571.6, 0.011960 } } };
            auto washAt = [] (double fq) {
                if (fq <= wash.front()[0]) return wash.front()[1];
                for (size_t k = 1; k < wash.size(); ++k)
                    if (fq < wash[k][0])
                    {
                        const double u = std::log (fq / wash[k - 1][0]) / std::log (wash[k][0] / wash[k - 1][0]);
                        return wash[k - 1][1] + u * (wash[k][1] - wash[k - 1][1]);
                    }
                return wash.back()[1];
            };
            std::vector<double> acc (static_cast<size_t> (n), 0.0);
            auto addSine = [&] (double fq, double amp) { // rotating phasor, cheaper than sin() per sample
                const double w = 2.0 * 3.14159265358979 * fq / kRomRate, ph = (noise() + 1.0) * 3.14159265358979, c = std::cos (w), sn = std::sin (w);
                double re = std::cos (ph), im = std::sin (ph);
                for (int i = 0; i < n; ++i) { acc[static_cast<size_t> (i)] += amp * im; const double r2 = re * c - im * sn; im = re * sn + im * c; re = r2; }
            };
            for (const auto& m : modes)
                addSine (m[0], m[1]);
            const double l0 = std::log (600.0), l1 = std::log (15800.0);
            for (int k = 0; k < 1500; ++k)
            {
                const double fq = std::exp (l0 + (noise() + 1.0) * 0.5 * (l1 - l0));
                addSine (fq, washAt (fq));
            }
            for (int i = 0; i < n; ++i)
            {
                const double v = acc[static_cast<size_t> (i)] * std::min (1.0, i / (0.002 * kRomRate));
                x[static_cast<size_t> (i)] = static_cast<float> (v);
                peak = std::max (peak, std::abs (v));
            }
        }
        for (auto& v : x) // normalise and store at 6 bits
            v = std::round (v / static_cast<float> (peak) * 31.0f) / 31.0f;
        return x;
    }
    const std::vector<float>& romHat (bool open)
    {
        static const std::vector<float> closedRom = makeRom (false), openRom = makeRom (true);
        return open ? openRom : closedRom;
    }
} // namespace

void MachineVoice::prepare (double sampleRate, uint32_t seed)
{
    (void) romHat (false); // build the ROMs here, never on the audio thread
    (void) romHat (true);
    sampleRate_ = sampleRate;
    rng_.seed (seed);
    fam_.prepare (sampleRate, seed);
    hat_.prepare (sampleRate, seed);
    active_ = false;
    updateDerived();
}

float MachineVoice::pitchHz() const
{
    if (isFamily (type_))
        return fam_.pitchHz();
    switch (type_)
    {
        case MachineType::Six: case MachineType::Cym: case MachineType::Tin: case MachineType::Clap: case MachineType::HatRide:
        case MachineType::GndNoise: case MachineType::GndImpulse: case MachineType::Sample:
            return 1000.0f * pitchMul_;
        case MachineType::Skin:
            return baseHz_ * pitchMul_ * (modeRatio_[0] > 0.0f ? modeRatio_[0] : 1.0f);
        default:
            return baseHz_ * pitchMul_;
    }
}

void MachineVoice::setMachine (MachineType type)
{
    if (type == type_)
        return;
    type_ = type;
    active_ = false;
    updateDerived();
}

void MachineVoice::setVariant (int variant)
{
    if (variant == variant_)
        return;
    variant_ = variant;
    updateDerived();
}

void MachineVoice::setParams (const std::array<float, kNumSynParams>& syn)
{
    if (syn == syn_)
        return;
    syn_ = syn;
    updateDerived();
}

void MachineVoice::updateDerived()
{
    const auto& p = syn_;
    const double sr = sampleRate_;

    if (isFamily (type_))
    {
        fam_.set (type_, variant_, syn_);
        return;
    }
    if (type_ == MachineType::HatRide)
    {
        hat_.set (variant_, syn_);
        return;
    }

    switch (type_)
    {
        case MachineType::GndSine:
            baseHz_ = expMap (p[0], 20.0f, 8000.0f);
            ampCoef_ = decayCoef (decayTime (p[1]), sr);
            rampSemis_ = norm127 (p[2]) * 48.0f;
            pitchEnvCoef_ = decayCoef (expMap (p[3], 0.002f, 0.5f), sr);
            startPhase_ = 0.0f;
            break;

        case MachineType::GndNoise:
        {
            ampCoef_ = decayCoef (decayTime (p[1]), sr);
            const float cutoff = expMap (p[0], 100.0f, 20000.0f);
            toneCoef_ = (p[0] >= 127.0f) ? 1.0f
                                         : 1.0f - std::exp (-kTwoPi * cutoff / static_cast<float> (sr));
            break;
        }

        case MachineType::GndImpulse:
            impulseLength_ = 1 + static_cast<int> (norm127 (p[0]) * 63.0f);
            break;

        case MachineType::PulseKick:
        {
            baseHz_ = expMap (p[0], 20.0f, 400.0f);
            ampCoef_ = decayCoef (decayTime (p[1]), sr);
            rampSemis_ = norm127 (p[2]) * 60.0f;
            pitchEnvCoef_ = decayCoef (expMap (p[3], 0.002f, 0.5f), sr);
            startPhase_ = norm127 (p[4]) * 0.25f; // up to 90 degrees: adds a click
            noiseAmount_ = norm127 (p[5]) * 0.6f;
            noiseCoef_ = decayCoef (0.015f, sr);

            harmK_ = 1.0f + norm127 (p[6]) * 12.0f; // sine -> square-ish
            harmNorm_ = 1.0f / std::tanh (harmK_);

            clipDrive_ = 1.0f + norm127 (p[7]) * norm127 (p[7]) * 9.0f;
            clipNorm_ = 1.0f / softSat (clipDrive_);
            break;
        }

        case MachineType::DeepKick:
        {
            baseHz_ = expMap (p[0], 25.0f, 200.0f);              // end pitch
            ampCoef_ = decayCoef (decayTime (p[1]), sr);          // decay after the hold stage
            bendRatio_ = expMap (p[2], 1.0f, variant_ == 3 ? 64.0f : 16.0f);  // start pitch = end * ratio (EURO: up to 6 octaves)
            if (variant_ == 2)
                bendRatio_ = 1.0f + (bendRatio_ - 1.0f) * 0.087f;    // RISE: up to ~1.2 octaves, played upwards
            sweepCoef_ = decayCoef (expMap (p[3], 0.005f, 1.0f) * (variant_ == 3 ? 0.5f : 1.0f), sr);
            if (variant_ == 5) // CL: classic drum machine kick - fast drop from a moderate height, pulse click
            {
                bendRatio_ = expMap (p[2], 1.0f, 8.0f);
                sweepCoef_ = decayCoef (expMap (p[3], 0.03f, 0.3f), sr); // time to -60 dB
            }
            attackCoef_ = variant_ == 1 ? decayCoef (expMap (p[6], 0.002f, 0.15f), sr) : 0.0f; // SOFT: CLIK becomes the attack time
            const float hold = norm127 (p[4]);
            holdSamples_ = static_cast<int> (hold * hold * 0.5f * static_cast<float> (sr)); // 0..500 ms
            const float drive = norm127 (p[5]);
            driveK_ = 1.0f + drive * drive * drive * 15.0f;
            driveNorm_ = 1.0f / softSat (driveK_);
            clickAmount_ = (variant_ == 1 || variant_ == 4) ? 0.0f : norm127 (p[6]);
            clickCoef_ = decayCoef (variant_ == 5 ? 0.0012f : 0.004f, sr);
            if (variant_ == 6) // DIODE: measured on analog kicks with a free-running oscillator and a diode limiter
            {
                driveK_ = 0.62f + drive * drive * 3.0f;
                driveNorm_ = 1.0f / softSat (driveK_ * 1.08f);
                clickCoef_ = decayCoef (0.12f, sr);
            }
            if (variant_ == 4)
                driveK_ = 1.0f; // SUB: a clean sine, nothing on top
            toneOpen_ = p[7] >= 127.0f || variant_ == 4;
            toneCoef_ = toneOpen_ ? 1.0f
                                  : 1.0f - std::exp (-kTwoPi * expMap (p[7], 200.0f, 20000.0f) / static_cast<float> (sr));
            break;
        }

        case MachineType::Sample:
        {
            smpPitch_ = std::exp2 ((p[0] - 64.0) / 64.0 * 24.0 / 12.0);
            ampCoef_ = p[1] >= 127.0f ? 1.0f : decayCoef (decayTime (p[1]), sr);
            smpStartFrac_ = norm127 (p[2]) * 0.95;
            smpLenFrac_ = std::max (0.01f, norm127 (p[3]));
            toneOpen_ = p[4] >= 127.0f;
            toneCoef_ = toneOpen_ ? 1.0f : 1.0f - std::exp (-kTwoPi * expMap (p[4], 200.0f, 20000.0f) / static_cast<float> (sr));
            smpSteps_ = p[5] >= 127.0f ? 0.0f : std::exp2 (1.0f + norm127 (p[5]) * 14.0f);
            const float drive = norm127 (p[7]);
            driveK_ = 1.0f + drive * drive * drive * 10.0f;
            driveNorm_ = 1.0f / softSat (driveK_);
            break;
        }

        case MachineType::Metal:
        {
            baseHz_ = expMap (p[0], 40.0f, 5000.0f);
            ampCoef_ = decayCoef (decayTime (p[1]), sr);
            ratio_ = expMap (p[2], 0.25f, 16.0f);
            index_ = norm127 (p[3]) * 12.0f;
            indexCoef_ = decayCoef (expMap (p[4], 0.002f, 2.0f), sr);
            feedback_ = norm127 (p[5]) * 1.5f;
            spread_ = norm127 (p[6]);
            spreadRatio_ = 1.0f + spread_ * 1.5f; // second carrier from unison up to 2.5x
            sweepSemis_ = (clampf (p[7], 0.0f, 127.0f) - 64.0f) / 63.0f * -36.0f; // <64 falls, >64 rises
            if (variant_ == 1) { spread_ = std::max (spread_, 0.6f); spreadRatio_ = 1.48f; index_ *= 0.35f; }                       // COWBELL: two square-ish tones a fifth-ish apart
            else if (variant_ == 2) { ampCoef_ = decayCoef (decayTime (p[1]) * 3.0f, sr); indexCoef_ = decayCoef (expMap (p[4], 0.2f, 4.0f), sr); } // TONG: long, slowly darkening
            else if (variant_ == 3) { ampCoef_ = decayCoef (0.01f + norm127 (p[1]) * 0.05f, sr); }                                  // TICK: very short
            break;
        }

        case MachineType::Skin:
        {
            static constexpr std::array<float, kModes> membrane { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f };
            static constexpr std::array<float, kModes> plate { 1.0f, 2.76f, 5.40f, 8.93f, 13.34f, 18.64f };
            static constexpr std::array<float, kModes> harmonic { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };   // tabla: the syahi makes it harmonic
            static constexpr std::array<float, kModes> kettle { 1.0f, 1.5f, 1.99f, 2.44f, 2.9f, 3.37f };   // timpani
            // TOM, SNARE, CONGA, BONGO, TABLA, TIMPANI, FRAME: pitch and ring multipliers
            static constexpr std::array<float, 7> pitchMul { 1.0f, 1.4f, 2.2f, 3.2f, 1.8f, 0.7f, 0.9f };
            static constexpr std::array<float, 7> ringMul { 1.0f, 0.7f, 0.6f, 0.45f, 0.9f, 2.2f, 0.7f };
            if (variant_ == 7)
            {
                // SYNTH snare: two sines with a pitch sweep (body) + filtered, high-passed noise (snappy).
                baseHz_ = expMap (p[0], 80.0f, 420.0f);
                skinEnvCoef_ = decayCoef (0.04f + norm127 (p[1]) * 0.45f, sr);
                toneCoef_ = 1.0f - std::exp (-kTwoPi * expMap (p[2], 1500.0f, 16000.0f) / static_cast<float> (sr));
                spread_ = norm127 (p[3]);
                skinBendSemis_ = norm127 (p[4]) * 24.0f;
                skinBendCoef_ = decayCoef (0.025f, sr);
                noiseCoef_ = decayCoef (0.04f + norm127 (p[5]) * 0.4f, sr);
                ratio_ = 1.47f + norm127 (p[6]) * 0.8f;
                noiseAmount_ = 0.25f + 0.75f * norm127 (p[7]);
                skinGain_ = 0.6f;
                break;
            }
            const int sv = std::clamp (variant_, 0, 6);
            baseHz_ = expMap (p[0], 30.0f, 1200.0f) * pitchMul[static_cast<size_t> (sv)];
            const float ring = decayTime (p[1]) * ringMul[static_cast<size_t> (sv)];
            const float hardness = norm127 (p[2]);
            const float position = norm127 (p[3]);
            const float damp = norm127 (p[5]);
            const float inharm = norm127 (p[6]);
            float weightSum = 0.0f;
            for (int k = 0; k < kModes; ++k)
            {
                const auto ks = static_cast<size_t> (k);
                const float baseRatio = sv == 4 ? harmonic[ks] : sv == 5 ? kettle[ks] : membrane[ks];
                modeRatio_[ks] = baseRatio + inharm * (plate[ks] - baseRatio);
                modeWeight_[ks] = (k == 0) ? 1.0f : (0.08f + 0.92f * position) / (1.0f + 0.3f * static_cast<float> (k));
                modeR_[ks] = decayCoef (ring / (1.0f + damp * 1.5f * static_cast<float> (k)), sr);
                weightSum += modeWeight_[ks];
            }
            static constexpr std::array<float, 7> typeGain { 1.0f, 0.42f, 0.6f, 0.65f, 0.75f, 1.6f, 0.55f };
            skinGain_ = typeGain[static_cast<size_t> (sv)] / (1.0f + 0.6f * (weightSum - 1.0f)); // edge strikes are not louder, only richer
            skinEnvCoef_ = modeR_[0];
            skinBendSemis_ = norm127 (p[4]) * 24.0f;
            skinBendCoef_ = decayCoef (0.03f + 0.15f * ring, sr);
            // Soft strikes last longer and are darker.
            strikeLength_ = 1 + static_cast<int> ((1.0f - hardness) * 0.006f * static_cast<float> (sr));
            strikeCoef_ = 1.0f - std::exp (-kTwoPi * expMap (hardness * 127.0f, 300.0f, 20000.0f) / static_cast<float> (sr));
            strikeGain_ = 3.0f / std::sqrt (static_cast<float> (strikeLength_));
            buzz_ = norm127 (p[7]);
            if (sv == 1) buzz_ = std::max (buzz_, 0.45f);        // SNARE: wires
            if (sv == 6) buzz_ = std::max (buzz_, 0.25f);        // FRAME: jingles
            if (sv == 4) skinBendSemis_ = norm127 (p[4]) * 30.0f; // TABLA: talks more
            break;
        }

        case MachineType::Boom:
        {
            baseHz_ = expMap (p[0], 25.0f, 120.0f);
            ampCoef_ = decayCoef (decayTime (p[1]) * (variant_ == 1 ? 3.0f : 1.5f), sr);
            rampSemis_ = norm127 (p[2]) * 24.0f;
            pitchEnvCoef_ = decayCoef (0.05f + norm127 (p[2]) * 0.25f, sr);
            accent_ = norm127 (p[3]);
            toneOpen_ = p[4] >= 127.0f;
            toneCoef_ = toneOpen_ ? 1.0f : 1.0f - std::exp (-kTwoPi * expMap (p[4], 100.0f, 12000.0f) / static_cast<float> (sr));
            const float hold = norm127 (p[5]);
            holdSamples_ = static_cast<int> (hold * hold * 0.3f * static_cast<float> (sr));
            const float drive = norm127 (p[6]);
            driveK_ = 1.0f + drive * drive * drive * 12.0f + accent_ * 0.5f;
            driveNorm_ = 1.0f / softSat (driveK_);
            clickAmount_ = norm127 (p[7]);
            clickCoef_ = decayCoef (0.003f, sr);
            break;
        }

        case MachineType::Six:
        case MachineType::Cym:
        case MachineType::Tin:
        {
            const bool cym = type_ == MachineType::Cym;
            static constexpr std::array<float, 6> hats { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };   // the classic six squares
            static constexpr std::array<float, 6> plates { 300.0f, 437.0f, 563.0f, 693.0f, 829.0f, 1032.0f };
            const float scale = expMap (p[0], 0.5f, 2.0f), spread = cym ? norm127 (p[3]) : norm127 (p[4]);
            for (int k = 0; k < 6; ++k)
                sqInc_[static_cast<size_t> (k)] = (cym ? plates : hats)[static_cast<size_t> (k)] * scale * (1.0f + (static_cast<float> (k) - 2.5f) * spread * 0.05f) / static_cast<float> (sr);
            const float d = norm127 (p[1]), choke = norm127 (p[6]);
            float seconds;
            classic_ = (! cym && (variant_ == 3 || variant_ == 4)) || (cym && variant_ >= 3);
            rom_ = type_ == MachineType::Tin;
            romOpen_ = rom_ && variant_ == 1;
            if (classic_ && cym) // classic ride / crash
                seconds = variant_ == 3 ? 0.8f + d * 2.5f : 1.0f + d * 3.0f;
            else if (classic_) // classic drum-machine hats: short closed, longer open
                seconds = variant_ == 3 ? 0.025f + d * 0.24f : 0.18f + d * 0.9f;
            else if (rom_)
                seconds = romOpen_ ? 0.24f + d * 0.85f : 0.03f + d * 0.12f + std::max (0.0f, d - 0.6f) * 0.9f; // open: shorter fall after a hold
            else if (! cym)
                seconds = variant_ == 0 ? 0.02f + d * 0.12f : variant_ == 1 ? 0.06f + d * 0.25f : 0.2f + d * 1.2f;
            else
            {
                static constexpr std::array<float, 3> lo { 1.5f, 1.5f, 0.6f }, hi { 4.0f, 5.0f, 2.0f };
                const auto v = static_cast<size_t> (std::clamp (variant_, 0, 2));
                seconds = lo[v] + d * (hi[v] - lo[v]);
            }
            ampCoef_ = decayCoef (seconds * (1.0f - choke * 0.85f), sr);
            hp_.setCutoff (sr, cym ? expMap (p[5], 1500.0f, 9000.0f) : expMap (p[2], 2000.0f, 12000.0f), 0.7f);
            bp_.setCutoff (sr, std::min (cym ? (variant_ == 1 ? 8000.0f : 6000.0f) : expMap (p[3], 3000.0f, 14000.0f), static_cast<float> (sr) * 0.45f), cym ? 0.7f : 1.5f);
            metal_ = cym ? 0.65f : norm127 (p[5]);
            if (rom_)
            {
                // PTCH = playback rate, BPF = tone (low-pass), TONE = high-pass, METL = bits (3..6), DRIV = drive
                romInc_ = kRomRate / sr * static_cast<double> (expMap (p[0], 0.7071f, 1.4142f)); // centre = original speed
                bp_.setCutoff (sr, std::min (expMap (p[3], 5000.0f, 22000.0f) * (romOpen_ ? 1.6f : 1.0f), static_cast<float> (sr) * 0.45f), 0.7f); // the open hat is brighter
                hp_.setCutoff (sr, expMap (p[2], 200.0f, 2500.0f), 0.7f);
                romSteps_ = std::exp2 (std::round (3.0f + 3.0f * norm127 (p[5]))) * 0.5f - 1.0f;
                romGain_ = 1.4f;
                // OPEN holds before it falls
                holdSamples_ = romOpen_ ? static_cast<int> ((0.015f + d * 0.055f) * static_cast<float> (sr)) : 0;
            }
            else
                holdSamples_ = 0;
            if (classic_)
            {
                // two bright bands instead of one, a steeper high-pass, a short noise click on the attack
                const float centre = cym ? 1.0f : expMap (p[3], 0.7f, 1.4f);
                const bool crash = cym && variant_ == 4;
                bp_.setCutoff (sr, std::min ((cym ? (crash ? 6000.0f : 5200.0f) : 7200.0f) * centre, static_cast<float> (sr) * 0.45f), cym ? 2.5f : 3.0f);
                bp2_.setCutoff (sr, std::min ((cym ? (crash ? 9800.0f : 7600.0f) : 10400.0f) * centre, static_cast<float> (sr) * 0.45f), cym ? 2.5f : 3.0f);
                hp_.setCutoff (sr, cym ? expMap (p[5], 2500.0f, 8000.0f) : expMap (p[2], 4000.0f, 9000.0f), 0.7f);
                metal_ = cym ? (crash ? 0.45f : 0.7f) : 0.75f + 0.25f * norm127 (p[5]);
                bellAmp_ = cym && ! crash ? norm127 (p[2]) * 0.6f : 0.0f;
                shimDepth_ = 0.0f;
                china_ = false;
                attackCoef_ = 0.0f;
                clickCoef_ = decayCoef (0.0025f, sr);
            }
            bellAmp_ = cym ? norm127 (p[2]) * (variant_ == 2 ? 1.5f : variant_ == 0 ? 0.8f : 0.3f) : 0.0f;
            for (int k = 0; k < 3; ++k)
                bellInc_[static_cast<size_t> (k)] = 700.0f * scale * std::array<float, 3> { 1.0f, 2.76f, 5.4f }[static_cast<size_t> (k)] / static_cast<float> (sr);
            bellCoef_ = decayCoef (cym && variant_ == 2 ? 1.5f : 0.6f, sr);
            shimInc_ = cym ? expMap (p[4], 0.5f, 8.0f) / static_cast<float> (sr) : 0.0f;
            shimDepth_ = cym ? norm127 (p[4]) * 0.5f : 0.0f;
            china_ = false;
            attackCoef_ = (cym && variant_ == 1) ? decayCoef (0.03f, sr) : 0.0f;
            const float drive = norm127 (p[7]);
            driveK_ = 1.0f + drive * drive * drive * 10.0f;
            driveNorm_ = 1.0f / softSat (driveK_);
            metalGain_ = cym ? 2.6f : 1.8f;
            cymNew_ = cym && ! classic_;
            if (cymNew_)
            {
                // each cymbal its own recipe: pitch, ring products, noise, body band, wash band, which part rings longer
                struct R { float scale, ring, noise, bodyHz, bodyQ, washHz, washQ, bodyLen, washLen, bloom, click, gb, gw; };
                static constexpr std::array<R, 3> recipes { {
                    { 0.90f, 0.20f, 0.20f, 3400.0f, 1.4f,  8500.0f, 0.9f, 1.00f, 0.40f, 0.000f, 1.00f, 1.05f, 0.6f }, // RIDE: ping + stick, the wash fades first
                    { 0.95f, 0.60f, 0.55f, 3900.0f, 0.7f, 10500.0f, 0.6f, 0.70f, 1.00f, 0.020f, 0.00f, 1.4f, 2.6f }, // CRASH: broad, blooms, bright tail
                    { 1.00f, 0.10f, 0.10f, 3000.0f, 2.0f,  8000.0f, 1.2f, 1.00f, 0.30f, 0.000f, 0.60f, 1.0f, 0.4f }, // BELL: the bell carries it
                } };
                const auto& rc = recipes[static_cast<size_t> (std::clamp (variant_, 0, 2))];
                for (int k = 0; k < 6; ++k)
                    sqInc_[static_cast<size_t> (k)] *= rc.scale;
                cymRing_ = rc.ring;
                cymNoise_ = rc.noise;
                cymClick_ = rc.click;
                const float tone = expMap (p[5], 0.75f, 1.35f); // TONE moves both bands
                bp_.setCutoff (sr, std::min (rc.bodyHz * tone, static_cast<float> (sr) * 0.45f), rc.bodyQ);
                bp2_.setCutoff (sr, std::min (rc.washHz * tone, static_cast<float> (sr) * 0.45f), rc.washQ);
                hp_.setCutoff (sr, 1200.0f * tone, 0.7f);
                const float len = seconds * (1.0f - choke * 0.85f);
                coefB_ = decayCoef (len * rc.bodyLen, sr);
                coefW_ = decayCoef (len * rc.washLen, sr);
                gainB_ = rc.gb;
                gainW_ = rc.gw;
                attackCoef_ = rc.bloom > 0.0f ? decayCoef (rc.bloom, sr) : 0.0f;
                clickCoef_ = decayCoef (0.004f, sr);
                for (int k = 0; k < 3; ++k)
                    bellInc_[static_cast<size_t> (k)] *= rc.scale;
            }
            break;
        }

        case MachineType::Clap:
        {
            const float centre = expMap (p[0], 600.0f, 4000.0f) * (variant_ == 1 ? 1.8f : 1.0f);
            bp_.setCutoff (sr, std::min (centre, static_cast<float> (sr) * 0.45f), variant_ == 1 ? 3.0f : 2.0f);
            tailCoef_ = decayCoef (expMap (p[1], 0.05f, 1.2f), sr);
            burstGap_ = std::max (1, static_cast<int> (expMap (p[2], 0.004f, 0.03f) * static_cast<float> (sr)));
            burstCount_ = variant_ == 1 ? 1 : 1 + static_cast<int> (std::lround (norm127 (p[3]) * 5.0f)) + (variant_ == 2 ? 5 : 0);
            jitter_ = norm127 (p[4]) * (variant_ == 2 ? 1.0f : 0.5f);
            tailLevel_ = norm127 (p[5]) * 0.6f;
            color_ = norm127 (p[6]);
            burstCoef_ = decayCoef (variant_ == 1 ? 0.012f : 0.008f, sr);
            const float drive = norm127 (p[7]);
            driveK_ = 1.0f + drive * drive * drive * 10.0f;
            driveNorm_ = 1.0f / softSat (driveK_);
            break;
        }

        case MachineType::Chip:
        {
            baseHz_ = variant_ == 2 ? expMap (p[0], 30.0f, 500.0f) : expMap (p[0], 40.0f, 2000.0f);
            ampCoef_ = decayCoef (decayTime (p[1]), sr);
            duty_ = 0.05f + norm127 (p[2]) * 0.45f;
            wave_ = std::min (3, static_cast<int> (norm127 (p[3]) * 4.0f));
            static constexpr std::array<std::array<float, 4>, 8> chords { { { 0, 0, 0, 0 }, { 0, 12, 0, 12 }, { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 5, 7, 12 }, { 0, 4, 7, 11 }, { 0, 3, 6, 9 }, { 0, 7, 12, 19 } } };
            const int chord = variant_ == 0 ? std::min (7, static_cast<int> (norm127 (p[4]) * 8.0f)) : 0;
            arp_ = chords[static_cast<size_t> (chord)];
            arpLen_ = chord == 0 ? 1 : 4;
            arpSamples_ = std::max (1, static_cast<int> (static_cast<float> (sr) / expMap (p[5], 8.0f, 60.0f)));
            ringRatio_ = 1.0f + norm127 (p[6]) * 3.0f;
            ringAmt_ = norm127 (p[6]);
            toneOpen_ = p[7] >= 127.0f;
            toneCoef_ = toneOpen_ ? 1.0f : 1.0f - std::exp (-kTwoPi * expMap (p[7], 200.0f, 20000.0f) / static_cast<float> (sr));
            zapSemis_ = variant_ == 1 ? 48.0f : 0.0f;
            zapCoef_ = decayCoef (0.05f + norm127 (p[5]) * 0.3f, sr);
            break;
        }

        case MachineType::Circuit:
        {
            // PTCH = where the ladder rings, PENV/PDEC = how far and how fast the cutoff falls to it
            const float lo = variant_ == 1 ? 60.0f : variant_ == 3 ? 200.0f : 25.0f, hi = variant_ == 1 ? 600.0f : variant_ == 3 ? 6000.0f : 300.0f;
            baseHz_ = expMap (p[0], lo, hi);
            ampCoef_ = decayCoef (decayTime (p[1]) * (variant_ == 3 ? 0.6f : 1.0f), sr);
            circRes_ = 0.75f + 0.27f * norm127 (p[2]); // just past self-oscillation at the top
            circPenv_ = norm127 (p[3]) * (variant_ == 2 ? 7.0f : 4.0f); // octaves
            circPdecCoef_ = decayCoef (expMap (p[4], 0.003f, variant_ == 2 ? 0.12f : 0.4f), sr);
            circExc_ = norm127 (p[5]);
            circDrive_ = 1.0f + norm127 (p[6]) * norm127 (p[6]) * 6.0f;
            circProfile_ = std::min (2, static_cast<int> (norm127 (p[7]) * 3.0f));
            circColour_ = circProfile_ == 0 ? 0.14f : circProfile_ == 2 ? 0.65f : 0.39f;
            break;
        }

        default:
            break;
    }
}

void MachineVoice::trigger (float velocity, float semitones)
{
    if (type_ == MachineType::Off)
        return;

    velocity_ = clampf (velocity, 0.0f, 1.0f);
    pitchMul_ = std::exp2 (clampf (semitones, -48.0f, 48.0f) * (1.0f / 12.0f));
    active_ = true;
    if (isFamily (type_))
    {
        fam_.trigger (velocity_, pitchMul_);
        return;
    }
    if (type_ == MachineType::HatRide)
    {
        hat_.trigger (velocity_, pitchMul_);
        return;
    }
    amp_ = velocity_;
    envB_ = envW_ = velocity_;
    phase_ = 0.0;
    pitchEnv_ = 1.0f;
    noiseEnv_ = 1.0f;
    toneState_ = 0.0f;
    impulseRemaining_ = impulseLength_;
    sweep_ = 1.0f;
    holdRemaining_ = holdSamples_;
    preSamples_ = 0;
    if (type_ == MachineType::DeepKick && variant_ == 6 && clickAmount_ > 0.0f)
    {
        preSamples_ = static_cast<int> (0.0022 * sampleRate_);
        phase_ = 0.5 + 0.25 * std::min (1.0, clickAmount_ * 1.5); // the reset lands near the trough: that step is the click
    }
    clickEnv_ = 1.0f;
    if (type_ == MachineType::Sample)
    {
        playing_ = sample_.load (std::memory_order_acquire);
        const double n = playing_ != nullptr ? static_cast<double> (playing_->data.size()) : 0.0;
        const double start = smpStartFrac_ * n, end = start + smpLenFrac_ * (n - start);
        smpPos_ = variant_ == 1 ? end - 1.0 : start;   // REVERSE plays from the end back to the start
        smpEnd_ = variant_ == 1 ? start : end;
        if (n < 2.0)
            active_ = false;
    }
    if (type_ == MachineType::Circuit)
    {
        ladder_.reset();
        circPrevIn_ = std::round (0.0015f * static_cast<float> (sampleRate_)); // samples of push
        circBurst_ = static_cast<int> (circPrevIn_) + static_cast<int> (circExc_ * 0.004f * static_cast<float> (sampleRate_));
    }
    modPhase_ = car2Phase_ = 0.0;
    indexEnv_ = 1.0f;
    prevMod_ = prevMod2_ = 0.0f;
    modeY1_.fill (0.0f);
    modeY2_.fill (0.0f);
    skinBendEnv_ = 1.0f;
    strikeRemaining_ = strikeLength_;
    strikeState_ = 0.0f;
    skinEnv_ = 1.0f;
    buzzHp_ = buzzPrev_ = 0.0f;
    if (type_ == MachineType::Boom)
        amp_ = velocity_ * (1.0f + accent_ * 0.6f);
    bp_.reset();
    bp2_.reset();
    romPos_ = 0.0;
    hp_.reset();
    bellPhase_.fill (0.0);
    bellEnv_ = 1.0f;
    shimPhase_ = 0.0f;
    attackEnv_ = attackCoef_ > 0.0f ? 0.0f : 1.0f;
    burstIndex_ = 0;
    burstCounter_ = 0;
    nextBurst_ = 0;
    burstEnv_ = 0.0f;
    tailEnv_ = 0.0f;
    tailStarted_ = false;
    arpIdx_ = 0;
    arpCounter_ = 0;
    zapEnv_ = 1.0f;
    ringPhase_ = 0.0;
}

float MachineVoice::process()
{
    if (! active_)
        return 0.0f;

    float y = 0.0f;

    if (isFamily (type_))
    {
        y = fam_.process (fmMul_);
        active_ = fam_.isActive();
        return y;
    }
    if (type_ == MachineType::HatRide)
    {
        y = hat_.process (fmMul_);
        active_ = hat_.isActive();
        return y;
    }

    switch (type_)
    {
        case MachineType::GndSine:
        case MachineType::PulseKick:
        {
            float hz = (baseHz_ * pitchMul_ * fmMul_);
            if (rampSemis_ > 0.0f)
            {
                hz *= std::exp2 (rampSemis_ * pitchEnv_ * (1.0f / 12.0f));
                pitchEnv_ *= pitchEnvCoef_;
            }

            float s = std::sin (kTwoPi * static_cast<float> (phase_ + startPhase_));
            phase_ += hz / sampleRate_;
            if (phase_ >= 1.0)
                phase_ -= std::floor (phase_);

            if (type_ == MachineType::PulseKick)
            {
                if (harmK_ > 1.0f)
                    s = std::tanh (harmK_ * s) * harmNorm_;
                if (noiseAmount_ > 0.0f)
                {
                    s += rng_.bipolar() * noiseEnv_ * noiseAmount_;
                    noiseEnv_ *= noiseCoef_;
                }
                y = s * amp_;
                if (clipDrive_ > 1.0f)
                    y = softSat (clipDrive_ * y) * clipNorm_;
            }
            else
            {
                y = s * amp_;
            }

            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::GndNoise:
        {
            const float n = rng_.bipolar();
            toneState_ += toneCoef_ * (n - toneState_);
            y = toneState_ * amp_;
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::DeepKick:
        {
            if (preSamples_ > 0) // DIODE: a short swing of the trigger pulse, then the oscillator snaps to its start
            {
                const float u = 1.0f - static_cast<float> (preSamples_--) / static_cast<float> (0.0022 * sampleRate_);
                y = 0.45f * std::min (1.0f, clickAmount_ * 1.5f) * std::sin (u * 4.2f) * velocity_;
                break;
            }

            // Analog-style sweep: the distance to the end pitch falls exponentially in Hz.
            // RISE plays the sweep upwards: it starts below the end pitch and climbs to it
            const float hz = variant_ == 2 ? (baseHz_ * pitchMul_ * fmMul_) * (1.0f + (bendRatio_ - 1.0f) * (1.0f - sweep_)) / bendRatio_
                                           : (baseHz_ * pitchMul_ * fmMul_) * (1.0f + (bendRatio_ - 1.0f) * sweep_);
            sweep_ *= sweepCoef_;

            float s = std::sin (kTwoPi * static_cast<float> (phase_));
            phase_ += hz / sampleRate_;
            if (phase_ >= 1.0)
                phase_ -= std::floor (phase_);

            // DRIV shapes the oscillator before the VCA, so the overtones stay in the tail
            // (measured on the reference kicks: 3rd harmonic ~ -14 dB even when quiet).
            if (variant_ == 6)
                s = (softSat (driveK_ * (s + 0.08f)) - softSat (driveK_ * 0.08f)) * driveNorm_; // the diodes are not a perfect pair
            else if (driveK_ > 1.0f)
                s = softSat (driveK_ * s) * driveNorm_;

            y = s * amp_;
            if (attackCoef_ > 0.0f) // SOFT: the body fades in
            {
                attackEnv_ = 1.0f - (1.0f - attackEnv_) * attackCoef_;
                y *= attackEnv_;
            }
            if (clickAmount_ > 0.0f)
            {
                y += (variant_ == 5 ? 1.2f : variant_ == 6 ? 0.05f * rng_.bipolar() : rng_.bipolar()) * clickEnv_ * clickAmount_ * velocity_; // CL: a pulse, not noise
                clickEnv_ *= clickCoef_;
            }
            if (! toneOpen_)
            {
                toneState_ += toneCoef_ * (y - toneState_);
                y = toneState_;
            }

            if (holdRemaining_ > 0)
                --holdRemaining_;
            else
                amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Sample:
        {
            if (playing_ == nullptr)
            {
                active_ = false;
                break;
            }
            const auto& d = playing_->data;
            const bool rev = variant_ == 1;
            if (rev ? smpPos_ <= smpEnd_ : smpPos_ >= smpEnd_ - 1.0)
            {
                active_ = false;
                break;
            }
            const auto i0 = static_cast<size_t> (smpPos_);
            const float fr = static_cast<float> (smpPos_ - static_cast<double> (i0));
            float s = d[i0] + fr * (d[std::min (i0 + 1, d.size() - 1)] - d[i0]);
            const double inc = playing_->rate / sampleRate_ * smpPitch_ * static_cast<double> (pitchMul_ * fmMul_);
            smpPos_ += rev ? -inc : inc;
            if (! toneOpen_)
            {
                toneState_ += toneCoef_ * (s - toneState_);
                s = toneState_;
            }
            if (smpSteps_ > 0.0f)
                s = std::round (s * smpSteps_) / smpSteps_;
            if (driveK_ > 1.0f)
                s = softSat (driveK_ * s) * driveNorm_;
            y = s * amp_;
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Metal:
        {
            const float hz = (baseHz_ * pitchMul_ * fmMul_) * std::exp2 (sweepSemis_ * indexEnv_ * (1.0f / 12.0f));
            const auto fs = static_cast<float> (sampleRate_);

            // Modulator with averaged self-feedback (keeps feedback noisy but stable).
            const float m = std::sin (kTwoPi * static_cast<float> (modPhase_) + feedback_ * 0.5f * (prevMod_ + prevMod2_));
            prevMod2_ = prevMod_;
            prevMod_ = m;
            const float pm = index_ * indexEnv_ * m;

            const float c1 = std::sin (kTwoPi * static_cast<float> (phase_) + pm);
            float s = c1;
            if (spread_ > 0.0f)
            {
                const float c2 = std::sin (kTwoPi * static_cast<float> (car2Phase_) + 0.7f * pm);
                s = (c1 + 0.8f * spread_ * c2) / (1.0f + 0.8f * spread_);
                car2Phase_ += hz * spreadRatio_ / fs;
                car2Phase_ -= std::floor (car2Phase_);
            }

            phase_ += hz / fs;
            phase_ -= std::floor (phase_);
            modPhase_ += hz * ratio_ / fs;
            modPhase_ -= std::floor (modPhase_);
            indexEnv_ *= indexCoef_;

            y = s * amp_;
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Skin:
        {
            if (variant_ == 7)
            {
                const float bend = std::exp2 (skinBendSemis_ * skinBendEnv_ * (1.0f / 12.0f));
                skinBendEnv_ *= skinBendCoef_;
                const double inc = static_cast<double> ((baseHz_ * pitchMul_ * fmMul_) * bend) / sampleRate_;
                phase_ += inc;
                phase_ -= std::floor (phase_);
                car2Phase_ += inc * static_cast<double> (ratio_);
                car2Phase_ -= std::floor (car2Phase_);
                const float body = (std::sin (kTwoPi * static_cast<float> (phase_)) + spread_ * std::sin (kTwoPi * static_cast<float> (car2Phase_))) / (1.0f + spread_);
                toneState_ += toneCoef_ * (rng_.bipolar() - toneState_);
                buzzHp_ = 0.95f * (buzzHp_ + toneState_ - buzzPrev_);
                buzzPrev_ = toneState_;
                y = (0.8f * body * skinEnv_ + 2.0f * noiseAmount_ * buzzHp_ * noiseEnv_) * velocity_ * skinGain_;
                skinEnv_ *= skinEnvCoef_;
                noiseEnv_ *= noiseCoef_;
                if (skinEnv_ < kSilence && noiseEnv_ < kSilence)
                    active_ = false;
                break;
            }
            // Excitation: a short (hard) or longer, darker (soft) noise burst.
            float x = 0.0f;
            if (strikeRemaining_ > 0)
            {
                const float n = (strikeRemaining_ == strikeLength_) ? 1.0f : rng_.bipolar();
                strikeState_ += strikeCoef_ * (n - strikeState_);
                x = strikeState_ * strikeGain_ * velocity_;
                --strikeRemaining_;
            }

            const float bend = std::exp2 (skinBendSemis_ * skinBendEnv_ * (1.0f / 12.0f));
            skinBendEnv_ *= skinBendCoef_;
            const float w0 = kTwoPi * (baseHz_ * pitchMul_ * fmMul_) * bend / static_cast<float> (sampleRate_);

            float sum = 0.0f;
            for (int k = 0; k < kModes; ++k)
            {
                const auto ks = static_cast<size_t> (k);
                const float w = std::min (w0 * modeRatio_[ks], 3.0f); // stay below Nyquist
                const float r = modeR_[ks];
                const float out = 2.0f * r * std::cos (w) * modeY1_[ks] - r * r * modeY2_[ks] + std::sin (w) * x;
                modeY2_[ks] = modeY1_[ks];
                modeY1_[ks] = out;
                sum += out * modeWeight_[ks];
            }

            // BUZZ: high-passed noise that rattles with the drum's own amplitude (snare wires).
            if (buzz_ > 0.0f)
            {
                const float n = rng_.bipolar() * std::abs (sum);
                buzzHp_ = 0.9f * (buzzHp_ + n - buzzPrev_);
                buzzPrev_ = n;
                sum += buzz_ * 2.0f * buzzHp_;
            }

            y = sum * skinGain_;
            skinEnv_ *= skinEnvCoef_;
            if (strikeRemaining_ == 0 && skinEnv_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::GndImpulse:
            y = velocity_;
            if (--impulseRemaining_ <= 0)
                active_ = false;
            break;

        case MachineType::Boom:
        {
            const float hz = (baseHz_ * pitchMul_ * fmMul_) * std::exp2 (rampSemis_ * pitchEnv_ * (1.0f / 12.0f));
            pitchEnv_ *= pitchEnvCoef_;
            float s = std::sin (kTwoPi * static_cast<float> (phase_));
            phase_ += hz / sampleRate_;
            phase_ -= std::floor (phase_);
            y = softSat (driveK_ * s * amp_) * driveNorm_ * std::min (1.0f, amp_ * 4.0f);
            if (clickAmount_ > 0.0f)
            {
                y += (clickEnv_ > 0.3f ? 1.0f : -0.5f) * clickEnv_ * clickAmount_ * 0.5f * velocity_;
                clickEnv_ *= clickCoef_;
            }
            if (! toneOpen_)
            {
                toneState_ += toneCoef_ * (y - toneState_);
                y = toneState_;
            }
            if (holdRemaining_ > 0)
                --holdRemaining_;
            else
                amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Six:
        case MachineType::Cym:
        case MachineType::Tin:
        {
            if (rom_)
            {
                const bool open = romOpen_;
                const auto& rom = romHat (open);
                const auto idx = static_cast<size_t> (romPos_);
                romPos_ += romInc_ * static_cast<double> (pitchMul_ * fmMul_);
                float x = idx < rom.size() ? rom[idx] : 0.0f; // raw, no interpolation: the grit is part of it
                if (romSteps_ < 31.0f)
                    x = std::round (x * romSteps_) / romSteps_;
                float l, b, h;
                bp_.tick (x, l, b, h);
                x = hp_.highpass (l) * romGain_;
                y = softSat (driveK_ * x * amp_) * driveNorm_;
                if (holdRemaining_ > 0)
                    --holdRemaining_;
                else
                    amp_ *= ampCoef_;
                if (amp_ < kSilence || idx >= rom.size())
                    active_ = false;
                break;
            }
            float sq = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                auto& ph = sqPhase_[static_cast<size_t> (k)];
                ph += sqInc_[static_cast<size_t> (k)] * pitchMul_ * fmMul_;
                ph -= std::floor (ph);
                sq += ph < 0.5 ? 1.0f : -1.0f;
            }
            sq *= (1.0f / 6.0f);
            const float n = rng_.bipolar();
            float x = metal_ * sq + (1.0f - metal_) * n;
            if (china_)
                x = 0.5f * x + 0.8f * sq * (n > 0.0f ? 1.0f : -1.0f);
            if (shimDepth_ > 0.0f)
            {
                shimPhase_ += shimInc_;
                shimPhase_ -= std::floor (shimPhase_);
                x *= 1.0f - shimDepth_ * (0.5f + 0.5f * std::sin (kTwoPi * shimPhase_));
            }
            if (cymNew_)
            {
                // ring products of the plate pairs: the clangy sidebands
                float ring = 0.0f;
                for (int k = 0; k < 3; ++k)
                    ring += (sqPhase_[static_cast<size_t> (k)] < 0.5 ? 1.0f : -1.0f) * (sqPhase_[static_cast<size_t> (k + 3)] < 0.5 ? 1.0f : -1.0f);
                float src = (1.0f - cymRing_) * sq + cymRing_ * ring * (1.0f / 3.0f);
                src = (1.0f - cymNoise_) * src + cymNoise_ * n;
                if (china_)
                    src = 0.6f * src + 0.6f * sq * (n > 0.0f ? 1.0f : -1.0f);
                if (shimDepth_ > 0.0f)
                {
                    shimPhase_ += shimInc_;
                    shimPhase_ -= std::floor (shimPhase_);
                    src *= 1.0f - shimDepth_ * (0.5f + 0.5f * std::sin (kTwoPi * shimPhase_));
                }
                float l1, b1, h1, l2, b2, h2;
                bp_.tick (src, l1, b1, h1);
                bp2_.tick (src + n * clickEnv_ * cymClick_, l2, b2, h2);
                float bloom = 1.0f;
                if (attackCoef_ > 0.0f)
                {
                    attackEnv_ = 1.0f - (1.0f - attackEnv_) * attackCoef_;
                    bloom = attackEnv_;
                }
                float out = hp_.highpass (b1 * gainB_ * envB_ + b2 * gainW_ * envW_ * bloom) + n * clickEnv_ * cymClick_ * 0.2f * envB_;
                clickEnv_ *= clickCoef_;
                if (bellAmp_ > 0.0f)
                {
                    float bell = 0.0f;
                    for (int k = 0; k < 3; ++k)
                    {
                        auto& ph = bellPhase_[static_cast<size_t> (k)];
                        ph += bellInc_[static_cast<size_t> (k)] * pitchMul_ * fmMul_;
                        ph -= std::floor (ph);
                        bell += std::sin (kTwoPi * static_cast<float> (ph)) / static_cast<float> (k + 1);
                    }
                    out += bell * bellAmp_ * bellEnv_ * 0.5f * envB_;
                    bellEnv_ *= bellCoef_;
                }
                y = softSat (driveK_ * out) * driveNorm_;
                envB_ *= coefB_;
                envW_ *= coefW_;
                amp_ = std::max (envB_, envW_);
                if (amp_ < kSilence)
                    active_ = false;
                break;
            }
            float l, b, h;
            bp_.tick (x, l, b, h);
            if (classic_)
            {
                float l2, b2, h2;
                bp2_.tick (x, l2, b2, h2);
                x = hp_.highpass (b + 0.8f * b2) * metalGain_ + n * clickEnv_ * 0.4f;
                clickEnv_ *= clickCoef_;
            }
            else
                x = hp_.highpass (b) * metalGain_;
            if (bellAmp_ > 0.0f)
            {
                float bell = 0.0f;
                for (int k = 0; k < 3; ++k)
                {
                    auto& ph = bellPhase_[static_cast<size_t> (k)];
                    ph += bellInc_[static_cast<size_t> (k)] * pitchMul_ * fmMul_;
                    ph -= std::floor (ph);
                    bell += std::sin (kTwoPi * static_cast<float> (ph)) / static_cast<float> (k + 1);
                }
                x += bell * bellAmp_ * bellEnv_ * 0.5f;
                bellEnv_ *= bellCoef_;
            }
            if (attackCoef_ > 0.0f)
            {
                attackEnv_ = 1.0f - (1.0f - attackEnv_) * attackCoef_;
                x *= attackEnv_;
            }
            y = softSat (driveK_ * x * amp_) * driveNorm_;
            if (classic_)
                y = std::round (y * 0.55f * 32.0f) * (1.0f / 32.0f); // 6-bit grit, level like the other hats
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Clap:
        {
            if (burstIndex_ < burstCount_ && burstCounter_ >= nextBurst_)
            {
                burstEnv_ = 1.0f;
                ++burstIndex_;
                nextBurst_ += std::max (1, static_cast<int> (static_cast<float> (burstGap_) * (1.0f + jitter_ * rng_.bipolar())));
            }
            ++burstCounter_;
            if (burstIndex_ >= burstCount_ && ! tailStarted_ && burstEnv_ < 0.5f)
            {
                tailStarted_ = true;
                tailEnv_ = tailLevel_;
            }
            const float n = rng_.bipolar();
            float l, b, h;
            bp_.tick (n, l, b, h);
            const float sig = ((1.0f - color_) * n * 0.4f + color_ * b * 1.6f) * 1.7f;
            y = softSat (driveK_ * sig * (burstEnv_ + tailEnv_)) * driveNorm_ * velocity_;
            burstEnv_ *= burstCoef_;
            tailEnv_ *= tailCoef_;
            if (burstIndex_ >= burstCount_ && tailStarted_ && burstEnv_ < kSilence && tailEnv_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Chip:
        {
            const float semis = arp_[static_cast<size_t> (arpIdx_)] + zapSemis_ * zapEnv_;
            zapEnv_ *= zapCoef_;
            if (++arpCounter_ >= arpSamples_)
            {
                arpCounter_ = 0;
                arpIdx_ = (arpIdx_ + 1) % arpLen_;
            }
            const float hz = (baseHz_ * pitchMul_ * fmMul_) * std::exp2 (semis * (1.0f / 12.0f));
            phase_ += hz / sampleRate_;
            if (phase_ >= 1.0)
            {
                phase_ -= std::floor (phase_);
                held_ = rng_.bipolar();
            }
            const float ph = static_cast<float> (phase_);
            float s = wave_ == 0 ? (ph < duty_ ? 1.0f : -1.0f) : wave_ == 1 ? 4.0f * std::abs (ph - 0.5f) - 1.0f : wave_ == 2 ? 2.0f * ph - 1.0f : held_;
            if (ringAmt_ > 0.0f)
            {
                ringPhase_ += hz * ringRatio_ / sampleRate_;
                ringPhase_ -= std::floor (ringPhase_);
                s *= (1.0f - ringAmt_) + ringAmt_ * (ringPhase_ < 0.5 ? 1.0f : -1.0f);
            }
            if (! toneOpen_)
            {
                toneState_ += toneCoef_ * (s - toneState_);
                s = toneState_;
            }
            y = s * amp_ * (variant_ == 2 ? 0.95f : 0.6f);
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        case MachineType::Circuit:
        {
            // excitation: an impulse, then a short noise burst whose length grows with EXC
            float in = 0.0f;
            if (circBurst_ > 0)
            {
                // a 1.5 ms push, then noise for the rest of the burst
                in = (circPrevIn_ > 0.0f ? 1.0f : rng_.bipolar() * circExc_) * velocity_ * 2.0f;
                --circBurst_;
                circPrevIn_ -= 1.0f;
            }
            const float cutoff = (baseHz_ * pitchMul_ * fmMul_) * std::exp2 (circPenv_ * pitchEnv_);
            pitchEnv_ *= circPdecCoef_;
            const float bias = circColour_ * 0.22f;
            const float mixed = circProfile_ == 0 ? std::tanh (in * circDrive_ * 0.5f)
                              : circProfile_ == 1 ? std::tanh (in * circDrive_ + bias) - std::tanh (bias)
                                                  : std::tanh (in * circDrive_ * 2.0f + 0.62f) - std::tanh (0.62f);
            // the ladder runs at twice the rate; the two outputs are averaged
            const float rate2 = static_cast<float> (sampleRate_) * 2.0f;
            float z = ladder_.process (mixed, cutoff, rate2, circRes_, circColour_ * 0.035f);
            z += ladder_.process (mixed, cutoff, rate2, circRes_, circColour_ * 0.035f);
            z *= 0.5f;
            const float v = z * amp_ * 5.0f;
            y = circProfile_ == 2 ? 0.82f * (std::tanh (v * 3.0f + 0.35f) - std::tanh (0.35f)) : std::tanh (v * (1.2f + circColour_) + bias) - std::tanh (bias);
            amp_ *= ampCoef_;
            if (amp_ < kSilence)
                active_ = false;
            break;
        }

        default:
            active_ = false;
            break;
    }

    return y;
}

} // namespace dvd
