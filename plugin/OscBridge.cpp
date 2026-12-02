#include "OscBridge.h"

OscBridge::OscBridge()
{
    for (auto& l : levels)
        l.store (0.0f);
    startTimerHz (60);
}

OscBridge::~OscBridge()
{
    stopTimer();
    sender.disconnect();
}

void OscBridge::pushTrigger (int voice, float velocity) noexcept
{
    const auto scope = fifo.write (1);
    if (scope.blockSize1 > 0)
        events[static_cast<size_t> (scope.startIndex1)] = { voice, velocity };
    else if (scope.blockSize2 > 0)
        events[static_cast<size_t> (scope.startIndex2)] = { voice, velocity };
    // If the FIFO is full the event is dropped: visuals must never block audio.
}

void OscBridge::setLevel (int voice, float level) noexcept
{
    if (voice >= 0 && voice < dvd::kNumVoices)
        levels[static_cast<size_t> (voice)].store (level, std::memory_order_relaxed);
}

void OscBridge::timerCallback()
{
    // Drain the FIFO even when disabled, so old triggers do not burst out when enabling.
    std::array<TriggerEvent, kFifoSize> pending;
    int numPending = 0;
    {
        const auto scope = fifo.read (fifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i)
            pending[static_cast<size_t> (numPending++)] = events[static_cast<size_t> (scope.startIndex1 + i)];
        for (int i = 0; i < scope.blockSize2; ++i)
            pending[static_cast<size_t> (numPending++)] = events[static_cast<size_t> (scope.startIndex2 + i)];
    }

    if (! enabled.load())
    {
        if (connectedPort != -1)
        {
            sender.disconnect();
            connectedPort = -1;
        }
        return;
    }

    const int wantedPort = port.load();
    if (connectedPort != wantedPort)
    {
        sender.disconnect();
        connectedPort = sender.connect ("127.0.0.1", wantedPort) ? wantedPort : -1;
        if (connectedPort == -1)
            return;
    }

    for (int i = 0; i < numPending; ++i)
        sender.send ("/dvd/trig", pending[static_cast<size_t> (i)].voice + 1, pending[static_cast<size_t> (i)].velocity);

    juce::OSCMessage message ("/dvd/levels");
    for (const auto& l : levels)
        message.addFloat32 (l.load (std::memory_order_relaxed));
    sender.send (message);
}
