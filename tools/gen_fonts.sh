#!/bin/sh
# Generates the fallback fonts for text beyond ASCII (accents, Latin Extended-A, typographic quotes, dashes, ellipsis,
# euro). ui::init_fonts() attaches them to LVGL's built-in fonts as `fallback`, so ASCII and the LV_SYMBOL icons still
# come from the built-ins. Needs node (npx); the output is committed, so normal builds don't.
#   font_latin_10/12/16:   Montserrat-Medium (SIL OFL, fonts/OFL.txt), behind the Montserrat UI fonts
#   font_unscii_latin_8/16: unscii-8 (public domain, viznut.fi/unscii), behind the Unscii readouts. Same source and
#                           options LVGL used for lv_font_unscii_8/16 (16 is unscii-8 doubled), so the pixels match.
#                           Unscii lacks a few glyphs (single guillemets); those chain on to font_latin_*. Also three
#                           CP437 pixel marks for list columns (LV_SYMBOL_* aren't in Unscii): check, play, heart.
set -e
cd "$(dirname "$0")/.."
LATIN=0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2020-0x2022,0x2026,0x2030,0x20AC,0x2122
OUT=components/ui_retro/fonts
mkdir -p "$OUT"
conv() { npx --yes lv_font_conv@1.5.3 --format lvgl --lv-include lvgl.h --no-compress "$@"; }
for size in 10 12 16; do
    conv --font fonts/Montserrat-Medium.ttf -r "$LATIN,0x2039-0x203A" --size "$size" --bpp 4 \
        --lv-font-name "font_latin_$size" -o "$OUT/font_latin_$size.c"
done
for size in 8 16; do
    fallback=font_latin_$([ "$size" = 8 ] && echo 10 || echo 16)
    conv --font fonts/unscii-8.ttf -r "$LATIN,0x221A,0x25BA,0x2665" --size "$size" --bpp 1 --no-prefilter --force-fast-kern-format \
        --lv-fallback "$fallback" --lv-font-name "font_unscii_latin_$size" -o "$OUT/font_unscii_latin_$size.c"
done
# Clock skins (flip cards, nixie tubes): digits, colon and dash only, Montserrat-Medium.
conv --font fonts/Montserrat-Medium.ttf -r 0x2D,0x30-0x3A --size 120 --bpp 4 --lv-font-name font_clock_120 -o "$OUT/font_clock_120.c"
# Player icons LVGL's symbol set lacks: heart (favorite, U+F004) and moon (sleep, U+F186), from the same FontAwesome 5
# Free file LVGL builds its LV_SYMBOL_* from (SIL OFL 1.1), so they look like the other transport symbols.
conv --font managed_components/lvgl__lvgl/scripts/generators/built_in_font/FontAwesome5-Solid+Brands+Regular.woff \
    -r 0xF004,0xF186 --size 14 --bpp 4 --lv-font-name font_icons_14 -o "$OUT/font_icons_14.c"
ls -l "$OUT"
