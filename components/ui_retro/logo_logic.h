#pragma once
// Station pictures for the cover saver, as plain RGB565 pixel work (no LVGL or IDF, so it is host-tested):
//   * compose(): a station's logo (RGBA, any size) scaled to fit the square, on a background taken from the logo itself;
//   * tile(): for a station with no logo, its mark ("Q104.3", "RP") in LED-sign dots on a color taken from its name.
// The same station always gets the same tile.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "pixel_art.h"

namespace ui::logo {

inline uint16_t rgb565(uint32_t c) { return uint16_t((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F)); }

inline uint32_t mix(uint32_t a, uint32_t b, float t)  // 0xRRGGBB, t = 0 -> a, 1 -> b
{
    uint32_t out = 0;
    for (int sh = 16; sh >= 0; sh -= 8)
        out |= uint32_t(std::lround(float(a >> sh & 255) * (1 - t) + float(b >> sh & 255) * t)) << sh;
    return out;
}

inline uint32_t hsv(int hue, float s, float v)
{
    const float h = float(hue % 360) / 60, c = v * s, x = c * (1 - std::fabs(std::fmod(h, 2.f) - 1)), m = v - c;
    float r, g, b;
    if (h < 1) r = c, g = x, b = 0;
    else if (h < 2) r = x, g = c, b = 0;
    else if (h < 3) r = 0, g = c, b = x;
    else if (h < 4) r = 0, g = x, b = c;
    else if (h < 5) r = x, g = 0, b = c;
    else r = c, g = 0, b = x;
    const auto ch = [&](float f) { return uint32_t(std::lround((f + m) * 255)); };
    return ch(r) << 16 | ch(g) << 8 | ch(b);
}

inline uint32_t hash(std::string_view s)  // FNV-1a
{
    uint32_t h = 2166136261u;
    for (char c : s) h = (h ^ uint8_t(c)) * 16777619u;
    return h;
}

// The short text a station is known by: its frequency name when it has one ("Q104.3 (WAQX)" -> "Q104.3"), else the initials
// of up to four words ("Radio Paradise" -> "RP"), or the word itself ("Mix" -> "MIX"). Bracketed notes ("(128 AAC)") and
// plain numbers are left out. LED-font characters, 1 to 7 of them.
inline std::string station_mark(std::string_view name)
{
    std::string s = art::led_text(name);
    const auto alnum = [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'); };
    {
        std::string plain;
        int depth = 0;
        for (char c : s) {
            if (c == '(' || c == '[') depth++;
            else if ((c == ')' || c == ']') && depth) depth--;
            else if (!depth) plain += c;
        }
        if (std::any_of(plain.begin(), plain.end(), alnum)) s = plain;
    }
    for (size_t i = 0; i < s.size();) {  // a run of letters, digits and dots that holds digit '.' digit
        if (!alnum(s[i]) && s[i] != '.') { i++; continue; }
        size_t j = i;
        while (j < s.size() && (alnum(s[j]) || s[j] == '.')) j++;
        for (size_t k = i; k + 2 < j; k++)
            if (s[k] >= '0' && s[k] <= '9' && s[k + 1] == '.' && s[k + 2] >= '0' && s[k + 2] <= '9') {
                std::string t = s.substr(i, j - i);
                while (!t.empty() && t.back() == '.') t.pop_back();
                return t.substr(0, 7);
            }
        i = j;
    }
    std::vector<std::string> words;
    for (size_t i = 0; i < s.size();) {
        if (!alnum(s[i])) { i++; continue; }
        size_t j = i;
        while (j < s.size() && alnum(s[j])) j++;
        words.push_back(s.substr(i, j - i));
        i = j;
    }
    const auto number = [](const std::string &w) { return std::all_of(w.begin(), w.end(), [](char c) { return c >= '0' && c <= '9'; }); };
    if (!std::all_of(words.begin(), words.end(), number)) words.erase(std::remove_if(words.begin(), words.end(), number), words.end());
    if (words.empty()) return "FM";
    if (words.size() == 1) return words[0].substr(0, 6);
    std::string initials;
    for (size_t i = 0; i < words.size() && i < 4; i++) initials += words[i][0];
    return initials;
}

// The background that suits a logo. A logo that fills its picture (opaque edge) continues its own edge color. A transparent
// one goes on the dark chassis color when it is bright, on a light one when it is dark. rgba = bytes R G B A, row after row.
inline uint32_t pick_bg(const uint8_t *rgba, int w, int h)
{
    const auto at = [&](int x, int y) { return rgba + (size_t(y) * size_t(w) + size_t(x)) * 4; };
    uint32_t r = 0, g = 0, b = 0;
    int edge = 0, solid = 0;
    const auto sample = [&](int x, int y) {
        const uint8_t *q = at(x, y);
        edge++;
        if (q[3] >= 200) solid++, r += q[0], g += q[1], b += q[2];
    };
    const int step = std::max(1, std::max(w, h) / 32);
    for (int x = 0; x < w; x += step) sample(x, 0), sample(x, h - 1);
    for (int y = 0; y < h; y += step) sample(0, y), sample(w - 1, y);
    if (solid * 10 >= edge * 9) return (r / solid) << 16 | (g / solid) << 8 | (b / solid);
    uint64_t luma = 0;
    int n = 0;
    for (int y = 0; y < h; y += 3)
        for (int x = 0; x < w; x += 3)
            if (const uint8_t *q = at(x, y); q[3] > 128) luma += (q[0] * 30u + q[1] * 59u + q[2] * 11u) / 100, n++;
    return n && luma / uint64_t(n) < 140 ? 0xE6E6F0 : 0x1E1E2E;
}

// The part of the square a picture is kept inside (the saver fades the cover's right edge into its text panel).
struct Zone {
    int x, y, w, h;
};

// The logo, fitted inside `zone` of a size x size square (never enlarged past max_up times) and centered there, on a
// square filled with `bg`. Reducing averages the source pixels each one covers; enlarging interpolates. Transparent
// parts show `bg`.
inline void compose(uint16_t *out, int size, const uint8_t *rgba, int w, int h, uint32_t bg, Zone zone, float max_up)
{
    std::fill(out, out + size_t(size) * size, rgb565(bg));
    const float s = std::min({float(zone.w) / float(w), float(zone.h) / float(h), max_up});
    const int dw = std::max(1, int(float(w) * s + .5f)), dh = std::max(1, int(float(h) * s + .5f));
    const int ox = zone.x + (zone.w - dw) / 2, oy = zone.y + (zone.h - dh) / 2;
    const float br = float(bg >> 16 & 255), bgr = float(bg >> 8 & 255), bb = float(bg & 255);
    for (int dy = 0; dy < dh; dy++)
        for (int dx = 0; dx < dw; dx++) {
            float pr = 0, pg = 0, pb = 0, pa = 0, weight = 0;  // premultiplied sums
            const auto add = [&](const uint8_t *q, float wt) {
                const float a = float(q[3]) * wt;
                pr += float(q[0]) * a, pg += float(q[1]) * a, pb += float(q[2]) * a, pa += a, weight += wt;
            };
            if (s < 1) {
                const int x0 = int(float(dx) / s), x1 = std::min(w, std::max(x0 + 1, int(std::ceil(float(dx + 1) / s))));
                const int y0 = int(float(dy) / s), y1 = std::min(h, std::max(y0 + 1, int(std::ceil(float(dy + 1) / s))));
                for (int y = std::min(y0, h - 1); y < y1; y++)
                    for (int x = std::min(x0, w - 1); x < x1; x++) add(rgba + (size_t(y) * size_t(w) + size_t(x)) * 4, 1);
            } else {
                const float fx = std::clamp((float(dx) + .5f) / s - .5f, 0.f, float(w - 1)), fy = std::clamp((float(dy) + .5f) / s - .5f, 0.f, float(h - 1));
                const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
                const float tx = fx - float(x0), ty = fy - float(y0);
                const auto px = [&](int x, int y) { return rgba + (size_t(y) * size_t(w) + size_t(x)) * 4; };
                add(px(x0, y0), (1 - tx) * (1 - ty)), add(px(x1, y0), tx * (1 - ty)), add(px(x0, y1), (1 - tx) * ty), add(px(x1, y1), tx * ty);
            }
            if (pa <= 0) continue;
            const float alpha = pa / (weight * 255);  // coverage 0..1; the color is the alpha-weighted mean
            const float r = pr / pa * alpha + br * (1 - alpha), g = pg / pa * alpha + bgr * (1 - alpha), b = pb / pa * alpha + bb * (1 - alpha);
            out[size_t(oy + dy) * size_t(size) + size_t(ox + dx)] = rgb565(uint32_t(std::lround(r)) << 16 | uint32_t(std::lround(g)) << 8 | uint32_t(std::lround(b)));
        }
}

// The tile: a dim vertical gradient in a hue chosen by the name, the mark as lit LED dots over a faint grid of unlit ones,
// centered in `zone`.
inline void tile(uint16_t *out, int size, std::string_view name, Zone zone)
{
    const int hue = int(hash(name) % 360);
    const uint32_t top = hsv(hue, .55f, .34f), bottom = hsv(hue, .6f, .14f), lit = hsv(hue, .22f, 1.f);
    for (int y = 0; y < size; y++) std::fill(out + size_t(y) * size, out + size_t(y + 1) * size, rgb565(mix(top, bottom, float(y) / float(size - 1))));
    const std::string mark = station_mark(name);
    const int cols = int(mark.size()) * 6 - 1, cell = std::clamp(zone.w / cols, 3, 16);
    const int x0 = zone.x + (zone.w - cols * cell) / 2, y0 = zone.y + (zone.h - 7 * cell) / 2, dot = cell - std::max(1, cell / 5);
    for (size_t c = 0; c < mark.size(); c++) {
        const uint8_t *glyph = art::led_glyph(mark[c]);
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 7; row++) {
                const bool on = glyph[col] >> row & 1;
                const int x = x0 + (int(c) * 6 + col) * cell, y = y0 + row * cell;
                const uint16_t color = rgb565(on ? lit : mix(top, lit, .1f));
                for (int j = 0; j < dot; j++) std::fill(out + size_t(y + j) * size + size_t(x), out + size_t(y + j) * size + size_t(x + dot), color);
            }
    }
}

// The rows (first, last) a trace covers: only those need redrawing on the screen.
struct Rows {
    int first, last;
};

// The Player's scope trace as 8-bit coverage (an A8 image LVGL recolors and blends in one call): a bright 2 px line (sample-
// and-hold steps with vertical joins) over a fainter 6 px glow and a dim center line. `gain` stretches the samples. Returns
// the rows it touched.
inline Rows wave_alpha(uint8_t *a, int stride, int w, int h, const int8_t *samples, int points, int gain)
{
    for (int y = 0; y < h; y++) std::fill(a + size_t(y) * stride, a + size_t(y) * stride + w, uint8_t(0));
    const auto box = [&](int x0, int y0, int x1, int y1, uint8_t v) {  // lights at least v
        for (int y = std::max(y0, 0); y < std::min(y1, h); y++)
            for (int x = std::max(x0, 0); x < std::min(x1, w); x++) {
                uint8_t &p = a[size_t(y) * stride + size_t(x)];
                p = std::max(p, v);
            }
    };
    const int mid = h / 2, amp = h / 2 - 4;
    box(0, mid, w, mid + 1, 50);
    Rows rows = {mid, mid};
    for (const bool glow : {true, false}) {
        const int t = glow ? 6 : 2, o = glow ? 2 : 0;
        const uint8_t v = glow ? 60 : 255;
        int prev = mid;
        for (int k = 0; k < points; k++) {
            const int x0 = k * w / points, x1 = (k + 1) * w / points;
            const int y = mid - std::clamp(samples[k] * gain, -128, 127) * amp / 128;
            if (k) box(x0 - o, std::min(prev, y) - o, x0 + 2 + o, std::max(prev, y) + t - o, v);
            box(x0, y - o, x1, y - o + t, v);
            rows.first = std::min(rows.first, y - o), rows.last = std::max(rows.last, y - o + t - 1);
            prev = y;
        }
    }
    rows.first = std::max(rows.first, 0), rows.last = std::min(rows.last, h - 1);
    return rows;
}

// Average color (0xRRGGBB) of a size x size RGB565 picture, sampled every 4th pixel each way: tints the panel beside it.
inline uint32_t average(const uint16_t *px, int size)
{
    uint32_t r = 0, g = 0, b = 0, n = 0;
    for (int y = 0; y < size; y += 4)
        for (int x = 0; x < size; x += 4, n++) {
            const uint16_t p = px[size_t(y) * size + size_t(x)];
            r += p >> 11, g += p >> 5 & 63, b += p & 31;
        }
    return n ? (r * 255 / 31 / n) << 16 | (g * 255 / 63 / n) << 8 | (b * 255 / 31 / n) : 0;
}

}  // namespace ui::logo
