#!/usr/bin/env python3
"""Makes assets/boot_chime.mp3, the sound logo played under the boot splash (needs ffmpeg).

A slow, warm rising arpeggio in D major, low (D3 up to C#5, nothing above), meant to feel hopeful rather than bright:
D3 A3 D4 E4 F#4 A4, then the major seventh C#5 hanging open, which resolves into a D major add9 chord (D3 A3 E4 F#4)
that swells under one D4 bell over a deep D2. Each note is a soft e-piano bell: two slightly detuned sines (shimmer)
plus a quickly fading 2nd and 3rd partial, a gentle attack and a long decay; the chord is a slow-attack pad. A low-pass
at 3.2 kHz keeps it from getting thin or shrill, a longer echo gives it room. Rendered, then normalized so its peak sits
at PEAK_DB. ~5.6 s, stereo 96 kbps (~67 KB in the firmware).
"""
import os
import re
import subprocess
import tempfile

PEAK_DB = -1.0
LEN_S = 5.6
LAND = 2.30  # the chord's start
NOTES = [  # (Hz, start s, decay per s, level, pan 0 = left .. 1 = right, attack per s)
    (146.83, 0.00, 2.0, 1.00, 0.40, 160), (220.00, 0.30, 2.0, 0.95, 0.55, 160),   # D3 A3
    (293.66, 0.60, 1.9, 0.95, 0.45, 160), (329.63, 0.90, 1.9, 0.85, 0.60, 160),   # D4 E4
    (369.99, 1.20, 1.8, 0.90, 0.45, 160), (440.00, 1.50, 1.7, 0.90, 0.55, 160),   # F#4 A4
    (554.37, 1.80, 1.5, 0.65, 0.50, 160),                                          # C#5, the open major seventh
    (293.66, LAND, 0.9, 1.10, 0.50, 160),                                          # the D4 bell it lands on
    (146.83, LAND, 0.55, 0.90, 0.35, 3.0), (220.00, LAND, 0.60, 0.80, 0.65, 3.0),  # pad: D3 A3
    (329.63, LAND, 0.60, 0.50, 0.40, 3.0), (369.99, LAND, 0.60, 0.65, 0.60, 3.0),  # E4 (the 9th) F#4
    (73.42, LAND - 0.02, 0.50, 1.40, 0.50, 40),                                    # D2 bass, a soft swell
]


def note(f, t0, decay, attack):
    t = f"(t-{t0})"
    env = f"gte(t,{t0})*(1-exp(-{attack}*{t}))*exp(-{decay}*{t})"
    tone = (f"(0.5*sin(2*PI*{f}*{t})+0.5*sin(2*PI*{f + 0.9}*{t})"
            f"+0.30*sin(4*PI*{f}*{t})*exp(-5*{t})+0.10*sin(6*PI*{f}*{t})*exp(-9*{t}))")
    return f"{env}*{tone}"


def channel(right):
    return "+".join(f"{lvl * 2 * (pan if right else 1 - pan):.3f}*{note(f, t0, d, a)}"
                    for f, t0, d, lvl, pan, a in NOTES)


root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
out = os.path.join(root, "assets", "boot_chime.mp3")
with tempfile.TemporaryDirectory() as tmp:
    wav = os.path.join(tmp, "chime.wav")
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi",
                    # quoted: the commas inside aren't filter breaks
                    "-i", f"aevalsrc='0.1*({channel(False)})|0.1*({channel(True)})':s=44100:d={LEN_S}",
                    "-af", f"lowpass=f=3200,aecho=0.8:0.6:140|300:0.28|0.16,afade=t=out:st={LEN_S - 1.2}:d=1.2", wav], check=True)
    stats = subprocess.run(["ffmpeg", "-hide_banner", "-i", wav, "-af", "volumedetect", "-f", "null", "-"],
                           capture_output=True, text=True).stderr
    gain = PEAK_DB - float(re.search(r"max_volume: (-?[\d.]+) dB", stats).group(1))
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", wav, "-af", f"volume={gain:.2f}dB",
                    "-c:a", "libmp3lame", "-b:a", "96k", "-map_metadata", "-1", "-id3v2_version", "0", out], check=True)
print(out, os.path.getsize(out), "bytes")
