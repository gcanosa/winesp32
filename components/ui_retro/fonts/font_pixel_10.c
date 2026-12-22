/*******************************************************************************
 * Size: 10 px
 * Bpp: 1
 * Opts: --format lvgl --lv-include lvgl.h --no-compress --font fusion-pixel-10px-proportional-latin.ttf.woff -r 0x20-0x7E,0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2020-0x2022,0x2026,0x2030,0x2122,0x400-0x4FF --size 10 --bpp 1 --no-prefilter --lv-font-name font_pixel_10 -o /private/tmp/claude-501/s/607251788230/scratchpad/font_pixel_10.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef FONT_PIXEL_10
#define FONT_PIXEL_10 1
#endif

#if FONT_PIXEL_10

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */
    0x0,

    /* U+0021 "!" */
    0xfa,

    /* U+0022 "\"" */
    0xb4,

    /* U+0023 "#" */
    0x57, 0xd4, 0xa5, 0x7d, 0x40,

    /* U+0024 "$" */
    0x23, 0xab, 0x47, 0x16, 0xae, 0x20,

    /* U+0025 "%" */
    0x45, 0x51, 0x20, 0x82, 0x45, 0x51, 0x0,

    /* U+0026 "&" */
    0x21, 0x45, 0x19, 0x96, 0x27, 0x40,

    /* U+0027 "'" */
    0xc0,

    /* U+0028 "(" */
    0x29, 0x49, 0x12, 0x20,

    /* U+0029 ")" */
    0x89, 0x12, 0x52, 0x80,

    /* U+002A "*" */
    0x25, 0x5d, 0x52, 0x0,

    /* U+002B "+" */
    0x21, 0x3e, 0x42, 0x0,

    /* U+002C "," */
    0x58,

    /* U+002D "-" */
    0xf8,

    /* U+002E "." */
    0x80,

    /* U+002F "/" */
    0x11, 0x22, 0x44, 0x48, 0x80,

    /* U+0030 "0" */
    0x69, 0xbd, 0x99, 0x60,

    /* U+0031 "1" */
    0x59, 0x24, 0xb8,

    /* U+0032 "2" */
    0x69, 0x12, 0x48, 0xf0,

    /* U+0033 "3" */
    0x69, 0x12, 0x19, 0x60,

    /* U+0034 "4" */
    0x35, 0x59, 0x9f, 0x10,

    /* U+0035 "5" */
    0xf8, 0x8e, 0x11, 0xe0,

    /* U+0036 "6" */
    0x69, 0x8e, 0x99, 0x60,

    /* U+0037 "7" */
    0xf1, 0x12, 0x24, 0x40,

    /* U+0038 "8" */
    0x69, 0x96, 0x99, 0x60,

    /* U+0039 "9" */
    0x69, 0x97, 0x19, 0x60,

    /* U+003A ":" */
    0x88,

    /* U+003B ";" */
    0x40, 0x58,

    /* U+003C "<" */
    0x2a, 0x22,

    /* U+003D "=" */
    0xf8, 0x3e,

    /* U+003E ">" */
    0x88, 0xa8,

    /* U+003F "?" */
    0x74, 0x42, 0x22, 0x0, 0x80,

    /* U+0040 "@" */
    0x74, 0x67, 0x5a, 0xde, 0xe,

    /* U+0041 "A" */
    0x21, 0x14, 0xa7, 0x46, 0x20,

    /* U+0042 "B" */
    0xf4, 0x63, 0xe8, 0xc7, 0xc0,

    /* U+0043 "C" */
    0x74, 0x61, 0x8, 0x45, 0xc0,

    /* U+0044 "D" */
    0xf4, 0x63, 0x18, 0xc7, 0xc0,

    /* U+0045 "E" */
    0xfc, 0x21, 0xe8, 0x43, 0xe0,

    /* U+0046 "F" */
    0xfc, 0x21, 0xe8, 0x42, 0x0,

    /* U+0047 "G" */
    0x74, 0x61, 0x9, 0xc5, 0xe0,

    /* U+0048 "H" */
    0x8c, 0x63, 0xf8, 0xc6, 0x20,

    /* U+0049 "I" */
    0xe9, 0x24, 0xb8,

    /* U+004A "J" */
    0x11, 0x11, 0x99, 0x60,

    /* U+004B "K" */
    0x8c, 0xa9, 0x8a, 0x4a, 0x20,

    /* U+004C "L" */
    0x88, 0x88, 0x88, 0xf0,

    /* U+004D "M" */
    0x83, 0x8f, 0x1d, 0x5a, 0xb2, 0x64, 0x80,

    /* U+004E "N" */
    0x8e, 0x73, 0x59, 0xce, 0x20,

    /* U+004F "O" */
    0x74, 0x63, 0x18, 0xc5, 0xc0,

    /* U+0050 "P" */
    0xf4, 0x63, 0xe8, 0x42, 0x0,

    /* U+0051 "Q" */
    0x74, 0x63, 0x1a, 0xc9, 0xa0,

    /* U+0052 "R" */
    0xf4, 0x63, 0xe9, 0x46, 0x20,

    /* U+0053 "S" */
    0x74, 0x60, 0xe0, 0xc5, 0xc0,

    /* U+0054 "T" */
    0xf9, 0x8, 0x42, 0x10, 0x80,

    /* U+0055 "U" */
    0x8c, 0x63, 0x18, 0xc5, 0xc0,

    /* U+0056 "V" */
    0x8c, 0x54, 0xa5, 0x10, 0x80,

    /* U+0057 "W" */
    0x93, 0x26, 0x4d, 0x5a, 0xa8, 0x91, 0x0,

    /* U+0058 "X" */
    0x8c, 0x54, 0x45, 0x46, 0x20,

    /* U+0059 "Y" */
    0x8c, 0x54, 0xa2, 0x10, 0x80,

    /* U+005A "Z" */
    0xf8, 0x44, 0x44, 0x43, 0xe0,

    /* U+005B "[" */
    0xf2, 0x49, 0x24, 0xe0,

    /* U+005C "\\" */
    0x88, 0x44, 0x22, 0x21, 0x10,

    /* U+005D "]" */
    0xe4, 0x92, 0x49, 0xe0,

    /* U+005E "^" */
    0x54,

    /* U+005F "_" */
    0xf0,

    /* U+0060 "`" */
    0x90,

    /* U+0061 "a" */
    0x61, 0x79, 0x70,

    /* U+0062 "b" */
    0x88, 0xe9, 0x99, 0xe0,

    /* U+0063 "c" */
    0x69, 0x89, 0x60,

    /* U+0064 "d" */
    0x11, 0x79, 0x99, 0x70,

    /* U+0065 "e" */
    0x69, 0xf8, 0x60,

    /* U+0066 "f" */
    0x34, 0xf4, 0x44, 0x40,

    /* U+0067 "g" */
    0x79, 0x99, 0x71, 0x60,

    /* U+0068 "h" */
    0x88, 0xe9, 0x99, 0x90,

    /* U+0069 "i" */
    0x43, 0x24, 0xb8,

    /* U+006A "j" */
    0x23, 0x92, 0x49, 0xc0,

    /* U+006B "k" */
    0x88, 0x9a, 0xca, 0x90,

    /* U+006C "l" */
    0xc9, 0x24, 0x98,

    /* U+006D "m" */
    0xd5, 0x6b, 0x5a, 0x80,

    /* U+006E "n" */
    0xe9, 0x99, 0x90,

    /* U+006F "o" */
    0x69, 0x99, 0x60,

    /* U+0070 "p" */
    0xe9, 0x99, 0xe8, 0x80,

    /* U+0071 "q" */
    0x79, 0x99, 0x71, 0x10,

    /* U+0072 "r" */
    0xba, 0x48,

    /* U+0073 "s" */
    0x78, 0x61, 0xe0,

    /* U+0074 "t" */
    0x44, 0xf4, 0x44, 0x30,

    /* U+0075 "u" */
    0x99, 0x99, 0x70,

    /* U+0076 "v" */
    0x8c, 0x54, 0xa2, 0x0,

    /* U+0077 "w" */
    0xad, 0x6a, 0xa5, 0x0,

    /* U+0078 "x" */
    0x8a, 0x88, 0xa8, 0x80,

    /* U+0079 "y" */
    0x8c, 0x54, 0xa2, 0x13, 0x0,

    /* U+007A "z" */
    0xf2, 0x48, 0xf0,

    /* U+007B "{" */
    0x34, 0x44, 0x84, 0x44, 0x30,

    /* U+007C "|" */
    0xff, 0x80,

    /* U+007D "}" */
    0xc2, 0x22, 0x12, 0x22, 0xc0,

    /* U+007E "~" */
    0x45, 0x44,

    /* U+00A0 " " */
    0x0,

    /* U+00A1 "¡" */
    0xbe,

    /* U+00A2 "¢" */
    0x23, 0xab, 0x4a, 0xb8, 0x80,

    /* U+00A3 "£" */
    0x32, 0x51, 0xe4, 0x43, 0xe0,

    /* U+00A4 "¤" */
    0x8b, 0x94, 0xe8, 0x80,

    /* U+00A5 "¥" */
    0x8c, 0x55, 0xf2, 0x7c, 0x80,

    /* U+00A6 "¦" */
    0xf7, 0x80,

    /* U+00A7 "§" */
    0x69, 0x86, 0x96, 0x19, 0x60,

    /* U+00A8 "¨" */
    0xa0,

    /* U+00A9 "©" */
    0x3e, 0x20, 0xa7, 0x34, 0x5a, 0xd, 0x16, 0x72,
    0x82, 0x3e, 0x0,

    /* U+00AA "ª" */
    0x79, 0x97,

    /* U+00AB "«" */
    0x25, 0x29, 0x12, 0x24,

    /* U+00AC "¬" */
    0xf8, 0x42,

    /* U+00AE "®" */
    0x3c, 0x42, 0xb9, 0xa5, 0xb9, 0xa5, 0x42, 0x3c,

    /* U+00AF "¯" */
    0xf0,

    /* U+00B0 "°" */
    0x55, 0x0,

    /* U+00B1 "±" */
    0x21, 0x3e, 0x4f, 0x80,

    /* U+00B2 "²" */
    0xc5, 0x4e,

    /* U+00B3 "³" */
    0xc5, 0x1c,

    /* U+00B4 "´" */
    0x60,

    /* U+00B5 "µ" */
    0x99, 0x9b, 0xd8, 0x80,

    /* U+00B6 "¶" */
    0x3b, 0x7b, 0xd6, 0x94, 0xa5, 0x28,

    /* U+00B7 "·" */
    0x80,

    /* U+00B8 "¸" */
    0x47, 0x0,

    /* U+00B9 "¹" */
    0x59, 0x2e,

    /* U+00BA "º" */
    0x69, 0x96,

    /* U+00BB "»" */
    0x91, 0x22, 0x52, 0x90,

    /* U+00BC "¼" */
    0x40, 0xe0, 0x90, 0x88, 0x8e, 0x98, 0x94, 0x8a,
    0x87, 0x80, 0x80,

    /* U+00BD "½" */
    0x40, 0xe0, 0x90, 0x88, 0x8e, 0xb0, 0x84, 0x84,
    0x84, 0x83, 0x80,

    /* U+00BE "¾" */
    0xc0, 0x90, 0x90, 0x84, 0x8c, 0x98, 0x94, 0x8a,
    0x87, 0x80, 0x80,

    /* U+00BF "¿" */
    0x20, 0x8, 0x88, 0x45, 0xc0,

    /* U+00C0 "À" */
    0x41, 0x0, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+00C1 "Á" */
    0x11, 0x0, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+00C2 "Â" */
    0x22, 0x80, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+00C3 "Ã" */
    0x6c, 0x80, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+00C4 "Ä" */
    0x50, 0x8, 0x45, 0x29, 0xd1, 0x88,

    /* U+00C5 "Å" */
    0x22, 0x88, 0x2, 0x11, 0x4a, 0x74, 0x62,

    /* U+00C6 "Æ" */
    0x3e, 0x61, 0x42, 0xe7, 0x12, 0x27, 0x80,

    /* U+00C7 "Ç" */
    0x74, 0x61, 0x8, 0x45, 0xc4, 0x13, 0x0,

    /* U+00C8 "È" */
    0x41, 0x1, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+00C9 "É" */
    0x11, 0x1, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+00CA "Ê" */
    0x22, 0x81, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+00CB "Ë" */
    0x50, 0x3f, 0x8, 0x7a, 0x10, 0xf8,

    /* U+00CC "Ì" */
    0x88, 0x74, 0x92, 0x5c,

    /* U+00CD "Í" */
    0x28, 0x74, 0x92, 0x5c,

    /* U+00CE "Î" */
    0x54, 0x74, 0x92, 0x5c,

    /* U+00CF "Ï" */
    0xa3, 0xa4, 0x92, 0xe0,

    /* U+00D0 "Ð" */
    0x79, 0x14, 0x7d, 0x45, 0x17, 0x80,

    /* U+00D1 "Ñ" */
    0x6c, 0x81, 0x1c, 0xe6, 0xb3, 0x9c, 0x40,

    /* U+00D2 "Ò" */
    0x41, 0x0, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00D3 "Ó" */
    0x11, 0x0, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00D4 "Ô" */
    0x22, 0x80, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00D5 "Õ" */
    0x6c, 0x80, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00D6 "Ö" */
    0x50, 0x1d, 0x18, 0xc6, 0x31, 0x70,

    /* U+00D7 "×" */
    0x8a, 0x88, 0xa8, 0x80,

    /* U+00D8 "Ø" */
    0x6c, 0xab, 0x5a, 0xa6, 0xc0,

    /* U+00D9 "Ù" */
    0x41, 0x1, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00DA "Ú" */
    0x11, 0x1, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00DB "Û" */
    0x22, 0x81, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+00DC "Ü" */
    0x50, 0x23, 0x18, 0xc6, 0x31, 0x70,

    /* U+00DD "Ý" */
    0x11, 0x1, 0x18, 0xa9, 0x44, 0x21, 0x0,

    /* U+00DE "Þ" */
    0x87, 0xa3, 0x18, 0xfa, 0x0,

    /* U+00DF "ß" */
    0x69, 0x9a, 0x99, 0xa0,

    /* U+00E0 "à" */
    0x42, 0x6, 0x17, 0x97,

    /* U+00E1 "á" */
    0x24, 0x6, 0x17, 0x97,

    /* U+00E2 "â" */
    0x25, 0x6, 0x17, 0x97,

    /* U+00E3 "ã" */
    0x6c, 0x80, 0xc1, 0x3a, 0x4e,

    /* U+00E4 "ä" */
    0x50, 0x61, 0x79, 0x70,

    /* U+00E5 "å" */
    0x25, 0x20, 0x61, 0x79, 0x70,

    /* U+00E6 "æ" */
    0x6c, 0x25, 0xfc, 0x86, 0xc0,

    /* U+00E7 "ç" */
    0x69, 0x89, 0x62, 0x16,

    /* U+00E8 "è" */
    0x42, 0x6, 0x9f, 0x86,

    /* U+00E9 "é" */
    0x24, 0x6, 0x9f, 0x86,

    /* U+00EA "ê" */
    0x25, 0x6, 0x9f, 0x86,

    /* U+00EB "ë" */
    0x50, 0x69, 0xf8, 0x60,

    /* U+00EC "ì" */
    0x88, 0x64, 0x97,

    /* U+00ED "í" */
    0x28, 0x64, 0x97,

    /* U+00EE "î" */
    0x54, 0x64, 0x97,

    /* U+00EF "ï" */
    0xa3, 0x24, 0xb8,

    /* U+00F0 "ð" */
    0x43, 0xe1, 0x79, 0x96,

    /* U+00F1 "ñ" */
    0x6c, 0x81, 0xc9, 0x4a, 0x52,

    /* U+00F2 "ò" */
    0x42, 0x6, 0x99, 0x96,

    /* U+00F3 "ó" */
    0x24, 0x6, 0x99, 0x96,

    /* U+00F4 "ô" */
    0x25, 0x6, 0x99, 0x96,

    /* U+00F5 "õ" */
    0x6c, 0x80, 0xc9, 0x4a, 0x4c,

    /* U+00F6 "ö" */
    0x50, 0x69, 0x99, 0x60,

    /* U+00F7 "÷" */
    0x20, 0x3e, 0x2, 0x0,

    /* U+00F8 "ø" */
    0x16, 0x9f, 0x96, 0x80,

    /* U+00F9 "ù" */
    0x42, 0x9, 0x99, 0x97,

    /* U+00FA "ú" */
    0x24, 0x9, 0x99, 0x97,

    /* U+00FB "û" */
    0x25, 0x9, 0x99, 0x97,

    /* U+00FC "ü" */
    0x50, 0x99, 0x99, 0x70,

    /* U+00FD "ý" */
    0x11, 0x1, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+00FE "þ" */
    0x88, 0xe9, 0x99, 0xe8, 0x80,

    /* U+00FF "ÿ" */
    0x50, 0x23, 0x15, 0x28, 0x84, 0xc0,

    /* U+0100 "Ā" */
    0x70, 0x8, 0x45, 0x29, 0xd1, 0x88,

    /* U+0101 "ā" */
    0x70, 0x61, 0x79, 0x70,

    /* U+0102 "Ă" */
    0x8b, 0x80, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+0103 "ă" */
    0x96, 0x6, 0x17, 0x97,

    /* U+0104 "Ą" */
    0x21, 0x14, 0xa7, 0x46, 0x22, 0x8,

    /* U+0105 "ą" */
    0x61, 0x79, 0x72, 0x43,

    /* U+0106 "Ć" */
    0x11, 0x0, 0xe8, 0xc2, 0x10, 0x8b, 0x80,

    /* U+0107 "ć" */
    0x24, 0x6, 0x98, 0x96,

    /* U+0108 "Ĉ" */
    0x22, 0x80, 0xe8, 0xc2, 0x10, 0x8b, 0x80,

    /* U+0109 "ĉ" */
    0x25, 0x6, 0x98, 0x96,

    /* U+010A "Ċ" */
    0x20, 0x1d, 0x18, 0x42, 0x11, 0x70,

    /* U+010B "ċ" */
    0x20, 0x69, 0x89, 0x60,

    /* U+010C "Č" */
    0x51, 0x0, 0xe8, 0xc2, 0x10, 0x8b, 0x80,

    /* U+010D "č" */
    0x52, 0x6, 0x98, 0x96,

    /* U+010E "Ď" */
    0x51, 0x1, 0xe8, 0xc6, 0x31, 0x8f, 0x80,

    /* U+010F "ď" */
    0x14, 0x57, 0x24, 0x92, 0x47, 0x0,

    /* U+0110 "Đ" */
    0x79, 0x14, 0x7d, 0x45, 0x17, 0x80,

    /* U+0111 "đ" */
    0x11, 0xc4, 0xe9, 0x49, 0xc0,

    /* U+0112 "Ē" */
    0x70, 0x3f, 0x8, 0x7a, 0x10, 0xf8,

    /* U+0113 "ē" */
    0x70, 0x69, 0xf8, 0x60,

    /* U+0114 "Ĕ" */
    0x8b, 0x81, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+0115 "ĕ" */
    0x96, 0x6, 0x9f, 0x86,

    /* U+0116 "Ė" */
    0x20, 0x3f, 0x8, 0x7a, 0x10, 0xf8,

    /* U+0117 "ė" */
    0x20, 0x69, 0xf8, 0x60,

    /* U+0118 "Ę" */
    0xfc, 0x21, 0xe8, 0x43, 0xe2, 0x20, 0xc0,

    /* U+0119 "ę" */
    0x69, 0xf8, 0x72, 0x43,

    /* U+011A "Ě" */
    0x51, 0x1, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+011B "ě" */
    0x52, 0x6, 0x9f, 0x86,

    /* U+011C "Ĝ" */
    0x22, 0x80, 0xe8, 0xc2, 0x13, 0x8b, 0xc0,

    /* U+011D "ĝ" */
    0x25, 0x7, 0x99, 0x97, 0x16,

    /* U+011E "Ğ" */
    0x8b, 0x80, 0xe8, 0xc2, 0x13, 0x8b, 0xc0,

    /* U+011F "ğ" */
    0x96, 0x7, 0x99, 0x97, 0x16,

    /* U+0120 "Ġ" */
    0x20, 0x1d, 0x18, 0x42, 0x71, 0x78,

    /* U+0121 "ġ" */
    0x20, 0x79, 0x99, 0x71, 0x60,

    /* U+0122 "Ģ" */
    0x74, 0x61, 0x9, 0xc5, 0xe0, 0x22, 0x0,

    /* U+0123 "ģ" */
    0x24, 0x7, 0x99, 0x97, 0x16,

    /* U+0124 "Ĥ" */
    0x22, 0x81, 0x18, 0xc7, 0xf1, 0x8c, 0x40,

    /* U+0125 "ĥ" */
    0x25, 0x8, 0x8e, 0x99, 0x99,

    /* U+0126 "Ħ" */
    0x45, 0xfd, 0x13, 0xe4, 0x48, 0x91, 0x0,

    /* U+0127 "ħ" */
    0x47, 0x90, 0xe4, 0xa5, 0x20,

    /* U+0128 "Ĩ" */
    0x5a, 0xe, 0x44, 0x44, 0x4e,

    /* U+0129 "ĩ" */
    0x5a, 0xc, 0x44, 0x4e,

    /* U+012A "Ī" */
    0xe3, 0xa4, 0x92, 0xe0,

    /* U+012B "ī" */
    0xe3, 0x24, 0xb8,

    /* U+012C "Ĭ" */
    0x96, 0xe, 0x44, 0x44, 0x4e,

    /* U+012D "ĭ" */
    0x96, 0xc, 0x44, 0x4e,

    /* U+012E "Į" */
    0xe9, 0x24, 0xba, 0x8c,

    /* U+012F "į" */
    0x43, 0x24, 0xba, 0x8c,

    /* U+0130 "İ" */
    0x43, 0xa4, 0x92, 0xe0,

    /* U+0131 "ı" */
    0xc9, 0x2e,

    /* U+0132 "Ĳ" */
    0xe1, 0x41, 0x41, 0x41, 0x49, 0x49, 0xe6,

    /* U+0133 "ĳ" */
    0x44, 0xd, 0xd1, 0x45, 0x1e, 0x41, 0x18,

    /* U+0134 "Ĵ" */
    0x25, 0x1, 0x11, 0x19, 0x96,

    /* U+0135 "ĵ" */
    0x54, 0x72, 0x49, 0x38,

    /* U+0136 "Ķ" */
    0x8c, 0xa9, 0x8a, 0x4a, 0x20, 0x22, 0x0,

    /* U+0137 "ķ" */
    0x88, 0x9a, 0xca, 0x90, 0x24,

    /* U+0138 "ĸ" */
    0x9a, 0xca, 0x90,

    /* U+0139 "Ĺ" */
    0x48, 0x8, 0x88, 0x88, 0x8f,

    /* U+013A "ĺ" */
    0x28, 0x64, 0x92, 0x4c,

    /* U+013B "Ļ" */
    0x88, 0x88, 0x88, 0xf0, 0x24,

    /* U+013C "ļ" */
    0xc9, 0x24, 0x98, 0x50,

    /* U+013D "Ľ" */
    0xaa, 0x88, 0x88, 0xf0,

    /* U+013E "ľ" */
    0xd5, 0x44, 0x44, 0x60,

    /* U+013F "Ŀ" */
    0x88, 0x8a, 0x88, 0xf0,

    /* U+0140 "ŀ" */
    0xc4, 0x45, 0x44, 0x60,

    /* U+0141 "Ł" */
    0x42, 0x98, 0x8c, 0x21, 0xe0,

    /* U+0142 "ł" */
    0xc9, 0xac, 0x98,

    /* U+0143 "Ń" */
    0x11, 0x1, 0x1c, 0xe6, 0xb3, 0x9c, 0x40,

    /* U+0144 "ń" */
    0x24, 0xe, 0x99, 0x99,

    /* U+0145 "Ņ" */
    0x8e, 0x73, 0x59, 0xce, 0x20, 0x22, 0x0,

    /* U+0146 "ņ" */
    0xe9, 0x99, 0x90, 0x24,

    /* U+0147 "Ň" */
    0x51, 0x1, 0x1c, 0xe6, 0xb3, 0x9c, 0x40,

    /* U+0148 "ň" */
    0x52, 0xe, 0x99, 0x99,

    /* U+0149 "ŉ" */
    0x48, 0xe, 0x99, 0x99,

    /* U+014A "Ŋ" */
    0x8e, 0x73, 0x59, 0xce, 0x21, 0x30,

    /* U+014B "ŋ" */
    0xe9, 0x99, 0x91, 0x60,

    /* U+014C "Ō" */
    0x70, 0x1d, 0x18, 0xc6, 0x31, 0x70,

    /* U+014D "ō" */
    0x70, 0x69, 0x99, 0x60,

    /* U+014E "Ŏ" */
    0x8b, 0x80, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+014F "ŏ" */
    0x96, 0x6, 0x99, 0x96,

    /* U+0150 "Ő" */
    0x2a, 0x80, 0xe8, 0xc6, 0x31, 0x8b, 0x80,

    /* U+0151 "ő" */
    0x5a, 0x6, 0x99, 0x96,

    /* U+0152 "Œ" */
    0x7f, 0x22, 0x44, 0xe9, 0x12, 0x1f, 0x80,

    /* U+0153 "œ" */
    0x6d, 0x26, 0x7c, 0x86, 0xc0,

    /* U+0154 "Ŕ" */
    0x11, 0x1, 0xe8, 0xc7, 0xd2, 0x8c, 0x40,

    /* U+0155 "ŕ" */
    0x28, 0x5d, 0x24,

    /* U+0156 "Ŗ" */
    0xf4, 0x63, 0xe9, 0x46, 0x20, 0x22, 0x0,

    /* U+0157 "ŗ" */
    0xba, 0x48, 0xa,

    /* U+0158 "Ř" */
    0x51, 0x1, 0xe8, 0xc7, 0xd2, 0x8c, 0x40,

    /* U+0159 "ř" */
    0xa8, 0x5d, 0x24,

    /* U+015A "Ś" */
    0x11, 0x0, 0xe8, 0xc1, 0xc1, 0x8b, 0x80,

    /* U+015B "ś" */
    0x24, 0x7, 0x86, 0x1e,

    /* U+015C "Ŝ" */
    0x22, 0x80, 0xe8, 0xc1, 0xc1, 0x8b, 0x80,

    /* U+015D "ŝ" */
    0x25, 0x7, 0x86, 0x1e,

    /* U+015E "Ş" */
    0x74, 0x60, 0xe0, 0xc5, 0xc4, 0x13, 0x0,

    /* U+015F "ş" */
    0x78, 0x61, 0xe4, 0x2c,

    /* U+0160 "Š" */
    0x51, 0x0, 0xe8, 0xc1, 0xc1, 0x8b, 0x80,

    /* U+0161 "š" */
    0x52, 0x7, 0x86, 0x1e,

    /* U+0162 "Ţ" */
    0xf9, 0x8, 0x42, 0x10, 0x82, 0x60,

    /* U+0163 "ţ" */
    0x44, 0xf4, 0x44, 0x32, 0x16,

    /* U+0164 "Ť" */
    0x51, 0x1, 0xf2, 0x10, 0x84, 0x21, 0x0,

    /* U+0165 "ť" */
    0x15, 0x4f, 0x44, 0x43,

    /* U+0166 "Ŧ" */
    0xf9, 0x8, 0xe2, 0x10, 0x80,

    /* U+0167 "ŧ" */
    0x44, 0xf4, 0xf4, 0x30,

    /* U+0168 "Ũ" */
    0x6c, 0x81, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+0169 "ũ" */
    0x6c, 0x81, 0x29, 0x4a, 0x4e,

    /* U+016A "Ū" */
    0x70, 0x23, 0x18, 0xc6, 0x31, 0x70,

    /* U+016B "ū" */
    0x70, 0x99, 0x99, 0x70,

    /* U+016C "Ŭ" */
    0x8b, 0x81, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+016D "ŭ" */
    0x96, 0x9, 0x99, 0x97,

    /* U+016E "Ů" */
    0x22, 0x88, 0x8, 0xc6, 0x31, 0x8c, 0x5c,

    /* U+016F "ů" */
    0x25, 0x20, 0x99, 0x99, 0x70,

    /* U+0170 "Ű" */
    0x2a, 0x81, 0x18, 0xc6, 0x31, 0x8b, 0x80,

    /* U+0171 "ű" */
    0x5a, 0x9, 0x99, 0x97,

    /* U+0172 "Ų" */
    0x8c, 0x63, 0x18, 0xc5, 0xc4, 0x41, 0x80,

    /* U+0173 "ų" */
    0x99, 0x99, 0x72, 0x43,

    /* U+0174 "Ŵ" */
    0x10, 0x50, 0x4, 0x99, 0x32, 0x6a, 0xd5, 0x44,
    0x88,

    /* U+0175 "ŵ" */
    0x22, 0x81, 0x5a, 0xd5, 0x4a,

    /* U+0176 "Ŷ" */
    0x22, 0x81, 0x18, 0xa9, 0x44, 0x21, 0x0,

    /* U+0177 "ŷ" */
    0x22, 0x81, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+0178 "Ÿ" */
    0x50, 0x23, 0x15, 0x28, 0x84, 0x20,

    /* U+0179 "Ź" */
    0x11, 0x1, 0xf0, 0x88, 0x88, 0x87, 0xc0,

    /* U+017A "ź" */
    0x24, 0xf, 0x24, 0x8f,

    /* U+017B "Ż" */
    0x20, 0x3e, 0x11, 0x11, 0x10, 0xf8,

    /* U+017C "ż" */
    0x20, 0xf2, 0x48, 0xf0,

    /* U+017D "Ž" */
    0x51, 0x1, 0xf0, 0x88, 0x88, 0x87, 0xc0,

    /* U+017E "ž" */
    0x52, 0xf, 0x24, 0x8f,

    /* U+017F "ſ" */
    0x34, 0xc4, 0x44, 0x40,

    /* U+0218 "Ș" */
    0x74, 0x60, 0xe0, 0xc5, 0xc0, 0x22, 0x0,

    /* U+0219 "ș" */
    0x78, 0x61, 0xe0, 0x24,

    /* U+021A "Ț" */
    0xf9, 0x8, 0x42, 0x10, 0x80, 0x22, 0x0,

    /* U+021B "ț" */
    0x44, 0xf4, 0x44, 0x30, 0x24,

    /* U+0400 "Ѐ" */
    0x41, 0x1, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+0401 "Ё" */
    0x50, 0x3f, 0x8, 0x7a, 0x10, 0xf8,

    /* U+0403 "Ѓ" */
    0x24, 0xf, 0x88, 0x88, 0x88,

    /* U+0404 "Є" */
    0x74, 0x61, 0xc8, 0x45, 0xc0,

    /* U+0405 "Ѕ" */
    0x74, 0x60, 0xe0, 0xc5, 0xc0,

    /* U+0406 "І" */
    0xe9, 0x24, 0xb8,

    /* U+0407 "Ї" */
    0xa3, 0xa4, 0x92, 0xe0,

    /* U+0408 "Ј" */
    0x11, 0x11, 0x99, 0x60,

    /* U+040C "Ќ" */
    0x11, 0x1, 0x19, 0x53, 0x14, 0x94, 0x40,

    /* U+040D "Ѝ" */
    0x41, 0x1, 0x19, 0xce, 0xb9, 0xcc, 0x40,

    /* U+040E "Ў" */
    0x8b, 0x81, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+040F "Џ" */
    0x8c, 0x63, 0x18, 0xc7, 0xe4, 0x20,

    /* U+0410 "А" */
    0x21, 0x14, 0xa7, 0x46, 0x20,

    /* U+0411 "Б" */
    0xf4, 0x21, 0xe8, 0xc7, 0xc0,

    /* U+0412 "В" */
    0xf4, 0x63, 0xe8, 0xc7, 0xc0,

    /* U+0413 "Г" */
    0xf8, 0x88, 0x88, 0x80,

    /* U+0414 "Д" */
    0x79, 0x24, 0x92, 0x8a, 0x2f, 0xe1, 0x84,

    /* U+0415 "Е" */
    0xfc, 0x21, 0xe8, 0x43, 0xe0,

    /* U+0416 "Ж" */
    0x92, 0xa9, 0x51, 0xc5, 0x52, 0x64, 0x80,

    /* U+0417 "З" */
    0x74, 0x42, 0x60, 0xc5, 0xc0,

    /* U+0418 "И" */
    0x8c, 0xe7, 0x5c, 0xe6, 0x20,

    /* U+0419 "Й" */
    0x8b, 0x81, 0x19, 0xce, 0xb9, 0xcc, 0x40,

    /* U+041A "К" */
    0x8c, 0xa9, 0x8a, 0x4a, 0x20,

    /* U+041B "Л" */
    0x7a, 0x52, 0x94, 0xa6, 0x20,

    /* U+041C "М" */
    0x83, 0x8f, 0x1d, 0x5a, 0xb2, 0x64, 0x80,

    /* U+041D "Н" */
    0x8c, 0x63, 0xf8, 0xc6, 0x20,

    /* U+041E "О" */
    0x74, 0x63, 0x18, 0xc5, 0xc0,

    /* U+041F "П" */
    0xfc, 0x63, 0x18, 0xc6, 0x20,

    /* U+0420 "Р" */
    0xf4, 0x63, 0xe8, 0x42, 0x0,

    /* U+0421 "С" */
    0x74, 0x61, 0x8, 0x45, 0xc0,

    /* U+0422 "Т" */
    0xf9, 0x8, 0x42, 0x10, 0x80,

    /* U+0423 "У" */
    0x8c, 0x54, 0xa2, 0x13, 0x0,

    /* U+0424 "Ф" */
    0x10, 0xfa, 0x4c, 0x99, 0x2f, 0x84, 0x0,

    /* U+0425 "Х" */
    0x8c, 0x54, 0x45, 0x46, 0x20,

    /* U+0426 "Ц" */
    0x8a, 0x28, 0xa2, 0x8a, 0x2f, 0xc1, 0x4,

    /* U+0427 "Ч" */
    0x8c, 0x66, 0xd0, 0x84, 0x20,

    /* U+0428 "Ш" */
    0x93, 0x26, 0x4c, 0x99, 0x32, 0x7f, 0x80,

    /* U+0429 "Щ" */
    0x92, 0x92, 0x92, 0x92, 0x92, 0x92, 0xff, 0x1,
    0x1,

    /* U+042A "Ъ" */
    0xc1, 0x4, 0x1e, 0x45, 0x17, 0x80,

    /* U+042B "Ы" */
    0x83, 0x6, 0xf, 0x98, 0xb1, 0x7c, 0x80,

    /* U+042C "Ь" */
    0x84, 0x21, 0xe8, 0xc7, 0xc0,

    /* U+042D "Э" */
    0x74, 0x42, 0x70, 0xc5, 0xc0,

    /* U+042E "Ю" */
    0x9d, 0x46, 0x8f, 0x1a, 0x34, 0x67, 0x0,

    /* U+042F "Я" */
    0x7c, 0x62, 0xf4, 0xc6, 0x20,

    /* U+0430 "а" */
    0x61, 0x79, 0x70,

    /* U+0431 "б" */
    0x16, 0x8e, 0x99, 0x60,

    /* U+0432 "в" */
    0xe9, 0xe9, 0xe0,

    /* U+0433 "г" */
    0xf2, 0x48,

    /* U+0434 "д" */
    0x72, 0x95, 0x2f, 0xc6, 0x20,

    /* U+0435 "е" */
    0x69, 0xf8, 0x60,

    /* U+0436 "ж" */
    0xad, 0x5d, 0x5a, 0x80,

    /* U+0437 "з" */
    0xe1, 0x61, 0xe0,

    /* U+0438 "и" */
    0x9b, 0xd9, 0x90,

    /* U+0439 "й" */
    0x96, 0x9, 0xbd, 0x99,

    /* U+043A "к" */
    0x9a, 0xca, 0x90,

    /* U+043B "л" */
    0x7a, 0x52, 0x98, 0x80,

    /* U+043C "м" */
    0x8e, 0xf7, 0x5a, 0x80,

    /* U+043D "н" */
    0x99, 0xf9, 0x90,

    /* U+043E "о" */
    0x69, 0x99, 0x60,

    /* U+043F "п" */
    0xf9, 0x99, 0x90,

    /* U+0440 "р" */
    0xe9, 0x99, 0xe8, 0x80,

    /* U+0441 "с" */
    0x69, 0x89, 0x60,

    /* U+0442 "т" */
    0xf9, 0x8, 0x42, 0x0,

    /* U+0443 "у" */
    0x8c, 0x54, 0xa2, 0x13, 0x0,

    /* U+0444 "ф" */
    0x21, 0x1d, 0x5a, 0xd5, 0xc4, 0x20,

    /* U+0445 "х" */
    0x8a, 0x88, 0xa8, 0x80,

    /* U+0446 "ц" */
    0x94, 0xa5, 0x2f, 0x84, 0x20,

    /* U+0447 "ч" */
    0x99, 0x71, 0x10,

    /* U+0448 "ш" */
    0xad, 0x6b, 0x5f, 0x80,

    /* U+0449 "щ" */
    0xaa, 0xaa, 0xaa, 0xfc, 0x10, 0x40,

    /* U+044A "ъ" */
    0xc2, 0x1c, 0x97, 0x0,

    /* U+044B "ы" */
    0x86, 0x1e, 0x65, 0xe4,

    /* U+044C "ь" */
    0x88, 0xe9, 0xe0,

    /* U+044D "э" */
    0xe1, 0x71, 0xe0,

    /* U+044E "ю" */
    0x9a, 0x9e, 0x69, 0x98,

    /* U+044F "я" */
    0x79, 0x75, 0x90,

    /* U+0450 "ѐ" */
    0x42, 0x6, 0x9f, 0x86,

    /* U+0451 "ё" */
    0x50, 0x69, 0xf8, 0x60,

    /* U+0453 "ѓ" */
    0x28, 0x79, 0x24,

    /* U+0454 "є" */
    0x78, 0xe8, 0x70,

    /* U+0455 "ѕ" */
    0x78, 0x61, 0xe0,

    /* U+0456 "і" */
    0x43, 0x24, 0xb8,

    /* U+0457 "ї" */
    0xa3, 0x24, 0xb8,

    /* U+0458 "ј" */
    0x23, 0x92, 0x49, 0xc0,

    /* U+045B "ћ" */
    0x47, 0x90, 0xe4, 0xa5, 0x20,

    /* U+045C "ќ" */
    0x24, 0x9, 0xac, 0xa9,

    /* U+045D "ѝ" */
    0x42, 0x9, 0xbd, 0x99,

    /* U+045E "ў" */
    0x49, 0x81, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+045F "џ" */
    0x99, 0x99, 0xf2, 0x20,

    /* U+0464 "Ѥ" */
    0x9d, 0x46, 0x87, 0xca, 0x14, 0x67, 0x0,

    /* U+0465 "ѥ" */
    0x9a, 0x9f, 0x29, 0x98,

    /* U+0470 "Ѱ" */
    0x93, 0x26, 0x4c, 0x97, 0xc2, 0x4, 0x0,

    /* U+0471 "ѱ" */
    0xad, 0x6b, 0x57, 0x10, 0x80,

    /* U+0472 "Ѳ" */
    0x74, 0x63, 0xf8, 0xc5, 0xc0,

    /* U+0473 "ѳ" */
    0x69, 0xf9, 0x60,

    /* U+0478 "Ѹ" */
    0x70, 0x11, 0x2, 0x28, 0xc5, 0x18, 0x95, 0x12,
    0x9c, 0x20, 0x4, 0x3, 0x0,

    /* U+0479 "ѹ" */
    0x64, 0x65, 0x19, 0x2a, 0x4a, 0x61, 0x0, 0x40,
    0x60,

    /* U+0490 "Ґ" */
    0x11, 0xf8, 0x88, 0x88, 0x80,

    /* U+0491 "ґ" */
    0x27, 0xc9, 0x20,

    /* U+049E "Ҟ" */
    0x47, 0xa5, 0x18, 0x51, 0x24, 0x40,

    /* U+049F "ҟ" */
    0x47, 0x12, 0xa6, 0x29, 0x20,

    /* U+04AE "Ү" */
    0x8c, 0x54, 0xa2, 0x10, 0x80,

    /* U+04AF "ү" */
    0x8c, 0x54, 0xa2, 0x10, 0x80,

    /* U+04B0 "Ұ" */
    0x8c, 0x54, 0xaf, 0x90, 0x80,

    /* U+04B1 "ұ" */
    0x8c, 0x54, 0xaf, 0x90, 0x80,

    /* U+04BA "Һ" */
    0x84, 0x21, 0x6c, 0xc6, 0x20,

    /* U+04BB "һ" */
    0x88, 0xe9, 0x99, 0x90,

    /* U+04C0 "Ӏ" */
    0xe9, 0x24, 0xb8,

    /* U+04C1 "Ӂ" */
    0x44, 0x70, 0x4, 0x95, 0x4a, 0x8e, 0x2a, 0x93,
    0x24,

    /* U+04C2 "ӂ" */
    0x8b, 0x81, 0x5a, 0xba, 0xb5,

    /* U+04C7 "Ӈ" */
    0x8c, 0x63, 0xf8, 0xc6, 0x21, 0x30,

    /* U+04C8 "ӈ" */
    0x99, 0xf9, 0x91, 0x60,

    /* U+04CF "ӏ" */
    0xe9, 0x24, 0xb8,

    /* U+04D0 "Ӑ" */
    0x8b, 0x80, 0x42, 0x29, 0x4e, 0x8c, 0x40,

    /* U+04D1 "ӑ" */
    0x96, 0x6, 0x17, 0x97,

    /* U+04D2 "Ӓ" */
    0x50, 0x8, 0x45, 0x29, 0xd1, 0x88,

    /* U+04D3 "ӓ" */
    0x50, 0x61, 0x79, 0x70,

    /* U+04D4 "Ӕ" */
    0x3e, 0x61, 0x42, 0xe7, 0x12, 0x27, 0x80,

    /* U+04D5 "ӕ" */
    0x6c, 0x25, 0xfc, 0x86, 0xc0,

    /* U+04D6 "Ӗ" */
    0x8b, 0x81, 0xf8, 0x43, 0xd0, 0x87, 0xc0,

    /* U+04D7 "ӗ" */
    0x96, 0x6, 0x9f, 0x86,

    /* U+04D8 "Ә" */
    0x74, 0x43, 0xf8, 0xc5, 0xc0,

    /* U+04D9 "ә" */
    0x61, 0xf9, 0x60,

    /* U+04DA "Ӛ" */
    0x50, 0x1d, 0x10, 0xfe, 0x31, 0x70,

    /* U+04DB "ӛ" */
    0x50, 0x61, 0xf9, 0x60,

    /* U+04DC "Ӝ" */
    0x28, 0x2, 0x4a, 0xa5, 0x47, 0x15, 0x49, 0x92,

    /* U+04DD "ӝ" */
    0x50, 0x2b, 0x57, 0x56, 0xa0,

    /* U+04DE "Ӟ" */
    0x50, 0x1d, 0x10, 0x98, 0x31, 0x70,

    /* U+04DF "ӟ" */
    0x50, 0xe1, 0x61, 0xe0,

    /* U+04E2 "Ӣ" */
    0x70, 0x23, 0x39, 0xd7, 0x39, 0x88,

    /* U+04E3 "ӣ" */
    0x70, 0x9b, 0xd9, 0x90,

    /* U+04E4 "Ӥ" */
    0x50, 0x23, 0x39, 0xd7, 0x39, 0x88,

    /* U+04E5 "ӥ" */
    0x50, 0x9b, 0xd9, 0x90,

    /* U+04E6 "Ӧ" */
    0x50, 0x1d, 0x18, 0xc6, 0x31, 0x70,

    /* U+04E7 "ӧ" */
    0x50, 0x69, 0x99, 0x60,

    /* U+04E8 "Ө" */
    0x74, 0x63, 0xf8, 0xc5, 0xc0,

    /* U+04E9 "ө" */
    0x69, 0xf9, 0x60,

    /* U+04EA "Ӫ" */
    0x50, 0x1d, 0x18, 0xfe, 0x31, 0x70,

    /* U+04EB "ӫ" */
    0x50, 0x69, 0xf9, 0x60,

    /* U+04EC "Ӭ" */
    0x50, 0x1d, 0x10, 0x9c, 0x31, 0x70,

    /* U+04ED "ӭ" */
    0x50, 0xe1, 0x71, 0xe0,

    /* U+04EE "Ӯ" */
    0x70, 0x23, 0x15, 0x28, 0x84, 0xc0,

    /* U+04EF "ӯ" */
    0x70, 0x23, 0x15, 0x28, 0x84, 0xc0,

    /* U+04F0 "Ӱ" */
    0x50, 0x23, 0x15, 0x28, 0x84, 0xc0,

    /* U+04F1 "ӱ" */
    0x50, 0x23, 0x15, 0x28, 0x84, 0xc0,

    /* U+04F2 "Ӳ" */
    0x2a, 0x81, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+04F3 "ӳ" */
    0x2a, 0x81, 0x18, 0xa9, 0x44, 0x26, 0x0,

    /* U+04F4 "Ӵ" */
    0x50, 0x23, 0x19, 0xb4, 0x21, 0x8,

    /* U+04F5 "ӵ" */
    0x50, 0x99, 0x71, 0x10,

    /* U+04F6 "Ӷ" */
    0xf8, 0x88, 0x88, 0xc4, 0x40,

    /* U+04F7 "ӷ" */
    0xf2, 0x4c, 0x90,

    /* U+04F8 "Ӹ" */
    0x28, 0x2, 0xc, 0x18, 0x3e, 0x62, 0xc5, 0xf2,

    /* U+04F9 "ӹ" */
    0x28, 0x8, 0x61, 0xe6, 0x5e, 0x40,

    /* U+2013 "–" */
    0xf0,

    /* U+2014 "—" */
    0xff, 0x80,

    /* U+2018 "‘" */
    0x68,

    /* U+2019 "’" */
    0x58,

    /* U+201A "‚" */
    0x58,

    /* U+201B "‛" */
    0xa4,

    /* U+201C "“" */
    0x5a, 0xa0,

    /* U+201D "”" */
    0x55, 0xa0,

    /* U+201E "„" */
    0x55, 0xa0,

    /* U+2020 "†" */
    0x21, 0x9, 0xf2, 0x10, 0x84, 0x20,

    /* U+2021 "‡" */
    0x21, 0x3e, 0x42, 0x13, 0xe4, 0x20,

    /* U+2022 "•" */
    0x6f, 0xf6,

    /* U+2026 "…" */
    0xa8,

    /* U+2030 "‰" */
    0x44, 0x54, 0x12, 0x2, 0x2, 0x51, 0x55, 0x14,

    /* U+2122 "™" */
    0xe8, 0xa6, 0xd2, 0xa9, 0x10
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 80, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1, .adv_w = 64, .box_w = 1, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2, .adv_w = 96, .box_w = 3, .box_h = 2, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 3, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 8, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 14, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 21, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 27, .adv_w = 64, .box_w = 1, .box_h = 2, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 28, .adv_w = 96, .box_w = 3, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 32, .adv_w = 96, .box_w = 3, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 36, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 40, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 44, .adv_w = 64, .box_w = 2, .box_h = 3, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 45, .adv_w = 96, .box_w = 5, .box_h = 1, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 46, .adv_w = 64, .box_w = 1, .box_h = 1, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 47, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 52, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 56, .adv_w = 80, .box_w = 3, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 59, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 63, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 67, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 71, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 75, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 79, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 83, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 87, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 91, .adv_w = 64, .box_w = 1, .box_h = 5, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 92, .adv_w = 64, .box_w = 2, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 94, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 96, .adv_w = 96, .box_w = 5, .box_h = 3, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 98, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 100, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 105, .adv_w = 96, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 110, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 115, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 120, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 125, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 130, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 135, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 140, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 145, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 150, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 153, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 157, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 162, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 166, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 173, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 178, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 183, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 188, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 193, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 198, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 203, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 208, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 213, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 218, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 225, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 230, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 235, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 240, .adv_w = 96, .box_w = 3, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 244, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 249, .adv_w = 96, .box_w = 3, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 253, .adv_w = 64, .box_w = 3, .box_h = 2, .ofs_x = 0, .ofs_y = 5},
    {.bitmap_index = 254, .adv_w = 80, .box_w = 4, .box_h = 1, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 255, .adv_w = 80, .box_w = 2, .box_h = 2, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 256, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 259, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 263, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 266, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 270, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 273, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 277, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 281, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 285, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 288, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 292, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 296, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 299, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 303, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 306, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 309, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 313, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 317, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 319, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 322, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 326, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 329, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 333, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 337, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 341, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 346, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 349, .adv_w = 112, .box_w = 4, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 354, .adv_w = 64, .box_w = 1, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 356, .adv_w = 112, .box_w = 4, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 361, .adv_w = 96, .box_w = 5, .box_h = 3, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 363, .adv_w = 80, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 364, .adv_w = 64, .box_w = 1, .box_h = 7, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 365, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 370, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 375, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 379, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 384, .adv_w = 64, .box_w = 1, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 386, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 391, .adv_w = 96, .box_w = 3, .box_h = 1, .ofs_x = 1, .ofs_y = 6},
    {.bitmap_index = 392, .adv_w = 160, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 403, .adv_w = 80, .box_w = 4, .box_h = 4, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 405, .adv_w = 112, .box_w = 6, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 409, .adv_w = 96, .box_w = 5, .box_h = 3, .ofs_x = 0, .ofs_y = 2},
    {.bitmap_index = 411, .adv_w = 160, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 419, .adv_w = 80, .box_w = 4, .box_h = 1, .ofs_x = 0, .ofs_y = 6},
    {.bitmap_index = 420, .adv_w = 64, .box_w = 3, .box_h = 3, .ofs_x = 0, .ofs_y = 5},
    {.bitmap_index = 422, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 426, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 428, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 430, .adv_w = 80, .box_w = 2, .box_h = 2, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 431, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 435, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 441, .adv_w = 64, .box_w = 1, .box_h = 1, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 442, .adv_w = 80, .box_w = 3, .box_h = 3, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 444, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 446, .adv_w = 80, .box_w = 4, .box_h = 4, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 448, .adv_w = 112, .box_w = 6, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 452, .adv_w = 160, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 463, .adv_w = 160, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 474, .adv_w = 160, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 485, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 490, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 497, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 504, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 511, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 518, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 524, .adv_w = 96, .box_w = 5, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 531, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 538, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 545, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 552, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 559, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 566, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 572, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 576, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 580, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 584, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 588, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 594, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 601, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 608, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 615, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 622, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 629, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 635, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 639, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 644, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 651, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 658, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 665, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 671, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 678, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 683, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 687, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 691, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 695, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 699, .adv_w = 80, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 704, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 708, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 713, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 718, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 722, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 726, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 730, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 734, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 738, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 741, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 744, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 747, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 750, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 754, .adv_w = 80, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 759, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 763, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 767, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 771, .adv_w = 80, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 776, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 780, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 784, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 788, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 792, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 796, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 800, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 804, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 811, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 816, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 822, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 828, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 832, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 839, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 843, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 849, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 853, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 860, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 864, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 871, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 875, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 881, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 885, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 892, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 896, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 903, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 909, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 915, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 920, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 926, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 930, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 937, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 941, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 947, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 951, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 958, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 962, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 969, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 973, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 980, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 985, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 992, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 997, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1003, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1008, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1015, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1020, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1027, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1032, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1039, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1044, .adv_w = 64, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1049, .adv_w = 64, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1053, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1057, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1060, .adv_w = 64, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1065, .adv_w = 64, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1069, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1073, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1077, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1081, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1083, .adv_w = 144, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1090, .adv_w = 112, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1097, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1102, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1106, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1113, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1118, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1121, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1126, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1130, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1135, .adv_w = 64, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1139, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1143, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1147, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1151, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1155, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1160, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1163, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1170, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1174, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1181, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1185, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1192, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1196, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1200, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1206, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1210, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1216, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1220, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1227, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1231, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1238, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1242, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1249, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1254, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1261, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1264, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1271, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1274, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1281, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1284, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1291, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1295, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1302, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1306, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1313, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1317, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1324, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1328, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1334, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1339, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1346, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1350, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1355, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1359, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1366, .adv_w = 80, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1371, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1377, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1381, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1388, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1392, .adv_w = 96, .box_w = 5, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1399, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1404, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1411, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1415, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1422, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1426, .adv_w = 128, .box_w = 7, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1435, .adv_w = 96, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1440, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1447, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1454, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1460, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1467, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1471, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1477, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1481, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1488, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1492, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1496, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1503, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1507, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1514, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1519, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1526, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1532, .adv_w = 80, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1537, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1542, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1547, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1550, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1554, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1558, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1565, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1572, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1579, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1585, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1590, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1595, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1600, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1604, .adv_w = 112, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1611, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1616, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1623, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1628, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1633, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1640, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1645, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1650, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1657, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1662, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1667, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1672, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1677, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1682, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1687, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1692, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1699, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1704, .adv_w = 112, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1711, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1716, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1723, .adv_w = 144, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1732, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1738, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1745, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1750, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1755, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1762, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1767, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1770, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1774, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1777, .adv_w = 64, .box_w = 3, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1779, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1784, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1787, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1791, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1794, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1797, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1801, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1804, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1808, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1812, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1815, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1818, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1821, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1825, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1828, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1832, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1837, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1843, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1847, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1852, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1855, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1859, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1865, .adv_w = 96, .box_w = 5, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1869, .adv_w = 112, .box_w = 6, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1873, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1876, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1879, .adv_w = 112, .box_w = 6, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1883, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1886, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1890, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1894, .adv_w = 64, .box_w = 3, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1897, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1900, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1903, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1906, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1909, .adv_w = 64, .box_w = 3, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1913, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1918, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1922, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1926, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1933, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1937, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1944, .adv_w = 112, .box_w = 6, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1948, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1955, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1960, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1965, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1968, .adv_w = 192, .box_w = 11, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1981, .adv_w = 176, .box_w = 10, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1990, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1995, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1998, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2004, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2009, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2014, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2019, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2024, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2029, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2034, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2038, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2041, .adv_w = 128, .box_w = 7, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2050, .adv_w = 96, .box_w = 5, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2055, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2061, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2065, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2068, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2075, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2079, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2085, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2089, .adv_w = 128, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2096, .adv_w = 128, .box_w = 7, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2101, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2108, .adv_w = 80, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2112, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2117, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2120, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2126, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2130, .adv_w = 128, .box_w = 7, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2138, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2143, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2149, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2153, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2159, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2163, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2169, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2173, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2179, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2183, .adv_w = 96, .box_w = 5, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2188, .adv_w = 80, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2191, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2197, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2201, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2207, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2211, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2217, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2223, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2229, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2235, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2242, .adv_w = 96, .box_w = 5, .box_h = 10, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2249, .adv_w = 96, .box_w = 5, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2255, .adv_w = 80, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2259, .adv_w = 80, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2264, .adv_w = 64, .box_w = 3, .box_h = 7, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 2267, .adv_w = 128, .box_w = 7, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2275, .adv_w = 112, .box_w = 6, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2281, .adv_w = 80, .box_w = 4, .box_h = 1, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 2282, .adv_w = 160, .box_w = 9, .box_h = 1, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 2284, .adv_w = 80, .box_w = 2, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 2285, .adv_w = 80, .box_w = 2, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 2286, .adv_w = 80, .box_w = 2, .box_h = 3, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 2287, .adv_w = 80, .box_w = 2, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 2288, .adv_w = 112, .box_w = 4, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 2290, .adv_w = 112, .box_w = 4, .box_h = 3, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 2292, .adv_w = 112, .box_w = 4, .box_h = 3, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 2294, .adv_w = 160, .box_w = 5, .box_h = 9, .ofs_x = 2, .ofs_y = -1},
    {.bitmap_index = 2300, .adv_w = 160, .box_w = 5, .box_h = 9, .ofs_x = 2, .ofs_y = -1},
    {.bitmap_index = 2306, .adv_w = 160, .box_w = 4, .box_h = 4, .ofs_x = 3, .ofs_y = 2},
    {.bitmap_index = 2308, .adv_w = 128, .box_w = 5, .box_h = 1, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 2309, .adv_w = 160, .box_w = 9, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 2317, .adv_w = 160, .box_w = 9, .box_h = 4, .ofs_x = 0, .ofs_y = 4}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_3[] = {
    0x0, 0x1, 0x2, 0x3, 0x1e8, 0x1e9, 0x1eb, 0x1ec,
    0x1ed, 0x1ee, 0x1ef, 0x1f0
};

static const uint16_t unicode_list_5[] = {
    0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x8, 0x9,
    0xa, 0xb, 0xc, 0x11, 0x12, 0x1d, 0x1e, 0x1f,
    0x20, 0x25, 0x26, 0x3d, 0x3e, 0x4b, 0x4c, 0x5b,
    0x5c, 0x5d, 0x5e, 0x67, 0x68, 0x6d, 0x6e, 0x6f,
    0x74, 0x75
};

static const uint16_t unicode_list_8[] = {
    0x0, 0x1, 0x5, 0x6, 0x7, 0x8, 0x9, 0xa,
    0xb, 0xd, 0xe, 0xf, 0x13, 0x1d, 0x10f
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 160, .range_length = 13, .glyph_id_start = 96,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 174, .range_length = 210, .glyph_id_start = 109,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 536, .range_length = 497, .glyph_id_start = 319,
        .unicode_list = unicode_list_3, .glyph_id_ofs_list = NULL, .list_length = 12, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    },
    {
        .range_start = 1036, .range_length = 70, .glyph_id_start = 331,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 1107, .range_length = 118, .glyph_id_start = 401,
        .unicode_list = unicode_list_5, .glyph_id_ofs_list = NULL, .list_length = 34, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    },
    {
        .range_start = 1231, .range_length = 17, .glyph_id_start = 435,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 1250, .range_length = 24, .glyph_id_start = 452,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 8211, .range_length = 272, .glyph_id_start = 476,
        .unicode_list = unicode_list_8, .glyph_id_ofs_list = NULL, .list_length = 15, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Map glyph_ids to kern left classes*/
static const uint8_t kern_left_class_mapping[] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    1, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 2, 0, 0, 0, 0, 3,
    0, 0, 0, 0, 0, 4, 0, 0,
    0, 5, 0, 0, 0, 6, 0, 7,
    8, 0, 7, 0, 0, 9, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 10,
    0, 0, 11, 0, 0, 11, 0, 0,
    0, 0, 0, 12, 0, 0, 0, 8,
    8, 0, 8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 2,
    2, 2, 2, 2, 2, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 7, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 11, 13, 13, 13, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 8, 0, 8, 2,
    0, 2, 0, 14, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 15, 0,
    16, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    13, 0, 13, 0, 13, 0, 0, 0,
    11, 0, 0, 0, 0, 0, 0, 0,
    4, 11, 4, 11, 4, 0, 4, 0,
    4, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 10, 0, 17, 0,
    10, 0, 0, 0, 0, 0, 0, 0,
    0, 6, 0, 6, 0, 6, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 8, 8, 7, 8, 7,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 6, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0
};

/*Map glyph_ids to kern right classes*/
static const uint8_t kern_right_class_mapping[] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 1, 0, 2,
    3, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 4, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 5, 0, 5,
    6, 0, 5, 0, 0, 7, 0, 0,
    0, 0, 8, 0, 9, 9, 9, 10,
    11, 0, 12, 13, 0, 5, 12, 12,
    9, 12, 9, 12, 9, 10, 12, 10,
    14, 12, 14, 12, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 4,
    4, 4, 4, 4, 4, 4, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 5, 0, 0, 8,
    8, 8, 15, 8, 8, 8, 9, 9,
    9, 9, 9, 0, 12, 0, 0, 0,
    0, 9, 9, 9, 0, 9, 0, 9,
    12, 12, 12, 12, 14, 0, 14, 4,
    8, 4, 16, 4, 8, 0, 9, 0,
    9, 0, 9, 0, 9, 0, 9, 0,
    9, 0, 9, 0, 17, 0, 9, 0,
    9, 0, 9, 0, 11, 0, 0, 0,
    11, 0, 11, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 12, 0,
    12, 0, 12, 0, 18, 0, 0, 12,
    0, 5, 0, 19, 0, 5, 0, 5,
    0, 6, 0, 12, 0, 12, 0, 12,
    0, 0, 12, 0, 9, 0, 17, 0,
    0, 0, 9, 0, 12, 0, 12, 0,
    0, 0, 9, 0, 9, 0, 9, 0,
    9, 5, 10, 5, 10, 5, 14, 0,
    0, 0, 12, 0, 0, 0, 12, 0,
    0, 0, 12, 6, 14, 5, 14, 5,
    0, 12, 0, 12, 0, 12, 0, 0,
    9, 5, 10, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0
};

/*Kern values between classes*/
static const int8_t kern_class_values[] =
{
    0, 0, -16, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -16,
    0, 0, 0, 0, -16, 0, 0, -16,
    0, 0, 0, 0, -16, -16, -16, -16,
    0, -16, 0, 0, 0, -16, -16, -16,
    -16, -16, -16, -16, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -16, -16, 0,
    0, 0, -16, 0, 0, -16, -16, 0,
    0, 0, -16, -16, -16, -16, 0, -16,
    0, 0, 0, -16, 0, 0, 0, 0,
    0, 0, 0, -16, 0, 0, 0, -16,
    -16, 0, -16, 0, 0, 0, -16, -16,
    -16, 0, -16, -16, -16, 0, 0, 0,
    0, 0, -16, -16, 0, -16, 0, 0,
    0, -16, -16, 0, -16, 0, 0, 0,
    0, 0, 0, 0, 0, -16, -16, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -16, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -16, -16, 0, 0, 0,
    0, 0, -16, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -16, 0, 0, 0, 0, -16,
    0, -16, -16, 0, 0, 0, 0, 0,
    -16, 0, 0, 0, 0, 0, 0, -16,
    -16, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -16, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -16, 0, 0, 0, 0,
    -16, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -16, -16, 0, 0, 0, 0,
    0, -16, -16, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -16, -16, 0,
    0, 0, 0, 0, -16, -16, 0, 0,
    0, 0, 0, 0, -16, -16, 0, 0,
    0, -16, 0, 0, 0, 0, 0, -16,
    0, 0, 0, 0, 0, 0, -16, -16,
    0, 0, 0
};


/*Collect the kern class' data in one place*/
static const lv_font_fmt_txt_kern_classes_t kern_classes =
{
    .class_pair_values   = kern_class_values,
    .left_class_mapping  = kern_left_class_mapping,
    .right_class_mapping = kern_right_class_mapping,
    .left_class_cnt      = 17,
    .right_class_cnt     = 19,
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
    .kern_dsc = &kern_classes,
    .kern_scale = 16,
    .cmap_num = 9,
    .bpp = 1,
    .kern_classes = 1,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t font_pixel_10 = {
#else
lv_font_t font_pixel_10 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 14,          /*The maximum line height required by the font*/
    .base_line = 3,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if FONT_PIXEL_10*/

