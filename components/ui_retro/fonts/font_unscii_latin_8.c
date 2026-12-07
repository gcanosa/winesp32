/*******************************************************************************
 * Size: 8 px
 * Bpp: 1
 * Opts: --format lvgl --lv-include lvgl.h --no-compress --font fonts/unscii-8.ttf -r 0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2020-0x2022,0x2026,0x2030,0x20AC,0x2122,0x221A,0x25BA,0x2665,0x370-0x3FF,0x400-0x4FF --size 8 --bpp 1 --no-prefilter --force-fast-kern-format --lv-fallback font_latin_10 --lv-font-name font_unscii_latin_8 -o components/ui_retro/fonts/font_unscii_latin_8.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef FONT_UNSCII_LATIN_8
#define FONT_UNSCII_LATIN_8 1
#endif

#if FONT_UNSCII_LATIN_8

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+00A0 " " */
    0x0,

    /* U+00A1 "¡" */
    0xcf, 0xfc,

    /* U+00A2 "¢" */
    0x18, 0xff, 0x66, 0xc7, 0xe3, 0x0,

    /* U+00A3 "£" */
    0x38, 0xd9, 0x87, 0x86, 0xc, 0xff, 0x0,

    /* U+00A4 "¤" */
    0xcd, 0xec, 0xde, 0xcc,

    /* U+00A5 "¥" */
    0xc3, 0x66, 0x3c, 0x18, 0x3c, 0x18, 0x18,

    /* U+00A6 "¦" */
    0xfc, 0xfc,

    /* U+00A7 "§" */
    0x7b, 0x7, 0xb3, 0xcd, 0xe0, 0xde,

    /* U+00A8 "¨" */
    0xcc,

    /* U+00A9 "©" */
    0x7e, 0x81, 0x9d, 0xb1, 0xb1, 0x9d, 0x81, 0x7e,

    /* U+00AA "ª" */
    0x7b, 0x6d, 0x9f, 0x3, 0xf0,

    /* U+00AB "«" */
    0x33, 0x66, 0xcc, 0x66, 0x33,

    /* U+00AC "¬" */
    0xfc, 0x30, 0xc0,

    /* U+00AD "­" */
    0xf0,

    /* U+00AE "®" */
    0x7e, 0x81, 0xb9, 0xa5, 0xb9, 0xa5, 0x81, 0x7e,

    /* U+00AF "¯" */
    0xfc,

    /* U+00B0 "°" */
    0x7b, 0x37, 0x80,

    /* U+00B1 "±" */
    0x30, 0xcf, 0xcc, 0x30, 0xf, 0xc0,

    /* U+00B2 "²" */
    0xe3, 0x6c, 0xf0,

    /* U+00B3 "³" */
    0xf0, 0xcc, 0x3f, 0x0,

    /* U+00B4 "´" */
    0x36, 0xc0,

    /* U+00B5 "µ" */
    0x66, 0xcd, 0x9b, 0xe6, 0x18, 0x0,

    /* U+00B6 "¶" */
    0x7f, 0xdf, 0x5d, 0x34, 0xd3, 0x40,

    /* U+00B7 "·" */
    0xc0,

    /* U+00B8 "¸" */
    0x70,

    /* U+00B9 "¹" */
    0x7d, 0xb6,

    /* U+00BA "º" */
    0x76, 0xf6, 0xe0, 0x7c,

    /* U+00BB "»" */
    0xcc, 0x66, 0x33, 0x66, 0xcc,

    /* U+00BC "¼" */
    0x40, 0xc6, 0x4c, 0x5a, 0x36, 0x6a, 0xcf, 0x2,

    /* U+00BD "½" */
    0x40, 0xc6, 0x4c, 0x5e, 0x33, 0x66, 0xcc, 0xf,

    /* U+00BE "¾" */
    0xc0, 0x26, 0x6c, 0x3a, 0xf6, 0x6a, 0xcf, 0x2,

    /* U+00BF "¿" */
    0x30, 0x3, 0x18, 0xc3, 0x37, 0x80,

    /* U+00C0 "À" */
    0xe0, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+00C1 "Á" */
    0x1c, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+00C2 "Â" */
    0x33, 0x30, 0x1e, 0xcf, 0xfc, 0xc0,

    /* U+00C3 "Ã" */
    0x77, 0xb8, 0x1, 0xe6, 0x6f, 0xd9, 0x80,

    /* U+00C4 "Ä" */
    0xcc, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+00C5 "Å" */
    0x30, 0xc0, 0x1e, 0xcf, 0xfc, 0xc0,

    /* U+00C6 "Æ" */
    0x3f, 0x6c, 0xcc, 0xfe, 0xcc, 0xcc, 0xcf,

    /* U+00C7 "Ç" */
    0x7b, 0x3c, 0x30, 0xc3, 0x37, 0x8c,

    /* U+00C8 "È" */
    0x70, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+00C9 "É" */
    0xe, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+00CA "Ê" */
    0x18, 0xcc, 0x7, 0xff, 0x18, 0x3f, 0x80,

    /* U+00CB "Ë" */
    0x66, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+00CC "Ì" */
    0xe0, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+00CD "Í" */
    0x1c, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+00CE "Î" */
    0x33, 0x30, 0x3f, 0x30, 0xcf, 0xc0,

    /* U+00CF "Ï" */
    0xcc, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+00D0 "Ð" */
    0x78, 0xd9, 0x9f, 0xb6, 0x6d, 0x9e, 0x0,

    /* U+00D1 "Ñ" */
    0x77, 0xb8, 0x6, 0x3f, 0x7b, 0xf1, 0x80,

    /* U+00D2 "Ò" */
    0x70, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00D3 "Ó" */
    0xe, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00D4 "Ô" */
    0x18, 0xcc, 0x3, 0xec, 0x78, 0xdf, 0x0,

    /* U+00D5 "Õ" */
    0x77, 0xb8, 0x3, 0xec, 0x78, 0xdf, 0x0,

    /* U+00D6 "Ö" */
    0x66, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00D7 "×" */
    0xc6, 0xd8, 0xe3, 0x6c, 0x60,

    /* U+00D8 "Ø" */
    0x7f, 0x3d, 0xff, 0xef, 0x3f, 0x80,

    /* U+00D9 "Ù" */
    0x70, 0x3, 0x1e, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00DA "Ú" */
    0xe, 0x3, 0x1e, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00DB "Û" */
    0x18, 0xcc, 0x6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00DC "Ü" */
    0x66, 0x3, 0x1e, 0x3c, 0x78, 0xdf, 0x0,

    /* U+00DD "Ý" */
    0x1c, 0xc, 0xf3, 0x78, 0xc3, 0x0,

    /* U+00DE "Þ" */
    0xc1, 0x83, 0xf6, 0x3f, 0xd8, 0x30, 0x0,

    /* U+00DF "ß" */
    0x7b, 0x3c, 0xf6, 0xcf, 0x3d, 0x80,

    /* U+00E0 "à" */
    0xe0, 0x7, 0x83, 0x7f, 0x37, 0xc0,

    /* U+00E1 "á" */
    0x1c, 0x7, 0x83, 0x7f, 0x37, 0xc0,

    /* U+00E2 "â" */
    0x18, 0xcc, 0x1, 0xf6, 0x78, 0xdf, 0x80,

    /* U+00E3 "ã" */
    0x77, 0xb8, 0x1, 0xf6, 0x78, 0xdf, 0x80,

    /* U+00E4 "ä" */
    0xcc, 0x7, 0x83, 0x7f, 0x37, 0xc0,

    /* U+00E5 "å" */
    0x18, 0x30, 0x1, 0xf6, 0x78, 0xdf, 0x80,

    /* U+00E6 "æ" */
    0x7e, 0x1b, 0x7f, 0xd8, 0x77,

    /* U+00E7 "ç" */
    0x7e, 0x31, 0x87, 0x98,

    /* U+00E8 "è" */
    0xe0, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+00E9 "é" */
    0x1c, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+00EA "ê" */
    0x33, 0x30, 0x1e, 0xff, 0x7, 0x80,

    /* U+00EB "ë" */
    0xcc, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+00EC "ì" */
    0xe0, 0x1c, 0x63, 0x19, 0xe0,

    /* U+00ED "í" */
    0x38, 0x38, 0xc6, 0x33, 0xc0,

    /* U+00EE "î" */
    0x33, 0x30, 0x1c, 0x30, 0xc7, 0x80,

    /* U+00EF "ï" */
    0xcc, 0x7, 0xc, 0x30, 0xc7, 0x80,

    /* U+00F0 "ð" */
    0xc, 0x7c, 0x33, 0xec, 0xd9, 0x9e, 0x0,

    /* U+00F1 "ñ" */
    0x77, 0xb8, 0x3, 0xe6, 0x6c, 0xd9, 0x80,

    /* U+00F2 "ò" */
    0xe0, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+00F3 "ó" */
    0x1c, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+00F4 "ô" */
    0x33, 0x30, 0x1e, 0xcf, 0x37, 0x80,

    /* U+00F5 "õ" */
    0x77, 0xb8, 0x1, 0xe6, 0x6c, 0xcf, 0x0,

    /* U+00F6 "ö" */
    0xcc, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+00F7 "÷" */
    0x30, 0xc0, 0x3f, 0x0, 0xc3, 0x0,

    /* U+00F8 "ø" */
    0x2, 0xfb, 0x3e, 0xbe, 0x6f, 0xa0, 0x0,

    /* U+00F9 "ù" */
    0xe0, 0xc, 0xf3, 0xcf, 0x37, 0xc0,

    /* U+00FA "ú" */
    0x1c, 0xc, 0xf3, 0xcf, 0x37, 0xc0,

    /* U+00FB "û" */
    0x33, 0x30, 0x33, 0xcf, 0x37, 0xc0,

    /* U+00FC "ü" */
    0xcc, 0xc, 0xf3, 0xcf, 0x37, 0xc0,

    /* U+00FD "ý" */
    0x1c, 0xc, 0xf3, 0xcd, 0xf0, 0xde,

    /* U+00FE "þ" */
    0xc3, 0xf, 0xb3, 0xcf, 0xec, 0x30,

    /* U+00FF "ÿ" */
    0xcc, 0xc, 0xf3, 0xcd, 0xf0, 0xde,

    /* U+0100 "Ā" */
    0xfc, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+0101 "ā" */
    0xfc, 0x7, 0x83, 0x7f, 0x37, 0xc0,

    /* U+0102 "Ă" */
    0xc6, 0xf8, 0x1, 0xe6, 0x6f, 0xd9, 0x80,

    /* U+0103 "ă" */
    0xc6, 0xf8, 0x1, 0xf6, 0x78, 0xdf, 0x80,

    /* U+0104 "Ą" */
    0x31, 0xec, 0xf3, 0xff, 0x3c, 0xc7,

    /* U+0105 "ą" */
    0x78, 0x37, 0xf3, 0x7c, 0x70,

    /* U+0106 "Ć" */
    0xe, 0x1, 0xfe, 0xc, 0x18, 0x1f, 0x80,

    /* U+0107 "ć" */
    0x1c, 0x7, 0xb0, 0xc3, 0x7, 0x80,

    /* U+0108 "Ĉ" */
    0x18, 0xcc, 0x3, 0xfc, 0x18, 0x1f, 0x80,

    /* U+0109 "ĉ" */
    0x33, 0x30, 0x1e, 0xc3, 0x7, 0x80,

    /* U+010A "Ċ" */
    0x18, 0x1, 0xfe, 0xc, 0x18, 0x1f, 0x80,

    /* U+010B "ċ" */
    0x30, 0x1f, 0x8c, 0x61, 0xe0,

    /* U+010C "Č" */
    0x66, 0x30, 0x3, 0xfc, 0x18, 0x1f, 0x80,

    /* U+010D "č" */
    0xcc, 0xc0, 0x1e, 0xc3, 0x7, 0x80,

    /* U+010E "Ď" */
    0xcc, 0xc0, 0x3e, 0xcf, 0x3f, 0x80,

    /* U+010F "ď" */
    0x1a, 0x35, 0xe6, 0xcd, 0x9b, 0x1e, 0x0,

    /* U+0110 "Đ" */
    0x78, 0xd9, 0x9f, 0xb6, 0x6d, 0x9e, 0x0,

    /* U+0111 "đ" */
    0xc, 0x7c, 0x33, 0xec, 0xd9, 0x9f, 0x0,

    /* U+0112 "Ē" */
    0x7e, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+0113 "ē" */
    0xfc, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+0114 "Ĕ" */
    0xc6, 0xf8, 0x7, 0xff, 0x18, 0x3f, 0x80,

    /* U+0115 "ĕ" */
    0xc6, 0xf8, 0x1, 0xe7, 0xec, 0xf, 0x0,

    /* U+0116 "Ė" */
    0x18, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+0117 "ė" */
    0x30, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+0118 "Ę" */
    0xff, 0xc, 0x3e, 0xc3, 0xf, 0xc7,

    /* U+0119 "ę" */
    0x7b, 0x3f, 0xf0, 0x78, 0x70,

    /* U+011A "Ě" */
    0x66, 0x30, 0x7, 0xff, 0x18, 0x3f, 0x80,

    /* U+011B "ě" */
    0xcc, 0xc0, 0x1e, 0xff, 0x7, 0x80,

    /* U+011C "Ĝ" */
    0x33, 0x30, 0x1f, 0xc3, 0x37, 0xc0,

    /* U+011D "ĝ" */
    0x33, 0x30, 0x1f, 0xcd, 0xf0, 0xfe,

    /* U+011E "Ğ" */
    0xc6, 0xf8, 0x1, 0xf6, 0xc, 0xcf, 0x80,

    /* U+011F "ğ" */
    0xc6, 0xf8, 0x1, 0xf6, 0x67, 0xc1, 0xbe,

    /* U+0120 "Ġ" */
    0x30, 0x7, 0xf0, 0xdf, 0x37, 0xc0,

    /* U+0121 "ġ" */
    0x30, 0x7, 0xf3, 0xcd, 0xf0, 0xfe,

    /* U+0122 "Ģ" */
    0x7b, 0x3c, 0x37, 0xcf, 0x37, 0xf8,

    /* U+0123 "ģ" */
    0x20, 0xc0, 0x1f, 0xcd, 0xf0, 0xfe,

    /* U+0124 "Ĥ" */
    0x33, 0x30, 0x33, 0xff, 0x3c, 0xc0,

    /* U+0125 "ĥ" */
    0xcd, 0xa7, 0x7, 0xec, 0x78, 0xf1, 0x80,

    /* U+0126 "Ħ" */
    0x66, 0xff, 0x66, 0x7e, 0x66, 0x66, 0x66,

    /* U+0127 "ħ" */
    0xc3, 0xcc, 0x3e, 0xcf, 0x3c, 0xc0,

    /* U+0128 "Ĩ" */
    0x77, 0xb8, 0x3, 0xf1, 0x83, 0x1f, 0x80,

    /* U+0129 "ĩ" */
    0x77, 0xb8, 0x1, 0xc1, 0x83, 0xf, 0x0,

    /* U+012A "Ī" */
    0xfc, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+012B "ī" */
    0xfc, 0x7, 0xc, 0x30, 0xc7, 0x80,

    /* U+012C "Ĭ" */
    0xc6, 0xf8, 0x3, 0xf1, 0x83, 0x1f, 0x80,

    /* U+012D "ĭ" */
    0xc6, 0xf8, 0x1, 0xc1, 0x83, 0xf, 0x0,

    /* U+012E "Į" */
    0xfc, 0xc3, 0xc, 0x30, 0xcf, 0xc7,

    /* U+012F "į" */
    0x60, 0x38, 0xc6, 0x31, 0xe7,

    /* U+0130 "İ" */
    0x30, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+0131 "ı" */
    0xe6, 0x66, 0xf0,

    /* U+0132 "Ĳ" */
    0xc7, 0x8f, 0x1e, 0x3c, 0x7a, 0xf3, 0x0,

    /* U+0133 "ĳ" */
    0xcc, 0xc, 0xf3, 0xcf, 0x3c, 0xc6,

    /* U+0134 "Ĵ" */
    0x18, 0xcc, 0x0, 0x30, 0x60, 0xff, 0x0,

    /* U+0135 "ĵ" */
    0x33, 0x30, 0x6, 0x18, 0x61, 0xbc,

    /* U+0136 "Ķ" */
    0xc7, 0x9b, 0x67, 0x8d, 0x99, 0xb3, 0x8c,

    /* U+0137 "ķ" */
    0xc3, 0xc, 0xf6, 0xf3, 0x6d, 0xcc,

    /* U+0138 "ĸ" */
    0xcf, 0x6f, 0x36, 0xcc,

    /* U+0139 "Ĺ" */
    0x1c, 0xc, 0x30, 0xc3, 0xf, 0xc0,

    /* U+013A "ĺ" */
    0x38, 0x38, 0xc6, 0x33, 0xe0,

    /* U+013B "Ļ" */
    0xc3, 0xc, 0x30, 0xc3, 0xf, 0xcc,

    /* U+013C "ļ" */
    0x71, 0x8c, 0x63, 0x19, 0xfc,

    /* U+013D "Ľ" */
    0xcf, 0x6c, 0x30, 0xc3, 0xf, 0xc0,

    /* U+013E "ľ" */
    0xe6, 0xd9, 0x83, 0x6, 0xc, 0x3c, 0x0,

    /* U+013F "Ŀ" */
    0xc3, 0xc, 0x36, 0xc3, 0xf, 0xc0,

    /* U+0140 "ŀ" */
    0x38, 0x38, 0xc6, 0x33, 0xe0,

    /* U+0141 "Ł" */
    0x30, 0x60, 0xf3, 0xcf, 0x6, 0xf, 0x80,

    /* U+0142 "ł" */
    0xf0, 0xc3, 0xde, 0xf0, 0xc3, 0xc0,

    /* U+0143 "Ń" */
    0xe, 0x3, 0x1f, 0x3f, 0x7b, 0xf3, 0x80,

    /* U+0144 "ń" */
    0x1c, 0xf, 0xb3, 0xcf, 0x3c, 0xc0,

    /* U+0145 "Ņ" */
    0xc7, 0xcf, 0xde, 0xfc, 0xf8, 0xf3, 0x8c,

    /* U+0146 "ņ" */
    0xfb, 0x3c, 0xf3, 0xdc, 0xc0,

    /* U+0147 "Ň" */
    0x66, 0x30, 0x6, 0x3f, 0x7b, 0xf1, 0x80,

    /* U+0148 "ň" */
    0xcc, 0xc0, 0x3e, 0xcf, 0x3c, 0xc0,

    /* U+0149 "ŉ" */
    0xbd, 0x6c, 0xd9, 0xb3, 0x60,

    /* U+014A "Ŋ" */
    0xfd, 0x8f, 0x1e, 0x3c, 0x78, 0xf3, 0xc,

    /* U+014B "ŋ" */
    0xfb, 0x3c, 0xf3, 0xcc, 0x60,

    /* U+014C "Ō" */
    0x7e, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+014D "ō" */
    0xfc, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+014E "Ŏ" */
    0xc6, 0xf8, 0x3, 0xec, 0x78, 0xdf, 0x0,

    /* U+014F "ŏ" */
    0xc6, 0xf8, 0x1, 0xe6, 0x6c, 0xcf, 0x0,

    /* U+0150 "Ő" */
    0x67, 0x98, 0x3, 0xec, 0x78, 0xdf, 0x0,

    /* U+0151 "ő" */
    0x67, 0x98, 0x1, 0xe6, 0x6c, 0xcf, 0x0,

    /* U+0152 "Œ" */
    0x7f, 0x9b, 0x36, 0x7c, 0xd9, 0x9f, 0x80,

    /* U+0153 "œ" */
    0x6d, 0xb7, 0x7e, 0xc7, 0x60,

    /* U+0154 "Ŕ" */
    0x1c, 0xf, 0xb3, 0xfb, 0x3c, 0xc0,

    /* U+0155 "ŕ" */
    0x1c, 0xf, 0xb3, 0xc3, 0xc, 0x0,

    /* U+0156 "Ŗ" */
    0xfd, 0x8f, 0x1f, 0xec, 0xd8, 0xf5, 0x98,

    /* U+0157 "ŗ" */
    0xfb, 0x3c, 0x30, 0xc3, 0x80,

    /* U+0158 "Ř" */
    0xcc, 0xc0, 0x3e, 0xcf, 0xec, 0xc0,

    /* U+0159 "ř" */
    0xcc, 0xc0, 0x3e, 0xcf, 0xc, 0x0,

    /* U+015A "Ś" */
    0xe, 0x1, 0xfe, 0x3, 0xc0, 0xff, 0x0,

    /* U+015B "ś" */
    0x1c, 0x7, 0xf0, 0x78, 0x3f, 0x80,

    /* U+015C "Ŝ" */
    0x18, 0xcd, 0xfe, 0x3, 0xc0, 0xff, 0x0,

    /* U+015D "ŝ" */
    0x33, 0x37, 0xf0, 0x78, 0x3f, 0x80,

    /* U+015E "Ş" */
    0x7b, 0x3c, 0x1e, 0xf, 0x37, 0x8c,

    /* U+015F "ş" */
    0x7f, 0x7, 0x83, 0xf8, 0xc0,

    /* U+0160 "Š" */
    0x66, 0x30, 0x3, 0xff, 0x3, 0xff, 0x0,

    /* U+0161 "š" */
    0xcc, 0xc0, 0x1f, 0xf0, 0xff, 0x80,

    /* U+0162 "Ţ" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0x1c,

    /* U+0163 "ţ" */
    0x63, 0x3e, 0xc6, 0x30, 0xfc,

    /* U+0164 "Ť" */
    0xcc, 0xcf, 0xcc, 0x30, 0xc3, 0x0,

    /* U+0165 "ť" */
    0x6, 0xd9, 0x87, 0xc6, 0xc, 0xe, 0x0,

    /* U+0166 "Ŧ" */
    0xfc, 0xc3, 0x1e, 0x30, 0xc3, 0x0,

    /* U+0167 "ŧ" */
    0x63, 0x3e, 0xcf, 0x30, 0xe0,

    /* U+0168 "Ũ" */
    0x77, 0xb8, 0x6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+0169 "ũ" */
    0x77, 0xb8, 0x3, 0x36, 0x6c, 0xcf, 0x80,

    /* U+016A "Ū" */
    0x7e, 0x3, 0x1e, 0x3c, 0x78, 0xdf, 0x0,

    /* U+016B "ū" */
    0xfc, 0xc, 0xf3, 0xcf, 0x37, 0xc0,

    /* U+016C "Ŭ" */
    0xc6, 0xf8, 0x6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+016D "ŭ" */
    0xc6, 0xf8, 0x3, 0x36, 0x6c, 0xcf, 0x80,

    /* U+016E "Ů" */
    0x18, 0x30, 0x6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+016F "ů" */
    0x30, 0xc0, 0x33, 0xcf, 0x37, 0xc0,

    /* U+0170 "Ű" */
    0x67, 0x98, 0x6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+0171 "ű" */
    0x67, 0x98, 0x3, 0x36, 0x6c, 0xcf, 0x80,

    /* U+0172 "Ų" */
    0xcf, 0x3c, 0xf3, 0xcf, 0x37, 0x87,

    /* U+0173 "ų" */
    0xcf, 0x3c, 0xf3, 0x7c, 0x70,

    /* U+0174 "Ŵ" */
    0x18, 0xcc, 0x6, 0x3d, 0x7f, 0xf1, 0x80,

    /* U+0175 "ŵ" */
    0x18, 0xcc, 0x6, 0x3d, 0x6f, 0x9b, 0x0,

    /* U+0176 "Ŷ" */
    0x33, 0x30, 0x33, 0x78, 0xc3, 0x0,

    /* U+0177 "ŷ" */
    0x33, 0x30, 0x33, 0xcd, 0xf0, 0xde,

    /* U+0178 "Ÿ" */
    0xcc, 0xc, 0xf3, 0x78, 0xc3, 0x0,

    /* U+0179 "Ź" */
    0xe, 0x3, 0xf8, 0x63, 0x8c, 0x3f, 0x80,

    /* U+017A "ź" */
    0x1c, 0xf, 0xc6, 0x31, 0x8f, 0xc0,

    /* U+017B "Ż" */
    0x18, 0x3, 0xf8, 0x63, 0x8c, 0x3f, 0x80,

    /* U+017C "ż" */
    0x30, 0xf, 0xc6, 0x31, 0x8f, 0xc0,

    /* U+017D "Ž" */
    0xcc, 0xc0, 0x3f, 0x19, 0x8f, 0xc0,

    /* U+017E "ž" */
    0xcc, 0xc0, 0x3f, 0x19, 0x8f, 0xc0,

    /* U+017F "ſ" */
    0x7b, 0x3c, 0x30, 0xc3, 0xc, 0x0,

    /* U+0218 "Ș" */
    0x7b, 0x3c, 0x1e, 0xf, 0x37, 0x98,

    /* U+0219 "ș" */
    0x7f, 0x7, 0x83, 0xf9, 0x80,

    /* U+021A "Ț" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0x18,

    /* U+021B "ț" */
    0x61, 0x8f, 0xd8, 0x61, 0x83, 0xd8,

    /* U+0386 "Ά" */
    0x1c, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+0388 "Έ" */
    0xe, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+0389 "Ή" */
    0x1c, 0xc, 0xf3, 0xff, 0x3c, 0xc0,

    /* U+038A "Ί" */
    0x1c, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+038C "Ό" */
    0xe, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+038E "Ύ" */
    0x1c, 0xc, 0xf3, 0x78, 0xc3, 0x0,

    /* U+038F "Ώ" */
    0x7f, 0x8f, 0x1e, 0x3c, 0x6d, 0xbb, 0x80,

    /* U+0391 "Α" */
    0x31, 0xec, 0xf3, 0xff, 0x3c, 0xc0,

    /* U+0392 "Β" */
    0xfb, 0x3c, 0xfe, 0xcf, 0x3f, 0x80,

    /* U+0393 "Γ" */
    0xff, 0xc, 0x30, 0xc3, 0xc, 0x0,

    /* U+0394 "Δ" */
    0x10, 0x71, 0xb6, 0x3c, 0x78, 0xff, 0x80,

    /* U+0395 "Ε" */
    0xff, 0xc, 0x3e, 0xc3, 0xf, 0xc0,

    /* U+0396 "Ζ" */
    0xfc, 0x31, 0x8c, 0x63, 0xf, 0xc0,

    /* U+0397 "Η" */
    0xcf, 0x3c, 0xff, 0xcf, 0x3c, 0xc0,

    /* U+0398 "Θ" */
    0x7d, 0x8f, 0x1f, 0xfc, 0x78, 0xdf, 0x0,

    /* U+0399 "Ι" */
    0xfc, 0xc3, 0xc, 0x30, 0xcf, 0xc0,

    /* U+039A "Κ" */
    0xc7, 0x9b, 0x67, 0x8d, 0x99, 0xb1, 0x80,

    /* U+039B "Λ" */
    0x10, 0x71, 0xb6, 0x3c, 0x78, 0xf1, 0x80,

    /* U+039C "Μ" */
    0xc7, 0xdf, 0xfe, 0xbc, 0x78, 0xf1, 0x80,

    /* U+039D "Ν" */
    0xc7, 0xcf, 0xde, 0xfc, 0xf8, 0xf1, 0x80,

    /* U+039E "Ξ" */
    0xff, 0x8c, 0x3, 0xe0, 0x18, 0xff, 0x80,

    /* U+039F "Ο" */
    0x7b, 0x3c, 0xf3, 0xcf, 0x37, 0x80,

    /* U+03A0 "Π" */
    0xff, 0x8f, 0x1e, 0x3c, 0x78, 0xf1, 0x80,

    /* U+03A1 "Ρ" */
    0xfb, 0x3c, 0xfe, 0xc3, 0xc, 0x0,

    /* U+03A3 "Σ" */
    0xfe, 0xc0, 0xc0, 0xc3, 0xc, 0x3f, 0x80,

    /* U+03A4 "Τ" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0x0,

    /* U+03A5 "Υ" */
    0xcf, 0x3c, 0xde, 0x30, 0xc3, 0x0,

    /* U+03A6 "Φ" */
    0x10, 0xfb, 0x5e, 0xbd, 0x6f, 0x84, 0x0,

    /* U+03A7 "Χ" */
    0xc3, 0x66, 0x3c, 0x18, 0x3c, 0x66, 0xc3,

    /* U+03A8 "Ψ" */
    0x11, 0xaf, 0x5e, 0xbd, 0x6f, 0x84, 0x0,

    /* U+03A9 "Ω" */
    0x7d, 0x8f, 0x1e, 0x3c, 0x6d, 0xbb, 0x80,

    /* U+03AA "Ϊ" */
    0xcc, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+03AB "Ϋ" */
    0xcc, 0xc, 0xf3, 0x78, 0xc3, 0x0,

    /* U+03AC "ά" */
    0xe, 0x1, 0xde, 0x7c, 0x79, 0xdd, 0x80,

    /* U+03AD "έ" */
    0x1c, 0x7, 0xf0, 0x7b, 0x7, 0xc0,

    /* U+03AE "ή" */
    0x1c, 0xf, 0xb3, 0xcf, 0x3c, 0xc3,

    /* U+03AF "ί" */
    0x70, 0xcc, 0xcc, 0x60,

    /* U+03B1 "α" */
    0x77, 0x9f, 0x1e, 0x77, 0x60,

    /* U+03B2 "β" */
    0x7d, 0x8f, 0x1f, 0xec, 0x7c, 0xf7, 0x60,

    /* U+03B3 "γ" */
    0xc6, 0xd8, 0xe3, 0x66, 0xc7, 0x0,

    /* U+03B4 "δ" */
    0xfe, 0xc0, 0xc3, 0xec, 0x78, 0xdf, 0x0,

    /* U+03B5 "ε" */
    0x7f, 0x7, 0xb0, 0x7c,

    /* U+03B6 "ζ" */
    0xff, 0x8c, 0x33, 0xcc, 0x18, 0x1f, 0x1,

    /* U+03B7 "η" */
    0xfb, 0x3c, 0xf3, 0xcc, 0x30,

    /* U+03B8 "θ" */
    0x7b, 0x3c, 0xff, 0xcf, 0x37, 0x80,

    /* U+03B9 "ι" */
    0xdb, 0x66,

    /* U+03BA "κ" */
    0xcf, 0x6f, 0x36, 0xcc,

    /* U+03BB "λ" */
    0x79, 0x98, 0x1b, 0xfc, 0x78, 0xf1, 0x80,

    /* U+03BC "μ" */
    0xcd, 0x9b, 0x36, 0x6f, 0x78, 0x0,

    /* U+03BD "ν" */
    0xcf, 0x3c, 0xde, 0x30,

    /* U+03BE "ξ" */
    0xfe, 0xd, 0xf6, 0x7, 0x18, 0x1f, 0x1,

    /* U+03BF "ο" */
    0x7b, 0x3c, 0xf3, 0x78,

    /* U+03C0 "π" */
    0xff, 0x66, 0x66, 0x66, 0x66,

    /* U+03C1 "ρ" */
    0x7b, 0x3c, 0xfe, 0xc3, 0x0,

    /* U+03C2 "ς" */
    0x7d, 0x8f, 0x6, 0x7, 0xc0, 0xc0,

    /* U+03C3 "σ" */
    0x7f, 0x9b, 0x1e, 0x37, 0xc0,

    /* U+03C4 "τ" */
    0xfc, 0xc3, 0xc, 0x18,

    /* U+03C5 "υ" */
    0xc6, 0xcd, 0x9b, 0x33, 0xc0,

    /* U+03C6 "φ" */
    0x6e, 0xdb, 0xdb, 0x7e, 0x18, 0x18,

    /* U+03C7 "χ" */
    0xc6, 0xd8, 0xe3, 0x6c, 0x60,

    /* U+03C8 "ψ" */
    0xc3, 0xdb, 0xdb, 0x7e, 0x18, 0x18,

    /* U+03C9 "ω" */
    0xc7, 0xaf, 0x5f, 0xf6, 0xc0,

    /* U+03CA "ϊ" */
    0xcc, 0x3, 0xc, 0x30, 0xc1, 0x80,

    /* U+03CB "ϋ" */
    0x66, 0x3, 0x1b, 0x36, 0x6c, 0xcf, 0x0,

    /* U+03CC "ό" */
    0x1c, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+03CD "ύ" */
    0xe, 0x3, 0x1b, 0x36, 0x6c, 0xcf, 0x0,

    /* U+03CE "ώ" */
    0xe, 0x3, 0x1e, 0xbd, 0x7f, 0xdb, 0x0,

    /* U+0400 "Ѐ" */
    0x70, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+0401 "Ё" */
    0x66, 0x3, 0xfe, 0xf, 0x98, 0x3f, 0x80,

    /* U+0405 "Ѕ" */
    0x7b, 0x3c, 0x1e, 0xf, 0x37, 0x80,

    /* U+0406 "І" */
    0xfc, 0xc3, 0xc, 0x30, 0xcf, 0xc0,

    /* U+0407 "Ї" */
    0xcc, 0xf, 0xcc, 0x30, 0xcf, 0xc0,

    /* U+0408 "Ј" */
    0xc, 0x30, 0xc3, 0xf, 0x37, 0x80,

    /* U+0409 "Љ" */
    0x3c, 0x6c, 0x6c, 0x6e, 0x6d, 0x6d, 0xce,

    /* U+0410 "А" */
    0x31, 0xec, 0xf3, 0xff, 0x3c, 0xc0,

    /* U+0411 "Б" */
    0xff, 0xc, 0x3e, 0xcf, 0x3f, 0x80,

    /* U+0412 "В" */
    0xfb, 0x3c, 0xfe, 0xcf, 0x3f, 0x80,

    /* U+0413 "Г" */
    0xff, 0xc, 0x30, 0xc3, 0xc, 0x0,

    /* U+0414 "Д" */
    0x1e, 0x36, 0x66, 0x66, 0x66, 0x66, 0xff, 0xc3,

    /* U+0415 "Е" */
    0xff, 0xc, 0x3e, 0xc3, 0xf, 0xc0,

    /* U+0416 "Ж" */
    0xd7, 0xad, 0xf1, 0xc7, 0xda, 0xf5, 0x80,

    /* U+0417 "З" */
    0x7b, 0x30, 0xce, 0xf, 0x37, 0x80,

    /* U+0418 "И" */
    0xc7, 0x8f, 0x3e, 0xff, 0x7c, 0xf1, 0x80,

    /* U+0419 "Й" */
    0x39, 0x8f, 0x3e, 0xff, 0x7c, 0xf1, 0x80,

    /* U+041A "К" */
    0xc7, 0x9b, 0x67, 0x8d, 0x99, 0xb1, 0x80,

    /* U+041B "Л" */
    0x1e, 0x6d, 0x9b, 0x36, 0x6c, 0xf1, 0x80,

    /* U+041C "М" */
    0xc7, 0xdf, 0xfe, 0xbc, 0x78, 0xf1, 0x80,

    /* U+041D "Н" */
    0xcf, 0x3c, 0xff, 0xcf, 0x3c, 0xc0,

    /* U+041E "О" */
    0x7b, 0x3c, 0xf3, 0xcf, 0x37, 0x80,

    /* U+041F "П" */
    0xff, 0x3c, 0xf3, 0xcf, 0x3c, 0xc0,

    /* U+0420 "Р" */
    0xfb, 0x3c, 0xfe, 0xc3, 0xc, 0x0,

    /* U+0421 "С" */
    0x7b, 0x3c, 0x30, 0xc3, 0x37, 0x80,

    /* U+0422 "Т" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0x0,

    /* U+0423 "У" */
    0xcf, 0x3c, 0xdf, 0xc, 0x3f, 0x80,

    /* U+0424 "Ф" */
    0x10, 0xfb, 0x5e, 0xbd, 0x6f, 0x84, 0x0,

    /* U+0425 "Х" */
    0xc3, 0x66, 0x3c, 0x18, 0x3c, 0x66, 0xc3,

    /* U+0426 "Ц" */
    0xcd, 0x9b, 0x36, 0x6c, 0xd9, 0xbf, 0x83,

    /* U+0427 "Ч" */
    0xc7, 0x8f, 0x1b, 0xf0, 0x60, 0xc1, 0x80,

    /* U+0428 "Ш" */
    0xd7, 0xaf, 0x5e, 0xbd, 0x7a, 0xff, 0x80,

    /* U+0429 "Щ" */
    0xd6, 0xd6, 0xd6, 0xd6, 0xd6, 0xd6, 0xff, 0x3,

    /* U+042A "Ъ" */
    0xf1, 0xe2, 0xc1, 0xe3, 0x66, 0xcf, 0x0,

    /* U+042B "Ы" */
    0xc7, 0x8f, 0x1f, 0xbd, 0xfb, 0xfd, 0x80,

    /* U+042C "Ь" */
    0xc3, 0xc, 0x3e, 0xcf, 0x3f, 0x80,

    /* U+042D "Э" */
    0x79, 0x98, 0x19, 0xf0, 0x79, 0x9e, 0x0,

    /* U+042E "Ю" */
    0xdd, 0xaf, 0x5f, 0xbd, 0x7a, 0xf7, 0x0,

    /* U+042F "Я" */
    0x7f, 0x3c, 0xf3, 0x7d, 0xbc, 0xc0,

    /* U+0430 "а" */
    0x78, 0x37, 0xf3, 0x7c,

    /* U+0431 "б" */
    0xd, 0xec, 0x3e, 0xcf, 0x37, 0x80,

    /* U+0432 "в" */
    0xfb, 0x3f, 0xb3, 0xf8,

    /* U+0433 "г" */
    0xff, 0xc, 0x30, 0xc0,

    /* U+0434 "д" */
    0x3c, 0xd9, 0xb3, 0x6f, 0xf8, 0xc0,

    /* U+0435 "е" */
    0x7b, 0x3f, 0xf0, 0x78,

    /* U+0436 "ж" */
    0xd6, 0xf8, 0xe3, 0xed, 0x60,

    /* U+0437 "з" */
    0x7d, 0x8c, 0x76, 0x37, 0xc0,

    /* U+0438 "и" */
    0xc7, 0x9f, 0x7f, 0xbe, 0x60,

    /* U+0439 "й" */
    0x39, 0x8f, 0x3e, 0xff, 0x7c, 0xc0,

    /* U+043A "к" */
    0xcf, 0x6f, 0x36, 0xcc,

    /* U+043B "л" */
    0x3e, 0xcd, 0x9b, 0x3e, 0x60,

    /* U+043C "м" */
    0xc7, 0xff, 0xfe, 0xbc, 0x60,

    /* U+043D "н" */
    0xcf, 0x3f, 0xf3, 0xcc,

    /* U+043E "о" */
    0x7b, 0x3c, 0xf3, 0x78,

    /* U+043F "п" */
    0xff, 0x3c, 0xf3, 0xcc,

    /* U+0440 "р" */
    0xfb, 0x3c, 0xfe, 0xc3, 0x0,

    /* U+0441 "с" */
    0x7e, 0x31, 0x87, 0x80,

    /* U+0442 "т" */
    0xfc, 0xc3, 0xc, 0x30,

    /* U+0443 "у" */
    0xcf, 0x3c, 0xdf, 0xd, 0xe0,

    /* U+0444 "ф" */
    0x10, 0x21, 0xf6, 0xbd, 0x6f, 0x84, 0x8,

    /* U+0445 "х" */
    0xc6, 0xd8, 0xe3, 0x6c, 0x60,

    /* U+0446 "ц" */
    0xcd, 0x9b, 0x36, 0x6f, 0xe0, 0xc0,

    /* U+0447 "ч" */
    0xcf, 0x37, 0xc3, 0xc,

    /* U+0448 "ш" */
    0xd7, 0xaf, 0x5e, 0xbf, 0xe0,

    /* U+0449 "щ" */
    0xd7, 0xaf, 0x5e, 0xbf, 0xe0, 0xc0,

    /* U+044A "ъ" */
    0xe1, 0xc1, 0xf3, 0x37, 0xc0,

    /* U+044B "ы" */
    0xc7, 0x8f, 0xde, 0xff, 0x60,

    /* U+044C "ь" */
    0xc3, 0xf, 0xb3, 0xf8,

    /* U+044D "э" */
    0x7d, 0x8c, 0x7e, 0x37, 0xc0,

    /* U+044E "ю" */
    0xcd, 0xaf, 0xde, 0xbc, 0xc0,

    /* U+044F "я" */
    0x7f, 0x37, 0xdb, 0xcc,

    /* U+0450 "ѐ" */
    0xe0, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+0451 "ё" */
    0xcc, 0x7, 0xb3, 0xff, 0x7, 0x80,

    /* U+0455 "ѕ" */
    0x7f, 0x7, 0x83, 0xf8,

    /* U+0456 "і" */
    0x60, 0x38, 0xc6, 0x31, 0xe0,

    /* U+0457 "ї" */
    0xcc, 0x7, 0xc, 0x30, 0xc7, 0x80,

    /* U+0458 "ј" */
    0x18, 0x6, 0x31, 0x8c, 0x7e,

    /* U+04D0 "Ӑ" */
    0xc6, 0xf8, 0x1, 0xe6, 0x6f, 0xd9, 0x80,

    /* U+04D1 "ӑ" */
    0xc6, 0xf8, 0x1, 0xf6, 0x78, 0xdf, 0x80,

    /* U+04D2 "Ӓ" */
    0xcc, 0x7, 0xb3, 0xff, 0x3c, 0xc0,

    /* U+04D3 "ӓ" */
    0xcc, 0x7, 0x83, 0x7f, 0x37, 0xc0,

    /* U+04D4 "Ӕ" */
    0x3f, 0x6c, 0xcc, 0xfe, 0xcc, 0xcc, 0xcf,

    /* U+04D5 "ӕ" */
    0x7e, 0x1b, 0x7f, 0xd8, 0x77,

    /* U+04D6 "Ӗ" */
    0xc6, 0xf8, 0x7, 0xff, 0x18, 0x3f, 0x80,

    /* U+04D7 "ӗ" */
    0xc6, 0xf8, 0x1, 0xe7, 0xec, 0xf, 0x0,

    /* U+04E6 "Ӧ" */
    0x66, 0x1, 0xf6, 0x3c, 0x78, 0xdf, 0x0,

    /* U+04E7 "ӧ" */
    0xcc, 0x7, 0xb3, 0xcf, 0x37, 0x80,

    /* U+04F1 "ӱ" */
    0xcc, 0xc, 0xf3, 0xcd, 0xf0, 0xde,

    /* U+2013 "–" */
    0xfe,

    /* U+2014 "—" */
    0xff,

    /* U+2018 "‘" */
    0xe0,

    /* U+2019 "’" */
    0xe0,

    /* U+201C "“" */
    0xcc, 0xcc,

    /* U+201D "”" */
    0x67, 0x98,

    /* U+2020 "†" */
    0x30, 0xcf, 0xcc, 0x30, 0xc3, 0x0,

    /* U+2021 "‡" */
    0x30, 0xcf, 0xcc, 0xfc, 0xc3, 0x0,

    /* U+2022 "•" */
    0x6f, 0xf6,

    /* U+2026 "…" */
    0x93, 0x24,

    /* U+2030 "‰" */
    0xc6, 0xcc, 0x18, 0x60, 0xdb, 0xdb,

    /* U+20AC "€" */
    0x3e, 0xc3, 0xf3, 0xf, 0x8c, 0xf, 0x80,

    /* U+2122 "™" */
    0xea, 0x9d, 0x3a, 0x54, 0xa0,

    /* U+221A "√" */
    0x1, 0x3, 0x6, 0x8c, 0xd8, 0x70, 0x20,

    /* U+25BA "►" */
    0xe0, 0xfc, 0xff, 0xfc, 0xe0,

    /* U+2665 "♥" */
    0x6d, 0xff, 0xff, 0xf7, 0xc7, 0x4, 0x0
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 128, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 8},
    {.bitmap_index = 1, .adv_w = 128, .box_w = 2, .box_h = 7, .ofs_x = 3, .ofs_y = 1},
    {.bitmap_index = 3, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 9, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 16, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 20, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 27, .adv_w = 128, .box_w = 2, .box_h = 7, .ofs_x = 3, .ofs_y = 1},
    {.bitmap_index = 29, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 35, .adv_w = 128, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 7},
    {.bitmap_index = 36, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 44, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 49, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 54, .adv_w = 128, .box_w = 6, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 57, .adv_w = 128, .box_w = 4, .box_h = 1, .ofs_x = 2, .ofs_y = 4},
    {.bitmap_index = 58, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 66, .adv_w = 128, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 7},
    {.bitmap_index = 67, .adv_w = 128, .box_w = 6, .box_h = 3, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 70, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 76, .adv_w = 128, .box_w = 4, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 79, .adv_w = 128, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 83, .adv_w = 128, .box_w = 4, .box_h = 3, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 85, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 91, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 97, .adv_w = 128, .box_w = 2, .box_h = 1, .ofs_x = 3, .ofs_y = 4},
    {.bitmap_index = 98, .adv_w = 128, .box_w = 2, .box_h = 2, .ofs_x = 3, .ofs_y = 0},
    {.bitmap_index = 99, .adv_w = 128, .box_w = 3, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 101, .adv_w = 128, .box_w = 5, .box_h = 6, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 105, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 110, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 118, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 126, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 134, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 140, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 146, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 152, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 158, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 165, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 171, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 177, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 184, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 190, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 197, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 204, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 211, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 218, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 224, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 230, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 236, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 242, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 249, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 256, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 263, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 270, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 277, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 284, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 291, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 296, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 302, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 309, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 316, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 323, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 330, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 336, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 343, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 349, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 355, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 361, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 368, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 375, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 381, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 388, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 393, .adv_w = 128, .box_w = 5, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 397, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 403, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 409, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 415, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 421, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 426, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 2, .ofs_y = 1},
    {.bitmap_index = 431, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 437, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 443, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 450, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 457, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 463, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 469, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 475, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 482, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 488, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 494, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 501, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 507, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 513, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 519, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 525, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 531, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 537, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 543, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 549, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 555, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 562, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 569, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 575, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 580, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 587, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 593, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 600, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 606, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 613, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 618, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 625, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 631, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 637, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 644, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 651, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 658, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 665, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 671, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 678, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 685, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 692, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 698, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 704, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 709, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 716, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 722, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 728, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 734, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 741, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 748, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 754, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 760, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 766, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 772, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 778, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 785, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 792, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 798, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 805, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 812, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 818, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 824, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 831, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 838, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 844, .adv_w = 128, .box_w = 5, .box_h = 8, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 849, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 855, .adv_w = 128, .box_w = 4, .box_h = 5, .ofs_x = 2, .ofs_y = 1},
    {.bitmap_index = 858, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 865, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 871, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 878, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 884, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 891, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 897, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 901, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 907, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 2, .ofs_y = 1},
    {.bitmap_index = 912, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 918, .adv_w = 128, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 923, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 929, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 936, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 942, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 2, .ofs_y = 1},
    {.bitmap_index = 947, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 954, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 960, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 967, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 973, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 980, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 985, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 992, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 998, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1003, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1010, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1015, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1022, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1028, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1035, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1042, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1049, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1056, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1063, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1068, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1074, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1080, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1087, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1092, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1098, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1104, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1111, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1117, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1124, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1130, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1136, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1141, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1148, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1154, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1160, .adv_w = 128, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1165, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1171, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1178, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1184, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1189, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1196, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1203, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1210, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1216, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1223, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1230, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1237, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1243, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1250, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1257, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1263, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1268, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1275, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1282, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1288, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1294, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1300, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1307, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1313, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1320, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1326, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1332, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1338, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1344, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1350, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1355, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1361, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1367, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1373, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1380, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1386, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1392, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1399, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1405, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1412, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1418, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1424, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1430, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1437, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1443, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1449, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1455, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1462, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1468, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1475, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1482, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1489, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1496, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1503, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1509, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1516, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1522, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1529, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1535, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1541, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1548, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1555, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1562, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1569, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1575, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1581, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1588, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1594, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1600, .adv_w = 128, .box_w = 4, .box_h = 7, .ofs_x = 3, .ofs_y = 1},
    {.bitmap_index = 1604, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1609, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1616, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1622, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1629, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1633, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1640, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1645, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1651, .adv_w = 128, .box_w = 3, .box_h = 5, .ofs_x = 3, .ofs_y = 1},
    {.bitmap_index = 1653, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1657, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1664, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1670, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1674, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1681, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1685, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1690, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1695, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1701, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1706, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1710, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1715, .adv_w = 128, .box_w = 8, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1721, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1726, .adv_w = 128, .box_w = 8, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1732, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1737, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1743, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1750, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1756, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1763, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1770, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1777, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1784, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1790, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1796, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1802, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1808, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1815, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1821, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1827, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1833, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1839, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1847, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1853, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1860, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1866, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1873, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1880, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1887, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1894, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1901, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1907, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1913, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1919, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1925, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1931, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1937, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1943, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1950, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1957, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1964, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1971, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1978, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1986, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 1993, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2000, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2006, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2013, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2020, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2026, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2030, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2036, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2040, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2044, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2050, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2054, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2059, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2064, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2069, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2075, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2079, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2084, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2089, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2093, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2097, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2101, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2106, .adv_w = 128, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2110, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2114, .adv_w = 128, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2119, .adv_w = 128, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2126, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2131, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2137, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2141, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2146, .adv_w = 128, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2152, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2157, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2162, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2166, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2171, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2176, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2180, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2186, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2192, .adv_w = 128, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2196, .adv_w = 128, .box_w = 5, .box_h = 7, .ofs_x = 2, .ofs_y = 1},
    {.bitmap_index = 2201, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2207, .adv_w = 128, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2212, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2219, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2226, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2232, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2238, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2245, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2250, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2257, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2264, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2271, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2277, .adv_w = 128, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2283, .adv_w = 128, .box_w = 7, .box_h = 1, .ofs_x = 0, .ofs_y = 4},
    {.bitmap_index = 2284, .adv_w = 128, .box_w = 8, .box_h = 1, .ofs_x = 0, .ofs_y = 4},
    {.bitmap_index = 2285, .adv_w = 128, .box_w = 3, .box_h = 1, .ofs_x = 1, .ofs_y = 7},
    {.bitmap_index = 2286, .adv_w = 128, .box_w = 3, .box_h = 1, .ofs_x = 4, .ofs_y = 7},
    {.bitmap_index = 2287, .adv_w = 128, .box_w = 7, .box_h = 2, .ofs_x = 0, .ofs_y = 6},
    {.bitmap_index = 2289, .adv_w = 128, .box_w = 7, .box_h = 2, .ofs_x = 0, .ofs_y = 6},
    {.bitmap_index = 2291, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2297, .adv_w = 128, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 2303, .adv_w = 128, .box_w = 4, .box_h = 4, .ofs_x = 2, .ofs_y = 2},
    {.bitmap_index = 2305, .adv_w = 128, .box_w = 7, .box_h = 2, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2307, .adv_w = 128, .box_w = 8, .box_h = 6, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2313, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2320, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 2325, .adv_w = 128, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 2332, .adv_w = 128, .box_w = 8, .box_h = 5, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 2337, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 1}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_1[] = {
    0x0, 0x1, 0x2, 0x3, 0x16e, 0x170, 0x171, 0x172,
    0x174, 0x176, 0x177
};

static const uint8_t glyph_id_ofs_list_5[] = {
    0, 1, 0, 0, 0, 2, 3, 4,
    5, 6
};

static const uint16_t unicode_list_7[] = {
    0x0, 0x1, 0x2, 0x3, 0x7b, 0x7c, 0x7d, 0x7e,
    0x7f, 0x80, 0x81, 0x82, 0x91, 0x92, 0x9c, 0x1bbe,
    0x1bbf, 0x1bc3, 0x1bc4, 0x1bc7, 0x1bc8, 0x1bcb, 0x1bcc, 0x1bcd,
    0x1bd1, 0x1bdb, 0x1c57, 0x1ccd, 0x1dc5, 0x2165, 0x2210
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 160, .range_length = 224, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 536, .range_length = 376, .glyph_id_start = 225,
        .unicode_list = unicode_list_1, .glyph_id_ofs_list = NULL, .list_length = 11, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    },
    {
        .range_start = 913, .range_length = 17, .glyph_id_start = 236,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 931, .range_length = 13, .glyph_id_start = 253,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 945, .range_length = 30, .glyph_id_start = 266,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 1024, .range_length = 10, .glyph_id_start = 296,
        .unicode_list = NULL, .glyph_id_ofs_list = glyph_id_ofs_list_5, .list_length = 10, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL
    },
    {
        .range_start = 1040, .range_length = 66, .glyph_id_start = 303,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 1109, .range_length = 8721, .glyph_id_start = 369,
        .unicode_list = unicode_list_7, .glyph_id_ofs_list = NULL, .list_length = 31, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
};



/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 8,
    .bpp = 1,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};

extern const lv_font_t font_latin_10;


/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t font_unscii_latin_8 = {
#else
lv_font_t font_unscii_latin_8 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 9,          /*The maximum line height required by the font*/
    .base_line = 0,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = 0,
    .underline_thickness = 0,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = &font_latin_10,
#endif
    .user_data = NULL,
};



#endif /*#if FONT_UNSCII_LATIN_8*/

