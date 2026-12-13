#pragma once
// Touch calibration math, free of ESP-IDF so it can be tested on the host (board_bsp/test/touch_logic_test.cpp).
#include <cmath>
#include <initializer_list>

namespace bsp {

struct TouchPoint {
    float x, y;
};

// Raw controller coordinates -> screen pixels. One affine map covers swapped axes, mirroring, scale and offset.
struct TouchMap {
    float xx, xy, x0;  // screen x = xx * raw x + xy * raw y + x0
    float yx, yy, y0;  // screen y = yx * raw x + yy * raw y + y0
    TouchPoint at(TouchPoint raw) const { return {xx * raw.x + xy * raw.y + x0, yx * raw.x + yy * raw.y + y0}; }
    bool valid() const  // what NVS holds may be anything
    {
        for (const float v : {xx, xy, x0, yx, yy, y0})
            if (!std::isfinite(v)) return false;
        return std::fabs(xx * yy - xy * yx) > 1e-4f;
    }
};

// The four taps (raw) on crosses `inset` px from the corners of a w x h screen, in the order TL, TR, BL, BR. False when
// they don't fit one map within max_error px: a missed cross, or the same one tapped twice.
inline bool fit_touch(const TouchPoint (&raw)[4], int w, int h, int inset, float max_error, TouchMap &out)
{
    const float span_x = float(w - 2 * inset), span_y = float(h - 2 * inset);
    const auto &[tl, tr, bl, br] = raw;
    // Least squares of raw = centre + u * dx + v * dy; on a rectangle that is just averages of opposite sides.
    const TouchPoint c = {(tl.x + tr.x + bl.x + br.x) / 4, (tl.y + tr.y + bl.y + br.y) / 4};
    const TouchPoint u = {(tr.x + br.x - tl.x - bl.x) / 2 / span_x, (tr.y + br.y - tl.y - bl.y) / 2 / span_x};
    const TouchPoint v = {(bl.x + br.x - tl.x - tr.x) / 2 / span_y, (bl.y + br.y - tl.y - tr.y) / 2 / span_y};
    const float det = u.x * v.y - u.y * v.x;
    if (!(std::fabs(det) > 0.05f)) return false;
    TouchMap m = {v.y / det, -v.x / det, 0, -u.y / det, u.x / det, 0};
    const TouchPoint centre = m.at(c);
    m.x0 = float(w) / 2 - centre.x;
    m.y0 = float(h) / 2 - centre.y;
    for (int i = 0; i < 4; i++) {
        const TouchPoint p = m.at(raw[i]);
        if (std::hypot(p.x - float(i & 1 ? w - inset : inset), p.y - float(i & 2 ? h - inset : inset)) > max_error) return false;
    }
    if (!m.valid()) return false;
    out = m;
    return true;
}

}  // namespace bsp
