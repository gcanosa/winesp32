// Clock faces: the skins of the Clock card (settings.clock_skin), drawn by hand like the rest of the theme.
//   Led:     black panel with a rainbow backlight, rainbow 7-segment digits, weekday column, temperature and date
//   Lcd:     grey reflective LCD with ghost segments: time, AM/PM, temperature, humidity, date, weekday, next alarm
//   Flip:    split-flap cards that flip when a digit changes
//   Nixie:   glass tubes with a mesh anode, ghost numerals and an orange glow
//   Weather: cyan VFD weather station: time, date, conditions and a 3-day forecast for the Home city
//   Analog:  railway-style dial with a sweeping red second hand, next to a tear-off calendar page
//   Ticker:  red LED sign: time, date and weather, exchange rates with their daily change, and the newest
//            headlines scrolling below (needs news feeds)
// Tapping a face cycles its color schemes (settings.clock_palette, one index per skin; the Ticker only takes taps
// on its time and date). A face redraws only when what it shows changes: the flip animation, the second hand's dial and the ticker strip
// are the only parts that redraw more often than once a minute.
#include <cstring>
#include <ctime>

#include "news.h"
#include "rates.h"
#include "settings.h"
#include "timekeep.h"
#include "ui_internal.h"
#include "weather.h"

LV_FONT_DECLARE(font_clock_120)

namespace ui {
namespace {

constexpr uint32_t FLIP_MS = 360, TICKER_STEP_MS = 60;
constexpr int TICKER_PITCH = 4, TICKER_MAX_ITEMS = 12;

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
    weather::Report wx;                      // the city shown; wx.valid false when unknown
    int city = 0;                            // index in weather::reports(), Home = 0
    uint32_t city_at = 0;
    std::vector<rates::Rate> fx;             // Ticker only
    uint32_t wx_rev = ~0u, news_rev = ~0u, fx_rev = ~0u;
    std::string ticker;                      // LED-font text, scrolled one dot column per TICKER_STEP_MS
    int ticker_pos = 0, palette = 0;
    uint32_t ticker_at = 0;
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

// LED skin: the digits and backlight run through five color stops, left to right.
constexpr uint32_t LED_STOPS[][5] = {
    {0xD030FF, 0xFF2A6A, 0xFF7A2A, 0xF4E86A, 0x5AF0B4},  // rainbow, like an RGB wall clock
    {0xFF1A1A, 0xFF4A10, 0xFF8A10, 0xFFC020, 0xFFF080},  // fire
    {0x7A5CFF, 0x3C8CFF, 0x2CC8FF, 0x5AF0F0, 0xD8FFFF},  // ice
    {0x2CFF7A, 0x2CF0C0, 0x2CC8F0, 0x3C8CFF, 0x8A6CFF},  // aurora
    {0xFF2AD0, 0xD030FF, 0x9A4AFF, 0x5A6AFF, 0x2CC8FF},  // synthwave
};
uint32_t rainbow(int palette, float t)
{
    const uint32_t *stops = LED_STOPS[palette % std::size(LED_STOPS)];
    t = std::clamp(t, 0.0f, 1.0f) * 4;
    const int i = std::min(3, int(t));
    return lerp(stops[i], stops[i + 1], t - i);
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
    const auto rainbow = [&f](float t) { return ui::rainbow(f.palette, t); };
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
        text(L, px + 8, py + 8 + i * 25, 44, tr(DAYS[i]).c_str(), FONT_UI, today ? rainbow(0) : lerp(0x050506, rainbow(0), 0.22f));
    }
    const int th = 84, tx = px + 58, ty = py + (ph - th) / 2, tw = seg_width("88:88", th);
    seg(L, tx, ty, th, hhmm(f).c_str(), lerp(0x050506, rainbow(0.3f), 0.08f), [&](int sx) { return rainbow(0.02f + 0.62f * sx / tw); });
    if (!f.h24 && f.valid) text(L, tx, ty - 18, 40, f.pm ? "PM" : "AM", FONT_SMALL, rainbow(0.1f));

    const int rx = tx + tw + 18, rw = px + pw - rx - 6;
    const uint32_t mint = rainbow(1), mint_ghost = lerp(0x050506, mint, 0.08f);
    if (!f.temp.empty()) {
        const int w = seg(L, rx, py + 14, 34, f.temp.c_str(), mint_ghost, [&](int) { return mint; });
        text(L, rx + w + 4, py + 12, 30, f.fahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C", FONT_UI, mint);
    }
    if (!f.next_alarm.empty()) text(L, rx, py + 66, rw, (LV_SYMBOL_BELL " " + f.next_alarm).c_str(), FONT_UI, mint);
    char date[24] = "--.--";
    if (f.valid) {
        const bool dm = language() != 0;  // day first everywhere but English
        snprintf(date, sizeof date, "%d.%02d", dm ? f.now.tm_mday : f.now.tm_mon + 1, dm ? f.now.tm_mon + 1 : f.now.tm_mday);
    }
    seg(L, rx, py + 96, 34, date, mint_ghost, [&](int) { return mint; });
}

struct LcdColors {
    uint32_t top, bottom, ink, ghost, rule;
};
constexpr LcdColors LCD_PALETTES[] = {
    {0xD0D5CA, 0xB9BFB3, 0x1C1F1C, 0xB0B6AA, 0x9AA095},  // grey reflective
    {0xC4DC7A, 0xA8C25C, 0x1A2A0C, 0xAAC26C, 0x90A852},  // green backlight
    {0xF4CA6C, 0xDCAC46, 0x2E1E06, 0xD8B05A, 0xC49A40},  // amber backlight
    {0x2E62D4, 0x1C3C9A, 0xEAF2FF, 0x3C6CD6, 0x6A90E8},  // blue negative: light digits
};

void draw_lcd(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    const LcdColors &c = LCD_PALETTES[f.palette % std::size(LCD_PALETTES)];
    const uint32_t INK = c.ink, GHOST = c.ghost;
    grad(L, a.x1, a.y1, W, H, 0x1A1A1C, 0x0C0C0E, 12);                     // bezel
    const int x = a.x1 + 10, y = a.y1 + 10, w = W - 20, h = H - 20;
    grad(L, x, y, w, h, c.top, c.bottom, 4);                               // reflective LCD
    const auto ink = [INK](int) { return INK; };
    if (!f.h24 && f.valid) text(L, x + 10, y + 14, 30, f.pm ? "PM" : "AM", FONT_UI, INK);
    seg(L, x + 36, y + 18, 88, hhmm(f).c_str(), GHOST, ink);  // 250 px wide: ends 30 px before the readouts
    const int rx = x + w - 130;
    const int tw = seg(L, rx, y + 16, 36, f.temp.empty() ? "--.-" : f.temp.c_str(), GHOST, ink);
    text(L, rx + tw + 3, y + 14, 24, f.fahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C", FONT_UI, INK);
    const int hw = seg(L, rx, y + 70, 36, f.humidity.empty() ? "--" : f.humidity.c_str(), GHOST, ink);
    text(L, rx + hw + 3, y + 90, 24, "%", FONT_UI, INK);
    rect(L, x + 8, y + 136, w - 16, 1, c.rule);                            // printed divider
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

struct FlipColors {
    uint32_t card_top, card_bottom, flap_top, flap_bottom, digit, frame_top, frame_bottom, frame_edge, hinge, text, back;
};
constexpr FlipColors FLIP_PALETTES[] = {
    {0x3C3C3E, 0x222224, 0x48484A, 0x2A2A2C, 0xEDEDED, 0x242426, 0x141416, 0x34343A, 0x5A5A5E, 0x8A8A8E, 0x050505},  // charcoal
    {0xF4F4F0, 0xD6D6D0, 0xFFFFFC, 0xE4E4DE, 0x1A1A1C, 0x2A2A2E, 0x18181A, 0x3A3A40, 0x8A8A90, 0x9A9AA0, 0x050505},  // white
    {0xC8342C, 0x8E1E18, 0xD84038, 0xA02620, 0xFFF4E8, 0x2A1A1A, 0x140C0C, 0x402828, 0x6A4A4A, 0xB07A70, 0x080404},  // red
    {0x2C3858, 0x161E34, 0x384668, 0x1E2842, 0xFFB000, 0x1C2234, 0x0E1220, 0x2E3650, 0x5A6480, 0xB08A40, 0x04050A},  // navy, amber
};

void draw_flip(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    const FlipColors &c = FLIP_PALETTES[f.palette % std::size(FLIP_PALETTES)];
    rect(L, a.x1, a.y1, W, H, c.back);
    constexpr int CW = 96, CH = 150, GAP = 8, MID = 36;
    const int cy = a.y1 + 22, half = CH / 2, split = cy + half;
    grad(L, digit_x(a, 0, CW, GAP, MID) - 12, cy - 12, 4 * CW + 2 * GAP + MID + 24, CH + 24, c.frame_top, c.frame_bottom, 14, c.frame_edge, 1);
    const int fh = lv_font_get_line_height(&font_clock_120), fy = cy + (CH - fh) / 2 - 4;
    for (int i = 0; i < 4; i++) {
        const int x = digit_x(a, i, CW, GAP, MID);
        const char now[2] = {f.digits[i], 0}, old[2] = {f.from[i], 0};
        const float p = f.flipping ? std::min(1.0f, lv_tick_elaps(f.flipped_at[i]) / float(FLIP_MS)) : 1.0f;
        const bool moving = p < 1.0f && f.from[i] != f.digits[i];
        const auto card = [&](int y0, int y1, const char *d, uint32_t top, uint32_t bottom) {
            clipped(L, {x, y0, x + CW - 1, y1 - 1}, [&] {
                grad(L, x, cy, CW, CH, top, bottom, 8);
                text(L, x, fy, CW, d, &font_clock_120, c.digit, LV_TEXT_ALIGN_CENTER);
            });
        };
        card(cy, split, now, c.card_top, c.card_bottom);                      // top half: already the new digit
        card(split, cy + CH, moving && p < 1.0f ? old : now, c.card_top, c.card_bottom);
        if (moving && p < 0.5f) {                                             // old top flap folding down
            const int fh2 = int(half * (1 - 2 * p));
            card(split - fh2, split, old, c.flap_top, c.flap_bottom);
        } else if (moving) {                                                  // new bottom flap landing
            const int fh2 = int(half * (2 * p - 1));
            card(split, split + fh2, now, c.card_top, c.card_bottom);
        }
        rect(L, x, split - 1, CW, 3, 0x000000);                               // the split
        rect(L, x - 3, split - 6, 4, 12, c.hinge, LV_OPA_COVER, 1);            // hinges
        rect(L, x + CW - 1, split - 6, 4, 12, c.hinge, LV_OPA_COVER, 1);
    }
    const int colon_x = digit_x(a, 1, CW, GAP, MID) + CW + (MID - 10) / 2;
    rect(L, colon_x, split - 30, 10, 10, c.digit == 0x1A1A1C ? 0xEDEDED : c.digit, LV_OPA_COVER, 2);  // dark digits: light colon
    rect(L, colon_x, split + 20, 10, 10, c.digit == 0x1A1A1C ? 0xEDEDED : c.digit, LV_OPA_COVER, 2);
    if (!f.h24 && f.valid) text(L, a.x1 + W - 46, cy + CH + 18, 40, f.pm ? "PM" : "AM", FONT_UI, c.text);
    text(L, a.x1, cy + CH + 18, W, date_text(f).c_str(), FONT_UI, c.text, LV_TEXT_ALIGN_CENTER);
}

struct NixieColors {
    uint32_t halo, mid, core, cathode, mesh, dot_glow, dot, text;
};
constexpr NixieColors NIXIE_PALETTES[] = {
    {0xFF3C00, 0xFF7418, 0xFFC888, 0x3A2212, 0x3C2816, 0xFF4A10, 0xFF8A30, 0xB05A20},  // orange neon
    {0x1E78FF, 0x4AA8FF, 0xD8F0FF, 0x12223A, 0x16283C, 0x2A7AFF, 0x6AB8FF, 0x3A7AC0},  // ice blue
    {0x10E040, 0x40FF70, 0xC8FFD8, 0x123A1E, 0x163C22, 0x20E050, 0x60FF90, 0x30A050},  // green
    {0xA030FF, 0xC060FF, 0xF0D8FF, 0x2A1A3A, 0x2C1C3C, 0xB040FF, 0xD080FF, 0x8A50C0},  // violet
};

void draw_nixie(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    const NixieColors &c = NIXIE_PALETTES[f.palette % std::size(NIXIE_PALETTES)];
    grad(L, a.x1, a.y1, W, H, 0x030303, 0x0B0705);
    constexpr int TW = 92, TH = 186, GAP = 10, MID = 40;
    const int ty = a.y1 + 8, fh = lv_font_get_line_height(&font_clock_120), fy = ty + 34 + (TH - 74 - fh) / 2;
    for (int i = 0; i < 4; i++) {
        const int x = digit_x(a, i, TW, GAP, MID);
        grad(L, x, ty, TW, TH, 0x16120F, 0x0A0806, 34, 0x3E3730, 2);      // glass envelope
        rect(L, x + 10, ty + 24, 3, TH - 60, 0x8A8078, LV_OPA_20, 1);         // reflection
        rect(L, x + TW / 2 - 1, ty - 6, 3, 8, 0x5A5046);                       // tip
        for (int gx = x + 16; gx < x + TW - 14; gx += 7) rect(L, gx, ty + 30, 1, TH - 76, c.mesh, LV_OPA_60);  // mesh
        for (int gy = ty + 30; gy < ty + TH - 46; gy += 7) rect(L, x + 16, gy, TW - 30, 1, c.mesh, LV_OPA_60);
        for (char d = '0'; d <= '9'; d++) {                                   // the cold cathodes behind
            const char g[2] = {d, 0};
            text(L, x, fy, TW, g, &font_clock_120, c.cathode, LV_TEXT_ALIGN_CENTER, LV_OPA_40);
        }
        const char lit[2] = {f.digits[i], 0};
        static constexpr int8_t HALO[][2] = {{-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-2, -2}, {2, 2}, {-2, 2}, {2, -2}};
        for (const auto &o : HALO) text(L, x + o[0], fy + o[1], TW, lit, &font_clock_120, c.halo, LV_TEXT_ALIGN_CENTER, LV_OPA_30);
        for (int o = -1; o <= 1; o += 2) {
            text(L, x + o, fy, TW, lit, &font_clock_120, c.mid, LV_TEXT_ALIGN_CENTER, LV_OPA_70);
            text(L, x, fy + o, TW, lit, &font_clock_120, c.mid, LV_TEXT_ALIGN_CENTER, LV_OPA_70);
        }
        text(L, x, fy, TW, lit, &font_clock_120, c.core, LV_TEXT_ALIGN_CENTER);
        grad(L, x - 4, ty + TH - 22, TW + 8, 26, 0x1E1E20, 0x0A0A0B, 4, 0x2E2E32, 1);  // socket
    }
    const int cx = digit_x(a, 1, TW, GAP, MID) + TW + (MID - 10) / 2, cy = ty + TH / 2;
    for (int y : {cy - 26, cy + 14}) {  // neon dots
        rect(L, cx - 4, y - 4, 18, 18, c.dot_glow, LV_OPA_30, 9);
        rect(L, cx, y, 10, 10, c.dot, LV_OPA_COVER, 5);
    }
    rect(L, a.x1 + 8, ty + TH + 6, W - 16, 3, 0x2C2620);                       // base rail
    if (!f.h24 && f.valid) text(L, a.x1 + W - 46, ty + TH + 14, 40, f.pm ? "PM" : "AM", FONT_SMALL, c.text);
    text(L, a.x1, ty + TH + 14, W, date_text(f).c_str(), FONT_SMALL, c.text, LV_TEXT_ALIGN_CENTER);
}

// ------------------------------------------------------------------------------------- shared by the new skins
float temp_unit(const Face &f, float c) { return f.fahrenheit ? c * 9 / 5 + 32 : c; }
const char *deg(const Face &f) { return f.fahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C"; }

// Text with a soft halo, for glowing displays.
void glow_text(lv_layer_t *L, int x, int y, int w, const char *s, const lv_font_t *font, uint32_t color,
               lv_text_align_t align = LV_TEXT_ALIGN_LEFT)
{
    static constexpr int8_t O[][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (const auto &o : O) text(L, x + o[0], y + o[1], w, s, font, color, align, LV_OPA_20);
    text(L, x, y, w, s, font, color, align);
}

// 7-segment text whose lit segments glow.
int glow_seg(lv_layer_t *L, int x, int y, int h, const char *s, uint32_t lit, uint32_t ghost)
{
    art::seg7(s, h, [&](int sx, int sy, int w, int sh, bool on) {
        if (on) rect(L, x + sx - 3, y + sy - 3, w + 6, sh + 6, lit, LV_OPA_10, 3);
    });
    return seg(L, x, y, h, s, ghost, [&](int) { return lit; });
}

// A 16x16 weather sprite at `scale`, tinted to one display color by brightness (runs of equal pixels merged).
void icon(lv_layer_t *L, int x, int y, int scale, art::Icon which, uint32_t dark, uint32_t bright)
{
    uint32_t px[16][16];
    art::sprite(which, px);
    for (int r = 0; r < 16; r++)
        for (int c = 0; c < 16;) {
            const uint32_t v = px[r][c];
            int n = 1;
            while (c + n < 16 && px[r][c + n] == v) n++;
            if (v) {
                const float lum = (0.30f * (v >> 16) + 0.59f * (v >> 8 & 0xFF) + 0.11f * (v & 0xFF)) / 255;
                fill(L, x + c * scale, y + r * scale, n * scale, scale, lerp(dark, bright, 0.35f + 0.65f * lum));
            }
            c += n;
        }
}

std::string two(int v)
{
    char b[16];
    snprintf(b, sizeof b, "%02d", v);
    return b;
}

constexpr const char *SHORT_DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
constexpr const char *LONG_DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
constexpr const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// -------------------------------------------------------------------------------------------- weather VFD
struct VfdColors {
    uint32_t lit, dim, ghost, glass_top, glass_bottom;
};
constexpr VfdColors VFD_PALETTES[] = {
    {0x6CF8E6, 0x38A497, 0x0E2926, 0x08191B, 0x020807},  // cyan
    {0x6CFF8A, 0x3AA858, 0x0E2A16, 0x08190C, 0x020804},  // green
    {0xFFC048, 0xB08030, 0x2E200A, 0x1B1408, 0x080502},  // amber
    {0x7AB8FF, 0x4070B0, 0x0E1A2E, 0x080F1C, 0x020408},  // blue
};

void draw_weather(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const VfdColors &c = VFD_PALETTES[f.palette % std::size(VFD_PALETTES)];
    const uint32_t LIT = c.lit, DIM = c.dim, GHOST = c.ghost;
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    grad(L, a.x1, a.y1, W, H, 0x22222A, 0x0C0C10, 10, 0x34343E, 1);  // bezel
    const int x = a.x1 + 8, y = a.y1 + 8, w = W - 16, h = H - 16;
    grad(L, x, y, w, h, c.glass_top, c.glass_bottom, 6);              // glass

    const int tw = glow_seg(L, x + 14, y + 12, 70, hhmm(f).c_str(), LIT, GHOST);
    if (!f.h24 && f.valid) glow_text(L, x + 20 + tw, y + 12, 30, f.pm ? "PM" : "AM", FONT_UI, LIT);
    std::string date = "--- -- ---";  // no year: the glowing 16 px font fits "WED 24 SEP" and no more
    if (f.valid) date = tr(SHORT_DAYS[f.now.tm_wday]) + " " + two(f.now.tm_mday) + " " + upper(tr(MONTHS[f.now.tm_mon]));
    glow_text(L, x + 14, y + 92, 230, date.c_str(), FONT_BIG, LIT);

    const int rx = x + 254, rw = x + w - rx - 8;
    char b[64];
    if (f.wx.valid) {
        const art::Wmo cond = art::wmo(f.wx.code, f.wx.day);
        icon(L, rx, y + 10, 3, cond.icon, GHOST, LIT);
        snprintf(b, sizeof b, "%.1f", double(temp_unit(f, f.wx.temp_c)));
        const int sw = glow_seg(L, rx + 58, y + 16, 38, b, LIT, GHOST);
        glow_text(L, rx + 62 + sw, y + 14, 30, deg(f), FONT_UI, LIT);
        text(L, rx, y + 66, rw, tr(cond.label).c_str(), FONT_UI, LIT);
        snprintf(b, sizeof b, "%s %.0f%s   %s %d%%", tr("FEELS").c_str(), double(temp_unit(f, f.wx.feels_c)), deg(f),
                 tr("HUM").c_str(), f.wx.humidity);
        text(L, rx, y + 84, rw, b, FONT_UI, DIM);
    } else {
        glow_text(L, rx, y + 36, rw, tr("NO WEATHER YET").c_str(), FONT_UI, DIM);
    }

    for (int dx = 8; dx < w - 8; dx += 5) rect(L, x + dx, y + 116, 3, 1, DIM, LV_OPA_50);  // dotted rule
    const int cols = std::min(3, int(app::FORECAST_DAYS)), cw = (w - 16) / cols;
    for (int i = 0; f.wx.valid && i < cols; i++) {
        const weather::Day &d = f.wx.days[i];
        const int cx = x + 8 + i * cw;
        icon(L, cx + 6, y + 126, 2, art::wmo(d.code, true).icon, GHOST, LIT);
        glow_text(L, cx + 46, y + 126, cw - 46, tr(d.dow).c_str(), FONT_BIG, LIT);
        snprintf(b, sizeof b, "%.0f\xC2\xB0", double(temp_unit(f, d.hi_c)));
        text(L, cx + 46, y + 145, 40, b, FONT_UI, LIT);
        snprintf(b, sizeof b, "%.0f\xC2\xB0", double(temp_unit(f, d.lo_c)));
        text(L, cx + 86, y + 145, 40, b, FONT_UI, DIM);
    }
    const int by = y + h - 24;
    if (!f.next_alarm.empty()) text(L, x + 14, by, 120, (LV_SYMBOL_BELL "  " + f.next_alarm).c_str(), FONT_UI, DIM);
    if (f.wx.valid) {
        if (f.fahrenheit) snprintf(b, sizeof b, "%s %d mph", tr("WIND").c_str(), int(std::lround(f.wx.wind_kmh * 0.621f)));
        else snprintf(b, sizeof b, "%s %d km/h", tr("WIND").c_str(), int(std::lround(f.wx.wind_kmh)));
        text(L, x, by, w - 14, b, FONT_UI, DIM, LV_TEXT_ALIGN_RIGHT);
        text(L, x, by, w, upper(f.wx.name).c_str(), FONT_UI, DIM, LV_TEXT_ALIGN_CENTER);
    }
}

// ------------------------------------------------------------------------------------- analog + calendar
struct Dial {
    int cx, cy, r;
};
Dial dial(const lv_area_t &a)
{
    const int r = (lv_area_get_height(&a) - 20) / 2;
    return {a.x1 + 14 + r + 6, a.y1 + lv_area_get_height(&a) / 2, r};
}
lv_area_t dial_box(const lv_area_t &a)  // what the second hand dirties (its shadow included)
{
    const Dial d = dial(a);
    return {d.cx - d.r - 8, d.cy - d.r - 8, d.cx + d.r + 12, d.cy + d.r + 12};
}

void line(lv_layer_t *L, float x1, float y1, float x2, float y2, int width, uint32_t color, lv_opa_t opa = LV_OPA_COVER)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    const auto v = [](float f) { return lv_value_precise_t(std::lround(f)); };  // integer unless LV_USE_FLOAT
    d.p1 = {v(x1), v(y1)};
    d.p2 = {v(x2), v(y2)};
    d.width = width;
    d.color = rgb(color);
    d.opa = opa;
    lv_draw_line(L, &d);
}

void circle(lv_layer_t *L, int cx, int cy, int r, uint32_t top, uint32_t bottom, uint32_t border = 0, int bw = 0)
{
    grad(L, cx - r, cy - r, 2 * r + 1, 2 * r + 1, top, bottom, LV_RADIUS_CIRCLE, border, bw);
}

struct AnalogColors {
    uint32_t dial_top, dial_bottom, ink, logo, second, second_dark, page_top, page_bottom;
};
constexpr AnalogColors ANALOG_PALETTES[] = {
    {0xFBF8EE, 0xE2DAC4, 0x1C1C20, 0x8A8478, 0xE0303A, 0xB01820, 0xE0443A, 0xA8201A},  // cream, red calendar
    {0x2A2A30, 0x101014, 0xF0F0EC, 0x8A8A90, 0xFFB000, 0xC08000, 0x3A3A44, 0x1E1E26},  // black, amber hand
    {0x1E2C4C, 0x0E1630, 0xE8ECF4, 0x8A9AC0, 0xFF5040, 0xC02818, 0x2A5CC8, 0x1C3C90},  // navy
    {0xFBF8EE, 0xE2DAC4, 0x1C1C20, 0x8A8478, 0x2A9A4A, 0x1A6A30, 0x3AAA5A, 0x1E7A3A},  // cream, green calendar
};

void draw_analog(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    const AnalogColors &c = ANALOG_PALETTES[f.palette % std::size(ANALOG_PALETTES)];
    grad(L, a.x1, a.y1, W, H, 0x1C1C28, 0x0A0A10);
    const Dial d = dial(a);
    circle(L, d.cx + 3, d.cy + 5, d.r + 7, 0x000000, 0x000000);       // drop shadow
    circle(L, d.cx, d.cy, d.r + 7, 0x6A6A84, 0x16161E, 0x06060A, 1);  // steel bezel
    circle(L, d.cx, d.cy, d.r + 1, 0x0C0C10, 0x24242E);
    circle(L, d.cx, d.cy, d.r, c.dial_top, c.dial_bottom);           // dial
    for (int i = 0; i < 60; i++) {
        const float t = i * 3.14159265f / 30, sx = std::sin(t), cy = -std::cos(t);
        const bool hour = i % 5 == 0;
        const float r1 = d.r - 6, r0 = r1 - (hour ? 20 : 6);
        line(L, d.cx + sx * r0, d.cy + cy * r0, d.cx + sx * r1, d.cy + cy * r1, hour ? 6 : 2, c.ink);
    }
    text(L, d.cx - 60, d.cy - d.r / 2 - 4, 120, "WINESP", FONT_SMALL, c.logo, LV_TEXT_ALIGN_CENTER);
    text(L, d.cx - 60, d.cy + d.r / 3, 120, "ESP32-S3", FONT_SMALL, c.logo, LV_TEXT_ALIGN_CENTER);
    if (f.valid) {
        const float hr = (f.now.tm_hour % 12 + f.now.tm_min / 60.0f) * 30, mn = (f.now.tm_min + f.now.tm_sec / 60.0f) * 6,
                    sc = f.now.tm_sec * 6.0f;
        const auto hand = [&](float deg, float len, float back, int width, uint32_t color, int shadow) {
            const float t = deg * 3.14159265f / 180, sx = std::sin(t), cy = -std::cos(t);
            for (int s : {shadow, 0})
                line(L, d.cx - sx * back + s, d.cy - cy * back + s + s / 2, d.cx + sx * len + s, d.cy + cy * len + s + s / 2, width,
                     s ? 0x000000 : color, s ? LV_OPA_30 : LV_OPA_COVER);
        };
        hand(hr, d.r * 0.55f, d.r * 0.14f, 10, c.ink, 3);
        hand(mn, d.r * 0.86f, d.r * 0.16f, 7, c.ink, 4);
        hand(sc, d.r * 0.70f, d.r * 0.24f, 2, c.second, 5);
        const float t = sc * 3.14159265f / 180;
        const int bx = d.cx + int(std::sin(t) * d.r * 0.62f), by = d.cy - int(std::cos(t) * d.r * 0.62f);
        circle(L, bx, by, 8, c.second, c.second_dark);  // railway-clock lollipop
        circle(L, d.cx, d.cy, 6, c.second, c.second_dark);
        circle(L, d.cx, d.cy, 2, c.ink, c.ink);
    } else {
        text(L, d.cx - 50, d.cy + 14, 100, "--:--", FONT_BIG, c.logo, LV_TEXT_ALIGN_CENTER);
    }

    // Tear-off calendar page.
    const int px = d.cx + d.r + 30, pw = a.x2 - 12 - px, py = a.y1 + 16, ph = H - 30;
    rect(L, px + 4, py + 6, pw, ph, 0x000000, LV_OPA_40, 8);
    grad(L, px, py, pw, ph, 0xFFFFFF, 0xE9E5DA, 8);
    grad(L, px, py, pw, 50, c.page_top, c.page_bottom, 8);
    rect(L, px, py + 30, pw, 20, c.page_bottom);
    for (int s = 0; s < 3; s++) rect(L, px, py + ph - 3 - 3 * s, pw, 1, 0xC8C2B4);  // the pages below
    for (int k : {1, 3}) rect(L, px + pw * k / 4 - 4, py - 8, 8, 20, 0x2C2C34, LV_OPA_COVER, 4);  // binder rings
    const std::string month = f.valid ? upper(tr(MONTHS[f.now.tm_mon])) + " " + std::to_string(f.now.tm_year + 1900) : "---";
    text(L, px, py + 18, pw, month.c_str(), FONT_BIG, 0xFFFFFF, LV_TEXT_ALIGN_CENTER);
    const int fh = lv_font_get_line_height(&font_clock_120);
    text(L, px, py + 50 + (ph - 50 - 34 - fh) / 2, pw, f.valid ? std::to_string(f.now.tm_mday).c_str() : "--", &font_clock_120,
         0x1C1C22, LV_TEXT_ALIGN_CENTER);
    if (f.valid) text(L, px, py + ph - 32, pw, upper(tr(LONG_DAYS[f.now.tm_wday])).c_str(), FONT_BIG, c.page_bottom, LV_TEXT_ALIGN_CENTER);
}

// ---------------------------------------------------------------------------------------------- LED ticker
// Color sets, cycled by tapping the time: `lit` for the LEDs, `accent` for the text.
// Bright on black, and the accent always contrasts with the LEDs.
struct Palette {
    uint32_t lit, accent;
};
constexpr Palette TICKER_PALETTES[] = {
    {0xFF3A1E, 0xFFA030},  // red LEDs, amber text
    {0xFFB000, 0xFFF0B0},  // amber, cream
    {0x2BFF6A, 0xFFD040},  // phosphor green, gold
    {0x3CF0FF, 0xFFFFFF},  // ice cyan, white
    {0x4A90FF, 0xFFB000},  // electric blue, amber
    {0xFF3CC8, 0x5CF8E6},  // hot pink, aqua
    {0xB070FF, 0xC8FF3C},  // violet, lime
    {0xF4F4F0, 0xFF4A3A},  // white, red
};
const Palette &ticker_palette(const Face &f) { return TICKER_PALETTES[f.palette % std::size(TICKER_PALETTES)]; }
lv_area_t ticker_tap_zone(const lv_area_t &a) { return {a.x1, a.y1, a.x2, a.y1 + 96}; }  // time and date

lv_area_t ticker_strip(const lv_area_t &a) { return {a.x1 + 8, a.y2 - 8 - 44, a.x2 - 8, a.y2 - 8}; }

void draw_ticker(lv_layer_t *L, const lv_area_t &a, const Face &f)
{
    const Palette &p = ticker_palette(f);
    const uint32_t LIT = p.lit, GHOST = lerp(0, p.lit, 0.16f), AMBER = p.accent, AMBER_DIM = lerp(0, p.accent, 0.62f);
    const uint32_t EDGE = lerp(0, p.lit, 0.24f), TILE_TOP = lerp(0x0C0C0E, p.lit, 0.07f), BACK = lerp(0x0E0E12, p.lit, 0.04f);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    grad(L, a.x1, a.y1, W, H, BACK, 0x060608);
    const int x = a.x1 + 16, y = a.y1 + 14;
    const int tw = glow_seg(L, x, y, 76, hhmm(f).c_str(), LIT, GHOST);
    const int rx = x + tw + 24, rw = a.x2 - 12 - rx;
    if (!f.h24 && f.valid) text(L, rx, y - 2, 40, f.pm ? "PM" : "AM", FONT_UI, LIT);
    glow_text(L, rx, y + 16, rw, date_text(f).c_str(), FONT_BIG, AMBER);
    char b[64];
    if (f.wx.valid) {
        snprintf(b, sizeof b, "%.1f%s  %s", double(temp_unit(f, f.wx.temp_c)), deg(f), tr(art::wmo(f.wx.code, f.wx.day).label).c_str());
        text(L, rx, y + 42, rw, b, FONT_UI, AMBER);
    }
    if (!f.next_alarm.empty()) text(L, rx, y + 62, rw, (LV_SYMBOL_BELL "  " + f.next_alarm).c_str(), FONT_UI, AMBER_DIM);

    // Exchange rates: flags, rate, and the change since the previous business day (green up, red down).
    const int n = int(f.fx.size()), gap = 6, ty = a.y1 + 100, th = 50;
    for (int i = 0; i < n; i++) {
        const rates::Rate &r = f.fx[i];
        const int tw = (W - 16 - gap * (n - 1)) / n, tx = a.x1 + 8 + i * (tw + gap);
        grad(L, tx, ty, tw, th, TILE_TOP, 0x0A0A0C, 4, EDGE, 1);
        int fx = tx + 6;
        for (const char *code : {r.from, r.to}) {
            if (const Country *c = country(code)) {
                flag_runs(*c, [&](int px, int py, int len, uint32_t rgb) { fill(L, fx + px, ty + 5 + py, len, 1, rgb); });
                fx += c->flag_w + 3;
            }
        }
        text(L, fx + 1, ty + 7, tw - (fx - tx) - 4, tr(r.label).c_str(), FONT_SMALL, AMBER_DIM);
        char v[32] = "--";
        if (r.valid) snprintf(v, sizeof v, "%.*f", r.decimals, r.value);
        glow_seg(L, tx + 7, ty + 27, 17, v, r.valid ? AMBER : GHOST, GHOST);
        if (r.valid && r.prev > 0) {
            const double pct = (r.value - r.prev) / r.prev * 100;
            const bool flat = std::fabs(pct) < 0.005;
            const uint32_t color = flat ? 0x9A8A80 : pct > 0 ? 0x3CF060 : 0xFF4A40;
            char c[32];
            snprintf(c, sizeof c, "%s %.2f%%", flat ? "=" : pct > 0 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, std::fabs(pct));
            text(L, tx, ty + 29, tw - 7, c, FONT_UI, color, LV_TEXT_ALIGN_RIGHT);
        }
    }

    const lv_area_t s = ticker_strip(a);
    text(L, s.x1 + 2, s.y1 - 18, 200, (LV_SYMBOL_LIST "  " + tr("LATEST NEWS")).c_str(), FONT_SMALL, AMBER_DIM);
    grad(L, s.x1, s.y1, lv_area_get_width(&s), lv_area_get_height(&s), 0x0A0A0C, 0x040405, 4, EDGE, 1);
    const int cols = (lv_area_get_width(&s) - 12) / TICKER_PITCH, x0 = s.x1 + 6, y0 = s.y1 + (lv_area_get_height(&s) - 7 * TICKER_PITCH) / 2;
    for (int r = 0; r < 7; r++) rect(L, x0, y0 + r * TICKER_PITCH, cols * TICKER_PITCH - 1, TICKER_PITCH - 1, GHOST);  // unlit rows
    const int total = int(f.ticker.size()) * 6;
    for (int c = 0; total && c < cols; c++) {
        const int g = (f.ticker_pos + c) % total;
        if (g % 6 == 5) continue;  // the gap between characters
        const uint8_t bits = art::led_glyph(f.ticker[g / 6])[g % 6];
        for (int r = 0; r < 7; r++)
            if (bits >> r & 1) rect(L, x0 + c * TICKER_PITCH, y0 + r * TICKER_PITCH, TICKER_PITCH - 1, TICKER_PITCH - 1, LIT);
    }
}

std::string ticker_text()
{
    std::string out;
    const std::vector<news::Item> items = news::items();
    for (int i = 0; i < std::min(int(items.size()), TICKER_MAX_ITEMS); i++)
        out += (items[i].source.empty() ? "" : items[i].source + ": ") + items[i].title + "   +++   ";
    if (out.empty()) out = tr("WAITING FOR HEADLINES") + "...   ";
    return art::led_text(out);
}

int palette_count(settings::ClockSkin skin)
{
    switch (skin) {
    case settings::ClockSkin::Led: return int(std::size(LED_STOPS));
    case settings::ClockSkin::Lcd: return int(std::size(LCD_PALETTES));
    case settings::ClockSkin::Flip: return int(std::size(FLIP_PALETTES));
    case settings::ClockSkin::Nixie: return int(std::size(NIXIE_PALETTES));
    case settings::ClockSkin::Weather: return int(std::size(VFD_PALETTES));
    case settings::ClockSkin::Analog: return int(std::size(ANALOG_PALETTES));
    case settings::ClockSkin::Ticker: return int(std::size(TICKER_PALETTES));
    }
    return 1;
}

// ----------------------------------------------------------------------------------------------- state
// Reads the clock and the readouts; true if anything shown changed.
bool update(Face &f)
{
    const settings::Settings &conf = ui::conf();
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
    static std::vector<weather::Report> wx;  // copied again only when the forecasts changed
    static uint32_t wx_seen = weather::revision() - 1;
    if (const uint32_t now_rev = weather::revision(); now_rev != wx_seen) wx_seen = now_rev, wx = weather::reports();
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
    settings::ClockSkin skin = conf.clock_skin;
    if (skin == settings::ClockSkin::Ticker && conf.news_feeds.empty()) skin = settings::ClockSkin::Weather;  // nothing to show
    const uint32_t wx_rev = weather::revision();
    // Weather face: with several cities, each with a forecast gets CLOCK_CITY_S seconds in turn
    int city = f.city < int(wx.size()) ? f.city : 0;
    if (skin == settings::ClockSkin::Weather && wx.size() > 1 && lv_tick_elaps(f.city_at) >= uint32_t(app::CLOCK_CITY_S) * 1000) {
        f.city_at = lv_tick_get();
        for (size_t k = 1; k <= wx.size(); k++)
            if (wx[(city + k) % wx.size()].valid) {
                city = int((city + k) % wx.size());
                break;
            }
    }
    const bool wx_changed = wx_rev != f.wx_rev || city != f.city;
    if (wx_changed) {
        f.wx_rev = wx_rev;
        f.city = city;
        f.wx = wx.empty() ? weather::Report{} : wx[city];
    }
    bool fx_changed = false;
    if (skin == settings::ClockSkin::Ticker && rates::revision() != f.fx_rev) {
        f.fx_rev = rates::revision();
        f.fx = rates::rates();
        fx_changed = true;
    }
    if (skin == settings::ClockSkin::Ticker && news::revision() != f.news_rev) {
        f.news_rev = news::revision();
        f.ticker = ticker_text();
    }
    const bool changed = skin != f.skin || wx_changed || fx_changed || conf.clock_palette[int(skin)] != f.palette || conf.fahrenheit != f.fahrenheit || conf.clock_24h != f.h24 || valid != f.valid || strcmp(digits, f.digits) ||
                         temp != f.temp || hum != f.humidity || next != f.next_alarm || now.tm_mday != f.now.tm_mday;
    if (strcmp(digits, f.digits)) {
        memcpy(f.from, f.digits, sizeof f.from);
        for (int i = 0; i < 4; i++)
            if (digits[i] != f.digits[i]) f.flipped_at[i] = lv_tick_get();
        memcpy(f.digits, digits, sizeof f.digits);
        f.flipping = skin == settings::ClockSkin::Flip;
    }
    f.skin = skin;
    f.h24 = conf.clock_24h;
    f.palette = conf.clock_palette[int(skin)];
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
        case settings::ClockSkin::Weather: draw_weather(L, a, f); break;
        case settings::ClockSkin::Analog: draw_analog(L, a, f); break;
        case settings::ClockSkin::Ticker: draw_ticker(L, a, f); break;
        }
    }, LV_EVENT_DRAW_MAIN, nullptr);
    // ponytail: polls every 40 ms (cheap: one localtime + compare); redraws only on a change or during a flip
    f->timer = lv_timer_create([](lv_timer_t *t) {
        lv_obj_t *o = static_cast<lv_obj_t *>(lv_timer_get_user_data(t));
        if (screen_blank() || !lv_obj_is_visible(o)) return;  // the card's face lives on while another card shows
        Face &f = *static_cast<Face *>(lv_obj_get_user_data(o));
        const bool due = lv_tick_elaps(f.checked_at) >= 500;
        if (due) f.checked_at = lv_tick_get();
        if ((due && update(f)) || f.flipping) lv_obj_invalidate(o);
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        if (f.skin == settings::ClockSkin::Analog) {  // the second hand: just the dial, on the second
            const time_t now = time(nullptr);
            if (now % 60 != f.now.tm_sec) {
                localtime_r(&now, &f.now);
                const lv_area_t box = dial_box(a);
                lv_obj_invalidate_area(o, &box);
            }
        }
        if (f.skin == settings::ClockSkin::Ticker && lv_tick_elaps(f.ticker_at) >= TICKER_STEP_MS) {
            f.ticker_at = lv_tick_get();
            f.ticker_pos = f.ticker.empty() ? 0 : (f.ticker_pos + 1) % (int(f.ticker.size()) * 6);
            const lv_area_t strip = ticker_strip(a);
            lv_obj_invalidate_area(o, &strip);
        }
        if (f.flipping) {
            f.flipping = false;
            for (uint32_t at : f.flipped_at) f.flipping |= lv_tick_elaps(at) < FLIP_MS;
            if (!f.flipping) memcpy(f.from, f.digits, sizeof f.from), lv_obj_invalidate(o);
        }
    }, 40, o);
    lv_obj_set_clickable(o, true);  // a tap moves to the next color scheme (the Ticker: on its time or date only)
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        Face &f = *static_cast<Face *>(lv_obj_get_user_data(o));
        lv_point_t p;
        lv_indev_get_point(lv_indev_active(), &p);
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        const lv_area_t zone = ticker_tap_zone(a);
        const bool inside = p.x >= zone.x1 && p.x <= zone.x2 && p.y >= zone.y1 && p.y <= zone.y2;
        if (f.skin == settings::ClockSkin::Ticker && !inside) return;
        f.palette = (f.palette + 1) % palette_count(f.skin);
        settings::update([skin = int(f.skin), n = f.palette](settings::Settings &s) { s.clock_palette[skin] = n; });
        lv_obj_invalidate(o);
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        Face *f = static_cast<Face *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
        lv_timer_delete(f->timer);
        delete f;
    }, LV_EVENT_DELETE, nullptr);
    return o;
}

}  // namespace ui
