# Beatgrid

**A fast C++ library that listens to music.** Give it audio and it gives back tempo (BPM), a beat grid, musical key, energy and timbre features. It's built from first principles: FFT, onset detection, tempo estimation and key-finding.

> Status: early development (Phase 0: setup).

## Why
Spotify stopped giving new apps access to its audio-analysis API in 2024. Beatgrid rebuilds that capability as an open, tested and benchmarked library. It powers the **Sound lens** in [Crate](../crate).

## Planned pipeline
`decode audio → FFT spectrogram → onset strength → tempo → beat grid → chroma → key (Camelot) → energy / timbre`

## Repo layout
| Folder | What |
|---|---|
| `include/beatgrid/` | Public headers (the library's API) |
| `src/` | Implementation |
| `tests/` | Unit tests (GoogleTest) |
| `bindings/` | Python bindings (pybind11), later WebAssembly |
| `bench/` | Speed benchmarks |
