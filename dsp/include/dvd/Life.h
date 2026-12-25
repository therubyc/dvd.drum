#pragma once

#include "dvd/Params.h"

#include <array>
#include <cstdint>

namespace dvd
{
/** What makes one hit differ from the next one. */
struct HitShape
{
    float gain = 1.0f;
    float semitones = 0.0f;
    float decay = 1.0f; // factor on the decay time
    float tilt = 0.0f;  // -0.6 darker .. +0.6 brighter
};

/** Two independent kinds of variation, both taken from dvd.sampler:

    LIFE  the player: an accent pattern over two bars, a slow drift from bar to bar, small differences in tone,
          pitch and decay.
    DNA   the machine: component tolerance of each voice, a slowly wandering circuit, and a memory of what was
          just played (dense hits get quieter, shorter and duller).

    With the host running both depend on the song position only (plus the hits just before), so a bounce
    sounds like the playback. */
class Life
{
public:
    void prepare (double sampleRate);
    void reset();
    void set (float life, float dna) { life_ = life; dna_ = dna; }

    /** @param sixteenth  song position in sixteenths (4/4)
        @param synced     false while no transport runs: no accents, every hit counts as a new place
        @param clock      running sample clock, for the time since the voice's previous hit */
    HitShape hit (int voice, float velocity, double sixteenth, bool synced, int64_t clock);

private:
    struct Memory
    {
        int64_t last = -1;
        double charge = 0.0;
    };

    double sampleRate_ = 48000.0;
    float life_ = 0.0f, dna_ = 0.0f;
    std::array<Memory, kNumVoices> memory_ {};
    int64_t count_ = 0;
};
} // namespace dvd
