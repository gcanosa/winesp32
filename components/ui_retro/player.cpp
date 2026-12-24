// Main Player card (spec §4.3.1), coordinates from web/mockup.html.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "media.h"
#include "settings.h"
#include "ui_internal.h"

namespace ui {
namespace {

lv_obj_t *s_glyph, *s_timer, *s_state, *s_output, *s_marquee, *s_station, *s_kbps, *s_khz, *s_mono, *s_stereo, *s_codec, *s_bal, *s_shuffle, *s_repeat;
lv_obj_t *s_vol, *s_vol_val, *s_play, *s_pause, *s_seek[2], *s_speed, *s_seekbar, *s_preview, *s_fav, *s_eq;
// Status letters down the left of the LCD, lit while true: Radio, Podcast, Favorite, Equalizer, eXternal I2S output.
constexpr char CLUTTER[] = "RPFEX";
lv_obj_t *s_clutter[sizeof CLUTTER - 1];
int s_selected = -1;  // highlighted preview row (the station dial moves it); -1 = follow what is playing

int preview_count()
{
    switch (media::now().mode) {
    case media::Mode::Radio: return int(media::stations().size());
    case media::Mode::Music: return int(media::tracks().size());
    default: return int(media::episodes().size());
    }
}

// SHUFFLE and REPEAT, for SD music (dimmed for the rest): REPEAT cycles off, the folder, "REPEAT 1" the track. And the
// podcasts' speed button. Setting a text redraws it, changed or not.
void show_play_mode()
{
    const settings::Settings &c = conf();
    const media::Mode mode = media::now().mode;
    lv_obj_set_state(s_shuffle, LV_STATE_CHECKED, c.shuffle);
    lv_obj_set_state(s_repeat, LV_STATE_CHECKED, c.play_mode != settings::PlayMode::Once);
    const char *repeat = c.play_mode == settings::PlayMode::Track ? "REPEAT 1" : "REPEAT";
    if (lv_obj_t *l = lv_obj_get_child(s_repeat, 1); strcmp(lv_label_get_text(l), repeat) != 0) lv_label_set_text(l, repeat);
    for (lv_obj_t *b : {s_shuffle, s_repeat}) lv_obj_set_state(b, LV_STATE_DISABLED, mode != media::Mode::Music);

    char speed[16];
    snprintf(speed, sizeof speed, "%gx", c.podcast_speed / 100.0);
    if (lv_obj_t *l = lv_obj_get_child(s_speed, 0); strcmp(lv_label_get_text(l), speed) != 0) lv_label_set_text(l, speed);
    lv_obj_set_state(s_speed, LV_STATE_CHECKED, mode == media::Mode::Podcast && c.podcast_speed != 100);
    lv_obj_set_state(s_speed, LV_STATE_DISABLED, mode != media::Mode::Podcast);
}

int current_index()
{
    const media::Now n = media::now();
    return n.mode == media::Mode::Radio ? n.station : n.mode == media::Mode::Music ? n.track : n.episode_index;
}

void play_index(int i)
{
    const media::Now n = media::now();
    s_selected = -1;
    if (n.mode == media::Mode::Radio) media::play_station(i);
    else if (n.mode == media::Mode::Music) media::play_track(n.folder, media::tracks(), i, n.subtitle);
    else media::play_episode(n.podcast, media::episodes(), i);
}

std::string clock(uint32_t ms)
{
    char buf[16];
    const uint32_t s = ms / 1000;
    if (s >= 3600) snprintf(buf, sizeof buf, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else snprintf(buf, sizeof buf, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    return buf;
}

void fill_preview()
{
    const int32_t scroll = lv_obj_get_scroll_y(s_preview);  // rebuilt on every media change: stay where the list was
    lv_obj_clean(s_preview);
    const media::Now n = media::now();
    const int cur = current_index(), sel = s_selected < 0 ? cur : s_selected;
    if (n.mode == media::Mode::Radio) {
        const std::vector<media::Station> list = media::stations();
        for (int i = 0; i < int(list.size()); i++) {
            const std::string meta = (list[i].favorite ? std::string(MONO_HEART) + " " : "") + list[i].genre;
            lv_obj_t *row = list_row(s_preview, i + 1, list[i].name.c_str(), meta.c_str(), i == cur, 27);
            if (media::station_offline(list[i].url)) lv_obj_set_style_text_color(row, rgb(RED), 0);
            if (i == sel) lv_obj_add_state(row, LV_STATE_CHECKED);
            lv_obj_add_event_cb(row, [](lv_event_t *e) { play_index(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_SHORT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));  // CLICKED follows a long press too
            lv_obj_add_event_cb(row, [](lv_event_t *e) { confirm_remove_station(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
        }
    } else if (n.mode == media::Mode::Music) {
        const std::vector<std::string> list = media::tracks();
        for (int i = 0; i < int(list.size()); i++) {
            lv_obj_t *row = list_row(s_preview, i + 1, media::display_name(list[i], false).c_str(), "", i == cur, 27);
            if (i == sel) lv_obj_add_state(row, LV_STATE_CHECKED);
            lv_obj_add_event_cb(row, [](lv_event_t *e) { play_index(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        }
    } else {
        const std::vector<media::Episode> list = media::episodes();
        for (int i = 0; i < int(list.size()); i++) {
            const uint32_t resume = media::resume_ms(list[i].url);
            const std::string meta = resume ? std::string(MONO_PLAY) + " " + clock(resume) : list[i].date;
            lv_obj_t *row = list_row(s_preview, i + 1, list[i].title.c_str(), meta.c_str(), i == cur, 27);
            if (i != cur && media::finished(list[i].url)) lv_obj_set_style_text_color(row, rgb(PLAYED), 0);
            if (i == sel) lv_obj_add_state(row, LV_STATE_CHECKED);
            lv_obj_add_event_cb(row, [](lv_event_t *e) { play_index(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        }
    }
    lv_obj_update_layout(s_preview);
    lv_obj_scroll_to_y(s_preview, scroll, LV_ANIM_OFF);
    // then only as far as needed to show the selected row (no move when it is already in view)
    if (sel >= 0 && sel < int(lv_obj_get_child_count(s_preview))) lv_obj_scroll_to_view(lv_obj_get_child(s_preview, sel), LV_ANIM_ON);
}

constexpr int BAL_STEP = 10;  // coarse: a short slider (CFG > Audio goes in steps of 5)

void set_slider(lv_obj_t *s, int v)
{
    if (!lv_obj_has_state(s, LV_STATE_PRESSED) && lv_slider_get_value(s) != v) lv_slider_set_value(s, v, LV_ANIM_OFF);
}

void set_text(lv_obj_t *l, const char *text)
{
    if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);  // avoid restarting the marquee
}

void set_lit(lv_obj_t *l, bool on, uint32_t off = UNLIT)  // a style set invalidates even when unchanged: only on a change
{
    const lv_color_t c = rgb(on ? GREEN : off);
    if (!lv_color_eq(lv_obj_get_style_text_color(l, LV_PART_MAIN), c)) lv_obj_set_style_text_color(l, c, 0);
}

bool s_show_left;  // the time shows what is left, not what has played (until the next boot)

// MM:SS, or H:MM:SS from 100 minutes (the display has room for two minute digits only); left = with a leading "-"
std::string time_text(uint32_t s, bool left)
{
    char buf[24];
    if (s / 60 < 100) snprintf(buf, sizeof buf, "%s%02lu:%02lu", left ? "-" : "", (unsigned long)(s / 60), (unsigned long)(s % 60));
    else snprintf(buf, sizeof buf, "%s%lu:%02lu:%02lu", left ? "-" : "", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    return buf;
}

// For the recolored line: '#' is LVGL's color mark, so "#1 Hits" lost its text.
std::string no_marks(std::string s)
{
    std::erase(s, '#');
    return s;
}

// What the title line says: "3. Station - song", the file or the episode, and an error after it.
std::string title_text(const audio::Status &st, const media::Now &n)
{
    using S = audio::State;
    const bool radio = n.mode == media::Mode::Radio;
    // a card track: its ID3 "Artist - Title" when it has one, else the file name
    std::string text = radio ? (n.station >= 0 ? std::to_string(n.station + 1) + ". " : "") + n.title
                       : n.mode == media::Mode::Music && !st.title.empty() ? st.title : n.title;
    if (st.state == S::Error) text += " - ERROR: " + st.error;
    else if (st.state == S::Reconnecting && !st.error.empty()) text += " - " + st.error;
    else if (radio) text += " - " + (st.title.empty() ? n.subtitle : st.title);
    return text;
}

void refresh(lv_timer_t *)
{
    audio::Status st = audio::status();
    if (st.url == "mem:") st = {};  // the boot chime or the About jingle: not a track, no time or seek bar for it
    using S = audio::State;
    const bool active = st.state != S::Stopped && st.state != S::Paused && st.state != S::Error;

    set_text(s_glyph, st.state == S::Paused ? LV_SYMBOL_PAUSE : active ? LV_SYMBOL_PLAY : LV_SYMBOL_STOP);
    char buf[160];
    // A tap on the time swaps elapsed for the time left, when the length is known (a radio stream has none)
    const bool left = s_show_left && st.duration_ms > st.position_ms;
    seg7_set(s_timer, left ? time_text((st.duration_ms - st.position_ms + 999) / 1000, true).c_str() : time_text(st.position_ms / 1000, false).c_str());

    static const char *const names[] = {"STOPPED", "CONNECTING", "BUFFERING", "PLAYING", "PAUSED", "RECONNECTING", "ERROR"};
    static S shown_state = S::Stopped;  // setting a style invalidates even when unchanged: only on a change
    static int shown_lang;
    if (st.state != shown_state || language() != shown_lang) {
        shown_state = st.state;
        shown_lang = language();
        set_text(s_state, tr(names[int(st.state)]).c_str());
        lv_obj_set_style_text_color(s_state, rgb(st.state == S::Playing ? GREEN : st.state == S::Error ? RED
                                                 : (st.state == S::Stopped || st.state == S::Paused) ? LABEL : AMBER), 0);
    }
    const settings::Settings &conf = ui::conf();
    set_text(s_output, tr(conf.audio_output == app::AudioOutput::OnboardCodec ? "ONBOARD" : "EXT I2S").c_str());

    // Nothing played yet this boot: station 1 is only preselected (Play starts it), so show no title or mode
    media::Now n = media::now();
    if (st.url.empty()) n = {}, n.mode = media::Mode::Music;
    const bool radio = n.mode == media::Mode::Radio;
    set_text(s_marquee, title_text(st, n).c_str());
    scroll_speed(s_marquee);  // after the text: the lap time follows its width (and the setting)
    const std::string sub = no_marks(n.subtitle);
    if (radio) snprintf(buf, sizeof buf, "#FFB000 %s# %s", sub.c_str(), no_marks(st.station.empty() ? n.title : st.station).c_str());
    else if (st.duration_ms) snprintf(buf, sizeof buf, "#FFB000 %s# %s / %s", sub.c_str(), clock(st.position_ms).c_str(), clock(st.duration_ms).c_str());
    else snprintf(buf, sizeof buf, "#FFB000 %s#", sub.c_str());
    set_text(s_station, buf);
    lv_obj_set_state(s_fav, LV_STATE_DISABLED, !radio);
    lv_obj_set_state(s_fav, LV_STATE_CHECKED, radio && n.favorite);
    const bool eq_on = audio::eq().on;
    lv_obj_set_state(s_eq, LV_STATE_CHECKED, eq_on);
    const bool lit[] = {radio, n.mode == media::Mode::Podcast, radio && n.favorite, eq_on, conf.audio_output != app::AudioOutput::OnboardCodec};
    for (int i = 0; i < int(std::size(s_clutter)); i++) set_lit(s_clutter[i], lit[i]);

    snprintf(buf, sizeof buf, "%3d", st.bitrate_kbps);
    set_text(s_kbps, st.bitrate_kbps ? buf : "---");
    snprintf(buf, sizeof buf, "%2d", (st.sample_rate + 500) / 1000);
    set_text(s_khz, st.sample_rate ? buf : "--");
    const bool mono = st.channels == 1 || (st.channels && conf.channel_mode == app::ChannelMode::MonoDownmix);
    set_lit(s_mono, mono, BEV_HI);  // on the chassis, where UNLIT would vanish
    set_lit(s_stereo, st.channels > 1 && !mono, BEV_HI);
    set_text(s_codec, *st.codec ? st.codec : "---");

    set_slider(s_vol, audio::volume());
    snprintf(buf, sizeof buf, "%d", audio::volume());
    set_text(s_vol_val, buf);
    set_slider(s_bal, int(std::lround(conf.balance / float(BAL_STEP))));
    lv_obj_set_state(s_bal, LV_STATE_DISABLED, conf.audio_output != app::AudioOutput::ExternalI2S);  // the onboard speaker is mono
    lv_obj_set_state(s_play, LV_STATE_CHECKED, active);
    lv_obj_set_state(s_pause, LV_STATE_CHECKED, st.state == S::Paused);
    for (lv_obj_t *b : s_seek) lv_obj_set_state(b, LV_STATE_DISABLED, !st.seekable);
    show_play_mode();
    const bool seekable = st.seekable && st.duration_ms;
    lv_obj_set_state(s_seekbar, LV_STATE_DISABLED, !seekable);
    const int pos = seekable ? int(uint64_t(st.position_ms) * 1000 / st.duration_ms) : 0;
    if (!lv_obj_has_state(s_seekbar, LV_STATE_PRESSED) && lv_slider_get_value(s_seekbar) != pos)
        lv_slider_set_value(s_seekbar, pos, LV_ANIM_OFF);

    static uint32_t shown_rev = ~0u;
    static int shown_selected = -2;
    // Up to hundreds of rows: not while another card, a menu or a screensaver is on (drawn when it is back in view).
    if (lv_obj_is_visible(s_preview) && (shown_rev != media::revision() || shown_selected != s_selected)) {
        shown_rev = media::revision();
        shown_selected = s_selected;
        fill_preview();
    }
}

}  // namespace

std::string time_text(uint32_t ms) { return clock(ms); }

void player_control(Control c)
{
    const audio::State st = audio::status().state;
    switch (c) {
    case Control::Prev: s_selected = -1, media::prev(); break;
    case Control::Play:
        if (st == audio::State::Paused) audio::resume();
        else if (st == audio::State::Stopped || st == audio::State::Error) media::play_pause();
        break;
    case Control::Pause:
        if (st != audio::State::Paused && st != audio::State::Stopped && st != audio::State::Error) media::play_pause();
        break;
    case Control::Stop: media::stop(); break;
    case Control::Next: s_selected = -1, media::next(); break;
    case Control::Eject:
        if (media::now().mode == media::Mode::Music) return pl_show_music();
        nav(media::now().mode == media::Mode::Radio ? Page::PL : Page::POD);
        break;
    }
}

// The Player folded into a strip, for the other cards; a tap on the title opens it.
lv_obj_t *mini_player(lv_obj_t *tile)
{
    lv_obj_t *strip = panel(tile, 5, MINI_Y, 470, 29, Bevel::Raised);
    lv_obj_t *time = label(panel(strip, 3, 3, 62, 23, Bevel::Sunken), "", GREEN, FONT_MONO);
    lv_obj_center(time);
    lv_obj_t *lcd = panel(strip, 68, 3, 267, 23, Bevel::Sunken);
    lv_obj_set_clickable(lcd, true);
    lv_obj_add_event_cb(lcd, [](lv_event_t *) { nav(Page::Player); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *title = label(lcd, "", GREEN, FONT_UI);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_width(title, 257);
    lv_obj_set_pos(title, 5, 4);
    for (int i = 0; i < 5; i++) lv_obj_set_pos(transport_button(strip, Control(i), 25, 23), 338 + i * 26, 3);
    lv_obj_set_user_data(strip, title);
    lv_timer_create([](lv_timer_t *t) {  // the cards live as long as the UI: never deleted
        lv_obj_t *time = static_cast<lv_obj_t *>(lv_timer_get_user_data(t));
        if (screen_blank() || !lv_obj_is_visible(time)) return;
        lv_obj_t *title = static_cast<lv_obj_t *>(lv_obj_get_user_data(lv_obj_get_parent(lv_obj_get_parent(time))));
        const audio::Status st = audio::status();
        const bool none = st.url.empty() || st.url == "mem:";
        const bool on = !none && st.state != audio::State::Stopped && st.state != audio::State::Error;
        set_text(time, on ? clock(st.position_ms).c_str() : "--:--");
        set_text(title, none ? "WINESP32" : title_text(st, media::now()).c_str());
        scroll_speed(title);
    }, 250, time);
    return strip;
}

void player_build(lv_obj_t *tile)
{
    // Power off, first in the title bar: asks first (Clock > Sleep's "Off now" doesn't), then clock_sleep_now().
    lv_obj_t *off = button(titlebar(tile, "WINESP32", Page::Player), LV_SYMBOL_POWER, 22, 20, FONT_SMALL);
    lv_obj_move_to_index(off, 0);
    lv_obj_add_event_cb(off, [](lv_event_t *) {
        ask(LV_SYMBOL_WARNING " Power off?", tr("The board turns off and the music stops. Tap the screen or press the knob to wake it."),
            LV_SYMBOL_POWER " Off now", "Cancel", [] { clock_sleep_now(); });
    }, LV_EVENT_CLICKED, nullptr);

    // Left LCD: state glyph, elapsed time, state text, status letters, visualizer.
    lv_obj_t *lcd = panel(tile, 5, 29, 210, 135, Bevel::Sunken, 2);
    s_glyph = label(lcd, LV_SYMBOL_STOP, GREEN, FONT_UI);
    lv_obj_set_pos(s_glyph, 8, 12);
    s_timer = seg7(lcd, 26, "00:00");
    lv_obj_set_pos(s_timer, 28, 7);
    lv_obj_set_clickable(s_timer, true);
    lv_obj_set_ext_click_area(s_timer, 8);
    lv_obj_add_event_cb(s_timer, [](lv_event_t *) {
        s_show_left = !s_show_left;
        refresh(nullptr);
    }, LV_EVENT_CLICKED, nullptr);
    s_state = label(lcd, "STOPPED", LABEL, FONT_MONO);
    lv_obj_align(s_state, LV_ALIGN_TOP_RIGHT, -7, 10);
    s_output = label(lcd, "", LABEL, FONT_MONO);
    lv_obj_align(s_output, LV_ALIGN_TOP_RIGHT, -7, 22);
    for (int i = 0; i < int(std::size(s_clutter)); i++) {
        const char letter[2] = {CLUTTER[i], 0};
        s_clutter[i] = lv_label_create(lcd);  // single letters, never translated
        lv_label_set_text(s_clutter[i], letter);
        lv_obj_set_style_text_font(s_clutter[i], FONT_MONO, 0);
        lv_obj_set_style_text_color(s_clutter[i], rgb(UNLIT), 0);
        lv_obj_set_pos(s_clutter[i], 6, 46 + i * 16);
    }
    spectrum(lcd, 18, 43, 182, 84);

    // Right info box: marquee, station line, readouts, volume and balance, the SHUFFLE / REPEAT / EQ / PL switches.
    lv_obj_t *info = panel(tile, 221, 29, 254, 135, Bevel::Raised);
    lv_obj_t *marq = panel(info, 5, 5, 244, 22, Bevel::Sunken);
    s_marquee = label(marq, "", GREEN, FONT_BIG);
    lv_label_set_long_mode(s_marquee, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_width(s_marquee, 236);
    lv_obj_set_pos(s_marquee, 4, 3);
    lv_obj_set_clickable(marq, true);  // the title opens its words
    lv_obj_set_ext_click_area(marq, 4);
    lv_obj_add_event_cb(marq, [](lv_event_t *) { nav(Page::Lyrics); }, LV_EVENT_CLICKED, nullptr);
    s_station = label(info, "", LABEL, FONT_UI);
    lv_label_set_recolor(s_station, true);
    lv_label_set_long_mode(s_station, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(s_station, 242, lv_font_get_line_height(lv_obj_get_style_text_font(s_station, LV_PART_MAIN)));  // one line: DOTS needs a fixed height, else it wraps onto the pills
    lv_obj_set_pos(s_station, 6, 32);
    lv_obj_t *row = hbox(info, 4);
    lv_obj_set_pos(row, 5, 51);
    s_kbps = pill(row, nullptr);
    label(row, "kbps", LABEL, FONT_SMALL);
    s_khz = pill(row, nullptr);
    lv_obj_set_style_margin_left(lv_obj_get_parent(s_khz), 2, 0);
    label(row, "kHz", LABEL, FONT_SMALL);
    s_mono = label(row, "MONO", BEV_HI, FONT_SMALL);
    lv_obj_set_style_margin_left(s_mono, 3, 0);
    s_stereo = label(row, "STEREO", BEV_HI, FONT_SMALL);
    s_codec = label(info, "---", AMBER, FONT_MONO);  // from the right edge: at the end of the row it ran out of the box
    lv_obj_align(s_codec, LV_ALIGN_TOP_RIGHT, -6, 55);
    lv_obj_set_pos(label(info, "VOL", LABEL, FONT_SMALL), 5, 80);
    s_vol = slider(info, 92, 0, app::MAX_VOLUME, Track::Level);
    lv_obj_set_pos(s_vol, 26, 82);
    follow_finger(s_vol);
    lv_obj_add_event_cb(s_vol, [](lv_event_t *e) { audio::set_volume(lv_slider_get_value(lv_event_get_target_obj(e))); }, LV_EVENT_VALUE_CHANGED, nullptr);
    s_vol_val = pill(info, nullptr);
    lv_obj_set_pos(lv_obj_get_parent(s_vol_val), 123, 78);
    lv_obj_set_width(lv_obj_get_parent(s_vol_val), 32);
    lv_obj_set_pos(label(info, "BAL", LABEL, FONT_SMALL), 161, 80);
    s_bal = slider(info, 66, -100 / BAL_STEP, 100 / BAL_STEP, Track::Balance);
    lv_obj_set_pos(s_bal, 182, 82);
    follow_finger(s_bal);
    lv_obj_add_event_cb(s_bal, [](lv_event_t *e) {
        const int v = lv_slider_get_value(lv_event_get_target_obj(e));
        audio::set_balance(std::abs(v) <= 1 ? 0 : v * BAL_STEP);  // a step to either side is still the center: easy to hit
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    s_shuffle = led_button(info, "SHUFFLE", 62, 20);  // the classic words, untranslated
    lv_obj_set_pos(s_shuffle, 5, 106);
    lv_obj_add_event_cb(s_shuffle, [](lv_event_t *) {
        settings::update([](settings::Settings &s) { s.shuffle = !s.shuffle; });
    }, LV_EVENT_CLICKED, nullptr);
    s_repeat = led_button(info, "REPEAT", 64, 20);
    lv_obj_set_pos(s_repeat, 70, 106);
    lv_obj_add_event_cb(s_repeat, [](lv_event_t *) {
        settings::update([](settings::Settings &s) { s.play_mode = settings::PlayMode((int(s.play_mode) + 1) % 3); });
        show_play_mode();
    }, LV_EVENT_CLICKED, nullptr);
    s_eq = led_button(info, "EQ", 40, 20);
    lv_obj_set_pos(s_eq, 165, 106);
    lv_obj_add_event_cb(s_eq, [](lv_event_t *e) {
        settings::Eq eq = audio::eq();
        eq.on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
        audio::set_eq(eq);
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_t *pl = led_button(info, "PL", 40, 20);
    lv_obj_set_checkable(pl, false);
    lv_obj_set_pos(pl, 208, 106);
    lv_obj_add_event_cb(pl, [](lv_event_t *) { nav(Page::PL); }, LV_EVENT_CLICKED, nullptr);

    // Seek bar: podcast position, gold knob; empty for radio.
    s_seekbar = slider(tile, 470, 0, 1000, Track::Seek);
    lv_obj_set_pos(s_seekbar, 5, 171);
    lv_obj_add_event_cb(s_seekbar, [](lv_event_t *e) {
        const audio::Status st = audio::status();
        if (st.seekable && st.duration_ms)
            audio::seek(uint32_t(uint64_t(lv_slider_get_value(lv_event_get_target_obj(e))) * st.duration_ms / 1000));
    }, LV_EVENT_RELEASED, nullptr);

    // Transport bar: square steel buttons, eject (opens the station list or the podcasts), favorite, logo (About).
    lv_obj_t *bar = panel(tile, 0, 187, 480, 44, Bevel::Raised);
    const auto place = [](lv_obj_t *b, int x) { lv_obj_set_pos(b, x, 6); return b; };
    place(transport_button(bar, Control::Prev, 36, 32), 6);
    s_play = place(transport_button(bar, Control::Play, 36, 32), 44);
    s_pause = place(transport_button(bar, Control::Pause, 36, 32), 82);
    place(transport_button(bar, Control::Stop, 36, 32), 120);
    place(transport_button(bar, Control::Next, 36, 32), 158);
    place(transport_button(bar, Control::Eject, 36, 32), 202);
    s_speed = place(button(bar, "1x", 34, 32, FONT_SMALL), 242);  // podcasts
    lv_obj_add_event_cb(s_speed, [](lv_event_t *) {
        const auto *end = std::end(app::PODCAST_SPEEDS), *at = std::find(std::begin(app::PODCAST_SPEEDS), end, conf().podcast_speed);
        media::set_podcast_speed(at == end || at + 1 == end ? app::PODCAST_SPEEDS[0] : at[1]);
        show_play_mode();
    }, LV_EVENT_CLICKED, nullptr);
    s_seek[0] = place(button(bar, "<<15", 32, 32, FONT_SMALL), 280);
    lv_obj_add_event_cb(s_seek[0], [](lv_event_t *) {
        const audio::Status st = audio::status();
        audio::seek(st.position_ms > uint32_t(app::PODCAST_SEEK_SHORT_S) * 1000 ? st.position_ms - app::PODCAST_SEEK_SHORT_S * 1000 : 0);
    }, LV_EVENT_CLICKED, nullptr);
    s_seek[1] = place(button(bar, "30>>", 32, 32, FONT_SMALL), 316);
    lv_obj_add_event_cb(s_seek[1], [](lv_event_t *) {
        audio::seek(audio::status().position_ms + app::PODCAST_SEEK_LONG_S * 1000);
    }, LV_EVENT_CLICKED, nullptr);
    s_fav = led_button(bar, nullptr, 38, 24);  // LED on the left, a heart instead of the FAV label
    icon(s_fav, ICON_HEART);
    lv_obj_set_pos(s_fav, 352, 10);
    lv_obj_add_event_cb(s_fav, [](lv_event_t *) { media::toggle_favorite(); }, LV_EVENT_CLICKED, nullptr);
    // Sleep: backlight off to save power; a touch or the knob brings it back at the same brightness.
    lv_obj_t *sleep = button(bar, nullptr, 34, 24);
    lv_obj_center(icon(sleep, ICON_MOON));
    lv_obj_set_pos(sleep, 392, 10);
    lv_obj_add_event_cb(sleep, [](lv_event_t *) { screen_off(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *logo = app_logo(bar, Logo::Small);
    lv_obj_set_pos(logo, 430, 2);
    lv_obj_set_clickable(logo, true);
    lv_obj_set_ext_click_area(logo, 4);
    lv_obj_add_event_cb(logo, [](lv_event_t *) { nav(Page::About); }, LV_EVENT_CLICKED, nullptr);

    // Quick playlist preview: three rows visible, scrolls.
    s_preview = list(tile, 5, 235, 470, 81);
    fill_preview();

    lv_timer_create(refresh, 250, nullptr);
    refresh(nullptr);
}

void player_encoder(int steps, bool click, bool long_press)
{
    if (long_press) return nav(Page::PL);
    const bool dial = conf().encoder_dial == settings::EncoderDial::Station;
    if (steps) {
        if (dial) s_selected = std::clamp((s_selected < 0 ? current_index() : s_selected) + steps, 0, std::max(0, preview_count() - 1));
        else audio::set_volume(audio::volume() + steps * 2);
    }
    if (click) {
        if (dial && s_selected >= 0 && s_selected != current_index()) play_index(s_selected);
        else media::play_pause();
    }
}

}  // namespace ui
