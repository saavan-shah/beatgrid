// Reading MP3 files. The one place Beatgrid uses someone else's code: minimp3 (public domain,
// third_party/minimp3/) turns one compressed MP3 "frame" into samples. MP3 decoding is a
// compression format (Huffman codes, an inverse MDCT, psychoacoustic tricks), not music analysis,
// so we didn't write that part. We do write the loop around it.
//
// An MP3 file is a sequence of independent frames, each about 26 ms of audio (1,152 samples per
// channel at 44.1 kHz). Every frame starts with a 4-byte header whose first 11 bits are all 1s
// (0xFF, then 0xE0 or more): the "frame sync" that lets a decoder find frames anywhere in a file.
// Files often start with an ID3 tag (title, artist, cover art) that we skip.
#include <algorithm>
#include <climits>
#include <cstring>

#include "beatgrid/audio.hpp"

#define MINIMP3_FLOAT_OUTPUT  // give us floats from -1 to 1, not 16-bit integers
#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"

namespace beatgrid {
namespace {

// An ID3v2 tag is a 10-byte header ("ID3", version, flags, size) then its contents. The size uses
// "syncsafe" integers: 4 bytes holding 7 bits each, so the tag can never contain a fake frame sync.
std::size_t id3v2_tag_size(std::span<const std::uint8_t> b) {
    if (b.size() < 10 || std::memcmp(b.data(), "ID3", 3) != 0) return 0;
    const std::size_t size = (static_cast<std::size_t>(b[6] & 0x7F) << 21) |
                             (static_cast<std::size_t>(b[7] & 0x7F) << 14) |
                             (static_cast<std::size_t>(b[8] & 0x7F) << 7) |
                             static_cast<std::size_t>(b[9] & 0x7F);
    const bool has_footer = (b[5] & 0x10) != 0;
    return std::min(b.size(), 10 + size + (has_footer ? 10 : 0));
}

}  // namespace

DecodedAudio decode_mp3(std::span<const std::uint8_t> bytes) {
    mp3dec_t decoder;
    mp3dec_init(&decoder);
    std::vector<float> frame_samples(MINIMP3_MAX_SAMPLES_PER_FRAME);

    DecodedAudio out;
    std::size_t pos = id3v2_tag_size(bytes);
    while (pos < bytes.size()) {
        mp3dec_frame_info_t info{};
        const int remaining = static_cast<int>(std::min<std::size_t>(bytes.size() - pos, INT_MAX));
        // Finds the next frame at or after `pos`, decodes it, and says how many bytes it used
        // (including any junk it skipped to find the frame).
        const int samples_per_channel = mp3dec_decode_frame(&decoder, bytes.data() + pos, remaining,
                                                            frame_samples.data(), &info);
        if (info.frame_bytes == 0) break;  // no more frames anywhere in the rest of the file
        pos += static_cast<std::size_t>(info.frame_bytes);
        if (samples_per_channel == 0) continue;  // skipped junk, or the decoder is warming up

        if (out.channels == 0) {
            out.channels = info.channels;
            out.sample_rate = info.hz;
        } else if (info.channels != out.channels || info.hz != out.sample_rate) {
            continue;  // a stray frame in a different format (rare, usually corruption): skip it
        }
        const auto count = static_cast<std::size_t>(samples_per_channel * info.channels);
        out.samples.insert(out.samples.end(), frame_samples.begin(),
                           frame_samples.begin() + static_cast<std::ptrdiff_t>(count));
    }

    if (out.samples.empty()) throw AudioError("no MP3 audio found in the file");
    return out;
}

}  // namespace beatgrid
