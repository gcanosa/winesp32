#pragma once
// Every ISO 3166-1 alpha-2 country: a pixel-art flag and its name in each UI language. The table is generated
// (tools/gen_flags.py -> countries.cpp). No LVGL here, so it is host-tested.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "app_config.h"

namespace ui {

inline constexpr int FLAG_H = 16;  // flags are FLAG_H rows of width flag_w (8..32)

struct Country {
    char code[3];                 // "JP", sorted
    uint8_t flag_w, flag_colors;  // width, palette size (1..15)
    uint32_t flag_offset;         // into FLAG_BLOB: flag_colors RGB triples, then runs (index << 4 | length - 1)
    const char *names[std::size(app::LANGUAGES)];
};
extern const Country COUNTRIES[];
extern const size_t COUNTRY_COUNT;
extern const uint8_t *const FLAG_BLOB;

const Country *country(std::string_view code);  // case-insensitive; nullptr if unknown

// Decodes a flag: calls run(x, y, length, 0xRRGGBB) for every opaque horizontal run.
template <typename Run> void flag_runs(const Country &c, Run &&run)
{
    const uint8_t *pal = FLAG_BLOB + c.flag_offset, *p = pal + 3 * c.flag_colors;
    for (int y = 0; y < FLAG_H; y++)
        for (int x = 0; x < c.flag_w;) {
            const int index = *p >> 4, len = (*p & 15) + 1;
            p++;
            if (index) {
                const uint8_t *rgb = pal + 3 * (index - 1);
                run(x, y, len, uint32_t(rgb[0]) << 16 | rgb[1] << 8 | rgb[2]);
            }
            x += len;
        }
}

}  // namespace ui
