// Lyrics screen (a tap on the Player's scrolling title): karaoke when the words are timed and the song's place is known,
// else the words as a page, where a tap on the line being sung starts the karaoke. The knob stays the volume.
#include "lyrics.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "app_config.h"
#include "audio.h"
#include "media.h"
#include "ui_internal.h"

namespace ui {
namespace {

using lyrics::State, lyrics::View;

constexpr int CUR = 2;  // Karaoke::line of the one being sung

// The first `chars` characters in the lit color, the rest as the label is. LVGL measures each row as if no color were on,
// so a color is closed at the end of a row and opened again on the next (and the rows are broken here, by broken()).
std::string filled(const std::string &rows, int chars, uint32_t lit)
{
    char mark[12];
    snprintf(mark, sizeof mark, "#%06lX ", (unsigned long)lit);
    std::string out;
    bool on = false;
    for (const char c : rows) {
        if ((uint8_t(c) & 0xC0) != 0x80) {  // a new character
            const bool want = chars-- > 0 && c != '\n';
            if (want != on) out += want ? mark : "#", on = want;
        }
        out += c;
    }
    return on ? out + "#" : out;
}

// A line broken at spaces into rows of at most `width`. '#' would be a color mark: dropped.
std::string broken(std::string_view line, const lv_font_t *font, int width)
{
    std::string out, row;
    while (!line.empty()) {
        std::string word(line.substr(0, line.find(' ')));
        line.remove_prefix(std::min(word.size() + 1, line.size()));
        std::erase(word, '#');
        if (word.empty()) continue;
        lv_point_t size;
        const std::string longer = row.empty() ? word : row + " " + word;
        lv_text_get_size(&size, longer.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= width || row.empty()) row = longer;
        else out += row + "\n", row = word;
    }
    return out + row;
}

int length(const std::string &text)  // characters
{
    return int(std::count_if(text.begin(), text.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; }));
}

const char *or_note(const char *line) { return *line ? line : LV_SYMBOL_AUDIO; }

}  // namespace

void karaoke_build(Karaoke &k, lv_obj_t *parent, int x, int y, int w, bool taps)
{
    k = {};
    k.words = settings::get().lyrics_words;
    k.box = box(parent, x, y, w, Karaoke::H);
    static constexpr int Y[] = {2, 27, 54, 128, 154, 180}, LINE_H = 22, CUR_H = 68;  // the current line: up to two rows of 24 px
    for (int i = 0; i < 6; i++) {
        lv_obj_t *slot = box(k.box, 0, Y[i], w, i == CUR ? CUR_H : LINE_H);
        lv_obj_t *l = k.line[i] = lv_label_create(slot);
        lv_label_set_text(l, "");
        lv_obj_set_width(l, w - 12);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(l, i == CUR ? FONT_LINE : FONT_WORDS, 0);
        if (i == CUR) lv_label_set_recolor(l, true);
        else {
            lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(l, lv_font_get_line_height(FONT_WORDS));
            lv_obj_set_style_text_opa(l, i == 1 || i == 3 ? LV_OPA_COVER : i == 4 ? LV_OPA_70 : LV_OPA_50, 0);
        }
        lv_obj_center(l);
        lv_obj_set_clickable(slot, taps);
        if (!taps) continue;
        lv_obj_set_user_data(slot, &k);
        lv_obj_add_event_cb(slot, [](lv_event_t *e) {
            const auto *k = static_cast<Karaoke *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
            lyrics::sync_to(std::max(k->shown, 0) + int(intptr_t(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(intptr_t(i - CUR)));
    }
}

void karaoke_colors(Karaoke &k, uint32_t lit, uint32_t unlit)
{
    if (lit == k.lit && unlit == k.unlit) return;
    k.lit = lit, k.unlit = unlit;
    k.chars = -1;  // the fill carries its color in the text
    for (lv_obj_t *l : k.line) lv_obj_set_style_text_color(l, rgb(unlit), 0);
}

// The next line: every line glides up from where the one below it was.
void karaoke_glide(Karaoke &k)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, k.box);
    lv_anim_set_values(&a, 256, 0);
    lv_anim_set_duration(&a, 240);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, [](void *box, int32_t v) {
        static constexpr int FROM[] = {25, 50, 51, 26, 26, 26};  // px, between the middles of the lines (karaoke_build)
        for (int i = 0; i < 6; i++) lv_obj_set_style_translate_y(lv_obj_get_child(static_cast<lv_obj_t *>(box), i), FROM[i] * v / 256, 0);
    });
    lv_anim_start(&a);
}

void karaoke_show(Karaoke &k, const View &v)
{
    const lyrics::Text &t = *v.text;
    const int i = lyrics::detail::line_at(t, v.ms), cur = std::max(i, 0);
    if (i != k.shown || v.text != k.text) {
        if (i > 0 && i == k.shown + 1 && v.text == k.text) karaoke_glide(k);
        k.shown = i;
        k.text = v.text;
        k.chars = -1;
        for (int s = 0; s < 6; s++) {
            const int at = cur + s - CUR;
            if (s != CUR) lv_label_set_text(k.line[s], at >= 0 && at < t.count() ? or_note(t.line(at)) : "");
        }
        const int width = lv_obj_get_style_width(k.line[CUR], LV_PART_MAIN);
        const lv_font_t *font = FONT_LINE;
        k.rows = broken(or_note(t.line(cur)), font, width);
        if (std::count(k.rows.begin(), k.rows.end(), '\n') > 1) k.rows = broken(t.line(cur), font = FONT_WORDS, width);  // too long for two big rows
        lv_obj_set_style_text_font(k.line[CUR], font, 0);
    }
    const auto dots_to = [&](int line) {  // the seconds left to it, ten at most
        std::string dots;
        for (int s = std::min((int(t.lines[size_t(line)].ms) - v.ms + 999) / 1000, 10); s > 0; s--) dots += "\xE2\x80\xA2 ";
        return dots;
    };
    const bool pause = i >= 0 && !*t.line(i);
    if (pause) {  // the note, and the dots to the next words
        int next = i + 1;
        while (next < t.count() && !*t.line(next)) next++;
        std::string rows = LV_SYMBOL_AUDIO;
        if (next < t.count() && t.lines[size_t(next)].ms - t.lines[size_t(i)].ms >= app::LYRICS_BREAK_MS) rows += "  " + dots_to(next);
        if (rows != k.rows) k.rows = rows, k.chars = -1;
    }
    if (i < 0) {  // before the first line
        const std::string dots = dots_to(0);
        if (dots != lv_label_get_text(k.line[CUR - 1])) lv_label_set_text(k.line[CUR - 1], dots.c_str());
    }
    const int chars = i < 0 ? 0 : !k.words || pause ? length(k.rows) : int(lyrics::detail::line_progress(t, i, v.ms) * float(length(k.rows)) + 0.5f);
    if (chars == k.chars) return;
    k.chars = chars;
    lv_label_set_text(k.line[CUR], filled(k.rows, chars, k.lit).c_str());
}

namespace {

lv_obj_t *s_scr, *s_body, *s_page, *s_msg, *s_artist, *s_song, *s_src, *s_hint, *s_play, *s_time, *s_fill, *s_off, *s_keys[2];
Karaoke s_k;
std::shared_ptr<const lyrics::Text> s_page_text;  // what the page shows
std::shared_ptr<const lyrics::Text> s_pick;       // the text whose page is open to pick the line by hand, while timed
constexpr int LCD_Y = 27, LCD_H = 252, BAR_W = 60;

constexpr const char *THEMES[] = {"LCD", "AMBER", "COVER", "NEON", "BLUE", "PAPER", "RANDOM"};  // order = settings::LyricsTheme
constexpr LyricsColors COLORS[] = {
    {LCD, GREEN, 0x0E8A34, AMBER, LABEL},
    {0x0C0800, AMBER, 0x8A5E00, 0xFFD070, 0xC08A30},
    {LCD, GREEN, 0x0E8A34, AMBER, LABEL},  // COVER, with no cover
    {0x16062A, 0xFF4FD8, 0x2BB8C8, 0x00F0FF, 0xD8B8FF},
    {0x10208A, 0xFFE600, WHITE, 0xFFE600, WHITE},
    {0xF2E8D0, 0x1A1A1A, 0x8C8068, 0x8A2A12, 0x4A4436},
};
LyricsColors s_colors;
int s_dice;            // RANDOM: the one this song got
std::string s_rolled;  // that song

void paint()
{
    int theme = int(settings::get().lyrics_theme);
    if (theme == int(settings::LyricsTheme::Random)) theme = s_dice;
    const LyricsColors c = theme == int(settings::LyricsTheme::Cover) ? cover_colors(COLORS[theme]) : COLORS[theme];
    if (c == s_colors) return;
    s_colors = c;
    lv_obj_set_style_bg_color(s_body, rgb(c.bg), 0);
    for (lv_obj_t *l : {s_artist, s_hint}) lv_obj_set_style_text_color(l, rgb(c.artist), 0);
    for (lv_obj_t *l : {s_song, s_src, s_msg}) lv_obj_set_style_text_color(l, rgb(c.song), 0);
    lv_obj_set_style_text_color(s_page, rgb(c.lit), 0);  // its lines inherit it
    karaoke_colors(s_k, c.lit, c.unlit);
}

void set(lv_obj_t *l, const std::string &text)
{
    if (text != lv_label_get_text(l)) lv_label_set_text(l, text.c_str());
}

void fill_page(const lyrics::Text &t)
{
    lv_obj_clean(s_page);
    for (int i = 0; i < t.count(); i++) {
        lv_obj_t *l = lv_label_create(s_page);
        lv_label_set_text(l, t.line(i));
        lv_obj_set_width(l, 440);
        lv_obj_set_style_text_font(l, FONT_WORDS, 0);
        if (!t.synced) continue;
        lv_obj_set_clickable(l, true);
        lv_obj_add_event_cb(l, [](lv_event_t *e) {
            lyrics::sync_to(int(intptr_t(lv_event_get_user_data(e))));
            s_pick = nullptr;
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(intptr_t(i)));
    }
    lv_obj_scroll_to_y(s_page, 0, LV_ANIM_OFF);
}

void update(lv_timer_t *)
{
    const View v = lyrics::view();
    if (const std::string song = v.artist + v.song; !song.empty() && song != s_rolled) {
        s_rolled = song;
        s_dice = (s_dice + 1 + int(lv_rand(0, std::size(COLORS) - 2))) % int(std::size(COLORS));  // never the same twice
    }
    paint();
    const bool page = v.state == State::Ready && (!v.timed || s_pick == v.text);
    lv_obj_set_hidden(s_k.box, !v.timed || page);
    lv_obj_set_hidden(s_page, !page);
    lv_obj_set_hidden(s_msg, v.state == State::Ready);
    // Many stations send a title seconds off the sound. A tap on the right line is kept for the station.
    set(s_hint, page && v.text->synced ? tr("Tap the line you hear") : v.timed && v.radio && !v.offset_ms ? tr("Out of time? Tap the line you hear") : "");
    set(s_artist, v.artist);
    scroll_speed(s_artist);
    set(s_song, v.song);
    if (v.timed && !page) karaoke_show(s_k, v);
    else if (page && s_page_text != v.text) s_page_text = v.text, fill_page(*v.text);
    if (v.state != State::Ready)
        set(s_msg, v.state == State::None ? tr("Nothing with lyrics is playing.") : tr(v.state == State::Loading ? "Looking for the lyrics..." : "No lyrics for this one."));

    const audio::Status st = audio::status();
    using S = audio::State;
    const bool going = st.state != S::Stopped && st.state != S::Paused && st.state != S::Error;
    set(lv_obj_get_child(s_play, 0), going ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    const media::Now now = media::now();
    set(s_src, now.mode == media::Mode::Radio ? now.title : now.subtitle);  // the station; the folder or the show
    const uint32_t ms = v.radio ? uint32_t(std::max(int32_t(st.position_ms) - st.title_ms, int32_t(0))) : st.position_ms;
    set(s_time, time_text(ms));
    lv_obj_set_width(s_fill, st.duration_ms ? int(int64_t(BAR_W - 4) * std::min(st.position_ms, st.duration_ms) / st.duration_ms) : 0);
    char off[12] = "--";
    if (v.timed) snprintf(off, sizeof off, "%+.1fs", v.offset_ms / 1000.0);
    set(s_off, off);
    for (lv_obj_t *b : s_keys) lv_obj_set_state(b, LV_STATE_DISABLED, !v.timed);
}

}  // namespace

lv_obj_t *lyrics_open()
{
    s_scr = screen();
    titlebar(s_scr, "LYRICS", Page::Lyrics);
    s_body = panel(s_scr, 5, LCD_Y, 470, LCD_H, Bevel::Sunken);
    s_artist = label(s_body, "", AMBER, FONT_BIG);
    s_song = label(s_body, "", LABEL, FONT_UI);
    for (auto [l, y, w, h] : {std::tuple{s_artist, 5, 268, 17}, std::tuple{s_song, 23, 250, 15}}) {
        lv_label_set_long_mode(l, l == s_artist ? LV_LABEL_LONG_MODE_SCROLL_CIRCULAR : LV_LABEL_LONG_MODE_DOTS);  // 16 letters fit
        lv_obj_set_size(l, w, h);
        lv_obj_set_pos(l, 8, y);
    }
    s_src = label(s_body, "", LABEL, FONT_MONO);
    lv_label_set_long_mode(s_src, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(s_src, 174, 14);
    lv_obj_set_style_text_align(s_src, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(s_src, LV_ALIGN_TOP_RIGHT, -8, 8);
    karaoke_build(s_k, s_body, 0, 40, 466, true);
    s_colors = {};  // paint() sets them all
    s_page = box(s_body, 8, 42, 454, 188);
    lv_obj_set_flex_flow(s_page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_page, 3, 0);
    scrollbar(s_page);
    s_page_text = nullptr;
    s_msg = label(s_body, "", LABEL, FONT_WORDS);
    lv_obj_center(s_msg);
    s_hint = label(s_body, "", AMBER, FONT_SMALL);
    lv_obj_align(s_hint, LV_ALIGN_TOP_RIGHT, -8, 24);

    lv_obj_t *back_key = button(s_scr, LV_SYMBOL_LEFT " Player", 80, 28, FONT_SMALL);
    lv_obj_set_pos(back_key, 5, 286);
    lv_obj_add_event_cb(back_key, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    s_play = button(s_scr, LV_SYMBOL_PLAY, 40, 28);
    lv_obj_set_pos(s_play, 91, 286);
    lv_obj_add_event_cb(s_play, [](lv_event_t *) { media::play_pause(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *bar = panel(s_scr, 139, 295, BAR_W, 10, Bevel::Sunken);
    s_fill = canvas_obj(bar, 0, 6);
    lv_obj_set_pos(s_fill, 1, 1);
    lv_obj_set_style_bg_opa(s_fill, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_fill, rgb(SPEC_LO), 0);
    lv_obj_t *look = button(s_scr, THEMES[int(settings::get().lyrics_theme)], 54, 28, FONT_SMALL);
    lv_obj_set_pos(look, 205, 286);
    lv_obj_add_event_cb(look, [](lv_event_t *e) {
        const int next = (int(settings::get().lyrics_theme) + 1) % int(std::size(THEMES));
        settings::update([next](settings::Settings &s) { s.lyrics_theme = settings::LyricsTheme(next); });
        lv_label_set_text(lv_obj_get_child(lv_event_get_current_target_obj(e), 0), tr(THEMES[next]).c_str());
        paint();
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *fill = button(s_scr, s_k.words ? "WORD" : "LINE", 48, 28, FONT_SMALL);  // what lights up
    lv_obj_set_pos(fill, 263, 286);
    lv_obj_add_event_cb(fill, [](lv_event_t *e) {
        s_k.words = !s_k.words;
        s_k.chars = -1;
        settings::update([](settings::Settings &s) { s.lyrics_words = s_k.words; });
        lv_label_set_text(lv_obj_get_child(lv_event_get_current_target_obj(e), 0), tr(s_k.words ? "WORD" : "LINE").c_str());
    }, LV_EVENT_CLICKED, nullptr);
    s_time = label(s_scr, "", LABEL, FONT_UI);
    lv_obj_set_pos(s_time, 316, 293);
    for (int i = 0; i < 2; i++) {
        s_keys[i] = button(s_scr, i ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, 36, 28);
        lv_obj_set_pos(s_keys[i], i ? 439 : 347, 286);
        lv_obj_add_event_cb(s_keys[i], [](lv_event_t *e) { lyrics::nudge(int(intptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(intptr_t(i ? app::LYRICS_NUDGE_MS : -app::LYRICS_NUDGE_MS)));
    }
    s_off = label(panel(s_scr, 386, 287, 50, 26, Bevel::Sunken), "", GREEN, FONT_MONO);
    lv_obj_center(s_off);
    s_pick = nullptr;
    lv_obj_t *box = lv_obj_get_parent(s_off);  // far off: the whole text, to tap the line being sung
    lv_obj_set_clickable(box, true);
    lv_obj_add_event_cb(box, [](lv_event_t *) {
        const View v = lyrics::view();
        if (!v.timed) return;
        s_pick = s_pick ? nullptr : v.text;
        update(nullptr);
        if (!s_pick) return;
        lv_obj_update_layout(s_page);
        if (lv_obj_t *l = lv_obj_get_child(s_page, std::max(lyrics::detail::line_at(*v.text, v.ms), 0))) lv_obj_scroll_to_view(l, LV_ANIM_OFF);
    }, LV_EVENT_CLICKED, nullptr);

    lv_timer_t *timer = lv_timer_create(update, 100, nullptr);
    lv_obj_add_event_cb(s_scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        s_page_text = s_pick = s_k.text = nullptr;
    }, LV_EVENT_DELETE, timer);
    update(nullptr);
    submenu_opened(s_scr, lv_group_create());
    return s_scr;
}

void lyrics_encoder(int steps, bool click, bool long_press)
{
    if (long_press) return back();
    if (steps) audio::set_volume(audio::volume() + steps * 2);
    if (click) media::play_pause();
}

}  // namespace ui
