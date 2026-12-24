// Retro widgets: bevels, buttons, pills, sliders, lists, 7-segment readouts, pixel sprites, spectrum and the
// title bar with its Wi-Fi / power mini icons. Ported from web/mockup.html + web/retro.css.
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "audio.h"
#include "esp_heap_caps.h"
#include "miniz.h"
#include "board_config.h"
#include "bsp.h"
#include "settings.h"
#include "storage.h"
#include "ui.h"
#include "ui_internal.h"
#include "wifi.h"

extern "C" {
LV_FONT_DECLARE(font_latin_10)  // fonts/font_latin_*.c, made by tools/gen_fonts.sh
LV_FONT_DECLARE(font_latin_12)
LV_FONT_DECLARE(font_latin_16)
LV_FONT_DECLARE(font_latin_24)
LV_FONT_DECLARE(font_unscii_latin_8)
LV_FONT_DECLARE(font_unscii_latin_16)
LV_FONT_DECLARE(font_icons_14)
LV_FONT_DECLARE(font_pixel_10)
LV_FONT_DECLARE(font_pixel_12)
}

namespace ui {
namespace {

lv_style_t s_btn, s_btn_on, s_focus, s_edit, s_disabled;
bool s_styles_ready;

void init_styles()
{
    if (s_styles_ready) return;
    s_styles_ready = true;
    lv_style_init(&s_btn);
    lv_style_set_bg_opa(&s_btn, LV_OPA_COVER);
    lv_style_set_bg_color(&s_btn, rgb(BTN_TOP));
    lv_style_set_bg_grad_color(&s_btn, rgb(BTN_BOT));
    lv_style_set_bg_grad_dir(&s_btn, LV_GRAD_DIR_VER);
    lv_style_set_text_color(&s_btn, rgb(LABEL));
    lv_style_init(&s_btn_on);
    lv_style_set_bg_color(&s_btn_on, rgb(CHASSIS_DK));
    lv_style_set_bg_grad_color(&s_btn_on, rgb(BTN_ON_BOT));
    lv_style_set_text_color(&s_btn_on, rgb(GREEN));
    lv_style_init(&s_focus);  // encoder focus: dotted green outline in the mockup
    lv_style_set_outline_width(&s_focus, 1);
    lv_style_set_outline_color(&s_focus, rgb(GREEN));
    lv_style_set_outline_pad(&s_focus, -2);
    lv_style_init(&s_edit);   // encoder editing a value: amber
    lv_style_set_outline_width(&s_edit, 1);
    lv_style_set_outline_color(&s_edit, rgb(AMBER));
    lv_style_set_outline_pad(&s_edit, -2);
    lv_style_init(&s_disabled);
    lv_style_set_opa(&s_disabled, LV_OPA_40);
}

void add_state_styles(lv_obj_t *obj, lv_part_t part = LV_PART_MAIN)
{
    lv_obj_add_style(obj, &s_focus, lv_style_selector_t(part) | LV_STATE_FOCUS_KEY);
    lv_obj_add_style(obj, &s_edit, lv_style_selector_t(part) | LV_STATE_EDITED);
    lv_obj_add_style(obj, &s_disabled, LV_STATE_DISABLED);
}

// ---------------------------------------------------------------------------------------- mini icons
struct IconCache {
    int wifi = -1;     // -2 connecting, -1 off / setup AP, 1..4 bars
    bool battery = false, charging = false;
    int percent = -1;
    int sd = 0;        // 0 no card, 1 a card not used for data, 2 data on the card
    bool sleep = false;  // the sleep timer is armed
    bool operator==(const IconCache &) const = default;
};
IconCache s_icons;
std::vector<lv_obj_t *> s_icon_objs;
lv_timer_t *s_icon_timer;

void refresh_icons(lv_timer_t *)
{
    const IconCache was = s_icons;
    const wifi::Status w = wifi::status();
    s_icons.wifi = w.state == wifi::State::Connected ? (w.rssi > -60 ? 4 : w.rssi > -70 ? 3 : w.rssi > -80 ? 2 : 1)
                   : w.state == wifi::State::Connecting ? -2 : -1;
    if (board::BATTERY_FITTED) {  // else always 5 V: no ADC reads (8 a call) just to show the plug
        const bsp::PowerStatus p = bsp::power_status();
        s_icons.battery = p.source == bsp::PowerSource::Battery;
        s_icons.charging = p.is_charging;
        s_icons.percent = p.battery_percent;
    }
    s_icons.sd = storage::on_sd() ? 2 : bsp::sd_mounted() ? 1 : 0;
    s_icons.sleep = sleep_left() >= 0;
    for (lv_obj_t *o : s_icon_objs)  // the moon's box only takes room while the timer runs
        if (lv_obj_get_user_data(o)) lv_obj_set_hidden(lv_obj_get_parent(o), !s_icons.sleep);
    // Redraw only on a change, or while the Wi-Fi bars animate (connecting).
    if (s_icons == was && s_icons.wifi != -2) return;
    for (lv_obj_t *o : s_icon_objs) lv_obj_invalidate(o);
}

void track_icon(lv_obj_t *o)
{
    s_icon_objs.push_back(o);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        auto *obj = lv_event_get_current_target_obj(e);
        s_icon_objs.erase(std::remove(s_icon_objs.begin(), s_icon_objs.end(), obj), s_icon_objs.end());
    }, LV_EVENT_DELETE, nullptr);
    if (!s_icon_timer) {
        s_icon_timer = lv_timer_create(refresh_icons, 300, nullptr);
        refresh_icons(nullptr);
    }
    lv_obj_invalidate(o);  // a new icon draws the current state
}

void draw_wifi(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x0 = a.x1 + 4, y0 = a.y1 + 2;
    const int st = s_icons.wifi;
    const uint32_t body = st == -1 ? BEV_HI : LABEL;
    fill(L, x0, y0, 1, 2, body);  // antenna
    fill(L, x0 + 4, y0, 1, 2, body);
    fill(L, x0 + 1, y0 + 2, 3, 1, body);
    fill(L, x0 + 2, y0 + 3, 1, 9, body);
    const int heights[4] = {3, 5, 8, 11};
    const int phase = int(lv_tick_get() / 300 % 5);  // connecting: bars light up in turn
    for (int i = 0; i < 4; i++) {
        const bool lit = st == -2 ? i < phase : i < st;
        fill(L, x0 + 6 + i * 3, y0 + 12 - heights[i], 2, heights[i], lit ? GREEN : UNLIT);
    }
    if (st == -1)
        for (int k = 0; k < 9; k++) {  // red cross over the bars
            fill(L, x0 + 7 + k, y0 + 3 + k, 1, 1, RED);
            fill(L, x0 + 15 - k, y0 + 3 + k, 1, 1, RED);
        }
}

void draw_power(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x0 = a.x1 + 3, y0 = a.y1 + 2;
    if (!s_icons.battery) {  // plug: external 5 V, no cell
        fill(L, x0 + 1, y0, 1, 3, LABEL);
        fill(L, x0 + 5, y0, 1, 3, LABEL);
        fill(L, x0, y0 + 3, 7, 4, LABEL);
        fill(L, x0 + 3, y0 + 7, 1, 5, LABEL);
        return;
    }
    const int pct = std::max(0, s_icons.percent);
    const uint32_t col = pct < 20 ? RED : pct < 40 ? AMBER : GREEN;
    const int y = y0 + 1;
    fill(L, x0, y, 18, 1, LABEL);
    fill(L, x0, y + 9, 18, 1, LABEL);
    fill(L, x0, y, 1, 10, LABEL);
    fill(L, x0 + 17, y, 1, 10, LABEL);
    fill(L, x0 + 18, y + 3, 2, 4, LABEL);
    for (int i = 0; i < 4; i++) fill(L, x0 + 2 + i * 4, y + 2, 3, 6, pct > i * 25 ? col : UNLIT);
}

// SD card: a notched card with three contacts. Green: the data is on it; amber: in, not used; dim: no card.
void draw_sd(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x0 = a.x1 + 2, y0 = a.y1 + 2;
    const uint32_t body = s_icons.sd ? LABEL : BEV_HI, pins = s_icons.sd == 2 ? GREEN : s_icons.sd ? AMBER : UNLIT;
    fill(L, x0 + 3, y0, 6, 1, body);      // top, after the cut corner
    fill(L, x0 + 2, y0 + 1, 1, 1, body);  // the cut
    fill(L, x0 + 1, y0 + 2, 1, 1, body);
    fill(L, x0, y0 + 3, 1, 9, body);      // left
    fill(L, x0 + 9, y0, 1, 12, body);     // right
    fill(L, x0, y0 + 11, 10, 1, body);    // bottom
    for (int i = 0; i < 3; i++) fill(L, x0 + 3 + i * 2, y0 + 2, 1, 3, pins);
}

// 12x12 pixel-art icons for the title bar's page buttons, drawn in the button's text color.
using NavIcon = char[12][13];
constexpr NavIcon ICON_EQ = {".#...#...#..", ".#..###..#..", ".#..###..#..", ".#...#...#..", ".#...#..###.", ".#...#..###.",
                             ".#...#...#..", "###..#...#..", "###..#...#..", ".#...#...#..", ".#...#...#..", ".#...#...#.."};
constexpr NavIcon ICON_POD = {"....####....", "...######...", "...#....#...", "...######...", "...#....#...", "...######...",
                              ".#..####..#.", ".#........#.", "..##....##..", "....####....", ".....##.....", "...######..."};  // studio mic
constexpr NavIcon ICON_SUN = {".....##.....", ".#...##...#.", "..#......#..", "....####....", "...######...", "##.######.##",
                              "##.######.##", "...######...", "....####....", "..#......#..", ".#...##...#.", ".....##....."};
constexpr NavIcon ICON_NEWS = {"############", "#..........#", "#.####.###.#", "#.####.....#", "#.####.###.#", "#.####.....#",
                               "#......###.#", "#.########.#", "#..........#", "#.########.#", "#..........#", "############"};
constexpr NavIcon ICON_CLOCK = {"...######...", ".##......##.", ".#...##...#.", "#....##....#", "#....##....#", "#....####..#",
                                "#....####..#", "#..........#", "#..........#", ".#........#.", ".##......##.", "...######..."};
constexpr NavIcon ICON_GEAR = {".....##.....", "..#..##..#..", ".##########.", "..###..###..", ".###....###.", "####....####",
                               "####....####", ".###....###.", "..###..###..", ".##########.", "..#..##..#..", ".....##....."};

void draw_nav_icon(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    const auto &icon = *static_cast<const NavIcon *>(lv_event_get_user_data(e));
    const uint32_t col = lv_obj_has_state(lv_obj_get_parent(o), LV_STATE_CHECKED) || lv_obj_has_state(lv_obj_get_parent(o), LV_STATE_PRESSED) ? GREEN : LABEL;
    const lv_area_t a = coords(e);
    for (int y = 0; y < 12; y++)
        for (int x = 0; x < 12; x++)
            if (icon[y][x] == '#') fill(lv_event_get_layer(e), a.x1 + x, a.y1 + y, 1, 1, col);
}

// Crescent moon (amber): the sleep timer is armed, whatever page is up.
void draw_sleep(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    static constexpr int8_t ROWS[12][2] = {{3, 4}, {2, 3}, {1, 3}, {1, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {1, 2}, {1, 3}, {2, 3}, {3, 4}};
    for (int y = 0; y < 12; y++) fill(L, a.x1 + 2 + ROWS[y][0], a.y1 + 2 + y, ROWS[y][1], 1, AMBER);
}

lv_obj_t *mini(lv_obj_t *parent, int glyph_w, lv_event_cb_t draw)
{
    lv_obj_t *box = canvas_obj(parent, LV_SIZE_CONTENT, 16);  // the tray's background and bevel show through
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_right(box, 1, 0);
    lv_obj_t *g = canvas_obj(box, glyph_w, 16);
    lv_obj_add_event_cb(g, draw, LV_EVENT_DRAW_MAIN, nullptr);
    if (draw == draw_sleep) lv_obj_set_user_data(g, g), lv_obj_set_hidden(box, !s_icons.sleep);
    track_icon(g);
    return box;
}

// ------------------------------------------------------------------------------------------ visualizer
// Spectrum bars, continuous spectrum, oscilloscope, LED VU meters, needle VU meters or nothing; tapping cycles them in
// that order (settings.visualizer keeps the enum value, so modes saved before a newer one was added stay the same).
enum Vis { VIS_SPECTRUM, VIS_SCOPE, VIS_VU, VIS_OFF, VIS_SOLID, VIS_NEEDLE, VIS_COUNT };
constexpr Vis VIS_ORDER[] = {VIS_SPECTRUM, VIS_SOLID, VIS_SCOPE, VIS_VU, VIS_NEEDLE, VIS_OFF};
constexpr int BARS = app::SPECTRUM_BANDS;
float s_lvl[BARS], s_peak[BARS], s_pv[BARS];
float s_vu[2], s_vu_peak[2], s_vu_pv[2];
float s_needle[2], s_needle_v[2];  // needle position on the scale (0..1) and its speed
int8_t s_wave[app::SCOPE_POINTS];
int s_vis;
std::vector<lv_obj_t *> s_spectra;  // the Player's, and the VU screensaver's while it runs

// Fast rise, slow fall, and a peak marker that hangs and then drops: the same for bars and VU meters.
bool settle(float target, float &lvl, float &peak, float &pv)
{
    lvl = std::max(target, lvl * 0.86f);
    if (lvl < 0.01f) lvl = 0;
    if (lvl >= peak) {
        peak = lvl;
        pv = 0;
    } else {
        pv += 0.0025f;
        peak = std::max(0.0f, peak - pv);
    }
    return lvl > 0 || peak > 0;
}

// A real VU face is linear in voltage: +3 VU at full scale, so -20 sits crowded at the left end.
float needle_pos(float vu_db) { return std::pow(10.f, (vu_db - 3) / 20); }

float needle_target(uint8_t level)  // analyze()'s 0..255 over -60..0 dBFS
{
    return level ? std::min(1.1f, needle_pos(level * 60.f / 255 - 60 - app::NEEDLE_VU_ZERO_DB)) : 0;
}

// VU ballistics: a damped spring, ~300 ms to the reading with a few % overshoot; the pins stop it dead.
bool swing(float target, float &x, float &v)
{
    v += 0.15f * (target - x) - 0.5f * v;
    x += v;
    if (x < 0 || x > 1.06f) x = std::clamp(x, 0.f, 1.06f), v = 0;
    if (x < 0.002f && std::abs(v) < 0.0005f) x = v = 0;
    return x > 0 || v != 0;
}

constexpr uint32_t VIS_TICK_MS = 33;
void invalidate_needles(const float from[2]);  // settle() and swing() advance one tick per step

void spectrum_tick(lv_timer_t *)
{
    // Steps by the time gone, not one per call: a big redraw (the VU screensaver) runs this timer late, and one step
    // per call slowed the needles and falling bars down with the frame rate.
    static uint32_t last, owed;
    const uint32_t now = lv_tick_get();
    owed = std::min<uint32_t>(owed + now - last, 6 * VIS_TICK_MS);  // after a pause or a blank screen: no leap
    last = now;
    if (s_spectra.empty() || screen_blank()) return;
    const audio::Status st = audio::status();
    if (st.state == audio::State::Paused) return;  // freeze, like the classic players
    const int steps = int(owed / VIS_TICK_MS);
    if (!steps) return;
    owed %= VIS_TICK_MS;
    const audio::Levels lv = audio::levels();
    const bool live = st.state == audio::State::Playing;
    bool moving = false, wave = false, vu = false, needle = false;
    const float drawn[2] = {s_needle[0], s_needle[1]};
    for (int s = 0; s < steps; s++) {
        for (int i = 0; i < BARS; i++) moving |= settle(live ? lv.bands[i] / 255.0f : 0, s_lvl[i], s_peak[i], s_pv[i]);
        vu |= settle(live ? lv.vu_left / 255.0f : 0, s_vu[0], s_vu_peak[0], s_vu_pv[0]);
        vu |= settle(live ? lv.vu_right / 255.0f : 0, s_vu[1], s_vu_peak[1], s_vu_pv[1]);
        for (int ch = 0; ch < 2; ch++) needle |= swing(live ? needle_target(ch ? lv.vu_right : lv.vu_left) : 0, s_needle[ch], s_needle_v[ch]);
    }
    for (int i = 0; i < app::SCOPE_POINTS; i++) wave |= (s_wave[i] = live ? lv.wave[i] : 0) != 0;
    if (s_vis == VIS_SCOPE) moving = wave;
    if (s_vis == VIS_VU) moving = vu;
    if (s_vis == VIS_NEEDLE) moving = needle;
    if (s_vis == VIS_OFF) moving = false;
    static bool was_moving = true;
    if (s_vis == VIS_NEEDLE) invalidate_needles(drawn);  // a full redraw of both faces held the needles back
    else if (moving || was_moving)
        for (lv_obj_t *o : s_spectra) lv_obj_invalidate(o);  // a no-op off the active screen
    was_moving = moving;
}

uint32_t spectrum_color(float frac)  // 0 = bottom, 1 = top
{
    return frac < 0.5f ? lerp(SPEC_LO, SPEC_MID, frac * 2) : lerp(SPEC_MID, SPEC_HI, (frac - 0.5f) * 2);
}

void grad_rect(lv_layer_t *L, int x, int y, int w, int h, uint32_t top, uint32_t bottom)
{
    if (h <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = rgb(top);
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = {rgb(top), LV_OPA_COVER, 0};
    d.bg_grad.stops[1] = {rgb(bottom), LV_OPA_COVER, 255};
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(L, &d, &a);
}

// A bar `h` px tall standing on `bottom`, colored by a gradient fixed to the full height H (green bottom, yellow
// middle, red top), so its colors depend on how tall it is. Two segments: LVGL gradients have two stops here.
void meter_bar(lv_layer_t *L, int x, int bottom, int w, int h, int H)
{
    const int mid_h = std::min(h, H / 2);
    grad_rect(L, x, bottom - mid_h, w, mid_h, spectrum_color(float(mid_h) / H), SPEC_LO);
    if (h > mid_h) grad_rect(L, x, bottom - h, w, h - mid_h, spectrum_color(float(h) / H), SPEC_MID);
}

// Thin bars in flat color steps, green to red. The steps are drawn once across the whole box and what isn't lit is
// blanked over them: ~70 fills a frame instead of one per step and bar.
void draw_bars(lv_layer_t *L, const lv_area_t &a, int W, int H)
{
    constexpr int STEPS = 16;
    const int pitch = (W + 2) / BARS, x0 = a.x1 + (W - (BARS * pitch - 2)) / 2;
    for (int s = 0; s < STEPS; s++) {
        const int top = H - (s + 1) * H / STEPS, bottom = H - s * H / STEPS;
        fill(L, x0, a.y1 + top, BARS * pitch - 2, bottom - top, spectrum_color(float(s) / (STEPS - 1)));
    }
    for (int i = 0; i < BARS; i++) {
        const int x = x0 + i * pitch;
        fill(L, x, a.y1, pitch - 2, H - int(s_lvl[i] * (H - 2)), LCD);
        if (i) fill(L, x - 2, a.y1, 2, H, LCD);
        if (s_peak[i] > 0) fill(L, x, a.y1 + H - 2 - int(s_peak[i] * (H - 2)), pitch - 2, 2, LABEL);
    }
}

// The classic continuous analyzer: 2 px columns with no gaps, the bands smoothed across them, under the same fixed
// gradient as the bars, with a peak dot on every column. Cheap to draw: one gradient for the whole box, then plain
// fills blank each column above its level.
void draw_solid(lv_layer_t *L, const lv_area_t &a, int W, int H)
{
    constexpr int COL = 2;
    meter_bar(L, a.x1, a.y1 + H, W, H, H);
    const auto at = [](const float *v, float p) {  // smoothstep between the two nearest band centers
        const int i = std::clamp(int(std::floor(p)), 0, BARS - 1), j = std::min(i + 1, BARS - 1);
        float f = std::clamp(p - float(i), 0.f, 1.f);
        f = f * f * (3 - 2 * f);
        return v[i] + (v[j] - v[i]) * f;
    };
    const auto pos = [W](int x) { return (x + COL / 2.f) * BARS / W - 0.5f; };
    for (int x = 0; x < W; x += COL) fill(L, a.x1 + x, a.y1, std::min(COL, W - x), H - int(at(s_lvl, pos(x)) * (H - 2)), LCD);
    for (int y = H - 3; y > 0; y -= 3) fill(L, a.x1, a.y1 + y, W, 1, LCD);  // fine LED rows over the lit part
    for (int x = 0; x < W; x += COL)  // peaks last, so no row line hides them
        if (const int pk = int(at(s_peak, pos(x)) * (H - 2)); pk > 0) fill(L, a.x1 + x, a.y1 + H - 2 - pk, std::min(COL, W - x), 1, LABEL);
}

// Phosphor trace, sample-and-hold style: a 2 px step per point with vertical joins.
void draw_scope(lv_layer_t *L, const lv_area_t &a, int W, int H)
{
    const int mid = a.y1 + H / 2, amp = H / 2 - 2;
    fill(L, a.x1, mid, W, 1, 0x143A1E);
    int prev = mid;
    for (int k = 0; k < app::SCOPE_POINTS; k++) {
        const int x0 = a.x1 + k * W / app::SCOPE_POINTS, x1 = a.x1 + (k + 1) * W / app::SCOPE_POINTS;
        const int y = mid - s_wave[k] * amp / 128;
        if (k) fill(L, x0, std::min(prev, y), 2, std::abs(prev - y) + 2, GREEN);
        fill(L, x0, y, x1 - x0, 2, GREEN);
        prev = y;
    }
}

// Two LED meters, L over R: 24 segments from green to red, unlit ones faint, the peak segment held.
void draw_vu(lv_layer_t *L, const lv_area_t &a, int W, int H)
{
    constexpr int SEGS = 24, LABEL_W = 12;
    const int pitch = (W - LABEL_W) / SEGS, bar_h = H / 4;
    for (int ch = 0; ch < 2; ch++) {
        const int y = a.y1 + H / 8 + ch * H / 2;
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.color = rgb(LABEL);
        d.font = FONT_SMALL;
        d.text = ch ? "R" : "L";
        const lv_area_t t = {a.x1, y + (bar_h - 10) / 2, a.x1 + LABEL_W - 1, y + bar_h};
        lv_draw_label(L, &d, &t);
        const int lit = int(s_vu[ch] * SEGS + 0.5f), peak = int(s_vu_peak[ch] * SEGS + 0.5f) - 1;
        for (int i = 0; i < SEGS; i++) {
            const uint32_t c = spectrum_color(float(i) / (SEGS - 1));
            fill(L, a.x1 + LABEL_W + i * pitch, y, pitch - 2, bar_h, i < lit || i == peak ? c : lerp(LCD, c, 0.12f));
        }
    }
}

// Two analog VU meters side by side, L and R (a mono stream reads the same on both): backlit cream faces in a black
// bezel, the scale linear in voltage like the real ones, a red zone above 0 VU and the needle on a pivot housing.
// Drawn for the Player's 182 x 84 box and scaled by k to any other (the VU screensaver), centered in a taller one.
// The layout, shared with spectrum_tick, which redraws only around the needles.
struct NeedleGeom {
    static constexpr float SWEEP = 0.8f;  // radians either side of straight up
    lv_area_t a;
    float k;
    int gap, r, mw;  // r: scale radius around the pivot; mw: one meter's width
    int K(float v) const { return std::max(1, int(std::lround(v * k))); }
    NeedleGeom(const lv_area_t &box)
        : a(box), k(std::min(lv_area_get_height(&box) / 84.f, lv_area_get_width(&box) / 182.f)), gap(K(4)), r(K(42)),
          mw((lv_area_get_width(&box) - gap) / 2) {}
    int x(int ch) const { return a.x1 + ch * (mw + gap); }
    lv_point_t pivot(int ch) const
    {
        const int H = lv_area_get_height(&a);
        return {x(ch) + mw / 2, a.y1 + H - K(6) - std::max(0, H - K(84)) / 2};
    }
    lv_point_t at(int ch, float pos, float radius) const  // scale position -> point at that radius
    {
        const lv_point_t c = pivot(ch);
        const float t = (pos * 2 - 1) * SWEEP;
        return {int32_t(std::lround(c.x + radius * std::sin(t))), int32_t(std::lround(c.y - radius * std::cos(t)))};
    }
    lv_area_t needle(int ch, float pos) const  // what the needle at pos covers, with room for its antialiasing
    {
        const lv_point_t p = at(ch, pos, K(4)), q = at(ch, pos, r + K(7));
        const int m = K(1) + 2;
        return {std::min(p.x, q.x) - m, std::min(p.y, q.y) - m, std::max(p.x, q.x) + m, std::max(p.y, q.y) + m};
    }
};

// Only where each needle was and is now: the rest of the faces stays on screen.
void invalidate_needles(const float from[2])
{
    for (lv_obj_t *o : s_spectra) {
        lv_area_t box;
        lv_obj_get_coords(o, &box);
        const NeedleGeom g(box);
        for (int ch = 0; ch < 2; ch++) {
            if (from[ch] == s_needle[ch]) continue;
            for (const float pos : {from[ch], s_needle[ch]}) {
                const lv_area_t r = g.needle(ch, pos);
                lv_obj_invalidate_area(o, &r);  // absolute coordinates, clipped to the object
            }
        }
    }
}

void draw_needles(lv_layer_t *L, const lv_area_t &a, int W, int H)
{
    constexpr uint32_t FACE_TOP = 0xEADFB8, FACE_BOT = 0xC6B27C, INK = 0x1C1A16, RED = 0xC0281C, HOUSING = 0x24242C;
    constexpr float SWEEP = NeedleGeom::SWEEP;
    const NeedleGeom g(a);
    const auto K = [&g](float v) { return g.K(v); };
    const int R = g.r, mw = g.mw;
    // Big (the screensaver): every dB step numbered, the % modulation scale under the arc (linear in voltage like the
    // needle: 100 % = 0 VU), - and + at the ends, VU in the middle and a wide housing over the pivot, like a deck's
    // meter. The Player's 89 x 84 faces keep the sparse scale: more would not read.
    const bool big = g.k >= 2;
    const lv_font_t *font = big ? FONT_BIG : FONT_SMALL;
    const int lh = lv_font_get_line_height(font);
    const lv_font_t *scale_font = big ? FONT_UI : FONT_SMALL, *pct_font = FONT_SMALL;  // plain: 16 px numbers crowded
    constexpr struct { int db; const char *text, *big; } MARKS[] = {{-20, "20", "20"}, {-10, nullptr, "10"},
        {-7, "7", "7"}, {-5, nullptr, "5"}, {-3, "3", "3"}, {-2, nullptr, "2"}, {-1, nullptr, "1"}, {0, "0", "0"},
        {1, nullptr, "1"}, {2, nullptr, "2"}, {3, "3", "3"}};
    constexpr struct { int pct; const char *text; } PERCENT[] = {{0, "0"}, {30, "30"}, {50, "50"}, {70, "70"}, {100, "100"}};
    const auto text = [L](int x1, int y1, int x2, int y2, const char *t, uint32_t c, lv_text_align_t align,
                          const lv_font_t *f) {
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.color = rgb(c);
        d.font = f;
        d.text = t;
        d.align = align;
        const lv_area_t r = {x1, y1, x2, y2};
        lv_draw_label(L, &d, &r);
    };
    const auto centered = [&](lv_point_t p, const char *t, uint32_t c, const lv_font_t *f) {  // centered on p
        const int h = lv_font_get_line_height(f);
        text(p.x - K(12), p.y - h / 2 - 1, p.x + K(12), p.y + h / 2 + 1, t, c, LV_TEXT_ALIGN_CENTER, f);
    };
    for (int ch = 0; ch < 2; ch++) {
        const int x = g.x(ch), cx = g.pivot(ch).x, cy = g.pivot(ch).y;
        fill(L, x, a.y1, mw, H, EDGE);
        grad_rect(L, x + 1, a.y1 + 1, mw - 2, H - 2, FACE_TOP, FACE_BOT);
        fill(L, x + 1, a.y1 + 1, mw - 2, 1, lerp(FACE_TOP, EDGE, 0.5f));  // the face sits recessed under the bezel
        const auto at = [&](float pos, float r) { return g.at(ch, pos, r); };
        const auto arc = [&](float from, float to, int r, int w, uint32_t c) {
            lv_draw_arc_dsc_t d;
            lv_draw_arc_dsc_init(&d);
            d.color = rgb(c);
            d.width = w;
            d.center = {cx, cy};
            d.radius = uint16_t(r);
            d.start_angle = lv_value_precise_t(std::lround(270 + (from * 2 - 1) * SWEEP * 57.2958f));  // 0 deg = right
            d.end_angle = lv_value_precise_t(std::lround(270 + (to * 2 - 1) * SWEEP * 57.2958f));
            lv_draw_arc(L, &d);
        };
        const auto line = [L](lv_point_t p1, lv_point_t p2, int w, uint32_t c) {
            lv_draw_line_dsc_t d;
            lv_draw_line_dsc_init(&d);
            d.p1 = {lv_value_precise_t(p1.x), lv_value_precise_t(p1.y)};
            d.p2 = {lv_value_precise_t(p2.x), lv_value_precise_t(p2.y)};
            d.width = w;
            d.color = rgb(c);
            lv_draw_line(L, &d);
        };
        if (big) {
            arc(0, needle_pos(0), R, K(2), INK);  // thick, from no signal on the left
            arc(needle_pos(0), 1.04f, R, K(2), RED);
            for (const auto &m : PERCENT) {
                const float p = m.pct / 100.f * needle_pos(0);
                line(at(p, R), at(p, R - K(4)), K(0.8f), INK);
                centered(at(p, R - K(11)), m.text, INK, pct_font);
            }
            centered(at(-0.15f, R - K(11)), "%", INK, pct_font);
            centered(at(-0.06f, R), "-", INK, scale_font);  // at the ends of the arc, clear of the numbers
            centered(at(1.09f, R), "+", RED, scale_font);
        } else {
            arc(needle_pos(-20), needle_pos(0), R, K(1), INK);
            arc(needle_pos(0), 1, R + K(3), K(3), RED);
        }
        for (const auto &m : MARKS) {
            const float p = needle_pos(float(m.db));
            const uint32_t c = m.db > 0 ? RED : INK;
            const char *label = big ? m.big : m.text;
            line(at(p, R), at(p, R + K(label ? 6 : 4)), K(1), c);
            if (label) centered(at(p, R + K(big ? 10 : 12)), label, c, scale_font);
        }
        if (big) {  // bold: twice, a pixel apart
            for (int dx = 0; dx < 2; dx++)
                text(cx - K(20) + dx, cy - R * 2 / 5 - lh, cx + K(20) + dx, cy - R * 2 / 5, "VU", INK, LV_TEXT_ALIGN_CENTER, font);
        } else {
            text(x + K(4), a.y1 + K(3), x + K(30), a.y1 + K(3) + lh, "VU", INK, LV_TEXT_ALIGN_LEFT, font);
        }
        text(x + mw - K(20), a.y1 + K(3), x + mw - K(5), a.y1 + K(3) + lh, ch ? "R" : "L", INK, LV_TEXT_ALIGN_RIGHT, font);
        line(at(s_needle[ch], K(4)), at(s_needle[ch], R + K(7)), K(1), INK);
        if (big) {  // a trapezoid over the pivot, row by row, a steel lip on top
            const int top = cy - K(8), bottom = a.y1 + H - 1;
            for (int y = top; y < bottom; y++) {
                const int half = K(15) + (K(25) - K(15)) * (y - top) / std::max(1, bottom - top);
                fill(L, cx - half, y, 2 * half, 1, y == top ? BTN_HI : HOUSING);
            }
        } else {
            fill(L, cx - K(9), cy - 1, K(18), a.y1 + H - cy, EDGE);  // pivot housing, a steel lip on top
            fill(L, cx - K(8), cy - 1, K(16), 1, BTN_HI);
        }
    }
}

void draw_spectrum(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    if (s_vis != VIS_SPECTRUM && s_vis != VIS_VU && s_vis != VIS_SOLID && s_vis != VIS_NEEDLE)
        for (int y = H - 3; y > 0; y -= 6) fill(L, a.x1, a.y1 + y, W, 1, 0x14141F);
    if (s_vis == VIS_SPECTRUM) draw_bars(L, a, W, H);
    else if (s_vis == VIS_SOLID) draw_solid(L, a, W, H);
    else if (s_vis == VIS_SCOPE) draw_scope(L, a, W, H);
    else if (s_vis == VIS_VU) draw_vu(L, a, W, H);
    else if (s_vis == VIS_NEEDLE) draw_needles(L, a, W, H);
}

// ------------------------------------------------------------------------------------------ sliders
// Steel knob: black edge, gradient face, light top-left / dark bottom-right, and a groove down the grip.
void knob(lv_layer_t *L, int x, int y, int w, int h)
{
    fill(L, x, y, w, h, EDGE);
    grad_rect(L, x + 1, y + 1, w - 2, h - 2, BTN_TOP, BTN_BOT);
    fill(L, x + 1, y + 1, w - 2, 1, BTN_HI);
    fill(L, x + 1, y + 1, 1, h - 2, BTN_HI);
    fill(L, x + 1, y + h - 2, w - 2, 1, BTN_LO);
    fill(L, x + w - 2, y + 1, 1, h - 2, BTN_LO);
    fill(L, x + w / 2 - 1, y + 3, 1, h - 6, EDGE);
    fill(L, x + w / 2, y + 3, 1, h - 6, BTN_HI);
}

void sunken_slot(lv_layer_t *L, const lv_area_t &a)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    fill(L, a.x1, a.y1, W, H, LCD);
    fill(L, a.x1, a.y1, W, 1, BEV_LO);
    fill(L, a.x1, a.y1, 1, H, BEV_LO);
    fill(L, a.x1, a.y2, W, 1, BEV_HI);
    fill(L, a.x2, a.y1, 1, H, BEV_HI);
}

float slider_frac(lv_obj_t *o)
{
    const int lo = lv_slider_get_min_value(o), hi = lv_slider_get_max_value(o);
    return hi > lo ? float(lv_slider_get_value(o) - lo) / float(hi - lo) : 0;
}

constexpr int HKNOB_W = 14, HKNOB_H = 16, VKNOB_W = 16, VKNOB_H = VSLIDER_KNOB_H;
constexpr int hknob_w(Track t) { return t == Track::Seek ? 30 : t == Track::Fill ? HKNOB_W : 22; }

// Knob with three grip ridges (Track::Level / Green).
void ridged_knob(lv_layer_t *L, int x, int y, int w, int h)
{
    knob(L, x, y, w, h);
    for (const int dx : {-4, 4}) {
        fill(L, x + w / 2 - 1 + dx, y + 3, 1, h - 6, EDGE);
        fill(L, x + w / 2 + dx, y + 3, 1, h - 6, BTN_HI);
    }
}

// Gold seek knob: black edge, then one color per row (lit plate, slot, lower lip; same rows as retro.css).
void gold_knob(lv_layer_t *L, int x, int y, int w, int h)
{
    static constexpr uint32_t ROWS[] = {0xB49E67, 0xAC996A, 0xFBFAEC, 0xDCD6CA, 0xA2916C, 0x866B2F, 0xD2C192, 0xE3D6AC, 0xCBB783, 0x937A3E};
    fill(L, x, y, w, h, EDGE);
    for (int i = 0; i < h - 2; i++) fill(L, x + 1, y + 1 + i, w - 2, 1, ROWS[i * int(std::size(ROWS)) / (h - 2)]);
    fill(L, x + 1, y + 1, 1, h - 2, 0xC4B794);
    fill(L, x + w - 2, y + 1, 1, h - 2, 0x9C8447);
    fill(L, x + 1, y + h - 2, w - 2, 1, GRIP_LO);
}

// Lit tracks: the whole slot glows in one color (Level: green -> yellow -> red with the value), ridged knob. Seek:
// an empty groove with a gold knob. Balance: green in the middle -> red at either end, with a center mark. Seek and
// Balance are an empty groove without a knob while disabled.
void draw_tinted(lv_event_t *e, lv_obj_t *o, Track t)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    sunken_slot(L, a);
    if ((t == Track::Seek || t == Track::Balance) && lv_obj_has_state(o, LV_STATE_DISABLED)) return;
    if (t != Track::Seek) {
        const float frac = slider_frac(o);
        const uint32_t c = t == Track::Level ? spectrum_color(frac) : t == Track::Balance ? spectrum_color(std::abs(frac - 0.5f) * 2) : SPEC_LO;
        grad_rect(L, a.x1 + 1, a.y1 + 1, W - 2, H - 2, lerp(c, WHITE, 0.3f), lerp(c, 0x000000, 0.4f));
        if (t == Track::Balance) fill(L, a.x1 + W / 2 - 1, a.y1 + 1, 2, H - 2, EDGE);
    }
    const int kw = hknob_w(t), kh = H + 4;
    const int kx = a.x1 + int(slider_frac(o) * (W - kw) + 0.5f);
    if (t == Track::Seek) gold_knob(L, kx, a.y1 - 2, kw, kh);
    else ridged_knob(L, kx, a.y1 - 2, kw, kh);
}

// Horizontal: sunken track, green -> yellow fill up to the knob (gradient fixed to the track length).
void draw_hslider(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    if (const Track t = Track(uintptr_t(lv_obj_get_user_data(o))); t != Track::Fill) return draw_tinted(e, o, t);
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    sunken_slot(L, a);
    const int kx = a.x1 + int(slider_frac(o) * (W - HKNOB_W) + 0.5f);
    const int fill_w = kx + HKNOB_W / 2 - (a.x1 + 1);
    if (fill_w > 0) {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_opa = LV_OPA_COVER;
        d.bg_grad.dir = LV_GRAD_DIR_HOR;
        d.bg_grad.stops_count = 2;
        d.bg_grad.stops[0] = {rgb(SPEC_LO), LV_OPA_COVER, 0};
        d.bg_grad.stops[1] = {rgb(lerp(SPEC_LO, SPEC_MID, float(fill_w) / (W - 2) / 0.7f)), LV_OPA_COVER, 255};
        lv_area_t f = {a.x1 + 1, a.y1 + 1, a.x1 + fill_w, a.y2 - 1};
        lv_draw_rect(L, &d, &f);
    }
    knob(L, kx, a.y1 + H / 2 - HKNOB_H / 2, HKNOB_W, HKNOB_H);
}

// Vertical (EQ band): a round-ended slot lit all the way along in a color that follows the value as it moves (green at
// the bottom, yellow at the middle, red at the top), and a square silver knob with a dark socket. Same as retro.css.
void draw_vslider(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    const float frac = slider_frac(o);
    const uint32_t c = band_color(frac);
    fill(L, a.x1 + 2, a.y1, W - 5, 1, lerp(c, EDGE, 0.7f));
    fill(L, a.x1 + 2, a.y2, W - 5, 1, lerp(c, 0x90909E, 0.6f));
    const uint32_t cols[] = {0x14142E, lerp(c, EDGE, 0.8f), lerp(c, EDGE, 0.4f)};  // shaded left wall
    for (int i = 0; i < 3; i++) fill(L, a.x1 + i, a.y1 + 1, 1, H - 2, cols[i]);
    fill(L, a.x1 + 3, a.y1 + 1, W - 5, H - 2, c);
    fill(L, a.x2 - 1, a.y1 + 1, 1, H - 2, lerp(c, 0x90909E, 0.6f));  // lit right wall
    fill(L, a.x2, a.y1 + 1, 1, H - 2, 0x66688A);
    const int y = a.y2 + 1 - VKNOB_H - int(frac * (H - VKNOB_H) + 0.5f), x = a.x1 + W / 2 - VKNOB_W / 2 + 1;  // + 1: its lit face over the lit strip, not edge over edge
    fill(L, x, y, VKNOB_W, VKNOB_H, 0x0D1421);
    fill(L, x + 1, y + 1, VKNOB_W - 2, VKNOB_H - 2, 0x465261);
    fill(L, x + 1, y + 1, VKNOB_W - 3, VKNOB_H - 3, 0xD5E1E6);
    fill(L, x + 2, y + 2, VKNOB_W - 4, VKNOB_H - 4, 0x7B899A);
    fill(L, x + 2, y + 2, VKNOB_W - 5, VKNOB_H - 5, 0xC6D6DF);
    fill(L, x + 4, y + 4, VKNOB_W - 8, VKNOB_H - 8, 0x9EAEB8);
    fill(L, x + 6, y + 5, VKNOB_W - 12, VKNOB_H - 10, 0x4B515A);
}

// Slider objects draw themselves; LVGL keeps the input handling (drag, encoder keys) and focus outlines.
lv_obj_t *slider_base(lv_obj_t *parent, int w, int h, int min, int max, lv_event_cb_t draw)
{
    lv_obj_t *s = lv_slider_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_set_size(s, w, h);
    lv_slider_set_range(s, min, max);
    add_state_styles(s);
    lv_obj_add_event_cb(s, draw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(s, [](lv_event_t *e) { lv_event_set_ext_draw_size(e, 5); }, LV_EVENT_REFR_EXT_DRAW_SIZE, nullptr);
    lv_obj_refresh_ext_draw_size(s);
    return s;
}

}  // namespace

// ------------------------------------------------------------------------------------------- primitives
uint32_t band_color(float frac) { return lerp(spectrum_color(frac), 0x909090, 0.2f); }


// A bare object for custom drawing: no theme styles, not clickable, not scrollable.
lv_obj_t *canvas_obj(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

lv_area_t coords(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &a);
    return a;
}

uint32_t lerp(uint32_t a, uint32_t b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const float ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        out |= uint32_t(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

void fill(lv_layer_t *layer, int x, int y, int w, int h, uint32_t color)
{
    if (w <= 0 || h <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = rgb(color);
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(layer, &d, &a);
}

void bevel(lv_obj_t *obj, Bevel b, int width)
{
    const uintptr_t v = uintptr_t(width) << 2 | uintptr_t(b);
    lv_obj_add_event_cb(obj, [](lv_event_t *e) {
        const uintptr_t v = uintptr_t(lv_event_get_user_data(e));
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        const Bevel kind = Bevel(v & 3);
        const bool down = lv_obj_has_state(o, LV_STATE_PRESSED) || lv_obj_has_state(o, LV_STATE_CHECKED);
        bool raised = kind != Bevel::Sunken;
        if (kind != Bevel::Window && down) raised = false;  // pressed / checked buttons and panels draw sunken
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        int x = a.x1, y = a.y1, W = lv_area_get_width(&a), H = lv_area_get_height(&a), w = int(v >> 2);
        uint32_t tl = raised ? BEV_HI : BEV_LO, br = raised ? BEV_LO : BEV_HI;
        if (kind == Bevel::Button || kind == Bevel::Window) {  // black edge, then the bevel inside it
            fill(L, x, y, W, 1, EDGE);
            fill(L, x, y, 1, H, EDGE);
            fill(L, x, a.y2, W, 1, EDGE);
            fill(L, a.x2, y, 1, H, EDGE);
            x++, y++, W -= 2, H -= 2;
            if (kind == Bevel::Button) tl = raised ? BTN_HI : BEV_LO, br = raised ? BTN_LO : BEV_HI;
        }
        fill(L, x, y, W, w, tl);
        fill(L, x, y, w, H, tl);
        fill(L, x, y + H - w, W, w, br);
        fill(L, x + W - w, y, w, H, br);
    }, LV_EVENT_DRAW_POST, reinterpret_cast<void *>(v));
}

lv_font_t font_ui, font_small, font_mono, font_big, font_words, font_line;

void init_fonts()
{
    const auto with = [](lv_font_t &dst, const lv_font_t &base, const lv_font_t &latin) {
        dst = base;
        dst.fallback = &latin;
    };
    // Pixel labels, on the line metrics of the Montserrat they replaced (the layouts were made for it). Montserrat stays
    // behind them for the LV_SYMBOL icons.
    static lv_font_t symbols_12, symbols_10;
    with(symbols_12, lv_font_montserrat_12, font_latin_12);
    with(symbols_10, lv_font_montserrat_10, font_latin_10);
    with(font_ui, font_pixel_12, symbols_12);
    with(font_small, font_pixel_10, symbols_10);
    font_ui.line_height = symbols_12.line_height, font_ui.base_line = symbols_12.base_line;
    font_small.line_height = symbols_10.line_height, font_small.base_line = symbols_10.base_line;
    with(font_mono, lv_font_unscii_8, font_unscii_latin_8);  // pixel accents on the same grid (then font_latin_10)
    with(font_big, lv_font_unscii_16, font_unscii_latin_16);
    with(font_words, lv_font_montserrat_16, font_latin_16);
    with(font_line, lv_font_montserrat_24, font_latin_24);
}

lv_obj_t *screen() { return window(nullptr); }

// The metallic chassis texture (tools/gen_chassis.py): a 480x320 RGB565 image stored zlib-packed (62 KB of flash instead of
// 300), inflated once into PSRAM by the ROM's tinfl, so drawing it is still a plain blit.
extern const uint8_t chassis_start[] asm("_binary_chassis_rgb565_z_start");
extern const uint8_t chassis_end[] asm("_binary_chassis_rgb565_z_end");
static lv_image_dsc_t s_chassis;  // filled on first use (-Werror=missing-field-initializers rules out a constant)

const uint8_t *inflate_psram(const uint8_t *z, size_t z_len, size_t out_len)
{
    auto *out = static_cast<uint8_t *>(heap_caps_malloc(out_len, MALLOC_CAP_SPIRAM));
    // ~11 KB of state: on the heap, not the LVGL task's stack
    auto *inf = static_cast<tinfl_decompressor *>(heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM));
    bool ok = out && inf;
    if (ok) {
        tinfl_init(inf);
        size_t in = z_len, got = out_len;
        ok = tinfl_decompress(inf, z, &in, out, out, &got, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) ==
                 TINFL_STATUS_DONE && got == out_len;
    }
    heap_caps_free(inf);
    if (!ok) heap_caps_free(out), out = nullptr;
    return out;
}

lv_obj_t *window(lv_obj_t *parent)
{
    init_styles();
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_set_size(s, 480, 320);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s, rgb(CHASSIS), 0);
    lv_obj_set_style_bg_grad_color(s, rgb(CHASSIS_DK), 0);
    lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_VER, 0);
    static bool tried;
    if (!tried) {
        tried = true;
        s_chassis.header = {};
        s_chassis.header.magic = LV_IMAGE_HEADER_MAGIC;
        s_chassis.header.cf = LV_COLOR_FORMAT_RGB565;
        s_chassis.header.w = 480;
        s_chassis.header.h = 320;
        s_chassis.header.stride = 480 * 2;
        s_chassis.data_size = 480 * 320 * 2;
        s_chassis.data = inflate_psram(chassis_start, size_t(chassis_end - chassis_start), s_chassis.data_size);
    }
    if (s_chassis.data) lv_obj_set_style_bg_image_src(s, &s_chassis, 0);  // the gradient above shows only if the image can't be drawn
    lv_obj_set_style_text_font(s, FONT_UI, 0);
    lv_obj_set_style_text_color(s, rgb(LABEL), 0);
    lv_obj_set_scrollable(s, false);
    bevel(s, Bevel::Window);  // drawn after the children: a window frame around everything
    return s;
}

lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, Bevel b, int bevel_width)
{
    lv_obj_t *p = canvas_obj(parent, w, h);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(p, rgb(b == Bevel::Raised ? CHASSIS : LCD), 0);
    bevel(p, b, bevel_width);
    return p;
}

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *b = canvas_obj(parent, w, h);
    lv_obj_set_pos(b, x, y);
    return b;
}

lv_obj_t *hbox(lv_obj_t *parent, int gap)
{
    lv_obj_t *b = canvas_obj(parent, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, gap, 0);
    return b;
}

lv_obj_t *label(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text ? tr(text).c_str() : "");
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const char *text, int w, int h, const lv_font_t *font)
{
    init_styles();
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, w, h);
    lv_obj_add_style(b, &s_btn, 0);
    lv_obj_add_style(b, &s_btn_on, LV_STATE_PRESSED);
    lv_obj_add_style(b, &s_btn_on, LV_STATE_CHECKED);
    add_state_styles(b);
    bevel(b, Bevel::Button);
    lv_obj_set_ext_click_area(b, 3);
    if (text) {
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, tr(text).c_str());
        lv_obj_set_style_text_font(l, font, 0);
        lv_obj_center(l);
    }
    return b;
}

lv_obj_t *pill(lv_obj_t *parent, const char *key)
{
    lv_obj_t *p = canvas_obj(parent, LV_SIZE_CONTENT, 16);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(p, rgb(LCD), 0);
    lv_obj_set_style_pad_hor(p, 5, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p, 4, 0);
    bevel(p, Bevel::Sunken);
    if (key) label(p, key, LABEL, FONT_SMALL);
    return label(p, "", GREEN, FONT_MONO);
}

lv_obj_t *slider(lv_obj_t *parent, int w, int min, int max, Track track)
{
    init_styles();
    lv_obj_t *s = slider_base(parent, w, 10, min, max, draw_hslider);
    lv_obj_set_user_data(s, reinterpret_cast<void *>(uintptr_t(track)));
    lv_obj_set_style_pad_hor(s, hknob_w(track) / 2, 0);  // LVGL's value for a touch = where the knob's middle is drawn
    lv_obj_set_ext_click_area(s, 12);
    return s;
}

// LVGL moves a slider only after 10 px of drag (or on release), so a list can be scrolled from on top of one. Where
// nothing scrolls, and the slider is short, the knob goes to the finger at once.
void follow_finger(lv_obj_t *slider)
{
    lv_obj_add_event_cb(slider, [](lv_event_t *e) {
        lv_obj_t *s = lv_event_get_target_obj(e);
        lv_point_t p;
        lv_indev_get_point(lv_event_get_indev(e), &p);
        lv_area_t a;
        lv_obj_get_coords(s, &a);
        const int pad = lv_obj_get_style_pad_left(s, LV_PART_MAIN), w = lv_area_get_width(&a) - 2 * pad;
        const int min = lv_slider_get_min_value(s), max = lv_slider_get_max_value(s);
        // rounded as LVGL does, or the two would take turns on every read
        const int v = std::clamp(min + ((int(p.x) - int(a.x1) - pad) * (max - min) + w / 2) / w, min, max);
        if (v == lv_slider_get_value(s)) return;
        lv_slider_set_value(s, v, LV_ANIM_OFF);
        lv_obj_send_event(s, LV_EVENT_VALUE_CHANGED, nullptr);
    }, LV_EVENT_PRESSING, nullptr);
}

lv_obj_t *vslider(lv_obj_t *parent, int h, int min, int max)
{
    init_styles();
    lv_obj_t *s = slider_base(parent, 10, h, min, max, draw_vslider);
    lv_obj_set_ext_click_area(s, 12);
    return s;
}

// Light steel keys with hard-edged dark shapes; sunken and green like the other buttons while pressed or lit.
lv_obj_t *transport_button(lv_obj_t *parent, Control c, int w, int h)
{
    lv_obj_t *b = button(parent, nullptr, w, h);
    lv_obj_set_style_bg_color(b, rgb(KEY_TOP), 0);
    lv_obj_set_style_bg_grad_color(b, rgb(KEY_BOT), 0);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {  // after button()'s own bevel, so over it
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
        const bool down = lv_obj_has_state(o, LV_STATE_PRESSED) || lv_obj_has_state(o, LV_STATE_CHECKED);
        if (!down) {
            fill(L, a.x1 + 1, a.y1 + 1, W - 2, 1, KEY_HI);
            fill(L, a.x1 + 1, a.y1 + 1, 1, H - 2, KEY_HI);
            fill(L, a.x1 + 1, a.y2 - 1, W - 2, 1, KEY_LO);
            fill(L, a.x2 - 1, a.y1 + 1, 1, H - 2, KEY_LO);
        }
        const uint32_t col = down ? GREEN : KEY_INK;
        const int s = H >= 30 ? 13 : 9, half = (s + 1) / 2, bar = s / 4;  // odd heights: the triangles end in one pixel
        const int y = a.y1 + (H - s) / 2 + down;
        const auto left = [&](int w) { return a.x1 + (W - w) / 2 + down; };
        const auto triangle = [&](int x, bool right) {
            for (int r = 0; r < s; r++) {
                const int len = std::min(r, s - 1 - r) + 1;
                fill(L, right ? x : x + half - len, y + r, len, 1, col);
            }
        };
        switch (Control(uintptr_t(lv_event_get_user_data(e)))) {
        case Control::Prev:
            fill(L, left(bar + 1 + half), y, bar, s, col);
            triangle(left(bar + 1 + half) + bar + 1, false);
            break;
        case Control::Next:
            triangle(left(bar + 1 + half), true);
            fill(L, left(bar + 1 + half) + half + 1, y, bar, s, col);
            break;
        case Control::Play: triangle(left(half), true); break;
        case Control::Pause:
            fill(L, left(3 * bar), y, bar, s, col);
            fill(L, left(3 * bar) + 2 * bar, y, bar, s, col);
            break;
        case Control::Stop: fill(L, left(s - 2), y + 1, s - 2, s - 2, col); break;
        case Control::Eject:
            for (int r = 0; r < half; r++) fill(L, left(s) + half - 1 - r, y + r, 2 * r + 1, 1, col);
            fill(L, left(s), y + half + 1, s, bar, col);
            break;
        }
    }, LV_EVENT_DRAW_POST, reinterpret_cast<void *>(uintptr_t(c)));
    lv_obj_add_event_cb(b, [](lv_event_t *e) { player_control(Control(uintptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(uintptr_t(c)));
    return b;
}

lv_obj_t *led_button(lv_obj_t *parent, const char *text, int w, int h)
{
    lv_obj_t *b = button(parent, nullptr, w, h);
    lv_obj_set_checkable(b, true);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 5, 0);
    lv_obj_t *led = canvas_obj(b, 6, 6);
    lv_obj_add_event_cb(led, [](lv_event_t *e) {
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        if (lv_obj_has_state(lv_obj_get_parent(o), LV_STATE_CHECKED)) return fill(L, a.x1, a.y1, 6, 6, GREEN);
        fill(L, a.x1, a.y1, 6, 6, LED_OFF);
        fill(L, a.x1, a.y1, 6, 1, 0x000000);
        fill(L, a.x1, a.y1, 1, 6, 0x000000);
    }, LV_EVENT_DRAW_MAIN, nullptr);
    if (!text) return b;
    lv_obj_t *l = lv_label_create(b);  // inherits the button's color: green while checked
    lv_label_set_text(l, tr(text).c_str());
    lv_obj_set_style_text_font(l, FONT_SMALL, 0);
    return b;
}

lv_obj_t *icon(lv_obj_t *parent, const char *glyph)
{
    lv_obj_t *l = lv_label_create(parent);  // no color of its own: inherits the button's
    lv_label_set_text(l, glyph);
    lv_obj_set_style_text_font(l, &font_icons_14, 0);
    return l;
}

// ------------------------------------------------------------------------------------------ form rows
// One row: fixed-width label, then the controls (returned container).
lv_obj_t *form_row(lv_obj_t *parent, const char *name)
{
    lv_obj_t *r = hbox(parent, 6);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_min_height(r, 26, 0);
    lv_obj_t *l = label(r, name, LABEL, FONT_SMALL);
    lv_obj_set_width(l, 108);
    lv_obj_t *v = hbox(r, 4);
    lv_obj_set_flex_grow(v, 1);
    return v;
}

// Segmented buttons; on_pick gets the chosen index.
void segmented(lv_obj_t *parent, std::initializer_list<const char *> options, int current, void (*on_pick)(int))
{
    lv_obj_t *box = hbox(parent, 0);
    lv_obj_set_user_data(box, reinterpret_cast<void *>(on_pick));
    int i = 0;
    for (const char *o : options) {
        lv_obj_t *b = button(box, o, LV_SIZE_CONTENT, 20, FONT_SMALL);
        lv_obj_set_style_pad_hor(b, 6, 0);
        if (i == current) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            lv_obj_t *b = lv_event_get_target_obj(e), *box = lv_obj_get_parent(b);
            for (uint32_t k = 0; k < lv_obj_get_child_count(box); k++) lv_obj_set_state(lv_obj_get_child(box, k), LV_STATE_CHECKED, false);
            lv_obj_add_state(b, LV_STATE_CHECKED);
            reinterpret_cast<void (*)(int)>(lv_obj_get_user_data(box))(int(uintptr_t(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        i++;
    }
}

void checkbox(lv_obj_t *parent, bool on, void (*changed)(bool))
{
    lv_obj_t *c = button(parent, nullptr, 16, 16);
    lv_obj_set_style_bg_color(c, rgb(LCD), 0);
    lv_obj_set_style_bg_grad_dir(c, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_color(c, rgb(GREEN), LV_STATE_CHECKED);  // lit square, like the mockup
    lv_obj_set_checkable(c, true);
    if (on) lv_obj_add_state(c, LV_STATE_CHECKED);
    lv_obj_add_event_cb(c, [](lv_event_t *e) {
        reinterpret_cast<void (*)(bool)>(lv_event_get_user_data(e))(lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED));
    }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(changed));
}

// --------------------------------------------------------------------------------------- custom drawing

namespace {
struct Seg7Data {
    std::string text;
    int height;
};
}  // namespace

void scroll_speed(lv_obj_t *label)
{
    // A plain lap time, not lv_anim_speed(): that one rounds to 10 px/s and caps a lap at 10.23 s, so any title long
    // enough to scroll came out the same at every setting. A circular lap is the text plus 3 spaces
    // (CONFIG_LV_LABEL_WAIT_CHAR_COUNT); call again after the text changes.
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    lv_point_t size;
    lv_text_get_size(&size, lv_label_get_text(label), font, lv_obj_get_style_text_letter_space(label, LV_PART_MAIN), 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t lap = size.x + 3 * lv_font_get_glyph_width(font, ' ', ' ');
    const uint32_t t = uint32_t(std::max<int32_t>(lap, 1) * 1000 / std::max(conf().scroll_speed, 1));
    if (lv_obj_get_style_anim_duration(label, LV_PART_MAIN) == t) return;
    lv_obj_set_style_anim_duration(label, t, 0);
    lv_obj_send_event(label, LV_EVENT_STYLE_CHANGED, nullptr);  // that style alone doesn't restart a running scroll
}

lv_obj_t *seg7(lv_obj_t *parent, int height, const char *initial)
{
    lv_obj_t *o = canvas_obj(parent, 1, height);
    auto *d = new Seg7Data{"", height};
    lv_obj_set_user_data(o, d);
    lv_obj_add_event_cb(o, [](lv_event_t *e) { delete static_cast<Seg7Data *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e))); },
                        LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        const auto *d = static_cast<Seg7Data *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        art::seg7(d->text, d->height, [&](int x, int y, int w, int h, bool lit) { fill(L, a.x1 + x, a.y1 + y, w, h, lit ? GREEN : GHOST); });
    }, LV_EVENT_DRAW_MAIN, nullptr);
    seg7_set(o, initial);
    return o;
}

void seg7_set(lv_obj_t *obj, const char *text)
{
    auto *d = static_cast<Seg7Data *>(lv_obj_get_user_data(obj));
    if (d->text == text) return;
    d->text = text;
    lv_obj_set_width(obj, std::max(1, art::seg7(d->text, d->height, [](int, int, int, int, bool) {})));
    lv_obj_invalidate(obj);
}

lv_obj_t *flag(lv_obj_t *parent, const Country &c, int scale)
{
    lv_obj_t *o = canvas_obj(parent, c.flag_w * scale, FLAG_H * scale);
    lv_obj_set_user_data(o, const_cast<Country *>(&c));
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        const Country &c = *static_cast<const Country *>(lv_obj_get_user_data(o));
        const lv_area_t a = coords(e);
        const int s = lv_area_get_height(&a) / FLAG_H;
        lv_layer_t *L = lv_event_get_layer(e);
        flag_runs(c, [&](int x, int y, int len, uint32_t rgb) { fill(L, a.x1 + x * s, a.y1 + y * s, len * s, s, rgb); });
    }, LV_EVENT_DRAW_MAIN, nullptr);
    return o;
}

lv_obj_t *sprite(lv_obj_t *parent, int size, art::Icon icon)
{
    lv_obj_t *o = canvas_obj(parent, size, size);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        static uint32_t px[16][16];
        art::sprite(art::Icon(uintptr_t(lv_obj_get_user_data(o))), px);
        const lv_area_t a = coords(e);
        const int s = lv_area_get_width(&a) / 16;
        lv_layer_t *L = lv_event_get_layer(e);
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16;) {  // one rect per horizontal run of equal color
                const uint32_t c = px[y][x];
                int end = x + 1;
                while (end < 16 && px[y][end] == c) end++;
                if (c) fill(L, a.x1 + x * s, a.y1 + y * s, (end - x) * s, s, c);
                x = end;
            }
    }, LV_EVENT_DRAW_MAIN, nullptr);
    sprite_set(o, icon);
    return o;
}

void sprite_set(lv_obj_t *obj, art::Icon icon)
{
    lv_obj_set_user_data(obj, reinterpret_cast<void *>(uintptr_t(icon)));
    lv_obj_invalidate(obj);
}

lv_obj_t *spectrum(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = canvas_obj(parent, w, h);
    s_spectra.push_back(o);
    lv_obj_set_pos(o, x, y);
    // Opaque: its 30 fps redraws start here instead of repainting the LCD panel underneath first.
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, rgb(LCD), 0);
    lv_obj_add_event_cb(o, draw_spectrum, LV_EVENT_DRAW_MAIN, nullptr);
    s_vis = settings::get().visualizer % VIS_COUNT;
    lv_obj_set_clickable(o, true);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        const int at = int(std::find(std::begin(VIS_ORDER), std::end(VIS_ORDER), s_vis) - std::begin(VIS_ORDER));
        s_vis = VIS_ORDER[(at + 1) % VIS_COUNT];
        settings::update([](settings::Settings &st) { st.visualizer = s_vis; });
        lv_obj_invalidate(lv_event_get_target_obj(e));
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        std::erase(s_spectra, lv_event_get_target_obj(e));
    }, LV_EVENT_DELETE, nullptr);
    static lv_timer_t *timer = lv_timer_create(spectrum_tick, VIS_TICK_MS, nullptr);
    (void)timer;
    return o;
}

void style_keyboard(lv_obj_t *kb)
{
    constexpr lv_style_selector_t ITEMS = LV_PART_ITEMS;
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS), 0);
    lv_obj_set_style_radius(kb, 0, 0);
    lv_obj_set_style_border_width(kb, 0, 0);
    lv_obj_set_style_pad_all(kb, 3, 0);
    lv_obj_set_style_pad_gap(kb, 3, 0);
    lv_obj_set_style_radius(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, rgb(BTN_TOP), LV_PART_ITEMS);
    lv_obj_set_style_bg_grad_color(kb, rgb(BTN_BOT), LV_PART_ITEMS);
    lv_obj_set_style_bg_grad_dir(kb, LV_GRAD_DIR_VER, LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, rgb(EDGE), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, rgb(LABEL), LV_PART_ITEMS);
    lv_obj_set_style_text_font(kb, FONT_UI, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS_DK), ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS_DK), ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_grad_color(kb, rgb(BTN_ON_BOT), ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(kb, rgb(BTN_ON_BOT), ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, rgb(GREEN), ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, rgb(GREEN), ITEMS | LV_STATE_PRESSED);
}

void style_textarea(lv_obj_t *ta)
{
    lv_obj_set_style_bg_color(ta, rgb(LCD), 0);
    lv_obj_set_style_radius(ta, 0, 0);
    lv_obj_set_style_border_width(ta, 1, 0);
    lv_obj_set_style_border_color(ta, rgb(BEV_LO), 0);
    lv_obj_set_style_text_color(ta, rgb(GREEN), 0);
    lv_obj_set_style_text_font(ta, FONT_UI, 0);
    lv_obj_set_style_pad_all(ta, 4, 0);
    lv_obj_set_style_border_color(ta, rgb(GREEN), LV_PART_CURSOR);
}

void defer(void (*fn)())
{
    lv_async_call([](void *p) { reinterpret_cast<void (*)()>(p)(); }, reinterpret_cast<void *>(fn));
}

void text_entry(lv_obj_t *parent, const char *prompt, const char *initial, void (*done)(const std::string *text))
{
    static void (*s_done)(const std::string *);
    static std::string s_text;
    s_done = done;
    lv_obj_update_layout(parent);
    lv_obj_set_pos(label(parent, prompt, GREEN), 2, 2);
    lv_obj_t *ta = lv_textarea_create(parent);
    style_textarea(ta);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_text(ta, initial);
    lv_obj_set_width(ta, lv_obj_get_width(parent) - 4);
    lv_obj_set_pos(ta, 0, 20);
    lv_obj_t *kb = lv_keyboard_create(parent);
    style_keyboard(kb);
    lv_obj_set_size(kb, lv_obj_get_width(parent), std::max(120, int(lv_obj_get_height(parent)) - 52));
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);
    if (lv_group_get_default()) lv_group_focus_obj(kb);
    // The keyboard forwards OK / close to the textarea as READY / CANCEL.
    lv_obj_add_event_cb(ta, [](lv_event_t *e) {
        s_text = lv_textarea_get_text(lv_event_get_target_obj(e));
        defer([] { s_done(&s_text); });
    }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ta, [](lv_event_t *) { defer([] { s_done(nullptr); }); }, LV_EVENT_CANCEL, nullptr);
}

constexpr int SCROLLBAR_W = 8;

static void draw_scrollbar(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_area_t hor, t, o;
    lv_obj_get_scrollbar_area(obj, &hor, &t);
    if (lv_area_get_height(&t) <= 0) return;  // everything fits
    lv_obj_get_coords(obj, &o);
    lv_layer_t *L = lv_event_get_layer(e);
    const int x = t.x1, y = t.y1, w = lv_area_get_width(&t), h = lv_area_get_height(&t);
    const int top = o.y1 + 2, len = lv_area_get_height(&o) - 4;
    fill(L, x - 1, top, w + 2, len, CHASSIS_DK);
    fill(L, x - 1, top, 1, len, BEV_LO);
    fill(L, x + w, top, 1, len, BEV_HI);
    // Raised gold bar with a slot sunk down its middle: one color per column, then the ends.
    static constexpr uint32_t COLS[] = {0xAA9A78, 0xC1A971, 0xCFBF94, 0x927B42, 0xAE9861, 0xECDFB5, 0xDDCA93, 0x6C5C3C};
    static_assert(std::size(COLS) == SCROLLBAR_W);
    for (int i = 0; i < w; i++) fill(L, x + i, y, 1, h, COLS[i]);
    fill(L, x, y, w - 1, 1, 0xC6B381);
    fill(L, x + 1, y + 1, w - 4, 1, 0xA88C50);
    fill(L, x + 1, y + h - 2, w - 2, 1, 0xBFAD7C);
    fill(L, x, y + h - 1, w, 1, 0x6C5C3C);
}

void scrollbar(lv_obj_t *obj)
{
    // Panels are built non-clickable (canvas_obj), and LVGL only starts a scroll from a clickable object: without
    // this a drag over the labels or gaps fell through to the screen behind, and only a drag begun on a button
    // scrolled.
    lv_obj_set_clickable(obj, true);
    lv_obj_set_scrollable(obj, true);
    lv_obj_set_scroll_dir(obj, LV_DIR_VER);
    // Fixed-size gold slider in a groove, like retro.css. LVGL works out where it goes; draw_scrollbar paints over it.
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, rgb(GRIP_HI), LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(obj, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(obj, SCROLLBAR_W, LV_PART_SCROLLBAR);
    lv_obj_set_style_length(obj, 18, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_ver(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(obj, draw_scrollbar, LV_EVENT_DRAW_POST_END, nullptr);
}

lv_obj_t *list(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *l = panel(parent, x, y, w, h, Bevel::Sunken);
    scrollbar(l);
    lv_obj_set_flex_flow(l, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(l, 1, 0);
    lv_obj_set_style_text_color(l, rgb(GREEN), 0);
    return l;
}

lv_obj_t *list_row(lv_obj_t *list, int number, const char *name, const char *meta, bool current, int height)
{
    init_styles();
    lv_obj_t *r = lv_button_create(list);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), height);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(r, 6, 0);
    lv_obj_set_style_pad_right(r, 13, 0);  // clear of the scrollbar
    lv_obj_set_style_pad_column(r, 6, 0);
    lv_obj_set_style_text_color(r, rgb(current ? WHITE : GREEN), 0);
    for (lv_state_t st : {LV_STATE_PRESSED, LV_STATE_CHECKED, LV_STATE_FOCUS_KEY}) {  // selected row: navy + white
        lv_obj_set_style_bg_opa(r, LV_OPA_COVER, st);
        lv_obj_set_style_bg_color(r, rgb(SEL_BG), st);
        lv_obj_set_style_text_color(r, rgb(WHITE), st);
    }
    if (number > 0) {
        lv_obj_t *n = lv_label_create(r);
        lv_label_set_text_fmt(n, "%d.", number);
        lv_obj_set_width(n, 22);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_RIGHT, 0);
    }
    lv_obj_t *t = lv_label_create(r);
    lv_label_set_text(t, name);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_flex_grow(t, 1);
    if (meta && *meta) label(r, meta, LABEL, FONT_MONO);
    return r;
}

lv_obj_t *titlebar(lv_obj_t *parent, const char *title, Page active)
{
    init_styles();
    lv_obj_t *bar = canvas_obj(parent, 480, 24);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, rgb(TITLE_TOP), 0);
    lv_obj_set_style_bg_grad_color(bar, rgb(CHASSIS_DK), 0);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, rgb(EDGE), 0);
    lv_obj_set_style_pad_hor(bar, 4, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    const auto ridge = [bar] {  // two raised gold bars (as in retro.css), filling the space either side of the title
        lv_obj_t *r = canvas_obj(bar, 8, 8);
        lv_obj_set_flex_grow(r, 1);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const lv_area_t a = coords(e);
            static constexpr uint32_t ROWS[] = {GRIP_HI, 0xF4E6BC, 0xC6C7C9, 0x4F4A3E, 0xA38A5D, GRIP_HI};
            lv_layer_t *L = lv_event_get_layer(e);
            const int w = lv_area_get_width(&a);
            fill(L, a.x1, a.y1, w, 8, EDGE);
            for (int y = 0; y < 6; y++) fill(L, a.x1 + 1, a.y1 + 1 + y, w - 2, 1, ROWS[y]);
        }, LV_EVENT_DRAW_MAIN, nullptr);
    };
    // swipe cards get one PLAYER button, the radar (over its card) one BACK
    const bool card = active == Page::Weather || active == Page::News || active == Page::Clock || active == Page::Radar;
    ridge();
    lv_obj_t *t = label(bar, title, 0xE8E8F4, FONT_UI);
    lv_obj_set_style_text_letter_space(t, 1, 0);
    lv_obj_set_style_max_width(t, card || active == Page::WiFi ? 300 : 180, 0);  // menu pages: what the buttons leave
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    ridge();

    struct Nav {
        const char *text;
        Page page;
        int width;
        const NavIcon *icon = nullptr;  // drawn instead of the text
    };
    static const Nav menu[] = {{"PL", Page::PL, 32},         {"EQ", Page::EQ, 26, &ICON_EQ},         {"POD", Page::POD, 26, &ICON_POD},
                               {"WTH", Page::Weather, 26, &ICON_SUN}, {"NEWS", Page::News, 26, &ICON_NEWS}, {"CLK", Page::Clock, 26, &ICON_CLOCK},
                               {"CFG", Page::CFG, 26, &ICON_GEAR}};
    static const Nav player[] = {{"PLAYER", Page::Player, 62}};
    static const Nav close[] = {{"BACK", Page::Radar, 62}};  // nav() to the open page goes back
    // the Wi-Fi setup manages its own exits
    for (const Nav &n : active == Page::WiFi ? std::span<const Nav>() : active == Page::Radar ? std::span<const Nav>(close) : card ? std::span<const Nav>(player)
                                                                                      : std::span<const Nav>(menu)) {
        lv_obj_t *b = button(bar, n.icon ? nullptr : n.text, n.width, 20, FONT_UI);
        if (n.icon) {
            lv_obj_t *g = canvas_obj(b, 12, 12);
            lv_obj_center(g);
            lv_obj_add_event_cb(g, draw_nav_icon, LV_EVENT_DRAW_MAIN, const_cast<NavIcon *>(n.icon));
        }
        if ((n.page == active && active != Page::Radar) || (active == Page::Story && n.page == Page::News) || (active == Page::Alarms && n.page == Page::Clock)) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) { nav(Page(uintptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(uintptr_t(n.page)));
    }
    lv_obj_t *tray = canvas_obj(bar, LV_SIZE_CONTENT, 16);  // status icons at the right end, on one LCD strip, Wi-Fi last
    lv_obj_set_style_bg_opa(tray, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(tray, rgb(LCD), 0);
    lv_obj_set_flex_flow(tray, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tray, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_right(tray, 2, 0);
    bevel(tray, Bevel::Sunken);
    mini(tray, s_icons.battery ? 22 : 9, draw_power);
    mini(tray, 12, draw_sd);
    mini(tray, 8, draw_sleep);
    mini(tray, 22, draw_wifi);
    return bar;
}

}  // namespace ui
