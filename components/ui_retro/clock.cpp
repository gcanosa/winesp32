// Clock card (fourth tileview column), the alarm engine and the ringing screen.
// Alarms are checked once per local minute (only once SNTP has set the clock); the countdown timer runs on the
// LVGL tick, so it works offline. A ringing alarm plays its station, or its tone (no station, no Wi-Fi, or the stream
// isn't playing after ALARM_STREAM_TIMEOUT_S), until Stop / Snooze (buttons or the knob) or ALARM_RING_MAX_MIN.
// With music already playing, the alarm doesn't take it over: its tone rings over it, ducked, and it plays on after.
// An alarm or timer with text is a reminder: the window shows the text instead of the clock face, stays up after the
// sound gives out (or has none: tone None), until OK / Stop.
#include <atomic>
#include <ctime>

#include "audio.h"
#include "bsp.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "media.h"
#include "settings.h"
#include "storage.h"
#include "ui.h"
#include "timekeep.h"
#include "ui_internal.h"
#include "wifi.h"

extern const uint8_t off_chime_start[] asm("_binary_off_chime_pcm_z_start");
extern const uint8_t off_chime_end[] asm("_binary_off_chime_pcm_z_end");

namespace ui {
namespace {

constexpr const char *SKIN_NAMES[] = {"LED", "LCD", "FLIP", "NIXIE", "WEATHER", "ANALOG", "TICKER"};  // order = settings::ClockSkin

lv_obj_t *s_tile, *s_title, *s_body, *s_skin_btn, *s_next, *s_timer_pill;

// ----------------------------------------------------------------------------------------- alarm engine
int s_last_minute = -1;
time_t s_snooze_at;            // 0 = no snooze pending
settings::Alarm s_snoozed;
uint32_t s_timer_end;          // lv_tick of the countdown's end
bool s_timer_on;
settings::Alarm s_timer_alarm; // the countdown's reminder text and tone
std::atomic<int64_t> s_sleep_at;  // esp_timer time (us) the sleep timer powers the board off; 0 = none (web: any task)
std::atomic<bool> s_sleep_chime;

struct Ring {
    bool on = false, timer = false, radio = false, sounding = false;
    settings::Alarm alarm;
    uint32_t started = 0;
    lv_obj_t *overlay = nullptr;
} s_ring;

void silence()
{
    audio::alarm_stop();
    if (s_ring.radio) audio::stop();
    s_ring.radio = s_ring.sounding = false;
}

void stop_ring()
{
    if (!s_ring.on) return;
    silence();
    lv_obj_delete_async(s_ring.overlay);
    s_ring = {};
}

void snooze()
{
    if (!s_ring.on || s_ring.timer) return stop_ring();
    s_snoozed = s_ring.alarm;
    s_snooze_at = time(nullptr) + app::ALARM_SNOOZE_MIN * 60;
    stop_ring();
}

void ring(const settings::Alarm &alarm, bool timer)
{
    if (s_ring.on) stop_ring();
    wake_screensaver();
    s_ring.on = true;
    s_ring.timer = timer;
    s_ring.alarm = alarm;
    s_ring.started = lv_tick_get();
    const audio::State st = audio::status().state;
    const bool busy = st == audio::State::Playing || st == audio::State::Buffering;
    s_ring.radio = !timer && !busy && !alarm.station_url.empty() && wifi::status().state == wifi::State::Connected;
    if (s_ring.radio) audio::play(alarm.station_url), audio::alarm_start(std::nullopt);
    else if (alarm.tone != app::AlarmTone::None) audio::alarm_start(alarm.tone);
    s_ring.sounding = s_ring.radio || alarm.tone != app::AlarmTone::None;

    lv_obj_t *o = s_ring.overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, 480, 320);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, rgb(CHASSIS_DK), 0);
    lv_obj_set_clickable(o, true);  // nothing underneath gets the taps
    lv_obj_t *frame = panel(o, 5, 5, 470, 230, Bevel::Sunken, 2);
    if (alarm.label.empty()) {
        clock_face(frame, 466, 226);
        lv_obj_set_pos(lv_obj_get_child(frame, 0), 2, 2);
    } else {  // a reminder: its text, with the time it went off above
        if (timekeep::valid()) {
            const time_t t = time(nullptr);
            tm now;
            localtime_r(&t, &now);
            char hm[8];
            const int h = settings::get().clock_24h ? now.tm_hour : (now.tm_hour + 11) % 12 + 1;
            snprintf(hm, sizeof hm, "%02d:%02d", h, now.tm_min);
            lv_obj_align(seg7(frame, 70, hm), LV_ALIGN_TOP_MID, 0, 12);
        }
        lv_obj_t *msg = lv_label_create(frame);  // the user's own words: never translated
        lv_label_set_text(msg, alarm.label.c_str());
        lv_obj_set_style_text_color(msg, rgb(WHITE), 0);
        lv_obj_set_style_text_font(msg, FONT_BIG, 0);
        lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(msg, 6, 0);
        lv_label_set_long_mode(msg, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(msg, 420);
        lv_obj_align(msg, LV_ALIGN_CENTER, 0, timekeep::valid() ? 48 : 0);  // below the digits
    }
    const std::string what = tr(timer ? "TIME'S UP" : !s_ring.sounding ? "REMINDER" : "ALARM");
    lv_obj_t *head = hbox(o, 8);  // the bell from FONT_UI: FONT_BIG has no symbol glyphs (it drew a white box)
    lv_obj_set_pos(head, 10, 244);
    label(head, LV_SYMBOL_BELL, AMBER, FONT_UI);
    lv_obj_t *l = label(head, upper(what).c_str(), AMBER, FONT_BIG);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_max_width(l, 430, 0);
    lv_obj_t *snz = button(o, trf("SNOOZE %d MIN", app::ALARM_SNOOZE_MIN).c_str(), 225, 40);
    lv_obj_set_pos(snz, 8, 272);
    lv_obj_add_event_cb(snz, [](lv_event_t *) { defer(snooze); }, LV_EVENT_CLICKED, nullptr);
    if (timer) lv_obj_add_state(snz, LV_STATE_DISABLED);
    lv_obj_t *stop = button(o, s_ring.sounding ? "STOP" : "OK", 225, 40);
    lv_obj_set_pos(stop, 247, 272);
    lv_obj_set_style_text_color(stop, rgb(AMBER), 0);
    lv_obj_add_event_cb(stop, [](lv_event_t *) { defer(stop_ring); }, LV_EVENT_CLICKED, nullptr);
}

void ring_tick()
{
    const uint32_t ms = lv_tick_elaps(s_ring.started);
    if (s_ring.radio && ms > uint32_t(app::ALARM_STREAM_TIMEOUT_S) * 1000 && audio::status().state != audio::State::Playing) {
        audio::stop();  // the station didn't come up: the tone instead
        s_ring.radio = false;
        s_ring.sounding = s_ring.alarm.tone != app::AlarmTone::None;
        if (s_ring.sounding) audio::alarm_start(s_ring.alarm.tone);
    }
    if (s_ring.sounding && ms > uint32_t(app::ALARM_RING_MAX_MIN) * 60000) {
        if (s_ring.alarm.label.empty()) return stop_ring();
        silence();  // a reminder stays on screen
    }
}

void refresh_card();

void engine_tick(lv_timer_t *)
{
    if (s_ring.on) ring_tick();
    if (s_timer_on && int32_t(lv_tick_get() - s_timer_end) >= 0) {
        s_timer_on = false;
        ring(s_timer_alarm, true);
    }
    const int sleep = sleep_left();
    // The music fades out over the last SLEEP_FADE_S seconds (an alarm that rings meanwhile isn't faded).
    // "Now" (s_sleep_chime) isn't faded here: clock_sleep_now() does its own, with the power-off sound.
    audio::set_fade(sleep >= 0 && sleep < app::SLEEP_FADE_S && !s_ring.on && !s_sleep_chime ? float(sleep) / app::SLEEP_FADE_S : 1.f);
    if (sleep == 0 && !s_ring.on) clock_sleep_now(s_sleep_chime);
    refresh_card();
    if (!timekeep::valid()) return;
    const time_t t = time(nullptr);
    tm now;
    localtime_r(&t, &now);
    if (s_snooze_at && t >= s_snooze_at) {
        s_snooze_at = 0;
        ring(s_snoozed, false);
    }
    if (now.tm_min == s_last_minute) return;
    s_last_minute = now.tm_min;
    const std::vector<settings::Alarm> alarms = settings::get().alarms;
    for (int i = 0; i < int(alarms.size()); i++) {
        if (!timekeep::alarm_due(alarms[i], now.tm_wday, now.tm_hour, now.tm_min)) continue;
        if (alarms[i].days == 0)  // one-off: done
            settings::update([i, a = alarms[i]](settings::Settings &s) {
                if (i < int(s.alarms.size()) && s.alarms[i] == a) s.alarms[i].on = false;
            });
        ring(alarms[i], false);
        break;
    }
}

// ---------------------------------------------------------------------------------------------- card
void set_text(lv_obj_t *l, const std::string &text)
{
    if (text != lv_label_get_text(l)) lv_label_set_text(l, text.c_str());  // setting it redraws, changed or not
}

void refresh_card()
{
    if (!s_next) return;
    const settings::Settings &conf = ui::conf();
    set_text(lv_obj_get_child(s_skin_btn, 0), LV_SYMBOL_LOOP "  " + tr(SKIN_NAMES[int(conf.clock_skin)]));
    std::string next = "--";
    if (timekeep::valid()) {
        const time_t t = time(nullptr);
        tm now;
        localtime_r(&t, &now);
        const int m = timekeep::minutes_to_next(conf.alarms, now.tm_wday, now.tm_hour, now.tm_min);
        if (m >= 0) next = trf(m < 60 ? "in %d min" : "in %d h %02d", m < 60 ? m : m / 60, m % 60);
        if (s_snooze_at) next = tr("snoozed");
    } else {
        next = tr("NO TIME YET");
    }
    set_text(s_next, next);
    const int left = clock_timer_left();
    lv_obj_set_hidden(lv_obj_get_parent(s_timer_pill), left < 0);
    if (left >= 0) lv_label_set_text_fmt(s_timer_pill, "%d:%02d", left / 60, left % 60);
}

void build_card()
{
    if (s_title) lv_obj_delete(s_title);
    if (s_body) lv_obj_delete(s_body);
    s_title = titlebar(s_tile, "WINESP32 CLOCK", Page::Clock);
    s_body = box(s_tile, 0, 24, 480, MINI_Y - 24);
    lv_obj_t *frame = panel(s_body, 5, 5, 470, 224, Bevel::Sunken, 2);
    lv_obj_set_pos(clock_face(frame, 466, 220), 2, 2);
    lv_obj_t *bar = hbox(s_body, 4);
    lv_obj_set_pos(bar, 5, 233);
    s_skin_btn = button(bar, "", 92, 22, FONT_SMALL);
    lv_obj_add_event_cb(s_skin_btn, [](lv_event_t *) { clock_encoder(1, false, false); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_BELL " Alarms", 92, 22, FONT_SMALL), [](lv_event_t *) { nav(Page::Alarms); },
                        LV_EVENT_CLICKED, nullptr);
    s_next = pill(bar, "NEXT");
    s_timer_pill = pill(bar, "TIMER");
    lv_obj_set_style_text_color(s_timer_pill, rgb(AMBER), 0);
    refresh_card();
}

}  // namespace

void clock_build(lv_obj_t *tile)
{
    s_tile = tile;
    build_card();
    mini_player(tile);
    lv_timer_create(engine_tick, 1000, nullptr);
}

void clock_rebuild() { build_card(); }

void clock_encoder(int steps, bool click, bool long_press)
{
    if (steps) {
        settings::update([steps](settings::Settings &s) {
            const int n = s.news_feeds.empty() ? int(settings::ClockSkin::Ticker) : int(settings::ClockSkin::Ticker) + 1;
            s.clock_skin = settings::ClockSkin(((int(s.clock_skin) + steps) % n + n) % n);  // Ticker only with feeds
        });
        refresh_card();
    }
    if (click) nav(Page::Alarms);
    if (long_press) show_tile(0);
}

bool clock_ringing() { return s_ring.on; }

void clock_ring_encoder(int steps, bool click, bool long_press)
{
    if (click || long_press) defer(stop_ring);
    else if (steps) defer(snooze);
}

void clock_start_timer(int seconds, const std::string &text, app::AlarmTone tone)
{
    s_timer_on = seconds > 0;
    s_timer_alarm = {};
    s_timer_alarm.label = text;
    s_timer_alarm.tone = tone;
    s_timer_end = lv_tick_get() + uint32_t(seconds) * 1000;
    refresh_card();
}

void sleep_in(int seconds)
{
    s_sleep_chime = seconds == 1;  // 1 is the Web Console's "now": a person asked, unlike a timer running out
    s_sleep_at = seconds > 0 ? esp_timer_get_time() + int64_t(seconds) * 1000000 : 0;
}

int sleep_left()
{
    const int64_t at = s_sleep_at;
    if (!at) return -1;
    const int64_t us = at - esp_timer_get_time();
    return us > 0 ? int((us + 999999) / 1000000) : 0;
}

// Power off: what plays stops (a podcast remembers its place), settings and data reach the card or flash, then the
// board sleeps with the screen and amp off, until a tap or the knob (bsp::deep_sleep). chime: the power-off sound (off
// with the POWER SOUND setting), played with the screen already dark, over the end of the music's fade.
void clock_sleep_now(bool chime)
{
    if (chime && settings::get().boot_chime) {
        bsp::set_brightness(0);
        // packed by tools/gen_boot_chime.py; unpacked into PSRAM and never freed, as sleep follows
        const uint8_t *z = off_chime_start;
        const size_t len = z[0] | z[1] << 8 | z[2] << 16 | size_t(z[3]) << 24;
        auto *pcm = reinterpret_cast<uint16_t *>(const_cast<uint8_t *>(inflate_psram(z + 4, size_t(off_chime_end - z) - 4, len)));
        if (pcm) {
            for (int pass = 0; pass < 2; pass++)  // second differences back to samples
                for (size_t i = 1; i < len / 2; i++) pcm[i] = uint16_t(pcm[i] + pcm[i - 1]);
            const uint32_t ms = audio::farewell(reinterpret_cast<const int16_t *>(pcm), len / 2);
            vTaskDelay(pdMS_TO_TICKS(ms + 200));  // and what is still in the DMA buffers
        }
    }
    media::stop();
    vTaskDelay(pdMS_TO_TICKS(400));  // the audio task closes the stream and the amp
    settings::flush();
    storage::flush();
    bsp::deep_sleep();
}

int clock_timer_left()
{
    if (!s_timer_on) return -1;
    const int32_t ms = int32_t(s_timer_end - lv_tick_get());
    return ms > 0 ? (ms + 999) / 1000 : 0;
}

}  // namespace ui
