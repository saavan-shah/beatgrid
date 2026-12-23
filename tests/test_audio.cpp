// Mixing to mono, detecting formats, and the whole load_audio pipeline.
#include <gtest/gtest.h>

#include <filesystem>

#include "beatgrid/audio.hpp"
#include "signals.hpp"

TEST(ToMono, AveragesTheChannels) {
    beatgrid::DecodedAudio stereo{{1.0f, 0.0f, 0.5f, 0.5f, -0.2f, 0.6f}, 44100, 2};
    const auto mono = beatgrid::to_mono(stereo);
    EXPECT_EQ(mono.sample_rate, 44100);
    ASSERT_EQ(mono.samples.size(), 3u);
    EXPECT_FLOAT_EQ(mono.samples[0], 0.5f);
    EXPECT_FLOAT_EQ(mono.samples[1], 0.5f);
    EXPECT_FLOAT_EQ(mono.samples[2], 0.2f);
}

TEST(ToMono, OppositeChannelsCancelOut) {
    // A known quirk of averaging: a sound that is "upside down" in one channel disappears.
    // Rare in real music, but worth knowing about.
    beatgrid::DecodedAudio stereo{{0.7f, -0.7f, -0.3f, 0.3f}, 44100, 2};
    for (float s : beatgrid::to_mono(stereo).samples) EXPECT_FLOAT_EQ(s, 0.0f);
}

TEST(DetectFormat, LooksAtTheBytesNotTheName) {
    const auto wav = beatgrid::encode_wav(test::sine(440, 8000, 0.01));
    EXPECT_EQ(beatgrid::detect_format(wav), beatgrid::AudioFormat::Wav);
    const std::vector<std::uint8_t> mp3_frame_start = {0xFF, 0xFB, 0x90, 0x64};
    EXPECT_EQ(beatgrid::detect_format(mp3_frame_start), beatgrid::AudioFormat::Mp3);
    const std::vector<std::uint8_t> png = {0x89, 'P', 'N', 'G'};
    EXPECT_EQ(beatgrid::detect_format(png), beatgrid::AudioFormat::Unknown);
    EXPECT_THROW(beatgrid::decode_audio(png), beatgrid::AudioError);
}

TEST(LoadAudio, ReadsAFileAndReturnsMonoAtTheAnalysisRate) {
    const auto path = std::filesystem::temp_directory_path() / "beatgrid_test_tone.wav";
    beatgrid::write_wav(path, test::sine(440, 44100, 1.0, 0.5));

    const auto audio = beatgrid::load_audio(path);
    std::filesystem::remove(path);

    EXPECT_EQ(audio.sample_rate, beatgrid::kAnalysisSampleRate);
    EXPECT_NEAR(audio.duration_seconds(), 1.0, 1e-3);
    EXPECT_NEAR(test::zero_crossing_frequency(test::middle(audio.samples), audio.sample_rate), 440,
                3);
}

TEST(LoadAudio, LoadsTheMp3Fixture) {
    const auto audio =
        beatgrid::load_audio(std::string(BEATGRID_TEST_DATA) + "/tone_440hz_stereo.mp3");
    EXPECT_EQ(audio.sample_rate, 22050);
    EXPECT_NEAR(test::zero_crossing_frequency(test::middle(audio.samples), 22050), 440, 3);
}

TEST(LoadAudio, MissingFileGivesAClearError) {
    EXPECT_THROW(beatgrid::load_audio("/no/such/song.mp3"), beatgrid::AudioError);
}
