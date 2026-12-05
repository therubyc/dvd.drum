#pragma once
#include <array>
#include <cstdint>

#include "dvd/Params.h"

namespace dvd
{

/** The step sequencer pattern: up to 64 steps per voice (four pages of 16), each voice with its own length,
    so odd lengths drift against each other. Velocity 0 = no hit. */
constexpr int kMaxSteps = 64;
constexpr int kNumStyles = 16;

struct Pattern
{
    std::array<std::array<uint8_t, kMaxSteps>, kNumVoices> vel {};
    std::array<int, kNumVoices> len {};
    float swing = 0.0f; // 0 = straight, 1 = the off-beat sixteenths sit half a step late
    /** MORPH moves over 4 bars: x / y per sixteenth (-1..1). Bars that are off stay still (joystick in the centre). */
    std::array<bool, 4> morphOn {};
    std::array<std::array<std::array<float, 2>, 16>, 4> morph {};
    Pattern() { len.fill (16); }
};

const char* styleName (int index);
/** A pattern in one of the styles. variation 0 is the factory version; other values roll new details
    (ghost notes, fills, which bars move) on the same skeleton. */
Pattern makeStyle (int index, uint32_t variation = 0);

/** The step of a voice at an absolute sixteenth (counted from song start). */
inline int stepAt (const Pattern& p, int voice, int64_t sixteenth)
{
    const int n = p.len[static_cast<size_t> (voice)] < 1 ? 1 : p.len[static_cast<size_t> (voice)];
    return static_cast<int> (((sixteenth % n) + n) % n);
}

} // namespace dvd
