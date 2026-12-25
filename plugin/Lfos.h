#pragma once

// LFOS: modulation of single knobs, put on in the plugin with Cmd/Ctrl + drag. One parameter = one lane: a source,
// a depth and a speed. Sources follow the song position, so a loop sounds the same every time; ENV follows a pad.
// The message thread sets lanes, the audio thread reads them. No locks.

#include "Moves.h"

class Lfos
{
public:
    static constexpr int kLanes = 32;
    enum Source { Sine = 0, SampleHold, Smooth, EnvFirst }; // EnvFirst + pad
    static constexpr int kSources = EnvFirst + dvd::kNumVoices;
    static constexpr std::array<float, 8> kRates { 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f }; // length of a cycle in sixteenths

    // ---- message thread ----------------------------------------------------------------------------------------
    /** Puts an LFO on a parameter or changes it. depth -127..127, rate = index into kRates. False if all are taken. */
    bool set (int target, int source, float depth, int rate)
    {
        int l = find (target);
        const bool fresh = l < 0;
        if (fresh && (l = find (-1)) < 0)
            return false;
        auto& lane = lanes[static_cast<size_t> (l)];
        lane.source.store (std::max (0, std::min (kSources - 1, source)));
        lane.depth.store (std::fmax (-127.0f, std::fmin (127.0f, depth)));
        lane.rate.store (std::max (0, std::min (static_cast<int> (kRates.size()) - 1, rate)));
        if (fresh)
        {
            lane.target.store (target, std::memory_order_release);
            count.fetch_add (1);
        }
        return true;
    }
    /** Same rules as Moves::clear. */
    void clear (int voice, int slot, bool onlySyn = false)
    {
        for (auto& lane : lanes)
        {
            const int t = lane.target.load();
            if (t < 0 || t / Moves::kSlots != voice || (slot >= 0 && t % Moves::kSlots != slot) || (onlySyn && t % Moves::kSlots >= dvd::kNumSynParams))
                continue;
            lane.target.store (-1, std::memory_order_release);
            count.fetch_sub (1);
        }
    }
    void clearAll() { for (int v = 0; v < Moves::kGroups; ++v) clear (v, -1); }
    int size() const { return count.load (std::memory_order_acquire); }
    int find (int target) const
    {
        for (size_t l = 0; l < lanes.size(); ++l)
            if (lanes[l].target.load() == target)
                return static_cast<int> (l);
        return -1;
    }
    int target (int lane) const { return lanes[static_cast<size_t> (lane)].target.load(); }
    int source (int lane) const { return lanes[static_cast<size_t> (lane)].source.load(); }
    int rate (int lane) const { return lanes[static_cast<size_t> (lane)].rate.load(); }
    float depth (int lane) const { return lanes[static_cast<size_t> (lane)].depth.load(); }
    float offset (int lane) const { return lanes[static_cast<size_t> (lane)].now.load (std::memory_order_relaxed); }

    // ---- audio thread ------------------------------------------------------------------------------------------
    /** level (pad) returns the pad's loudness; apply (voice, slot, offset) gets the distance to add to the knob. */
    template <typename Level, typename Apply>
    void advance (double sixteenths, Level&& level, Apply&& apply)
    {
        if (size() <= 0)
            return;
        for (auto& lane : lanes)
        {
            const int t = lane.target.load (std::memory_order_acquire);
            if (t < 0)
                continue;
            const int src = lane.source.load (std::memory_order_relaxed);
            const float depth = lane.depth.load (std::memory_order_relaxed);
            // a hit that sits on the grid belongs to the new cycle, even if it arrives a sample early
            const double pos = (sixteenths + 0.01) / static_cast<double> (kRates[static_cast<size_t> (lane.rate.load (std::memory_order_relaxed))]);
            const auto n = static_cast<int64_t> (std::floor (pos));
            const auto f = static_cast<float> (pos - std::floor (pos));
            float x;
            if (src >= EnvFirst)
                x = std::fmin (1.0f, level (src - EnvFirst) * 1.4f) * depth;
            else if (src == Sine)
                x = std::sin (6.2831853f * f) * depth * 0.5f;
            else
            {
                const float a = noise (n, t);
                x = (src == SampleHold ? a : a + (noise (n + 1, t) - a) * f * f * (3.0f - 2.0f * f)) * depth * 0.5f;
            }
            lane.now.store (x, std::memory_order_relaxed);
            apply (t / Moves::kSlots, t % Moves::kSlots, x);
        }
    }

private:
    /** -1..1, always the same for the same cycle and parameter. */
    static float noise (int64_t n, int target)
    {
        auto h = static_cast<uint32_t> (n) * 0x9E3779B1u ^ static_cast<uint32_t> (target + 1) * 0x85EBCA77u;
        h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
        h = (h ^ (h >> 12)) * 0x297A2D39u;
        h ^= h >> 15;
        return static_cast<float> (h) / 2147483648.0f - 1.0f;
    }
    struct Lane
    {
        std::atomic<int> target { -1 }, source { SampleHold }, rate { 6 };
        std::atomic<float> depth { 0.0f }, now { 0.0f };
    };
    std::array<Lane, kLanes> lanes {};
    std::atomic<int> count { 0 };
};
