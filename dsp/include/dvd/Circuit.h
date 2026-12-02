#pragma once

// CIRCUIT: the analog chain of dvd.bass (Circuit Engine 0.2.1), adapted for dvd.drum.
// Biased tanh mixer (PURE / IRON / FAULT) -> implicit nonlinear four-pole ladder (Newton, delay-free
// feedback, stage mismatch) -> asymmetric VCA, run oversampled and decimated with a windowed sinc.
// Source: therubyc/dvd.bass, src/Synth.h. Not a calibrated model of any hardware.

#include <algorithm>
#include <array>
#include <cmath>

namespace dvd
{
namespace circuit
{
    constexpr float kPi = 3.14159265358979323846f;

    /** Normalised transistor ladder, integrated with the implicit trapezoidal rule. */
    struct Ladder
    {
        std::array<float, 4> z {}, derivative {};

        void reset() { z.fill (0.0f); derivative.fill (0.0f); }

        float process (float input, float cutoff, float rate, float resonance, float mismatch)
        {
            const float h = std::tan (kPi * std::clamp (cutoff / rate, 0.00001f, 0.095f));
            const float k = 4.18f * std::clamp (resonance, 0.0f, 1.0f);
            const auto old = z;
            const std::array<float, 4> scale { 1.0f, 1.0f + mismatch, 1.0f - mismatch * 0.7f, 1.0f + mismatch * 0.4f };
            for (int iteration = 0; iteration < 4; ++iteration)
            {
                float t[4], d[4], r[4], diag[4], lower[4] = {};
                for (int i = 0; i < 4; ++i) { t[i] = std::tanh (z[static_cast<size_t> (i)]); d[i] = 1.0f - t[i] * t[i]; }
                const float in = std::tanh (input - k * z[3]);
                for (int i = 0; i < 4; ++i)
                {
                    const auto si = static_cast<size_t> (i);
                    const float a = h * scale[si];
                    r[i] = old[si] + a * (derivative[si] + (i ? t[i - 1] : in) - t[i]) - z[si];
                    diag[i] = 1.0f + a * d[i];
                    if (i)
                        lower[i] = -a * d[i - 1];
                }
                // cyclic lower-bidiagonal Jacobian: delta_i = b_i + c_i * delta_3
                float b[4], c[4];
                b[0] = r[0] / diag[0];
                c[0] = -h * scale[0] * k * (1.0f - in * in) / diag[0];
                for (int i = 1; i < 4; ++i) { b[i] = (r[i] - lower[i] * b[i - 1]) / diag[i]; c[i] = -lower[i] * c[i - 1] / diag[i]; }
                const float last = b[3] / (1.0f - c[3]);
                float maxStep = 0.0f;
                for (int i = 0; i < 4; ++i)
                {
                    const float delta = std::clamp (b[i] + c[i] * last, -0.8f, 0.8f);
                    z[static_cast<size_t> (i)] += delta;
                    maxStep = std::max (maxStep, std::abs (delta));
                }
                if (maxStep < 1.0e-6f)
                    break;
            }
            float prev = std::tanh (input - k * z[3]);
            for (int i = 0; i < 4; ++i) { const float t = std::tanh (z[static_cast<size_t> (i)]); derivative[static_cast<size_t> (i)] = prev - t; prev = t; }
            return z[3];
        }
    };

    /** Windowed-sinc low-pass for decimation, evaluated on output samples only. */
    template <int N = 63>
    struct Decimator
    {
        std::array<float, N> taps {}, history {};
        int pos = 0;

        void design (float cutoffCycles)
        {
            float sum = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                const int x = i - (N - 1) / 2;
                const float sinc = x ? std::sin (2.0f * kPi * cutoffCycles * static_cast<float> (x)) / (kPi * static_cast<float> (x)) : 2.0f * cutoffCycles;
                const float window = 0.42f - 0.5f * std::cos (2.0f * kPi * static_cast<float> (i) / (N - 1)) + 0.08f * std::cos (4.0f * kPi * static_cast<float> (i) / (N - 1));
                taps[static_cast<size_t> (i)] = sinc * window;
                sum += taps[static_cast<size_t> (i)];
            }
            for (auto& t : taps)
                t /= sum;
            history.fill (0.0f);
            pos = 0;
        }
        void push (float x) { history[static_cast<size_t> (pos)] = x; if (++pos == N) pos = 0; }
        float output() const
        {
            float y = 0.0f;
            int j = pos;
            for (int i = 0; i < N; ++i) { y += taps[static_cast<size_t> (i)] * history[static_cast<size_t> (j)]; if (++j == N) j = 0; }
            return y;
        }
    };

    enum class Profile { Pure, Iron, Fault };

    /** One channel of the CIRCUIT stage: mixer -> ladder -> VCA at `factor` x the host rate. */
    struct Channel
    {
        Ladder ladder;
        Decimator<63> decimator;
        float previous = 0.0f, rail = 0.0f, dc = 0.0f;

        void prepare (int factor)
        {
            ladder.reset();
            decimator.design (0.45f / static_cast<float> (factor));
            previous = rail = dc = 0.0f;
        }

        /** drive 0..1, cutoff in Hz (>= 0.99 * open means bypass the ladder), resonance 0..1. */
        float process (float x, Profile profile, float drive, float cutoff, bool filterOn, float resonance, float hostRate, int factor)
        {
            const float rate = hostRate * static_cast<float> (factor);
            const float colour = profile == Profile::Pure ? 0.14f : profile == Profile::Fault ? 0.65f : 0.39f;
            const float bias = colour * 0.22f;
            for (int j = 0; j < factor; ++j)
            {
                // linear interpolation up to the internal rate
                const float in = previous + (x - previous) * static_cast<float> (j + 1) / static_cast<float> (factor);
                const float g = 1.0f + drive * 4.0f;
                float mixed;
                if (profile == Profile::Pure)
                    mixed = 0.9f * std::tanh ((0.6f + 0.4f * g) * in) / (0.6f + 0.25f * g);
                else if (profile == Profile::Iron)
                    mixed = 1.35f * (std::tanh (g * (1.0f + colour * 0.8f) * in + bias) - std::tanh (bias)) / (1.0f + g * 0.55f);
                else
                {
                    const float hot = g * 2.1f * in;
                    rail += (1.0f - std::exp (-1.0f / (rate * 0.018f))) * (std::min (1.0f, std::abs (hot)) - rail);
                    mixed = 1.12f * (std::tanh (hot + 0.62f) - std::tanh (0.62f)) * (1.0f - 0.32f * rail) / (1.0f + g * 0.5f);
                }
                float y = mixed;
                if (filterOn)
                    y = ladder.process (mixed, cutoff * (1.0f - (profile == Profile::Fault ? 0.14f * rail : 0.0f)), rate, resonance, colour * 0.035f)
                        * (1.0f + resonance * 1.2f); // keep level as the resonance eats the body
                // asymmetric VCA-style output stage
                const float out = profile == Profile::Pure ? 1.1f * std::tanh (y * 1.1f)
                                : profile == Profile::Iron ? (std::tanh (y * (1.6f + colour) + bias) - std::tanh (bias)) / 1.3f
                                                           : 0.82f * (std::tanh (y * 3.0f + 0.35f) - std::tanh (0.35f)) / 1.4f;
                decimator.push (out);
            }
            previous = x;
            float s = decimator.output();
            dc += (1.0f - std::exp (-2.0f * kPi * 8.0f / hostRate)) * (s - dc);
            return s - dc;
        }
    };
} // namespace circuit
} // namespace dvd
