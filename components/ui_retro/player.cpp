// Main Player card (spec §4.3.1), coordinates from web/mockup.html.
#include <algorithm>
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

lv_obj_t *s_glyph, *s_timer, *s_state, *s_output, *s_marquee, *s_station, *s_kbps, *s_khz, *s_chan, *s_codec;
lv_obj_t *s_vol, *s_vol_val, *s_bri, *s_bri_val, *s_play, *s_pause, *s_seek[2], *s_preview, *s_fav, *s_mode;
int s_selected = -1;  // highlighted preview row (the station dial moves it); -1 = follow what is playing

int preview_count()
{
    return media::now().mode == media::Mode::Radio ? int(media::stations().size()) : int(media::episodes().size());
}

int current_index()
{
    const media::Now n = media::now();
    return n.mode == media::Mode::Radio ? n.station : n.episode_index;
}

void play_index(int i)
{
    const media::Now n = media::now();
    s_selected = -1;
    if (n.mode == media::Mode::Radio) media::play_station(i);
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
    lv_obj_clean(s_preview);
    const media::Now n = media::now();
    const int cur = current_index(), sel = s_selected < 0 ? cur : s_selected;
    if (n.mode == media::Mode::Radio) {
        const std::vector<media::Station> list = media::stations();
        for (int i = 0; i < int(list.size()); i++) {
            const std::string meta = (list[i].favorite ? LV_SYMBOL_OK " " : "") + list[i].genre;
            lv_obj_t *row = list_row(s_preview, i + 1, list[i].name.c_str(), meta.c_str(), i == cur, 27);
            if (i == sel) lv_obj_add_state(row, LV_STATE_CHECKED);
            lv_obj_add_event_cb(row, [](lv_event_t *e) { play_index(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        }
    } else {
        const std::vector<media::Episode> list = media::episodes();
        for (int i = 0; i < int(list.size()); i++) {
            const uint32_t resume = media::resume_ms(list[i].url);
            const std::string meta = resume ? LV_SYMBOL_PLAY " " + clock(resume) : list[i].date;
            lv_obj_t *row = list_row(s_preview, i + 1, list[i].title.c_str(), meta.c_str(), i == cur, 27);
            if (i == sel) lv_obj_add_state(row, LV_STATE_CHECKED);
            lv_obj_add_event_cb(row, [](lv_event_t *e) { play_index(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        }
    }
    if (sel >= 0 && sel < int(lv_obj_get_child_count(s_preview))) lv_obj_scroll_to_view(lv_obj_get_child(s_preview, sel), LV_ANIM_ON);
}

void set_slider_row(lv_obj_t *s, lv_obj_t *val, int v)
{
    if (!lv_obj_has_state(s, LV_STATE_PRESSED) && lv_slider_get_value(s) != v) lv_slider_set_value(s, v, LV_ANIM_OFF);
    char buf[8];
    snprintf(buf, sizeof buf, "%d", v);
    if (strcmp(lv_label_get_text(val), buf) != 0) lv_label_set_text(val, buf);
}

void set_text(lv_obj_t *l, const char *text)
{
    if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);  // avoid restarting the marquee
}

void refresh(lv_timer_t *)
{
    const audio::Status st = audio::status();
    using S = audio::State;
    const bool active = st.state != S::Stopped && st.state != S::Paused && st.state != S::Error;

    set_text(s_glyph, st.state == S::Paused ? LV_SYMBOL_PAUSE : active ? LV_SYMBOL_PLAY : LV_SYMBOL_STOP);
    const uint32_t s = st.position_ms / 1000;
    char buf[160];
    snprintf(buf, sizeof buf, "%02lu:%02lu", (unsigned long)(s / 60 % 100), (unsigned long)(s % 60));
    seg7_set(s_timer, buf);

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
    const settings::Settings conf = settings::get();
    set_text(s_output, tr(conf.audio_output == app::AudioOutput::OnboardCodec ? "ONBOARD" : "EXT I2S").c_str());

    const media::Now n = media::now();
    const bool radio = n.mode == media::Mode::Radio;
    std::string text = radio ? std::to_string(n.station + 1) + ". " + n.title : n.title;
    if (st.state == S::Error) text += " - ERROR: " + st.error;
    else if (radio) text += " - " + (st.title.empty() ? n.subtitle : st.title);
    set_text(s_marquee, text.c_str());
    if (radio) snprintf(buf, sizeof buf, "#FFB000 %s# %s", n.subtitle.c_str(), st.station.empty() ? n.title.c_str() : st.station.c_str());
    else if (st.duration_ms) snprintf(buf, sizeof buf, "#FFB000 %s# %s / %s", n.subtitle.c_str(), clock(st.position_ms).c_str(), clock(st.duration_ms).c_str());
    else snprintf(buf, sizeof buf, "#FFB000 %s#", n.subtitle.c_str());
    set_text(s_station, buf);
    set_text(lv_obj_get_child(s_mode, 0), radio ? "RADIO" : "PODCAST");
    lv_obj_set_state(s_fav, LV_STATE_DISABLED, !radio || n.station < 0);
    lv_obj_set_state(s_fav, LV_STATE_CHECKED, radio && n.favorite);

    snprintf(buf, sizeof buf, "%d kbps", st.bitrate_kbps);
    set_text(s_kbps, st.bitrate_kbps ? buf : "--- kbps");
    snprintf(buf, sizeof buf, "%d kHz", (st.sample_rate + 500) / 1000);
    set_text(s_khz, st.sample_rate ? buf : "-- kHz");
    set_text(s_chan, tr(st.channels == 0 ? "-----" : (st.channels == 1 || conf.channel_mode == app::ChannelMode::MonoDownmix) ? "MONO" : "STEREO").c_str());
    set_text(s_codec, *st.codec ? st.codec : "---");

    set_slider_row(s_vol, s_vol_val, audio::volume());
    set_slider_row(s_bri, s_bri_val, bsp::brightness());
    lv_obj_set_state(s_play, LV_STATE_CHECKED, active);
    lv_obj_set_state(s_pause, LV_STATE_CHECKED, st.state == S::Paused);
    for (lv_obj_t *b : s_seek) lv_obj_set_state(b, LV_STATE_DISABLED, !st.seekable);

    static uint32_t shown_rev = ~0u;
    static int shown_selected = -2;
    if (shown_rev != media::revision() || shown_selected != s_selected) {
        shown_rev = media::revision();
        shown_selected = s_selected;
        fill_preview();
    }
}

lv_obj_t *transport(lv_obj_t *parent, int x, const char *symbol, int w, lv_event_cb_t cb)
{
    lv_obj_t *b = button(parent, symbol, w, 40);
    lv_obj_set_pos(b, x, 7);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

lv_obj_t *slider_row(lv_obj_t *parent, int y, const char *name, int min, int max, lv_obj_t **value, lv_event_cb_t cb)
{
    lv_obj_set_pos(label(parent, name, LABEL, FONT_SMALL), 5, y + 2);
    lv_obj_t *s = slider(parent, 168, min, max);
    lv_obj_set_pos(s, 32, y + 4);
    lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_t *p = lv_obj_get_parent(*value = pill(parent, nullptr));
    lv_obj_set_pos(p, 208, y);
    lv_obj_set_width(p, 36);
    return s;
}

}  // namespace

void player_build(lv_obj_t *tile)
{
    titlebar(tile, "WINESP32", Page::Player);

    // Left LCD: state glyph, elapsed time, state text, spectrum.
    lv_obj_t *lcd = panel(tile, 5, 29, 210, 135, Bevel::Sunken, 2);
    s_glyph = label(lcd, LV_SYMBOL_STOP, GREEN, FONT_UI);
    lv_obj_set_pos(s_glyph, 8, 12);
    s_timer = seg7(lcd, 26, "00:00");
    lv_obj_set_pos(s_timer, 28, 7);
    s_state = label(lcd, "STOPPED", LABEL, FONT_MONO);
    lv_obj_align(s_state, LV_ALIGN_TOP_RIGHT, -7, 10);
    s_output = label(lcd, "", LABEL, FONT_MONO);
    lv_obj_align(s_output, LV_ALIGN_TOP_RIGHT, -7, 22);
    spectrum(lcd, 8, 43, 190, 84);

    // Right info box: marquee, station line, readout pills, volume and brightness.
    lv_obj_t *info = panel(tile, 221, 29, 254, 135, Bevel::Raised);
    lv_obj_t *marq = panel(info, 5, 5, 244, 22, Bevel::Sunken);
    s_marquee = label(marq, "", GREEN, FONT_BIG);
    lv_label_set_long_mode(s_marquee, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_width(s_marquee, 236);
    lv_obj_set_pos(s_marquee, 4, 3);
    s_station = label(info, "", LABEL, FONT_UI);
    lv_label_set_recolor(s_station, true);
    lv_label_set_long_mode(s_station, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(s_station, 242, lv_font_get_line_height(lv_obj_get_style_text_font(s_station, LV_PART_MAIN)));  // one line: DOTS needs a fixed height, else it wraps onto the pills
    lv_obj_set_pos(s_station, 6, 32);
    lv_obj_t *pills = hbox(info, 4);
    lv_obj_set_pos(pills, 5, 51);
    s_kbps = pill(pills, nullptr);
    s_khz = pill(pills, nullptr);
    s_chan = pill(pills, nullptr);
    s_codec = pill(pills, nullptr);
    lv_obj_set_style_text_color(s_codec, rgb(AMBER), 0);
    s_vol = slider_row(info, 78, "VOL", 0, app::MAX_VOLUME, &s_vol_val, [](lv_event_t *e) {
        audio::set_volume(lv_slider_get_value(lv_event_get_target_obj(e)));
    });
    s_bri = slider_row(info, 104, "BRI", 5, 100, &s_bri_val, [](lv_event_t *e) {
        const int v = lv_slider_get_value(lv_event_get_target_obj(e));
        bsp::set_brightness(v);
        settings::update([v](settings::Settings &s) { s.brightness = v; });
    });

    // Transport bar.
    lv_obj_t *bar = panel(tile, 0, 169, 480, 56, Bevel::Raised);
    transport(bar, 7, LV_SYMBOL_PREV, 42, [](lv_event_t *) { s_selected = -1, media::prev(); });
    s_play = transport(bar, 48, LV_SYMBOL_PLAY, 42, [](lv_event_t *) {
        const audio::State st = audio::status().state;
        if (st == audio::State::Paused) audio::resume();
        else if (st == audio::State::Stopped || st == audio::State::Error) media::play_pause();
    });
    s_pause = transport(bar, 89, LV_SYMBOL_PAUSE, 42, [](lv_event_t *) {
        if (audio::status().state != audio::State::Paused) media::play_pause();
    });
    transport(bar, 130, LV_SYMBOL_STOP, 42, [](lv_event_t *) { media::stop(); });
    transport(bar, 171, LV_SYMBOL_NEXT, 42, [](lv_event_t *) { s_selected = -1, media::next(); });
    s_seek[0] = transport(bar, 219, "<<15", 42, [](lv_event_t *) {
        const audio::Status st = audio::status();
        audio::seek(st.position_ms > uint32_t(app::PODCAST_SEEK_SHORT_S) * 1000 ? st.position_ms - app::PODCAST_SEEK_SHORT_S * 1000 : 0);
    });
    s_seek[1] = transport(bar, 260, "30>>", 42, [](lv_event_t *) {
        audio::seek(audio::status().position_ms + app::PODCAST_SEEK_LONG_S * 1000);
    });
    s_fav = transport(bar, 308, "FAV " LV_SYMBOL_OK, 54, [](lv_event_t *) { media::toggle_favorite(); });
    s_mode = transport(bar, 381, "RADIO", 92, [](lv_event_t *) {
        nav(media::now().mode == media::Mode::Radio ? Page::PL : Page::POD);
    });
    lv_obj_set_style_text_color(lv_obj_get_child(s_mode, 0), rgb(AMBER), 0);

    // Quick playlist preview: three rows visible, scrolls.
    s_preview = list(tile, 5, 230, 470, 85);
    fill_preview();

    lv_timer_create(refresh, 250, nullptr);
    refresh(nullptr);
}

void player_encoder(int steps, bool click, bool long_press)
{
    if (long_press) return nav(Page::PL);
    const bool dial = settings::get().encoder_dial == settings::EncoderDial::Station;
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
