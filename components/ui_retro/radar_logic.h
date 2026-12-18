#pragma once
// Pure parts of the weather radar (radar.cpp), host-tested.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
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

// One frame: the radar's RGBA tile (size x size, the place in its middle) at 85 % over a dark background, the map's lines on
// top. w, h <= size.
inline void compose(const uint8_t *rgba, int size, const uint8_t *mask, uint16_t *out, int w, int h)
{
    constexpr int BG[3] = {0x0A, 0x0A, 0x12};
    const uint16_t coast = rgb565(0x00, 0xFF, 0x41), border = rgb565(0x1F, 0x8A, 0x3C);
    for (int y = 0; y < h; y++) {
        const uint8_t *src = rgba + (size_t((size - h) / 2 + y) * size + (size - w) / 2) * 4;
        for (int x = 0; x < w; x++, src += 4, out++, mask++) {
            if (*mask) {
                *out = *mask == COAST ? coast : border;
                continue;
            }
            if (!src[3]) {  // no echo: most of the picture
                *out = rgb565(BG[0], BG[1], BG[2]);
                continue;
            }
            const int a = src[3] * 217 / 255;
            *out = rgb565(BG[0] + (src[0] - BG[0]) * a / 255, BG[1] + (src[1] - BG[1]) * a / 255, BG[2] + (src[2] - BG[2]) * a / 255);
        }
    }
}

}  // namespace ui::radar_logic
