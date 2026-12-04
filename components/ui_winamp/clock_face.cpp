// Clock faces: the four skins of the Clock card (settings.clock_skin), drawn by hand like the rest of the theme.
//   Led:   black panel with a rainbow backlight, rainbow 7-segment digits, weekday column, temperature and date
//   Lcd:   grey reflective LCD with ghost segments: time, AM/PM, temperature, humidity, date, weekday, next alarm
//   Flip:  split-flap cards that flip when a digit changes
//   Nixie: glass tubes with a mesh anode, ghost numerals and an orange glow
// One face redraws only when its text changes (or while a card flips), so it costs nothing between minutes.
#include <cstring>
#include <ctime>

#include "settings.h"
#include "timekeep.h"
#include "ui_internal.h"
#include "weather.h"

LV_FONT_DECLARE(font_clock_120)

namespace ui {
namespace {

constexpr uint32_t FLIP_MS = 360;

struct Face {
    settings::ClockSkin skin = settings::ClockSkin::Nixie;
    bool h24 = true, valid = false, pm = false, fahrenheit = false;
    tm now = {};
    char digits[5] = "----";   // HHMM shown
    char from[5] = "----";     // before the last change (flip cards)
    uint32_t flipped_at[4] = {};
    bool flipping = false;
    uint32_t checked_at = 0;
    std::string temp, humidity, next_alarm;  // "" when unknown
    lv_timer_t *timer = nullptr;
};

// ------------------------------------------------------------------------------------------- primitives
void rect(lv_layer_t *L, int x, int y, int w, int h, uint32_t color, lv_opa_t opa = LV_OPA_COVER, int radius = 0)
{
    if (w <= 0 || h <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = rgb(color);
    d.bg_opa = opa;
    d.radius = radius;
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(L, &d, &a);
}

void grad(lv_layer_t *L, int x, int y, int w, int h, uint32_t top, uint32_t bottom, int radius = 0, uint32_t border = 0, int bw = 0)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = {rgb(top), LV_OPA_COVER, 0};
    d.bg_grad.stops[1] = {rgb(bottom), LV_OPA_COVER, 255};
    d.radius = radius;
    d.border_width = bw;
    d.border_color = rgb(border);
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(L, &d, &a);
}

void text(lv_layer_t *L, int x, int y, int w, const char *s, const lv_font_t *font, uint32_t color,
          lv_text_align_t align = LV_TEXT_ALIGN_LEFT, lv_opa_t opa = LV_OPA_COVER)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = s;
    d.text_local = 1;  // copied into the draw task: s may be a temporary
    d.font = font;
    d.color = rgb(color);
    d.opa = opa;
    d.align = align;
    lv_area_t a = {x, y, x + w - 1, y + lv_font_get_line_height(font)};
    lv_draw_label(L, &d, &a);
}

// Draws inside `clip` only (for half cards and flaps).
template <typename F> void clipped(lv_layer_t *L, const lv_area_t &clip, F draw)
{
    const lv_area_t old = L->_clip_area;
    const lv_area_t c = {std::max(old.x1, clip.x1), std::max(old.y1, clip.y1), std::min(old.x2, clip.x2), std::min(old.y2, clip.y2)};
    if (c.x1 > c.x2 || c.y1 > c.y2) return;
    L->_clip_area = c;
    draw();
    L->_clip_area = old;
}

// 7-segment text; color(x) picks each lit segment's color from its x offset.
template <typename Color> int seg(lv_layer_t *L, int x, int y, int h, const char *s, uint32_t ghost, Color color)
{
    return art::seg7(s, h, [&](int sx, int sy, int w, int sh, bool lit) { fill(L, x + sx, y + sy, w, sh, lit ? color(sx) : ghost); });
}
int seg_width(const char *s, int h) { return art::seg7(s, h, [](int, int, int, int, bool) {}); }

uint32_t rainbow(float t)  // magenta -> red -> orange -> yellow -> mint, like an RGB wall clock
{
    static constexpr uint32_t STOPS[] = {0xD030FF, 0xFF2A6A, 0xFF7A2A, 0xF4E86A, 0x5AF0B4};
    t = std::clamp(t, 0.0f, 1.0f) * 4;
    const int i = std::min(3, int(t));
    return lerp(STOPS[i], STOPS[i + 1], t - i);
}

std::string date_text(const Face &f)  // "THU 4 DEC"
{
    static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (!f.valid) return "";
    return tr(DAYS[f.now.tm_wday]) + "  " + std::to_string(f.now.tm_mday) + " " + upper(tr(MONTHS[f.now.tm_mon]));
}

std::string hhmm(const Face &f) { return std::string(f.digits, 2) + ":" + std::string(f.digits + 2, 2); }

// --------------------------------------------------------------------------------------------- skins
void draw_led(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    rect(L, a.x1, a.y1, W, H, 0x121214);
    const int px = a.x1 + 10, py = a.y1 + 12, pw = W - 20, ph = H - 24;
    for (int x = 0; x < pw; x += 6) {  // backlight: rainbow glow bleeding past the panel's top and bottom
        const uint32_t c = rainbow(float(x) / pw);
        rect(L, px + x, py - 9, 6, 9, c, LV_OPA_20);
        rect(L, px + x, py - 4, 6, 4, c, LV_OPA_40);
        rect(L, px + x, py + ph, 6, 9, c, LV_OPA_20);
        rect(L, px + x, py + ph, 6, 4, c, LV_OPA_40);
    }
    rect(L, px - 8, py - 4, 8, ph + 8, rainbow(0), LV_OPA_30, 4);
    rect(L, px + pw, py - 4, 8, ph + 8, rainbow(1), LV_OPA_30, 4);
    rect(L, px, py, pw, ph, 0x050506, LV_OPA_COVER, 5);

    static const char *const DAYS[] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
    for (int i = 0; i < 7; i++) {
        const bool today = f.valid && (f.now.tm_wday + 6) % 7 == i;
        text(L, px + 8, py + 8 + i * 25, 44, tr(DAYS[i]).c_str(), FONT_UI, today ? 0xE040FF : 0x3A1F44);
    }
    const int th = 84, tx = px + 58, ty = py + (ph - th) / 2, tw = seg_width("88:88", th);
    seg(L, tx, ty, th, hhmm(f).c_str(), 0x1A0E14, [&](int sx) { return rainbow(0.02f + 0.62f * sx / tw); });
    if (!f.h24 && f.valid) text(L, tx, ty - 18, 40, f.pm ? "PM" : "AM", FONT_SMALL, rainbow(0.1f));

    const int rx = tx + tw + 18, rw = px + pw - rx - 6;
    const uint32_t mint = rainbow(1);
    if (!f.temp.empty()) {
        const int w = seg(L, rx, py + 14, 34, f.temp.c_str(), 0x0C1A14, [&](int) { return mint; });
        text(L, rx + w + 4, py + 12, 30, f.fahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C", FONT_UI, mint);
    }
    if (!f.next_alarm.empty()) text(L, rx, py + 66, rw, (LV_SYMBOL_BELL " " + f.next_alarm).c_str(), FONT_UI, mint);
    char date[24] = "--.--";
    if (f.valid) {
        const bool dm = language() != 0;  // day first everywhere but English
        snprintf(date, sizeof date, "%d.%02d", dm ? f.now.tm_mday : f.now.tm_mon + 1, dm ? f.now.tm_mon + 1 : f.now.tm_mday);
    }
    seg(L, rx, py + 96, 34, date, 0x0C1A14, [&](int) { return mint; });
}

void draw_lcd(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    constexpr uint32_t INK = 0x1C1F1C, GHOST = 0xB0B6AA;
    grad(L, a.x1, a.y1, W, H, 0x1A1A1C, 0x0C0C0E, 12);                     // bezel
    const int x = a.x1 + 10, y = a.y1 + 10, w = W - 20, h = H - 20;
    grad(L, x, y, w, h, 0xD0D5CA, 0xB9BFB3, 4);                            // reflective LCD
    const auto ink = [](int) { return INK; };
    if (!f.h24 && f.valid) text(L, x + 10, y + 14, 30, f.pm ? "PM" : "AM", FONT_UI, INK);
    seg(L, x + 36, y + 18, 88, hhmm(f).c_str(), GHOST, ink);  // 250 px wide: ends 30 px before the readouts
    const int rx = x + w - 130;
    const int tw = seg(L, rx, y + 16, 36, f.temp.empty() ? "--.-" : f.temp.c_str(), GHOST, ink);
    text(L, rx + tw + 3, y + 14, 24, f.fahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C", FONT_UI, INK);
    const int hw = seg(L, rx, y + 70, 36, f.humidity.empty() ? "--" : f.humidity.c_str(), GHOST, ink);
    text(L, rx + hw + 3, y + 90, 24, "%", FONT_UI, INK);
    rect(L, x + 8, y + 136, w - 16, 1, 0x9AA095);                          // printed divider
    char date[40] = "----------";
    if (f.valid) snprintf(date, sizeof date, "%04d-%02d-%02d", f.now.tm_year + 1900, f.now.tm_mon + 1, f.now.tm_mday);
    seg(L, x + 14, y + 150, 28, date, GHOST, ink);
    if (f.valid) {
        static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        text(L, x + 218, y + 154, 80, tr(DAYS[f.now.tm_wday]).c_str(), FONT_BIG, INK);
    }
    text(L, x + w - 130, y + 156, 20, LV_SYMBOL_BELL, FONT_UI, f.next_alarm.empty() ? GHOST : INK);
    seg(L, x + w - 106, y + 150, 28, f.next_alarm.empty() ? "--:--" : f.next_alarm.c_str(), GHOST, ink);
}

// Card and tube positions: two pairs with a separator, centered.
int digit_x(const lv_area_t &a, int i, int cw, int pair_gap, int mid)
{
    const int total = 4 * cw + 2 * pair_gap + mid;
    static constexpr int GAPS[] = {0, 1, 1, 2};  // pair gaps before digit i; the middle separator comes before 2
    return a.x1 + (lv_area_get_width(&a) - total) / 2 + i * cw + GAPS[i] * pair_gap + (i >= 2 ? mid : 0);
}

void draw_flip(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    rect(L, a.x1, a.y1, W, H, 0x050505);
    constexpr int CW = 96, CH = 150, GAP = 8, MID = 36;
    const int cy = a.y1 + 22, half = CH / 2, split = cy + half;
    grad(L, digit_x(a, 0, CW, GAP, MID) - 12, cy - 12, 4 * CW + 2 * GAP + MID + 24, CH + 24, 0x242426, 0x141416, 14, 0x34343A, 1);
    const int fh = lv_font_get_line_height(&font_clock_120), fy = cy + (CH - fh) / 2 - 4;
    for (int i = 0; i < 4; i++) {
        const int x = digit_x(a, i, CW, GAP, MID);
        const char now[2] = {f.digits[i], 0}, old[2] = {f.from[i], 0};
        const float p = f.flipping ? std::min(1.0f, lv_tick_elaps(f.flipped_at[i]) / float(FLIP_MS)) : 1.0f;
        const bool moving = p < 1.0f && f.from[i] != f.digits[i];
        const auto card = [&](int y0, int y1, const char *d, uint32_t top, uint32_t bottom) {
            clipped(L, {x, y0, x + CW - 1, y1 - 1}, [&] {
                grad(L, x, cy, CW, CH, top, bottom, 8);
                text(L, x, fy, CW, d, &font_clock_120, 0xEDEDED, LV_TEXT_ALIGN_CENTER);
            });
        };
        card(cy, split, now, 0x3C3C3E, 0x222224);                            // top half: already the new digit
        card(split, cy + CH, moving && p < 1.0f ? old : now, 0x3C3C3E, 0x222224);
        if (moving && p < 0.5f) {                                             // old top flap folding down
            const int fh2 = int(half * (1 - 2 * p));
            card(split - fh2, split, old, 0x48484A, 0x2A2A2C);
        } else if (moving) {                                                  // new bottom flap landing
            const int fh2 = int(half * (2 * p - 1));
            card(split, split + fh2, now, 0x3C3C3E, 0x222224);
        }
        rect(L, x, split - 1, CW, 3, 0x000000);                               // the split
        rect(L, x - 3, split - 6, 4, 12, 0x5A5A5E, LV_OPA_COVER, 1);           // hinges
        rect(L, x + CW - 1, split - 6, 4, 12, 0x5A5A5E, LV_OPA_COVER, 1);
    }
    const int colon_x = digit_x(a, 1, CW, GAP, MID) + CW + (MID - 10) / 2;
    rect(L, colon_x, split - 30, 10, 10, 0xEDEDED, LV_OPA_COVER, 2);
    rect(L, colon_x, split + 20, 10, 10, 0xEDEDED, LV_OPA_COVER, 2);
    if (!f.h24 && f.valid) text(L, a.x1 + W - 46, cy + CH + 18, 40, f.pm ? "PM" : "AM", FONT_UI, 0x8A8A8E);
    text(L, a.x1, cy + CH + 18, W, date_text(f).c_str(), FONT_UI, 0x8A8A8E, LV_TEXT_ALIGN_CENTER);
}

void draw_nixie(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    grad(L, a.x1, a.y1, W, H, 0x030303, 0x0B0705);
    constexpr int TW = 92, TH = 186, GAP = 10, MID = 40;
    const int ty = a.y1 + 8, fh = lv_font_get_line_height(&font_clock_120), fy = ty + 34 + (TH - 74 - fh) / 2;
    for (int i = 0; i < 4; i++) {
        const int x = digit_x(a, i, TW, GAP, MID);
        grad(L, x, ty, TW, TH, 0x16120F, 0x0A0806, 34, 0x3E3730, 2);      // glass envelope
        rect(L, x + 10, ty + 24, 3, TH - 60, 0x8A8078, LV_OPA_20, 1);         // reflection
        rect(L, x + TW / 2 - 1, ty - 6, 3, 8, 0x5A5046);                       // tip
        for (int gx = x + 16; gx < x + TW - 14; gx += 7) rect(L, gx, ty + 30, 1, TH - 76, 0x3C2816, LV_OPA_60);  // mesh
        for (int gy = ty + 30; gy < ty + TH - 46; gy += 7) rect(L, x + 16, gy, TW - 30, 1, 0x3C2816, LV_OPA_60);
        for (char d = '0'; d <= '9'; d++) {                                   // the cold cathodes behind
            const char g[2] = {d, 0};
            text(L, x, fy, TW, g, &font_clock_120, 0x3A2212, LV_TEXT_ALIGN_CENTER, LV_OPA_40);
        }
        const char lit[2] = {f.digits[i], 0};
        static constexpr int8_t HALO[][2] = {{-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-2, -2}, {2, 2}, {-2, 2}, {2, -2}};
        for (const auto &o : HALO) text(L, x + o[0], fy + o[1], TW, lit, &font_clock_120, 0xFF3C00, LV_TEXT_ALIGN_CENTER, LV_OPA_30);
        for (int o = -1; o <= 1; o += 2) {
            text(L, x + o, fy, TW, lit, &font_clock_120, 0xFF7418, LV_TEXT_ALIGN_CENTER, LV_OPA_70);
            text(L, x, fy + o, TW, lit, &font_clock_120, 0xFF7418, LV_TEXT_ALIGN_CENTER, LV_OPA_70);
        }
        text(L, x, fy, TW, lit, &font_clock_120, 0xFFC888, LV_TEXT_ALIGN_CENTER);
        grad(L, x - 4, ty + TH - 22, TW + 8, 26, 0x1E1E20, 0x0A0A0B, 4, 0x2E2E32, 1);  // socket
    }
    const int cx = digit_x(a, 1, TW, GAP, MID) + TW + (MID - 10) / 2, cy = ty + TH / 2;
    for (int y : {cy - 26, cy + 14}) {  // neon dots
        rect(L, cx - 4, y - 4, 18, 18, 0xFF4A10, LV_OPA_30, 9);
        rect(L, cx, y, 10, 10, 0xFF8A30, LV_OPA_COVER, 5);
    }
    rect(L, a.x1 + 8, ty + TH + 6, W - 16, 3, 0x2C2620);                       // base rail
    if (!f.h24 && f.valid) text(L, a.x1 + W - 46, ty + TH + 14, 40, f.pm ? "PM" : "AM", FONT_SMALL, 0xB05A20);
    text(L, a.x1, ty + TH + 14, W, date_text(f).c_str(), FONT_SMALL, 0xB05A20, LV_TEXT_ALIGN_CENTER);
}

// ----------------------------------------------------------------------------------------------- state
// Reads the clock and the readouts; true if anything shown changed.
bool update(Face &f)
{
    const settings::Settings conf = settings::get();
    time_t t = time(nullptr);
    tm now;
    localtime_r(&t, &now);
    const bool valid = timekeep::valid();
    char digits[5] = "----";
    if (valid) {
        const int h = conf.clock_24h ? now.tm_hour : (now.tm_hour + 11) % 12 + 1;
        snprintf(digits, sizeof digits, conf.clock_24h ? "%02d%02d" : "%2d%02d", h, now.tm_min);  // 12 h: " 3:08", dark tube
    }
    std::string temp, hum, next;
    const std::vector<weather::Report> wx = weather::reports();
    if (!wx.empty() && wx[0].valid) {
        char b[48];
        snprintf(b, sizeof b, "%.1f", conf.fahrenheit ? wx[0].temp_c * 9 / 5 + 32.0 : double(wx[0].temp_c));
        temp = b;
        hum = std::to_string(wx[0].humidity);
    }
    if (valid) {
        const int m = timekeep::minutes_to_next(conf.alarms, now.tm_wday, now.tm_hour, now.tm_min);
        if (m >= 0) {
            const int at = (now.tm_hour * 60 + now.tm_min + m) % 1440;
            char b[24];
            snprintf(b, sizeof b, "%02d:%02d", conf.clock_24h ? at / 60 : (at / 60 + 11) % 12 + 1, at % 60);
            next = b;
        }
    }
    const bool changed = conf.clock_skin != f.skin || conf.clock_24h != f.h24 || valid != f.valid || strcmp(digits, f.digits) ||
                         temp != f.temp || hum != f.humidity || next != f.next_alarm || now.tm_mday != f.now.tm_mday;
    if (strcmp(digits, f.digits)) {
        memcpy(f.from, f.digits, sizeof f.from);
        for (int i = 0; i < 4; i++)
            if (digits[i] != f.digits[i]) f.flipped_at[i] = lv_tick_get();
        memcpy(f.digits, digits, sizeof f.digits);
        f.flipping = conf.clock_skin == settings::ClockSkin::Flip;
    }
    f.skin = conf.clock_skin;
    f.h24 = conf.clock_24h;
    f.fahrenheit = conf.fahrenheit;
    f.valid = valid;
    f.pm = now.tm_hour >= 12;
    f.now = now;
    f.temp = temp;
    f.humidity = hum;
    f.next_alarm = next;
    return changed;
}

}  // namespace

lv_obj_t *clock_face(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *o = canvas_obj(parent, w, h);
    auto *f = new Face;
    update(*f);
    memcpy(f->from, f->digits, sizeof f->from);
    lv_obj_set_user_data(o, f);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        const Face &f = *static_cast<Face *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        switch (f.skin) {
        case settings::ClockSkin::Led: draw_led(L, a, f); break;
        case settings::ClockSkin::Lcd: draw_lcd(L, a, f); break;
        case settings::ClockSkin::Flip: draw_flip(L, a, f); break;
        case settings::ClockSkin::Nixie: draw_nixie(L, a, f); break;
        }
    }, LV_EVENT_DRAW_MAIN, nullptr);
    // ponytail: polls every 40 ms (cheap: one localtime + compare); redraws only on a change or during a flip
    f->timer = lv_timer_create([](lv_timer_t *t) {
        lv_obj_t *o = static_cast<lv_obj_t *>(lv_timer_get_user_data(t));
        Face &f = *static_cast<Face *>(lv_obj_get_user_data(o));
        const bool due = lv_tick_elaps(f.checked_at) >= 500;
        if (due) f.checked_at = lv_tick_get();
        if ((due && update(f)) || f.flipping) lv_obj_invalidate(o);
        if (f.flipping) {
            f.flipping = false;
            for (uint32_t at : f.flipped_at) f.flipping |= lv_tick_elaps(at) < FLIP_MS;
            if (!f.flipping) memcpy(f.from, f.digits, sizeof f.from), lv_obj_invalidate(o);
        }
    }, 40, o);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        Face *f = static_cast<Face *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
        lv_timer_delete(f->timer);
        delete f;
    }, LV_EVENT_DELETE, nullptr);
    return o;
}

}  // namespace ui
