#!/bin/sh
# Rebuilds the small test files in this folder. Needs python3 and lame (brew install lame).
# tone_440hz_stereo.mp3: 1 second of a 440 Hz sine (the note A4) at half volume, same in both
# channels, 44.1 kHz, 128 kbit/s. Tests check that decoding gives back exactly that.
set -e
cd "$(dirname "$0")"
python3 - <<'PY'
import math, struct, wave
rate, seconds, freq = 44100, 1.0, 440.0
with wave.open("tone_440hz_stereo.wav", "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
    frames = bytearray()
    for n in range(int(rate * seconds)):
        v = int(round(0.5 * 32767 * math.sin(2 * math.pi * freq * n / rate)))
        frames += struct.pack("<hh", v, v)
    w.writeframes(bytes(frames))
PY
lame --quiet -b 128 tone_440hz_stereo.wav tone_440hz_stereo.mp3
rm tone_440hz_stereo.wav
