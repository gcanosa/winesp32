// Host check for the ported mockup drawing data. Run from the repo root:
//   c++ -std=c++20 -Wall -Wextra -Icomponents/ui_winamp components/ui_winamp/test/pixel_art_test.cpp \
//       components/ui_winamp/pixel_art.cpp -o /tmp/pixel_art_test && /tmp/pixel_art_test
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>

#include "pixel_art.h"

using namespace ui::art;

struct R {
    int x, y, w, h;
    bool lit;
};

static std::vector<R> layout(const char *s, int h, int *width)
{
    std::vector<R> out;
    *width = seg7(s, h, [&](int x, int y, int w, int hh, bool lit) { out.push_back({x, y, w, hh, lit}); });
    return out;
}

static void test_seg7()
{
    int w;
    auto r = layout("8", 26, &w);  // mockup: t=3, w=14
    assert(r.size() == 7 && w == 14);
    for (const R &s : r) assert(s.lit && s.w > 0 && s.h > 0 && s.x >= 0 && s.x + s.w <= 14 && s.y + s.h <= 26);
    r = layout("1", 26, &w);
    int lit = 0;
    for (size_t i = 0; i < r.size(); i++) lit += r[i].lit;
    assert(lit == 2 && r[1].lit && r[2].lit);  // segments b and c
    r = layout("12:34", 26, &w);
    assert(r.size() == 4 * 7 + 2);             // colon is two lit dots
    assert(w == 4 * 14 + 3 + 4 * 4);           // 4 digits + colon (t=3), 4 gaps of 4 (gap = round(3*1.2))
    r = layout(" ", 26, &w);
    for (const R &s : r) assert(!s.lit);       // ghost only
    layout("21.5^C", 44, &w);
    assert(w > 0);
}

static void test_sprites()
{
    uint32_t px[16][16];
    sprite(Icon::Sun, px);
    assert(px[7][7] == 0xFFE600 && px[0][0] == 0);
    sprite(Icon::Storm, px);
    bool dark_cloud = false, bolt = false;
    for (auto &row : px)
        for (uint32_t c : row) dark_cloud |= c == 0x8A90A8, bolt |= c == 0xFFE600;
    assert(dark_cloud && bolt);
    sprite(Icon::Rain, px);
    bool white = false;
    for (auto &row : px)
        for (uint32_t c : row) white |= c == 0xE8ECF4;
    assert(white);
}

static void test_wmo()
{
    assert(wmo(0, true).icon == Icon::Sun && wmo(0, false).icon == Icon::Moon);
    assert(wmo(2, false).icon == Icon::PartMoon);
    assert(wmo(61, true).icon == Icon::Rain && wmo(95, true).icon == Icon::Storm);
    assert(wmo(86, true).icon == Icon::Snow && wmo(45, true).icon == Icon::Fog);
    assert(wmo(13, true).icon == Icon::Cloud);
}

static void test_led()
{
    assert(led_text("Hola, Señor Müller: ¿qué?") == "HOLA, SENOR MULLER: QUE?");
    assert(led_text("\xE2\x80\x9CNews\xE2\x80\x9D \xE2\x80\x94 now\xE2\x80\xA6") == "\"NEWS\" - NOW...");
    assert(led_text("a{b}~\xF0\x9F\x98\x80") == "A B  ");  // out-of-font ASCII becomes a space, emoji dropped
    const uint8_t *h = led_glyph('H');
    assert(h[0] == 0x7F && h[2] == 0x08 && led_glyph('~') == led_glyph(' '));
}

int main()
{
    test_led();
    test_seg7();
    test_sprites();
    test_wmo();
    puts("pixel_art: OK");
}
