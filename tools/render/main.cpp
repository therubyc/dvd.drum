// dvd-render: renders dvd.drum voices to a WAV file without a DAW.
// Run with --help for usage.

#include "WavFile.h"
#include "dvd/Engine.h"
#include "dvd/Factory.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
struct Hit
{
    double time;
    int voice; // 0-based
    float velocity;
};

void printUsage()
{
    std::cout <<
R"(dvd-render - render dvd.drum voices to WAV

Usage: dvd-render --out FILE [options]

  --out FILE            output WAV (required)
  --sr HZ               sample rate (default 48000)
  --seconds S           length (default 1.5)
  --bits 16|24|32       PCM 16/24 bit or 32 bit float (default 24)
  --voice N             select voice 1-16 for the following --set/--preset (default 1)
  --set KEY=VALUE       set a parameter of the selected voice; KEY is
                        machine (e.g. pulse-bd), a chain param (srr, dist, ...),
                        syn1..syn8, or a synth param name of the machine (ptch, ramp, ...)
  --preset FILE         KEY=VALUE lines; "voice=N" switches voice, '#' starts a comment
  --hit T[:V[:VEL]]     trigger voice V (1-16, default 1) at T seconds, velocity 0-1 (default 1)
  --pattern V:STEPS     step pattern for voice V, e.g. 1:x...x...x...x... ('x' = 1.0,
                        'o' = 0.5, anything else = rest), repeated over the whole length
  --bpm BPM             tempo for --pattern, 16th-note steps (default 120)
  --kit NAME|N          load a family kit first (ANLG, FM, PHYS, BIT, SMPL, DISC, MOD, VOLT)
  --sample V:FILE       load a WAV file into voice V (SAMPLE machine; without it a built-in sound plays)
  --life PERCENT        LIFE: accents, drift and small differences from hit to hit (default 0)
  --dna PERCENT         DNA: tolerance and fatigue of the machine (default 0)
  --list                list machines and their parameters
  --help

Without --hit or --pattern, voice 1 is triggered once at 0 s.
)";
}

void listMachines()
{
    for (int m = 0; m < dvd::kNumMachines; ++m)
    {
        const auto& info = dvd::machineInfo (static_cast<dvd::MachineType> (m));
        std::cout << info.id << "  (" << info.name << ")";
        if (dvd::numVariants (static_cast<dvd::MachineType> (m)) > 1)
        {
            std::cout << "  types:";
            for (int v = 0; v < dvd::numVariants (static_cast<dvd::MachineType> (m)); ++v)
                std::cout << " " << dvd::variantName (static_cast<dvd::MachineType> (m), v);
        }
        std::cout << "\n   ";
        for (int i = 0; i < dvd::kNumSynParams; ++i)
            if (*info.paramNames[static_cast<size_t> (i)] != '\0')
                std::cout << " syn" << (i + 1) << "=" << info.paramNames[static_cast<size_t> (i)]
                          << "[" << info.defaults[static_cast<size_t> (i)] << "]";
        std::cout << "\n";
    }
    std::cout << "chain:";
    for (int c = 0; c < dvd::kNumChainParams; ++c)
    {
        const auto& info = dvd::chainParamInfo (static_cast<dvd::ChainParam> (c));
        std::cout << " " << info.id << "[" << info.defaultValue << "]";
    }
    std::cout << "\nfx types (fx1t/fx2t):";
    for (int f = 0; f < dvd::kNumFxTypes; ++f)
        std::cout << " " << dvd::fxTypeName (static_cast<dvd::FxType> (f));
    std::cout << "\n";
}

bool applySetting (std::array<dvd::VoiceParams, dvd::kNumVoices>& kit, int& voice, const std::string& kv)
{
    const auto eq = kv.find ('=');
    if (eq == std::string::npos)
    {
        std::cerr << "expected KEY=VALUE, got '" << kv << "'\n";
        return false;
    }
    const std::string key = kv.substr (0, eq);
    const std::string value = kv.substr (eq + 1);

    if (key == "voice")
    {
        voice = std::atoi (value.c_str()) - 1;
        if (voice < 0 || voice >= dvd::kNumVoices)
        {
            std::cerr << "voice must be 1-" << dvd::kNumVoices << "\n";
            return false;
        }
        return true;
    }

    auto& params = kit[static_cast<size_t> (voice)];
    if (key == "type" || key == "variant")
    {
        int var = 0;
        if (! dvd::variantFromName (params.machine, value, var))
            var = std::atoi (value.c_str());
        params.variant = std::clamp (var, 0, dvd::numVariants (params.machine) - 1);
        return true;
    }

    if (key == "machine")
    {
        dvd::MachineType type;
        if (! dvd::machineFromId (value, type))
        {
            std::cerr << "unknown machine '" << value << "' (see --list)\n";
            return false;
        }
        params.setMachine (type);
        return true;
    }

    if (key == "fx1t" || key == "fx2t")
    {
        dvd::FxType fx;
        if (dvd::fxTypeFromName (value, fx))
        {
            dvd::setParamByName (params, key, dvd::fxTypeToValue (fx));
            return true;
        }
    }

    if (! dvd::setParamByName (params, key, std::strtof (value.c_str(), nullptr)))
    {
        std::cerr << "unknown parameter '" << key << "' for machine "
                  << dvd::machineInfo (params.machine).id << " (see --list)\n";
        return false;
    }
    return true;
}

bool loadPreset (std::array<dvd::VoiceParams, dvd::kNumVoices>& kit, int& voice, const std::string& path)
{
    std::ifstream in (path);
    if (! in)
    {
        std::cerr << "cannot open preset " << path << "\n";
        return false;
    }
    std::string line;
    while (std::getline (in, line))
    {
        if (const auto hash = line.find ('#'); hash != std::string::npos)
            line.erase (hash);
        std::string trimmed;
        for (char c : line)
            if (! std::isspace (static_cast<unsigned char> (c)))
                trimmed += c;
        if (! trimmed.empty() && ! applySetting (kit, voice, trimmed))
            return false;
    }
    return true;
}
} // namespace

// Reads a 16/24 bit PCM or 32 bit float WAV and mixes it to mono.
bool readWav (const std::string& path, dvd::SampleData& out)
{
    std::ifstream in (path, std::ios::binary);
    if (! in)
        return false;
    std::vector<char> b ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    if (b.size() < 44 || std::string (b.data(), 4) != "RIFF")
        return false;
    auto u16 = [&b] (size_t o) { return static_cast<uint32_t> (static_cast<uint8_t> (b[o])) | (static_cast<uint32_t> (static_cast<uint8_t> (b[o + 1])) << 8); };
    auto u32 = [&] (size_t o) { return u16 (o) | (u16 (o + 2) << 16); };
    size_t pos = 12;
    int fmt = 1, ch = 1, bits = 16;
    while (pos + 8 <= b.size())
    {
        const std::string id (b.data() + pos, 4);
        const size_t len = u32 (pos + 4);
        if (id == "fmt ")
        {
            fmt = static_cast<int> (u16 (pos + 8));
            ch = static_cast<int> (u16 (pos + 10));
            out.rate = static_cast<double> (u32 (pos + 12));
            bits = static_cast<int> (u16 (pos + 22));
        }
        else if (id == "data")
        {
            const int bps = bits / 8;
            const size_t frames = std::min (len, b.size() - pos - 8) / static_cast<size_t> (bps * ch);
            out.data.assign (frames, 0.0f);
            for (size_t f = 0; f < frames; ++f)
                for (int c = 0; c < ch; ++c)
                {
                    const size_t o = pos + 8 + (f * static_cast<size_t> (ch) + static_cast<size_t> (c)) * static_cast<size_t> (bps);
                    float v = 0.0f;
                    if (fmt == 3 && bits == 32) { float x; std::memcpy (&x, b.data() + o, 4); v = x; }
                    else if (bits == 16) v = static_cast<float> (static_cast<int16_t> (u16 (o))) / 32768.0f;
                    else if (bits == 24) { int32_t x = static_cast<int32_t> (u16 (o) | (static_cast<uint32_t> (static_cast<uint8_t> (b[o + 2])) << 16)); if (x & 0x800000) x -= 0x1000000; v = static_cast<float> (x) / 8388608.0f; }
                    out.data[f] += v / static_cast<float> (ch);
                }
            return true;
        }
        pos += 8 + len + (len & 1);
    }
    return false;
}

int main (int argc, char** argv)
{
    std::vector<std::pair<int, std::unique_ptr<dvd::SampleData>>> samples;
    std::string outPath;
    int sampleRate = 48000, bits = 24, voice = 0;
    double seconds = 1.5, bpm = 120.0;
    float life = 0.0f, dna = 0.0f;
    auto kit = dvd::defaultKit();
    std::vector<Hit> hits;
    std::vector<std::pair<int, std::string>> patterns;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc)
            {
                std::cerr << arg << " needs a value\n";
                std::exit (2);
            }
            return argv[++i];
        };

        if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
        else if (arg == "--list") { listMachines(); return 0; }
        else if (arg == "--out") outPath = next();
        else if (arg == "--sr") sampleRate = std::atoi (next().c_str());
        else if (arg == "--seconds") seconds = std::atof (next().c_str());
        else if (arg == "--bits") bits = std::atoi (next().c_str());
        else if (arg == "--bpm") bpm = std::atof (next().c_str());
        else if (arg == "--life") life = std::strtof (next().c_str(), nullptr) / 100.0f;
        else if (arg == "--dna") dna = std::strtof (next().c_str(), nullptr) / 100.0f;
        else if (arg == "--kit")
        {
            const std::string k = next();
            int found = -1;
            for (int n = 0; n < dvd::kNumKits; ++n)
                if (k == dvd::makeKit (n).name || k == std::to_string (n))
                    found = n;
            if (found < 0)
            {
                std::cerr << "unknown kit " << k << "\n";
                return 2;
            }
            kit = dvd::makeKit (found).voices;
        }
        else if (arg == "--sample")
        {
            const std::string sv = next();
            const auto colon = sv.find (':');
            const int vi = std::atoi (sv.substr (0, colon).c_str()) - 1;
            auto data = std::make_unique<dvd::SampleData>();
            if (colon == std::string::npos || vi < 0 || vi >= dvd::kNumVoices || ! readWav (sv.substr (colon + 1), *data))
            {
                std::cerr << "could not load sample " << sv << "\n";
                return 2;
            }
            samples.emplace_back (vi, std::move (data));
        }
        else if (arg == "--voice")
        {
            if (! applySetting (kit, voice, "voice=" + next()))
                return 2;
        }
        else if (arg == "--set")
        {
            if (! applySetting (kit, voice, next()))
                return 2;
        }
        else if (arg == "--preset")
        {
            if (! loadPreset (kit, voice, next()))
                return 2;
        }
        else if (arg == "--hit")
        {
            std::stringstream ss (next());
            std::string t, v, vel;
            std::getline (ss, t, ':');
            std::getline (ss, v, ':');
            std::getline (ss, vel, ':');
            const int vi = v.empty() ? 0 : std::atoi (v.c_str()) - 1;
            if (vi < 0 || vi >= dvd::kNumVoices)
            {
                std::cerr << "--hit voice must be 1-" << dvd::kNumVoices << "\n";
                return 2;
            }
            hits.push_back ({ std::atof (t.c_str()), vi, vel.empty() ? 1.0f : std::strtof (vel.c_str(), nullptr) });
        }
        else if (arg == "--pattern")
        {
            const std::string p = next();
            const auto colon = p.find (':');
            const int vi = (colon == std::string::npos) ? 0 : std::atoi (p.substr (0, colon).c_str()) - 1;
            if (vi < 0 || vi >= dvd::kNumVoices)
            {
                std::cerr << "--pattern voice must be 1-" << dvd::kNumVoices << "\n";
                return 2;
            }
            patterns.emplace_back (vi, colon == std::string::npos ? p : p.substr (colon + 1));
        }
        else
        {
            std::cerr << "unknown option " << arg << "\n";
            printUsage();
            return 2;
        }
    }

    if (outPath.empty())
    {
        printUsage();
        return 2;
    }
    if (bits != 16 && bits != 24 && bits != 32)
    {
        std::cerr << "--bits must be 16, 24 or 32\n";
        return 2;
    }

    const double stepSeconds = 60.0 / bpm / 4.0;
    for (const auto& [vi, steps] : patterns)
    {
        if (steps.empty())
            continue;
        for (int s = 0; s * stepSeconds < seconds; ++s)
        {
            const char c = steps[static_cast<size_t> (s) % steps.size()];
            if (c == 'x' || c == 'X' || c == 'o')
                hits.push_back ({ s * stepSeconds, vi, c == 'o' ? 0.5f : 1.0f });
        }
    }
    if (hits.empty())
        hits.push_back ({ 0.0, 0, 1.0f });

    std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.time < b.time; });

    dvd::Engine engine;
    for (int v = 0; v < dvd::kNumVoices; ++v)
        engine.setVoiceParams (v, kit[static_cast<size_t> (v)]);
    engine.prepare (sampleRate);
    for (int v = 0; v < dvd::kNumVoices; ++v)
        engine.setSample (v, &dvd::factorySample (v));
    for (const auto& [vi, data] : samples)
        engine.setSample (vi, data.get());

    const int total = static_cast<int> (std::ceil (seconds * sampleRate));
    std::vector<float> left (static_cast<size_t> (total)), right (static_cast<size_t> (total));

    dvd::Life lifeVariation;
    lifeVariation.prepare (sampleRate);
    lifeVariation.set (life, dna);

    // Render in blocks, splitting at hit times like a DAW splits at MIDI events.
    constexpr int kBlock = 256;
    size_t nextHit = 0;
    int pos = 0;
    while (pos < total)
    {
        while (nextHit < hits.size() && static_cast<int> (std::lround (hits[nextHit].time * sampleRate)) <= pos)
        {
            const auto& h = hits[nextHit];
            engine.triggerVoice (h.voice, h.velocity, 0.0f, lifeVariation.hit (h.voice, h.velocity, h.time / stepSeconds, ! patterns.empty(), pos));
            ++nextHit;
        }
        int end = std::min (total, pos + kBlock);
        if (nextHit < hits.size())
            end = std::min (end, std::max (pos + 1, static_cast<int> (std::lround (hits[nextHit].time * sampleRate))));
        engine.render (left.data() + pos, right.data() + pos, end - pos);
        pos = end;
    }

    float peak = 0.0f;
    for (int i = 0; i < total; ++i)
        peak = std::max (peak, std::max (std::abs (left[static_cast<size_t> (i)]), std::abs (right[static_cast<size_t> (i)])));

    if (! dvd::writeStereoWav (outPath, left, right, sampleRate, bits))
    {
        std::cerr << "could not write " << outPath << "\n";
        return 1;
    }

    std::printf ("wrote %s  (%.2f s, %d Hz, %d bit, %zu hits, peak %.1f dBFS%s)\n", outPath.c_str(), seconds,
                 sampleRate, bits, hits.size(), 20.0 * std::log10 (std::max (peak, 1.0e-9f)),
                 (peak > 1.0f && bits != 32) ? ", CLIPPED" : "");
    return 0;
}
