#include "pixel_art.h"

#include <cstring>

namespace ui::art {
namespace {

struct Layer {
    const char *const *rows;
    int count, dx, dy;
};

#define ROWS(...) []() { static const char *const r[] = {__VA_ARGS__}; return Layer{r, int(sizeof r / sizeof *r), 0, 0}; }()

const Layer SUN = ROWS("................", ".......YY.......", "..Y....YY....Y..", "...Y........Y...", "......OOOO......",
                       ".....OYYYYO.....", "....OYYYYYYO....", ".YY.OYYYYYYO.YY.", ".YY.OYYYYYYO.YY.", "....OYYYYYYO....",
                       ".....OYYYYO.....", "......OOOO......", "...Y........Y...", "..Y....YY....Y..", ".......YY.......");
const Layer MOON = ROWS("................", "......MMMM......", "....MMMM........", "...MMM.....S....", "..MMM...........",
                        "..MMM...........", ".MMMM.......S...", ".MMMM...........", ".MMMM...........", ".MMMMM..........",
                        "..MMMMM......M..", "..MMMMMMM..MMM..", "...MMMMMMMMMM...", "....MMMMMMMM....", "......MMMM......");
const Layer SSUN = ROWS("....Y...........", ".Y..Y..Y........", "..OOOOO.........", ".OYYYYYO........", "YOYYYYYOY.......",
                        ".OYYYYYO........", "..OOOOO.........", ".Y..Y..Y........", "....Y...........");
const Layer SMOON = ROWS("..MMM...........", ".MM.............", "MM..............", "MM..............", "MMM.............",
                         ".MMMM.MM........", "..MMMMM.........");
const Layer CLOUD = ROWS("........WWW.....", "......WWWWWW....", ".....WWWWWWWW...", "...WWWWWWWWWWW..", "..WWWWWWWWWWWWW.",
                         ".WWWWWWWWWWWWWWG", ".WWWWWWWWWWWWWWG", "..GGGGGGGGGGGGG.");
const Layer BACK = ROWS("...DDD..", ".DDDDDD.", "DDDDDDDD");
const Layer DROPS = ROWS("...B...B...B....", "..B...B...B.....", ".B...B...B......");
const Layer SNOW = ROWS("..S....S....S...", ".SSS..SSS..SSS..", "..S....S....S...");
const Layer BOLT = ROWS("..LLL.", ".LLL..", "LLLLL.", "..LL..", ".LL...", ".L....");
const Layer FOG = ROWS(".GGGGGGGGGGGG...", "................", "...GGGGGGGGGGGG.", "................", ".GGGGGGGGGGGG...");

Layer at(Layer l, int dx, int dy) { return {l.rows, l.count, dx, dy}; }

uint32_t palette(char c, bool storm)
{
    switch (c) {
    case 'Y': return 0xFFE600;
    case 'O': return 0xFFB000;
    case 'W': return storm ? 0x8A90A8 : 0xE8ECF4;
    case 'G': return storm ? 0x5A5A7A : 0xB8C0D0;
    case 'D': return 0x5A5A7A;
    case 'B': return 0x3FA9FF;
    case 'S': return 0xFFFFFF;
    case 'M': return 0xF4E8A0;
    case 'L': return 0xFFE600;
    default: return 0;
    }
}

}  // namespace

void sprite(Icon icon, uint32_t out[16][16])
{
    memset(out, 0, sizeof(uint32_t) * 256);
    Layer layers[3];
    int n = 0;
    switch (icon) {
    case Icon::Sun: layers[n++] = SUN; break;
    case Icon::Moon: layers[n++] = MOON; break;
    case Icon::PartSun: layers[n++] = at(SSUN, 0, 1), layers[n++] = at(CLOUD, 0, 6); break;
    case Icon::PartMoon: layers[n++] = at(SMOON, 1, 1), layers[n++] = at(CLOUD, 0, 6); break;
    case Icon::Cloud: layers[n++] = at(BACK, 1, 3), layers[n++] = at(CLOUD, 0, 5); break;
    case Icon::Rain: layers[n++] = at(CLOUD, 0, 2), layers[n++] = at(DROPS, 0, 11); break;
    case Icon::Storm: layers[n++] = at(CLOUD, 0, 1), layers[n++] = at(BOLT, 6, 9), layers[n++] = at(DROPS, 0, 12); break;
    case Icon::Snow: layers[n++] = at(CLOUD, 0, 2), layers[n++] = at(SNOW, 0, 11); break;
    case Icon::Fog: layers[n++] = at(CLOUD, 0, 1), layers[n++] = at(FOG, 0, 10); break;
    }
    const bool storm = icon == Icon::Storm;
    for (int l = 0; l < n; l++)
        for (int y = 0; y < layers[l].count; y++)
            for (int x = 0; layers[l].rows[y][x]; x++) {
                const int px = x + layers[l].dx, py = y + layers[l].dy;
                const uint32_t c = palette(layers[l].rows[y][x], storm);
                if (c && px < 16 && py < 16) out[py][px] = c;
            }
}

Wmo wmo(int c, bool day)
{
    if (c == 0) return {"CLEAR SKY", day ? Icon::Sun : Icon::Moon};
    if (c <= 2) return {"PARTLY CLOUDY", day ? Icon::PartSun : Icon::PartMoon};
    if (c == 3) return {"OVERCAST", Icon::Cloud};
    if (c == 45 || c == 48) return {"FOG", Icon::Fog};
    if (c >= 51 && c <= 57) return {"DRIZZLE", Icon::Rain};
    if (c >= 61 && c <= 67) return {"RAIN", Icon::Rain};
    if (c >= 71 && c <= 77) return {"SNOW", Icon::Snow};
    if (c >= 80 && c <= 82) return {"SHOWERS", Icon::Rain};
    if (c == 85 || c == 86) return {"SNOW SHOWERS", Icon::Snow};
    if (c >= 95) return {"THUNDERSTORM", Icon::Storm};
    return {"UNKNOWN", Icon::Cloud};
}

}  // namespace ui::art
