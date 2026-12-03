// CFG: tabbed Winamp preferences (spec §4.3.2). Every control writes settings immediately; settings saves itself
// (debounced), so there is no Save button.
#include <cstdio>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi.h"
#include "wifi_setup.h"

namespace ui {
namespace {

enum Tab { WIFI, AUDIO, DISPLAY, WEATHER, SYSTEM, TAB_COUNT };
const char *const TAB_NAMES[TAB_COUNT] = {"Wi-Fi", "Audio", "Display", "Weather", "System"};

lv_obj_t *s_body, *s_tabs[TAB_COUNT];
lv_group_t *s_group;
Tab s_tab = WIFI;
void (*s_live)();  // refreshes the current tab's readouts once a second
lv_obj_t *s_live_labels[6];

void show_tab(Tab t);

// One row: fixed-width label, then the controls (returned container).
lv_obj_t *row(const char *name)
{
    lv_obj_t *r = hbox(s_body, 6);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_min_height(r, 26, 0);
    lv_obj_t *l = label(r, name, LABEL, FONT_SMALL);
    lv_obj_set_width(l, 108);
    lv_obj_t *v = hbox(r, 4);
    lv_obj_set_flex_grow(v, 1);
    return v;
}

// Segmented buttons; on_pick gets the chosen index.
void seg(lv_obj_t *parent, std::initializer_list<const char *> options, int current, void (*on_pick)(int))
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

void check(lv_obj_t *parent, bool on, void (*changed)(bool))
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

void range(lv_obj_t *parent, int min, int max, int value, void (*changed)(int))
{
    lv_obj_t *s = slider(parent, 200, min, max);
    lv_slider_set_value(s, value, LV_ANIM_OFF);
    lv_obj_t *v = pill(parent, nullptr);
    lv_label_set_text_fmt(v, "%d", value);
    lv_obj_set_user_data(s, v);
    lv_obj_add_event_cb(s, [](lv_event_t *e) {
        lv_obj_t *s = lv_event_get_target_obj(e);
        const int value = lv_slider_get_value(s);
        lv_label_set_text_fmt(static_cast<lv_obj_t *>(lv_obj_get_user_data(s)), "%d", value);
        reinterpret_cast<void (*)(int)>(lv_event_get_user_data(e))(value);
    }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(changed));
}

template <typename F> void set(F change) { settings::update(change); }

void tab_wifi(const settings::Settings &)
{
    lv_obj_t *st = row("STATUS");
    s_live_labels[0] = pill(st, "SSID");
    s_live_labels[1] = pill(st, "RSSI");
    s_live_labels[2] = pill(st, "IP");
    lv_obj_t *net = row("NETWORK");
    lv_obj_add_event_cb(button(net, "Scan & connect...", 130, 20, FONT_SMALL), [](lv_event_t *) { open_wifi_setup(); },
                        LV_EVENT_CLICKED, nullptr);
    label(row("NOTE"), "Credentials stay in flash, never on the SD card", LABEL, FONT_SMALL);
    s_live = [] {
        const wifi::Status w = wifi::status();
        lv_label_set_text(s_live_labels[0], w.ssid.empty() ? "-" : w.ssid.c_str());
        if (w.state == wifi::State::Connected) lv_label_set_text_fmt(s_live_labels[1], "%d", w.rssi);
        else lv_label_set_text(s_live_labels[1], w.state == wifi::State::SetupAP ? "SETUP AP" : "CONNECTING");
        lv_label_set_text(s_live_labels[2], w.ip.empty() ? "-" : w.ip.c_str());
    };
}

void tab_audio(const settings::Settings &s)
{
    seg(row("OUTPUT"), {"ONBOARD", "EXT I2S"}, int(s.audio_output),
        [](int i) { set([i](settings::Settings &s) { s.audio_output = app::AudioOutput(i); }); });
    seg(row("CHANNELS"), {"STEREO", "MONO"}, int(s.channel_mode),
        [](int i) { set([i](settings::Settings &s) { s.channel_mode = app::ChannelMode(i); }); });
    label(row(""), "Output and channels apply from the next play", LABEL, FONT_SMALL);
    seg(row("ENCODER DIAL"), {"VOLUME", "STATION"}, int(s.encoder_dial),
        [](int i) { set([i](settings::Settings &s) { s.encoder_dial = settings::EncoderDial(i); }); });
    lv_obj_t *ring = row("RING BUFFER");
    seg(ring, {"256K", "512K", "1M"}, s.ring_buffer_kb <= 256 ? 0 : s.ring_buffer_kb <= 512 ? 1 : 2,
        [](int i) { set([i](settings::Settings &s) { s.ring_buffer_kb = 256 << i; }); });
    label(ring, "after reboot", LABEL, FONT_SMALL);
    range(row("VOLUME"), 0, app::MAX_VOLUME, audio::volume(), [](int v) { audio::set_volume(v); });
}

void tab_display(const settings::Settings &)
{
    range(row("BRIGHTNESS"), 5, 100, bsp::brightness(), [](int v) {
        bsp::set_brightness(v);
        set([v](settings::Settings &s) { s.brightness = v; });
    });
    const bsp::PowerStatus p = bsp::power_status();
    lv_label_set_text(pill(row("POWER SOURCE"), "SRC"), p.source == bsp::PowerSource::Battery ? "BATTERY" : "EXT 5V");
    lv_obj_t *bat = row("BATTERY");
    if (p.source == bsp::PowerSource::Battery) {
        lv_label_set_text_fmt(pill(bat, "V"), "%.2f", double(p.battery_voltage));
        lv_label_set_text_fmt(pill(bat, "LEVEL"), "%d%%", p.battery_percent);
    } else {
        label(bat, "NO CELL DETECTED", LABEL, FONT_SMALL);
    }
    lv_obj_add_event_cb(button(row("DIAGNOSTICS"), "Open", 70, 20, FONT_SMALL), [](lv_event_t *) { nav(Page::Diag); },
                        LV_EVENT_CLICKED, nullptr);
}

void tab_weather(const settings::Settings &s)
{
    seg(row("UNITS"), {"\xC2\xB0" "C", "\xC2\xB0" "F"}, s.fahrenheit, [](int i) {
        set([i](settings::Settings &s) { s.fahrenheit = i == 1; });
        weather_rebuild();
    });
    seg(row("REFRESH"), {"30 MIN", "60 MIN"}, s.weather_refresh_min >= 60,
        [](int i) { set([i](settings::Settings &s) { s.weather_refresh_min = i ? 60 : 30; }); });
    seg(row("HOME"), {"AUTO-IP", "MANUAL"}, !s.home_auto_ip, [](int i) { set([i](settings::Settings &s) { s.home_auto_ip = i == 0; }); });
    lv_obj_t *cities = row("CITIES");
    if (s.cities.empty()) label(cities, "none yet", LABEL, FONT_SMALL);
    for (const settings::City &c : s.cities) lv_label_set_text(pill(cities, nullptr), c.name.c_str());
    static const int minutes[] = {0, 1, 5, 10, 30};
    int cur = 2;
    for (int i = 0; i < 5; i++)
        if (minutes[i] == s.screensaver_min) cur = i;
    lv_obj_t *ss = row("SCREENSAVER");
    seg(ss, {"OFF", "1", "5", "10", "30"}, cur, [](int i) { set([i](settings::Settings &s) { s.screensaver_min = minutes[i]; }); });
    label(ss, "MIN", LABEL, FONT_SMALL);
    check(row("DURING PLAYBACK"), s.screensaver_during_playback,
          [](bool on) { set([on](settings::Settings &s) { s.screensaver_during_playback = on; }); });
    check(row("AUTO-CYCLE 20S"), s.screensaver_cycle, [](bool on) { set([on](settings::Settings &s) { s.screensaver_cycle = on; }); });
}

void tab_system(const settings::Settings &)
{
    lv_obj_t *fw = row("FIRMWARE");
    lv_label_set_text(pill(fw, "VER"), esp_app_get_description()->version);
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(run, &state);
    lv_label_set_text_fmt(pill(fw, "SLOT"), "%s %s", run->label, state == ESP_OTA_IMG_PENDING_VERIFY ? "TESTING" : "VALID");
    s_live_labels[0] = pill(row("WEB CONSOLE"), "URL");
    lv_obj_t *mem = row("MEMORY");
    s_live_labels[1] = pill(mem, "HEAP");
    s_live_labels[2] = pill(mem, "PSRAM");
    s_live_labels[3] = pill(row("UPTIME"), "UP");
    lv_label_set_text(pill(row("STORAGE"), "SD"), bsp::sd_mounted() ? "MOUNTED" : "NO CARD (NVS)");
    label(row("OTA"), "UPLOAD .BIN FROM THE WEB CONSOLE", LABEL, FONT_SMALL);
    lv_obj_add_event_cb(button(row("POWER"), "Reboot", 70, 20, FONT_SMALL), [](lv_event_t *) {
        audio::stop();
        settings::flush();
        esp_restart();
    }, LV_EVENT_CLICKED, nullptr);
    s_live = [] {
        const wifi::Status w = wifi::status();
        if (w.ip.empty()) lv_label_set_text(s_live_labels[0], "OFFLINE");
        else lv_label_set_text_fmt(s_live_labels[0], "http://%s", w.ip.c_str());
        lv_label_set_text_fmt(s_live_labels[1], "%u KB", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
        lv_label_set_text_fmt(s_live_labels[2], "%.1f MB", heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1048576.0);
        const unsigned up = unsigned(esp_timer_get_time() / 1000000);
        lv_label_set_text_fmt(s_live_labels[3], "%uh %02um %02us", up / 3600, up / 60 % 60, up % 60);
    };
}

void show_tab(Tab t)
{
    s_tab = t;
    for (int i = 0; i < TAB_COUNT; i++) lv_obj_set_state(s_tabs[i], LV_STATE_CHECKED, i == t);
    s_live = nullptr;
    lv_obj_clean(s_body);
    lv_group_set_default(s_group);  // new controls join the encoder group
    const settings::Settings conf = settings::get();
    switch (t) {
    case WIFI: tab_wifi(conf); break;
    case AUDIO: tab_audio(conf); break;
    case DISPLAY: tab_display(conf); break;
    case WEATHER: tab_weather(conf); break;
    default: tab_system(conf); break;
    }
    lv_group_set_default(nullptr);
    if (s_live) s_live();
}

}  // namespace

lv_obj_t *cfg_open()
{
    lv_obj_t *scr = screen();
    s_group = lv_group_create();
    titlebar(scr, "WINAMP PREFERENCES", Page::CFG);
    lv_group_set_default(s_group);
    lv_obj_t *tabs = hbox(scr, 2);
    lv_obj_set_pos(tabs, 5, 29);
    for (int i = 0; i < TAB_COUNT; i++) {
        s_tabs[i] = button(tabs, TAB_NAMES[i], 92, 20, FONT_SMALL);
        lv_obj_add_event_cb(s_tabs[i], [](lv_event_t *e) { show_tab(Tab(uintptr_t(lv_event_get_user_data(e)))); },
                            LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    s_body = panel(scr, 5, 54, 470, 226, Bevel::Raised);
    lv_obj_set_scrollable(s_body, true);
    lv_obj_set_scroll_dir(s_body, LV_DIR_VER);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_body, 6, 0);
    lv_obj_set_style_pad_row(s_body, 3, 0);
    lv_obj_t *player = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(player, 5, 287);
    lv_obj_add_event_cb(player, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *store = pill(scr, "STORE");
    lv_label_set_text(store, bsp::sd_mounted() ? "SD CARD" : "NVS");
    lv_obj_align(lv_obj_get_parent(store), LV_ALIGN_BOTTOM_RIGHT, -5, -10);

    lv_timer_t *live = lv_timer_create([](lv_timer_t *) { if (s_live) s_live(); }, 1000, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        s_live = nullptr;
    }, LV_EVENT_DELETE, live);
    show_tab(s_tab);  // reopens on the last tab used
    submenu_opened(scr, s_group);
    return scr;
}

}  // namespace ui
