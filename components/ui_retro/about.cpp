// About (CFG > ABOUT): the app logo (assets/logo.png, flashing now and then like lightning), the app name, firmware
// version, description and credits, a QR code of the repository, and the credits scrolling on an LED strip.
// app_logo() is also the boot splash logo.
#include <cstdlib>
#include <cstring>
#include <string>

#include "esp_app_desc.h"
#include "ui_internal.h"

LV_IMAGE_DECLARE(logo_splash);
LV_IMAGE_DECLARE(logo_about);
LV_IMAGE_DECLARE(logo_small);

namespace ui {
namespace {

constexpr int STRIP_H = 30, PITCH = 3;
lv_obj_t *s_strip;
lv_timer_t *s_timer;
uint32_t s_t0, s_next_strike, s_strike_at;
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
    if (!s_strip) return;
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

lv_obj_t *app_logo(lv_obj_t *parent, Logo size)
{
    lv_obj_t *logo = lv_image_create(parent);
    lv_image_set_src(logo, size == Logo::Large ? &logo_splash : size == Logo::Medium ? &logo_about : &logo_small);
    if (size == Logo::Small) return logo;  // always on screen in the Player: static, no redraws
    lv_obj_set_style_image_recolor(logo, rgb(WHITE), 0);  // a lightning flash: the emblem flickers toward white
    lv_obj_set_style_image_recolor_opa(logo, LV_OPA_TRANSP, 0);
    s_t0 = lv_tick_get();
    s_next_strike = 600;
    lv_timer_t *t = lv_timer_create([](lv_timer_t *t) {
        if (lv_tick_elaps(s_t0) >= s_next_strike) {  // the next strike in 1.5 to 4.5 s
            s_strike_at = lv_tick_get();
            s_next_strike = lv_tick_elaps(s_t0) + 1500 + uint32_t(rand() % 3000);
        }
        auto *logo = static_cast<lv_obj_t *>(lv_timer_get_user_data(t));
        const lv_opa_t opa = lv_opa_t(strike_level() * 110 / 255);
        if (opa != lv_obj_get_style_image_recolor_opa(logo, LV_PART_MAIN)) lv_obj_set_style_image_recolor_opa(logo, opa, 0);
    }, 50, logo);
    lv_obj_add_event_cb(logo, [](lv_event_t *e) { lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e))); },
                        LV_EVENT_DELETE, t);
    return logo;
}

lv_obj_t *about_open()
{
    lv_obj_t *scr = screen();
    lv_group_t *group = lv_group_create();
    titlebar(scr, "ABOUT", Page::About);

    lv_obj_t *left = panel(scr, 5, 29, 150, 216, Bevel::Raised);
    lv_obj_align(app_logo(left, Logo::Medium), LV_ALIGN_TOP_MID, 0, 6);
    // The repository URL is a 29-module code: 99 px draws it at 3 px a module with a 2-module white edge (LVGL scales
    // by whole pixels and centers the rest), big and sharp enough for phone cameras.
    lv_obj_t *qr = lv_qrcode_create(left);
    lv_qrcode_set_size(qr, 99);
    lv_qrcode_set_dark_color(qr, lv_color_black());
    lv_qrcode_set_light_color(qr, lv_color_white());
    lv_qrcode_update(qr, app::ABOUT_REPO_URL, uint32_t(strlen(app::ABOUT_REPO_URL)));
    lv_obj_align(qr, LV_ALIGN_BOTTOM_MID, 0, -6);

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

    s_timer = lv_timer_create(tick, 50, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
        s_strip = nullptr;
    }, LV_EVENT_DELETE, nullptr);
    submenu_opened(scr, group);
    return scr;
}

}  // namespace ui
