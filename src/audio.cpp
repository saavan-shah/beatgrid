// Format detection, mixing to mono, resampling, and the load_audio pipeline.
#include "beatgrid/audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <numbers>

namespace beatgrid {
namespace {

// How wide the resampling filter is, in zero crossings of the sinc on each side. Wider = sharper
// cutoff (less aliasing, less dulling of high notes) but slower. 16 is a common quality setting.
constexpr int kZeroCrossings = 16;

// Keep the filter's cutoff a little below the new rate's limit, because a filter of finite width
// can't cut perfectly: it needs a small "transition band" to go from passing to blocking.
constexpr double kCutoffMargin = 0.95;

// sinc(x) = sin(pi x) / (pi x): the "ideal" low-pass filter shape. It is 1 at x = 0 and crosses
// zero at every other whole number.
double sinc(double x) {
    if (x == 0.0) return 1.0;
    const double px = std::numbers::pi * x;
    return std::sin(px) / px;
}

// The Hann window: 1 in the middle, falling smoothly to 0 at u = +-1. Multiplying the sinc by it
// lets us cut the (infinitely long) sinc off at a finite width without harsh ringing.
double hann(double u) {
    if (u <= -1.0 || u >= 1.0) return 0.0;
    return 0.5 * (1.0 + std::cos(std::numbers::pi * u));
}

}  // namespace

std::size_t DecodedAudio::frames() const {
    return channels > 0 ? samples.size() / static_cast<std::size_t>(channels) : 0;
}

double Audio::duration_seconds() const {
    return sample_rate > 0 ? static_cast<double>(samples.size()) / sample_rate : 0.0;
}

AudioFormat detect_format(std::span<const std::uint8_t> bytes) {
    if (bytes.size() >= 12 && std::memcmp(bytes.data(), "RIFF", 4) == 0 &&
        std::memcmp(bytes.data() + 8, "WAVE", 4) == 0) {
        return AudioFormat::Wav;
    }
    if (bytes.size() >= 3 && std::memcmp(bytes.data(), "ID3", 3) == 0) return AudioFormat::Mp3;
    if (bytes.size() >= 2 && bytes[0] == 0xFF && (bytes[1] & 0xE0) == 0xE0) return AudioFormat::Mp3;
    return AudioFormat::Unknown;
}

DecodedAudio decode_audio(std::span<const std::uint8_t> bytes) {
    switch (detect_format(bytes)) {
        case AudioFormat::Wav:
            return decode_wav(bytes);
        case AudioFormat::Mp3:
            return decode_mp3(bytes);
        case AudioFormat::Unknown:
            break;
    }
    throw AudioError("unrecognized audio format (Beatgrid reads WAV and MP3)");
}

Audio to_mono(const DecodedAudio& audio) {
    if (audio.channels < 1) throw AudioError("audio has no channels");
    const auto channels = static_cast<std::size_t>(audio.channels);
    Audio out;
    out.sample_rate = audio.sample_rate;
    out.samples.resize(audio.frames());
    for (std::size_t frame = 0; frame < out.samples.size(); ++frame) {
        float sum = 0.0f;
        for (std::size_t c = 0; c < channels; ++c) sum += audio.samples[frame * channels + c];
        out.samples[frame] = sum / static_cast<float>(channels);
    }
    return out;
}

// Resampling = asking "what would the sound wave have measured at these other moments?"
//
// Each output sample sits at some position between input samples (e.g. 44.1 kHz -> 22.05 kHz:
// output sample 3 sits at input position 6.0; 22.05 -> 44.1: output 3 sits at input 1.5). We
// answer with a weighted average of the nearby input samples, with weights from a windowed sinc.
//
// When the new rate is LOWER, the sinc is also stretched wider. That makes it a low-pass filter
// that removes every frequency above the new rate's limit (half the new rate) BEFORE they can
// "alias": fold back and pretend to be lower tones that were never in the music.
Audio resample(const Audio& audio, int target_rate) {
    if (audio.sample_rate < 1 || target_rate < 1) throw AudioError("sample rates must be positive");
    if (audio.sample_rate == target_rate || audio.samples.empty()) {
        return Audio{audio.samples, target_rate};
    }

    const std::vector<float>& in = audio.samples;
    const double ratio = static_cast<double>(target_rate) / audio.sample_rate;  // out per in
    // Cutoff as a fraction of the input's own limit: 1 when upsampling (keep everything the input
    // has), smaller when downsampling (keep only what the output can hold).
    const double cutoff = kCutoffMargin * std::min(1.0, ratio);
    const double half_width = kZeroCrossings / cutoff;  // in input samples
    const auto last_input = static_cast<double>(in.size() - 1);

    Audio out;
    out.sample_rate = target_rate;
    out.samples.resize(
        static_cast<std::size_t>(std::lround(static_cast<double>(in.size()) * ratio)));

    for (std::size_t i = 0; i < out.samples.size(); ++i) {
        const double center =
            static_cast<double>(i) / ratio;  // this output's position in the input
        const double first = std::max(0.0, std::ceil(center - half_width));
        const double last = std::min(last_input, std::floor(center + half_width));

        double sum = 0.0;
        double weight_sum = 0.0;
        for (double k = first; k <= last; k += 1.0) {
            const double distance = center - k;  // in input samples
            const double weight = sinc(cutoff * distance) * hann(distance / half_width);
            sum += weight * in[static_cast<std::size_t>(k)];
            weight_sum += weight;
        }
        // Dividing by the total weight keeps loudness right everywhere, including the first and
        // last few samples, where part of the filter hangs off the edge of the audio.
        out.samples[i] = weight_sum != 0.0 ? static_cast<float>(sum / weight_sum) : 0.0f;
    }
    return out;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw AudioError("can't open " + path.string());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

Audio load_audio(const std::filesystem::path& path, int target_rate) {
    const std::vector<std::uint8_t> bytes = read_file(path);
    return resample(to_mono(decode_audio(bytes)), target_rate);
}

}  // namespace beatgrid
