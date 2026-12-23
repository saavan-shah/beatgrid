// Reading MP3 files, using tests/data/tone_440hz_stereo.mp3: 1 second of the note A4 (440 Hz) at
// half volume in both channels (see tests/data/make_fixtures.sh).
#include <gtest/gtest.h>

#include "beatgrid/audio.hpp"
#include "signals.hpp"

namespace {

std::vector<std::uint8_t> fixture() {
    return beatgrid::read_file(std::string(BEATGRID_TEST_DATA) + "/tone_440hz_stereo.mp3");
}

std::vector<float> left_channel(const beatgrid::DecodedAudio& a) {
    std::vector<float> left;
    for (std::size_t i = 0; i < a.samples.size(); i += static_cast<std::size_t>(a.channels)) {
        left.push_back(a.samples[i]);
    }
    return left;
}

}  // namespace

TEST(Mp3, DecodesTheKnownTone) {
    const auto audio = beatgrid::decode_mp3(fixture());
    EXPECT_EQ(audio.sample_rate, 44100);
    EXPECT_EQ(audio.channels, 2);
    // About 1 second. MP3 encoders add a little silence at the start and round up to whole
    // 1,152-sample frames, so it's never exactly 44,100 frames.
    EXPECT_NEAR(static_cast<double>(audio.frames()) / 44100, 1.0, 0.1);

    const auto left = left_channel(audio);
    EXPECT_NEAR(test::zero_crossing_frequency(test::middle(left), 44100), 440, 3);
    EXPECT_NEAR(test::rms(test::middle(left)), 0.5 * 0.7071, 0.02);  // half volume
}

TEST(Mp3, SkipsAnId3TagAtTheStart) {
    const auto plain = fixture();
    // A 20-byte ID3v2 tag: "ID3", version 4.0, no flags, size 10 (syncsafe), then 10 bytes of
    // tag data that happen to look like an MP3 frame start (FF FB) and must not be decoded.
    std::vector<std::uint8_t> tagged = {'I',  'D',  '3',  4,    0, 0, 0, 0, 0, 10,
                                        0xFF, 0xFB, 0x90, 0x64, 1, 2, 3, 4, 5, 6};
    tagged.insert(tagged.end(), plain.begin(), plain.end());

    EXPECT_EQ(beatgrid::detect_format(tagged), beatgrid::AudioFormat::Mp3);
    EXPECT_EQ(beatgrid::decode_mp3(tagged).samples, beatgrid::decode_mp3(plain).samples);
}

TEST(Mp3, RejectsDataWithNoFrames) {
    const std::vector<std::uint8_t> junk(1000, 0x00);
    EXPECT_THROW(beatgrid::decode_mp3(junk), beatgrid::AudioError);
}
