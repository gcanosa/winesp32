#!/bin/sh
# Generates the fallback fonts for text beyond ASCII (accents, Latin Extended-A, typographic quotes, dashes, ellipsis,
# euro). ui::init_fonts() attaches them to LVGL's built-in fonts as `fallback`, so ASCII and the LV_SYMBOL icons still
# come from the built-ins. Needs node (npx); the output is committed, so normal builds don't.
#   font_pixel_10/12: Fusion Pixel's Latin and Cyrillic (SIL OFL, fonts/fusion-pixel/), the UI's labels and buttons.
#   font_latin_10/12/16/24: Montserrat-Medium (SIL OFL, fonts/OFL.txt), behind the Montserrat UI fonts
#   font_unscii_latin_8/16: unscii-8 (public domain, viznut.fi/unscii), behind the Unscii readouts. Same source and
#                           options LVGL used for lv_font_unscii_8/16 (16 is unscii-8 doubled), so the pixels match.
#                           Unscii lacks a few glyphs (single guillemets); those chain on to font_latin_*. Also three
#                           CP437 pixel marks for list columns (LV_SYMBOL_* aren't in Unscii): check, play, heart.
#   Cyrillic in all of them (Greek only in unscii: Montserrat has none).
#   font_cjk_12: Fusion Pixel 12 px (SIL OFL, fonts/fusion-pixel/), the last fallback behind font_latin_*: common Chinese
#                (GB2312 + Big5 level 1), Japanese (JIS X 0208 kanji, kana), Korean (KS X 1001 Hangul), CJK punctuation,
#                fullwidth forms, Greek and ASCII (for the code rain saver, matching the katakana), ~13k glyphs, ~310 KB.
#                Downloaded once into a cache (needs curl, python3).
#                Rollback-able: drop it (and its --lv-fallback) if flash gets short.
set -e
cd "$(dirname "$0")/.."
LATIN=0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2020-0x2022,0x2026,0x2030,0x20AC,0x2122
OUT=components/ui_retro/fonts
mkdir -p "$OUT"
FPF_VER=2026.11.10
CACHE=${TMPDIR:-/tmp}/winesp32_fonts
CJK_FONT=$CACHE/fusion-pixel-12px-proportional-zh_hans.ttf.woff
for size in 10 12; do
    [ -f "$CACHE/fusion-pixel-${size}px-proportional-latin.ttf.woff" ] && continue
    mkdir -p "$CACHE"
    curl -sfL -o "$CACHE/fpf.zip" "https://github.com/TakWolf/fusion-pixel-font/releases/download/$FPF_VER/fusion-pixel-font-${size}px-proportional-ttf.woff-v$FPF_VER.zip"
    unzip -o -q "$CACHE/fpf.zip" -d "$CACHE"
done
CJK_CHARS=$(python3 -c '
s = set()
for enc, rows, cols in [("gb2312", (0xB0, 0xF7), (0xA1, 0xFE)), ("big5", (0xA4, 0xC6), (0x40, 0xFE)),
                        ("euc_jp", (0xB0, 0xF4), (0xA1, 0xFE)), ("euc_kr", (0xB0, 0xC8), (0xA1, 0xFE))]:
    for a in range(rows[0], rows[1] + 1):
        for b in range(cols[0], cols[1] + 1):
            try: s.add(bytes([a, b]).decode(enc))
            except UnicodeDecodeError: pass
for lo, hi in [(0x21, 0x7E), (0x3000, 0x303F), (0x3040, 0x30FF), (0x3131, 0x318E), (0xFF00, 0xFFEF), (0x370, 0x3FF)]:
    s.update(map(chr, range(lo, hi + 1)))
print("".join(sorted(c for c in s if len(c) == 1 and c.isprintable())), end="")')
conv() { npx --yes lv_font_conv@1.5.3 --format lvgl --lv-include lvgl.h --no-compress "$@"; }
# No euro sign or single guillemets in it, and the converter stops at a range with nothing in it.
for size in 10 12; do
    conv --font "$CACHE/fusion-pixel-${size}px-proportional-latin.ttf.woff" -r "0x20-0x7E,$(echo "$LATIN" | sed 's/,0x20AC//'),0x400-0x4FF" \
        --size "$size" --bpp 1 --no-prefilter --lv-font-name "font_pixel_$size" -o "$OUT/font_pixel_$size.c"
done
for size in 10 12 16 24; do
    conv --font fonts/Montserrat-Medium.ttf -r "$LATIN,0x2039-0x203A,0x400-0x4FF" --size "$size" --bpp 4 \
        --lv-fallback font_cjk_12 --lv-font-name "font_latin_$size" -o "$OUT/font_latin_$size.c"
done
for size in 8 16; do
    fallback=font_latin_$([ "$size" = 8 ] && echo 10 || echo 16)
    conv --font fonts/unscii-8.ttf -r "$LATIN,0x221A,0x25BA,0x2665,0x370-0x3FF,0x400-0x4FF" --size "$size" --bpp 1 --no-prefilter --force-fast-kern-format \
        --lv-fallback "$fallback" --lv-font-name "font_unscii_latin_$size" -o "$OUT/font_unscii_latin_$size.c"
done
conv --font "$CJK_FONT" --symbols "$CJK_CHARS" --size 12 --bpp 1 --no-prefilter --lv-font-name font_cjk_12 -o "$OUT/font_cjk_12.c"
# Clock skins (flip cards, nixie tubes): digits, colon and dash only, Montserrat-Medium.
conv --font fonts/Montserrat-Medium.ttf -r 0x2D,0x30-0x3A --size 120 --bpp 4 --lv-font-name font_clock_120 -o "$OUT/font_clock_120.c"
# Player icons LVGL's symbol set lacks: heart (favorite, U+F004) and moon (sleep, U+F186), from the same FontAwesome 5
# Free file LVGL builds its LV_SYMBOL_* from (SIL OFL 1.1), so they look like the other transport symbols.
conv --font managed_components/lvgl__lvgl/scripts/generators/built_in_font/FontAwesome5-Solid+Brands+Regular.woff \
    -r 0xF004,0xF186 --size 14 --bpp 4 --lv-font-name font_icons_14 -o "$OUT/font_icons_14.c"
ls -l "$OUT"
