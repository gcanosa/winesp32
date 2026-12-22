// News card (third tileview column): the newest headlines from every feed, by publication date, styled like the
// classic playlist. Knob: move the selection; press: open the story; long press: back to the player.
// Slides (settings.news_slides, the footer button switches): one headline at a time with its summary, moving on every
// NEWS_SLIDE_MS with a slide-and-fade; the knob steps through them, a tap or a press opens the story.
// The story is a submenu screen: title, source, age and summary on the left, a QR code of the link on the right (scan
// it to read the article on a phone), Prev / Next to page through without going back.
#include <algorithm>
#include <cstdio>

#include "news.h"
#include "settings.h"
#include "ui_internal.h"

namespace ui {
namespace {

std::vector<news::Item> s_items;
uint32_t s_shown_rev = ~0u;
lv_obj_t *s_tile, *s_title, *s_list, *s_footer;
int s_sel;
bool s_viewing;  // the card (or a story) is on screen; leaving it clears the NEW marks

lv_obj_t *s_slides, *s_slide_body, *s_slide_bar, *s_slide_pos;
int s_slide;
uint32_t s_slide_at;
lv_anim_t *s_slide_anim;
bool s_slides_on;
std::string s_tour_seen;  // the last headline a screensaver Tour showed (guid or link): the next visit goes on after it

bool slides_shown() { return s_slides_on || screensaver_on(); }  // a Tour reads from afar: always slides
std::string key(const news::Item &it) { return it.guid.empty() ? it.link : it.guid; }

int s_story;
lv_obj_t *s_text, *s_side, *s_pos;

// Recolor markup uses '#'; a source name may not.
std::string meta_line(const news::Item &it)
{
    std::string src = upper(it.source);
    std::erase(src, '#');
    std::string age = news::age(it.time);  // "now", "5m", "3h", "2d" or "12 Jan"
    if (const size_t sp = age.find(' '); sp != std::string::npos) age = age.substr(0, sp + 1) + tr(age.substr(sp + 1));
    else age = tr(age);
    return "#FFB000 " + src + "#" + (age.empty() ? "" : "  " + age);
}

lv_obj_t *new_badge(lv_obj_t *parent)
{
    lv_obj_t *b = label(parent, "NEW", LCD, FONT_SMALL);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, rgb(GREEN), 0);
    lv_obj_set_style_pad_hor(b, 3, 0);
    return b;
}

void select(int i, bool anim)
{
    if (s_items.empty()) return;
    i = std::clamp(i, 0, int(s_items.size()) - 1);
    if (lv_obj_t *old = lv_obj_get_child(s_list, s_sel)) lv_obj_remove_state(old, LV_STATE_CHECKED);
    s_sel = i;
    lv_obj_t *r = lv_obj_get_child(s_list, i);
    lv_obj_add_state(r, LV_STATE_CHECKED);
    lv_obj_scroll_to_view(r, anim ? LV_ANIM_ON : LV_ANIM_OFF);
}

void story_open(int index);

lv_obj_t *row(const news::Item &it, int index, bool marks)
{
    lv_obj_t *r = list_row(s_list, 0, "", nullptr, false, 46);
    lv_obj_clean(r);  // keep list_row's states (navy selection), lay out our own two lines
    lv_obj_set_layout(r, LV_LAYOUT_NONE);
    lv_obj_set_style_pad_ver(r, 3, 0);
    lv_obj_t *meta = label(r, meta_line(it).c_str(), LABEL, FONT_SMALL);
    lv_label_set_recolor(meta, true);
    lv_obj_t *title = lv_label_create(r);  // inherits the row's green / white
    lv_label_set_text(title, it.title.c_str());
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(title, 440, 30);  // two lines, then "..."
    lv_obj_set_pos(title, 0, 12);
    if (marks && it.fresh) lv_obj_align(new_badge(r), LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_event_cb(r, [](lv_event_t *e) {
        const int i = int(uintptr_t(lv_event_get_user_data(e)));
        select(i, false);
        story_open(i);
    }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(index)));
    return r;
}

void empty_state(const char *big, const char *small)
{
    lv_obj_t *b = label(s_list, big, AMBER, FONT_BIG);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(b, 90, 0);
    lv_obj_t *s = label(s_list, small, LABEL, FONT_UI);
    lv_obj_set_width(s, LV_PCT(100));
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s, LV_LABEL_LONG_MODE_WRAP);
}

// ----------------------------------------------------------------------------------------------- slides
constexpr int SLIDE_W = 470, SLIDE_BAR_W = 380, SLIDE_SHIFT = 60;

void fill_slide()
{
    lv_obj_clean(s_slide_body);
    lv_obj_set_width(s_slide_bar, 0);
    lv_label_set_text(s_slide_pos, "");
    if (s_items.empty()) {
        lv_obj_t *t = label(s_slide_body, "NO HEADLINES", AMBER, FONT_BIG);
        lv_obj_set_style_pad_top(t, 80, 0);
        return;
    }
    s_slide = std::clamp(s_slide, 0, int(s_items.size()) - 1);
    const news::Item &it = s_items[s_slide];
    lv_obj_t *head = hbox(s_slide_body, 6);
    lv_obj_t *meta = label(head, meta_line(it).c_str(), LABEL, FONT_SMALL);
    lv_label_set_recolor(meta, true);
    if (settings::get().news_mark_new && it.fresh) new_badge(head);
    lv_obj_t *title = lv_label_create(s_slide_body);
    lv_label_set_text(title, it.title.c_str());
    lv_obj_set_style_text_font(title, FONT_BIG, 0);
    lv_obj_set_style_text_color(title, rgb(GREEN), 0);
    lv_obj_set_style_text_line_space(title, 4, 0);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(title, SLIDE_W - 24, 4 * (lv_font_get_line_height(FONT_BIG) + 4));  // up to four lines
    if (!it.summary.empty()) {
        lv_obj_t *sum = lv_label_create(s_slide_body);
        lv_label_set_text(sum, it.summary.c_str());
        lv_obj_set_style_text_font(sum, FONT_UI, 0);
        lv_obj_set_style_text_color(sum, rgb(LABEL), 0);
        lv_obj_set_style_text_line_space(sum, 2, 0);
        lv_label_set_long_mode(sum, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(sum, SLIDE_W - 24);
        lv_obj_set_flex_grow(sum, 1);
    }
    lv_label_set_text_fmt(s_slide_pos, "%d / %d", s_slide + 1, int(s_items.size()));
    s_slide_at = lv_tick_get();
    if (screensaver_on() && page() == Page::News) s_tour_seen = key(it);
}

// Out to the left and fading (first half), the next headline in from the right (second half).
void slide_to(int index)
{
    if (s_items.empty() || s_slide_anim) return;
    const int n = int(s_items.size());
    index = (index % n + n) % n;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_slide_body);
    lv_anim_set_values(&a, 0, 512);
    lv_anim_set_duration(&a, 520);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_user_data(&a, reinterpret_cast<void *>(uintptr_t(index)));
    lv_anim_set_custom_exec_cb(&a, [](lv_anim_t *a, int32_t v) {
        auto *o = static_cast<lv_obj_t *>(a->var);
        if (v >= 256 && s_slide != int(uintptr_t(lv_anim_get_user_data(a)))) {
            s_slide = int(uintptr_t(lv_anim_get_user_data(a)));
            fill_slide();
        }
        const int t = v < 256 ? v : 512 - v;  // 0 = in place, 256 = gone
        lv_obj_set_style_translate_x(o, (v < 256 ? -1 : 1) * t * SLIDE_SHIFT / 256, 0);
        lv_obj_set_style_opa(o, lv_opa_t(255 - std::min(t, 255)), 0);
    });
    lv_anim_set_completed_cb(&a, [](lv_anim_t *) { s_slide_anim = nullptr; });
    s_slide_anim = lv_anim_start(&a);
}

void slides_build(lv_obj_t *tile)
{
    s_slides = panel(tile, 5, 29, SLIDE_W, 231, Bevel::Sunken, 2);
    lv_obj_set_clickable(s_slides, true);
    lv_obj_add_event_cb(s_slides, [](lv_event_t *) {
        if (s_items.empty()) return;
        select(s_slide, false);
        story_open(s_slide);
    }, LV_EVENT_CLICKED, nullptr);
    s_slide_body = box(s_slides, 10, 8, SLIDE_W - 20, 194);
    lv_obj_set_flex_flow(s_slide_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_slide_body, 8, 0);
    lv_obj_set_clickable(s_slide_body, false);  // taps go to the panel
    lv_obj_t *track = box(s_slides, 10, 212, SLIDE_BAR_W, 4);  // time left on this headline
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(track, rgb(0x14141F), 0);
    s_slide_bar = box(track, 0, 0, 0, 4);
    lv_obj_set_style_bg_opa(s_slide_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_slide_bar, rgb(GREEN), 0);
    s_slide_pos = label(s_slides, "", AMBER, FONT_SMALL);
    lv_obj_align(s_slide_pos, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
    lv_timer_create([](lv_timer_t *) {  // the progress bar, and the next slide when it's full
        if (s_slide_anim) return;
        if (!slides_shown() || page() != Page::News || s_items.empty()) {
            s_slide_at = lv_tick_get();  // coming back to the card: a full turn on the headline shown
            return;
        }
        const uint32_t el = lv_tick_elaps(s_slide_at);
        const int w = int(std::min<uint32_t>(el, app::NEWS_SLIDE_MS) * SLIDE_BAR_W / app::NEWS_SLIDE_MS);
        if (lv_obj_get_width(s_slide_bar) != w) lv_obj_set_width(s_slide_bar, w);
        if (el >= app::NEWS_SLIDE_MS) slide_to(s_slide + 1);
    }, 100, nullptr);
}

void show_mode()
{
    const bool slides = slides_shown();
    if (lv_obj_is_hidden(s_slides) == !slides && lv_obj_is_hidden(s_list) == slides) return;
    lv_obj_set_hidden(s_list, slides);
    lv_obj_set_hidden(s_slides, !slides);
}

void rebuild()
{
    s_shown_rev = news::revision();
    s_items = news::items();
    const std::vector<news::FeedState> feeds = news::feeds();
    const bool marks = settings::get().news_mark_new;
    lv_obj_clean(s_list);
    if (!settings::get().news_enabled && s_items.empty()) {
        empty_state("NEWS OFF", "Turn FETCH on in CFG > News, or in the Web Console.");
    } else if (feeds.empty() && s_items.empty()) {
        empty_state("NO FEEDS YET", "Add RSS or Atom feeds in CFG > News, or from the Web Console.");
    } else if (s_items.empty()) {
        const auto failed = std::find_if(feeds.begin(), feeds.end(), [](const news::FeedState &f) { return f.fetched && !f.ok; });
        const bool any_ok = std::any_of(feeds.begin(), feeds.end(), [](const news::FeedState &f) { return f.ok; });
        if (failed != feeds.end() && !any_ok) empty_state("NO HEADLINES", (failed->name + ": " + failed->error).c_str());
        else empty_state("FETCHING...", "Headlines appear once Wi-Fi is up and the feeds are read.");
    }
    for (int i = 0; i < int(s_items.size()); i++) row(s_items[i], i, marks);
    s_sel = std::min(s_sel, std::max(0, int(s_items.size()) - 1));
    if (!s_items.empty()) select(s_sel, false);

    lv_obj_clean(s_footer);
    const int fresh = int(std::count_if(s_items.begin(), s_items.end(), [](const news::Item &it) { return it.fresh; }));
    lv_label_set_text_fmt(pill(s_footer, "HEADLINES"), "%d", int(s_items.size()));
    lv_label_set_text_fmt(pill(s_footer, "FEEDS"), "%d", int(feeds.size()));
    if (marks) lv_label_set_text_fmt(pill(s_footer, "NEW"), "%d", fresh);
    lv_obj_t *spacer = box(s_footer, 0, 0, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_t *mode = button(s_footer, s_slides_on ? LV_SYMBOL_LIST " List" : LV_SYMBOL_PLAY " Slides", 76, 20, FONT_SMALL);
    lv_obj_add_event_cb(mode, [](lv_event_t *) {
        s_slides_on = !s_slides_on;
        settings::update([on = s_slides_on](settings::Settings &s) { s.news_slides = on; });
        s_slide_at = lv_tick_get();
        rebuild();
    }, LV_EVENT_CLICKED, nullptr);
    if (!s_items.empty()) {  // frees what FETCH left loaded after it was turned off
        lv_obj_t *clear = button(s_footer, LV_SYMBOL_TRASH " Clear", 60, 20, FONT_SMALL);
        lv_obj_add_event_cb(clear, [](lv_event_t *) { news::clear(); }, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_t *refresh = button(s_footer, LV_SYMBOL_REFRESH " Refresh", 76, 20, FONT_SMALL);
    lv_obj_add_event_cb(refresh, [](lv_event_t *) { news::refresh(); }, LV_EVENT_CLICKED, nullptr);
    if (!s_slide_anim) fill_slide();
    show_mode();
}

// ------------------------------------------------------------------------------------------------ story

void fill_story()
{
    const news::Item &it = s_items[s_story];
    lv_obj_clean(s_text);
    lv_obj_t *head = hbox(s_text, 6);
    lv_obj_t *meta = label(head, meta_line(it).c_str(), LABEL, FONT_SMALL);
    lv_label_set_recolor(meta, true);
    if (settings::get().news_mark_new && it.fresh) new_badge(head);
    lv_obj_t *title = label(s_text, it.title.c_str(), WHITE, FONT_UI);
    lv_obj_set_width(title, LV_PCT(100));
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_letter_space(title, 0, 0);
    if (!it.summary.empty()) {
        lv_obj_t *sum = label(s_text, it.summary.c_str(), LABEL, FONT_UI);
        lv_obj_set_width(sum, LV_PCT(100));
        lv_label_set_long_mode(sum, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_line_space(sum, 2, 0);
    }
    lv_obj_scroll_to_y(s_text, 0, LV_ANIM_OFF);

    lv_obj_clean(s_side);
    if (it.link.empty()) {
        lv_obj_center(label(s_side, "NO LINK", LABEL, FONT_SMALL));
    } else {
        lv_obj_t *qr = lv_qrcode_create(s_side);
        lv_qrcode_set_size(qr, 136);
        lv_qrcode_set_dark_color(qr, lv_color_black());
        lv_qrcode_set_light_color(qr, lv_color_white());
        lv_qrcode_set_quiet_zone(qr, true);  // scanners need the white margin
        lv_qrcode_update(qr, it.link.data(), uint32_t(it.link.size()));
        lv_obj_align(qr, LV_ALIGN_TOP_MID, 0, 6);
        lv_obj_t *scan = label(s_side, "SCAN TO READ", AMBER, FONT_SMALL);
        lv_obj_set_style_text_letter_space(scan, 1, 0);
        lv_obj_align(scan, LV_ALIGN_TOP_MID, 0, 152);
        std::string host = it.link.substr(it.link.find("://") == std::string::npos ? 0 : it.link.find("://") + 3);
        host = host.substr(0, host.find('/'));
        if (host.rfind("www.", 0) == 0) host = host.substr(4);
        lv_obj_t *h = label(s_side, host.c_str(), GREEN, FONT_MONO);
        lv_obj_set_width(h, 140);
        lv_label_set_long_mode(h, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(h, LV_ALIGN_TOP_MID, 0, 170);
    }
    lv_label_set_text_fmt(s_pos, "%d / %d", s_story + 1, int(s_items.size()));
}

void story_step(int delta)
{
    const int next = std::clamp(s_story + delta, 0, int(s_items.size()) - 1);
    if (next == s_story) return;
    s_story = next;
    select(next, false);  // the card follows, so going back lands on the last story read
    fill_story();
}

void story_open(int index)
{
    if (index < 0 || index >= int(s_items.size())) return;
    s_story = index;
    set_page(Page::Story);
    lv_obj_t *scr = screen();
    lv_group_t *group = lv_group_create();
    titlebar(scr, trf("NEWS // %s", upper(s_items[index].source).c_str()).c_str(), Page::Story);

    s_text = panel(scr, 5, 29, 305, 252, Bevel::Sunken, 2);
    scrollbar(s_text);
    lv_obj_set_flex_flow(s_text, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_text, 8, 0);
    lv_obj_set_style_pad_right(s_text, 12, 0);  // clear of the scrollbar
    lv_obj_set_style_pad_row(s_text, 6, 0);
    s_side = panel(scr, 315, 29, 160, 252, Bevel::Raised);

    lv_group_set_default(group);
    lv_obj_t *bar = hbox(scr, 4);
    lv_obj_set_pos(bar, 5, 287);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_LEFT " News", 80, 26, FONT_SMALL), [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_UP " Prev", 70, 26, FONT_SMALL), [](lv_event_t *) { story_step(-1); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *next = button(bar, LV_SYMBOL_DOWN " Next", 70, 26, FONT_SMALL);
    lv_obj_add_event_cb(next, [](lv_event_t *) { story_step(1); }, LV_EVENT_CLICKED, nullptr);
    lv_group_set_default(nullptr);
    lv_group_focus_obj(next);  // knob press pages through the stories
    s_pos = pill(scr, nullptr);
    lv_obj_align(lv_obj_get_parent(s_pos), LV_ALIGN_BOTTOM_RIGHT, -5, -10);

    lv_obj_add_event_cb(scr, [](lv_event_t *) { s_text = s_side = s_pos = nullptr; }, LV_EVENT_DELETE, nullptr);
    fill_story();
    submenu_opened(scr, group);
}

}  // namespace

void news_build(lv_obj_t *tile)
{
    s_tile = tile;
    s_title = titlebar(tile, "WINESP32 NEWS", Page::News);
    s_list = list(tile, 5, 29, 470, 231);
    lv_obj_set_style_pad_all(s_list, 2, 0);
    s_slides_on = settings::get().news_slides;
    slides_build(tile);
    s_footer = hbox(tile, 4);
    lv_obj_set_pos(s_footer, 5, 263);
    lv_obj_set_width(s_footer, 470);
    mini_player(tile);
    rebuild();
    lv_timer_create([](lv_timer_t *) {
        const Page p = page();
        if ((p == Page::News || p == Page::Story) && !screensaver_on()) {  // a Tour passing by doesn't count as read
            s_viewing = true;
        } else if (s_viewing) {
            s_viewing = false;
            news::mark_viewed();
        }
        // ponytail: a refresh lands while the story view is open -> it keeps the old list until closed
        if (news::revision() != s_shown_rev && p != Page::Story) rebuild();
        show_mode();  // back to the list after a Tour
    }, 1000, nullptr);
}

void news_tour_arrive()
{
    if (s_items.empty() || s_slide_anim) return show_mode();
    const auto seen = std::find_if(s_items.begin(), s_items.end(), [](const news::Item &it) { return key(it) == s_tour_seen; });
    // After the last one seen (newer headlines that arrived meanwhile come round after the oldest); from the top
    // when it has dropped out of the list, or on the first visit.
    s_slide = seen == s_items.end() ? 0 : int(seen - s_items.begin() + 1) % int(s_items.size());
    show_mode();
    fill_slide();
    s_tour_seen = key(s_items[s_slide]);  // shown from now, though page() turns News only with the tile
}

void news_rebuild()
{
    lv_obj_delete(s_title);  // the title too, for a language change
    s_title = titlebar(s_tile, "WINESP32 NEWS", Page::News);
    rebuild();
}

void news_encoder(int steps, bool click, bool long_press)
{
    if (slides_shown()) {
        if (steps) slide_to(s_slide + steps);
        if (click && !s_items.empty()) select(s_slide, false), story_open(s_slide);
    } else {
        if (steps) select(s_sel + steps, true);
        if (click) story_open(s_sel);
    }
    if (long_press) show_tile(0);
}

}  // namespace ui
