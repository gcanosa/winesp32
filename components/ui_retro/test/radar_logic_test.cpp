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

    std::vector<uint8_t> tile(512 * 512 * 4, 0);
    std::vector<uint16_t> out(468 * 250);
    const int mid = (256 * 512 + 256) * 4 - 512 * 4;  // one pixel above the middle
    tile[mid] = 255, tile[mid + 3] = 255;
    compose(tile.data(), 512, mask.data(), out.data(), 468, 250);
    assert(out[125 * 468] == rgb565(0x00, 0xFF, 0x41));
    assert(out[124 * 468 + 234] >> 11 > 24);  // red rain where the city is
    assert(out[0] == rgb565(0x0A, 0x0A, 0x12));
    puts("radar_logic: ok");
}
