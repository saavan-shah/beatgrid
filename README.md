# Beatgrid

**A fast C++ library that listens to music.** Give it audio and it gives back tempo (BPM), a beat grid, musical key, energy and timbre features. It's built from first principles: FFT, onset detection, tempo estimation and key-finding.

> Status: early development. **Step 2.1 done:** reads WAV and MP3, mixes to mono, resamples to 22,050 Hz. Next: FFT and spectrogram.

[![CI](https://github.com/saavan-shah/beatgrid/actions/workflows/ci.yml/badge.svg)](https://github.com/saavan-shah/beatgrid/actions/workflows/ci.yml)

## Why
Spotify stopped giving new apps access to its audio-analysis API in 2024. Beatgrid rebuilds that capability as an open, tested and benchmarked library. It powers the **Sound lens** in [Crate](../crate).

## Planned pipeline
`decode audio → FFT spectrogram → onset strength → tempo → beat grid → chroma → key (Camelot) → energy / timbre`

## Build and test
Needs CMake 3.25+, Ninja and a C++20 compiler (`brew install cmake ninja` on a Mac).
```bash
cmake --preset dev            # configure: debug build with AddressSanitizer + UBSan
cmake --build --preset dev    # compile
ctest --preset dev            # run the tests
```
Use `release` instead of `dev` for an optimized build. Format code with `clang-format -i <file>`.

**Editors:** run `cmake --preset dev` once first. It writes `build/dev/compile_commands.json`, which VS Code (via `.vscode/settings.json`) and CLion use to understand the code. Without it, editors guess the compile settings and show false errors.

Try it on a song:
```bash
./build/dev/beatgrid-info song.mp3 heard.wav   # format, length, levels; heard.wav = what Beatgrid analyzes
```

## How it works
Each step has a plain-language explainer in `docs/`:
1. [Audio in](docs/01-audio-in.md): digital audio, the WAV format byte by byte, MP3 frames, and resampling without aliasing

## Repo layout
| Folder | What |
|---|---|
| `include/beatgrid/` | Public headers (the library's API) |
| `src/` | Implementation |
| `tests/` | Unit tests (GoogleTest) |
| `bindings/` | Python bindings (pybind11), later WebAssembly |
| `bench/` | Speed benchmarks |
| `tools/` | Command-line tools (`beatgrid-info`) |
| `third_party/` | minimp3 (public domain), used only for MP3 frame decoding |
| `docs/` | Explainers for each step |
