#!/usr/bin/env python3
"""Makes assets/boot_chime.mp3, the sound logo played under the boot splash (needs ffmpeg).

A five-note mallet-bell signature in E major, E5 B5 G#5 C#6, landing on E6 over an E major chord and a soft E2 bass,
with a short echo for room. Each bell: two slightly detuned sines (shimmer) plus a 2nd, 3rd and an inharmonic 4.2x
partial that fade fast (the strike), a 3 ms attack and an exponential decay. Rendered, then normalized so its peak
sits at PEAK_DB. ~2.8 s, stereo 96 kbps (~35 KB in the firmware).
"""
import os
import re
import subprocess
import tempfile

PEAK_DB = -1.0
LEN_S = 2.8
LAND = 0.60  # the landing note's start
NOTES = [  # (Hz, start s, decay per s, level, pan 0 = left .. 1 = right, attack per s)
    (659.26, 0.00, 5.0, 1.0, 0.40, 330), (987.77, 0.14, 5.0, 0.9, 0.60, 330),
    (830.61, 0.28, 5.0, 0.9, 0.45, 330), (1108.73, 0.42, 4.0, 0.9, 0.55, 330),
    (1318.51, LAND, 1.6, 1.1, 0.50, 330),                                       # the landing bell
    (329.63, LAND, 1.3, 0.55, 0.30, 330), (415.30, LAND, 1.3, 0.45, 0.70, 330),  # E major chord under it
    (493.88, LAND, 1.3, 0.45, 0.50, 330),
    (82.41, LAND - 0.02, 1.1, 1.3, 0.50, 40),                                    # E2 bass, a softer swell
]


def note(f, t0, decay, attack):
    t = f"(t-{t0})"
    env = f"gte(t,{t0})*(1-exp(-{attack}*{t}))*exp(-{decay}*{t})"
    tone = (f"(0.5*sin(2*PI*{f}*{t})+0.5*sin(2*PI*{f + 1.3}*{t})"
            f"+0.45*sin(4*PI*{f}*{t})*exp(-7*{t})+0.2*sin(6*PI*{f}*{t})*exp(-14*{t})"
            f"+0.25*sin(2*PI*{f * 4.2}*{t})*exp(-30*{t}))")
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
                    "-af", f"aecho=0.8:0.5:110|230:0.25|0.12,afade=t=out:st={LEN_S - 0.7}:d=0.7", wav], check=True)
    stats = subprocess.run(["ffmpeg", "-hide_banner", "-i", wav, "-af", "volumedetect", "-f", "null", "-"],
                           capture_output=True, text=True).stderr
    gain = PEAK_DB - float(re.search(r"max_volume: (-?[\d.]+) dB", stats).group(1))
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", wav, "-af", f"volume={gain:.2f}dB",
                    "-c:a", "libmp3lame", "-b:a", "96k", "-map_metadata", "-1", "-id3v2_version", "0", out], check=True)
print(out, os.path.getsize(out), "bytes")
