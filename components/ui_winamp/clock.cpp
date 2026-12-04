// Clock card (fourth tileview column), the alarm engine and the ringing screen.
// Alarms are checked once per local minute (only once SNTP has set the clock); the countdown timer runs on the
// LVGL tick, so it works offline. A ringing alarm plays its station, or beeps (no station, no Wi-Fi, or the stream
// isn't playing after ALARM_STREAM_TIMEOUT_S), until Stop / Snooze or ALARM_RING_MAX_MIN.
#include <ctime>

#include "audio.h"
#include "settings.h"
#include "timekeep.h"
#include "ui_internal.h"
#include "wifi.h"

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

struct Ring {
    bool on = false, timer = false, radio = false;
    settings::Alarm alarm;
    uint32_t started = 0;
    int volume = -1;  // the user's volume while a station rings louder, -1 = unchanged
    lv_obj_t *overlay = nullptr;
} s_ring;

void stop_ring()
{
    if (!s_ring.on) return;
    audio::beep(false);
    if (s_ring.radio) audio::stop();
    if (s_ring.volume >= 0) audio::set_volume(s_ring.volume);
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
    s_ring.radio = !timer && !alarm.station_url.empty() && wifi::status().state == wifi::State::Connected;
    if (s_ring.radio) {
        if (audio::volume() < app::ALARM_MIN_VOLUME) {  // a muted radio must still wake you
            s_ring.volume = audio::volume();
            audio::set_volume(app::ALARM_MIN_VOLUME);
        }
        audio::play(alarm.station_url);
    } else {
        audio::stop();
        audio::beep(true);
    }

    lv_obj_t *o = s_ring.overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, 480, 320);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, rgb(CHASSIS_DK), 0);
    lv_obj_set_clickable(o, true);  // nothing underneath gets the taps
    lv_obj_t *frame = panel(o, 5, 5, 470, 230, Bevel::Sunken, 2);
    clock_face(frame, 466, 226);
    lv_obj_set_pos(lv_obj_get_child(frame, 0), 2, 2);
    const std::string what = timer ? tr("TIME'S UP") : alarm.label.empty() ? tr("ALARM") : alarm.label;
    lv_obj_t *l = label(o, (LV_SYMBOL_BELL "  " + upper(what)).c_str(), AMBER, FONT_BIG);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(l, 460);
    lv_obj_set_pos(l, 10, 244);
    lv_obj_t *snz = button(o, trf("SNOOZE %d MIN", app::ALARM_SNOOZE_MIN).c_str(), 225, 40);
    lv_obj_set_pos(snz, 8, 272);
    lv_obj_add_event_cb(snz, [](lv_event_t *) { defer(snooze); }, LV_EVENT_CLICKED, nullptr);
    if (timer) lv_obj_add_state(snz, LV_STATE_DISABLED);
    lv_obj_t *stop = button(o, "STOP", 225, 40);
    lv_obj_set_pos(stop, 247, 272);
    lv_obj_set_style_text_color(stop, rgb(AMBER), 0);
    lv_obj_add_event_cb(stop, [](lv_event_t *) { defer(stop_ring); }, LV_EVENT_CLICKED, nullptr);
}

void ring_tick()
{
    const uint32_t ms = lv_tick_elaps(s_ring.started);
    if (s_ring.radio && ms > uint32_t(app::ALARM_STREAM_TIMEOUT_S) * 1000 && audio::status().state != audio::State::Playing) {
        audio::stop();  // the station didn't come up: beep instead
        audio::beep(true);
        s_ring.radio = false;
    }
    if (ms > uint32_t(app::ALARM_RING_MAX_MIN) * 60000) stop_ring();
}

void refresh_card();

void engine_tick(lv_timer_t *)
{
    if (s_ring.on) ring_tick();
    if (s_timer_on && int32_t(lv_tick_get() - s_timer_end) >= 0) {
        s_timer_on = false;
        ring({}, true);
    }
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
void refresh_card()
{
    if (!s_next) return;
    const settings::Settings conf = settings::get();
    lv_label_set_text(lv_obj_get_child(s_skin_btn, 0), (LV_SYMBOL_LOOP "  " + tr(SKIN_NAMES[int(conf.clock_skin)])).c_str());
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
    lv_label_set_text(s_next, next.c_str());
    const int left = clock_timer_left();
    lv_obj_set_hidden(lv_obj_get_parent(s_timer_pill), left < 0);
    if (left >= 0) lv_label_set_text_fmt(s_timer_pill, "%d:%02d", left / 60, left % 60);
}

void build_card()
{
    if (s_title) lv_obj_delete(s_title);
    if (s_body) lv_obj_delete(s_body);
    s_title = titlebar(s_tile, "WINAMP CLOCK", Page::Clock);
    s_body = box(s_tile, 0, 24, 480, 296);
    lv_obj_t *frame = panel(s_body, 5, 5, 470, 240, Bevel::Sunken, 2);
    lv_obj_set_pos(clock_face(frame, 466, 236), 2, 2);
    lv_obj_t *bar = hbox(s_body, 4);
    lv_obj_set_pos(bar, 5, 252);
    s_skin_btn = button(bar, "", 92, 24, FONT_SMALL);
    lv_obj_add_event_cb(s_skin_btn, [](lv_event_t *) { clock_encoder(1, false, false); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_BELL " Alarms", 92, 24, FONT_SMALL), [](lv_event_t *) { nav(Page::Alarms); },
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

void clock_start_timer(int seconds)
{
    s_timer_on = seconds > 0;
    s_timer_end = lv_tick_get() + uint32_t(seconds) * 1000;
    refresh_card();
}

int clock_timer_left()
{
    if (!s_timer_on) return -1;
    const int32_t ms = int32_t(s_timer_end - lv_tick_get());
    return ms > 0 ? (ms + 999) / 1000 : 0;
}

}  // namespace ui
