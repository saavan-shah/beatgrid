// Step 2.1, Audio in: turn an audio file into the one thing every later step needs, a list of
// numbers describing the sound, one channel, at one known sample rate.
//
//   file bytes ──decode──► DecodedAudio ──to_mono──► Audio ──resample──► Audio @ 22,050 Hz
//   (WAV or MP3)          (interleaved,              (one channel)       (what analysis uses)
//                          any rate)
//
// Every sample is a float from -1.0 to 1.0: how far the speaker cone is pushed out (+) or pulled
// in (-) at that instant. See docs/01-audio-in.md for the full explanation.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <vector>

namespace beatgrid {

// Music analysis doesn't need CD quality (44,100 Hz). Half of it keeps every frequency up to
// 11,025 Hz, which is everything that matters for rhythm and harmony, and halves the work.
inline constexpr int kAnalysisSampleRate = 22050;

// Thrown when a file can't be read or isn't audio we understand. The message says why.
class AudioError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

// Audio exactly as decoded from a file. With 2 channels, samples are interleaved:
// left, right, left, right, ... One left+right pair is one "frame".
struct DecodedAudio {
    std::vector<float> samples;
    int sample_rate = 0;  // frames per second
    int channels = 0;

    std::size_t frames() const;
};

// Mono audio: one sample per moment in time. Every analysis step works on this.
struct Audio {
    std::vector<float> samples;
    int sample_rate = 0;

    double duration_seconds() const;
};

enum class AudioFormat { Wav, Mp3, Unknown };

// Guess the format from the first bytes of the file ("magic bytes"), not from the file name.
AudioFormat detect_format(std::span<const std::uint8_t> bytes);

// Decoders work on bytes in memory, so tests can build files by hand without touching the disk.
DecodedAudio decode_wav(std::span<const std::uint8_t> bytes);
DecodedAudio decode_mp3(std::span<const std::uint8_t> bytes);
DecodedAudio decode_audio(std::span<const std::uint8_t> bytes);  // picks the decoder

// Average all channels into one.
Audio to_mono(const DecodedAudio& audio);

// Change the sample rate without changing pitch or speed, filtering out frequencies the new rate
// can't represent (which would otherwise "fold back" as false, lower tones).
Audio resample(const Audio& audio, int target_rate);

// The whole pipeline: read a file, decode it, mix to mono, resample.
Audio load_audio(const std::filesystem::path& path, int target_rate = kAnalysisSampleRate);

// Writing WAV files lets you *listen* to exactly what Beatgrid hears, and lets tests round-trip.
std::vector<std::uint8_t> encode_wav(const Audio& audio);  // 16-bit PCM, mono
void write_wav(const std::filesystem::path& path, const Audio& audio);

std::vector<std::uint8_t> read_file(const std::filesystem::path& path);

}  // namespace beatgrid
