// About (CFG > ABOUT): an animated storm badge (rain, and lightning that strikes at random with a sky flash), the app
// name, firmware version, description and credits, a QR code of the repository, and the credits scrolling on an LED
// strip. Both animations redraw only their own area.
#include <cstdlib>
#include <cstring>
#include <string>

#include "esp_app_desc.h"
#include "ui_internal.h"

namespace ui {
namespace {

constexpr int BADGE = 132, STRIP_H = 30, PITCH = 3;
lv_obj_t *s_badge, *s_strip;
lv_timer_t *s_timer;
uint32_t s_t0, s_next_strike, s_strike_at;
int s_bolt;  // which bolt shape strikes
std::string s_ticker;
int s_ticker_pos;

void rect(lv_layer_t *L, int x, int y, int w, int h, uint32_t c, lv_opa_t opa = LV_OPA_COVER, int radius = 0)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = rgb(c);
    d.bg_opa = opa;
    d.radius = radius;
    const lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(L, &d, &a);
}

void line(lv_layer_t *L, int x1, int y1, int x2, int y2, int width, uint32_t c, lv_opa_t opa)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1 = {lv_value_precise_t(x1), lv_value_precise_t(y1)};
    d.p2 = {lv_value_precise_t(x2), lv_value_precise_t(y2)};
    d.width = width;
    d.color = rgb(c);
    d.opa = opa;
    d.round_start = d.round_end = 1;
    lv_draw_line(L, &d);
}

// Brightness of the current strike, 0..255: a flicker (flash, dark, longer flash, fade).
int strike_level()
{
    const uint32_t t = lv_tick_elaps(s_strike_at);
    if (t < 60) return 255;
    if (t < 110) return 40;
    if (t < 230) return 255;
    if (t < 600) return 255 * int(600 - t) / 370;
    return 0;
}

void draw_badge(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x = a.x1, y = a.y1, s = BADGE;
    const int flash = strike_level();
    // App-icon tile: black edge, steel bevel, night sky that lights up with the strike.
    rect(L, x, y, s, s, 0x06060A, LV_OPA_COVER, 22);
    rect(L, x + 2, y + 2, s - 4, s - 4, 0x7A7AA0, LV_OPA_COVER, 20);
    rect(L, x + 4, y + 4, s - 8, s - 8, 0x191926, LV_OPA_COVER, 18);
    const uint32_t sky = lerp(0x0C0C24, 0x5A5A9A, flash / 255.0f);
    rect(L, x + 6, y + 6, s - 12, s - 12, sky, LV_OPA_COVER, 16);

    // Rain: slanted streaks moving down-left, wrapping inside the tile, behind the cloud.
    const uint32_t t = lv_tick_elaps(s_t0);
    for (int i = 0; i < 14; i++) {
        const int col = (i * 37) % (s - 30), speed = 90 + (i * 23) % 60;
        const int dy = int((t * speed / 1000 + i * 41) % (s - 40));
        const int rx = x + 18 + (col + s - dy / 3) % (s - 30), ry = y + 40 + dy;
        line(L, rx, ry, rx - 3, ry + 8, 2, 0x3FA9FF, LV_OPA_70);
    }

    // Lightning: a glow, then the bolt, while the strike lasts.
    if (flash > 0) {
        static constexpr int8_t BOLTS[2][5][2] = {{{6, 0}, {-10, 26}, {4, 26}, {-8, 56}, {-8, 56}},
                                                   {{-4, 0}, {12, 22}, {-2, 24}, {14, 52}, {14, 52}}};
        const int bx = x + s / 2 + (s_bolt ? -14 : 10), by = y + 58;
        const auto bolt = [&](int w, uint32_t c, lv_opa_t opa) {
            for (int k = 0; k < 3; k++)
                line(L, bx + BOLTS[s_bolt][k][0], by + BOLTS[s_bolt][k][1], bx + BOLTS[s_bolt][k + 1][0], by + BOLTS[s_bolt][k + 1][1], w, c, opa);
        };
        bolt(12, 0xFFE600, lv_opa_t(flash * 30 / 255));
        bolt(7, 0xFFF08A, lv_opa_t(flash * 90 / 255));
        bolt(3, 0xFFFFFF, lv_opa_t(flash));
    }

    // Storm cloud: overlapping discs, lit from below by the strike.
    const uint32_t top = lerp(0x5A5A7A, 0xE8ECF4, flash / 255.0f), under = lerp(0x2A2A40, 0xB8C0D0, flash / 255.0f);
    static constexpr int16_t DISCS[][3] = {{38, 52, 18}, {58, 40, 24}, {84, 46, 20}, {100, 56, 14}, {30, 62, 12}};
    for (const auto &d : DISCS) rect(L, x + d[0] - d[2], y + d[1] - d[2] + 3, 2 * d[2], 2 * d[2], under, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    for (const auto &d : DISCS) rect(L, x + d[0] - d[2], y + d[1] - d[2], 2 * d[2], 2 * d[2] - 3, top, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    rect(L, x + 22, y + 58, 88, 12, under, LV_OPA_COVER, 6);
}

void draw_strip(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), cols = (W - 8) / PITCH, x0 = a.x1 + 4, y0 = a.y1 + (STRIP_H - 7 * PITCH) / 2;
    rect(L, a.x1, a.y1, W, STRIP_H, 0x050508);
    for (int r = 0; r < 7; r++) rect(L, x0, y0 + r * PITCH, cols * PITCH - 1, PITCH - 1, 0x0A1E10);  // unlit LEDs
    const int total = int(s_ticker.size()) * 6;
    for (int c = 0; total && c < cols; c++) {
        const int g = (s_ticker_pos + c) % total;
        if (g % 6 == 5) continue;
        const uint8_t bits = art::led_glyph(s_ticker[g / 6])[g % 6];
        for (int r = 0; r < 7; r++)
            if (bits >> r & 1) rect(L, x0 + c * PITCH, y0 + r * PITCH, PITCH - 1, PITCH - 1, GREEN);
    }
}

void tick(lv_timer_t *)
{
    if (!s_badge) return;
    if (lv_tick_elaps(s_t0) >= s_next_strike) {  // the next strike in 1.5 to 4.5 s
        s_strike_at = lv_tick_get();
        s_next_strike = lv_tick_elaps(s_t0) + 1500 + uint32_t(rand() % 3000);
        s_bolt = rand() % 2;
    }
    lv_obj_invalidate(s_badge);
    if (!s_ticker.empty()) s_ticker_pos = (s_ticker_pos + 1) % (int(s_ticker.size()) * 6);
    lv_obj_invalidate(s_strip);
}

lv_obj_t *text_line(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font)
{
    lv_obj_t *l = lv_label_create(parent);  // names, addresses and the version are never translated
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_width(l, LV_PCT(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    return l;
}

}  // namespace

lv_obj_t *about_open()
{
    lv_obj_t *scr = screen();
    lv_group_t *group = lv_group_create();
    titlebar(scr, "ABOUT", Page::About);

    lv_obj_t *left = panel(scr, 5, 29, 150, 216, Bevel::Raised);
    s_badge = canvas_obj(left, BADGE, BADGE);
    lv_obj_align(s_badge, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_add_event_cb(s_badge, draw_badge, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_t *qr = lv_qrcode_create(left);
    lv_qrcode_set_size(qr, 64);
    lv_qrcode_set_dark_color(qr, lv_color_black());
    lv_qrcode_set_light_color(qr, lv_color_white());
    lv_qrcode_set_quiet_zone(qr, true);
    lv_qrcode_update(qr, app::ABOUT_REPO_URL, uint32_t(strlen(app::ABOUT_REPO_URL)));
    lv_obj_align(qr, LV_ALIGN_BOTTOM_LEFT, 6, -6);
    lv_obj_t *scan = label(left, "SCAN FOR THE CODE", AMBER, FONT_SMALL);
    lv_obj_set_width(scan, 64);
    lv_label_set_long_mode(scan, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(scan, LV_ALIGN_BOTTOM_RIGHT, -4, -12);

    lv_obj_t *info = panel(scr, 160, 29, 315, 216, Bevel::Sunken, 2);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(info, 8, 0);
    lv_obj_set_style_pad_row(info, 4, 0);
    const esp_app_desc_t *app = esp_app_get_description();
    text_line(info, "WINESP32", GREEN, FONT_BIG);
    text_line(info, (std::string("FIRMWARE ") + app->version + "  " + app->date).c_str(), AMBER, FONT_MONO);
    lv_obj_t *desc = label(info, "Internet radio, podcasts, weather, news and clocks for the ESP32-S3, with a 90s desktop player look.", LABEL, FONT_UI);
    lv_obj_set_width(desc, LV_PCT(100));
    lv_label_set_long_mode(desc, LV_LABEL_LONG_MODE_WRAP);
    label(info, "MADE BY", LABEL, FONT_SMALL);
    text_line(info, app::ABOUT_AUTHOR, WHITE, FONT_UI);
    text_line(info, app::ABOUT_EMAIL, GREEN, FONT_MONO);
    text_line(info, app::ABOUT_REPO_URL, GREEN, FONT_MONO);
    text_line(info, "MIT license  //  ESP-IDF, LVGL", LABEL, FONT_SMALL);

    s_strip = canvas_obj(scr, 470, STRIP_H);
    lv_obj_set_pos(s_strip, 5, 250);
    lv_obj_add_event_cb(s_strip, draw_strip, LV_EVENT_DRAW_MAIN, nullptr);
    s_ticker = art::led_text(std::string("WINESP32 ") + app->version + "  +++  " + tr("Made by") + " " + app::ABOUT_AUTHOR +
                             "  +++  ESP-IDF  *  LVGL  *  OPEN-METEO  *  RADIO-BROWSER.INFO  *  ITUNES  *  PODCAST INDEX  *  FYYD"
                             "  +++  " + app::ABOUT_REPO_URL + "  +++     ");
    s_ticker_pos = 0;

    lv_group_set_default(group);
    lv_obj_t *close = button(scr, LV_SYMBOL_LEFT " Back", 80, 26, FONT_SMALL);
    lv_obj_set_pos(close, 5, 287);
    lv_obj_add_event_cb(close, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_group_set_default(nullptr);

    s_t0 = lv_tick_get();
    s_next_strike = 600;
    s_timer = lv_timer_create(tick, 50, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
        s_badge = s_strip = nullptr;
    }, LV_EVENT_DELETE, nullptr);
    submenu_opened(scr, group);
    return scr;
}

}  // namespace ui
