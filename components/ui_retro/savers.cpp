// "PC" screensavers in the style of the 90s desktop ones: a 3D maze walk, growing pipes, a starfield and falling
// code rain, plus a slideshow of NASA's Image of the Day photos. Each draws into one 480 x 320 RGB565 canvas in PSRAM, on its own screen (so the cards underneath stop
// redrawing). Pipes invalidate only what they drew; the others repaint the whole screen, which the 40 MHz SPI link
// caps at ~15 fps, so their timers run at about that pace. While something plays, a dim line at the bottom says what.
#include <algorithm>
#include <cmath>
#include <csetjmp>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <set>
#include <string>
#include <vector>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "jpeglib.h"
#include "logo_logic.h"
#include "maze_logic.h"
#include "media.h"
#include "nasa_logic.h"
#include "net.h"
#include "settings.h"
#include "timekeep.h"
#include "ui_internal.h"

LV_FONT_DECLARE(font_cjk_12)  // fonts/font_cjk_12.c: the code rain glyphs

// LVGL's own PNG decoder (CONFIG_LV_USE_LODEPNG); its header is not on the include path.
extern "C" unsigned lodepng_decode32(unsigned char **out, unsigned *w, unsigned *h, const unsigned char *in, size_t insize);

namespace ui {
namespace {

constexpr int W = 480, H = 320;
uint16_t *s_px;  // the canvas pixels
lv_obj_t *s_canvas, *s_title;
lv_timer_t *s_frame, *s_title_timer;
uint32_t s_seed = 1;

uint32_t rnd()  // xorshift: plenty for pictures, and cheap
{
    s_seed ^= s_seed << 13;
    s_seed ^= s_seed >> 17;
    s_seed ^= s_seed << 5;
    return s_seed;
}
int rnd(int n) { return int(rnd() % uint32_t(n)); }
float frnd() { return float(rnd() & 0xFFFFFF) / 16777216.f; }
uint16_t c565(uint32_t hex) { return lv_color_to_u16(lv_color_hex(hex)); }
uint32_t scale(uint32_t hex, float f) { return lerp(0, hex, f); }

void rect(int x, int y, int w, int h, uint16_t c)
{
    const int x0 = std::max(x, 0), y0 = std::max(y, 0), x1 = std::min(x + w, W), y1 = std::min(y + h, H);
    if (x0 >= x1) return;
    for (int j = y0; j < y1; j++) std::fill(s_px + j * W + x0, s_px + j * W + x1, c);
}

void *psram(size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM); }

// ------------------------------------------------------------------------------------------------ starfield
namespace stars {

constexpr int N = 180;
struct Star {
    float x, y, z;  // z: 1 far .. 0 at the viewer
    int16_t sx, sy;
    uint8_t size;   // drawn size, 0 = not on screen
};
EXT_RAM_BSS_ATTR Star s[N];

void spawn(Star &st, float z)
{
    st.x = frnd() * 2 - 1;
    st.y = (frnd() * 2 - 1) * H / W;
    st.z = z;
}

void start()
{
    for (Star &st : s) spawn(st, 0.05f + frnd() * 0.95f), st.size = 0;
}

void frame()
{
    for (Star &st : s) {
        if (st.size) rect(st.sx, st.sy, st.size, st.size, 0);
        st.size = 0;
        st.z -= 0.014f;
        if (st.z < 0.02f) spawn(st, 1);
        const int x = W / 2 + int(st.x / st.z * W / 2), y = H / 2 + int(st.y / st.z * W / 2);
        if (x < 0 || x >= W || y < 0 || y >= H) {
            spawn(st, 1);
            continue;
        }
        st.sx = int16_t(x), st.sy = int16_t(y);
        st.size = st.z < 0.2f ? 3 : st.z < 0.45f ? 2 : 1;
        rect(x, y, st.size, st.size, c565(scale(0xFFFFFF, std::min(1.f, (1 - st.z) * 1.4f))));
    }
    lv_obj_invalidate(s_canvas);
}

}  // namespace stars

// ------------------------------------------------------------------------------------------------ code rain
namespace rain {

// The film's rain: mirrored half-width katakana with digits and a few symbols, drawn 1:1 from the 12 px pixel font
// (font_cjk_12; the katakana are at most 5 x 11 px) in 7 x 12 cells: 68 x 26 of them.
constexpr int CW = 7, CH = 12, COLS = W / CW, ROWS = H / CH, BASE = 10;  // BASE: the baseline row in a cell
constexpr char32_t SYMBOLS[] = U"0123456789Z:.=*+-<>|\"";
constexpr int NKANA = 0xFF9D - 0xFF66 + 1, NGLYPHS = NKANA + int(std::size(SYMBOLS)) - 1;
EXT_RAM_BSS_ATTR uint8_t mask[NGLYPHS][CH];  // a glyph's rows, bit x = pixel x; mirrored when drawn for katakana
struct Column {
    float head, speed;  // head row (negative: waiting to fall), rows per frame
    int fade;           // brightness lost per frame: the trail length
};
EXT_RAM_BSS_ATTR Column col[COLS];
EXT_RAM_BSS_ATTR uint8_t bright[ROWS][COLS], glyph[ROWS][COLS], shown[ROWS][COLS];  // glyph: index * 2 + mirrored
uint16_t pal[16];

void make_masks()
{
    static bool made;
    if (made) return;
    made = true;
    const auto *fd = static_cast<const lv_font_fmt_txt_dsc_t *>(font_cjk_12.dsc);
    for (int i = 0; i < NGLYPHS; i++) {
        const uint32_t cp = i < NKANA ? 0xFF66 + i : SYMBOLS[i - NKANA];
        lv_font_glyph_dsc_t g = {};
        if (!lv_font_get_glyph_dsc(&font_cjk_12, &g, cp, 0) || g.resolved_font != &font_cjk_12) continue;
        const lv_font_fmt_txt_glyph_dsc_t &d = fd->glyph_dsc[g.gid.index];
        const uint8_t *bits = fd->glyph_bitmap + d.bitmap_index;  // 1 bpp, rows packed back to back, MSB first
        const int top = BASE - (d.ofs_y + d.box_h), left = (CW - 1 - d.box_w) / 2;
        for (int y = 0; y < d.box_h; y++)
            for (int x = 0; x < d.box_w; x++)
                if (const int n = y * d.box_w + x; bits[n >> 3] >> (7 - (n & 7)) & 1 && top + y >= 0 && top + y < CH && left + x < 8)
                    mask[i][top + y] |= uint8_t(1 << (left + x));
    }
}

void reset(Column &k, int delay)
{
    k.head = -float(rnd(delay + 1));
    k.speed = 0.4f + frnd() * 0.9f;  // rows per frame and trail rows: the same speed and length in pixels as at 2x
    k.fade = std::max(1, int(255 * k.speed / float(7 + rnd(20))));
}

void start()
{
    make_masks();
    for (Column &k : col) reset(k, ROWS * 2);
    memset(bright, 0, sizeof bright);
    memset(shown, 0, sizeof shown);
    for (int q = 1; q < 15; q++) pal[q] = c565(lerp(0x000000, GREEN, std::pow(q / 14.f, 1.6f)));
    pal[15] = c565(0xD8FFE0);  // the falling head
}

void draw(int r, int c)
{
    const int x = c * CW, y = r * CH, q = bright[r][c] >> 4;
    shown[r][c] = uint8_t(q);
    rect(x, y, CW, CH, 0);
    if (!q) return;
    const int g = glyph[r][c] >> 1;
    const bool mirror = (glyph[r][c] & 1) && g < NKANA;  // as in the film: the katakana mostly mirrored
    for (int j = 0; j < CH; j++)
        for (int i = 0; i < CW - 1;) {  // runs of lit pixels as one rect each
            const auto lit = [&](int k) { return k < CW - 1 && (mask[g][j] >> (mirror ? CW - 2 - k : k) & 1); };
            if (!lit(i)) { i++; continue; }
            int e = i;
            while (lit(e)) e++;
            rect(x + i, y + j, e - i, 1, pal[q]);
            i = e;
        }
}

void frame()
{
    for (int c = 0; c < COLS; c++) {
        Column &k = col[c];
        for (int r = 0; r < ROWS; r++) {
            if (bright[r][c]) bright[r][c] = uint8_t(std::max(0, bright[r][c] - k.fade));
            if (bright[r][c] && rnd(60) == 0) glyph[r][c] = uint8_t(rnd(NGLYPHS * 2)), shown[r][c] = 0xFF;  // flicker
        }
        const int before = int(std::floor(k.head));
        k.head += k.speed;
        for (int r = std::max(before + 1, 0); r <= int(std::floor(k.head)) && r < ROWS; r++) {
            bright[r][c] = 255;
            glyph[r][c] = uint8_t(rnd(NGLYPHS * 2));
            shown[r][c] = 0xFF;
        }
        if (k.head > ROWS + 255.f / k.fade * k.speed) reset(k, ROWS);  // trail gone: fall again, after a pause
        for (int r = 0; r < ROWS; r++)
            if (bright[r][c] >> 4 != shown[r][c]) draw(r, c);
    }
    lv_obj_invalidate(s_canvas);
}

}  // namespace rain

// ------------------------------------------------------------------------------------------------ pipes
// A 12 x 8 x 8 grid seen in perspective; a pipe runs cell to cell, turning at random, until it is boxed in or long
// enough, then the next one starts in a new color. A tube is a run of shaded spheres, depth-tested per pixel, so
// pipes pass in front of and behind each other. After a dozen pipes the screen clears.
namespace pipes {

constexpr int NX = 12, NY = 8, NZ = 8, SUB = 8;   // grid cells; spheres per cell
constexpr float F = 350, Z0 = 8, R = 0.17f, JOINT = 0.25f;  // focal length (px), nearest plane, radii (cells)
constexpr uint32_t COLORS[] = {0xD02020, 0x20B030, 0x2860E8, 0xE8C020, 0x20C0C0, 0xC030C0, 0xE87818, 0xC8C8C8};
constexpr int8_t DIRS[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
constexpr int MAX_R = 24, PIPES_PER_SCREEN = 12;

uint16_t *s_z;  // depth buffer
bool s_used[NX][NY][NZ];
int s_cell[3], s_dir, s_sub, s_len, s_pipes, s_color;
uint16_t s_pal[64];  // the current pipe's color by light (index = how much the surface faces the light)
lv_area_t s_dirty;

// Per screen radius: light index (0xFF = outside the disc) and surface height (0..255) of every pixel.
struct Shade {
    std::vector<uint8_t> light, nz;
};
Shade s_shade[MAX_R + 1];

const Shade &shade(int r)
{
    Shade &s = s_shade[r];
    if (!s.light.empty()) return s;
    const int d = 2 * r + 1;
    s.light.assign(d * d, 0xFF);
    s.nz.assign(d * d, 0);
    const float lx = -0.42f, ly = -0.52f, lz = 0.74f;  // from the upper left, toward the viewer
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            const float nx = (x + .5f) / (r + .5f), ny = (y + .5f) / (r + .5f), n2 = nx * nx + ny * ny;
            if (n2 > 1) continue;
            const float nzz = std::sqrt(1 - n2);
            s.light[(y + r) * d + x + r] = uint8_t(std::clamp(nx * lx + ny * ly + nzz * lz, 0.f, 1.f) * 63);
            s.nz[(y + r) * d + x + r] = uint8_t(nzz * 255);
        }
    return s;
}

void sphere(float i, float j, float k, float radius)
{
    const float x = i - (NX - 1) / 2.f, y = j - (NY - 1) / 2.f, z = Z0 + k;
    const int cx = W / 2 + int(x * F / z), cy = H / 2 - int(y * F / z);
    const int r = std::clamp(int(radius * F / z + .5f), 1, MAX_R), d = 2 * r + 1;
    const Shade &s = shade(r);
    for (int dy = -r; dy <= r; dy++) {
        const int py = cy + dy;
        if (py < 0 || py >= H) continue;
        for (int dx = -r; dx <= r; dx++) {
            const int px = cx + dx, at = (dy + r) * d + dx + r;
            if (px < 0 || px >= W || s.light[at] == 0xFF) continue;
            const uint16_t depth = uint16_t((z - radius * s.nz[at] / 255.f) * 3000);
            if (depth >= s_z[py * W + px]) continue;
            s_z[py * W + px] = depth;
            s_px[py * W + px] = s_pal[s.light[at]];
        }
    }
    s_dirty.x1 = std::min<int32_t>(s_dirty.x1, cx - r), s_dirty.y1 = std::min<int32_t>(s_dirty.y1, cy - r);
    s_dirty.x2 = std::max<int32_t>(s_dirty.x2, cx + r), s_dirty.y2 = std::max<int32_t>(s_dirty.y2, cy + r);
}

bool free_cell(int i, int j, int k) { return i >= 0 && i < NX && j >= 0 && j < NY && k >= 0 && k < NZ && !s_used[i][j][k]; }

void clear()
{
    std::fill(s_px, s_px + W * H, 0);
    std::fill(s_z, s_z + W * H, 0xFFFF);
    memset(s_used, 0, sizeof s_used);
    s_pipes = 0;
    lv_obj_invalidate(s_canvas);
}

void new_pipe()
{
    if (s_pipes >= PIPES_PER_SCREEN) clear();
    for (int tries = 0;; tries++) {
        s_cell[0] = rnd(NX), s_cell[1] = rnd(NY), s_cell[2] = rnd(NZ);
        if (free_cell(s_cell[0], s_cell[1], s_cell[2])) break;
        if (tries == 50) return clear();  // full: start over (the next frame picks a cell)
    }
    s_color = (s_color + 1 + rnd(int(std::size(COLORS)) - 1)) % int(std::size(COLORS));
    for (int i = 0; i < 64; i++) {
        const float l = i / 63.f;
        s_pal[i] = c565(lerp(scale(COLORS[s_color], 0.12f + 0.88f * l), 0xFFFFFF, 0.9f * std::pow(l, 24.f)));
    }
    s_used[s_cell[0]][s_cell[1]][s_cell[2]] = true;
    s_dir = rnd(6);
    s_sub = 0;
    s_len = 20 + rnd(50);
    s_pipes++;
    sphere(float(s_cell[0]), float(s_cell[1]), float(s_cell[2]), JOINT);
}

void start()
{
    s_z = static_cast<uint16_t *>(psram(W * H * 2));
    s_color = 0;
    if (s_z) clear(), new_pipe();
}

void step()
{
    if (s_sub == 0) {  // at a cell center: where next
        int open[6], n = 0;
        for (int d = 0; d < 6; d++)
            if (free_cell(s_cell[0] + DIRS[d][0], s_cell[1] + DIRS[d][1], s_cell[2] + DIRS[d][2])) open[n++] = d;
        if (!n || --s_len <= 0) return new_pipe();
        const int8_t *ahead = DIRS[s_dir];
        const bool straight = free_cell(s_cell[0] + ahead[0], s_cell[1] + ahead[1], s_cell[2] + ahead[2]) && rnd(100) < 65;
        if (!straight) {
            s_dir = open[rnd(n)];
            sphere(float(s_cell[0]), float(s_cell[1]), float(s_cell[2]), JOINT);  // the elbow
        }
        s_used[s_cell[0] + DIRS[s_dir][0]][s_cell[1] + DIRS[s_dir][1]][s_cell[2] + DIRS[s_dir][2]] = true;
    }
    const float t = float(++s_sub) / SUB;
    sphere(s_cell[0] + DIRS[s_dir][0] * t, s_cell[1] + DIRS[s_dir][1] * t, s_cell[2] + DIRS[s_dir][2] * t, R);
    if (s_sub == SUB) {
        for (int a = 0; a < 3; a++) s_cell[a] += DIRS[s_dir][a];
        s_sub = 0;
    }
}

void frame()
{
    if (!s_z) return;
    s_dirty = {W, H, -1, -1};
    for (int i = 0; i < 3; i++) step();
    if (s_dirty.x2 >= s_dirty.x1) lv_obj_invalidate_area(s_canvas, &s_dirty);
}

void stop()
{
    heap_caps_free(s_z);
    s_z = nullptr;
    for (Shade &s : s_shade) s = {};
}

}  // namespace pipes

// ------------------------------------------------------------------------------------------------ maze
// A random maze walked by the right-hand rule, raycast in 2-pixel columns with brick walls that darken with
// distance. Reaching the far corner builds a new maze.
namespace maze {

constexpr int TEX = 64, SHADES = 8, RAYS = W / 2;
constexpr float WALL = 0.6f;  // wall height / corridor width

logic::Maze s_maze;   // the grid and the walker (maze_logic.h)
uint16_t *s_tex;      // SHADES x TEX x TEX
uint16_t s_sky[H];    // ceiling (top half) and floor (bottom half) color by row

void generate() { s_maze.generate([](int n) { return rnd(n); }, lv_tick_get()); }

void start()
{
    s_tex = static_cast<uint16_t *>(psram(SHADES * TEX * TEX * 2));
    if (!s_tex) return;
    for (int v = 0; v < TEX; v++)
        for (int u = 0; u < TEX; u++) {
            const int row = v / 16, bu = (u + (row & 1) * 16) % 32;  // 4 rows of 32 x 16 bricks, staggered
            const bool mortar = v % 16 < 2 || bu < 2;
            const uint32_t brick = lerp(0x8A3A22, 0xB4583A, float((row * 7 + (u + (row & 1) * 16) / 32 * 3) % 5) / 4);
            const uint32_t c = lerp(mortar ? 0x7A7468 : brick, 0, float(rnd(20)) / 100);
            for (int s = 0; s < SHADES; s++) s_tex[(s * TEX + v) * TEX + u] = c565(scale(c, 1 - s * 0.11f));
        }
    for (int y = 0; y < H / 2; y++) s_sky[y] = c565(lerp(0x34344E, 0x0C0C16, float(y) / (H / 2)));
    for (int y = H / 2; y < H; y++) s_sky[y] = c565(lerp(0x101010, 0x5A4A3A, float(y - H / 2) / (H / 2)));
    generate();
}

void frame()
{
    if (!s_tex) return;
    float px, py, a;
    if (!s_maze.advance(lv_tick_get(), px, py, a)) generate();  // the far corner: a new maze
    const float dx = std::cos(a), dy = std::sin(a), plx = -dy * 0.8f, ply = dx * 0.8f;  // ~77 degree view
    static int16_t top[RAYS], bot[RAYS];
    static int32_t step[RAYS];
    static const uint16_t *tex[RAYS];  // the texture column, at its shade
    for (int c = 0; c < RAYS; c++) {
        const float cam = 2 * (c + .5f) / RAYS - 1, rx = dx + plx * cam, ry = dy + ply * cam;
        int mx = int(px), my = int(py);
        const float ddx = rx == 0 ? 1e30f : std::fabs(1 / rx), ddy = ry == 0 ? 1e30f : std::fabs(1 / ry);
        const int sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1;
        float tx = (rx < 0 ? px - mx : mx + 1 - px) * ddx, ty = (ry < 0 ? py - my : my + 1 - py) * ddy;
        int side;
        do {  // the border is all wall, so this ends
            if (tx < ty) tx += ddx, mx += sx, side = 0;
            else ty += ddy, my += sy, side = 1;
        } while (!s_maze.grid[my][mx]);
        const float dist = std::max(0.05f, side ? ty - ddy : tx - ddx);
        float wx = side ? px + dist * rx : py + dist * ry;
        wx -= std::floor(wx);
        int u = int(wx * TEX);
        if ((side == 0 && rx > 0) || (side == 1 && ry < 0)) u = TEX - 1 - u;
        const int h = int(WALL * H / dist), shade = std::clamp(int(dist * 0.8f) + side, 0, SHADES - 1);
        top[c] = int16_t(std::max(-32000, H / 2 - h / 2)), bot[c] = int16_t(std::min(32000, H / 2 + h / 2));
        step[c] = (TEX << 16) / std::max(1, h);
        tex[c] = s_tex + shade * TEX * TEX + u;
    }
    for (int y = 0; y < H; y++) {  // row by row: PSRAM is much faster written in order
        uint32_t *row = reinterpret_cast<uint32_t *>(s_px + y * W);
        const uint32_t sky = s_sky[y] * 0x10001u;
        for (int c = 0; c < RAYS; c++) {
            if (y < top[c] || y >= bot[c]) row[c] = sky;
            else row[c] = tex[c][(((y - top[c]) * step[c]) >> 16 & (TEX - 1)) * TEX] * 0x10001u;
        }
    }
    lv_obj_invalidate(s_canvas);
}

void stop()
{
    heap_caps_free(s_tex);
    s_tex = nullptr;
}

}  // namespace maze

// ---------------------------------------------------------------------------------------------- NASA photos
// The feed, the photo list and the shuffle state live on the net task (jobs run there one at a time, so they need no
// lock); the screen only sees finished frames, handed over under the UI lock. A job that finishes after the saver
// closed (its session is gone) frees its own frame. The shown-photo hashes outlive the saver, so waking up and
// idling again carries on through the list instead of starting over.
namespace nasa {

const char *TAG = "nasa";
// net task only
std::string s_feed;              // the raw RSS (PSRAM), parsed again when the saver opens
int64_t s_feed_at;               // esp_timer us, 0 = never
std::vector<::nasa::Photo> s_photos;  // while a saver runs
std::vector<uint32_t> s_shown;   // hashes, kept between runs
// UI side (LVGL lock)
uint32_t s_session;              // changes when a saver opens or closes
uint16_t *s_from, *s_to, *s_ready;  // crossfade source / target, and the next frame, decoded
std::string s_ready_title;
lv_obj_t *s_caption;
bool s_loading, s_failed, s_any;  // a job is out; the first load failed; a photo is on screen
int s_step = -1;                 // crossfade step, -1 = holding a photo
uint32_t s_shown_at, s_asked_at; // lv_tick of the last fade's end / the last request

struct JpegError {
    jpeg_error_mgr mgr;
    jmp_buf jump;
};

// A fw x fh RGB565 frame in PSRAM (centered, black around a smaller picture), or nullptr. libjpeg-turbo, because the
// resized photos are progressive JPEGs. avg (optional): the picture's average color, 0xRRGGBB, sampled every 4th pixel.
// fill: scaled (by eighths, 1/8 to 2x) to cover the frame, its overflow cut; else only halved while twice the frame.
uint16_t *decode(const std::string &jpg, int fw = W, int fh = H, uint32_t *avg = nullptr, bool fill = false)
{
    auto *out = static_cast<uint16_t *>(psram(size_t(fw) * fh * 2));
    if (!out) return nullptr;
    std::fill(out, out + fw * fh, 0);
    jpeg_decompress_struct ci;
    JpegError err;
    ci.err = jpeg_std_error(&err.mgr);
    err.mgr.error_exit = [](j_common_ptr c) { longjmp(reinterpret_cast<JpegError *>(c->err)->jump, 1); };
    err.mgr.output_message = [](j_common_ptr) {};
    uint16_t *volatile row = nullptr;  // volatile: still valid after the longjmp
    if (setjmp(err.jump)) {
        jpeg_destroy_decompress(&ci);
        heap_caps_free(row);
        heap_caps_free(out);
        return nullptr;
    }
    jpeg_create_decompress(&ci);
    jpeg_mem_src(&ci, reinterpret_cast<const unsigned char *>(jpg.data()), jpg.size());
    jpeg_read_header(&ci, TRUE);
    ci.out_color_space = JCS_RGB565;
    ci.dither_mode = JDITHER_ORDERED;  // smooth skies in 16 bits
    if (fill && ci.image_width && ci.image_height) {
        const unsigned need = std::max((8u * fw + ci.image_width - 1) / ci.image_width, (8u * fh + ci.image_height - 1) / ci.image_height);
        ci.scale_num = std::clamp(need, 1u, 16u), ci.scale_denom = 8;
    } else
        while (ci.scale_denom < 8 && ci.image_width / (ci.scale_denom * 2) >= unsigned(fw) &&
               ci.image_height / (ci.scale_denom * 2) >= unsigned(fh))
            ci.scale_denom *= 2;  // only if the server sent a big one anyway
    jpeg_start_decompress(&ci);
    const int w = int(ci.output_width), ox = (fw - w) / 2, oy = (fh - int(ci.output_height)) / 2;
    uint32_t sum_r = 0, sum_g = 0, sum_b = 0, n = 0;
    row = static_cast<uint16_t *>(psram(size_t(w) * 2));
    if (!row) longjmp(err.jump, 1);
    while (ci.output_scanline < ci.output_height) {
        const int y = int(ci.output_scanline) + oy;
        JSAMPROW r = reinterpret_cast<JSAMPROW>(row);
        jpeg_read_scanlines(&ci, &r, 1);
        if (avg && (ci.output_scanline & 3) == 0)
            for (int x = 0; x < w; x += 4, n++) sum_r += row[x] >> 11, sum_g += row[x] >> 5 & 63, sum_b += row[x] & 31;
        if (y < 0 || y >= fh) continue;
        const int x0 = std::max(0, -ox), x1 = std::min(w, fw - ox);
        if (x0 < x1) std::copy(row + x0, row + x1, out + y * fw + x0 + ox);
    }
    if (avg && n) *avg = (sum_r * 255 / 31 / n) << 16 | (sum_g * 255 / 63 / n) << 8 | (sum_b * 255 / 31 / n);
    jpeg_finish_decompress(&ci);
    jpeg_destroy_decompress(&ci);
    heap_caps_free(row);
    return out;
}

// Net task: the feed when stale, the next photo in the shuffle, decoded.
void load(uint32_t session)
{
    const int64_t now = esp_timer_get_time();
    if (s_feed.empty() || now - s_feed_at > app::NASA_FEED_MAX_AGE_S * 1000000LL) {
        net::Response r = net::get(app::NASA_FEED_URL, app::NASA_FEED_MAX_BYTES);
        if (r.ok()) {
            s_feed = std::move(r.body);
            s_feed_at = now;
            s_photos.clear();
        }
    }
    if (s_photos.empty()) s_photos = ::nasa::parse_feed(s_feed, app::NASA_MAX_PHOTOS, 160);
    uint16_t *frame = nullptr;
    std::string title;
    if (const int i = ::nasa::pick(s_photos, s_shown, esp_random()); i >= 0) {
        const int64_t t0 = esp_timer_get_time();
        const net::Response r = net::get(::nasa::sized_url(s_photos[i].url, W, H), app::NASA_PHOTO_MAX_BYTES);
        const int64_t t1 = esp_timer_get_time();
        const size_t free_in = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        if (r.ok() && !(frame = decode(r.body))) ESP_LOGW(TAG, "can't decode %s", s_photos[i].url.c_str());
        ESP_LOGI(TAG, "photo %d/%u: %u B, fetch %lld ms, decode %lld ms, internal RAM free %u -> %u", i + 1, unsigned(s_photos.size()),
                 unsigned(r.body.size()), (t1 - t0) / 1000, (esp_timer_get_time() - t1) / 1000, unsigned(free_in),
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
        title = s_photos[i].title;
    }
    if (!bsp::lock()) return heap_caps_free(frame);
    if (session == s_session) {
        s_loading = false;
        s_failed = !frame;
        heap_caps_free(s_ready);
        s_ready = frame;
        s_ready_title = std::move(title);
        frame = nullptr;
    }
    bsp::unlock();
    heap_caps_free(frame);  // the saver closed meanwhile
}

void request()
{
    s_loading = true;
    s_asked_at = lv_tick_get();
    net::post([session = s_session] { load(session); });
}

// dst = a + (b - a) * alpha / 32, per RGB565 channel: green / red / blue spread out in one 32-bit word.
void blend(uint16_t *dst, const uint16_t *a, const uint16_t *b, uint32_t alpha)
{
    for (int i = 0; i < W * H; i++) {
        const uint32_t x = (a[i] | uint32_t(a[i]) << 16) & 0x07E0F81F, y = (b[i] | uint32_t(b[i]) << 16) & 0x07E0F81F;
        const uint32_t m = ((x * (32 - alpha) + y * alpha) >> 5) & 0x07E0F81F;
        dst[i] = uint16_t(m | m >> 16);
    }
}

void frame();

void start()
{
    s_session++;
    s_from = static_cast<uint16_t *>(psram(W * H * 2));
    s_loading = s_failed = s_any = false;
    s_step = -1;
    s_caption = lv_label_create(lv_obj_get_parent(s_canvas));  // the same dim style as the now-playing line
    lv_obj_set_style_text_font(s_caption, FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_caption, rgb(0x8890A8), 0);
    lv_obj_set_style_bg_color(s_caption, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_caption, LV_OPA_60, 0);
    lv_obj_set_style_pad_hor(s_caption, 6, 0);
    lv_obj_set_style_pad_ver(s_caption, 2, 0);
    lv_obj_set_style_max_width(s_caption, W - 16, 0);
    lv_label_set_long_mode(s_caption, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(s_caption, tr("Loading NASA photos...").c_str());
    lv_obj_align(s_caption, LV_ALIGN_TOP_LEFT, 8, 6);
    request();
}

void stop()
{
    s_session++;  // a job still out frees its own frame
    for (uint16_t **p : {&s_from, &s_to, &s_ready}) heap_caps_free(*p), *p = nullptr;
    s_caption = nullptr;
    net::post([] { s_photos = {}; });  // the list again from s_feed next time
}

void fall_back();  // the starfield, when the first photo can't be had (no network)

void frame()
{
    const uint32_t now = lv_tick_get();
    if (s_step >= 0) {
        s_step++;
        blend(s_px, s_from, s_to, uint32_t(s_step * 32 / app::NASA_FADE_STEPS));
        lv_obj_invalidate(s_canvas);
        if (s_step < app::NASA_FADE_STEPS) return;
        heap_caps_free(s_to);
        s_to = nullptr;
        s_step = -1;
        s_shown_at = now;
        s_any = true;
        return request();  // decoded while this one shows
    }
    if (s_failed && !s_any) return fall_back();
    if (s_ready && (!s_any || now - s_shown_at >= uint32_t(settings::get().screensaver_cycle_s) * 1000)) {
        std::memcpy(s_from, s_px, W * H * 2);
        s_to = s_ready;
        s_ready = nullptr;
        s_step = 0;
        lv_label_set_text(s_caption, s_ready_title.c_str());
    } else if (!s_ready && !s_loading && now - s_asked_at >= uint32_t(app::NASA_RETRY_S) * 1000) {
        request();
    }
}

}  // namespace nasa

// ------------------------------------------------------------------------------------------------ the screen

// The station's logo in the corner, that text to its left (radio with a usable logo only): fetched on the net task with the Art saver's
// lookup and cache, SAVER_LOGO px square. s_logo_for: the stream it was asked for; s_logo_job: bumped by each ask and on
// close, so a late answer for a closed screen or another station is dropped.
constexpr int SAVER_LOGO = 44;
uint16_t *station_logo_px(const std::string &name, const std::string &stream, const std::string &logo);  // in cover::, below
lv_obj_t *s_logo;
lv_image_dsc_t s_logo_dsc;
uint16_t *s_logo_px;
std::string s_logo_for;
uint32_t s_logo_job;

void show_logo(uint16_t *px)  // takes px (nullptr: none); LVGL locked
{
    heap_caps_free(s_logo_px);
    s_logo_px = px;
    if (!s_logo) return;
    if (px) {
        s_logo_dsc.header = {};
        s_logo_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        s_logo_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        s_logo_dsc.header.w = s_logo_dsc.header.h = SAVER_LOGO;
        s_logo_dsc.header.stride = SAVER_LOGO * 2;
        s_logo_dsc.data_size = SAVER_LOGO * SAVER_LOGO * 2;
        s_logo_dsc.data = reinterpret_cast<const uint8_t *>(px);
        lv_image_set_src(s_logo, &s_logo_dsc);
    }
    lv_obj_set_hidden(s_logo, !px);
}

void update_title(lv_timer_t *);
lv_timer_cb_t s_logo_relayout;  // the screen's own update, run when a logo arrives (PC savers: update_title; VU: vu_update)

void ask_logo(const std::string &name, const std::string &stream, const std::string &logo)
{
    if (stream == s_logo_for) return;
    s_logo_for = stream;
    show_logo(nullptr);
    const uint32_t job = ++s_logo_job;  // also when nothing plays: drops the last station's, still on its way
    if (stream.empty()) return;
    net::post([=] {
        uint16_t *px = station_logo_px(name, stream, logo);
        if (!bsp::lock()) return heap_caps_free(px);
        if (job == s_logo_job) show_logo(px), s_logo_relayout(nullptr);  // lays the text out beside it now
        else heap_caps_free(px);
        bsp::unlock();
    });
}

// The logo's square in a bottom corner of a saver screen, hidden until a logo comes; gone with the screen.
void make_logo(lv_obj_t *scr, lv_timer_cb_t relayout, bool left = false)
{
    s_logo_relayout = relayout;
    s_logo = lv_image_create(scr);
    lv_obj_set_size(s_logo, SAVER_LOGO, SAVER_LOGO);
    lv_obj_set_style_radius(s_logo, 4, 0);  // rounded like the Art saver's badge
    lv_obj_set_style_clip_corner(s_logo, true, 0);
    lv_obj_set_clickable(s_logo, false);  // a tap wakes
    lv_obj_set_hidden(s_logo, true);
    lv_obj_align(s_logo, left ? LV_ALIGN_BOTTOM_LEFT : LV_ALIGN_BOTTOM_RIGHT, left ? 8 : -8, -6);
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        s_logo = nullptr;
        s_logo_job++;  // a logo still on its way is dropped
        s_logo_for.clear();
        show_logo(nullptr);
    }, LV_EVENT_DELETE, nullptr);
}

// The radio station playing, for the logo: asked when it changes, cleared when nothing plays.
void ask_playing_logo(const audio::Status &st, const media::Now &n, bool playing)
{
    if (!playing || n.mode != media::Mode::Radio) return ask_logo("", "", "");
    const media::Station sn = n.station < 0 ? n.listed : media::station(n.station);
    ask_logo(n.title, sn.url.empty() ? st.url : sn.url, sn.logo);
}

// What plays, dim, bottom right: the station (or show / track), then the artist and the song on lines of their own;
// hidden when nothing plays.
void update_title(lv_timer_t *)
{
    const audio::Status st = audio::status();
    using S = audio::State;
    std::string text;
    if (st.state != S::Stopped && st.state != S::Paused && st.state != S::Error) {
        const media::Now n = media::now();
        const bool radio = n.mode == media::Mode::Radio, music = n.mode == media::Mode::Music;
        ask_playing_logo(st, n, true);
        // the logo, when one is shown, stands for the note
        text = (s_logo_px ? "" : LV_SYMBOL_AUDIO "  ") + (music && !st.title.empty() ? st.title : n.title);  // a track's ID3 title
        if (radio) {
            const auto [artist, song] = media::detail::split_title(st.title);  // "Artist - Song"
            for (const std::string &line : {artist, song})
                if (!line.empty()) text += "\n" + line;
        } else if (!n.subtitle.empty()) text += "\n" + n.subtitle;
    }
    if (text.empty()) ask_logo("", "", "");  // nothing plays: no logo
    lv_obj_set_hidden(s_title, text.empty());
    if (!text.empty() && text != lv_label_get_text(s_title)) lv_label_set_text(s_title, text.c_str());
    // the logo in the corner and the lines to its left, their bottoms level; without one, the lines take the corner
    const bool logo = s_logo && s_logo_px;
    lv_obj_set_style_max_width(s_title, W - 16 - (logo ? SAVER_LOGO + 6 : 0), 0);
    if (logo) lv_obj_align_to(s_title, s_logo, LV_ALIGN_OUT_LEFT_BOTTOM, -6, 0);
    else lv_obj_align(s_title, LV_ALIGN_BOTTOM_RIGHT, -8, -6);
}

settings::ComputerSaver s_kind;
bool s_nasa;  // the NASA slideshow (s_kind unused)

void nasa::fall_back()
{
    lv_obj_delete(s_caption);
    stop();
    s_nasa = false;
    s_kind = settings::ComputerSaver::Stars;
    std::fill(s_px, s_px + W * H, 0);
    stars::start();
    lv_timer_set_cb(s_frame, [](lv_timer_t *) { stars::frame(); });
    lv_timer_set_period(s_frame, 60);
}

void cleanup(lv_event_t *)
{
    lv_timer_delete(s_frame);
    lv_timer_delete(s_title_timer);
    if (s_nasa) nasa::stop();
    if (s_kind == settings::ComputerSaver::Pipes) pipes::stop();
    if (s_kind == settings::ComputerSaver::Maze) maze::stop();
    heap_caps_free(s_px);  // the canvas only drops its cache entry when deleted: it no longer reads the pixels
    s_px = nullptr;
    s_canvas = s_title = nullptr;
}

}  // namespace

namespace {

// The saver screen: the black canvas and the now-playing line. nullptr when a saver is open or PSRAM is short.
lv_obj_t *open_screen()
{
    if (s_px) return nullptr;  // one saver at a time: they share this file's state
    s_px = static_cast<uint16_t *>(psram(W * H * 2));
    if (!s_px) return nullptr;
    s_seed = esp_random() | 1;
    std::fill(s_px, s_px + W * H, 0);
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    s_canvas = lv_canvas_create(scr);
    lv_canvas_set_buffer(s_canvas, s_px, W, H, LV_COLOR_FORMAT_RGB565);

    s_title = lv_label_create(scr);
    lv_obj_set_style_text_font(s_title, FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_title, rgb(0x8890A8), 0);
    lv_obj_set_style_bg_color(s_title, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_title, LV_OPA_60, 0);
    lv_obj_set_style_pad_hor(s_title, 6, 0);
    lv_obj_set_style_pad_ver(s_title, 2, 0);
    lv_obj_set_style_max_width(s_title, W - 16, 0);
    lv_label_set_long_mode(s_title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(s_title, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(s_title, "");
    lv_obj_align(s_title, LV_ALIGN_BOTTOM_RIGHT, -8, -6);
    make_logo(scr, update_title);
    update_title(nullptr);
    s_title_timer = lv_timer_create(update_title, 2000, nullptr);
    lv_obj_add_event_cb(scr, cleanup, LV_EVENT_DELETE, nullptr);
    return scr;
}

}  // namespace

lv_obj_t *computer_saver_open(settings::ComputerSaver kind)
{
    using K = settings::ComputerSaver;
    if (kind == K::Random) kind = K(esp_random() % 4);
    lv_obj_t *scr = open_screen();
    if (!scr) return nullptr;
    s_kind = kind;
    s_nasa = false;
    switch (kind) {
    case K::Maze: maze::start(), s_frame = lv_timer_create([](lv_timer_t *) { maze::frame(); }, 60, nullptr); break;
    case K::Pipes: pipes::start(), s_frame = lv_timer_create([](lv_timer_t *) { pipes::frame(); }, 30, nullptr); break;
    case K::Stars: stars::start(), s_frame = lv_timer_create([](lv_timer_t *) { stars::frame(); }, 60, nullptr); break;
    default: rain::start(), s_frame = lv_timer_create([](lv_timer_t *) { rain::frame(); }, 70, nullptr); break;
    }
    return scr;
}

// ------------------------------------------------------------------------------------------------ VU meter
// The Player's visualizer, whichever is picked there, over most of the screen (no canvas: it draws itself). Bottom
// left, the station's logo when it has one, then what plays beside it: the station on one line, the stream's
// "artist - song" under it; bottom right, a dim clock.
namespace {

lv_obj_t *s_vu_name, *s_vu_song, *s_vu_time, *s_vu_track, *s_vu_fill;
constexpr int VU_BAR_W = W - 16;
constexpr int VU_TEXT_W = W - 96;  // what the clock leaves
lv_timer_t *s_vu_timer;

void set_text(lv_obj_t *l, const std::string &t)
{
    if (t != lv_label_get_text(l)) lv_label_set_text(l, t.c_str());  // the same text would still redraw it
}

// The savers' buffer bar on a stream: how full (0..1) by seconds of audio, -1 when there is nothing to show.
float buffer_fill(const audio::Status &st)
{
    if (st.duration_ms || st.buffer_ms < 0 || st.state == audio::State::Stopped || st.state == audio::State::Error) return -1;
    return std::min(1.0f, float(st.buffer_ms) / app::SAVER_BUFFER_FULL_MS);
}

std::string clock_text()
{
    char clock[12] = "--:--";
    if (timekeep::valid()) {
        const time_t t = time(nullptr);
        tm now;
        localtime_r(&t, &now);
        if (settings::get().clock_24h) snprintf(clock, sizeof clock, "%02d:%02d", now.tm_hour, now.tm_min);
        else snprintf(clock, sizeof clock, "%d:%02d %s", (now.tm_hour + 11) % 12 + 1, now.tm_min, now.tm_hour < 12 ? "AM" : "PM");
    }
    return clock;
}

void vu_update(lv_timer_t *)
{
    const audio::Status st = audio::status();
    using S = audio::State;
    const bool playing = st.state != S::Stopped && st.state != S::Paused && st.state != S::Error;
    const media::Now n = media::now();
    const bool music = n.mode == media::Mode::Music;
    set_text(s_vu_name, music && !st.title.empty() ? st.title : n.title);  // a card track: its ID3 title, then the folder
    set_text(s_vu_song, !playing ? "" : n.mode == media::Mode::Radio ? st.title : n.subtitle);
    ask_playing_logo(st, n, playing);
    const int beside = s_logo_px ? SAVER_LOGO + 8 : 0;  // the lines start right of the logo
    for (lv_obj_t *l : {s_vu_name, s_vu_song}) lv_obj_set_width(l, VU_TEXT_W - beside);
    lv_obj_align(s_vu_name, LV_ALIGN_BOTTOM_LEFT, 8 + beside, -24);
    lv_obj_align(s_vu_song, LV_ALIGN_BOTTOM_LEFT, 8 + beside, -6);
    scroll_speed(s_vu_name);
    scroll_speed(s_vu_song);
    set_text(s_vu_time, clock_text());
    const float f = buffer_fill(st);
    lv_obj_set_hidden(s_vu_track, f < 0);
    lv_obj_set_hidden(s_vu_fill, f < 0);
    if (f >= 0) lv_obj_set_width(s_vu_fill, int(VU_BAR_W * f));
}

lv_obj_t *vu_bar(lv_obj_t *scr, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(scr);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, 8, 267);  // between the visualizer (8..266) and the logo (270..)
    lv_obj_set_size(o, VU_BAR_W, 2);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, rgb(color), 0);
    return o;
}

lv_obj_t *vu_label(lv_obj_t *scr, const lv_font_t *font, uint32_t color, int width)
{
    lv_obj_t *l = lv_label_create(scr);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_label_set_text(l, "");
    if (width) {  // left-aligned, scrolling round when it doesn't fit: the whole name, never cut
        lv_obj_set_width(l, width);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_LEFT, 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    }
    return l;
}

}  // namespace

lv_obj_t *vu_saver_open()
{
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_clickable(spectrum(scr, 8, 8, W - 16, 258), false);  // a tap wakes, not cycles
    s_vu_track = vu_bar(scr, scale(GREEN, 0.22f));
    s_vu_fill = vu_bar(scr, GREEN);
    s_vu_name = vu_label(scr, FONT_BIG, GREEN, VU_TEXT_W);
    lv_obj_align(s_vu_name, LV_ALIGN_BOTTOM_LEFT, 8, -24);
    s_vu_song = vu_label(scr, FONT_UI, LABEL, VU_TEXT_W);
    lv_obj_align(s_vu_song, LV_ALIGN_BOTTOM_LEFT, 8, -6);
    s_vu_time = vu_label(scr, FONT_SMALL, BEV_HI, 0);
    lv_obj_align(s_vu_time, LV_ALIGN_BOTTOM_RIGHT, -8, -6);
    make_logo(scr, vu_update, true);
    vu_update(nullptr);
    s_vu_timer = lv_timer_create(vu_update, 1000, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *) { lv_timer_delete(s_vu_timer); }, LV_EVENT_DELETE, nullptr);
    return scr;
}

// ------------------------------------------------------------------------------------------------- cover art
// The cover of what plays (iTunes artwork, asked at the screen height) on the left, the artist and the song beside it
// on a panel tinted with the cover's own colors; both crossfade when the song changes. A net job finds, downloads and
// decodes the cover; the screen only sees the finished frame, handed over under the UI lock (as in the NASA saver).
// No cover (a jingle, no network, nothing found): on radio the station's logo (radio-browser, by its stream URL) or a tile
// made from its name; elsewhere a dim note, and the panel in phosphor green.
namespace {
namespace cover {

// The panel starts where the cover ends, but the cover dissolves into it over SCRIM_W pixels (stripes of rising
// opacity) and the text starts well inside that fade, so it gets about 30% more width than a panel of its own.
constexpr int PX = app::ART_COVER_PX, PANEL_W = W - PX, SCRIM_X = 224, STRIPE = 3, STRIPES = (PX - SCRIM_X) / STRIPE,
              TEXT_X = 288, TEXT_W = W - TEXT_X - 14;
// The oscilloscope under the text, on the panel's bottom right (above the progress bar at H - 30); the text sits above it.
constexpr int WAVE_Y = 206, WAVE_H = 76, WAVE_FRAME_MS = 50;

// The artist and the song start over the cover (the source line, scope and bar keep to the panel): a dark band fading in
// from the left and a 1 px drop shadow keep them readable on any picture; their colors are light tints of the accent.
constexpr int LINE_X = 196, LINE_W = W - LINE_X - 14, BAND_X = LINE_X - 36, SHADOW_OPA = 200;

// A song's or show's cover is CW wide, spilling over the panel (asked and decoded at that size, its top and bottom cut
// to the screen): a plain image, no transform, so the scope redrawing over its edge costs nothing extra. Logos and tiles
// stay PX square. The fade and the panel start where the picture ends.
constexpr int CW = 368;

// A song's cover on radio: the station's logo, small, top right below the source line; the text starts under it.
constexpr int BADGE = 44, BADGE_X = W - 14 - BADGE, BADGE_Y = 32;

// Pictures that are not covers (logos, tiles) stay in the clear part of the square, left of where it fades into the panel.
constexpr int WORDS_ART = 52;  // the Lyrics saver: the cover, small, top left

constexpr logo::Zone LOGO_ZONE = {16, 28, SCRIM_X - 32, PX - 56};

struct Cover {
    uint16_t *px = nullptr;  // PSRAM
    lv_image_dsc_t dsc{};
    uint32_t color = 0;  // average
    bool photo = false;         // a song's or show's cover, CW wide; not a logo or a name tile (PX square)
    uint16_t *badge = nullptr;  // a song's cover on radio: the station's logo, BADGE x BADGE (PSRAM), or none
    lv_image_dsc_t badge_dsc{};
};
struct Want {  // what a cover is for
    std::string term, hint;
    std::string file;  // a card file ("/sdcard/..."): its own picture, or one in its folder, comes before any lookup
    bool podcast = false;
    std::string name, stream, logo;  // radio: the station's name, stream URL and logo URL ("" = not known): the fallback picture
    // The logo is compared on its own (tick()): job() records the one a lookup found, so that fill-in asks nothing again.
    bool operator==(const Want &o) const { return term == o.term && hint == o.hint && file == o.file && podcast == o.podcast && name == o.name && stream == o.stream; }
};
struct Palette {
    uint32_t top, bottom, accent, artist, song;
};
struct Lines {
    bool playing = false;
    std::string top, artist, song;
    Want want;
};

uint32_t s_session;  // changes when the saver opens or closes
lv_obj_t *s_stripes[STRIPES];
lv_obj_t *s_scr, *s_panel, *s_img, *s_old, *s_rule, *s_src, *s_artist, *s_song, *s_time, *s_track, *s_fill, *s_wave, *s_badge;
lv_obj_t *s_band, *s_artist_sh, *s_song_sh;  // behind the artist and the song: the dark band, their shadows
int s_edge = PX;  // the picture's right edge on screen: where the fade and the panel go
bool s_badge_on;   // s_badge shows the current cover's badge
bool s_badge_new;  // ...and fades in with it (another station's logo, or none before)
Lines s_lines;     // what show_text() last laid out: again when the badge comes or goes
lv_timer_t *s_timer, *s_wave_timer;
lv_draw_buf_t *s_wave_buf;  // A8 coverage of the trace, TEXT_W x WAVE_H (PSRAM)
logo::Rows s_wave_rows;     // what the last frame covered
uint32_t s_wave_color;
bool s_wave_on;             // something plays: the trace runs, else it is hidden and the timer does nothing
Cover *s_cur, *s_old_cover, *s_in;  // on screen / fading out / arrived, not shown yet
bool s_in_ready, s_busy, s_fading;
Want s_asked;
uint32_t s_asked_at;
std::string s_key;
Palette s_pal, s_from, s_to;
// The Lyrics saver: this one with the words laid over it while they can be shown in time.
lv_obj_t *s_words, *s_words_img, *s_words_artist, *s_words_song;
Karaoke s_karaoke;
lv_timer_t *s_words_timer;

void drop(Cover *c)
{
    if (c) heap_caps_free(c->px), heap_caps_free(c->badge);
    delete c;
}

Palette palette_for(const Cover *c)
{
    if (!c) return {0x1E1E2E, 0x0A0A12, GREEN, 0xE8FFE8, 0x7FBF8F};
    const uint32_t r = c->color >> 16, g = c->color >> 8 & 255, b = c->color & 255, top = std::max({r, g, b, uint32_t(1)});
    const uint32_t full = (r * 255 / top) << 16 | (g * 255 / top) << 8 | (b * 255 / top);  // the hue at full brightness
    const uint32_t accent = lerp(full, WHITE, 0.2f);
    return {scale(c->color, 0.38f), scale(c->color, 0.12f), accent, lerp(accent, WHITE, 0.8f), lerp(accent, WHITE, 0.4f)};
}

Palette mix(const Palette &a, const Palette &b, float t)
{
    return {lerp(a.top, b.top, t), lerp(a.bottom, b.bottom, t), lerp(a.accent, b.accent, t), lerp(a.artist, b.artist, t),
            lerp(a.song, b.song, t)};
}

void apply(const Palette &p)
{
    lv_obj_set_style_bg_color(s_panel, rgb(p.top), 0);
    lv_obj_set_style_bg_grad_color(s_panel, rgb(p.bottom), 0);
    for (lv_obj_t *o : s_stripes) {
        lv_obj_set_style_bg_color(o, rgb(p.top), 0);
        lv_obj_set_style_bg_grad_color(o, rgb(p.bottom), 0);
    }
    lv_obj_set_style_bg_color(s_rule, rgb(p.accent), 0);
    lv_obj_set_style_bg_color(s_fill, rgb(p.accent), 0);
    lv_obj_set_style_bg_color(s_track, rgb(scale(p.accent, 0.22f)), 0);
    lv_obj_set_style_text_color(s_src, rgb(p.accent), 0);
    lv_obj_set_style_text_color(s_time, rgb(scale(p.accent, 0.6f)), 0);
    lv_obj_set_style_text_color(s_artist, rgb(p.artist), 0);
    lv_obj_set_style_text_color(s_song, rgb(p.song), 0);
    lv_obj_set_style_border_color(s_badge, rgb(scale(p.accent, 0.7f)), 0);
    if (s_words) {
        lv_obj_set_style_bg_color(s_words, rgb(p.top), 0);
        lv_obj_set_style_bg_grad_color(s_words, rgb(p.bottom), 0);
        lv_obj_set_style_text_color(s_words_artist, rgb(p.accent), 0);
        lv_obj_set_style_text_color(s_words_song, rgb(p.song), 0);
        karaoke_colors(s_karaoke, p.artist, lerp(p.top, p.accent, 0.45f));
    }
    s_pal = p;
}

// Wrapped to the panel, then cut with "..." at max_h: returns the height it takes.
int fit(lv_obj_t *l, const std::string &text, int max_h)
{
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_height(l, LV_SIZE_CONTENT);
    lv_label_set_text(l, text.c_str());
    lv_obj_update_layout(l);
    if (lv_obj_get_height(l) > max_h) {
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, max_h);
    }
    return lv_obj_get_height(l);
}

// Artist, a short rule, the song: the block centered between the source line and the oscilloscope.
void show_text(const Lines &L)
{
    constexpr int BOTTOM = WAVE_Y - 6, GAP = 12, RULE = 3;
    s_lines = L;
    const int TOP = s_badge_on ? BADGE_Y + BADGE + 8 : 34;  // under the badge: two lines each still fit
    lv_label_set_text(s_src, L.top.c_str());
    const int ah = fit(s_artist, L.artist, s_badge_on ? 40 : 72), sh = L.song.empty() ? 0 : fit(s_song, L.song, s_badge_on ? 36 : 66);
    if (!sh) lv_label_set_text(s_song, "");
    const int block = ah + (sh ? GAP + RULE + GAP + sh : 0);
    const int y = TOP + std::max(0, (BOTTOM - TOP - block) / 2);
    lv_obj_set_pos(s_artist, LINE_X, y);
    lv_obj_set_hidden(s_rule, sh == 0);
    lv_obj_set_pos(s_rule, LINE_X, y + ah + GAP);
    lv_obj_set_pos(s_song, LINE_X, y + ah + GAP + RULE + GAP);
    lv_obj_set_pos(s_band, BAND_X, y - 12);
    lv_obj_set_height(s_band, block + 24);
    // the same text, 1 px down right (positions from here: lv_obj_get_y() is the old place until the next layout)
    const int song_y = y + ah + GAP + RULE + GAP;
    for (auto [l, sh_l, at] : {std::tuple{s_artist, s_artist_sh, y}, std::tuple{s_song, s_song_sh, song_y}}) {
        lv_label_set_long_mode(sh_l, lv_label_get_long_mode(l));
        lv_obj_set_height(sh_l, lv_obj_get_height(l));
        lv_label_set_text(sh_l, lv_label_get_text(l));
        lv_obj_set_pos(sh_l, LINE_X + 1, at + 1);
    }
}

// What plays, as the three lines the panel shows and what to look a cover up with.
Lines now_lines()
{
    const audio::Status st = audio::status();
    using S = audio::State;
    Lines L;
    L.playing = st.state != S::Stopped && st.state != S::Paused && st.state != S::Error;
    if (!L.playing) return L;
    const media::Now n = media::now();
    const auto [artist, song] = media::detail::split_title(st.title);  // the stream's "Artist - Song", or a card file's ID3 tag
    switch (n.mode) {
    case media::Mode::Podcast:
        L.top = "PODCAST";
        L.artist = n.podcast.title.empty() ? n.subtitle : n.podcast.title;
        L.song = n.title;
        L.want.term = L.artist;
        L.want.hint = n.podcast.image;
        L.want.podcast = true;
        break;
    case media::Mode::Music:
        L.top = "SD CARD";
        L.artist = artist.empty() ? n.subtitle : artist;  // the folder
        L.song = song.empty() ? n.title : song;
        L.want.term = L.artist + " " + L.song;
        if (st.url.rfind("file:", 0) == 0) L.want.file = st.url.substr(5);
        break;
    default:
        L.top = artist.empty() ? "RADIO" : n.title;
        L.artist = artist.empty() ? n.title : artist;
        L.song = song;
        if (!artist.empty()) L.want.term = artist + " " + song;
        else if (song.find('-') != std::string::npos) {  // "metallica-one" (Radio Cuore): searched as "metallica one";
            L.want.term = song;                          // parse_cover's artist-in-term check still rejects strangers
            std::replace(L.want.term.begin(), L.want.term.end(), '-', ' ');
        }
        if (const media::Station s = n.station < 0 ? n.listed : media::station(n.station); !n.title.empty()) L.want.name = n.title, L.want.stream = s.url, L.want.logo = s.logo;
        break;
    }
    return L;
}

// The fade stripes and the panel follow the cover's right edge.
void place_edge(int edge)
{
    if (edge == s_edge) return;
    s_edge = edge;
    for (int i = 0; i < STRIPES; i++) lv_obj_set_x(s_stripes[i], edge - (PX - SCRIM_X) + i * STRIPE);
    lv_obj_set_x(s_panel, edge);
    lv_obj_set_width(s_panel, W - edge);
}

// A cover around PX x PX RGB565 pixels from psram(): takes them (frees them when there is no memory for the rest).
Cover *make_cover(uint16_t *px, uint32_t avg, int w = PX, int h = PX)
{
    Cover *c = new (std::nothrow) Cover;
    if (!c) {
        heap_caps_free(px);
        return nullptr;
    }
    c->px = px;
    c->color = avg;
    c->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    c->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    c->dsc.header.w = uint32_t(w);
    c->dsc.header.h = uint32_t(h);
    c->dsc.header.stride = uint32_t(w) * 2;
    c->dsc.data = reinterpret_cast<const uint8_t *>(px);
    c->dsc.data_size = uint32_t(w) * h * 2;
    return c;
}

// ------------------------------------------------------------------------------ station pictures (radio, no cover)
// Net task only. The logo is downloaded when needed and drawn into the cover square; nothing of it is kept but its URL.
std::set<std::string> s_logo_asked;  // streams looked up in radio-browser this boot
std::set<std::string> s_logo_bad;    // logo URLs that downloaded but would not decode (an icon, SVG, WebP, too big...)

struct Rgba {  // R G B A bytes, row after row: from lv_malloc (JPEG) or inside LVGL's draw buffer (PNG); both in PSRAM
    uint8_t *p = nullptr;
    lv_draw_buf_t *draw = nullptr;
    int w = 0, h = 0;
    ~Rgba()
    {
        if (draw) lv_draw_buf_destroy(draw);
        else lv_free(p);
    }
};

bool decode_jpeg_rgba(const std::string &jpg, Rgba &out)
{
    jpeg_decompress_struct ci;
    nasa::JpegError err;
    ci.err = jpeg_std_error(&err.mgr);
    err.mgr.error_exit = [](j_common_ptr c) { longjmp(reinterpret_cast<nasa::JpegError *>(c->err)->jump, 1); };
    err.mgr.output_message = [](j_common_ptr) {};
    uint8_t *volatile buf = nullptr;  // volatile: still valid after the longjmp
    if (setjmp(err.jump)) {
        jpeg_destroy_decompress(&ci);
        lv_free(buf);
        return false;
    }
    jpeg_create_decompress(&ci);
    jpeg_mem_src(&ci, reinterpret_cast<const unsigned char *>(jpg.data()), jpg.size());
    jpeg_read_header(&ci, TRUE);
    ci.out_color_space = JCS_EXT_RGBA;
    while (ci.scale_denom < 8 && uint64_t(ci.image_width / ci.scale_denom) * (ci.image_height / ci.scale_denom) > uint64_t(app::LOGO_MAX_AREA))
        ci.scale_denom *= 2;
    jpeg_start_decompress(&ci);
    const uint64_t area = uint64_t(ci.output_width) * ci.output_height;
    if (area <= uint64_t(app::LOGO_MAX_AREA)) buf = static_cast<uint8_t *>(lv_malloc(size_t(area) * 4));
    if (!buf) {
        jpeg_destroy_decompress(&ci);
        return false;
    }
    while (ci.output_scanline < ci.output_height) {
        JSAMPROW row = buf + size_t(ci.output_scanline) * ci.output_width * 4;
        jpeg_read_scanlines(&ci, &row, 1);
    }
    jpeg_finish_decompress(&ci);
    out.w = int(ci.output_width), out.h = int(ci.output_height), out.p = buf;
    jpeg_destroy_decompress(&ci);
    return true;
}

// PNG (LVGL's lodepng; the size is read from the header first, so a big one is never inflated: that takes several times
// its RGBA size in PSRAM for a moment) or JPEG (libjpeg scales those down while decoding).
bool decode_logo(const std::string &d, Rgba &out)
{
    const auto *b = reinterpret_cast<const uint8_t *>(d.data());
    if (d.size() > 24 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) {
        const auto be32 = [&](int at) { return uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3]; };
        const uint32_t w = be32(16), h = be32(20);
        if (!w || !h || w > 2048 || h > 2048 || uint64_t(w) * h > uint64_t(app::LOGO_PNG_MAX_AREA)) return false;
        // LVGL's patched LodePNG does not return pixels: *out is an lv_draw_buf_t (RGBA bytes in ->data, rows of 4 * w).
        lv_draw_buf_t *decoded = nullptr;
        unsigned pw = 0, ph = 0;
        if (lodepng_decode32(reinterpret_cast<unsigned char **>(&decoded), &pw, &ph, b, d.size()) != 0 || !decoded) {
            if (decoded) lv_draw_buf_destroy(decoded);
            return false;
        }
        out.draw = decoded, out.p = decoded->data, out.w = int(pw), out.h = int(ph);
        return true;
    }
    return d.size() > 4 && b[0] == 0xFF && b[1] == 0xD8 && decode_jpeg_rgba(d, out);
}

// The station's logo (looked up in radio-browser once per boot when the list has none, and then kept in the list) on a
// background taken from it, or, with no usable logo, a tile made from the station's name.
// The station's logo URL into w.logo: the list's, else looked up in radio-browser once per boot (and then kept in the
// list). A find goes back to job() in w: s_asked then knows the list has it.
void find_logo(Want &w)
{
    if (!w.logo.empty() || w.stream.empty() || s_logo_asked.count(w.stream)) return;
    bool answered = false;
    w.logo = media::find_station_logo(w.stream, &answered);
    if (answered) {
        if (s_logo_asked.size() > 64) s_logo_asked.clear();
        s_logo_asked.insert(w.stream);
    }
    if (!w.logo.empty()) media::set_station_logo(w.stream, w.logo);
}

// Downloads and decodes a logo (the download is freed on return, the pixels with img). A URL that answers 4xx or won't
// decode is remembered, and not fetched again this boot. A fallback that works becomes the station's logo URL.
bool fetch_logo(Want &w, Rgba &img)
{
    const std::string url = w.logo;
    // WebP, ICO and SVG aren't decoded here, nor pictures over LOGO_MAX_BYTES / LOGO_PNG_MAX_AREA. In order: the link,
    // a site rule's twin (some WebP, Wikimedia sizes), an image proxy that resizes and re-encodes whatever the link holds
    // (a 900 KB picture), and last the site's favicon (most broken logos are favicon.ico links that answer 404 or a web page).
    for (const std::string &u : {url, media::detail::webp_original_url(url), media::detail::proxy_logo_url(url),
                                 media::detail::favicon_url(url)}) {
        if (u.empty() || s_logo_bad.count(u)) continue;
        const net::Response r = net::get(u, app::LOGO_MAX_BYTES);
        if (r.ok() && r.body.size() < app::LOGO_MAX_BYTES && decode_logo(r.body, img)) {  // at the limit: cut off, half a picture
            if (u != url) {
                w.logo = u;  // job() records it, so the list's change isn't taken for an edit
                if (!w.stream.empty()) media::set_station_logo(w.stream, u);
            }
            return true;
        }
        if (r.ok() || (r.status >= 400 && r.status < 500)) {  // won't decode, or not there: not asked again this boot
            if (s_logo_bad.size() > 32) s_logo_bad.clear();
            s_logo_bad.insert(u);
        }
    }
    return false;
}

// The station's logo as a BADGE x BADGE square for the corner of a song's cover, or nullptr. The last one is kept (one
// small PSRAM square, for the whole boot) so the songs of one station don't download and decode it again.
uint16_t *station_badge(Want &w)
{
    static std::string made_from;
    static uint16_t *made;
    find_logo(w);
    if (w.logo.empty()) return nullptr;
    if (w.logo != made_from) {
        Rgba img;
        if (!fetch_logo(w, img)) return nullptr;
        if (!made) made = static_cast<uint16_t *>(psram(size_t(BADGE) * BADGE * 2));
        if (!made) return nullptr;
        logo::compose(made, BADGE, img.p, img.w, img.h, logo::pick_bg(img.p, img.w, img.h), {3, 3, BADGE - 6, BADGE - 6}, 3.f);
        made_from = w.logo;
    }
    auto *px = static_cast<uint16_t *>(psram(size_t(BADGE) * BADGE * 2));  // each cover owns its copy: drop() frees it
    if (px) memcpy(px, made, size_t(BADGE) * BADGE * 2);
    return px;
}

void set_badge(Cover *c, uint16_t *px)
{
    if (!px) return;
    c->badge = px;
    c->badge_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    c->badge_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    c->badge_dsc.header.w = c->badge_dsc.header.h = BADGE;
    c->badge_dsc.header.stride = BADGE * 2;
    c->badge_dsc.data = reinterpret_cast<const uint8_t *>(px);
    c->badge_dsc.data_size = BADGE * BADGE * 2;
}

Cover *station_cover(Want &w)
{
    find_logo(w);
    auto *px = static_cast<uint16_t *>(psram(size_t(PX) * PX * 2));
    if (!px) return nullptr;
    Rgba img;
    const bool drawn = fetch_logo(w, img);
    if (drawn) logo::compose(px, PX, img.p, img.w, img.h, logo::pick_bg(img.p, img.w, img.h), LOGO_ZONE, 3.f);
    else logo::tile(px, PX, w.name, LOGO_ZONE);
    ESP_LOGI("art", "%s: %s", w.name.c_str(), drawn ? "logo" : "tile");
    return make_cover(px, logo::average(px, PX));
}

// A card file's own cover: the picture in its ID3 tag, else cover / folder / front .jpg or .png in its folder. JPEG
// fills the CW-wide frame like a found cover; PNG (within LOGO_PNG_MAX_AREA) is fitted into the PX square.
Cover *local_cover(const std::string &path)
{
    std::string d = audio::embedded_picture(path);
    const std::string dir = path.substr(0, path.rfind('/') + 1);
    for (const char *name : {"cover.jpg", "folder.jpg", "front.jpg", "cover.png", "folder.png", "front.png"}) {
        if (!d.empty()) break;
        FILE *f = fopen((dir + name).c_str(), "rb");  // FAT names: any letter case matches
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        if (size > 0 && size_t(size) <= app::ART_LOCAL_MAX_BYTES) {
            fseek(f, 0, SEEK_SET);
            d.resize(size_t(size));
            if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear();
        }
        fclose(f);
    }
    if (d.size() > 4 && uint8_t(d[0]) == 0xFF && uint8_t(d[1]) == 0xD8) {
        uint32_t avg = 0;
        uint16_t *px = nasa::decode(d, CW, H, &avg, true);
        Cover *c = px ? make_cover(px, avg, CW, H) : nullptr;
        if (c) c->photo = true;
        return c;
    }
    Rgba img;
    if (d.empty() || !decode_logo(d, img)) return nullptr;
    d = {};
    auto *px = static_cast<uint16_t *>(psram(size_t(PX) * PX * 2));
    if (!px) return nullptr;
    logo::compose(px, PX, img.p, img.w, img.h, logo::pick_bg(img.p, img.w, img.h), {0, 0, PX, PX}, 8.f);
    return make_cover(px, logo::average(px, PX));
}

// Net task: find the cover, download it, decode it.
void job(uint32_t session, Want w)
{
    Cover *c = w.file.empty() ? nullptr : local_cover(w.file);
    const bool local = c;
    if (const std::string url = c ? std::string() : media::cover_url(w.term, w.podcast, CW, w.hint); !url.empty()) {
        const net::Response r = net::get(url, app::ART_COVER_MAX_BYTES);
        uint32_t avg = 0;
        if (uint16_t *px = r.ok() ? nasa::decode(r.body, CW, H, &avg) : nullptr) c = make_cover(px, avg, CW, H);
        if (c) c->photo = true;
    }
    if (!c && !w.name.empty()) c = station_cover(w);  // radio: no cover for this song (or no song): the station's picture
    else if (c && !w.name.empty()) set_badge(c, station_badge(w));  // radio, a song's cover: its station in the corner
    ESP_LOGI("art", "%s: %s", w.term.c_str(), c ? (local ? "card cover" : "cover") : "no cover");
    if (!bsp::lock()) return drop(c);
    if (session == s_session) {
        s_asked.logo = w.logo;  // the logo it was made with (or found): a different one in the list is an edit to show
        drop(s_in);
        s_in = c;
        c = nullptr;
        s_in_ready = true;
        s_busy = false;
        s_asked_at = lv_tick_get();
    }
    bsp::unlock();
    drop(c);  // the saver closed meanwhile
}

void request(const Want &w)
{
    s_asked = w;
    s_asked_at = lv_tick_get();
    if (w.term.empty() && w.hint.empty() && w.name.empty() && w.file.empty()) {  // nothing to look up: the placeholder
        drop(s_in);
        s_in = nullptr;
        s_in_ready = true;
        return;
    }
    s_busy = true;
    net::post([session = s_session, w] { job(session, w); });
}

void fade_step(void *, int32_t v)
{
    if (s_badge_new) lv_obj_set_style_opa(s_badge, lv_opa_t(v), 0);
    if (s_img) lv_obj_set_style_image_opa(s_img, lv_opa_t(v), 0);  // the new cover over the old one
    else if (s_old) lv_obj_set_style_image_opa(s_old, lv_opa_t(255 - v), 0);  // no new cover: the old one away
    apply(mix(s_from, s_to, float(v) / 255));
}

void fade_done(lv_anim_t *)
{
    if (s_old) lv_obj_delete(s_old);
    s_old = nullptr;
    drop(s_old_cover);
    s_old_cover = nullptr;
    s_fading = false;
}

// The arrived cover (or none) takes over from the one on screen.
void swap_in()
{
    Cover *c = s_in;
    s_in = nullptr;
    s_in_ready = false;
    s_from = s_pal;
    s_to = palette_for(c);
    s_old = s_img;
    s_old_cover = s_cur;
    s_cur = c;
    s_img = nullptr;
    if (c) {
        s_img = lv_image_create(s_scr);  // on top of the old one; the panel is beside it, not under
        lv_image_set_src(s_img, &c->dsc);
        lv_obj_set_pos(s_img, 0, 0);
        lv_obj_move_to_index(s_img, s_old ? 2 : 1);  // just above the placeholder and the old cover: the fade and the text stay over it
        lv_obj_set_style_image_opa(s_img, 0, 0);
    }
    // The badge: the new cover's (no fade when it is the same logo as before), or gone.
    const bool had = s_badge_on;
    s_badge_new = c && c->badge && !(s_old_cover && s_old_cover->badge && !memcmp(c->badge, s_old_cover->badge, size_t(BADGE) * BADGE * 2));
    s_badge_on = c && c->badge;
    lv_image_set_src(s_badge, s_badge_on ? &c->badge_dsc : nullptr);
    lv_obj_set_hidden(s_badge, !s_badge_on);
    lv_obj_set_style_opa(s_badge, s_badge_new ? 0 : LV_OPA_COVER, 0);
    if (s_words) {
        lv_image_set_src(s_words_img, c ? &c->dsc : nullptr);
        if (c) lv_image_set_scale(s_words_img, uint32_t(WORDS_ART * 256 / H));
        lv_obj_set_hidden(s_words_img, !c);
    }
    if (had != s_badge_on) show_text(s_lines);  // the text moves under the badge, or back up
    place_edge(c && c->photo ? CW : PX);  // a wider cover, or a square logo: the fade and the panel move now, under the crossfade
    if (!s_old && !s_img) return apply(s_to);  // the placeholder, again
    s_fading = true;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_scr);
    lv_anim_set_exec_cb(&a, fade_step);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_duration(&a, app::ART_FADE_MS);
    lv_anim_set_completed_cb(&a, fade_done);
    lv_anim_start(&a);
}

// The trace is drawn by the CPU into a small A8 coverage buffer and LVGL blends that as one recolored image, in the cover's
// accent color: drawing it as many small rectangles cost half a core (the screen is redrawn in 20-line strips).
void wave_tick(lv_timer_t *)
{
    if (!s_wave_on || !s_wave_buf || (s_words && !lv_obj_is_hidden(s_words))) return;  // off, or under the words
    const audio::Levels lv = audio::levels();
    const logo::Rows now = logo::wave_alpha(s_wave_buf->data, int(s_wave_buf->header.stride), TEXT_W, WAVE_H, lv.wave, app::SCOPE_POINTS, 2);
    if (const uint32_t color = lerp(s_pal.accent, WHITE, 0.45f); color != s_wave_color) {
        s_wave_color = color;
        lv_obj_set_style_image_recolor(s_wave, rgb(color), 0);
    }
    // Redrawing costs by the pixel (the panel's gradient, the fade and the cover edge are all drawn again under the
    // trace), so only the rows this frame and the last one covered are invalidated.
    lv_area_t box;
    lv_obj_get_coords(s_wave, &box);
    const lv_area_t dirty = {box.x1, box.y1 + std::min(now.first, s_wave_rows.first), box.x2, box.y1 + std::max(now.last, s_wave_rows.last)};
    s_wave_rows = now;
    lv_obj_invalidate_area(s_wave, &dirty);
}

void words_tick(lv_timer_t *)
{
    const lyrics::View v = lyrics::view();
    lv_obj_set_hidden(s_words, !v.timed);
    if (!v.timed) return;
    set_text(s_words_artist, v.artist);
    set_text(s_words_song, v.song);
    karaoke_show(s_karaoke, v);
}

lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, int w);

void words_build()
{
    s_words = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_words);
    lv_obj_set_size(s_words, W, H);
    lv_obj_set_style_bg_opa(s_words, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(s_words, LV_GRAD_DIR_VER, 0);
    lv_obj_set_scrollable(s_words, false);
    s_words_img = lv_image_create(s_words);
    lv_image_set_pivot(s_words_img, 0, 0);
    lv_obj_set_pos(s_words_img, 14, 12);
    lv_obj_set_hidden(s_words_img, true);
    s_words_artist = text(s_words, FONT_BIG, W - 100);
    s_words_song = text(s_words, FONT_UI, W - 100);
    for (auto [l, y] : {std::pair{s_words_artist, 18}, std::pair{s_words_song, 40}}) {
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN)));
        lv_obj_set_pos(l, 14 + WORDS_ART * CW / H + 12, y);
    }
    karaoke_build(s_karaoke, s_words, 10, 88, W - 20, false);
    lv_obj_set_hidden(s_words, true);
}

void tick(lv_timer_t *)
{
    const Lines L = now_lines();
    set_text(s_time, clock_text());
    if (L.playing != s_wave_on) {
        s_wave_on = L.playing;
        lv_obj_set_hidden(s_wave, !s_wave_on);
    }
    if (!L.playing) return;  // the last song stays, dim, until the next
    const std::string key = L.top + '\n' + L.artist + '\n' + L.song;
    if (key != s_key) {
        s_key = key;
        show_text(L);
    }
    const audio::Status st = audio::status();
    const float buf = buffer_fill(st);  // a stream: the bar shows the buffer instead of the position
    const bool bar = st.duration_ms || buf >= 0;
    lv_obj_set_width(s_fill, st.duration_ms ? int(int64_t(TEXT_W) * std::min(st.position_ms, st.duration_ms) / st.duration_ms)
                                            : int(TEXT_W * std::max(0.0f, buf)));
    lv_obj_set_hidden(s_track, !bar);
    lv_obj_set_hidden(s_fill, !bar);
    if (s_in_ready && !s_fading) swap_in();
    // no cover came: ask again now and then (the network may be back); a song that has its cover keeps it
    if (!s_busy && !s_in_ready && !s_cur && !s_asked.term.empty() && lv_tick_elaps(s_asked_at) > uint32_t(app::ART_RETRY_S) * 1000)
        s_asked = {};
    // a new song or station, or a logo edited in the Web Console
    if (!s_busy && !s_in_ready && (!(L.want == s_asked) || L.want.logo != s_asked.logo)) request(L.want);
}

lv_obj_t *placeholder(lv_obj_t *scr)
{
    constexpr uint32_t NOTE = 0x30304A;
    lv_obj_t *ph = lv_obj_create(scr);
    lv_obj_remove_style_all(ph);
    lv_obj_set_size(ph, PX, PX);
    lv_obj_set_style_bg_opa(ph, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ph, rgb(CHASSIS), 0);
    lv_obj_set_style_bg_grad_color(ph, rgb(LCD), 0);
    lv_obj_set_style_bg_grad_dir(ph, LV_GRAD_DIR_VER, 0);
    const auto shape = [&](int x, int y, int w, int h, int radius) {  // a beamed pair of notes, from rectangles
        lv_obj_t *o = lv_obj_create(ph);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, x, y);
        lv_obj_set_size(o, w, h);
        lv_obj_set_style_radius(o, radius, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, rgb(NOTE), 0);
    };
    shape(96, 190, 44, 34, LV_RADIUS_CIRCLE);
    shape(188, 168, 44, 34, LV_RADIUS_CIRCLE);
    shape(130, 82, 8, 124, 0);
    shape(222, 60, 8, 124, 0);
    shape(130, 66, 100, 26, 0);
    return ph;
}

lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, int w = TEXT_W)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_width(l, w);
    lv_label_set_text(l, "");
    return l;
}

lv_obj_t *bar(lv_obj_t *parent, int w)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, 3);
    lv_obj_set_pos(o, TEXT_X, H - 30);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

void closed(lv_event_t *)
{
    s_session++;  // a job still out frees its own cover
    lv_timer_delete(s_timer);
    lv_timer_delete(s_wave_timer);
    if (s_words_timer) lv_timer_delete(s_words_timer);
    s_words_timer = nullptr;
    s_words = nullptr;
    lv_anim_delete(s_scr, fade_step);
    for (Cover **c : {&s_cur, &s_old_cover, &s_in}) drop(*c), *c = nullptr;
    s_scr = s_img = s_old = s_wave = s_badge = nullptr;
    lv_draw_buf_destroy(s_wave_buf);
    s_wave_buf = nullptr;
}

}  // namespace cover

uint16_t *station_logo_px(const std::string &name, const std::string &stream, const std::string &logo)
{
    static_assert(SAVER_LOGO == cover::BADGE);
    cover::Want w;
    w.name = name, w.stream = stream, w.logo = logo;
    return cover::station_badge(w);
}
}  // namespace

LyricsColors cover_colors(const LyricsColors &none)
{
    static cover::Want asked;
    static uint32_t color, checked;  // color 0: none, or not here yet
    if (!checked || lv_tick_elaps(checked) > 1000) {
        checked = lv_tick_get() | 1;
        cover::Want w = cover::now_lines().want;
        if (w.term.empty() && w.file.empty()) w = {};
        if (!(w == asked)) {
            asked = w;
            color = 0;
            if (!w.term.empty() || !w.file.empty()) net::post([w] {
                uint32_t avg = 0;
                if (cover::Cover *c = w.file.empty() ? nullptr : cover::local_cover(w.file)) avg = c->color, cover::drop(c);
                else if (const std::string url = media::cover_url(w.term, w.podcast, 100, w.hint); !url.empty())
                    if (const net::Response r = net::get(url, app::ART_COVER_MAX_BYTES); r.ok()) heap_caps_free(nasa::decode(r.body, 64, 64, &avg, true));
                if (!avg || !bsp::lock()) return;
                if (w == asked) color = avg;
                bsp::unlock();
            });
        }
    }
    if (!color) return none;
    cover::Cover c;
    c.color = color;
    const cover::Palette p = cover::palette_for(&c);
    return {p.top, p.artist, lerp(p.top, p.accent, 0.45f), p.accent, p.song};
}

lv_obj_t *art_saver_open(bool lyrics)
{
    using namespace cover;
    s_session++;
    s_cur = s_old_cover = s_in = nullptr;
    s_in_ready = s_busy = s_fading = false;
    s_asked = {};
    s_key.clear();
    s_img = s_old = nullptr;
    s_scr = lv_obj_create(nullptr);
    lv_obj_remove_style_all(s_scr);
    lv_obj_set_style_bg_color(s_scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(s_scr, false);
    placeholder(s_scr);

    for (int i = 0; i < STRIPES; i++) {  // the cover's right edge dissolving into the panel (smoothstep, to nearly opaque)
        const float t = (i + 0.5f) / STRIPES;
        lv_obj_t *o = s_stripes[i] = lv_obj_create(s_scr);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, SCRIM_X + i * STRIPE, 0);
        lv_obj_set_size(o, STRIPE, H);
        lv_obj_set_style_bg_opa(o, lv_opa_t(245 * t * t * (3 - 2 * t)), 0);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    }
    s_panel = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_panel);
    lv_obj_set_pos(s_panel, PX, 0);
    lv_obj_set_size(s_panel, PANEL_W, H);
    lv_obj_set_style_bg_opa(s_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(s_panel, LV_GRAD_DIR_VER, 0);
    s_wave_buf = lv_draw_buf_create(TEXT_W, WAVE_H, LV_COLOR_FORMAT_A8, 0);
    s_wave = lv_image_create(s_scr);  // no background: the trace is blended straight over the panel
    if (s_wave_buf) {
        lv_image_set_src(s_wave, s_wave_buf);
        lv_draw_buf_clear(s_wave_buf, nullptr);
    }
    lv_obj_set_pos(s_wave, TEXT_X, WAVE_Y);
    lv_obj_set_style_image_recolor_opa(s_wave, LV_OPA_COVER, 0);
    lv_obj_set_clickable(s_wave, false);  // a tap wakes
    lv_obj_set_hidden(s_wave, true);
    s_src = lv_label_create(s_scr);
    lv_obj_set_style_text_font(s_src, FONT_SMALL, 0);
    lv_obj_set_width(s_src, TEXT_W);
    lv_obj_set_height(s_src, lv_font_get_line_height(FONT_SMALL));  // one line: a second one ran under the badge
    lv_label_set_long_mode(s_src, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(s_src, LV_TEXT_ALIGN_RIGHT, 0);  // over the panel, clear of the cover; the badge lines up under it
    lv_obj_set_pos(s_src, TEXT_X, 12);
    s_badge = lv_image_create(s_scr);  // a thin frame in the cover's accent, rounded like the LCD panels
    lv_obj_set_pos(s_badge, BADGE_X - 1, BADGE_Y - 1);
    lv_obj_set_size(s_badge, BADGE + 2, BADGE + 2);  // the logo centered, the 1 px frame around it
    lv_obj_set_style_border_width(s_badge, 1, 0);
    lv_obj_set_style_radius(s_badge, 4, 0);
    lv_obj_set_style_clip_corner(s_badge, true, 0);
    lv_obj_set_clickable(s_badge, false);  // a tap wakes
    lv_obj_set_hidden(s_badge, true);
    s_badge_on = s_badge_new = false;
    s_lines = {};
    // A caption bar: black stripes fading in from the left (like the cover's own fade), then even to the right edge, so the
    // panel darkens behind the text too and there is no seam where it starts.
    s_band = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_band);
    lv_obj_set_clickable(s_band, false);
    lv_obj_set_width(s_band, W - BAND_X);
    constexpr int FADE = 6, FADE_W = 6, BAND_OPA = 130;
    for (int i = 0; i <= FADE; i++) {
        lv_obj_t *o = lv_obj_create(s_band);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, i * FADE_W, 0);
        lv_obj_set_size(o, i < FADE ? FADE_W : W - BAND_X - FADE * FADE_W, lv_pct(100));
        lv_obj_set_style_bg_color(o, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(o, lv_opa_t(BAND_OPA * (i + 1) / (FADE + 1)), 0);
    }
    s_artist_sh = text(s_scr, FONT_BIG, LINE_W);
    s_song_sh = text(s_scr, FONT_UI, LINE_W);
    for (lv_obj_t *l : {s_artist_sh, s_song_sh}) {
        lv_obj_set_style_text_color(l, lv_color_black(), 0);
        lv_obj_set_style_text_opa(l, SHADOW_OPA, 0);
    }
    s_artist = text(s_scr, FONT_BIG, LINE_W);
    s_rule = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_rule);
    lv_obj_set_size(s_rule, 28, 3);
    lv_obj_set_style_bg_opa(s_rule, LV_OPA_COVER, 0);
    s_song = text(s_scr, FONT_UI, LINE_W);
    s_track = bar(s_scr, TEXT_W);
    s_fill = bar(s_scr, 0);
    s_time = lv_label_create(s_scr);
    lv_obj_set_style_text_font(s_time, FONT_SMALL, 0);
    lv_obj_align(s_time, LV_ALIGN_TOP_RIGHT, -(W - TEXT_X - TEXT_W), H - 20);  // under the bar's right end
    lv_label_set_text(s_time, "");
    s_words = nullptr;
    if (lyrics) words_build();
    apply(palette_for(nullptr));
    lv_obj_set_hidden(s_track, true);
    lv_obj_set_hidden(s_fill, true);
    s_wave_on = false;
    s_wave_rows = {WAVE_H / 2, WAVE_H / 2};
    s_wave_color = 0xFFFFFFFF;
    s_timer = lv_timer_create(tick, 1000, nullptr);
    s_wave_timer = lv_timer_create(wave_tick, WAVE_FRAME_MS, nullptr);
    s_words_timer = lyrics ? lv_timer_create(words_tick, 100, nullptr) : nullptr;
    s_edge = PX;
    lv_obj_add_event_cb(s_scr, closed, LV_EVENT_DELETE, nullptr);
    tick(nullptr);  // the first song straight away, its cover when it arrives
    return s_scr;
}

lv_obj_t *nasa_saver_open()
{
    lv_obj_t *scr = open_screen();
    if (!scr) return nullptr;
    s_kind = settings::ComputerSaver::Random;  // none of the PC ones
    s_nasa = true;
    s_frame = lv_timer_create([](lv_timer_t *) { nasa::frame(); }, app::NASA_FADE_FRAME_MS, nullptr);
    nasa::start();
    if (!nasa::s_from) {  // no PSRAM for the crossfade
        lv_obj_delete(scr);  // cleanup() takes the timers and buffers
        return nullptr;
    }
    return scr;
}

}  // namespace ui
