#pragma once

// MOVES: knob movements, recorded in the plugin and played as loops of 1, 2 or 4 bars.
// A move is stored as the distance from the knob, so the knob still shifts the whole movement. One parameter = one lane.
// The message thread starts, feeds and stops a recording; the audio thread writes and plays. No locks.

#include "dvd/Params.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

class Moves
{
public:
    static constexpr int kLanes = 48;
    static constexpr int kPerStep = 8;             // cells per sixteenth
    static constexpr int kCells = 4 * 16 * kPerStep;
    static constexpr int kSlots = dvd::kNumSynParams + dvd::kNumChainParams; // per voice
    static constexpr int kGroups = dvd::kNumVoices + 1; // the voices, then the knobs of the whole kit (MASTER, TWIST ...)

    // ---- message thread ----------------------------------------------------------------------------------------
    /** Starts to record a parameter (or continues, over what is there). False if all lanes are taken. */
    bool record (int voice, int slot, float value, int bars)
    {
        const int target = voice * kSlots + slot;
        if (recLane.load() >= 0 && lanes[static_cast<size_t> (recLane.load())].target.load() != target)
            stop();
        int l = find (target);
        if (l < 0)
        {
            l = find (-1);
            if (l < 0)
                return false;
            auto& lane = lanes[static_cast<size_t> (l)];
            for (auto& c : lane.cells)
                c.store (0, std::memory_order_relaxed);
            lane.bars.store (bars == 4 ? 4 : bars == 2 ? 2 : 1);
            lane.target.store (target, std::memory_order_release);
            count.fetch_add (1);
        }
        recValue.store (value);
        if (recLane.load() != l)
        {
            recFresh.store (true);
            recLane.store (l, std::memory_order_release);
        }
        version.fetch_add (1);
        return true;
    }
    void stop() { recLane.store (-1, std::memory_order_release); version.fetch_add (1); }
    /** Forgets the move of one parameter; slot -1 = all of the voice, firstChain = only its machine knobs. */
    void clear (int voice, int slot, bool onlySyn = false)
    {
        for (size_t l = 0; l < lanes.size(); ++l)
        {
            const int t = lanes[l].target.load();
            if (t < 0 || t / kSlots != voice || (slot >= 0 && t % kSlots != slot) || (onlySyn && t % kSlots >= dvd::kNumSynParams))
                continue;
            if (recLane.load() == static_cast<int> (l))
                stop();
            lanes[l].target.store (-1, std::memory_order_release);
            count.fetch_sub (1);
            version.fetch_add (1);
        }
    }
    void clearAll() { for (int v = 0; v < kGroups; ++v) clear (v, -1); }
    int size() const { return count.load(); }
    uint32_t changes() const { return version.load(); }
    int target (int lane) const { return lanes[static_cast<size_t> (lane)].target.load(); }
    int bars (int lane) const { return lanes[static_cast<size_t> (lane)].bars.load(); }
    int cell (int lane, int i) const { return lanes[static_cast<size_t> (lane)].cells[static_cast<size_t> (i)].load (std::memory_order_relaxed); }
    bool recording (int lane) const { return recLane.load() == lane; }
    /** Puts a saved lane back. */
    void restore (int lane, int targetIn, int barsIn, const std::array<int16_t, kCells>& data)
    {
        if (lane < 0 || lane >= kLanes || targetIn < 0 || targetIn >= kGroups * kSlots)
            return;
        auto& l = lanes[static_cast<size_t> (lane)];
        for (size_t i = 0; i < l.cells.size(); ++i)
            l.cells[i].store (data[i], std::memory_order_relaxed);
        l.bars.store (barsIn == 4 ? 4 : barsIn == 2 ? 2 : 1);
        if (l.target.exchange (targetIn) < 0)
            count.fetch_add (1);
        version.fetch_add (1);
    }
    /** The lane of a parameter, -1 = none; find (-1) = a free one. */
    int find (int target) const
    {
        for (size_t l = 0; l < lanes.size(); ++l)
            if (lanes[l].target.load() == target)
                return static_cast<int> (l);
        return -1;
    }
    float offset (int lane) const { return now[static_cast<size_t> (lane)].load (std::memory_order_relaxed); }

    // ---- audio thread ------------------------------------------------------------------------------------------
    /** Moves every lane to a song position (in sixteenths) and writes the one that records.
        base (voice, slot) returns the knob; apply (voice, slot, offset) gets the distance to add. */
    template <typename Base, typename Apply>
    void advance (double sixteenths, Base&& base, Apply&& apply)
    {
        if (count.load (std::memory_order_acquire) <= 0)
            return;
        const int rec = recLane.load (std::memory_order_acquire);
        for (size_t l = 0; l < lanes.size(); ++l)
        {
            auto& lane = lanes[l];
            const int t = lane.target.load (std::memory_order_acquire);
            if (t < 0)
                continue;
            const int n = lane.bars.load (std::memory_order_relaxed) * 16 * kPerStep;
            double pos = std::fmod (sixteenths * kPerStep, static_cast<double> (n));
            if (pos < 0.0)
                pos += n;
            const int i = static_cast<int> (pos) % n;
            float off;
            if (static_cast<int> (l) == rec)
            {
                off = recValue.load (std::memory_order_relaxed) - base (t / kSlots, t % kSlots);
                const auto q = static_cast<int16_t> (std::lround (std::fmax (-127.0f, std::fmin (127.0f, off)) * 100.0f));
                if (recFresh.exchange (false))
                    lastCell = i;
                // everything between the last call and now; a jump of the song (more than a beat) writes only its target
                if ((i - lastCell + n) % n > 4 * kPerStep)
                    lastCell = i;
                for (int c = lastCell;; c = (c + 1) % n)
                {
                    lane.cells[static_cast<size_t> (c)].store (q, std::memory_order_relaxed);
                    if (c == i)
                        break;
                }
                lastCell = i;
            }
            else
            {
                const float a = lane.cells[static_cast<size_t> (i)].load (std::memory_order_relaxed), b = lane.cells[static_cast<size_t> ((i + 1) % n)].load (std::memory_order_relaxed);
                off = (a + (b - a) * static_cast<float> (pos - std::floor (pos))) * 0.01f;
            }
            now[l].store (off, std::memory_order_relaxed);
            apply (t / kSlots, t % kSlots, off);
        }
    }

private:
    struct Lane
    {
        std::atomic<int> target { -1 }, bars { 1 };
        std::array<std::atomic<int16_t>, kCells> cells {};
    };
    std::array<Lane, kLanes> lanes {};
    std::array<std::atomic<float>, kLanes> now {};
    std::atomic<int> count { 0 }, recLane { -1 };
    std::atomic<float> recValue { 0.0f };
    std::atomic<bool> recFresh { false };
    std::atomic<uint32_t> version { 0 };
    int lastCell = 0;
};
