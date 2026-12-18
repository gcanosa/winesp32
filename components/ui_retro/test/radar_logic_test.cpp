// Host check for the weather radar's pure parts (run by tools/host_tests.sh).
#include <cassert>
#include <cstdio>

#include "radar_logic.h"

using namespace ui::radar_logic;

int main()
{
    const char *json = R"({"host":"https://t.example","radar":{"past":[{"time":1,"path":"/a"},{"time":2,"path":"/b"},
        {"time":3,"path":"c"},{"time":4,"path":"/d"}]}})";
    const auto f = parse_maps(json, 2);
    assert(f.size() == 2 && f[0].time == 2 && f[1].url == "https://t.example/d");  // newest two; "c" is no path
    assert(parse_maps(R"({"host":"http://t.example","radar":{"past":[{"time":1,"path":"/a"}]}})", 9).empty());
    assert(parse_maps("nonsense", 9).empty());

    const View v(0, 0, 6, 512, 468, 250);
    assert(std::fabs(v.wx(0) - v.left - 234) < 0.01 && std::fabs(v.wy(0) - v.top - 125) < 0.01);
    assert(std::fabs(v.lat_at(125)) < 0.001 && std::fabs(v.lon_at(234)) < 0.001);

    // one coastline along the equator from -10 to +10 degrees, no borders: a full row through the middle
    // (-1000, 0) then +2000: zigzag varints 1999 and 4000
    const uint8_t map[] = {1, 0, 0, 0, 2, 0, 0xCF, 0x0F, 0, 0xA0, 0x1F, 0, 0, 0, 0, 0};
    std::vector<uint8_t> mask(468 * 250);
    assert(draw_map(map, sizeof map, v, mask.data()));
    assert(mask[125 * 468] == COAST && mask[125 * 468 + 467] == COAST && mask[124 * 468] == 0);
    assert(!draw_map(map, 8, v, mask.data()));  // cut short

    // one 2 x 5 picture through all five filters, fed a byte at a time
    const uint8_t raw[] = {0, 10, 20, 30, 40, 50, 60, 70, 80,  // none
                           1, 1, 1, 1, 1, 1, 1, 1, 1,          // sub
                           2, 1, 1, 1, 1, 1, 1, 1, 1,          // up
                           3, 0, 0, 0, 0, 0, 0, 0, 0,          // average
                           4, 0, 0, 0, 0, 0, 0, 0, 0};         // Paeth
    uint8_t two[16];
    PngRows png(two, 2);
    std::vector<uint8_t> got;
    for (uint8_t b : raw) assert(png.push(&b, 1, [&](int, const uint8_t *r) { got.insert(got.end(), r, r + 8); }));
    assert(png.rows() == 5 && got.size() == 40);
    assert(got[4] == 50 && got[8] == 1 && got[12] == 2 && got[16] == 2 && got[20] == 3);  // none, sub, up
    assert(got[24] == 1 && got[28] == (3 + 1) / 2);                                      // average of left and up
    assert(got[32] == 1 && got[36] == 2);                                                // Paeth takes up, then up again
    const uint8_t bad = 9;
    assert(!png.push(&bad, 1, [](int, const uint8_t *) {}));

    const uint8_t file[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 2, 0, 0, 0, 2, 0,
                            8, 6, 0, 0, 0, 1, 2, 3, 4, 0, 0, 0, 2, 'I', 'D', 'A', 'T', 7, 8, 0, 0, 0, 0};
    assert(png_rgba(file, sizeof file, 512) && !png_rgba(file, sizeof file, 256) && !png_rgba(file, 20, 512));
    size_t idat = 0;
    png_idat(file, sizeof file, [&](const uint8_t *p, size_t n) { idat += n + p[0]; return true; });
    assert(idat == 2 + 7);
    png_idat(file, sizeof file - 5, [](const uint8_t *, size_t) { assert(false); return true; });  // cut short

    // a row: a map line, red rain, nothing; packed and unpacked
    const uint8_t rgba[] = {0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 0, 0, 0, 0, 0, 0};
    const uint8_t lines[] = {COAST, 0, 0, 0};
    uint16_t px[4], back[4], rle[8];
    compose_row(rgba, lines, px, 4);
    assert(px[0] == rgb565(0x00, 0xFF, 0x41) && px[1] >> 11 > 24 && px[2] == rgb565(0x0A, 0x0A, 0x12));
    const size_t words = rle_row(px, 4, rle);
    assert(words == 6);  // the last two pixels are one run
    rle_expand(rle, words, back, 4);
    assert(!memcmp(px, back, sizeof px));
    puts("radar_logic: ok");
}
