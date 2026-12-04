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

namespace {
constexpr uint8_t LED_FONT[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},  //  !"#
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00},  // $%&'
    {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x14, 0x08, 0x3E, 0x08, 0x14}, {0x08, 0x08, 0x3E, 0x08, 0x08},  // ()*+
    {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},  // ,-./
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},  // 0123
    {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},  // 4567
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00}, {0x00, 0x56, 0x36, 0x00, 0x00},  // 89:;
    {0x08, 0x14, 0x22, 0x41, 0x00}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x51, 0x09, 0x06},  // <=>?
    {0x32, 0x49, 0x79, 0x41, 0x3E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},  // @ABC
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A},  // DEFG
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},  // HIJK
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},  // LMNO
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31},  // PQRS
    {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},  // TUVW
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x00},  // XYZ[
    {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x7F, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},  // \]^_
};
static_assert(std::size(LED_FONT) == LED_LAST - LED_FIRST + 1);
}  // namespace

const uint8_t *led_glyph(char c)
{
    if (c < LED_FIRST || c > LED_LAST) c = ' ';
    return LED_FONT[c - LED_FIRST];
}

std::string led_text(std::string_view s)
{
    // Latin-1 letters U+00C0..U+00FF (second byte of 0xC3 xx, minus 0x80) folded to their base letter.
    static constexpr char LATIN1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYPY";
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = uint8_t(s[i]);
        if (c < 0x80) {
            out += char(c >= 'a' && c <= 'z' ? c - 32 : c == '`' ? '\'' : c < ' ' ? ' ' : c > '_' ? ' ' : c);
            i++;
            continue;
        }
        const size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (c == 0xC3 && i + 1 < s.size()) out += LATIN1[(uint8_t(s[i + 1]) - 0x80) & 0x3F];
        else if (c == 0xE2 && i + 2 < s.size() && uint8_t(s[i + 1]) == 0x80) {
            const uint8_t d = uint8_t(s[i + 2]);  // U+2010..U+2026: dashes, quotes, ellipsis
            out += d >= 0x90 && d <= 0x95 ? "-" : d >= 0x98 && d <= 0x9B ? "'" : d >= 0x9C && d <= 0x9F ? "\"" : d == 0xA6 ? "..." : "";
        }
        i += n;
    }
    return out;
}

}  // namespace ui::art
