// Reading WAV files. Each test builds a tiny file by hand, byte by byte, so you can see exactly
// what is on disk and what the decoder must turn it into.
#include <gtest/gtest.h>

#include "beatgrid/audio.hpp"
#include "signals.hpp"

using beatgrid::AudioError;
using beatgrid::decode_wav;

TEST(Wav, ReadsSixteenBitStereo) {
    test::WavBuilder w;
    w.header_and_fmt(/*PCM*/ 1, /*channels*/ 2, 44100, 16);
    // Two frames. 16-bit samples are little-endian: 0x4000 = 16384 is stored as 00 40.
    //   frame 1: left 16384 (= +0.5), right -16384 (stored as C0 00 -> 00 C0) (= -0.5)
    //   frame 2: left 0, right 32767 (just under +1.0)
    w.data({0x00, 0x40, 0x00, 0xC0, 0x00, 0x00, 0xFF, 0x7F});

    const auto audio = decode_wav(w.bytes);
    EXPECT_EQ(audio.sample_rate, 44100);
    EXPECT_EQ(audio.channels, 2);
    EXPECT_EQ(audio.frames(), 2u);
    ASSERT_EQ(audio.samples.size(), 4u);  // interleaved: L R L R
    EXPECT_FLOAT_EQ(audio.samples[0], 0.5f);
    EXPECT_FLOAT_EQ(audio.samples[1], -0.5f);
    EXPECT_FLOAT_EQ(audio.samples[2], 0.0f);
    EXPECT_NEAR(audio.samples[3], 1.0f, 1.0 / 32768);
}

TEST(Wav, EightBitIsUnsignedWithSilenceAt128) {
    test::WavBuilder w;
    w.header_and_fmt(1, 1, 8000, 8);
    w.data({128, 0, 255});
    const auto audio = decode_wav(w.bytes);
    EXPECT_FLOAT_EQ(audio.samples[0], 0.0f);
    EXPECT_FLOAT_EQ(audio.samples[1], -1.0f);
    EXPECT_NEAR(audio.samples[2], 1.0f, 1.0 / 128);
}

TEST(Wav, TwentyFourBitNegativeNumbersAreSignExtended) {
    test::WavBuilder w;
    w.header_and_fmt(1, 1, 48000, 24);
    // 0x800000 is the most negative 24-bit number (-8388608 = -1.0); 0x400000 is +0.5.
    w.data({0x00, 0x00, 0x80, 0x00, 0x00, 0x40});
    const auto audio = decode_wav(w.bytes);
    EXPECT_FLOAT_EQ(audio.samples[0], -1.0f);
    EXPECT_FLOAT_EQ(audio.samples[1], 0.5f);
}

TEST(Wav, ThirtyTwoBitFloatIsReadAsIs) {
    test::WavBuilder w;
    w.header_and_fmt(/*IEEE float*/ 3, 1, 44100, 32);
    w.data({0x00, 0x00, 0x00, 0x3F});  // the 4 bytes of the float 0.5f
    EXPECT_FLOAT_EQ(decode_wav(w.bytes).samples[0], 0.5f);
}

TEST(Wav, ExtensibleFormatUsesItsSubFormat) {
    test::WavBuilder w;
    w.tag("RIFF");
    w.u32(0);
    w.tag("WAVE");
    w.tag("fmt ");
    w.u32(40);  // the extensible fmt chunk is 40 bytes
    w.u16(0xFFFE);
    w.u16(1);
    w.u32(44100);
    w.u32(88200);
    w.u16(2);
    w.u16(16);
    w.u16(22);  // size of the extension
    w.u16(16);  // valid bits
    w.u32(4);   // speaker layout
    w.u16(1);   // sub-format starts with the real format code: 1 = PCM
    w.raw({0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71});
    w.data({0x00, 0x40});
    EXPECT_FLOAT_EQ(decode_wav(w.bytes).samples[0], 0.5f);
}

TEST(Wav, SkipsUnknownChunksIncludingOddSizedOnes) {
    test::WavBuilder w;
    w.header_and_fmt(1, 1, 44100, 16);
    w.tag("LIST");        // metadata (artist, title...) we don't need
    w.u32(3);             // odd size...
    w.raw({1, 2, 3, 0});  // ...so a padding byte follows
    w.data({0x00, 0x40});
    EXPECT_FLOAT_EQ(decode_wav(w.bytes).samples[0], 0.5f);
}

TEST(Wav, TrustsTheFileLengthOverAnOversizedDataHeader) {
    test::WavBuilder w;
    w.header_and_fmt(1, 1, 44100, 16);
    w.tag("data");
    w.u32(0xFFFFFFFF);  // "unknown length", as streaming recorders write it
    w.raw({0x00, 0x40, 0x00, 0xC0});
    const auto audio = decode_wav(w.bytes);
    ASSERT_EQ(audio.samples.size(), 2u);
    EXPECT_FLOAT_EQ(audio.samples[1], -0.5f);
}

TEST(Wav, RejectsFilesItCannotRead) {
    const std::string text = "hello, this is not audio";
    EXPECT_THROW(decode_wav({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}),
                 AudioError);

    test::WavBuilder no_data;
    no_data.header_and_fmt(1, 1, 44100, 16);
    EXPECT_THROW(decode_wav(no_data.bytes), AudioError);

    test::WavBuilder compressed;
    compressed.header_and_fmt(/*ADPCM, a compressed format*/ 2, 1, 44100, 4);
    compressed.data({0x00});
    EXPECT_THROW(decode_wav(compressed.bytes), AudioError);
}

TEST(Wav, RoundTripsThroughEncodeAndDecode) {
    const beatgrid::Audio original = test::sine(440, 22050, 0.1, 0.8);
    const auto decoded = decode_wav(beatgrid::encode_wav(original));
    EXPECT_EQ(decoded.sample_rate, 22050);
    EXPECT_EQ(decoded.channels, 1);
    ASSERT_EQ(decoded.samples.size(), original.samples.size());
    for (std::size_t i = 0; i < original.samples.size(); ++i) {
        // 16 bits can only store 65,536 levels, so expect a rounding error of about 1/32768.
        EXPECT_NEAR(decoded.samples[i], original.samples[i], 2.0 / 32768);
    }
}
