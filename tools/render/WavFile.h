#pragma once

#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace dvd
{
/** Writes an interleaved stereo WAV file: 16 or 24 bit PCM, or 32 bit float (bits = 32). */
inline bool writeStereoWav (const std::string& path, const std::vector<float>& left, const std::vector<float>& right,
                            int sampleRate, int bits)
{
    std::ofstream out (path, std::ios::binary);
    if (! out)
        return false;

    const bool isFloat = (bits == 32);
    const uint16_t channels = 2;
    const uint16_t bytesPerSample = static_cast<uint16_t> (bits / 8);
    const uint32_t frames = static_cast<uint32_t> (left.size());
    const uint32_t dataBytes = frames * channels * bytesPerSample;

    auto u32 = [&out] (uint32_t v) { out.write (reinterpret_cast<const char*> (&v), 4); };
    auto u16 = [&out] (uint16_t v) { out.write (reinterpret_cast<const char*> (&v), 2); };

    out.write ("RIFF", 4);
    u32 (36 + dataBytes);
    out.write ("WAVE", 4);
    out.write ("fmt ", 4);
    u32 (16);
    u16 (isFloat ? 3 : 1);
    u16 (channels);
    u32 (static_cast<uint32_t> (sampleRate));
    u32 (static_cast<uint32_t> (sampleRate) * channels * bytesPerSample);
    u16 (static_cast<uint16_t> (channels * bytesPerSample));
    u16 (static_cast<uint16_t> (bits));
    out.write ("data", 4);
    u32 (dataBytes);

    for (uint32_t i = 0; i < frames; ++i)
    {
        for (const float s : { left[i], right[i] })
        {
            if (isFloat)
            {
                out.write (reinterpret_cast<const char*> (&s), 4);
                continue;
            }
            const float c = std::fmax (-1.0f, std::fmin (1.0f, s));
            if (bits == 16)
            {
                const int16_t v = static_cast<int16_t> (std::lrint (c * 32767.0f));
                out.write (reinterpret_cast<const char*> (&v), 2);
            }
            else
            {
                const int32_t v = static_cast<int32_t> (std::lrint (c * 8388607.0f));
                const char bytes[3] = { static_cast<char> (v & 0xff), static_cast<char> ((v >> 8) & 0xff),
                                        static_cast<char> ((v >> 16) & 0xff) };
                out.write (bytes, 3);
            }
        }
    }
    return static_cast<bool> (out);
}

} // namespace dvd
