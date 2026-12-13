// Host check for the touch calibration fit (run by tools/host_tests.sh).
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "touch_logic.h"

using namespace bsp;

constexpr int W = 480, H = 320, INSET = 40;

// Taps as a panel with this wiring would report them, each `noise` raw units off; then checks points all over the screen.
template <class Wiring> void check(Wiring raw_of, float noise, float tolerance)
{
    TouchPoint taps[4];
    for (int i = 0; i < 4; i++) {
        taps[i] = raw_of(float(i & 1 ? W - INSET : INSET), float(i & 2 ? H - INSET : INSET));
        taps[i].x += i & 1 ? noise : -noise;
        taps[i].y += i & 2 ? -noise : noise;
    }
    TouchMap m;
    assert(fit_touch(taps, W, H, INSET, 20, m));
    for (float x = 0; x < W; x += 60)
        for (float y = 0; y < H; y += 40) {
            const TouchPoint p = m.at(raw_of(x, y));
            assert(std::fabs(p.x - x) <= tolerance && std::fabs(p.y - y) <= tolerance);
        }
}

int main()
{
    for (const float noise : {0.f, 3.f}) {
        const float tol = noise ? 8 : 0.1f;
        check([](float x, float y) { return TouchPoint{160 + (y - 160) / .93f, 480 - x}; }, noise, tol);  // the ES3C40P
        check([](float x, float y) { return TouchPoint{320 - y, x}; }, noise, tol);                      // turned 180
        check([](float x, float y) { return TouchPoint{x, y}; }, noise, tol);                            // already landscape
        check([](float x, float y) { return TouchPoint{480 - x, y}; }, noise, tol);                      // mirrored
        check([](float x, float y) { return TouchPoint{300 + y * 11, 3900 - x * 7.5f}; }, noise, tol);   // 12-bit raw
    }
    TouchMap m = {1, 0, 0, 0, 1, 0};
    const TouchPoint same[4] = {{50, 50}, {52, 49}, {51, 51}, {50, 52}};                  // one cross tapped four times
    const TouchPoint twice[4] = {{40, 40}, {40, 40}, {440, 40}, {40, 280}};               // the first one tapped twice
    const TouchPoint missed[4] = {{40, 40}, {440, 40}, {40, 280}, {240, 160}};
    for (const auto &taps : {&same, &twice, &missed}) assert(!fit_touch(*taps, W, H, INSET, 20, m));
    assert(m.xx == 1 && m.valid());  // a failed fit leaves the map alone
    assert(!(TouchMap{0, 0, 0, 0, 0, 0}.valid()) && !(TouchMap{NAN, 0, 0, 0, 1, 0}.valid()));
    puts("touch ok");
}
