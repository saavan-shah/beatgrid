// beatgrid-info: show what Beatgrid sees in an audio file, and optionally save what it "hears".
//
//   beatgrid-info song.mp3                 # format, length, loudness
//   beatgrid-info song.mp3 heard.wav       # ...and write the mono 22,050 Hz version to listen to
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <span>

#include "beatgrid/audio.hpp"

namespace {

const char* format_name(beatgrid::AudioFormat f) {
    switch (f) {
        case beatgrid::AudioFormat::Wav:
            return "WAV";
        case beatgrid::AudioFormat::Mp3:
            return "MP3";
        case beatgrid::AudioFormat::Unknown:
            break;
    }
    return "unknown";
}

// Peak: the loudest single sample. RMS ("root mean square"): the average loudness.
void print_levels(std::span<const float> samples) {
    float peak = 0.0f;
    double squares = 0.0;
    for (float s : samples) {
        peak = std::max(peak, std::abs(s));
        squares += static_cast<double>(s) * s;
    }
    const double rms =
        samples.empty() ? 0.0 : std::sqrt(squares / static_cast<double>(samples.size()));
    std::printf("levels:    peak %.3f, RMS %.3f (1.0 = the loudest a file can store)\n", peak, rms);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "usage: beatgrid-info <audio file> [output.wav]\n");
        return 2;
    }
    try {
        const std::vector<std::uint8_t> bytes = beatgrid::read_file(argv[1]);
        const beatgrid::DecodedAudio decoded = beatgrid::decode_audio(bytes);
        std::printf("file:      %s (%s, %zu bytes)\n", argv[1],
                    format_name(beatgrid::detect_format(bytes)), bytes.size());
        std::printf("decoded:   %d Hz, %d channel%s, %zu frames = %.2f s\n", decoded.sample_rate,
                    decoded.channels, decoded.channels == 1 ? "" : "s", decoded.frames(),
                    static_cast<double>(decoded.frames()) / decoded.sample_rate);
        print_levels(decoded.samples);

        const beatgrid::Audio heard =
            beatgrid::resample(beatgrid::to_mono(decoded), beatgrid::kAnalysisSampleRate);
        std::printf("analysis:  %d Hz mono, %zu samples = %.2f s\n", heard.sample_rate,
                    heard.samples.size(), heard.duration_seconds());
        if (argc == 3) {
            beatgrid::write_wav(argv[2], heard);
            std::printf("saved:     %s (this is exactly what Beatgrid analyzes)\n", argv[2]);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
