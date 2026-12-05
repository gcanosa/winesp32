#pragma once
// Maze screensaver logic, no LVGL here (host-tested, test/maze_logic_test.cpp): a random perfect maze on a block grid
// and a walker that follows the right-hand wall, turning on the spot and walking cell to cell. savers.cpp raycasts it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace ui::logic {

struct Maze {
    static constexpr int MW = 10, MH = 7, GW = 2 * MW + 1, GH = 2 * MH + 1;  // maze cells; grid blocks (odd = cells)
    static constexpr int8_t DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};    // E S W N: +1 turns right (y grows down)
    static constexpr float PI = 3.14159265f, TURN_MS = 450, WALK_MS = 650;

    uint8_t grid[GH][GW];  // 1 = wall
    int cx, cy, dir;       // the walker's cell and facing
    float from, to;        // a turn's start and end angles
    bool walking;
    uint32_t t0;           // when the current turn or walk started

    bool open(int d) const { return !grid[2 * cy + 1 + DY[d]][2 * cx + 1 + DX[d]]; }

    // Depth-first carving from the top-left cell; rnd(n) returns 0..n-1. The walker starts there, facing a way out.
    template <typename Rnd> void generate(Rnd &&rnd, uint32_t now)
    {
        memset(grid, 1, sizeof grid);
        uint8_t stack[MW * MH];
        int top = 0;
        stack[top++] = 0;
        grid[1][1] = 0;
        while (top) {
            const int c = stack[top - 1], x = c % MW, y = c / MW;
            int choice[4], n = 0;
            for (int d = 0; d < 4; d++) {
                const int nx = x + DX[d], ny = y + DY[d];
                if (nx >= 0 && nx < MW && ny >= 0 && ny < MH && grid[2 * ny + 1][2 * nx + 1]) choice[n++] = d;
            }
            if (!n) {
                top--;
                continue;
            }
            const int d = choice[rnd(n)];
            grid[2 * y + 1 + DY[d]][2 * x + 1 + DX[d]] = 0;
            grid[2 * (y + DY[d]) + 1][2 * (x + DX[d]) + 1] = 0;
            stack[top++] = uint8_t((y + DY[d]) * MW + x + DX[d]);
        }
        cx = cy = 0;
        dir = open(0) ? 0 : 1;
        from = to = dir * PI / 2;
        walking = false;  // a zero-length turn: walks on the next step
        t0 = now;
    }

    // The walker's grid position and view angle at `now`; at the end of a turn or a walk it starts the next one.
    // Returns false when it has just reached the far corner: the caller builds a new maze.
    bool advance(uint32_t now, float &x, float &y, float &angle)
    {
        const float turn_ms = TURN_MS * std::fabs(to - from) / (PI / 2);
        const float t = std::min(1.f, walking ? (now - t0) / WALK_MS : turn_ms > 0 ? (now - t0) / turn_ms : 1);
        x = 2 * cx + 1.5f, y = 2 * cy + 1.5f, angle = to;
        if (walking) x += 2 * DX[dir] * t, y += 2 * DY[dir] * t;
        else angle = from + (to - from) * t * t * (3 - 2 * t);
        if (t < 1) return true;
        t0 = now;
        // A turn always ends facing an open way: walk it. Deciding again from there would make "right" the way
        // back, and the walker would pace one hallway forever.
        if (!walking) {
            walking = true;
            return true;
        }
        cx += DX[dir], cy += DY[dir];
        if (cx == MW - 1 && cy == MH - 1) return false;
        int d = (dir + 1) % 4;  // right-hand rule: right, straight, left, back
        while (!open(d)) d = (d + 3) % 4;
        walking = d == dir;
        if (!walking) {  // turn on the spot first, the short way round
            const int quarter = (d - dir + 4) % 4;
            from = dir * PI / 2;  // exact, so the angle never drifts
            to = from + (quarter == 3 ? -1 : quarter) * PI / 2;
            dir = d;
        }
        return true;
    }
};

}  // namespace ui::logic
