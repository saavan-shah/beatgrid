// Resampling. The key idea these tests prove: going to a lower sample rate needs a low-pass
// filter first, or high frequencies "alias" into false lower tones.
#include <gtest/gtest.h>

#include "beatgrid/audio.hpp"
#include "signals.hpp"

using beatgrid::resample;

TEST(Resample, HalvingTheRateKeepsLengthPitchAndLoudness) {
    const auto in = test::sine(440, 44100, 1.0);  // the note A4, full volume
    const auto out = resample(in, 22050);

    EXPECT_EQ(out.sample_rate, 22050);
    EXPECT_EQ(out.samples.size(), 22050u);  // still exactly 1 second
    EXPECT_NEAR(out.duration_seconds(), 1.0, 1e-9);
    EXPECT_NEAR(test::zero_crossing_frequency(test::middle(out.samples), 22050), 440, 3);
    EXPECT_NEAR(test::rms(test::middle(out.samples)), 0.7071, 0.01);  // same loudness
}

TEST(Resample, RemovesFrequenciesTheNewRateCannotHold) {
    // At 22,050 Hz the highest frequency that can be stored is 11,025 Hz (half the rate: the
    // Nyquist limit). A 15,000 Hz tone can't exist there, so the resampler must filter it out.
    const auto in = test::sine(15000, 44100, 1.0);
    const auto out = resample(in, 22050);
    EXPECT_LT(test::rms(test::middle(out.samples)), 0.01);  // was 0.707: now nearly silent
}

TEST(Resample, WithoutAFilterHighTonesTurnIntoFalseLowTones) {
    // This is what the filter prevents. Keeping every other sample ("naive decimation") turns the
    // 15,000 Hz tone into a loud 7,050 Hz tone (22,050 - 15,000) that was never in the music.
    const auto in = test::sine(15000, 44100, 1.0);
    std::vector<float> naive;
    for (std::size_t i = 0; i < in.samples.size(); i += 2) naive.push_back(in.samples[i]);

    EXPECT_GT(test::rms(naive), 0.6);                                    // still loud...
    EXPECT_NEAR(test::zero_crossing_frequency(naive, 22050), 7050, 20);  // ...at the wrong pitch
}

TEST(Resample, RaisingTheRateKeepsPitch) {
    const auto in = test::sine(440, 8000, 1.0);  // telephone-quality rate
    const auto out = resample(in, 22050);
    EXPECT_EQ(out.samples.size(), 22050u);
    EXPECT_NEAR(test::zero_crossing_frequency(test::middle(out.samples), 22050), 440, 3);
    EXPECT_NEAR(test::rms(test::middle(out.samples)), 0.7071, 0.01);
}

TEST(Resample, SameRateChangesNothing) {
    const auto in = test::sine(440, 22050, 0.1);
    EXPECT_EQ(resample(in, 22050).samples, in.samples);
}

TEST(Resample, RejectsNonsenseRates) {
    EXPECT_THROW(resample(test::sine(440, 22050, 0.1), 0), beatgrid::AudioError);
}
