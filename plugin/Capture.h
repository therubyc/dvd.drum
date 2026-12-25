#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

/** Keeps the last bars of every voice, so they can be dragged into the host as audio.

    The audio thread writes, the message thread copies out what lies far enough behind the write position. */
template <int NumVoices>
class Capture
{
public:
    static constexpr int kMaxBars = 4;
    static constexpr double kSeconds = 12.0, kSlack = 1.0; // four bars down to 80 bpm

    void prepare (double sampleRate)
    {
        const auto frames = static_cast<size_t> (sampleRate * (kSeconds + kSlack));
        slack = static_cast<int64_t> (sampleRate * kSlack);
        ring.assign (static_cast<size_t> (NumVoices * 2), std::vector<float> (frames, 0.0f));
        size = static_cast<int64_t> (frames);
        written.store (0);
        const juce::SpinLock::ScopedLockType sl (lock);
        numLines = 0;
    }

    /** Audio thread: one block of every voice, channels = L1 R1 L2 R2 ... */
    void write (const float* const* channels, int numSamples)
    {
        if (size == 0)
            return;
        const int64_t at = written.load (std::memory_order_relaxed);
        for (int done = 0; done < numSamples;)
        {
            const auto pos = static_cast<size_t> ((at + done) % size);
            const int n = static_cast<int> (std::min<int64_t> (numSamples - done, size - static_cast<int64_t> (pos)));
            for (size_t c = 0; c < ring.size(); ++c)
                std::copy_n (channels[c] + done, n, ring[c].data() + pos);
            done += n;
        }
        written.store (at + numSamples, std::memory_order_release);
    }

    /** Audio thread, before write(): bar lines of the song inside this block.
        quarter = position of the block's first sample, barLine = any bar line before or after it, both in quarter notes. */
    void barLines (double quarter, double barLine, double quartersPerBar, double samplesPerQuarter, int numSamples)
    {
        const double perBar = quartersPerBar * samplesPerQuarter;
        if (perBar < 64.0)
            return;
        const double x = (quarter - barLine) / quartersPerBar;
        for (double k = std::ceil (x - 0.5 / perBar);; k += 1.0)
        {
            const auto offset = std::max<int64_t> (0, std::llround ((k - x) * perBar));
            if (offset >= numSamples)
                break;
            const juce::SpinLock::ScopedLockType sl (lock);
            if (numLines == static_cast<int> (lines.size()))
            {
                std::rotate (lines.begin(), lines.begin() + 1, lines.end());
                --numLines;
            }
            lines[static_cast<size_t> (numLines++)] = { written.load (std::memory_order_relaxed) + offset, perBar };
        }
    }

    /** How many whole bars (0..kMaxBars) were played in one go up to the last bar line. Any thread. */
    int barsReady() const
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return countReady();
    }

    /** Copies the last `bars` whole bars of a voice; empty when there are not enough. Message thread. */
    juce::AudioBuffer<float> read (int voice, int bars) const
    {
        int64_t from = 0, to = 0;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            if (bars < 1 || bars > countReady())
                return {};
            to = lines[static_cast<size_t> (numLines - 1)].frame;
            from = lines[static_cast<size_t> (numLines - 1 - bars)].frame;
        }
        juce::AudioBuffer<float> out (2, static_cast<int> (to - from));
        for (int c = 0; c < 2; ++c)
        {
            const auto& src = ring[static_cast<size_t> (voice * 2 + c)];
            for (int64_t i = from; i < to; ++i)
                out.setSample (c, static_cast<int> (i - from), src[static_cast<size_t> (i % size)]);
        }
        return written.load (std::memory_order_acquire) - from < size ? out : juce::AudioBuffer<float>(); // overwritten while copying
    }

private:
    struct Line { int64_t frame; double samplesPerBar; };

    int countReady() const
    {
        const int64_t now = written.load (std::memory_order_acquire);
        int n = 0;
        for (int i = numLines - 1; i > 0 && n < kMaxBars; --i, ++n)
        {
            const auto& a = lines[static_cast<size_t> (i - 1)];
            // a stop or a jump in between: the distance is not one bar
            if (std::abs (static_cast<double> (lines[static_cast<size_t> (i)].frame - a.frame) - a.samplesPerBar) > a.samplesPerBar * 0.02
                || now - a.frame > size - slack)
                break;
        }
        return n;
    }

    std::vector<std::vector<float>> ring;
    std::array<Line, 8> lines {};
    int numLines = 0;
    int64_t size = 0, slack = 0;
    std::atomic<int64_t> written { 0 };
    mutable juce::SpinLock lock;
};
