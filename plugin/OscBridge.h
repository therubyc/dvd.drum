#pragma once

#include "dvd/Params.h"

#include <juce_events/juce_events.h>
#include <juce_osc/juce_osc.h>

#include <array>
#include <atomic>

/** Sends voice triggers and levels to TouchDesigner (or anything else) over OSC.

    The audio thread only writes into a lock-free FIFO and atomics; a 60 Hz timer on the
    message thread does the actual network sends.

    Messages (to 127.0.0.1:<port>):
      /dvd/trig    int voice (1-8), float velocity      on every trigger
      /dvd/levels  float x 8                             60 times per second
*/
class OscBridge : private juce::Timer
{
public:
    OscBridge();
    ~OscBridge() override;

    // Audio thread ------------------------------------------------------------
    void pushTrigger (int voice, float velocity) noexcept;
    void setLevel (int voice, float level) noexcept;

    // Any thread ---------------------------------------------------------------
    void setEnabled (bool shouldBeEnabled) noexcept { enabled.store (shouldBeEnabled); }
    void setPort (int newPort) noexcept { port.store (newPort); }

private:
    void timerCallback() override;

    struct TriggerEvent
    {
        int voice;
        float velocity;
    };

    static constexpr int kFifoSize = 512;
    juce::AbstractFifo fifo { kFifoSize };
    std::array<TriggerEvent, kFifoSize> events {};
    std::array<std::atomic<float>, dvd::kNumVoices> levels {};

    std::atomic<bool> enabled { false };
    std::atomic<int> port { 7000 };

    juce::OSCSender sender;
    int connectedPort = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscBridge)
};
