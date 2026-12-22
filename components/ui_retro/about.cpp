// About (CFG > ABOUT): the app logo (assets/logo.png, flashing now and then like lightning), the app name, firmware
// version, description and credits, live system meters (CPU per core, RAM, PSRAM, SD card, Wi-Fi) and the uptime,
// a QR code of the repository, and the credits scrolling on an LED strip.
// app_logo() is also the boot splash logo.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "media.h"
#include "net.h"
#include "ui_internal.h"
#include "wifi.h"

LV_IMAGE_DECLARE(logo_small);
extern "C" {  // zlib-packed (tools/gen_logo.py): .data is set when unpacked
extern lv_image_dsc_t logo_splash, logo_about;
extern const uint8_t logo_splash_z[], logo_about_z[];
extern const unsigned logo_splash_z_size, logo_about_z_size;
}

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
        for (int r = 0; r < 7;) {  // one rectangle per run of lit LEDs down the column, not one per LED: 20 redraws a second
            int end = r;
            while (end < 7 && bits >> end & 1) end++;
            if (end > r) rect(L, x0 + c * PITCH, y0 + r * PITCH, PITCH - 1, (end - r) * PITCH - 1, GREEN);
            r = end + 1;
        }
    }
    for (int r = 1; r < 7; r++) rect(L, x0, y0 + r * PITCH - 1, cols * PITCH, 1, 0x050508);  // the gaps between the LEDs
}

void update_meters();

void tick(lv_timer_t *)
{
    if (!s_strip) return;
    static uint32_t metered;
    if (lv_tick_elaps(metered) >= 1000) metered = lv_tick_get(), update_meters();
    if (!s_ticker.empty()) s_ticker_pos = (s_ticker_pos + 1) % (int(s_ticker.size()) * 6);
    lv_obj_invalidate(s_strip);
}

// ------------------------------------------------------------------------------------------------ meters
// A row of LED segments, green / amber / red like a VU meter; the percentage is the object's user data.
constexpr int METER_W = 48, METER_H = 8, SEG = 3, NAME_W = 42, VALUE_W = 46;  // + 2 gaps of 3: 142 px
enum Meter { CPU0, CPU1, RAM, PSRAM, SD, WIFI, METERS };
lv_obj_t *s_meter[METERS], *s_value[METERS], *s_uptime, *s_ip;
uint32_t s_idle[2], s_idle_at;  // idle-task run time per core (us) at s_idle_at (esp_timer, us)
uint64_t s_sd_total, s_sd_free;

void draw_meter(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int pct = int(uintptr_t(lv_obj_get_user_data(lv_event_get_current_target_obj(e)))), n = METER_W / SEG;
    for (int i = 0; i < n; i++) {
        const int at = i * 100 / n;  // where this segment sits on the scale
        const uint32_t lit = at >= 85 ? RED : at >= 60 ? AMBER : GREEN;
        rect(L, a.x1 + i * SEG, a.y1, SEG - 1, METER_H, at < pct ? lit : GHOST);
    }
}

void meter(lv_obj_t *row, Meter m, const char *name)
{
    lv_obj_t *cell = hbox(row, 3);
    lv_obj_t *l = lv_label_create(cell);  // technical names: never translated
    lv_label_set_text(l, name);
    lv_obj_set_style_text_color(l, rgb(LABEL), 0);
    lv_obj_set_style_text_font(l, FONT_SMALL, 0);
    lv_obj_set_width(l, NAME_W);  // "PSRAM" wrapped at 34
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    s_meter[m] = canvas_obj(cell, METER_W, METER_H);
    lv_obj_add_event_cb(s_meter[m], draw_meter, LV_EVENT_DRAW_MAIN, nullptr);
    s_value[m] = lv_label_create(cell);
    lv_obj_set_style_text_color(s_value[m], rgb(GREEN), 0);
    lv_obj_set_style_text_font(s_value[m], FONT_SMALL, 0);
    lv_obj_set_width(s_value[m], VALUE_W);  // "-67 dBm" wrapped at 42
    lv_label_set_long_mode(s_value[m], LV_LABEL_LONG_MODE_CLIP);
}

void set_meter(Meter m, int pct, const char *text = nullptr)
{
    if (!s_meter[m]) return;
    pct = std::clamp(pct, 0, 100);
    lv_obj_set_user_data(s_meter[m], reinterpret_cast<void *>(uintptr_t(pct)));
    lv_obj_invalidate(s_meter[m]);
    if (text) lv_label_set_text(s_value[m], text);
    else lv_label_set_text_fmt(s_value[m], "%d%%", pct);
}

int used_pct(uint32_t caps)
{
    const size_t total = heap_caps_get_total_size(caps);
    return total ? int(100 - uint64_t(heap_caps_get_free_size(caps)) * 100 / total) : 0;
}

void update_meters()
{
    const uint32_t now = uint32_t(esp_timer_get_time());
    for (int c = 0; c < 2; c++) {  // CPU load = time not spent in the core's idle task since the last update
        const uint32_t idle = uint32_t(ulTaskGetIdleRunTimeCounterForCore(c));
        if (s_idle_at && now != s_idle_at) set_meter(Meter(CPU0 + c), 100 - int(uint64_t(idle - s_idle[c]) * 100 / (now - s_idle_at)));
        s_idle[c] = idle;
    }
    s_idle_at = now;
    set_meter(RAM, used_pct(MALLOC_CAP_INTERNAL));
    set_meter(PSRAM, used_pct(MALLOC_CAP_SPIRAM));
    if (s_sd_total) set_meter(SD, int(100 - s_sd_free * 100 / s_sd_total));
    const wifi::Status w = wifi::status();
    char dbm[16];
    snprintf(dbm, sizeof dbm, "%d dBm", w.rssi);
    if (w.rssi) set_meter(WIFI, (w.rssi + 90) * 100 / 60, dbm);  // -90 dBm (unusable) .. -30 dBm (next to the router)
    else set_meter(WIFI, 0, "OFF");
    // Where the Web Console is: the address on the home network, or the board's own AP
    std::string where = w.state == wifi::State::Connected ? std::string("http://") + w.ip
                        : w.state == wifi::State::SetupAP ? std::string(app::FALLBACK_AP_SSID) + "  http://" + w.ip
                                                          : tr("OFFLINE");
    if (where != lv_label_get_text(s_ip)) lv_label_set_text(s_ip, where.c_str());
    const unsigned up = unsigned(esp_timer_get_time() / 1000000);
    lv_label_set_text(s_uptime, trf("UPTIME %ud %02u:%02u:%02u", up / 86400, up / 3600 % 24, up / 60 % 60, up % 60).c_str());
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

// ------------------------------------------------------------------------------------------------ jingle
// Tap the logo: a short jingle plays in place of what is playing, which then starts again (a podcast where it was).
// The clip is fetched once a boot, when About opens, and kept in PSRAM (~43 KB), so a tap plays it at once from
// memory. If the fetch fails (or the reply isn't MP3), taps do nothing: the music never stops. One at a time; its
// own timer, so leaving About doesn't strand the music.
namespace {
std::string s_clip;               // the MP3, once fetched (net::get keeps large bodies in PSRAM)
bool s_clip_ready, s_fetching, s_jingle;
uint32_t s_tapped_at;             // a tap before the clip arrived: played if it lands within ABOUT_JINGLE_WAIT_MS
bool s_tap_waiting;

void start_jingle()
{
    if (!s_clip_ready) {
        s_tap_waiting = true, s_tapped_at = lv_tick_get();
        return;
    }
    s_tap_waiting = false;
    if (s_jingle) return;
    s_jingle = true;
    static media::Now was;
    static bool resume;
    static uint32_t started;
    static bool seen;
    const audio::State st = audio::status().state;
    resume = st != audio::State::Stopped && st != audio::State::Paused && st != audio::State::Error;
    was = media::now();
    if (resume) media::stop();  // saves a podcast's position
    audio::play_memory(reinterpret_cast<const uint8_t *>(s_clip.data()), s_clip.size());
    started = lv_tick_get();
    seen = false;
    lv_timer_create([](lv_timer_t *t) {
        const audio::Status s = audio::status();
        const bool mine = s.url == "mem:";
        if (seen && !mine) {  // something else was picked meanwhile: leave it playing
            lv_timer_delete(t);
            s_jingle = false;
            return;
        }
        seen |= mine;
        const bool done = mine && (s.ended || s.state == audio::State::Stopped || s.state == audio::State::Error);
        if (!done && lv_tick_elaps(started) < app::ABOUT_JINGLE_MAX_MS) return;
        lv_timer_delete(t);
        s_jingle = false;
        if (!resume) return audio::stop();
        if (was.mode == media::Mode::Podcast && was.episode_index >= 0) media::play_episode(was.podcast, media::episodes(), was.episode_index);
        else if (was.mode == media::Mode::Music) media::play_track(was.folder, media::tracks(), was.track, was.subtitle);
        else if (was.station >= 0) media::play_station(was.station);
    }, 100, nullptr);
}

void fetch_jingle()
{
    if (s_clip_ready || s_fetching) return;
    s_fetching = true;
    net::post([] {
        net::Response r = net::get(app::ABOUT_JINGLE_URL, app::ABOUT_JINGLE_MAX_BYTES);
        const auto *b = reinterpret_cast<const uint8_t *>(r.body.data());
        const bool mp3 = r.ok() && r.body.size() >= 3 &&
                         (r.body.compare(0, 3, "ID3") == 0 || (b[0] == 0xFF && (b[1] & 0xE0) == 0xE0));
        bsp::lock();
        if (mp3) s_clip = std::move(r.body), s_clip_ready = true;
        s_fetching = false;  // failed: tried again next time About opens
        if (mp3 && s_tap_waiting && lv_tick_elaps(s_tapped_at) < app::ABOUT_JINGLE_WAIT_MS)
            lv_async_call([](void *) { start_jingle(); }, nullptr);
        s_tap_waiting = false;
        bsp::unlock();
    });
}
}  // namespace

lv_obj_t *app_logo(lv_obj_t *parent, Logo size)
{
    lv_obj_t *logo = lv_image_create(parent);
    if (size == Logo::Small) {
        lv_image_set_src(logo, &logo_small);
        return logo;  // always on screen in the Player: static, no redraws
    }
    // ponytail: unpacked once and kept (splash 136 KB, About 31 KB of PSRAM); free the splash's after boot if PSRAM gets tight
    lv_image_dsc_t &img = size == Logo::Large ? logo_splash : logo_about;
    if (!img.data)
        img.data = size == Logo::Large ? inflate_psram(logo_splash_z, logo_splash_z_size, img.data_size)
                                       : inflate_psram(logo_about_z, logo_about_z_size, img.data_size);
    if (img.data) lv_image_set_src(logo, &img);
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
    lv_obj_t *logo = app_logo(left, Logo::Medium);
    lv_obj_align(logo, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_set_clickable(logo, true);
    lv_obj_add_event_cb(logo, [](lv_event_t *) { start_jingle(); }, LV_EVENT_CLICKED, nullptr);
    fetch_jingle();  // ready before a tap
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
    lv_obj_set_style_pad_right(info, 4, 0);  // the text runs almost to the right border
    lv_obj_set_style_pad_row(info, 4, 0);
    const esp_app_desc_t *app = esp_app_get_description();
    // Name, version and build date right-aligned on the panel's right edge.
    lv_obj_t *head = hbox(info, 0);
    lv_obj_set_width(head, LV_PCT(100));
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_row(head, 4, 0);
    for (lv_obj_t *l : {text_line(head, "WINESP32", GREEN, FONT_BIG),
                        text_line(head, (std::string("FIRMWARE ") + app->version).c_str(), AMBER, FONT_MONO),
                        text_line(head, app->date, WHITE, FONT_MONO)})  // its own line: a long version left no room
        lv_obj_set_width(l, LV_SIZE_CONTENT);
    lv_obj_t *desc = label(info, "Internet radio, podcasts, weather, news and clocks for the ESP32-S3, with a 90s desktop player look.", LABEL, FONT_UI);
    lv_obj_set_width(desc, LV_PCT(100));
    lv_label_set_long_mode(desc, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_t *by = hbox(info, 6);  // the repository is in the QR code and on the strip below
    label(by, "MADE BY", LABEL, FONT_SMALL);
    lv_obj_t *author = text_line(by, app::ABOUT_AUTHOR, WHITE, FONT_UI);
    lv_obj_set_width(author, LV_SIZE_CONTENT);
    text_line(info, app::ABOUT_EMAIL, GREEN, FONT_MONO);

    // ponytail: the SD card is measured once per opening (a FAT32 free-space scan can take a moment)
    s_sd_total = 0;
    bsp::sd_usage(s_sd_total, s_sd_free);
    const Meter cells[] = {CPU0, CPU1, RAM, PSRAM, SD, WIFI};
    const char *names[] = {"CPU0", "CPU1", "RAM", "PSRAM", "SD", "WIFI"};
    lv_obj_t *row = nullptr;
    int placed = 0;
    std::fill(std::begin(s_meter), std::end(s_meter), nullptr);
    for (int i = 0; i < METERS; i++) {
        if (cells[i] == SD && !s_sd_total) continue;  // no card: no meter
        if (placed++ % 2 == 0) row = hbox(info, 6);  // two meters a row: 2 x 142 px
        meter(row, cells[i], names[i]);
    }

    s_strip = canvas_obj(scr, 470, STRIP_H);
    lv_obj_set_pos(s_strip, 5, 250);
    lv_obj_add_event_cb(s_strip, draw_strip, LV_EVENT_DRAW_MAIN, nullptr);
    s_ticker = art::led_text(std::string("WINESP32 ") + app->version + "  +++  " + tr("Made by") + " " + app::ABOUT_AUTHOR +
                             "  +++  ESP-IDF  *  LVGL  *  OPEN-METEO  *  RADIO-BROWSER.INFO  *  ITUNES  *  PODCAST INDEX  *  FYYD"
                             "  +++  " + app::ABOUT_REPO_URL + "  +++  MIT LICENSE  +++     ");
    s_ticker_pos = 0;

    lv_group_set_default(group);
    lv_obj_t *close = button(scr, LV_SYMBOL_LEFT " Back", 80, 26, FONT_SMALL);
    lv_obj_set_pos(close, 5, 287);
    lv_obj_add_event_cb(close, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_group_set_default(nullptr);
    s_uptime = label(scr, "", 0x6A6A80, FONT_SMALL);
    lv_obj_align(s_uptime, LV_ALIGN_BOTTOM_RIGHT, -8, -11);
    s_ip = label(scr, "", GREEN, FONT_MONO);  // the Web Console's address
    lv_obj_align(s_ip, LV_ALIGN_BOTTOM_MID, -10, -13);
    s_idle_at = 0;
    update_meters();

    s_timer = lv_timer_create(tick, 50, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
        s_strip = nullptr;
        std::fill(std::begin(s_meter), std::end(s_meter), nullptr);
    }, LV_EVENT_DELETE, nullptr);
    submenu_opened(scr, group);
    return scr;
}

}  // namespace ui
