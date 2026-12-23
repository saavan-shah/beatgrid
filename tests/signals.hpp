// Helpers for tests: make sounds whose answers we know exactly, and measure sounds simply.
#pragma once

#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <vector>

#include "beatgrid/audio.hpp"

namespace test {

// A pure tone: amplitude * sin(2 pi f t), sampled `rate` times a second.
inline beatgrid::Audio sine(double frequency, int rate, double seconds, double amplitude = 1.0) {
    beatgrid::Audio a;
    a.sample_rate = rate;
    a.samples.resize(static_cast<std::size_t>(rate * seconds));
    for (std::size_t n = 0; n < a.samples.size(); ++n) {
        a.samples[n] = static_cast<float>(
            amplitude * std::sin(2 * std::numbers::pi * frequency * static_cast<double>(n) / rate));
    }
    return a;
}

// Root mean square: average loudness. A full-volume sine has RMS 1/sqrt(2) = 0.707.
inline double rms(std::span<const float> x) {
    double sum = 0;
    for (float v : x) sum += static_cast<double>(v) * v;
    return x.empty() ? 0 : std::sqrt(sum / static_cast<double>(x.size()));
}

// A crude pitch meter: a sine crosses zero twice per cycle, so count sign changes.
inline double zero_crossing_frequency(std::span<const float> x, int rate) {
    int crossings = 0;
    for (std::size_t i = 1; i < x.size(); ++i) {
        if ((x[i - 1] < 0) != (x[i] < 0)) ++crossings;
    }
    return crossings / 2.0 / (static_cast<double>(x.size()) / rate);
}

// The middle of a signal: skips the edges, where filters and encoders do odd things.
inline std::span<const float> middle(const std::vector<float>& x, double fraction = 0.5) {
    const auto skip = static_cast<std::size_t>(static_cast<double>(x.size()) * (1 - fraction) / 2);
    return std::span<const float>(x).subspan(skip, x.size() - 2 * skip);
}

// Builds a WAV file byte by byte, so tests can describe any WAV layout exactly.
class WavBuilder {
  public:
    std::vector<std::uint8_t> bytes;

    void tag(const std::string& t) { bytes.insert(bytes.end(), t.begin(), t.end()); }
    void u16(std::uint32_t v) {
        for (int s = 0; s < 16; s += 8) bytes.push_back(static_cast<std::uint8_t>(v >> s));
    }
    void u32(std::uint32_t v) {
        for (int s = 0; s < 32; s += 8) bytes.push_back(static_cast<std::uint8_t>(v >> s));
    }
    void raw(std::initializer_list<int> values) {
        for (int v : values) bytes.push_back(static_cast<std::uint8_t>(v));
    }

    // Standard header + fmt chunk. Call data() (and any extra chunks) after this.
    void header_and_fmt(int format_code, int channels, int rate, int bits) {
        tag("RIFF");
        u32(0);  // total size: patched in finish(); our reader doesn't rely on it anyway
        tag("WAVE");
        tag("fmt ");
        u32(16);
        u16(static_cast<std::uint32_t>(format_code));
        u16(static_cast<std::uint32_t>(channels));
        u32(static_cast<std::uint32_t>(rate));
        u32(static_cast<std::uint32_t>(rate * channels * bits / 8));
        u16(static_cast<std::uint32_t>(channels * bits / 8));
        u16(static_cast<std::uint32_t>(bits));
    }
    void data(std::initializer_list<int> sample_bytes) {
        tag("data");
        u32(static_cast<std::uint32_t>(sample_bytes.size()));
        raw(sample_bytes);
    }
};

}  // namespace test
