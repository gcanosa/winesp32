// Host test for logo_logic.h: the station mark, the background choice and the logo / tile drawing.
#include <cassert>
#include <cstdio>
#include <vector>

#include "logo_logic.h"

using namespace ui::logo;

static std::vector<uint8_t> flat(int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    std::vector<uint8_t> v(size_t(w) * h * 4);
    for (size_t i = 0; i < v.size(); i += 4) v[i] = r, v[i + 1] = g, v[i + 2] = b, v[i + 3] = a;
    return v;
}

int main()
{
    // marks
    assert(station_mark("Q104.3 (WAQX)") == "Q104.3");
    assert(station_mark("104.3 The Fox") == "104.3");
    assert(station_mark("KISS FM 99.5.") == "99.5");
    assert(station_mark("Radio Paradise") == "RP");
    assert(station_mark("Classic Rock Florida Live Stream") == "CRFL");
    assert(station_mark("Mix") == "MIX");
    assert(station_mark("R\xC3\xA1" "dio Beat (128 AAC)") == "RB");  // bracketed notes go
    assert(station_mark("Radio 24 il sole 24 ore") == "RISO");     // plain numbers go
    assert(station_mark("(live)") == "LIVE" && station_mark("1010") == "1010");
    assert(station_mark("Rock&Pop FM") == "RPF");
    assert(station_mark("Radio Caf\xC3\xA9") == "RC");  // accents fold
    assert(station_mark("   ") == "FM");
    assert(station_mark("Version 2.0 only").size() <= 7);

    // colors
    assert(hsv(0, 1, 1) == 0xFF0000 && hsv(120, 1, 1) == 0x00FF00 && hsv(240, 1, 1) == 0x0000FF && hsv(60, 0, 1) == 0xFFFFFF);
    assert(hash("a") != hash("b") && hash("Q104.3") == hash("Q104.3"));
    assert(rgb565(0xFFFFFF) == 0xFFFF && rgb565(0) == 0 && rgb565(0xFF0000) == 0xF800);

    // background: an opaque picture continues its own edge; transparent ones contrast with their content
    const auto red = flat(40, 40, 200, 0, 0, 255);
    assert(pick_bg(red.data(), 40, 40) == 0xC80000);
    auto dark = flat(40, 40, 0, 0, 0, 0);
    for (int y = 10; y < 30; y++)
        for (int x = 10; x < 30; x++) dark[(size_t(y) * 40 + x) * 4 + 3] = 255;  // a black square on transparency
    assert(pick_bg(dark.data(), 40, 40) == 0xE6E6F0);
    auto bright = dark;
    for (size_t i = 0; i < bright.size(); i += 4) bright[i] = bright[i + 1] = bright[i + 2] = 255;
    assert(pick_bg(bright.data(), 40, 40) == 0x1E1E2E);

    // compose: centered, background kept around, transparency shows the background, reduce and enlarge both work
    constexpr int N = 100;
    std::vector<uint16_t> out(N * N);
    const auto white = flat(20, 10, 255, 255, 255, 255);
    compose(out.data(), N, white.data(), 20, 10, 0x000000, Zone{10, 10, 80, 80}, 3.f);  // 3x: 60 x 30 in the middle
    assert(out[0] == 0 && out[size_t(N) * 50 + 50] == 0xFFFF);        // corner = bg, middle = logo
    assert(out[size_t(N) * 50 + 15] == 0 && out[size_t(N) * 50 + 85] == 0);  // 60 wide: x 20..79
    assert(out[size_t(N) * 50 + 22] == 0xFFFF && out[size_t(N) * 30 + 50] == 0);  // y 35..64
    compose(out.data(), N, white.data(), 20, 10, 0x000000, Zone{0, 0, 40, 100}, 3.f);  // a narrow zone: 40 x 20, left side
    assert(out[size_t(N) * 50 + 20] == 0xFFFF && out[size_t(N) * 50 + 60] == 0 && out[size_t(N) * 50 + 45] == 0);
    const auto big = flat(400, 400, 255, 0, 0, 255);
    compose(out.data(), N, big.data(), 400, 400, 0x000000, Zone{10, 10, 80, 80}, 3.f);  // reduced to 80 x 80
    assert(out[size_t(N) * 50 + 50] == 0xF800 && out[size_t(N) * 5 + 5] == 0 && out[size_t(N) * 12 + 12] == 0xF800);
    const auto half = flat(20, 20, 255, 255, 255, 128);  // half transparent white on black = mid grey
    compose(out.data(), N, half.data(), 20, 20, 0x000000, Zone{10, 10, 80, 80}, 3.f);
    const uint16_t g = out[size_t(N) * 50 + 50];
    assert((g >> 11) > 12 && (g >> 11) < 20);

    // tile: always the same, never blank, the mark's dots are brighter than the rest
    std::vector<uint16_t> a(N * N), b(N * N);
    tile(a.data(), N, "Q104.3", Zone{10, 10, 80, 80});
    tile(b.data(), N, "Q104.3", Zone{10, 10, 80, 80});
    assert(a == b);
    tile(b.data(), N, "Jazz FM", Zone{10, 10, 80, 80});
    assert(a != b);
    assert(*std::max_element(a.begin(), a.end()) != *std::min_element(a.begin(), a.end()));
    assert(average(a.data(), N) != 0);

    // scope trace: silence is a dim line; a sample moves the bright trace up or down; nothing is written outside the box
    {
        constexpr int W = 64, H = 40, STRIDE = 68;
        std::vector<uint8_t> a(size_t(STRIDE) * (H + 2), 7);  // 7: canary outside the picture (the two extra rows, the stride gap)
        int8_t quiet[64] = {}, loud[64] = {};
        for (int k = 0; k < 64; k++) loud[k] = k < 32 ? 100 : -100;
        Rows r = wave_alpha(a.data(), STRIDE, W, H, quiet, 64, 2);
        assert(a[size_t(H / 2) * STRIDE + 10] == 255 && a[size_t(H / 2 - 5) * STRIDE + 10] == 0);  // the 2 px line sits at mid
        assert(r.first == H / 2 - 2 && r.last == H / 2 + 3 && a[size_t(r.first - 1) * STRIDE + 10] == 0);  // 6 px glow around it: the dirty rows
        r = wave_alpha(a.data(), STRIDE, W, H, loud, 64, 2);
        assert(r.first == H / 2 - 17 && r.last == H / 2 + 16 + 3);
        assert(a[size_t(H / 2 - 15) * STRIDE + 5] == 255);                            // 100 x 2 clips to 127: 127 * amp / 128 = 15 up
        assert(a[size_t(H / 2 + 16) * STRIDE + 50] == 255 && a[size_t(H / 2) * STRIDE + 50] < 255);
        assert(a[size_t(H / 2 - 14) * STRIDE + 5] == 60 || a[size_t(H / 2 - 14) * STRIDE + 5] == 255);  // glow around the line
        for (int y = 0; y < H + 2; y++)
            for (int x = W; x < STRIDE; x++) assert(a[size_t(y) * STRIDE + x] == 7);   // the stride gap is untouched
        for (int x = 0; x < STRIDE; x++) assert(a[size_t(H) * STRIDE + x] == 7 && a[size_t(H + 1) * STRIDE + x] == 7);
    }

    std::puts("logo_logic: OK");
    return 0;
}
