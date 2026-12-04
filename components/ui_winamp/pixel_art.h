#pragma once
// Pixel-exact drawing data ported from web/mockup.html: 7-segment digits, 16x16 weather sprites and the WMO code
// table. No LVGL or IDF here, so it is host-tested (test/pixel_art_test.cpp).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace ui::art {

// Segment bits a..g = bit 0..6.
constexpr uint8_t seg7_mask(char c)
{
    switch (c) {
    case '0': return 0b0111111;
    case '1': return 0b0000110;
    case '2': return 0b1011011;
    case '3': return 0b1001111;
    case '4': return 0b1100110;
    case '5': return 0b1101101;
    case '6': return 0b1111101;
    case '7': return 0b0000111;
    case '8': return 0b1111111;
    case '9': return 0b1101111;
    case '-': return 0b1000000;
    case 'C': return 0b0111001;
    case 'F': return 0b1110001;
    default: return 0;  // ' ' and unknown: all segments unlit (the dim "ghost 8")
    }
}

// Lays out a 7-segment string of height h, calling rect(x, y, w, h, lit) for every segment (unlit ones too, so the
// caller can draw the LCD ghost) and for ':' '.' and '^' (degree sign). Returns the total width.
template <typename Rect> int seg7(std::string_view s, int h, Rect &&rect)
{
    const auto rnd = [](double v) { return int(std::lround(v)); };
    const int t = std::max(2, rnd(h / 9.0)), w = rnd(h * .55), gap = std::max(2, rnd(t * 1.2)), m = h >> 1, ht = t >> 1;
    int x = 0;
    for (char ch : s) {
        if (ch == ':') {
            rect(x, rnd(h * .28), t, t, true);
            rect(x, rnd(h * .66), t, t, true);
            x += t + gap;
            continue;
        }
        if (ch == '.') {
            rect(x, h - t, t, t, true);
            x += t + gap;
            continue;
        }
        if (ch == '^') {  // degree: a small square ring
            rect(x, 0, 3 * t, t, true);
            rect(x, 2 * t, 3 * t, t, true);
            rect(x, 0, t, 3 * t, true);
            rect(x + 2 * t, 0, t, 3 * t, true);
            x += 3 * t + gap;
            continue;
        }
        const uint8_t lit = seg7_mask(ch);
        const int lo = m - ht + t;  // top of the lower vertical segments
        const int seg[7][4] = {
            {x + t, 0, w - 2 * t, t},           // a
            {x + w - t, t, t, m - ht - t},      // b
            {x + w - t, lo, t, h - t - lo},     // c
            {x + t, h - t, w - 2 * t, t},       // d
            {x, lo, t, h - t - lo},             // e
            {x, t, t, m - ht - t},              // f
            {x + t, m - ht, w - 2 * t, t},      // g
        };
        for (int i = 0; i < 7; i++) rect(seg[i][0], seg[i][1], seg[i][2], seg[i][3], (lit >> i) & 1);
        x += w + gap;
    }
    return x > 0 ? x - gap : 0;
}

enum class Icon : uint8_t { Sun, Moon, PartSun, PartMoon, Cloud, Rain, Storm, Snow, Fog };

// 16x16 sprite as 0xRRGGBB colors; 0 = transparent.
void sprite(Icon icon, uint32_t out[16][16]);

struct Wmo {
    const char *label;
    Icon icon;
};
// WMO weather interpretation code (Open-Meteo `weather_code`) -> label and icon.
Wmo wmo(int code, bool day);

// Classic 5x7 LED-sign font, ' ' (0x20) to '_' (0x5F): five column bytes per character, bit 0 = top row.
// led_text() maps any UTF-8 to that range: uppercase, Latin-1 accents folded (e -> E, n~ -> N), curly quotes and
// dashes made plain, anything else dropped.
inline constexpr int LED_FIRST = 0x20, LED_LAST = 0x5F;
const uint8_t *led_glyph(char c);  // 5 columns
std::string led_text(std::string_view utf8);

}  // namespace ui::art
