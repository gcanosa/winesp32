#pragma once
// Pure parts of the weather radar (radar.cpp), host-tested.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "cJSON.h"

namespace ui::radar_logic {

struct Frame {
    long time;        // Unix
    std::string url;  // the tile URL up to where the size goes
};

// weather-maps.json: the past frames, oldest first, the newest `max` of them. The host comes from the reply: https only.
inline std::vector<Frame> parse_maps(const char *json, size_t max)
{
    std::vector<Frame> out;
    cJSON *root = cJSON_Parse(json);
    const cJSON *host = cJSON_GetObjectItem(root, "host");
    const cJSON *past = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "radar"), "past");
    if (cJSON_IsString(host) && !strncmp(host->valuestring, "https://", 8)) {
        const cJSON *f;
        cJSON_ArrayForEach(f, past) {
            const cJSON *t = cJSON_GetObjectItem(f, "time"), *p = cJSON_GetObjectItem(f, "path");
            if (cJSON_IsNumber(t) && cJSON_IsString(p) && p->valuestring[0] == '/')
                out.push_back({long(t->valuedouble), std::string(host->valuestring) + p->valuestring});
        }
    }
    cJSON_Delete(root);
    if (out.size() > max) out.erase(out.begin(), out.end() - max);
    return out;
}

// Web Mercator, in the pixels of a w x h view with (lat, lon) in its middle.
struct View {
    static constexpr float PI = 3.14159265f;  // float: the S3 has no double FPU, and 0.01 px is plenty
    float world, left, top;                   // world width in pixels at this zoom, and the view's top left corner in it
    int w, h;
    View(float lat, float lon, int zoom, int tile, int w_, int h_) : world(float(tile) * (1 << zoom)), w(w_), h(h_)
    {
        left = wx(lon) - w / 2.f;
        top = wy(lat) - h / 2.f;
    }
    float wx(float lon) const { return (lon + 180) / 360 * world; }
    float wy(float lat) const { return (0.5f - std::log(std::tan(PI / 4 + std::clamp(lat, -85.f, 85.f) * PI / 360)) / (2 * PI)) * world; }
    float lon_at(float x) const { return (left + x) / world * 360 - 180; }
    float lat_at(float y) const { return (2 * std::atan(std::exp((0.5f - (top + y) / world) * 2 * PI)) - PI / 2) * 180 / PI; }
};

inline constexpr uint8_t COAST = 1, BORDER = 2;

// The packed map (tools/gen_radar_map.py, unzipped) into mask (v.w * v.h): coastlines, then borders, dashed.
// false: the data is cut short.
inline bool draw_map(const uint8_t *data, size_t len, const View &v, uint8_t *mask)
{
    size_t at = 0;
    const auto u16 = [&] { const uint16_t x = uint16_t(data[at] | data[at + 1] << 8); at += 2; return x; };
    const auto delta = [&](int &v) {  // adds a zigzag varint to v; false: the data is cut short
        uint32_t u = 0;
        for (int shift = 0; at < len && shift < 32; shift += 7) {
            const uint8_t b = data[at++];
            u |= uint32_t(b & 127) << shift;
            if (b < 128) return v += int(u >> 1) ^ -int(u & 1), true;
        }
        return false;
    };
    // the view's bounds in the map's units (1/100 degree), a little wider
    const int x0 = int(v.lon_at(-2) * 100) - 1, x1 = int(v.lon_at(v.w + 2) * 100) + 1;
    const int y0 = int(v.lat_at(v.h + 2) * 100) - 1, y1 = int(v.lat_at(-2) * 100) + 1;
    for (uint8_t layer : {COAST, BORDER}) {
        if (len - at < 4) return false;
        uint32_t lines = u16();
        lines |= uint32_t(u16()) << 16;
        while (lines--) {
            if (len - at < 2) return false;
            const int n = u16();
            int x = 0, y = 0, ax = 0, ay = 0, dash = 0;
            bool have = false;  // (ax, ay) is the point before, projected
            for (int i = 0; i < n; i++) {
                const int px = x, py = y;
                if (!delta(x) || !delta(y)) return false;
                if (!i || std::max(px, x) < x0 || std::min(px, x) > x1 || std::max(py, y) < y0 || std::min(py, y) > y1) {
                    have = false;
                    continue;
                }
                if (!have) ax = int(std::lround(v.wx(px / 100.f) - v.left)), ay = int(std::lround(v.wy(py / 100.f) - v.top));
                const int bx = int(std::lround(v.wx(x / 100.f) - v.left)), by = int(std::lround(v.wy(y / 100.f) - v.top));
                have = true;
                const int dx = std::abs(bx - ax), dy = -std::abs(by - ay), sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
                for (int err = dx + dy;; dash++) {  // Bresenham
                    if (ax >= 0 && ay >= 0 && ax < v.w && ay < v.h && (layer == COAST || dash % 7 < 4) && mask[ay * v.w + ax] != COAST)
                        mask[ay * v.w + ax] = layer;
                    if (ax == bx && ay == by) break;
                    const int e2 = 2 * err;
                    if (e2 >= dy) err += dy, ax += sx;
                    if (e2 <= dx) err += dx, ay += sy;
                }  // leaves (ax, ay) at this point
            }
        }
    }
    return true;
}

inline uint16_t rgb565(int r, int g, int b) { return uint16_t((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }

// The tiles are decoded a row at a time: a whole 512 x 512 picture (LodePNG: 2 MB for a moment) does not fit in the PSRAM
// left over, as the firmware runs from PSRAM too.

// An 8-bit RGBA, non-interlaced PNG of size x size.
inline bool png_rgba(const uint8_t *d, size_t n, int size)
{
    const auto be32 = [&](int at) { return uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 | uint32_t(d[at + 2]) << 8 | d[at + 3]; };
    return n >= 33 && !memcmp(d, "\x89PNG\r\n\x1a\n", 8) && !memcmp(d + 12, "IHDR", 4) && be32(16) == uint32_t(size) &&
           be32(20) == uint32_t(size) && d[24] == 8 && d[25] == 6 && d[28] == 0;
}

// Each IDAT chunk's data (together one zlib stream), until data() returns false.
template <class F> void png_idat(const uint8_t *d, size_t n, F &&data)
{
    for (size_t at = 8; n >= 12 && at <= n - 12;) {
        const size_t len = size_t(d[at]) << 24 | size_t(d[at + 1]) << 16 | size_t(d[at + 2]) << 8 | d[at + 3];
        if (len > n - at - 12) return;  // cut short
        if (!memcmp(d + at + 4, "IDAT", 4) && !data(d + at + 8, len)) return;
        at += 12 + len;
    }
}

// The unzipped bytes, in pieces of any size, back into RGBA rows (the PNG filters undone).
class PngRows {
public:
    PngRows(uint8_t *two_rows, int width) : cur(two_rows), prev(two_rows + width * 4), stride(width * 4) { memset(two_rows, 0, 2 * stride); }
    int rows() const { return y; }
    // row(y, rgba) for each one completed. false: not a PNG filter.
    template <class F> bool push(const uint8_t *p, size_t n, F &&row)
    {
        for (; n; n--, p++) {
            if (filter < 0) {
                if (*p > 4) return false;
                filter = *p;
                i = 0;
                continue;
            }
            const int a = i >= 4 ? cur[i - 4] : 0, b = prev[i], c = i >= 4 ? prev[i - 4] : 0;
            int pred = 0;
            if (filter == 1) pred = a;
            else if (filter == 2) pred = b;
            else if (filter == 3) pred = (a + b) / 2;
            else if (filter == 4) {  // Paeth
                const int pa = std::abs(b - c), pb = std::abs(a - c), pc = std::abs(a + b - 2 * c);
                pred = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
            }
            cur[i] = uint8_t(*p + pred);
            if (++i == stride) {
                row(y++, static_cast<const uint8_t *>(cur));
                std::swap(cur, prev);
                filter = -1;
            }
        }
        return true;
    }

private:
    uint8_t *cur, *prev;
    int stride, i = 0, y = 0, filter = -1;
};

// One row of a frame: the radar's RGBA pixels at 85 % over a dark background, the map's lines on top.
inline void compose_row(const uint8_t *rgba, const uint8_t *mask, uint16_t *out, int w)
{
    constexpr int BG[3] = {0x0A, 0x0A, 0x12};
    const uint16_t bg = rgb565(BG[0], BG[1], BG[2]), coast = rgb565(0x00, 0xFF, 0x41), border = rgb565(0x1F, 0x8A, 0x3C);
    for (int x = 0; x < w; x++, rgba += 4) {
        if (mask[x]) out[x] = mask[x] == COAST ? coast : border;
        else if (!rgba[3]) out[x] = bg;  // no echo: most of the picture
        else {
            const int a = rgba[3] * 217 / 255;
            out[x] = rgb565(BG[0] + (rgba[0] - BG[0]) * a / 255, BG[1] + (rgba[1] - BG[1]) * a / 255, BG[2] + (rgba[2] - BG[2]) * a / 255);
        }
    }
}

// Frames are kept as runs, (count, color) pairs: a fifth to a third of the size, less on a dry day.
// Appends a row's runs to out (room for 2 * n words); returns the words written.
inline size_t rle_row(const uint16_t *px, int n, uint16_t *out)
{
    size_t words = 0;
    for (int x = 0; x < n;) {
        int end = x + 1;
        while (end < n && px[end] == px[x] && end - x < 0xFFFF) end++;
        out[words++] = uint16_t(end - x);
        out[words++] = px[x];
        x = end;
    }
    return words;
}

inline void rle_expand(const uint16_t *rle, size_t words, uint16_t *out, size_t pixels)
{
    for (size_t i = 0; i + 1 < words && pixels; i += 2) {
        const size_t n = std::min<size_t>(rle[i], pixels);
        out = std::fill_n(out, n, rle[i + 1]);
        pixels -= n;
    }
}

}  // namespace ui::radar_logic
