#include "dvd/Factory.h"
#include "dvd/Engine.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace dvd
{
namespace
{
constexpr double kRate = 48000.0;

struct Layer
{
    MachineType machine;
    int variant;
    float gain;
    std::vector<std::pair<const char*, float>> values;
};

struct Recipe
{
    float seconds, drive, topHz, room;
    std::vector<Layer> layers;
};

Recipe recipe (int voice)
{
    using M = MachineType;
    switch (voice)
    {
        case 0: // BD: a felt beater on a skin over a deep, short sweep
            return { 0.7f, 2.2f, 7000.0f, 0.10f, { { M::Plate, 0, 0.8f, { { "ptch", 55 }, { "dec", 45 }, { "strk", 120 }, { "bend", 60 }, { "nois", 25 } } },
                                                    { M::DeepKick, 0, 0.9f, { { "ptch", 42 }, { "dec", 55 }, { "clik", 60 } } } } };
        case 1: // B2: a long low drop with some growl on it
            return { 1.3f, 2.8f, 4000.0f, 0.0f, { { M::Boom, 0, 1.0f, { { "ptch", 44 }, { "dec", 85 }, { "driv", 60 } } },
                                                   { M::Disc, 0, 0.35f, { { "ptch", 40 }, { "dec", 60 }, { "rate", 40 }, { "body", 90 } } } } };
        case 2: // SD: a wooden snare with a room around it
            return { 0.6f, 2.0f, 11000.0f, 0.35f, { { M::Skin, 1, 1.0f, { { "ptch", 58 }, { "dec", 45 }, { "strk", 110 }, { "buzz", 105 } } },
                                                     { M::Rom12, 1, 0.6f, { { "ptch", 58 }, { "rate", 15 } } } } };
        case 3: // CP: a small crowd
            return { 0.6f, 1.6f, 9000.0f, 0.45f, { { M::Clap, 2, 1.0f, { { "dec", 60 }, { "room", 90 } } }, { M::Plate, 6, 0.5f, { { "ptch", 62 }, { "nois", 100 } } } } };
        case 4: // TM: a floor tom
            return { 0.9f, 1.6f, 8000.0f, 0.25f, { { M::Skin, 0, 1.0f, { { "ptch", 40 }, { "dec", 65 }, { "strk", 100 }, { "bend", 50 } } },
                                                    { M::Rom12, 7, 0.4f, { { "ptch", 58 } } } } };
        case 5: // PC: a conga slap
            return { 0.5f, 1.5f, 9000.0f, 0.25f, { { M::Skin, 2, 1.0f, { { "ptch", 66 }, { "dec", 45 }, { "strk", 120 } } }, { M::Plate, 1, 0.4f, { { "ptch", 55 }, { "dec", 30 } } } } };
        case 6: // CH: two thin plates pressed together
            return { 0.25f, 1.3f, 10500.0f, 0.10f, { { M::Tin, 0, 0.9f, { { "dec", 35 } } }, { M::Plate, 2, 0.8f, { { "ptch", 75 }, { "dec", 35 }, { "matr", 110 }, { "nois", 90 } } } } };
        case 7: // OH: the same pair, let go
            return { 0.8f, 1.3f, 10000.0f, 0.15f, { { M::Tin, 1, 0.9f, { { "dec", 60 } } }, { M::Plate, 3, 0.8f, { { "ptch", 75 }, { "dec", 45 }, { "matr", 115 }, { "nois", 90 } } } } };
        case 8: // RD: stick on a ride
            return { 1.6f, 1.2f, 9500.0f, 0.15f, { { M::Cym, 0, 1.0f, { { "dec", 85 } } }, { M::Rom12, 5, 0.4f, { { "ptch", 80 }, { "dec", 60 } } } } };
        case 9: // CY: a crash
            return { 2.4f, 1.3f, 9500.0f, 0.20f, { { M::Cym, 1, 1.0f, { { "dec", 100 } } }, { M::Plate, 4, 0.6f, { { "ptch", 60 }, { "dec", 55 }, { "matr", 125 }, { "nois", 80 } } } } };
        case 10: // CB: a muted bell
            return { 0.4f, 1.6f, 8000.0f, 0.20f, { { M::Metal, 1, 1.0f, { { "ptch", 72 }, { "dec", 42 } } }, { M::Plate, 5, 0.5f, { { "ptch", 80 }, { "dec", 40 } } } } };
        default: // FX: a disc spinning down, played back too slow
            return { 1.4f, 1.8f, 7000.0f, 0.30f, { { M::Disc, 7, 1.0f, { { "ptch", 45 }, { "dec", 75 }, { "rate", 40 }, { "serv", 100 } } },
                                                    { M::Mod, 6, 0.5f, { { "ptch", 45 }, { "dec", 70 }, { "lfod", 60 } } } } };
    }
}

SampleData record (int voice)
{
    const auto r = recipe (voice);
    const auto n = static_cast<size_t> (static_cast<double> (r.seconds) * kRate);
    std::vector<float> sum (n, 0.0f);

    for (size_t k = 0; k < r.layers.size(); ++k)
    {
        const auto& layer = r.layers[k];
        VoiceParams p;
        p.setMachine (layer.machine);
        p.variant = layer.variant;
        for (const auto& kv : layer.values)
            setParamByName (p, kv.first, kv.second);

        Voice v;
        v.setParams (p);
        v.prepare (kRate, 0xd5d0u + 977u * static_cast<uint32_t> (voice * 4 + static_cast<int> (k)));
        v.trigger (1.0f);
        std::vector<float> y (n);
        float peak = 1.0e-6f;
        for (auto& s : y)
        {
            float left = 0.0f, right = 0.0f;
            v.chainSample (v.machineSample(), nullptr, left, right);
            s = 0.5f * (left + right);
            peak = std::max (peak, std::abs (s));
        }
        for (size_t i = 0; i < n; ++i)
            sum[i] += y[i] * layer.gain / peak;
    }

    // a small room: a few early reflections, each duller than the last
    static constexpr std::array<double, 4> kTaps { 0.0067, 0.0113, 0.0171, 0.0263 };
    std::vector<float> wet = sum;
    for (size_t t = 0; t < kTaps.size() && r.room > 0.0f; ++t)
    {
        const auto delay = static_cast<size_t> (kTaps[t] * kRate);
        const float gain = r.room * std::pow (0.7f, static_cast<float> (t)), coef = 0.45f / static_cast<float> (t + 1);
        float lp = 0.0f;
        for (size_t i = delay; i < n; ++i)
        {
            lp += coef * (sum[i - delay] - lp);
            wet[i] += gain * lp;
        }
    }

    // tape: saturation, a gentle top, a fade at the end of the recording
    const float coef = 1.0f - std::exp (-6.2831853f * r.topHz / static_cast<float> (kRate));
    float a = 0.0f, b = 0.0f, peak = 1.0e-6f;
    const auto fade = static_cast<size_t> (0.05 * kRate);
    for (size_t i = 0; i < n; ++i)
    {
        a += coef * (std::tanh (r.drive * wet[i]) - a);
        b += coef * (a - b);
        wet[i] = b * (n - i < fade ? static_cast<float> (n - i) / static_cast<float> (fade) : 1.0f);
        peak = std::max (peak, std::abs (wet[i]));
    }
    for (auto& s : wet)
        s *= 0.9f / peak;

    SampleData out;
    out.data = std::move (wet);
    out.rate = kRate;
    return out;
}
} // namespace

const SampleData& factorySample (int voice)
{
    static const auto all = [] {
        std::array<SampleData, kNumVoices> a;
        for (int v = 0; v < kNumVoices; ++v)
            a[static_cast<size_t> (v)] = record (v);
        return a;
    }();
    return all[static_cast<size_t> (std::clamp (voice, 0, kNumVoices - 1))];
}
} // namespace dvd
