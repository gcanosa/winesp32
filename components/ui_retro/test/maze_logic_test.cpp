// Host check for the maze screensaver: every random maze is closed by walls (the raycaster relies on it) and the
// walker reaches the far corner. Run by tools/host_tests.sh.
#include <cassert>
#include <cstdio>

#include "maze_logic.h"

int main()
{
    using ui::logic::Maze;
    uint32_t seed = 1;
    const auto rnd = [&seed](int n) { return int((seed = seed * 1664525u + 1013904223u) >> 16) % n; };
    for (int m = 0; m < 500; m++) {
        Maze z;
        uint32_t now = 0;
        z.generate(rnd, now);
        for (int x = 0; x < Maze::GW; x++) assert(z.grid[0][x] && z.grid[Maze::GH - 1][x]);
        for (int y = 0; y < Maze::GH; y++) assert(z.grid[y][0] && z.grid[y][Maze::GW - 1]);
        assert(z.open(z.dir));
        // Each step finishes a turn or a walk. A perfect maze is solved by the right-hand rule in at most two walks
        // per corridor plus a turn before each: a walker pacing a hallway (the old bug) runs past this.
        int steps = 0;
        float x, y, a;
        while (z.advance(now += 2000, x, y, a)) assert(++steps < 4 * Maze::MW * Maze::MH);
        assert(z.cx == Maze::MW - 1 && z.cy == Maze::MH - 1);
    }
    puts("maze_logic: OK");
}
