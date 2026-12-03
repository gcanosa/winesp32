#!/bin/sh
# Generates the "latin" extension fonts: the glyphs beyond ASCII (accents, Latin Extended-A, typographic quotes,
# dashes, ellipsis, euro) at the sizes the UI uses. They are attached to LVGL's built-in fonts as `fallback`
# (ui::init_fonts), so ASCII and the LV_SYMBOL icons still come from the built-ins. Needs node (npx); the output is
# committed, so normal builds don't. Font: fonts/Montserrat-Medium.ttf (SIL OFL, fonts/OFL.txt).
set -e
cd "$(dirname "$0")/.."
RANGES=0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2020-0x2022,0x2026,0x2030,0x2039-0x203A,0x20AC,0x2122
OUT=components/ui_winamp/fonts
mkdir -p "$OUT"
for size in 10 12 16; do  # 10 and 12: Montserrat UI fonts; 10 and 16 also back the Unscii 8 and 16 readouts
    npx --yes lv_font_conv@1.5.3 --font fonts/Montserrat-Medium.ttf -r "$RANGES" --size "$size" --bpp 4 --no-compress \
        --format lvgl --lv-include lvgl.h --lv-font-name "font_latin_$size" -o "$OUT/font_latin_$size.c"
done
ls -l "$OUT"
