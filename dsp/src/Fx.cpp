#include "dvd/Fx.h"

namespace dvd
{
void FxSlot::prepare (double sampleRate)
{
    sampleRate_ = sampleRate;
    buffer_.assign (static_cast<size_t> (sampleRate * 0.3) + 4, 0.0f); // 300 ms: echo and comb
    writePos_ = 0;
    toneState_ = dampState_ = phase_ = dcX_ = dcY_ = 0.0f;
    set (type_, a_, b_);
}

void FxSlot::set (FxType type, float a, float b)
{
    if (type != type_)
    {
        std::fill (buffer_.begin(), buffer_.end(), 0.0f);
        toneState_ = dampState_ = dcX_ = dcY_ = 0.0f;
    }
    type_ = type;
    a_ = a;
    b_ = b;

    const float na = norm127 (a), nb = norm127 (b);
    const float sr = static_cast<float> (sampleRate_);
    const float maxDelay = static_cast<float> (buffer_.size()) - 3.0f;

    switch (type)
    {
        case FxType::Drive:
            gain_ = dbToGain (na * 42.0f);
            bias_ = 0.2f * na; // asymmetry grows with drive: even harmonics, more growl
            makeup_ = 0.85f;
            toneOpen_ = b >= 127.0f;
            toneCoef_ = 1.0f - std::exp (-kTwoPi * expMap (b, 300.0f, 18000.0f) / sr);
            break;

        case FxType::Fuzz:
            gain_ = dbToGain (na * 48.0f);
            mix_ = nb;
            makeup_ = 0.8f;
            break;

        case FxType::Fold:
            gain_ = 1.0f + na * 8.0f;
            bias_ = (nb - 0.5f) * kPi;
            break;

        case FxType::Crush:
            levels_ = std::exp2 (16.0f - na * 15.0f) * 0.5f;
            mix_ = nb;
            break;

        case FxType::Comb:
            delay_ = clampf (sr / expMap (a, 30.0f, 5000.0f), 1.0f, std::max (1.0f, maxDelay));
            feedback_ = clampf ((b - 64.0f) / 63.0f, -1.0f, 1.0f) * 0.97f;
            makeup_ = 1.0f - 0.5f * std::abs (feedback_);
            break;

        case FxType::Ring:
            inc_ = expMap (a, 20.0f, 5000.0f) / sr;
            mix_ = nb;
            break;

        case FxType::Echo:
            delay_ = clampf (expMap (a, 0.001f, 0.25f) * sr, 1.0f, std::max (1.0f, maxDelay));
            feedback_ = nb * 0.92f;
            break;

        case FxType::XMod:
            source_ = std::min (kNumVoices - 1, static_cast<int> (a / 16.0f));
            mix_ = nb;
            break;

        case FxType::Off:
        case FxType::Count:
            break;
    }
}

void FxSlot::trigger()
{
    phase_ = 0.0f; // RING restarts with every hit
}

float FxSlot::readDelay (float delaySamples) const
{
    const int size = static_cast<int> (buffer_.size());
    float pos = static_cast<float> (writePos_) - delaySamples;
    while (pos < 0.0f)
        pos += static_cast<float> (size);
    if (pos >= static_cast<float> (size)) // float rounding can land exactly on `size`
        pos -= static_cast<float> (size);
    const int i0 = std::min (static_cast<int> (pos), size - 1);
    const int i1 = (i0 + 1) % size;
    const float frac = pos - static_cast<float> (i0);
    return buffer_[static_cast<size_t> (i0)] + frac * (buffer_[static_cast<size_t> (i1)] - buffer_[static_cast<size_t> (i0)]);
}

float FxSlot::process (float x, const float* sources)
{
    switch (type_)
    {
        case FxType::Drive:
        {
            // Two stages: asymmetric tanh, then hard clip -> square-ish, huge sustain.
            float y = std::tanh (x * gain_ + bias_) - std::tanh (bias_);
            y = clampf (y * 1.6f, -1.0f, 1.0f);
            y = dcBlock (y);
            if (! toneOpen_)
            {
                toneState_ += toneCoef_ * (y - toneState_);
                y = toneState_;
            }
            return y * makeup_;
        }

        case FxType::Fuzz:
        {
            const float s = x * gain_;
            const float clipped = clampf (s, -1.0f, 1.0f);
            const float rectified = clampf (std::abs (s), 0.0f, 1.0f) * 2.0f - 1.0f; // octave up
            return dcBlock ((1.0f - mix_) * clipped + mix_ * rectified) * makeup_;
        }

        case FxType::Fold:
            return dcBlock (std::sin (x * gain_ * (kPi * 0.5f) + bias_) - std::sin (bias_));

        case FxType::Crush:
        {
            const float q = std::round (x * levels_) / levels_;
            return x + mix_ * (q - x);
        }

        case FxType::Comb:
        {
            const float y = x + feedback_ * readDelay (delay_);
            buffer_[static_cast<size_t> (writePos_)] = clampf (y, -4.0f, 4.0f);
            writePos_ = (writePos_ + 1) % static_cast<int> (buffer_.size());
            return y * makeup_;
        }

        case FxType::Ring:
        {
            const float m = std::sin (kTwoPi * phase_);
            phase_ += inc_;
            if (phase_ >= 1.0f)
                phase_ -= 1.0f;
            return x + mix_ * (x * m - x);
        }

        case FxType::Echo:
        {
            const float d = readDelay (delay_);
            dampState_ += 0.35f * (d - dampState_); // darker repeats
            // Soft saturation in the loop (tape-like): high feedback blooms instead of exploding.
            buffer_[static_cast<size_t> (writePos_)] = std::tanh (x + dampState_ * feedback_);
            writePos_ = (writePos_ + 1) % static_cast<int> (buffer_.size());
            return x + 0.7f * d;
        }

        case FxType::XMod:
        {
            const float s = (sources != nullptr) ? sources[source_] : 0.0f;
            return x + mix_ * (x * s * 1.5f - x);
        }

        case FxType::Off:
        case FxType::Count:
            break;
    }
    return x;
}

} // namespace dvd
