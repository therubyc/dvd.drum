#pragma once

#include "dvd/Common.h"
#include "dvd/Params.h"

#include <vector>

namespace dvd
{
/** One effect slot in a voice chain. Each type uses two parameters, A and B (0..127):

    DRIVE  A drive (up to +42 dB into two clipping stages)   B tone (127 = open)
    FUZZ   A gain                                             B rectify (octave-up grit)
    FOLD   A fold amount                                      B symmetry
    CRUSH  A bit reduction (16 -> 1 bit)                      B mix
    COMB   A pitch of the resonance                           B feedback (64 = 0, <64 negative, >64 positive)
    RING   A ring-mod frequency                               B mix
    ECHO   A time (1-250 ms)                                  B feedback
    XMOD   A source voice (1-8 in steps of 16)                B depth: ring-mod with that voice's machine
*/
class FxSlot
{
public:
    void prepare (double sampleRate);
    void set (FxType type, float a, float b);
    void trigger();

    /** `sources` holds the current machine sample of every voice (for XMOD); may be null. */
    float process (float x, const float* sources);

    bool isOn() const { return type_ != FxType::Off; }

private:
    float dcBlock (float x)
    {
        const float y = x - dcX_ + 0.995f * dcY_;
        dcX_ = x;
        dcY_ = y;
        return y;
    }

    float readDelay (float delaySamples) const;

    double sampleRate_ = 48000.0;
    FxType type_ = FxType::Off;
    float a_ = 64.0f, b_ = 64.0f;

    // derived
    float gain_ = 1.0f, bias_ = 0.0f, mix_ = 0.0f, makeup_ = 1.0f;
    float toneCoef_ = 1.0f, toneState_ = 0.0f;
    bool toneOpen_ = true;
    float levels_ = 32768.0f;
    float delay_ = 1.0f, feedback_ = 0.0f, dampState_ = 0.0f;
    float phase_ = 0.0f, inc_ = 0.0f;
    int source_ = 0;

    float dcX_ = 0.0f, dcY_ = 0.0f;
    std::vector<float> buffer_;
    int writePos_ = 0;
};

} // namespace dvd
