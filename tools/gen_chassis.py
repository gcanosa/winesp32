#!/usr/bin/env python3
"""Renders the metallic chassis texture (480x320, RGB565 little endian) every screen uses as its background:
a lit plate that darkens toward its rim (like a cylindrical brushed-metal faceplate), faint mottling, brushed
streaks and a little grain. Stdlib only; the seed is fixed so the output is reproducible. Stored zlib-packed (the grain
keeps it at ~62 KB instead of 300); window() in theme.cpp unpacks it into PSRAM once.
    tools/gen_chassis.py        -> components/ui_retro/images/chassis.rgb565.z (committed, embedded by CMake)
"""
import math
import os
import random
import struct
import zlib

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'components', 'ui_retro', 'images', 'chassis.rgb565.z')
W, H = 480, 320
SHEEN = 0.12      # leftover mottling on top of the plate shading, about +-SHEEN/2 of the brightness
ANGLE = math.radians(-28)
LIT = (0x32, 0x32, 0x4E)  # the lit middle of the plate: a notch lighter than CHASSIS, the edges fall to CHASSIS_DK and below
# Brightness across the plate (0..1 of the way from the left edge), measured from the reference faceplate: dark rim, a quick
# climb, a broad lit plateau, a slower fall on the right. Pairs of (position, factor), linearly interpolated.
PROFILE_X = [(0.0, 0.50), (0.08, 0.66), (0.20, 0.84), (0.35, 0.97), (0.5, 1.0), (0.78, 0.97), (0.92, 0.85), (1.0, 0.70)]


def profile(u):
    for (u0, f0), (u1, f1) in zip(PROFILE_X, PROFILE_X[1:]):
        if u <= u1:
            return f0 + (f1 - f0) * (u - u0) / (u1 - u0)
    return PROFILE_X[-1][1]


def lattice(rng, nx, ny):
    return [[rng.random() for _ in range(nx + 2)] for _ in range(ny + 2)]


def value_noise(g, u, v):
    i, j = int(u), int(v)
    fu, fv = u - i, v - j
    fu, fv = fu * fu * (3 - 2 * fu), fv * fv * (3 - 2 * fv)
    top = g[j][i] * (1 - fu) + g[j][i + 1] * fu
    bot = g[j + 1][i] * (1 - fu) + g[j + 1][i + 1] * fu
    return top * (1 - fv) + bot * fv


def main():
    rng = random.Random(1996)
    # (grid, cell length along the sheen direction, cell length across it, weight)
    octaves = [(lattice(rng, 40, 40), 190, 70, 0.55), (lattice(rng, 60, 60), 95, 38, 0.30), (lattice(rng, 90, 90), 45, 16, 0.15)]
    ca, sa = math.cos(ANGLE), math.sin(ANGLE)
    streak = [rng.uniform(-1, 1) for _ in range(H)]
    out = bytearray()
    for y in range(H):
        t = y / (H - 1)
        rim = min(1.0, min(y, H - 1 - y) / 14)  # a soft shadow along the top and bottom edges
        vert = 1.04 - 0.10 * t - 0.12 * (1 - rim) ** 2
        for x in range(W):
            lit = profile(x / (W - 1)) * vert
            along, across = x * ca + y * sa + 400, -x * sa + y * ca + 400
            s = sum(w * value_noise(g, along / la, across / lc) for g, la, lc, w in octaves) - 0.5
            f = lit * (1 + SHEEN * s + 0.006 * streak[y])
            px = []
            for c in range(3):
                v = LIT[c] * f * (1 + 0.05 * (f - 0.8) * (c == 2))  # a touch more blue where lit
                v += rng.uniform(-1.5, 1.5) * (1 if c == 1 else 2)  # grain; also dithers the 565 steps
                px.append(max(0, min(255, round(v))))
            out += struct.pack('<H', (px[0] >> 3) << 11 | (px[1] >> 2) << 5 | px[2] >> 3)
    with open(OUT, 'wb') as f:
        f.write(zlib.compress(out, 9))
    print(f'{OUT}: {len(out)} bytes, {os.path.getsize(OUT)} packed')


if __name__ == '__main__':
    main()
