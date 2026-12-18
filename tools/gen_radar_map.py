#!/usr/bin/env python3
"""Packs Natural Earth coastlines and country borders (public domain) for the weather radar's map.

usage: gen_radar_map.py [out.z] [source dir with the two .geojson files, else downloaded]

Output: u32 unzipped length, then zlib: per layer (coast, borders) u32 line count, then per line u16 point count and
(lon, lat) pairs in 1/100 degree, each the delta from the point before (the first from 0, 0) as a zigzag varint.
Little-endian.
"""
import json, struct, sys, urllib.request, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
URL = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/"
LAYERS = ("ne_10m_coastline", "ne_10m_admin_0_boundary_lines_land")
TOLERANCE = 2.0  # units of 0.01 degree; a radar pixel is about 1.1
MIN_SIZE = 5     # lines (small islands) smaller than this both ways are dropped
SOUTH = -6000    # lines wholly south of this are dropped: no radar in Antarctica


def simplify(p):
    """Douglas-Peucker, without recursion."""
    keep = {0, len(p) - 1}
    todo = [(0, len(p) - 1)]
    while todo:
        a, b = todo.pop()
        if b - a < 2:
            continue
        (ax, ay), (bx, by) = p[a], p[b]
        dx, dy = bx - ax, by - ay
        length = (dx * dx + dy * dy) ** 0.5
        if length:
            dist = lambda i: abs(dy * (p[i][0] - ax) - dx * (p[i][1] - ay)) / length
        else:  # a ring: distance from the shared end
            dist = lambda i: ((p[i][0] - ax) ** 2 + (p[i][1] - ay) ** 2) ** 0.5
        far = max(range(a + 1, b), key=dist)
        if dist(far) > TOLERANCE:
            keep.add(far)
            todo += [(a, far), (far, b)]
    return [p[i] for i in sorted(keep)]


def varint(v):
    u, out = (v << 1) ^ (v >> 31), bytearray()
    while u > 127:
        out.append(u & 127 | 128)
        u >>= 7
    out.append(u)
    return out


def layer(features):
    lines = []
    for f in features:
        g = f["geometry"]
        for part in g["coordinates"] if g["type"] == "MultiLineString" else [g["coordinates"]]:
            p = [(round(c[0] * 100), round(c[1] * 100)) for c in part]
            xs, ys = [x for x, _ in p], [y for _, y in p]
            if max(ys) < SOUTH or (max(xs) - min(xs) < MIN_SIZE and max(ys) - min(ys) < MIN_SIZE):
                continue
            p = simplify(p)
            for at in range(0, len(p) - 1, 60000):  # a u16 count
                lines.append(p[at:at + 60001])
    out = bytearray(struct.pack("<I", len(lines)))
    for p in lines:
        out += struct.pack("<H", len(p))
        px = py = 0
        for x, y in p:
            out += varint(x - px) + varint(y - py)
            px, py = x, y
    return out, sum(map(len, lines))


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "components/ui_retro/images/radar_map.bin.z")
    raw = bytearray()
    for name in LAYERS:
        if len(sys.argv) > 2:
            data = (Path(sys.argv[2]) / f"{name}.json").read_bytes()
        else:
            data = urllib.request.urlopen(URL + name + ".geojson", timeout=60).read()
        packed, points = layer(json.loads(data)["features"])
        print(f"{name}: {points} points")
        raw += packed
    z = zlib.compress(bytes(raw), 9)
    out.write_bytes(struct.pack("<I", len(raw)) + z)
    print(f"{out.name}: {len(raw)} bytes, {len(z)} packed")


if __name__ == "__main__":
    main()
