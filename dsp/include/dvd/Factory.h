#pragma once

#include "dvd/Params.h"

namespace dvd
{
/** Built-in sound for the SAMPLE machine, so the SMPL kit plays before any file is loaded: one recording per voice
    slot, layered from our own machines and run through a saturated, slightly dark "tape". Made once, on first use. */
const SampleData& factorySample (int voice);
} // namespace dvd
