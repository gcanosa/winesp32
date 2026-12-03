// PL (playlist) and POD (podcasts) submenus, plus the Diagnostics screen used for board bring-up.
// ponytail: PL lists the built-in stations and POD is a placeholder until media_dir (Phase 7) supplies the
// station directory, favorites and podcasts.
#include <cstdio>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_heap_caps.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi.h"
#include "wifi_setup.h"

namespace ui {
namespace {

constexpr int STATION_COUNT = int(sizeof app::DEFAULT_STATIONS / sizeof *app::DEFAULT_STATIONS);

lv_obj_t *bottom_back(lv_obj_t *scr)
{
    lv_obj_t *b = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(b, 5, 287);
    lv_obj_add_event_cb(b, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    return b;
}

}  // namespace

lv_obj_t *pl_open()
{
    lv_obj_t *scr = screen();
    lv_group_t *g = lv_group_create();
    titlebar(scr, "WINAMP PLAYLIST", Page::PL);
    lv_group_set_default(g);
    lv_obj_t *l = list(scr, 5, 29, 470, 251);
    for (int i = 0; i < STATION_COUNT; i++) {
        const app::StationDef &s = app::DEFAULT_STATIONS[i];
        lv_obj_t *r = list_row(l, i + 1, s.name, s.genre, i == player_station());
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            player_tune(int(uintptr_t(lv_event_get_user_data(e))));
            back();
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        if (i == player_station()) lv_group_focus_obj(r);
    }
    bottom_back(scr);
    lv_obj_t *count = pill(scr, "ITEMS");
    lv_label_set_text_fmt(count, "%d", STATION_COUNT);
    lv_obj_align(lv_obj_get_parent(count), LV_ALIGN_BOTTOM_RIGHT, -5, -10);
    submenu_opened(scr, g);
    return scr;
}

lv_obj_t *pod_open()
{
    lv_obj_t *scr = screen();
    lv_group_t *g = lv_group_create();
    titlebar(scr, "WINAMP PODCASTS", Page::POD);
    lv_group_set_default(g);
    lv_obj_t *p = panel(scr, 5, 29, 470, 251, Bevel::Sunken);
    lv_obj_t *l = label(p, "Podcast search, subscriptions and episodes\narrive with the media directory (Phase 7).", GREEN, FONT_UI);
    lv_obj_center(l);
    bottom_back(scr);
    submenu_opened(scr, g);
    return scr;
}

// Diagnostics: everything needed to check a fresh board by eye. Corner labels show orientation, swatches show
// RGB order and inversion, the readout shows touch coordinates, encoder, SD, power, Wi-Fi, audio and memory.
lv_obj_t *diag_open()
{
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_text_color(scr, lv_color_white(), 0);
    lv_obj_set_style_text_font(scr, FONT_UI, 0);
    lv_group_t *g = lv_group_create();
    static const char *const corners[] = {"TL", "TR", "BL", "BR"};
    static const lv_align_t aligns[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT, LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT};
    for (int i = 0; i < 4; i++) lv_obj_align(label(scr, corners[i], WHITE), aligns[i], 0, 0);
    const uint32_t swatches[] = {0xFF0000, 0x00FF00, 0x0000FF};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *sw = panel(scr, 0, 0, 60, 24, Bevel::Raised, 0);
        lv_obj_set_style_bg_color(sw, rgb(swatches[i]), 0);
        lv_obj_align(sw, LV_ALIGN_TOP_MID, (i - 1) * 70, 6);
    }
    static lv_obj_t *info;
    info = label(scr, "", WHITE, FONT_UI);
    lv_obj_set_width(info, 340);
    lv_obj_align(info, LV_ALIGN_LEFT_MID, 12, 0);

    // Touch-only buttons on the right; the encoder (group in edit mode) drives the brightness slider.
    struct Btn {
        const char *text;
        lv_event_cb_t cb;
    };
    const Btn btns[] = {
        {LV_SYMBOL_WIFI " Wi-Fi", [](lv_event_t *) { open_wifi_setup(); }},
        {LV_SYMBOL_PLAY " / " LV_SYMBOL_STOP, [](lv_event_t *) {
             const audio::State st = audio::status().state;
             if (st == audio::State::Stopped || st == audio::State::Error) audio::play(app::TEST_STREAM_URL);
             else audio::stop();
         }},
        {LV_SYMBOL_LEFT " Exit", [](lv_event_t *) { back(); }},
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = button(scr, btns[i].text, 100, 32);
        lv_obj_align(b, LV_ALIGN_RIGHT_MID, -10, -50 + i * 44);
        lv_obj_add_event_cb(b, btns[i].cb, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_t *s = slider(scr, 360, 5, 100);
    lv_obj_align(s, LV_ALIGN_BOTTOM_MID, 0, -32);
    lv_slider_set_value(s, bsp::brightness(), LV_ANIM_OFF);
    lv_obj_add_event_cb(s, [](lv_event_t *e) {
        const int v = lv_slider_get_value(lv_event_get_target_obj(e));
        bsp::set_brightness(v);
        settings::update([v](settings::Settings &s) { s.brightness = v; });
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_group_add_obj(g, s);
    lv_group_set_editing(g, true);

    lv_timer_t *t = lv_timer_create([](lv_timer_t *) {
        lv_point_t p = {-1, -1};
        if (bsp::touch() && lv_indev_get_state(bsp::touch()) == LV_INDEV_STATE_PRESSED) lv_indev_get_point(bsp::touch(), &p);
        const bsp::PowerStatus pw = bsp::power_status();
        const bool pressed = bsp::encoder() && lv_indev_get_state(bsp::encoder()) == LV_INDEV_STATE_PRESSED;
        const wifi::Status w = wifi::status();
        const char *wstate = w.state == wifi::State::Connected ? "connected" : w.state == wifi::State::SetupAP ? "setup AP" : "connecting";
        static const char *const states[] = {"stopped", "connecting", "buffering", "playing", "paused", "reconnecting", "ERROR"};
        const audio::Status a = audio::status();
        const audio::Levels lv = audio::levels();
        lv_label_set_text_fmt(info,
                              "AUDIO   %s %s %dk %d Hz  buf %d%%  VU %d/%d\n        %s\n"
                              "WIFI    %s %s  %s  %d dBm\nTOUCH   %d, %d\nENCODER %s  (brightness %d%%)\nSD      %s\n"
                              "POWER   %s, BAT pin %.2f V\nHEAP    %u KB int, %u KB PSRAM",
                              states[int(a.state)], a.codec, a.bitrate_kbps, a.sample_rate, a.buffer_percent, lv.vu_left,
                              lv.vu_right, a.state == audio::State::Error ? a.error.c_str() : a.title.c_str(),
                              wstate, w.ssid.c_str(), w.ip.c_str(), w.rssi,
                              int(p.x), int(p.y), pressed ? "PRESSED" : "released", bsp::brightness(),
                              bsp::sd_mounted() ? "mounted at /sdcard" : "not mounted",
                              pw.source == bsp::PowerSource::External5V ? "EXT 5V" : "BATTERY", double(pw.battery_voltage),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    }, 200, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) { lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e))); },
                        LV_EVENT_DELETE, t);
    submenu_opened(scr, g);
    return scr;
}

}  // namespace ui
