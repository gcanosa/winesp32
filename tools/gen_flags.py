#!/usr/bin/env python3
"""Generates components/ui_winamp/countries.cpp: a 16 px tall pixel-art flag and the English and Spanish name of
every ISO 3166-1 alpha-2 country, from flagcdn.com (flag images are public domain). Needs network; the output is
committed, so normal builds don't. Stdlib only (own PNG decoder).

Each flag is downsampled by area average, then snapped to its own palette (the main colors of the full-size image),
so stripes stay crisp and colors exact. Encoding: palette as RGB triples, then runs, one byte each:
high nibble = palette index (0 = transparent), low nibble = run length - 1. Rows are FLAG_H runs summing to the width.
"""
import json
import struct
import sys
import urllib.request
import zlib
from pathlib import Path

LANGS = ["en", "es"]  # same order as app::LANGUAGES
FLAG_H = 16
MAX_W = 32
SRC = "https://flagcdn.com"
CACHE = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/tmp/winesp32_flags")
OUT = Path(__file__).resolve().parent.parent / "components/ui_winamp/countries.cpp"


def fetch(path):
    f = CACHE / path.replace("/", "_")
    if not f.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        req = urllib.request.Request(f"{SRC}/{path}", headers={"User-Agent": "flag-generator"})
        f.write_bytes(urllib.request.urlopen(req, timeout=30).read())
    return f.read_bytes()


def decode_png(data):
    """-> (w, h, rows of (r, g, b, a)). Non-interlaced, 8-bit RGB/RGBA/gray or 1-8 bit palette."""
    pos, chunks, idat = 8, {}, b""
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IDAT":
            idat += body
        else:
            chunks[kind] = body
        pos += 12 + n
    w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", chunks[b"IHDR"])
    assert interlace == 0, "interlaced PNG"
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    bpp = max(1, channels * depth // 8)
    stride = (w * channels * depth + 7) // 8
    raw, prev, out, p = zlib.decompress(idat), bytearray(stride), [], 0
    plte = chunks.get(b"PLTE", b"")
    trns = chunks.get(b"tRNS", b"")
    for _ in range(h):
        ftype, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if ftype == 1: line[i] = (line[i] + a) & 255
            elif ftype == 2: line[i] = (line[i] + b) & 255
            elif ftype == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif ftype == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        row = []
        for x in range(w):
            if ctype == 3:
                bit = x * depth
                idx = (line[bit // 8] >> (8 - depth - bit % 8)) & ((1 << depth) - 1)
                row.append(tuple(plte[idx * 3:idx * 3 + 3]) + (trns[idx] if idx < len(trns) else 255,))
            elif ctype == 2: row.append(tuple(line[x * 3:x * 3 + 3]) + (255,))
            elif ctype == 6: row.append(tuple(line[x * 4:x * 4 + 4]))
            elif ctype == 0: row.append((line[x],) * 3 + (255,))
            else: row.append((line[x * 2],) * 3 + (line[x * 2 + 1],))
        out.append(row)
    return w, h, out


def dist(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b))


def pixelate(w, h, px):
    tw = max(8, min(MAX_W, round(FLAG_H * w / h)))
    counts = {}
    for row in px:
        for c in row:
            if c[3] >= 128: counts[c[:3]] = counts.get(c[:3], 0) + 1
    palette = []  # main colors, most frequent first; near-duplicates (antialiasing) merged
    for c, n in sorted(counts.items(), key=lambda kv: -kv[1]):
        if n < w * h * 0.004 or len(palette) == 15: break
        if all(dist(c, p) > 1200 for p in palette): palette.append(c)
    grid = []
    for ty in range(FLAG_H):
        y0, y1 = ty * h // FLAG_H, max(ty * h // FLAG_H + 1, (ty + 1) * h // FLAG_H)
        row = []
        for tx in range(tw):
            x0, x1 = tx * w // tw, max(tx * w // tw + 1, (tx + 1) * w // tw)
            cells = [px[y][x] for y in range(y0, y1) for x in range(x0, x1)]
            alpha = sum(c[3] for c in cells) / len(cells)
            if alpha < 128:
                row.append(0)
                continue
            avg = tuple(sum(c[i] * c[3] for c in cells) / max(1, sum(c[3] for c in cells)) for i in range(3))
            row.append(1 + min(range(len(palette)), key=lambda i: dist(avg, palette[i])))
        grid.append(row)
    return tw, palette, grid


def encode(palette, grid):
    out = bytearray(b for c in palette for b in c)
    for row in grid:
        x = 0
        while x < len(row):
            n = 1
            while x + n < len(row) and row[x + n] == row[x] and n < 16: n += 1
            out.append(row[x] << 4 | (n - 1))
            x += n
    return out


def c_str(s):
    """C string literal; a hex escape ends the literal piece, so a following hex-digit letter can't join it."""
    out, escaped = '"', False
    for ch in s:
        if 32 <= ord(ch) < 127 and ch not in '"\\':
            out += ('" "' if escaped and ch in "0123456789abcdefABCDEF" else "") + ch
            escaped = False
        else:
            out += "".join(f"\\x{b:02X}" for b in ch.encode())
            escaped = True
    return out + '"'


def main():
    names = [json.loads(fetch(f"{lang}/codes.json")) for lang in LANGS]
    codes = sorted(c for c in names[0] if len(c) == 2)
    blob, rows = bytearray(), []
    for cc in codes:
        w, h, px = decode_png(fetch(f"w160/{cc}.png"))
        tw, palette, grid = pixelate(w, h, px)
        rows.append(f'    {{"{cc.upper()}", {tw}, {len(palette)}, {len(blob)}, {{{", ".join(c_str(n[cc]) for n in names)}}}}},')
        blob += encode(palette, grid)
    data = ",".join(f"{'' if i % 24 else chr(10) + '    '}0x{b:02X}" for i, b in enumerate(blob))
    OUT.write_text(f"""// Generated by tools/gen_flags.py from flagcdn.com (public-domain flag images). Do not edit.
#include "countries.h"

namespace ui {{
namespace {{

const uint8_t FLAG_DATA[] = {{{data}
}};

}}  // namespace

const Country COUNTRIES[] = {{
{chr(10).join(rows)}
}};
const size_t COUNTRY_COUNT = sizeof COUNTRIES / sizeof COUNTRIES[0];
const uint8_t *const FLAG_BLOB = FLAG_DATA;

}}  // namespace ui
""")
    print(f"{len(codes)} countries, {len(blob)} bytes of flags -> {OUT}")


main()
