# Step 2.1: Audio In, Explained

**Goal of this step:** turn any song file into the one thing every later step needs, a list of numbers describing the sound, **one channel**, at **22,050 numbers per second**.

```
song.mp3 ──decode──► DecodedAudio ──to_mono──► Audio ──resample──► Audio @ 22,050 Hz ──► (FFT, tempo, key…)
          (bytes →    (interleaved L R L R,    (one         (filtered, then
           numbers)    44,100/s)               channel)     re-measured)
```

---

## 1. Sound as numbers

**Sound is air pressure wiggling.** A speaker cone pushes out (more pressure) and pulls in (less), hundreds or thousands of times a second. How *fast* it wiggles is the **pitch** (frequency, in Hz = wiggles per second). How *far* it moves is the **loudness**.

**Digital audio measures that position at regular instants**, like taking a photo of the speaker cone many times a second. Each measurement is one **sample**:
- `+1.0` = pushed all the way out
- `0.0` = resting
- `-1.0` = pulled all the way in

Beatgrid stores every sample as a `float` in that range, whatever the file used.

**Three numbers describe any digital audio:**

| Term | Meaning | Typical |
|---|---|---|
| **Sample rate** | measurements per second | 44,100 Hz (CDs, MP3s), 48,000 Hz (video) |
| **Bit depth** | how precisely each measurement is stored | 16 bits = 65,536 possible levels |
| **Channels** | separate signals played together | 2 (left + right) |

**Interleaving.** With 2 channels, files store samples alternating: `L R L R L R …`. One `L R` pair (everything for one instant) is a **frame**. So a 30-second stereo song at 44.1 kHz has 1,323,000 frames = 2,646,000 samples. Our `DecodedAudio` keeps this layout; `frames()` = samples ÷ channels.

### The Nyquist limit: why the sample rate matters
**To capture a wave you need at least 2 samples per wiggle** (one near the top, one near the bottom). So a sample rate of *R* can only represent frequencies below **R ÷ 2**, called the **Nyquist frequency**.
- 44,100 Hz → up to 22,050 Hz, just above the top of human hearing (~20,000 Hz). That's why CDs chose it.
- **Beatgrid analyzes at 22,050 Hz → up to 11,025 Hz.** That still covers every note on a piano (the top note is 4,186 Hz), plus the harmonics and the crack of a snare. Rhythm and key don't need the very highest frequencies, and half the samples means half the work in every later step.

---

## 2. Reading WAV files (`src/wav.cpp`)

WAV is the simplest audio format: a short header, then the samples **uncompressed**. We wrote the reader ourselves. Here is the start of a real file, `slow-pulp-heard.wav`, the one `beatgrid-info` saved, in hexadecimal (each pair of characters is one byte):

```
offset   bytes                                              as text
00000000 52 49 46 46 24 25 14 00 57 41 56 45 66 6d 74 20    RIFF$%..WAVEfmt
00000010 10 00 00 00 01 00 01 00 22 56 00 00 44 ac 00 00    ........"V..D...
00000020 02 00 10 00 64 61 74 61 00 25 14 00 00 00 00 00    ....data.%......
```

Decoded byte by byte:

| Offset | Bytes | Meaning |
|---|---|---|
| 0 | `52 49 46 46` | "RIFF": the container type |
| 4 | `24 25 14 00` | size of everything after this = **0x00142524 = 1,320,228** bytes |
| 8 | `57 41 56 45` | "WAVE": what's inside the container |
| 12 | `66 6d 74 20` | "fmt ": start of the **format chunk** (the space is part of the name) |
| 16 | `10 00 00 00` | its size: 16 bytes |
| 20 | `01 00` | format code **1 = PCM** (plain whole numbers) |
| 22 | `01 00` | **1 channel** |
| 24 | `22 56 00 00` | **0x5622 = 22,050** samples per second |
| 28 | `44 ac 00 00` | 0xAC44 = 44,100 bytes per second (22,050 × 2 bytes) |
| 32 | `02 00` | 2 bytes per frame |
| 34 | `10 00` | **16 bits** per sample |
| 36 | `64 61 74 61` | "data": start of the **data chunk** |
| 40 | `00 25 14 00` | its size: 0x142500 = 1,320,192 bytes = **660,096 samples** |
| 44 | `00 00 …` | the samples themselves (this song starts in silence) |

### Little-endian: reading numbers backwards
Multi-byte numbers in WAV are **little-endian**: the *least* significant byte comes first. `22 56 00 00` means 0x00005622, not 0x22560000. The code builds each number from individual bytes:

```cpp
b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (b[at + 3] << 24)
```
`<< 8` shifts a byte up one byte-position (×256). Building numbers this way gives the same answer on every computer, whatever byte order its own CPU uses.

### Chunks: why the reader is a loop
After the 12-byte header, a WAV file is a **list of chunks**, each one `ID (4 bytes) + size (4 bytes) + body`. We need only `fmt ` and `data`, but real files often contain others: `LIST` (artist and title), `bext` (broadcast info), `cue ` (markers). So the reader **walks the chunks** using each one's size to jump to the next, and skips anything it doesn't need. One rule from the RIFF spec: **a chunk with an odd size is followed by one padding byte**. The test `SkipsUnknownChunksIncludingOddSizedOnes` checks exactly this.

### Turning stored numbers into −1…+1
| Stored as | Rule | Why |
|---|---|---|
| **16-bit** (most common) | signed −32,768…32,767, ÷ 32,768 | |
| **8-bit** | **unsigned** 0…255, silence at 128: (x − 128) ÷ 128 | an old convention, and an easy bug |
| **24-bit** (studio files) | 3 bytes; if the top bit is set, subtract 2²⁴ | **sign extension**: without it, negative numbers read as huge positives |
| **32-bit float** | already −1…+1 | copied bit-for-bit with `std::bit_cast` |
| **Extensible** (code `0xFFFE`) | the real format code is hidden later in the chunk | used for multichannel and high-resolution files |

### Being forgiving where real files are messy
Recording apps that stream to disk often write `FF FF FF FF` as the data size, because they don't know the length yet. The reader **trusts the file's real length over the header** (`TrustsTheFileLengthOverAnOversizedDataHeader`). But it **refuses what it can't read correctly**, like compressed ADPCM WAVs, with a clear error instead of returning garbage.

---

## 3. Reading MP3 files (`src/mp3.cpp`)

**MP3 is compressed**, about 10× smaller than WAV. It throws away detail your ears won't miss (quiet sounds hidden behind loud ones, for example) and stores the rest in a packed form. Undoing that takes Huffman decoding, an inverse MDCT (a cousin of the FFT) and more. That's **compression, not music analysis**, so this is the one place we use someone else's code: **minimp3**, a single public-domain file in `third_party/minimp3/`.

**What we did write is the loop around it**, which is where the file structure lives:
- **An MP3 is a chain of independent frames**, each about 26 ms (1,152 samples per channel). Every frame begins with 11 bits that are all 1s, the **frame sync**: `FF FB` at the very start of our test file. That's how `detect_format` recognizes an MP3, and how a decoder can find frames even after junk bytes.
- **ID3 tags** at the start hold the title, artist and cover art. Their size uses **"syncsafe" integers**: 4 bytes that each use only 7 bits, so tag data can never accidentally contain a frame sync. We read that size and jump past the tag (`SkipsAnId3TagAtTheStart`).
- **The loop:** decode a frame → append its samples → move forward by the bytes it used → repeat until no frames remain.

**Two MP3 quirks you'll see in the numbers:**
1. **The length is never exact.** Our 1.000-second test tone decodes to **1.07 s** (47,232 frames), for three reasons:
   - the encoder writes a silent "Info" frame first (about 26 ms)
   - it adds about 25 ms of startup silence (the "encoder delay")
   - it pads the end to fill a whole frame

   None of this matters for tempo or key. Beat positions can be shifted by a fixed ~50 ms at most, which a later step can correct for.
2. **Peaks above 1.0.** Slow Pulp decoded with a peak of **1.052**. The original was mastered right up to the 1.0 ceiling, and MP3's approximation slightly overshoots it when rebuilt. Floats can hold 1.052 fine, so we keep it rather than clip. (`write_wav` clamps, because 16-bit integers can't hold it.)

---

## 4. Mixing to mono (`to_mono`)

Tempo and key are the same in both speakers, so Beatgrid works on **one channel: the average** of the left and right channels. `(L + R) / 2`, frame by frame.

**One known quirk** (`OppositeChannelsCancelOut`): if a sound is exactly "upside down" in one channel (L = 0.7, R = −0.7), averaging cancels it to silence. This is rare in real mixes, but it's why the test exists: so the behavior is documented, not a surprise.

---

## 5. Resampling: the subtle part (`resample`)

Your MP3 is 44,100 Hz and we want 22,050 Hz. **Why not just keep every other sample?**

### Aliasing: the wagon-wheel effect
In old films, wagon wheels sometimes seem to spin **slowly backwards**. The camera takes 24 pictures a second; a wheel spinning *almost* exactly one spoke-gap per frame looks like it barely moves. **When you sample something that changes too fast for your sample rate, it doesn't disappear. It shows up disguised as something slower.** That's **aliasing**.

Audio does the same thing. Take a 15,000 Hz tone (a cymbal shimmer) at 44,100 Hz and keep every other sample:
- The new rate, 22,050 Hz, can only hold up to 11,025 Hz.
- 15,000 Hz doesn't vanish. It **folds back** to 22,050 − 15,000 = **7,050 Hz**, a loud, false tone that was never in the music.

The test `WithoutAFilterHighTonesTurnIntoFalseLowTones` proves this: naive skipping produces a 7,050 Hz tone at full loudness. For Beatgrid, that would put fake notes into the key detection and fake energy into the beat detection.

### The fix: filter first, then re-measure
1. **Remove everything above the new limit** (a **low-pass filter**).
2. **Then** measure at the new instants.

`RemovesFrequenciesTheNewRateCannotHold` checks the result: the 15,000 Hz tone goes from loudness 0.707 to under 0.01, essentially silence. `HalvingTheRateKeepsLengthPitchAndLoudness` checks that a 440 Hz note passes through untouched.

### How the filter works: a weighted average
Each output sample sits at some position *between* input samples. Going 44.1 → 22.05 kHz, output sample 3 sits at input position 6.0; going 22.05 → 44.1 kHz, output 3 sits at input 1.5. The resampler answers **"what would the wave have measured there?"** with a **weighted average of the nearby input samples**.

The weights come from the **sinc function**, `sin(πx) / (πx)`:
```
weight
 1.0 |          █
     |         ███
     |        █████
 0   |▁▂▁▂▁▂▁█████████▁▂▁▂▁▂▁     ← ripples: small positive and negative weights
     |  ▔ ▔ ▔         ▔ ▔ ▔
       -3 -2 -1  0  1  2  3       distance from the output position (in samples)
```
- **Why sinc?** It's the mathematically perfect low-pass filter: it keeps every frequency below the cutoff unchanged and removes everything above it. (Proving that takes the Fourier transform, which is next step's topic.)
- **Why the window?** The perfect sinc goes on forever. We cut it off after 16 ripples on each side (`kZeroCrossings`) and fade it out smoothly with a **Hann window** so the cut doesn't cause harsh artifacts.
- **Why stretch it when downsampling?** A wider sinc means a lower cutoff. When the new rate is lower, the code stretches the sinc so its cutoff lands just under the new limit, at 95% of 11,025 Hz (`kCutoffMargin`, which leaves room for the filter's gradual edge). When the rate goes *up*, nothing needs removing, so the cutoff stays at the input's own limit.
- **Why divide by the total weight?** In the middle of the audio, the weights already add up to about 1. At the first and last few samples, part of the filter hangs off the edge. Dividing by the actual total keeps the loudness right there too.

**Cost:** each output sample averages about 68 inputs, so a 30-second song takes about 45 million multiply-adds. That's 0.8 s in an optimized build. Fast enough for now; a later optimization (precomputing the weights) would make a good benchmark story.

---

## 6. Where everything lives

| File | What it does |
|---|---|
| `include/beatgrid/audio.hpp` | **The public API**: the `Audio` / `DecodedAudio` types and every function, with comments |
| `src/wav.cpp` | WAV reading (chunk walking, little-endian, all sample formats) and writing |
| `src/mp3.cpp` | The frame loop around minimp3, plus skipping ID3 tags |
| `src/audio.cpp` | Format detection by magic bytes, `to_mono`, `resample`, `load_audio` |
| `tools/beatgrid_info.cpp` | The `beatgrid-info` command |
| `third_party/minimp3/` | The MP3 frame decoder (public domain), compiled **without** our strict warnings |
| `tests/signals.hpp` | Test helpers: perfect sine waves, loudness (RMS), a simple pitch meter, a byte-by-byte WAV builder |
| `tests/test_*.cpp` | 24 tests for this step |
| `tests/data/` | The 1-second 440 Hz MP3 test tone and the script that made it |

---

## 7. Try it yourself

```bash
cd ~/Desktop/recruiting/projects/beatgrid
cmake --preset dev && cmake --build --preset dev && ctest --preset dev

# See what Beatgrid sees, and HEAR what it hears:
./build/dev/beatgrid-info tests/audio/slow-pulp-falling-apart.mp3 tests/audio/heard.wav
open tests/audio/heard.wav           # mono, a little less sparkly: the top half of the frequencies is gone
xxd -l 48 tests/audio/heard.wav      # the header from section 2, on your own file
```

**Break it on purpose** to see the tests catch it. Make one change, rebuild, run `ctest --preset dev`, then undo it:
1. In `src/wav.cpp`, delete the line `if (v & 0x800000) v -= 0x1000000;`. The 24-bit test fails: −1.0 comes out as about +1.0.
2. In `src/audio.cpp`, change `std::min(1.0, ratio)` to `1.0`, which skips the anti-aliasing stretch. The "removes frequencies" test fails: the 15 kHz tone leaks through as 7,050 Hz.
3. In `src/wav.cpp`, delete `+ (declared & 1u)`. The odd-sized-chunk test fails: the reader loses its place by one byte.

---

## 8. Explain it back

Answer in your own words. Short is fine.

**Basics**
1. What are a sample, a frame and the sample rate? How many samples does a 10-second stereo song at 44.1 kHz have?
2. What's the highest frequency a 22,050 Hz signal can hold, and why?
3. The bytes `44 ac 00 00` are a little-endian number. What number is it?

**The WAV reader**

4. Why is the reader a loop over chunks instead of reading fixed positions?
5. Why does 24-bit audio need "sign extension"?

**MP3**

6. What's a frame sync, and why are ID3 sizes stored in "syncsafe" form?

**Resampling** (the most important one)

7. Why can't we just keep every other sample? What would happen to a 15,000 Hz cymbal, and why would that hurt key detection?
8. Why is the sinc filter stretched when lowering the sample rate, but not when raising it?
