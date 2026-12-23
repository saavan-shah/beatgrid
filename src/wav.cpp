// Reading and writing WAV files, byte by byte.
//
// A WAV file is a "RIFF" container: a 12-byte header, then a list of chunks. Every chunk is
//   4 bytes   ID (like "fmt " or "data")
//   4 bytes   size of the chunk's body, little-endian
//   N bytes   body (plus one padding byte if N is odd)
// "fmt " says how to read the numbers (sample rate, channels, bits per sample); "data" holds them.
// Any other chunk (artist tags, cue points, ...) we skip. docs/01-audio-in.md walks through a real
// file in hex.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

#include "beatgrid/audio.hpp"

namespace beatgrid {
namespace {

// The format codes we understand (stored in the fmt chunk).
constexpr std::uint16_t kFormatPcm = 1;              // whole numbers
constexpr std::uint16_t kFormatFloat = 3;            // IEEE floating point
constexpr std::uint16_t kFormatExtensible = 0xFFFE;  // "see the sub-format field for the real code"

// WAV stores multi-byte numbers little-endian: least significant byte first. Building the number
// from individual bytes works the same on every computer, whatever its own byte order.
std::uint16_t u16_at(std::span<const std::uint8_t> b, std::size_t at) {
    return static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8));
}

std::uint32_t u32_at(std::span<const std::uint8_t> b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | static_cast<std::uint32_t>(b[at + 1]) << 8 |
           static_cast<std::uint32_t>(b[at + 2]) << 16 |
           static_cast<std::uint32_t>(b[at + 3]) << 24;
}

std::uint64_t u64_at(std::span<const std::uint8_t> b, std::size_t at) {
    return static_cast<std::uint64_t>(u32_at(b, at)) | static_cast<std::uint64_t>(u32_at(b, at + 4))
                                                           << 32;
}

bool tag_at(std::span<const std::uint8_t> b, std::size_t at, const char (&tag)[5]) {
    return b.size() >= at + 4 && std::memcmp(b.data() + at, tag, 4) == 0;
}

struct Format {
    std::uint16_t code = 0;
    int channels = 0;
    int sample_rate = 0;
    int bits_per_sample = 0;
};

// One stored sample -> a float from -1 to 1.
float sample_at(std::span<const std::uint8_t> data, std::size_t at, const Format& f) {
    if (f.code == kFormatFloat) {
        if (f.bits_per_sample == 32) return std::bit_cast<float>(u32_at(data, at));
        return static_cast<float>(std::bit_cast<double>(u64_at(data, at)));
    }
    switch (f.bits_per_sample) {
        case 8:  // the odd one out: unsigned, 0..255 with silence at 128
            return static_cast<float>(data[at] - 128) / 128.0f;
        case 16:
            return static_cast<float>(static_cast<std::int16_t>(u16_at(data, at))) / 32768.0f;
        case 24: {
            // Three bytes make a 24-bit number. If its top bit is set, it's negative: subtracting
            // 2^24 turns it into the right negative int32 ("sign extension").
            std::int32_t v = data[at] | (data[at + 1] << 8) | (data[at + 2] << 16);
            if (v & 0x800000) v -= 0x1000000;
            return static_cast<float>(v) / 8388608.0f;  // 2^23
        }
        default:  // 32
            return static_cast<float>(
                static_cast<double>(static_cast<std::int32_t>(u32_at(data, at))) /
                2147483648.0);  // 2^31
    }
}

void put_u16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::uint8_t>(v >> shift));
}

void put_tag(std::vector<std::uint8_t>& out, const char (&tag)[5]) {
    out.insert(out.end(), tag, tag + 4);
}

}  // namespace

DecodedAudio decode_wav(std::span<const std::uint8_t> bytes) {
    if (!tag_at(bytes, 0, "RIFF") || !tag_at(bytes, 8, "WAVE")) {
        throw AudioError("not a WAV file (it should start with \"RIFF\" .... \"WAVE\")");
    }

    Format format;
    bool have_format = false;
    std::span<const std::uint8_t> data;
    bool have_data = false;

    // Walk the chunks. Each chunk's header says how big it is, so we can jump to the next one.
    std::size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const std::uint32_t declared = u32_at(bytes, pos + 4);
        const std::size_t body = pos + 8;
        // Some programs write a data size that's too big (or 0xFFFFFFFF when they're streaming
        // and don't know the length yet). Trust the file's real length over the header.
        const std::size_t size = std::min<std::size_t>(declared, bytes.size() - body);

        if (tag_at(bytes, pos, "fmt ")) {
            if (size < 16) throw AudioError("WAV fmt chunk is too short");
            format.code = u16_at(bytes, body);
            format.channels = u16_at(bytes, body + 2);
            format.sample_rate = static_cast<int>(u32_at(bytes, body + 4));
            // body + 8: bytes per second, body + 12: bytes per frame. Both follow from the rest.
            format.bits_per_sample = u16_at(bytes, body + 14);
            if (format.code == kFormatExtensible) {
                if (size < 26) throw AudioError("WAV extensible fmt chunk is too short");
                format.code = u16_at(bytes, body + 24);  // first 2 bytes of the sub-format GUID
            }
            have_format = true;
        } else if (tag_at(bytes, pos, "data")) {
            data = bytes.subspan(body, size);
            have_data = true;
        }
        pos = body + static_cast<std::size_t>(declared) +
              (declared & 1u);  // odd sizes get 1 pad byte
    }

    if (!have_format) throw AudioError("WAV file has no fmt chunk");
    if (!have_data) throw AudioError("WAV file has no data chunk");
    if (format.channels < 1 || format.sample_rate < 1)
        throw AudioError("WAV file has an invalid format");
    const bool pcm_ok =
        format.code == kFormatPcm && (format.bits_per_sample == 8 || format.bits_per_sample == 16 ||
                                      format.bits_per_sample == 24 || format.bits_per_sample == 32);
    const bool float_ok = format.code == kFormatFloat &&
                          (format.bits_per_sample == 32 || format.bits_per_sample == 64);
    if (!pcm_ok && !float_ok) {
        throw AudioError("unsupported WAV encoding (format code " + std::to_string(format.code) +
                         ", " + std::to_string(format.bits_per_sample) +
                         " bits); Beatgrid reads PCM 8/16/24/32-bit and float 32/64-bit");
    }

    const auto bytes_per_sample = static_cast<std::size_t>(format.bits_per_sample / 8);
    const std::size_t sample_count =
        data.size() / bytes_per_sample / static_cast<std::size_t>(format.channels) *
        static_cast<std::size_t>(format.channels);  // whole frames only

    DecodedAudio out;
    out.sample_rate = format.sample_rate;
    out.channels = format.channels;
    out.samples.resize(sample_count);
    for (std::size_t i = 0; i < sample_count; ++i) {
        out.samples[i] = sample_at(data, i * bytes_per_sample, format);
    }
    return out;
}

std::vector<std::uint8_t> encode_wav(const Audio& audio) {
    constexpr std::uint16_t kChannels = 1;
    constexpr std::uint16_t kBits = 16;
    constexpr std::uint16_t kBlockAlign = kChannels * kBits / 8;  // bytes per frame
    const auto rate = static_cast<std::uint32_t>(audio.sample_rate);
    const auto data_bytes = static_cast<std::uint32_t>(audio.samples.size() * kBlockAlign);

    std::vector<std::uint8_t> out;
    out.reserve(44 + data_bytes);
    put_tag(out, "RIFF");
    put_u32(out, 36 + data_bytes);  // everything after these first 8 bytes
    put_tag(out, "WAVE");

    put_tag(out, "fmt ");
    put_u32(out, 16);
    put_u16(out, kFormatPcm);
    put_u16(out, kChannels);
    put_u32(out, rate);
    put_u32(out, rate * kBlockAlign);  // bytes per second
    put_u16(out, kBlockAlign);
    put_u16(out, kBits);

    put_tag(out, "data");
    put_u32(out, data_bytes);
    for (float s : audio.samples) {
        const float clamped = std::clamp(s, -1.0f, 1.0f);  // louder than full scale = clipping
        put_u16(out, static_cast<std::uint16_t>(
                         static_cast<std::int16_t>(std::lround(clamped * 32767.0f))));
    }
    return out;
}

void write_wav(const std::filesystem::path& path, const Audio& audio) {
    const std::vector<std::uint8_t> bytes = encode_wav(audio);
    std::ofstream file(path, std::ios::binary);
    if (!file) throw AudioError("can't write " + path.string());
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}

}  // namespace beatgrid
