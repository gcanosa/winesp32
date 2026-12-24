// CFG: tabbed preferences (spec §4.3.2). Every control writes settings immediately; settings saves itself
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
#include "net.h"
#include "news.h"
#include "nvs.h"
#include "settings.h"
#include "storage.h"
#include "weather.h"
#include "ui_internal.h"
#include "wifi.h"
#include "wifi_setup.h"

namespace ui {
namespace {

enum Tab { WIFI, AUDIO, DISPLAY, WEATHER, NEWS, SYSTEM, TAB_COUNT };
const char *const TAB_NAMES[TAB_COUNT] = {"Wi-Fi", "Audio", "Display", "Weather", "News", "System"};

lv_obj_t *s_body, *s_tabs[TAB_COUNT];
lv_group_t *s_group;
Tab s_tab = WIFI;
uint32_t s_gen;    // bumped on tab change and close: late net results for an old view are dropped
std::vector<weather::Place> s_places;
void (*s_live)();  // refreshes the current tab's readouts once a second
lv_obj_t *s_live_labels[6];

void show_tab(Tab t);
int index_of(std::initializer_list<int> values, int v, int fallback);
void city_search();
void feed_entry();

lv_obj_t *row(const char *name) { return form_row(s_body, name); }
void seg(lv_obj_t *parent, std::initializer_list<const char *> options, int current, void (*on_pick)(int))
{
    segmented(parent, options, current, on_pick);
}
void check(lv_obj_t *parent, bool on, void (*changed)(bool)) { checkbox(parent, on, changed); }

void range(lv_obj_t *parent, int min, int max, int value, void (*changed)(int))
{
    lv_obj_t *s = slider(parent, 200, min, max);
    lv_slider_set_value(s, value, LV_ANIM_OFF);
    lv_label_set_text_fmt(pill(parent, nullptr), "%d", value);  // the pill is the slider's next sibling
    lv_obj_add_event_cb(s, [](lv_event_t *e) {
        lv_obj_t *s = lv_event_get_target_obj(e);
        const int value = lv_slider_get_value(s);
        lv_label_set_text_fmt(lv_obj_get_child(lv_obj_get_sibling(s, 1), 0), "%d", value);
        reinterpret_cast<void (*)(int)>(lv_event_get_user_data(e))(value);
    }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(changed));
}

// Left / right, in steps of 5 % so one knob click is heard. Greyed out on the onboard speaker, which is mono.
void balance_row(const settings::Settings &s)
{
    constexpr int STEP = 5;
    static const auto show = [](lv_obj_t *l, int v) {
        if (v == 0) lv_label_set_text(l, "C");
        else lv_label_set_text_fmt(l, "%c%d", v < 0 ? 'L' : 'R', std::abs(v));
    };
    lv_obj_t *r = row("BALANCE");
    lv_obj_t *sl = slider(r, 200, -100 / STEP, 100 / STEP, Track::Balance);
    lv_slider_set_value(sl, s.balance / STEP, LV_ANIM_OFF);
    show(pill(r, nullptr), s.balance);
    if (s.audio_output != app::AudioOutput::ExternalI2S) {
        lv_obj_set_state(sl, LV_STATE_DISABLED, true);
        label(r, "needs EXT I2S", LABEL, FONT_SMALL);
        return;
    }
    lv_obj_add_event_cb(sl, [](lv_event_t *e) {
        lv_obj_t *s = lv_event_get_target_obj(e);
        const int v = lv_slider_get_value(s) * STEP;
        show(lv_obj_get_child(lv_obj_get_sibling(s, 1), 0), v);
        audio::set_balance(v);
    }, LV_EVENT_VALUE_CHANGED, nullptr);
}

template <typename F> void set(F change) { settings::update(change); }

// The board's own AP, readable from across the desk: a Wi-Fi QR code to join with a phone camera, and the name,
// password (1.5x the big font) and address to type by hand. A tap anywhere closes it.
void show_ap_password()
{
    const std::string pw = wifi::ap_password();
    lv_obj_t *bg = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(bg);
    lv_obj_set_size(bg, 480, 320);
    lv_obj_set_clickable(bg, true);
    lv_obj_add_event_cb(bg, [](lv_event_t *e) { lv_obj_delete_async(lv_event_get_target_obj(e)); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *p = panel(bg, 10, 28, 460, 264, Bevel::Raised, 2);
    lv_obj_set_clickable(p, false);  // taps on the box fall through to the background too
    lv_obj_align(label(p, "Board Wi-Fi", AMBER), LV_ALIGN_TOP_MID, 0, 8);

    // ponytail: no escaping of ; , : \ " in the code: the SSID is fixed and the password alphabet has none of them
    const std::string join = std::string("WIFI:T:WPA;S:") + app::FALLBACK_AP_SSID + ";P:" + pw + ";;";
    lv_obj_t *qr = lv_qrcode_create(p);
    lv_qrcode_set_size(qr, 132);  // a 29-module code at 4 px a module, with a white edge
    lv_qrcode_set_dark_color(qr, lv_color_black());
    lv_qrcode_set_light_color(qr, lv_color_white());
    lv_qrcode_update(qr, join.data(), uint32_t(join.size()));
    lv_obj_set_pos(qr, 16, 40);
    lv_obj_t *scan = label(p, "Scan to join", LABEL, FONT_SMALL);
    lv_obj_set_width(scan, 132);
    lv_obj_set_style_text_align(scan, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(scan, 16, 178);

    const auto item = [p](const char *key, const char *value, int y, uint32_t color) {
        lv_obj_set_pos(label(p, key, LABEL, FONT_SMALL), 168, y);
        lv_obj_t *v = lv_label_create(p);  // a name, a password and an address: never translated
        lv_label_set_text(v, value);
        lv_obj_set_style_text_font(v, FONT_BIG, 0);
        lv_obj_set_style_text_color(v, rgb(color), 0);
        lv_obj_set_pos(v, 168, y + 14);
        return v;
    };
    item("NETWORK", app::FALLBACK_AP_SSID, 40, GREEN);
    lv_obj_t *big = item("PASSWORD", pw.c_str(), 86, WHITE);
    lv_obj_set_style_transform_scale(big, 384, 0);  // 1.5x: 8 characters, 192 px, growing right and down
    lv_obj_set_style_transform_pivot_x(big, 0, 0);
    lv_obj_set_style_transform_pivot_y(big, 0, 0);
    item("THEN OPEN", app::AP_ADDRESS, 144, GREEN);

    lv_obj_t *note = label(p, "The board opens this network when no Wi-Fi works. Tap to close.", LABEL, FONT_SMALL);
    lv_obj_set_width(note, 420);
    lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void tab_wifi(const settings::Settings &)
{
    lv_obj_t *st = row("STATUS");
    s_live_labels[0] = pill(st, "SSID");
    lv_label_set_long_mode(s_live_labels[0], LV_LABEL_LONG_MODE_DOTS);  // a long SSID pushed the IP off the screen
    lv_obj_set_size(s_live_labels[0], 88, lv_font_get_line_height(FONT_MONO));  // one line, cut with dots
    s_live_labels[1] = pill(st, "RSSI");
    s_live_labels[2] = pill(st, "IP");
    lv_obj_t *net = row("NETWORK");
    lv_obj_add_event_cb(button(net, "Scan & connect...", 130, 20, FONT_SMALL), [](lv_event_t *) { open_wifi_setup(); },
                        LV_EVENT_CLICKED, nullptr);
    label(row("NOTE"), "Credentials stay in flash, never on the SD card", LABEL, FONT_SMALL);
    lv_obj_t *ap = row("BOARD AP");  // its own network: no Wi-Fi saved, or none reachable for 3 min
    lv_obj_add_event_cb(button(ap, "Show password", 130, 20, FONT_SMALL), [](lv_event_t *) { show_ap_password(); },
                        LV_EVENT_CLICKED, nullptr);
    label(ap, app::FALLBACK_AP_SSID, LABEL, FONT_SMALL);
    lv_obj_add_event_cb(button(row("WEB LOGIN"), "Reset passwords", 130, 20, FONT_SMALL), [](lv_event_t *) {
        ask("Reset web login?", tr("The Web Console opens without a password until a new one is set. The device restarts."),
            "Reset", "Cancel", [] {
                nvs_handle_t h;
                if (nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
                    for (const char *key : app::WEB_AUTH_KEYS) nvs_erase_key(h, key);
                    nvs_commit(h);
                    nvs_close(h);
                }
                storage::flush();
                esp_restart();  // also drops the logged-in sessions
            });
    }, LV_EVENT_CLICKED, nullptr);
    s_live = [] {
        const wifi::Status w = wifi::status();
        lv_label_set_text(s_live_labels[0], w.ssid.empty() ? "-" : w.ssid.c_str());
        if (w.state == wifi::State::Connected) lv_label_set_text_fmt(s_live_labels[1], "%d", w.rssi);
        else lv_label_set_text(s_live_labels[1], tr(w.state == wifi::State::SetupAP ? "SETUP AP" : "CONNECTING").c_str());
        lv_label_set_text(s_live_labels[2], w.ip.empty() ? "-" : w.ip.c_str());
    };
}

void tab_audio(const settings::Settings &s)
{
    seg(row("OUTPUT"), {"ONBOARD", "EXT I2S"}, int(s.audio_output),
        [](int i) {
            set([i](settings::Settings &s) { s.audio_output = app::AudioOutput(i); });
            defer([] { show_tab(AUDIO); });  // BALANCE works on one of them only
        });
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
    balance_row(s);
}

// All the screensaver settings, under the brightness: when, which, and the Weather / Tour step.
void screensaver_rows(const settings::Settings &s)
{
    static const int minutes[] = {0, 1, 5, 10, 30}, cycle_s[] = {20, 60, 300};
    lv_obj_t *ss = row("SCREENSAVER");
    seg(ss, {"OFF", "1", "5", "10", "30"}, index_of({0, 1, 5, 10, 30}, s.screensaver_min, 2),
        [](int i) { set([i](settings::Settings &s) { s.screensaver_min = minutes[i]; }); });
    label(ss, "MIN", LABEL, FONT_SMALL);
    static const int dim_min[] = {0, 1, 2, 5, 10};
    lv_obj_t *dim = row("DIM");  // backlight down to app::DIM_BRIGHTNESS first, with or without a screensaver
    seg(dim, {"OFF", "1", "2", "5", "10"}, index_of({0, 1, 2, 5, 10}, s.dim_min, 0),
        [](int i) { set([i](settings::Settings &s) { s.dim_min = dim_min[i]; }); });
    label(dim, "MIN", LABEL, FONT_SMALL);
    static const int off_min[] = {0, 15, 30, 60, 120};
    lv_obj_t *off = row("SCREEN OFF");  // backlight off after this long idle, over any screensaver or playback
    seg(off, {"NEVER", "15", "30", "60", "120"}, index_of({0, 15, 30, 60, 120}, s.display_off_min, 0),
        [](int i) { set([i](settings::Settings &s) { s.display_off_min = off_min[i]; }); });
    label(off, "MIN", LABEL, FONT_SMALL);
    lv_obj_t *show = row("SHOW");
    seg(show, {"WEATHER", "CLOCK", "TOUR", "BLANK", "PC", "NASA", "VU", "ART", "LYRICS"}, int(s.screensaver_mode),
        [](int i) { set([i](settings::Settings &s) { s.screensaver_mode = settings::SaverMode(i); }); });
    lv_obj_set_width(lv_obj_get_child(show, 0), LV_PCT(100));  // nine of them: two lines
    lv_obj_set_flex_flow(lv_obj_get_child(show, 0), LV_FLEX_FLOW_ROW_WRAP);
    seg(row("PC SAVER"), {"MAZE", "PIPES", "STARS", "MATRIX", "RANDOM"}, int(s.screensaver_computer), [](int i) {
        set([i](settings::Settings &s) {
            s.screensaver_computer = settings::ComputerSaver(i);
            s.screensaver_mode = settings::SaverMode::Computer;  // picking one means wanting it
        });
        defer([] { show_tab(DISPLAY); });  // relight PC in the row above
    });
    check(row("DURING PLAYBACK"), s.screensaver_during_playback,
          [](bool on) { set([on](settings::Settings &s) { s.screensaver_during_playback = on; }); });
    check(row("CYCLE CITIES"), s.screensaver_cycle, [](bool on) { set([on](settings::Settings &s) { s.screensaver_cycle = on; }); });
    seg(row("EVERY"), {"20 S", "1 MIN", "5 MIN"}, index_of({20, 60, 300}, s.screensaver_cycle_s, 0),
        [](int i) { set([i](settings::Settings &s) { s.screensaver_cycle_s = cycle_s[i]; }); });
    lv_obj_t *lock = row("PIN LOCK");  // asked before a touch or the knob leaves the screensaver; off keeps the PIN
    check(lock, s.screen_lock && !s.screen_pin.empty(), [](bool on) {
        if (on && settings::get().screen_pin.empty()) return pin_set([] { show_tab(DISPLAY); });  // nothing to lock with yet
        set([on](settings::Settings &s) { s.screen_lock = on; });
    });
    lv_label_set_text(pill(lock, "PIN"), s.screen_pin.empty() ? "----" : "****");
    lv_obj_add_event_cb(button(lock, "SET", 60, 20, FONT_SMALL), [](lv_event_t *) { pin_set([] { show_tab(DISPLAY); }); },
                        LV_EVENT_CLICKED, nullptr);
}

constexpr int SCROLL_SPEEDS[] = {15, 25, 40};  // px/s; 40 is LVGL's own default

void tab_display(const settings::Settings &s)
{
    range(row("BRIGHTNESS"), 0, 100, settings::get().brightness, [](int v) {
        bsp::set_brightness(v);
        set([v](settings::Settings &s) { s.brightness = v; });
    });
    seg(row("SCROLL SPEED"), {"SLOW", "MEDIUM", "FAST"}, s.scroll_speed < 20 ? 0 : s.scroll_speed < 35 ? 1 : 2,
        [](int i) { set([i](settings::Settings &s) { s.scroll_speed = SCROLL_SPEEDS[i]; }); });
    screensaver_rows(s);
    const bsp::PowerStatus p = bsp::power_status();
    lv_label_set_text(pill(row("POWER SOURCE"), "SRC"), tr(p.source == bsp::PowerSource::Battery ? "BATTERY" : "EXT 5V").c_str());
    lv_obj_t *bat = row("BATTERY");
    if (p.source == bsp::PowerSource::Battery) {
        lv_label_set_text_fmt(pill(bat, "V"), "%.2f", double(p.battery_voltage));
        lv_label_set_text_fmt(pill(bat, "LEVEL"), "%d%%", p.battery_percent);
    } else {
        label(bat, "NO CELL DETECTED", LABEL, FONT_SMALL);
    }
    lv_obj_t *diag = row("DIAGNOSTICS");
    lv_obj_add_event_cb(button(diag, "Open", 70, 20, FONT_SMALL), [](lv_event_t *) { nav(Page::Diag); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(diag, "Calibrate touch", 130, 20, FONT_SMALL), [](lv_event_t *) { defer(touch_cal_open); },
                        LV_EVENT_CLICKED, nullptr);
    lv_obj_t *lang = hbox(row("LANGUAGE"), 0);  // segmented, like seg(), but the names are not translated
    for (int i = 0; i < int(std::size(app::LANGUAGES)); i++) {
        lv_obj_t *b = button(lang, nullptr, LV_SIZE_CONTENT, 20);
        lv_obj_set_style_pad_hor(b, 8, 0);
        lv_obj_t *l = lv_label_create(b);  // the button's colors, like button() labels
        lv_label_set_text(l, app::LANGUAGES[i].name);
        lv_obj_set_style_text_font(l, FONT_SMALL, 0);
        lv_obj_center(l);
        if (i == language()) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            const char *code = app::LANGUAGES[uintptr_t(lv_event_get_user_data(e))].code;
            set([code](settings::Settings &s) { s.language = code; });
            defer(apply_language);  // redraws every screen, this one included
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
}

void tab_weather(const settings::Settings &s)
{
    seg(row("UNITS"), {"\xC2\xB0" "C", "\xC2\xB0" "F"}, s.fahrenheit, [](int i) {
        set([i](settings::Settings &s) { s.fahrenheit = i == 1; });
        weather_rebuild();
    });
    seg(row("REFRESH"), {"30 MIN", "60 MIN"}, s.weather_refresh_min >= 60,
        [](int i) { set([i](settings::Settings &s) { s.weather_refresh_min = i ? 60 : 30; }); });
    lv_obj_t *home = row("HOME");
    seg(home, {"AUTO-IP", "MANUAL"}, !s.home_auto_ip, [](int i) {
        set([i](settings::Settings &s) { s.home_auto_ip = i == 0; });
        if (i == 0) weather::locate_home();
        defer([] { show_tab(WEATHER); });
    });
    if (s.home_auto_ip)
        lv_obj_add_event_cb(button(home, "Locate now", 76, 20, FONT_SMALL), [](lv_event_t *) { weather::locate_home(); },
                            LV_EVENT_CLICKED, nullptr);
    for (int i = 0; i < int(s.cities.size()); i++) {
        const settings::City &c = s.cities[i];
        lv_obj_t *r = row(i == 0 ? "HOME CITY" : trf("CITY %d", i + 1).c_str());
        lv_label_set_text(pill(r, nullptr), (c.name + (c.country.empty() ? "" : ", " + c.country)).c_str());
        if (i == 0 && s.home_auto_ip) continue;  // replaced by the IP lookup, not removable
        lv_obj_add_event_cb(button(r, LV_SYMBOL_TRASH, 30, 20, FONT_SMALL), [](lv_event_t *e) {
            weather::remove_city(int(uintptr_t(lv_event_get_user_data(e))));
            defer([] { show_tab(WEATHER); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    if (int(s.cities.size()) < app::MAX_CITIES)
        lv_obj_add_event_cb(button(row(s.cities.empty() ? "CITIES" : ""), LV_SYMBOL_PLUS " Add city...", 100, 20, FONT_SMALL),
                            [](lv_event_t *) { defer(city_search); }, LV_EVENT_CLICKED, nullptr);
}

int index_of(std::initializer_list<int> values, int v, int fallback)
{
    int i = 0;
    for (int x : values) {
        if (x == v) return i;
        i++;
    }
    return fallback;
}

void tab_news(const settings::Settings &s)
{
    static constexpr int MINUTES[] = {15, 30, 60, 120}, COUNTS[] = {20, 30, 50};
    check(row("FETCH"), s.news_enabled, [](bool on) {
        set([on](settings::Settings &s) { s.news_enabled = on; });
        if (on) news::refresh();
        news_rebuild();
    });
    lv_obj_t *every = row("REFRESH");
    seg(every, {"15", "30", "60", "120"}, index_of({15, 30, 60, 120}, s.news_refresh_min, 1),
        [](int i) { set([i](settings::Settings &s) { s.news_refresh_min = MINUTES[i]; }); });
    label(every, "MIN", LABEL, FONT_SMALL);
    lv_obj_add_event_cb(button(every, LV_SYMBOL_REFRESH " Now", 56, 20, FONT_SMALL), [](lv_event_t *) { news::refresh(); },
                        LV_EVENT_CLICKED, nullptr);
    seg(row("HEADLINES"), {"20", "30", "50"}, index_of({20, 30, 50}, s.news_max_items, 1), [](int i) {
        set([i](settings::Settings &s) { s.news_max_items = COUNTS[i]; });
        news::refresh();
    });
    check(row("NEW MARKS"), s.news_mark_new, [](bool on) {
        set([on](settings::Settings &s) { s.news_mark_new = on; });
        news_rebuild();
    });
    const std::vector<news::FeedState> feeds = news::feeds();
    for (int i = 0; i < int(feeds.size()); i++) {
        const news::FeedState &f = feeds[i];
        lv_obj_t *r = row(i == 0 ? "FEEDS" : "");
        checkbox(r, f.enabled, [](bool) {});  // the handler needs the feed's index: added below
        lv_obj_add_event_cb(lv_obj_get_child(r, lv_obj_get_child_count(r) - 1), [](lv_event_t *e) {
            news::set_feed_enabled(int(uintptr_t(lv_event_get_user_data(e))), lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED));
        }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_t *name = pill(r, nullptr);
        lv_label_set_text(name, f.name.c_str());
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(name, 150);
        lv_obj_t *st = label(r, "", f.ok ? GREEN : f.fetched ? AMBER : LABEL, FONT_SMALL);
        if (!f.enabled) lv_label_set_text(st, "--");
        else if (f.ok) lv_label_set_text_fmt(st, LV_SYMBOL_OK " %d", f.items);
        else lv_label_set_text(st, f.fetched ? f.error.c_str() : "--");
        lv_label_set_long_mode(st, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(st, 90);
        lv_obj_add_event_cb(button(r, LV_SYMBOL_TRASH, 30, 20, FONT_SMALL), [](lv_event_t *e) {
            news::remove_feed(int(uintptr_t(lv_event_get_user_data(e))));
            news_rebuild();
            defer([] { show_tab(NEWS); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    if (int(feeds.size()) < app::NEWS_MAX_FEEDS)
        lv_obj_add_event_cb(button(row(feeds.empty() ? "FEEDS" : ""), LV_SYMBOL_PLUS " Add feed...", 100, 20, FONT_SMALL),
                            [](lv_event_t *) { defer(feed_entry); }, LV_EVENT_CLICKED, nullptr);
    static uint32_t shown;  // feed results arrive in the background: redraw when they change
    shown = news::revision();
    s_live = [] {
        if (news::revision() != shown) show_tab(NEWS);
    };
}

void tab_system(const settings::Settings &)
{
    lv_obj_add_event_cb(button(row("ABOUT"), "WINESP32", 90, 20, FONT_SMALL), [](lv_event_t *) { nav(Page::About); },
                        LV_EVENT_CLICKED, nullptr);
    lv_obj_t *fw = row("FIRMWARE");
    lv_label_set_text(pill(fw, "VER"), esp_app_get_description()->version);
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(run, &state);
    lv_label_set_text(pill(fw, "SLOT"), trf(state == ESP_OTA_IMG_PENDING_VERIFY ? "%s TESTING" : "%s VALID", run->label).c_str());
    s_live_labels[0] = pill(row("WEB CONSOLE"), "URL");
    lv_obj_t *mem = row("MEMORY");
    s_live_labels[1] = pill(mem, "HEAP");
    s_live_labels[2] = pill(mem, "PSRAM");
    s_live_labels[3] = pill(row("UPTIME"), "UP");
    lv_obj_t *store = row("STORAGE");
    lv_label_set_text(pill(store, "DATA"), tr(storage::on_sd() ? "SD CARD" : "FLASH").c_str());
    if (storage::on_sd() || storage::card_unused()) {  // the answer comes back as a storage question (a dialog)
        lv_obj_add_event_cb(button(store, storage::on_sd() ? LV_SYMBOL_UPLOAD " Eject SD" : LV_SYMBOL_SD_CARD " Use SD", 90, 20, FONT_SMALL),
                            [](lv_event_t *) {
                                net::post(storage::on_sd() ? storage::eject : storage::use_sd);
                                defer([] { show_tab(SYSTEM); });
                            }, LV_EVENT_CLICKED, nullptr);
    }
    static bool shown_sd, shown_card;  // the card comes and goes in the background: redraw when it does
    shown_sd = storage::on_sd(), shown_card = bsp::sd_mounted();
    label(row("OTA"), "UPLOAD .BIN FROM THE WEB CONSOLE", LABEL, FONT_SMALL);
    lv_obj_add_event_cb(button(row("POWER"), "Reboot", 70, 20, FONT_SMALL), [](lv_event_t *) {
        audio::stop();
        settings::flush();
        storage::flush();
        esp_restart();
    }, LV_EVENT_CLICKED, nullptr);
    s_live = [] {
        const wifi::Status w = wifi::status();
        if (w.ip.empty()) lv_label_set_text(s_live_labels[0], tr("OFFLINE").c_str());
        else lv_label_set_text_fmt(s_live_labels[0], "http://%s", w.ip.c_str());
        lv_label_set_text_fmt(s_live_labels[1], "%u KB", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
        lv_label_set_text_fmt(s_live_labels[2], "%.1f MB", heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1048576.0);
        const unsigned up = unsigned(esp_timer_get_time() / 1000000);
        lv_label_set_text_fmt(s_live_labels[3], "%uh %02um %02us", up / 3600, up / 60 % 60, up % 60);
        if (storage::on_sd() != shown_sd || bsp::sd_mounted() != shown_card) show_tab(SYSTEM);
    };
}

// Full-body view for picking a city: keyboard, then geocoding results.
lv_obj_t *body_view()
{
    s_gen++;
    s_live = nullptr;
    lv_obj_clean(s_body);
    lv_obj_t *v = box(s_body, 0, 0, 458, 214);
    lv_group_set_default(s_group);
    return v;
}

void show_places(const std::string &error)
{
    lv_obj_t *v = body_view();
    lv_obj_t *head = hbox(v, 6);
    lv_obj_add_event_cb(button(head, LV_SYMBOL_LEFT " Back", 60, 20, FONT_SMALL), [](lv_event_t *) { defer([] { show_tab(WEATHER); }); },
                        LV_EVENT_CLICKED, nullptr);
    label(head, error.empty() ? "Pick a city" : error.c_str(), error.empty() ? GREEN : AMBER, FONT_SMALL);
    lv_obj_t *l = list(v, 0, 26, 458, 188);
    for (int i = 0; i < int(s_places.size()); i++) {
        const weather::Place &p = s_places[i];
        lv_obj_t *r = list_row(l, i + 1, (p.name + (p.region.empty() ? "" : ", " + p.region)).c_str(), p.country.c_str(), false);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            weather::add_city(s_places[uintptr_t(lv_event_get_user_data(e))]);
            defer([] { show_tab(WEATHER); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    lv_group_set_default(nullptr);
}

void city_search()
{
    text_entry(body_view(), "City name", "", [](const std::string *text) {
        if (!text || text->empty()) return show_tab(WEATHER);
        lv_obj_center(label(body_view(), trf("Searching \"%s\"...", text->c_str()).c_str(), GREEN));
        lv_group_set_default(nullptr);
        net::post([gen = s_gen, q = *text] {
            std::string error;
            std::vector<weather::Place> found = weather::search(q, &error);
            if (!bsp::lock()) return;
            if (gen == s_gen) {
                s_places = std::move(found);
                show_places(error);
            }
            bsp::unlock();
        });
    });
    lv_group_set_default(nullptr);
}

void feed_entry()
{
    text_entry(body_view(), "Feed URL (RSS or Atom)", "https://", [](const std::string *text) {
        if (!text || text->empty() || *text == "https://") return show_tab(NEWS);
        lv_obj_center(label(body_view(), "Checking the feed...", GREEN));
        lv_group_set_default(nullptr);
        net::post([gen = s_gen, url = *text] {
            std::string error;
            const bool ok = news::add_feed(url, &error);
            if (!bsp::lock()) return;
            if (gen == s_gen) {
                if (ok) {
                    news_rebuild();
                    show_tab(NEWS);
                } else {
                    lv_obj_t *v = body_view();
                    lv_obj_t *head = hbox(v, 6);
                    lv_obj_add_event_cb(button(head, LV_SYMBOL_LEFT " Back", 60, 20, FONT_SMALL),
                                        [](lv_event_t *) { defer([] { show_tab(NEWS); }); }, LV_EVENT_CLICKED, nullptr);
                    lv_obj_add_event_cb(button(head, "Try again", 70, 20, FONT_SMALL), [](lv_event_t *) { defer(feed_entry); },
                                        LV_EVENT_CLICKED, nullptr);
                    lv_obj_t *msg = label(v, trf("Not added: %s", error.c_str()).c_str(), AMBER, FONT_UI);
                    lv_obj_set_pos(msg, 0, 34);
                    lv_obj_set_width(msg, 450);
                    lv_label_set_long_mode(msg, LV_LABEL_LONG_MODE_WRAP);
                    lv_group_set_default(nullptr);
                }
            }
            bsp::unlock();
        });
    });
    lv_group_set_default(nullptr);
}

void show_tab(Tab t)
{
    s_gen++;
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
    case NEWS: tab_news(conf); break;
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
    titlebar(scr, "PREFERENCES", Page::CFG);
    lv_group_set_default(s_group);
    lv_obj_t *tabs = hbox(scr, 2);
    lv_obj_set_pos(tabs, 5, 29);
    for (int i = 0; i < TAB_COUNT; i++) {
        s_tabs[i] = button(tabs, TAB_NAMES[i], 76, 20, FONT_SMALL);
        lv_obj_add_event_cb(s_tabs[i], [](lv_event_t *e) { show_tab(Tab(uintptr_t(lv_event_get_user_data(e)))); },
                            LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    s_body = panel(scr, 5, 54, 470, 226, Bevel::Raised);
    scrollbar(s_body);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_body, 6, 0);
    lv_obj_set_style_pad_right(s_body, 12, 0);  // clear of the scrollbar
    lv_obj_set_style_pad_row(s_body, 3, 0);
    lv_obj_t *player = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(player, 5, 287);
    lv_obj_add_event_cb(player, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *store = pill(scr, "STORE");
    lv_label_set_text(store, tr(storage::on_sd() ? "SD CARD" : "FLASH").c_str());
    lv_obj_align(lv_obj_get_parent(store), LV_ALIGN_BOTTOM_RIGHT, -5, -10);

    lv_timer_t *live = lv_timer_create([](lv_timer_t *) { if (s_live) s_live(); }, 1000, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        s_live = nullptr;
        s_gen++;
    }, LV_EVENT_DELETE, live);
    show_tab(s_tab);  // reopens on the last tab used
    submenu_opened(scr, s_group);
    return scr;
}

}  // namespace ui
