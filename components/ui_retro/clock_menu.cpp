// Clock submenu: Alarms (list + editor), Timer (countdown), Sleep (power off after a while or at a time), Setup (skin, 12/24 h, time zone, NTP).
// Every change is written to settings at once, like CFG.
#include <cstdio>
#include <ctime>

#include "audio.h"
#include "media.h"
#include "settings.h"
#include "timekeep.h"
#include "ui.h"
#include "ui_internal.h"

namespace ui {
namespace {

enum Tab { ALARMS, TIMER, SLEEP, SETUP };
constexpr int TABS = 4;
Tab s_tab = ALARMS;
lv_obj_t *s_body, *s_tabs[TABS], *s_live, *s_tz;
lv_group_t *s_group;
int s_edit = -1;  // alarm being edited; MAX_ALARMS = a new one
settings::Alarm s_draft;
bool s_keep_draft;  // back from editing the draft's text: don't reload it from settings
constexpr const char *TONE_NAMES[] = {"Classic", "Chime", "Buzzer", "No sound"};  // order = app::AlarmTone

// Picking a tone plays it for ALARM_PREVIEW_MS (over any music, ducked, as it would ring).
void preview(app::AlarmTone tone)
{
    if (clock_ringing()) return;
    static lv_timer_t *stop;
    if (stop) lv_timer_delete(stop);
    stop = nullptr;
    if (tone == app::AlarmTone::None) return audio::alarm_stop();
    audio::alarm_start(tone);
    stop = lv_timer_create([](lv_timer_t *) {
        stop = nullptr;
        if (!clock_ringing()) audio::alarm_stop();
    }, app::ALARM_PREVIEW_MS, nullptr);
    lv_timer_set_repeat_count(stop, 1);
}
std::vector<media::Station> s_stations;

void show(Tab t);

constexpr const char *DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

std::string days_text(uint8_t days)
{
    if (days == 0) return tr("Once");
    if (days == 0x7F) return tr("Every day");
    if (days == 0b0111110) return tr("Weekdays");
    if (days == 0b1000001) return tr("Weekends");
    std::string out;
    for (int d = 1; d <= 7; d++)  // Monday first
        if (days >> (d % 7) & 1) out += (out.empty() ? "" : " ") + tr(DAYS[d % 7]);
    return out;
}

std::string hhmm(int h, int m)
{
    char b[12];
    if (settings::get().clock_24h) snprintf(b, sizeof b, "%02d:%02d", h, m);
    else snprintf(b, sizeof b, "%d:%02d %s", (h + 11) % 12 + 1, m, h >= 12 ? "PM" : "AM");
    return b;
}

lv_obj_t *roller(lv_obj_t *parent, int count, int step, int value)
{
    std::string opts;
    for (int i = 0; i < count; i += step) {
        char b[12];
        snprintf(b, sizeof b, "%02d", i);
        opts += (opts.empty() ? "" : "\n") + std::string(b);
    }
    lv_obj_t *r = lv_roller_create(parent);
    lv_roller_set_options(r, opts.c_str(), LV_ROLLER_MODE_INFINITE);
    lv_roller_set_visible_row_count(r, 3);
    lv_roller_set_selected(r, uint32_t(value / step), LV_ANIM_OFF);
    lv_obj_set_width(r, 64);
    lv_obj_set_style_text_font(r, FONT_BIG, 0);
    lv_obj_set_style_bg_color(r, rgb(LCD), 0);
    lv_obj_set_style_text_color(r, rgb(LABEL), 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, rgb(BEV_LO), 0);
    lv_obj_set_style_radius(r, 0, 0);
    lv_obj_set_style_bg_color(r, rgb(SEL_BG), LV_PART_SELECTED);
    lv_obj_set_style_text_color(r, rgb(GREEN), LV_PART_SELECTED);
    lv_obj_set_style_text_font(r, FONT_BIG, LV_PART_SELECTED);
    lv_obj_set_style_outline_width(r, 1, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(r, rgb(GREEN), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(r, rgb(AMBER), LV_STATE_EDITED);
    return r;
}

void style_dropdown(lv_obj_t *dd, int w)
{
    lv_obj_set_width(dd, w);
    lv_obj_set_height(dd, 22);
    lv_obj_set_style_bg_color(dd, rgb(LCD), 0);
    lv_obj_set_style_text_color(dd, rgb(GREEN), 0);
    lv_obj_set_style_text_font(dd, FONT_SMALL, 0);
    lv_obj_set_style_border_width(dd, 1, 0);
    lv_obj_set_style_border_color(dd, rgb(BEV_LO), 0);
    lv_obj_set_style_radius(dd, 0, 0);
    lv_obj_set_style_pad_ver(dd, 4, 0);
    lv_obj_set_style_outline_width(dd, 1, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(dd, rgb(GREEN), LV_STATE_FOCUS_KEY);
    lv_obj_t *list = lv_dropdown_get_list(dd);
    lv_obj_set_style_bg_color(list, rgb(LCD), 0);
    lv_obj_set_style_text_color(list, rgb(GREEN), 0);
    lv_obj_set_style_text_font(list, FONT_SMALL, 0);
    lv_obj_set_style_border_color(list, rgb(BEV_HI), 0);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_max_height(list, 180, 0);
    lv_obj_set_style_bg_color(list, rgb(SEL_BG), lv_style_selector_t(LV_PART_SELECTED) | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(list, rgb(SEL_BG), lv_style_selector_t(LV_PART_SELECTED) | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(list, rgb(WHITE), lv_style_selector_t(LV_PART_SELECTED) | LV_STATE_CHECKED);
    scrollbar(list);
}

// ------------------------------------------------------------------------------------------------ alarms
void tab_alarms()
{
    const std::vector<settings::Alarm> alarms = settings::get().alarms;
    if (alarms.empty()) label(s_body, "No alarms yet.", LABEL, FONT_SMALL);
    for (int i = 0; i < int(alarms.size()); i++) {
        const settings::Alarm &a = alarms[i];
        lv_obj_t *r = hbox(s_body, 6);
        lv_obj_set_width(r, LV_PCT(100));
        lv_obj_set_style_min_height(r, 28, 0);
        lv_obj_set_user_data(r, reinterpret_cast<void *>(uintptr_t(i)));
        checkbox(r, a.on, [](bool) {});  // the handler needs the row's index: added below
        lv_obj_add_event_cb(lv_obj_get_child(r, 0), [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_obj_get_user_data(lv_obj_get_parent(lv_event_get_target_obj(e)))));
            const bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
            settings::update([i, on](settings::Settings &s) { if (i < int(s.alarms.size())) s.alarms[i].on = on; });
        }, LV_EVENT_VALUE_CHANGED, nullptr);
        lv_obj_t *t = button(r, "", 92, 24, FONT_UI);
        lv_label_set_text(lv_obj_get_child(t, 0), hhmm(a.hour, a.minute).c_str());
        lv_obj_set_style_text_color(t, rgb(a.on ? GREEN : LABEL), 0);
        lv_obj_add_event_cb(t, [](lv_event_t *e) {
            s_edit = int(uintptr_t(lv_obj_get_user_data(lv_obj_get_parent(lv_event_get_target_obj(e)))));
            defer([] { show(ALARMS); });
        }, LV_EVENT_CLICKED, nullptr);
        lv_obj_t *info = label(r, "", a.on ? LABEL : 0x6A6A80, FONT_SMALL);
        const std::string sound = a.station_name.empty() ? tr(TONE_NAMES[int(a.tone)]) : a.station_name;
        lv_label_set_text(info, (days_text(a.days) + "\n" + LV_SYMBOL_AUDIO " " + sound + (a.label.empty() ? "" : "  -  " + a.label)).c_str());
        lv_label_set_long_mode(info, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(info, 290);
        lv_obj_add_event_cb(button(r, LV_SYMBOL_TRASH, 30, 22, FONT_SMALL), [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_obj_get_user_data(lv_obj_get_parent(lv_event_get_target_obj(e)))));
            settings::update([i](settings::Settings &s) { if (i < int(s.alarms.size())) s.alarms.erase(s.alarms.begin() + i); });
            defer([] { show(ALARMS); });
        }, LV_EVENT_CLICKED, nullptr);
    }
    if (int(alarms.size()) < app::MAX_ALARMS)
        lv_obj_add_event_cb(button(s_body, LV_SYMBOL_PLUS " New alarm", 110, 22, FONT_SMALL), [](lv_event_t *) {
            s_edit = app::MAX_ALARMS;
            defer([] { show(ALARMS); });
        }, LV_EVENT_CLICKED, nullptr);
}

// A button showing a reminder text (or the prompt to add one) that opens the keyboard on it; back to `back` after.
std::string *s_text_target;
Tab s_text_back;
void text_button(lv_obj_t *parent, std::string *target, Tab back, int w)
{
    lv_obj_t *b = button(parent, "", w, 24, FONT_SMALL);
    lv_obj_t *l = lv_obj_get_child(b, 0);
    lv_label_set_text(l, (LV_SYMBOL_EDIT "  " + (target->empty() ? tr("Reminder text...") : *target)).c_str());
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(l, w - 12);
    s_text_target = target;
    s_text_back = back;
    lv_obj_add_event_cb(b, [](lv_event_t *) {
        defer([] {
            lv_obj_clean(s_body);
            s_live = nullptr;
            lv_group_set_default(s_group);
            text_entry(box(s_body, 0, 0, 458, 214), "Reminder text, shown when it rings", s_text_target->c_str(), [](const std::string *t) {
                if (t) {
                    size_t n = std::min(t->size(), size_t(app::REMINDER_MAX_LEN));
                    while (n < t->size() && n > 0 && (uint8_t((*t)[n]) & 0xC0) == 0x80) n--;  // not inside a character
                    *s_text_target = t->substr(0, n);
                }
                s_keep_draft = s_text_back == ALARMS;
                show(s_text_back);
            });
            lv_group_set_default(nullptr);
        });
    }, LV_EVENT_CLICKED, nullptr);
}

void editor()
{
    const std::vector<settings::Alarm> alarms = settings::get().alarms;
    if (!s_keep_draft) s_draft = s_edit < int(alarms.size()) ? alarms[s_edit] : settings::Alarm{};
    s_keep_draft = false;
    lv_obj_t *top = hbox(s_body, 8);
    lv_obj_t *h = roller(top, 24, 1, s_draft.hour);
    lv_obj_add_event_cb(h, [](lv_event_t *e) { s_draft.hour = int(lv_roller_get_selected(lv_event_get_target_obj(e))); },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    label(top, ":", GREEN, FONT_BIG);
    lv_obj_t *m = roller(top, 60, 1, s_draft.minute);
    lv_obj_add_event_cb(m, [](lv_event_t *e) { s_draft.minute = int(lv_roller_get_selected(lv_event_get_target_obj(e))); },
                        LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t *side = lv_obj_create(top);  // days and sound, right of the rollers
    lv_obj_remove_style_all(side);
    lv_obj_set_size(side, 300, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(side, 6, 0);
    label(side, "REPEAT", LABEL, FONT_SMALL);
    lv_obj_t *days = hbox(side, 3);
    for (int k = 0; k < 7; k++) {
        const int d = (k + 1) % 7;  // Monday first
        lv_obj_t *b = button(days, DAYS[d], 38, 24, FONT_SMALL);
        lv_obj_set_checkable(b, true);
        if (s_draft.days >> d & 1) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            const int d = int(uintptr_t(lv_event_get_user_data(e)));
            s_draft.days ^= uint8_t(1 << d);
        }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(uintptr_t(d)));
    }
    label(side, "SOUND", LABEL, FONT_SMALL);
    s_stations = media::stations();
    std::string opts = tr("Tone only");
    int sel = 0;
    for (int i = 0; i < int(s_stations.size()); i++) {
        opts += "\n" + s_stations[i].name;
        if (s_stations[i].url == s_draft.station_url) sel = i + 1;
    }
    lv_obj_t *dd = lv_dropdown_create(side);
    lv_dropdown_set_options(dd, opts.c_str());
    lv_dropdown_set_selected(dd, uint32_t(sel));
    style_dropdown(dd, 290);
    lv_obj_add_event_cb(dd, [](lv_event_t *e) {
        const int i = int(lv_dropdown_get_selected(lv_event_get_target_obj(e))) - 1;
        s_draft.station_name = i < 0 ? "" : s_stations[i].name;
        s_draft.station_url = i < 0 ? "" : s_stations[i].url;
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    label(side, "TONE", LABEL, FONT_SMALL);
    segmented(side, {"CLASSIC", "CHIME", "BUZZER", "OFF"}, int(s_draft.tone), [](int i) {
        s_draft.tone = app::AlarmTone(i);
        preview(s_draft.tone);
    });
    label(side, s_draft.days ? "" : "No day: rings once.", 0x6A6A80, FONT_SMALL);

    lv_obj_t *bar = hbox(s_body, 6);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_OK " Save", 90, 24, FONT_SMALL), [](lv_event_t *) {
        s_draft.on = true;
        settings::update([](settings::Settings &s) {
            if (s_edit < int(s.alarms.size())) s.alarms[s_edit] = s_draft;
            else if (int(s.alarms.size()) < app::MAX_ALARMS) s.alarms.push_back(s_draft);
        });
        s_edit = -1;
        defer([] { show(ALARMS); });
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(bar, "Cancel", 90, 24, FONT_SMALL), [](lv_event_t *) {
        s_edit = -1;
        defer([] { show(ALARMS); });
    }, LV_EVENT_CLICKED, nullptr);
    text_button(bar, &s_draft.label, ALARMS, 262);
    lv_group_focus_obj(h);
}

// ------------------------------------------------------------------------------------------------- timer
int s_timer_min = 5, s_timer_sec = 0;
std::string s_timer_text;
app::AlarmTone s_timer_tone = app::AlarmTone::Classic;

void tab_timer()
{
    const int left = clock_timer_left();
    if (left >= 0) {
        lv_obj_t *r = hbox(s_body, 12);
        s_live = seg7(r, 60, "");
        lv_obj_add_event_cb(button(r, LV_SYMBOL_STOP " Cancel", 100, 28, FONT_SMALL), [](lv_event_t *) {
            clock_start_timer(0);
            defer([] { show(TIMER); });
        }, LV_EVENT_CLICKED, nullptr);
        return;
    }
    lv_obj_t *r = hbox(s_body, 8);
    lv_obj_t *m = roller(r, 100, 1, s_timer_min);
    lv_obj_add_event_cb(m, [](lv_event_t *e) { s_timer_min = int(lv_roller_get_selected(lv_event_get_target_obj(e))); },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    label(r, "MIN", LABEL, FONT_SMALL);
    lv_obj_t *s = roller(r, 60, 5, s_timer_sec);
    lv_obj_add_event_cb(s, [](lv_event_t *e) { s_timer_sec = int(lv_roller_get_selected(lv_event_get_target_obj(e))) * 5; },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    label(r, "SEC", LABEL, FONT_SMALL);
    lv_obj_add_event_cb(button(r, LV_SYMBOL_PLAY " Start", 90, 28, FONT_SMALL), [](lv_event_t *) {
        if (s_timer_min * 60 + s_timer_sec <= 0) return;
        clock_start_timer(s_timer_min * 60 + s_timer_sec, s_timer_text, s_timer_tone);
        defer([] { show(TIMER); });
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *opt = hbox(s_body, 8);
    segmented(opt, {"CLASSIC", "CHIME", "BUZZER", "OFF"}, int(s_timer_tone), [](int i) {
        s_timer_tone = app::AlarmTone(i);
        preview(s_timer_tone);
    });
    text_button(opt, &s_timer_text, TIMER, 180);
    label(s_body, "The timer runs without Wi-Fi.", LABEL, FONT_SMALL);
    lv_group_focus_obj(m);
}

// ------------------------------------------------------------------------------------------------- sleep
// Power off (clock_sleep_now): stops what plays and puts the board to deep sleep, screen dark. Runs without Wi-Fi; "at"
// needs the clock to have been set once.
int s_sleep_h = 23, s_sleep_m;

void tab_sleep()
{
    const int left = sleep_left();
    if (left >= 0) {
        lv_obj_t *r = hbox(s_body, 12);
        s_live = seg7(r, 60, "");
        lv_obj_add_event_cb(button(r, LV_SYMBOL_STOP " Cancel", 100, 28, FONT_SMALL), [](lv_event_t *) {
            sleep_in(0);
            defer([] { show(SLEEP); });
        }, LV_EVENT_CLICKED, nullptr);
        label(s_body, "Then it stops the music and sleeps with the screen dark. Tap the screen or press the knob to wake it.",
              LABEL, FONT_SMALL);
        return;
    }
    static const int PRESETS[] = {15, 30, 45, 60, 90, 120};
    segmented(form_row(s_body, "IN (MIN)"), {"15", "30", "45", "60", "90", "120"}, -1, [](int i) {
        sleep_in(PRESETS[i] * 60);
        defer([] { show(SLEEP); });
    });
    lv_obj_t *r = hbox(s_body, 8);
    label(r, "AT", LABEL, FONT_SMALL);
    lv_obj_t *h = roller(r, 24, 1, s_sleep_h);
    lv_obj_add_event_cb(h, [](lv_event_t *e) { s_sleep_h = int(lv_roller_get_selected(lv_event_get_target_obj(e))); },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    label(r, ":", LABEL, FONT_BIG);
    lv_obj_t *m = roller(r, 60, 1, s_sleep_m);
    lv_obj_add_event_cb(m, [](lv_event_t *e) { s_sleep_m = int(lv_roller_get_selected(lv_event_get_target_obj(e))); },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(button(r, LV_SYMBOL_PLAY " Start", 90, 28, FONT_SMALL), [](lv_event_t *) {
        if (!timekeep::valid()) return;
        const time_t t = time(nullptr);
        tm now;
        localtime_r(&t, &now);
        sleep_in(timekeep::seconds_until(s_sleep_h, s_sleep_m, now.tm_hour, now.tm_min, now.tm_sec));
        defer([] { show(SLEEP); });
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(r, LV_SYMBOL_POWER " Off now", 100, 28, FONT_SMALL), [](lv_event_t *) { clock_sleep_now(); },
                        LV_EVENT_CLICKED, nullptr);
    label(s_body, "Power off: stops the music and sleeps with the screen dark, using almost no power. Tap the screen or press the knob to wake it (it starts again, a few seconds).",
          LABEL, FONT_SMALL);
    lv_group_focus_obj(h);
}

// ------------------------------------------------------------------------------------------------- setup
void tab_setup()
{
    const settings::Settings s = settings::get();
    const auto pick_skin = [](int i) { settings::update([i](settings::Settings &s) { s.clock_skin = settings::ClockSkin(i); }); };
    if (s.news_feeds.empty())  // the ticker has nothing to show without feeds
        segmented(form_row(s_body, "SKIN"), {"LED", "LCD", "FLIP", "NIXIE", "WEATHER", "ANALOG"}, int(s.clock_skin), pick_skin);
    else
        segmented(form_row(s_body, "SKIN"), {"LED", "LCD", "FLIP", "NIXIE", "WEATHER", "ANALOG", "TICKER"}, int(s.clock_skin), pick_skin);
    segmented(form_row(s_body, "FORMAT"), {"24H", "12H"}, !s.clock_24h, [](int i) {
        settings::update([i](settings::Settings &s) { s.clock_24h = i == 0; });
    });

    std::string opts = tr("Auto (home city)");
    int sel = s.timezone.empty() ? 0 : -1;
    for (int i = 0; i < int(std::size(app::TIME_ZONES)); i++) {
        opts += "\n" + std::string(app::TIME_ZONES[i].name);
        if (s.timezone == app::TIME_ZONES[i].posix) sel = i + 1;
    }
    if (sel < 0) opts += "\n" + tr("Custom: ") + s.timezone, sel = int(std::size(app::TIME_ZONES)) + 1;
    lv_obj_t *dd = lv_dropdown_create(form_row(s_body, "TIME ZONE"));
    lv_dropdown_set_options(dd, opts.c_str());
    lv_dropdown_set_selected(dd, uint32_t(sel));
    style_dropdown(dd, 250);
    lv_obj_add_event_cb(dd, [](lv_event_t *e) {
        const int i = int(lv_dropdown_get_selected(lv_event_get_target_obj(e)));
        if (i > int(std::size(app::TIME_ZONES))) return;  // the custom one: unchanged
        settings::update([i](settings::Settings &s) { s.timezone = i == 0 ? "" : app::TIME_ZONES[i - 1].posix; });
        timekeep::apply();
    }, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t *ntp = form_row(s_body, "NTP SERVER");
    lv_label_set_text(pill(ntp, nullptr), s.ntp_server.c_str());
    lv_obj_add_event_cb(button(ntp, "Edit", 60, 20, FONT_SMALL), [](lv_event_t *) {
        defer([] {
            lv_obj_clean(s_body);
            s_live = nullptr;
            lv_group_set_default(s_group);
            lv_obj_t *v = box(s_body, 0, 0, 458, 214);
            text_entry(v, "NTP server (host name)", settings::get().ntp_server.c_str(), [](const std::string *t) {
                if (t && !t->empty() && t->size() < 64) {
                    settings::update([&](settings::Settings &s) { s.ntp_server = *t; });
                    timekeep::apply();
                }
                show(SETUP);
            });
            lv_group_set_default(nullptr);
        });
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *st = form_row(s_body, "STATUS");
    s_live = pill(st, "SYNC");
    s_tz = pill(st, "TZ");
}

void live_tick()
{
    if (!s_live) return;
    if (s_tab == TIMER) {
        const int left = clock_timer_left();
        if (left < 0) return show(TIMER);  // it rang
        char b[24];
        snprintf(b, sizeof b, "%02d:%02d", left / 60 % 100, left % 60);
        seg7_set(s_live, b);
    } else if (s_tab == SLEEP) {
        const int left = sleep_left();
        if (left < 0) return show(SLEEP);  // cancelled elsewhere
        char b[24];
        snprintf(b, sizeof b, "%d:%02d:%02d", left / 3600, left / 60 % 60, left % 60);
        seg7_set(s_live, b);
    } else if (s_tab == SETUP) {
        const int64_t at = timekeep::last_sync();
        if (at) {
            const time_t t = time_t(at);
            tm local;
            localtime_r(&t, &local);
            lv_label_set_text(s_live, trf("OK %02d:%02d", local.tm_hour, local.tm_min).c_str());
        } else {
            lv_label_set_text(s_live, tr("WAITING").c_str());
        }
        lv_label_set_text(s_tz, (timekeep::zone() + (timekeep::auto_zone() ? tr(" (auto)") : "")).c_str());
    }
}

void show(Tab t)
{
    s_tab = t;
    for (int i = 0; i < TABS; i++) lv_obj_set_state(s_tabs[i], LV_STATE_CHECKED, i == t);
    lv_obj_clean(s_body);
    s_live = nullptr;
    lv_group_set_default(s_group);
    if (t == ALARMS && s_edit >= 0) editor();
    else if (t == ALARMS) tab_alarms();
    else if (t == TIMER) tab_timer();
    else if (t == SLEEP) tab_sleep();
    else tab_setup();
    lv_group_set_default(nullptr);
    live_tick();
}

}  // namespace

lv_obj_t *clock_menu_open()
{
    lv_obj_t *scr = screen();
    s_group = lv_group_create();
    titlebar(scr, "ALARMS", Page::Alarms);
    lv_group_set_default(s_group);
    lv_obj_t *tabs = hbox(scr, 2);
    lv_obj_set_pos(tabs, 5, 29);
    static const char *const NAMES[] = {LV_SYMBOL_BELL " Alarms", LV_SYMBOL_LOOP " Timer", LV_SYMBOL_POWER " Sleep", LV_SYMBOL_SETTINGS " Setup"};
    for (int i = 0; i < TABS; i++) {
        s_tabs[i] = button(tabs, NAMES[i], 110, 20, FONT_SMALL);
        lv_obj_add_event_cb(s_tabs[i], [](lv_event_t *e) {
            s_edit = -1;
            show(Tab(uintptr_t(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    s_body = panel(scr, 5, 54, 470, 226, Bevel::Raised);
    scrollbar(s_body);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_body, 6, 0);
    lv_obj_set_style_pad_right(s_body, 12, 0);  // clear of the scrollbar
    lv_obj_set_style_pad_row(s_body, 4, 0);
    lv_obj_t *back_btn = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(back_btn, 5, 287);
    lv_obj_add_event_cb(back_btn, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *clk = button(scr, LV_SYMBOL_LEFT " Clock", 80, 26, FONT_SMALL);
    lv_obj_set_pos(clk, 90, 287);
    lv_obj_add_event_cb(clk, [](lv_event_t *) { nav(Page::Clock); }, LV_EVENT_CLICKED, nullptr);
    lv_group_set_default(nullptr);

    lv_timer_t *live = lv_timer_create([](lv_timer_t *) { live_tick(); }, 500, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        s_live = nullptr;
        s_edit = -1;
    }, LV_EVENT_DELETE, live);
    show(s_tab);
    submenu_opened(scr, s_group);
    return scr;
}

}  // namespace ui
