#include "dvd/Sequencer.h"

#include <algorithm>
#include <cmath>

namespace dvd
{
namespace
{
const std::array<const char*, kNumStyles> kStyleNames { "FOUR FLOOR", "BROKEN 2STEP", "ELECTRO", "JUNGLE", "HALFTIME", "DUB SPACE", "POLY 3:4:5", "TOM MACHINE",
                                                        "TRAP ROLLS", "BOOM BAP", "AFRO 6", "DEMBOW", "BREAKBEAT", "INDUSTRIAL", "GLITCH", "MINIMAL" };
// voices in the 12-voice layout
constexpr int KICK = 0, SUB = 1, SNARE = 2, CLAP = 3, TOM = 4, TABLA = 5, HAT = 6, OPEN = 7, RIDE = 8, CRASH = 9, BELL = 10, CHIP = 11;
constexpr uint8_t ACC = 127, HIT = 100, GHOST = 48;

float rnd (uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return static_cast<float> (h & 0xFFFFFF) / static_cast<float> (0x1000000);
}
} // namespace

const char* styleName (int index) { return kStyleNames[static_cast<size_t> (((index % kNumStyles) + kNumStyles) % kNumStyles)]; }

Pattern makeStyle (int index, uint32_t variation)
{
    index = ((index % kNumStyles) + kNumStyles) % kNumStyles;
    Pattern p;
    const auto k = static_cast<uint32_t> (index);
    auto chance = [&] (int v, int s, float pr) { return rnd (k * 131u + variation, static_cast<uint32_t> (v), static_cast<uint32_t> (s)) < pr; };
    auto put = [&p] (int v, int s, uint8_t vel) { if (s >= 0 && s < kMaxSteps) p.vel[static_cast<size_t> (v)][static_cast<size_t> (s)] = vel; };
    auto len = [&p] (int v, int n) { p.len[static_cast<size_t> (v)] = n; };
    for (auto& l : p.len) l = 64;

    for (int s = 0; s < 64; ++s)
    {
        const int st = s & 15, bar = s >> 4;
        const bool last = bar == 3;
        switch (index)
        {
            case 0: // FOUR FLOOR
                if (st % 4 == 0) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (CLAP, s, HIT);
                if (st % 4 == 2) put (OPEN, s, HIT); else if (st % 2 == 1 && chance (HAT, s, .5f)) put (HAT, s, GHOST);
                if (st == 7 && bar % 2 == 0) put (TABLA, s, GHOST);
                if (last && st >= 12) put (TOM, s, HIT);
                if (s == 0) put (CRASH, s, HIT);
                if (chance (BELL, s, .08f)) put (BELL, s, GHOST);
                break;
            case 1: // BROKEN 2STEP
                if (st == 0 || st == 10 || (bar % 2 == 1 && st == 7)) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (SNARE, s, HIT);
                if ((st == 3 || st == 9) && chance (SNARE, s, .5f)) put (SNARE, s, GHOST);
                if (st % 2 == 0) put (HAT, s, chance (HAT, s, .3f) ? GHOST : HIT);
                if (st == 14 && bar % 2 == 1) put (OPEN, s, HIT);
                if (chance (CHIP, s, .06f)) put (CHIP, s, GHOST);
                break;
            case 2: // ELECTRO
                if (st == 0 || st == 6 || st == 10) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (SNARE, s, HIT);
                if (st == 12) put (CLAP, s, HIT);
                put (HAT, s, st % 2 == 0 ? HIT : GHOST);
                if (last && st == 15) put (OPEN, s, HIT);
                if (st == 2 || st == 5 || st == 11) put (BELL, s, HIT);
                if (last && st >= 13) put (TOM, s, HIT);
                if (s == 63) put (CHIP, s, HIT);
                break;
            case 3: // JUNGLE
                if (st == 0 || st == 10 || (bar == 1 && st == 6)) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (SNARE, s, ACC);
                if ((st == 7 || st == 9 || st == 14) && chance (SNARE, s, .45f)) put (SNARE, s, GHOST);
                if (st % 2 == 0) put (HAT, s, HIT);
                if (st % 4 == 2) put (RIDE, s, GHOST);
                if (st == 10 && bar % 2 == 1) put (OPEN, s, HIT);
                if (s == 0 || s == 32) put (CRASH, s, HIT);
                if (chance (SUB, s, .05f)) put (SUB, s, HIT);
                break;
            case 4: // HALFTIME
                if (st == 0 || st == 11) put (KICK, s, ACC);
                if (st == 8) put (SNARE, s, ACC);
                if (st % 2 == 0) put (HAT, s, HIT);
                if (st == 10) put (OPEN, s, HIT);
                if (st == 0) put (SUB, s, HIT);
                if (chance (TABLA, s, .1f)) put (TABLA, s, GHOST);
                if (s == 0) put (CRASH, s, HIT);
                break;
            case 5: // DUB SPACE
                if (st == 0 || (bar == 2 && st == 10)) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (TABLA, s, HIT);
                if ((st == 6 || st == 14) && chance (OPEN, s, .6f)) put (OPEN, s, HIT);
                if (s == 48) put (CRASH, s, HIT);
                if (s == 30) put (CHIP, s, HIT);
                if (st == 8) put (CLAP, s, bar % 2 ? HIT : GHOST);
                break;
            case 6: // POLY 3:4:5 - short loops drifting against each other
                if (s < 3 && s == 0) put (KICK, s, ACC);
                if (s == 2) put (SNARE, s, HIT);
                if (s == 0 || s == 2) put (HAT, s, s ? GHOST : HIT);
                if (s == 3) put (CLAP, s, HIT);
                if (s == 4 || s == 7) put (TABLA, s, HIT);
                if (s == 0) put (BELL, s, HIT);
                if (s == 0) put (SUB, s, HIT);
                break;
            case 7: // TOM MACHINE
                if (st == 0 || st == 8) put (KICK, s, ACC);
                if (st == 12) put (SNARE, s, HIT);
                if (chance (HAT, s, .6f)) put (HAT, s, HIT);
                if (bar > 0 && s % 6 == 0) put (TOM, s, ACC);
                if (bar > 0 && s % 6 == 2) put (TABLA, s, HIT);
                if (bar > 0 && s % 6 == 4) put (TOM, s, GHOST);
                if (chance (BELL, s, .25f)) put (BELL, s, GHOST);
                if (st == 15 && last) put (CHIP, s, HIT);
                break;
            case 8: // TRAP ROLLS
                if (st == 0 || st == 7 || (bar % 2 == 1 && st == 10)) put (SUB, s, ACC);
                if (st == 8) put (CLAP, s, ACC);
                if (st % 2 == 0 || (st >= 12 && bar % 2 == 1)) put (HAT, s, st % 4 == 0 ? HIT : GHOST);
                if (st == 14 && last) put (OPEN, s, HIT);
                if (chance (SNARE, s, .05f)) put (SNARE, s, GHOST);
                break;
            case 9: // BOOM BAP
                if (st == 0 || st == 9 || (st == 11 && bar % 2 == 1)) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (SNARE, s, ACC);
                if (st % 2 == 0) put (HAT, s, st % 4 == 0 ? HIT : GHOST);
                if (st == 15 && chance (SNARE, s, .5f)) put (SNARE, s, GHOST);
                if (st == 6 && bar == 3) put (OPEN, s, HIT);
                break;
            case 10: // AFRO 6 - a 12-step bell against 16
                if (st == 0 || st == 10) put (KICK, s, HIT);
                if (s % 12 == 0 || s % 12 == 2 || s % 12 == 4 || s % 12 == 5 || s % 12 == 7 || s % 12 == 9 || s % 12 == 11) { if (s < 12) put (BELL, s, s % 12 == 0 ? ACC : HIT); }
                if (s < 12 && (s == 3 || s == 9)) put (TABLA, s, HIT);
                if (s < 12 && s == 6) put (TOM, s, HIT);
                if (st % 4 == 2) put (HAT, s, GHOST);
                if (st == 12 && bar % 2) put (CLAP, s, HIT);
                break;
            case 11: // DEMBOW
                if (st % 4 == 0) put (KICK, s, ACC);
                if (st == 3 || st == 6 || st == 11 || st == 14) put (SNARE, s, HIT);
                if (st % 2 == 0) put (HAT, s, GHOST);
                if (st == 6 && bar == 3) put (CLAP, s, HIT);
                if (s == 0) put (CRASH, s, HIT);
                break;
            case 12: // BREAKBEAT
                if (st == 0 || st == 2 || st == 10) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (SNARE, s, ACC);
                if (st == 7 || st == 9 || (st == 15 && bar % 2)) put (SNARE, s, GHOST);
                if (st % 2 == 0) put (RIDE, s, HIT);
                if (st == 14 && last) put (OPEN, s, HIT);
                if (s == 0) put (CRASH, s, HIT);
                break;
            case 13: // INDUSTRIAL
                if (st % 4 == 0 || (st % 4 == 3 && chance (KICK, s, .4f))) put (KICK, s, ACC);
                if (st == 4 || st == 12) put (CLAP, s, ACC);
                put (CHIP, s, st % 4 == 2 ? HIT : 0);
                if (st % 2 == 1) put (BELL, s, GHOST);
                if (chance (TOM, s, .1f)) put (TOM, s, HIT);
                if (s == 0 || s == 32) put (CRASH, s, ACC);
                break;
            case 14: // GLITCH - odd lengths, scattered hits
                if (s == 0 || s == 5 || s == 9) put (KICK, s, ACC);
                if (s == 4 || (s == 11 && chance (SNARE, s, .7f))) put (SNARE, s, HIT);
                if (s < 7 && chance (HAT, s, .7f)) put (HAT, s, chance (HAT, s + 99, .5f) ? HIT : GHOST);
                if (s == 2 || s == 3) put (CHIP, s, HIT);
                if (s == 6) put (CLAP, s, HIT);
                if (s < 13 && chance (TABLA, s, .25f)) put (TABLA, s, GHOST);
                break;
            case 15: // MINIMAL
                if (st % 4 == 0) put (KICK, s, HIT);
                if (st == 8 && bar % 2) put (CLAP, s, GHOST);
                if (st % 4 == 2) put (HAT, s, GHOST);
                if (s % 7 == 3 && s < 7) put (TABLA, s, HIT);
                if (s % 5 == 1 && s < 5) put (CHIP, s, GHOST);
                break;
            default: break;
        }
    }
    // lengths: most styles run over 4 bars; the polymetric ones loop short
    if (index == 6) { len (KICK, 3); len (SNARE, 5); len (HAT, 4); len (CLAP, 7); len (TABLA, 9); len (BELL, 11); len (SUB, 6); }
    if (index == 10) { len (BELL, 12); len (TABLA, 12); len (TOM, 12); }
    if (index == 14) { len (KICK, 13); len (SNARE, 15); len (HAT, 7); len (CHIP, 5); len (CLAP, 9); len (TABLA, 13); }
    if (index == 15) { len (TABLA, 7); len (CHIP, 5); }
    p.swing = (index == 9 || index == 1 || index == 3) ? 0.35f : (index == 5 || index == 10) ? 0.2f : 0.0f;

    // MORPH moves: two or three of the four bars move, the others stay still
    static constexpr std::array<std::array<bool, 4>, 8> kMoveBars { { { true, false, true, false }, { false, true, false, true }, { true, true, false, false }, { false, false, true, true },
                                                                    { true, false, false, true }, { false, true, true, false }, { true, false, true, true }, { false, false, false, true } } };
    const auto& mb = kMoveBars[static_cast<size_t> ((k + variation) % 8)];
    for (int b = 0; b < 4; ++b)
    {
        p.morphOn[static_cast<size_t> (b)] = mb[static_cast<size_t> (b)];
        if (! mb[static_cast<size_t> (b)])
            continue;
        const float ax = 0.5f + 0.4f * rnd (k, variation, static_cast<uint32_t> (b) * 2u), ay = 0.4f + 0.4f * rnd (k, variation, static_cast<uint32_t> (b) * 2u + 1u);
        const float fx = 1.0f + 2.0f * rnd (k + 7u, variation, static_cast<uint32_t> (b)), ph = 6.2831853f * rnd (k + 3u, variation, static_cast<uint32_t> (b));
        for (int i = 0; i < 16; ++i)
        {
            const float t = static_cast<float> (i) / 16.0f, in = std::min (1.0f, static_cast<float> (i) / 3.0f), out = std::min (1.0f, static_cast<float> (15 - i) / 3.0f); // ease in and back to the centre
            auto& m = p.morph[static_cast<size_t> (b)][static_cast<size_t> (i)];
            m[0] = ax * std::sin (6.2831853f * fx * t * 0.5f + ph) * in * out;
            m[1] = ay * std::cos (6.2831853f * t * 0.5f + ph * 0.7f) * in * out;
        }
    }
    return p;
}

} // namespace dvd
