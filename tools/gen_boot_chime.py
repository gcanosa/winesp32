#!/usr/bin/env python3
"""Makes assets/boot_chime.mp3, the sound logo played under the boot splash, and assets/off_chime.pcm.z (the MP3 needs ffmpeg).

A 90s sound chip: a band-limited 25 % pulse wave, short notes, all between C4 and E5 plus one G5, strummed chords that
are each damped before the next. Chosen by ear on small speakers without a box, where soft, nearly pure tones sounded
distorted: whatever the speaker adds hides among this wave's own overtones.

Startup: C, D, then home on G, ~3.2 s. Keep app::BOOT_CHIME_MS at its length.
Power off: C down to G, ~1.9 s.

Both mono and compressed: the startup sound as MP3, the power-off one as packed PCM (it is mixed over the music).
"""
import array
import math
import os
import struct
import subprocess
import tempfile
import wave
import zlib

PEAK = 0.63  # -4 dBFS
STRUM = 0.07  # s between a chord's notes
# (start s, notes Hz)
CHORDS = [(0.0, [261.63, 329.63, 392.00]), (0.55, [293.66, 369.99, 440.00]), (1.1, [392.00, 493.88, 587.33, 783.99])]
LEN_S = 3.2
OFF_CHORDS = [(0.0, [659.25, 523.25, 392.00]), (0.55, [587.33, 493.88, 392.00])]
OFF_LEN_S = 1.9
OFF_RATE = 22050  # app::OFF_CHIME_RATE


def note(f, seconds, rate):
    harmonics = [(h, math.sin(math.pi * h * 0.25) / h) for h in range(1, int(4000 / f) + 1)]  # nothing above 4 kHz
    return [sum(a * math.cos(2 * math.pi * f * h * i / rate) for h, a in harmonics) * math.exp(-3 * i / rate)
            for i in range(int(seconds * rate))]


def synth(chords, length, rate):
    """16-bit mono samples."""
    out = [0.0] * int(length * rate)
    for c, (t0, notes) in enumerate(chords):
        stop = chords[c + 1][0] if c + 1 < len(chords) else length
        for j, f in enumerate(notes):
            start = t0 + j * STRUM
            a = int(start * rate)
            for i, x in enumerate(note(f, min(stop + 0.1, length) - start, rate)):
                t = (a + i) / rate
                attack = min(1, i / (0.0045 * rate))  # no click
                out[a + i] += x * attack * math.exp(-30 * max(0, t - stop)) * min(1, (length - t) / 0.5)
    gain = PEAK / max(map(abs, out))
    return array.array("h", (int(x * gain * 32767) for x in out))


def pack(samples, path):
    """u32 length + zlib of the second differences (16-bit, wrapping). The samples are first rounded to steps of 32
    (noise at -71 dBFS, under this square-ish wave inaudible), which halves what is left."""
    v = array.array("H", (max(-32768, min(32736, round(x / 32) * 32)) & 0xFFFF for x in samples))
    for _ in range(2):
        v = array.array("H", ((b - a) & 0xFFFF for a, b in zip([0, *v], v)))
    with open(path, "wb") as f:
        f.write(struct.pack("<I", 2 * len(v)) + zlib.compress(v.tobytes(), 9))
    print(path, os.path.getsize(path), "bytes")


def mp3(samples, rate, path):
    with tempfile.TemporaryDirectory() as tmp:
        wav = os.path.join(tmp, "chime.wav")
        with wave.open(wav, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(samples.tobytes())
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", wav, "-c:a", "libmp3lame", "-b:a", "64k",
                        "-map_metadata", "-1", "-id3v2_version", "0", path], check=True)
    print(path, os.path.getsize(path), "bytes")


assets = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets")
mp3(synth(CHORDS, LEN_S, 44100), 44100, os.path.join(assets, "boot_chime.mp3"))
pack(synth(OFF_CHORDS, OFF_LEN_S, OFF_RATE), os.path.join(assets, "off_chime.pcm.z"))
