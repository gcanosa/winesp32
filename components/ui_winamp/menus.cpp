// PL (playlist: favorites, stations, saved podcasts, station search) and POD (podcast search, feeds, episodes) submenus, plus the
// Diagnostics screen used for board bring-up. Network work (search, RSS) runs as net jobs; results come back
// under the LVGL lock and are dropped if the screen was closed or moved on meanwhile (s_gen).
#include <cstdio>
#include <functional>
#include <memory>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_heap_caps.h"
#include "media.h"
#include "net.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi.h"
#include "wifi_setup.h"

namespace ui {
namespace {

lv_obj_t *bottom_back(lv_obj_t *scr)
{
    lv_obj_t *b = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(b, 5, 287);
    lv_obj_add_event_cb(b, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    return b;
}

lv_obj_t *corner_pill(lv_obj_t *scr, const char *key)
{
    lv_obj_t *v = pill(scr, key);
    lv_obj_align(lv_obj_get_parent(v), LV_ALIGN_BOTTOM_RIGHT, -5, -10);
    return v;
}

// Defers fn out of the current widget event (it may delete that widget).
void later(std::function<void()> fn)
{
    lv_async_call([](void *p) {
        auto *f = static_cast<std::function<void()> *>(p);
        (*f)();
        delete f;
    }, new std::function<void()>(std::move(fn)));
}

lv_obj_t *tab_bar(lv_obj_t *parent, std::initializer_list<const char *> names, int active, void (*on_pick)(int))
{
    lv_obj_t *bar = hbox(parent, 2);
    lv_obj_set_pos(bar, 5, 29);
    int i = 0;
    for (const char *n : names) {
        lv_obj_t *b = button(bar, n, 92, 20, FONT_SMALL);
        if (i == active) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_set_user_data(b, reinterpret_cast<void *>(on_pick));
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            auto *pick = reinterpret_cast<void (*)(int)>(lv_obj_get_user_data(lv_event_get_target_obj(e)));
            const int index = int(uintptr_t(lv_event_get_user_data(e)));
            later([pick, index] { pick(index); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        i++;
    }
    return bar;
}

// ----------------------------------------------------------------------------------------------------- PL

enum PlTab { FAVORITES, STATIONS, PODCASTS, SEARCH };
PlTab s_pl_tab = STATIONS;
lv_obj_t *s_pl_scr, *s_pl_list, *s_pl_count, *s_pl_tabs, *s_pl_entry;
lv_group_t *s_pl_group;
uint32_t s_pl_gen;                  // bumped on close: drops a late search result
std::string s_find, s_find_status;  // last station search and its outcome ("" = results shown)
std::vector<media::Station> s_found;

void pl_fill(int tab);

// Station search (radio-browser.info): keyboard over the list, then results; picking one adds it to Stations and plays.
void station_search()
{
    lv_group_set_default(s_pl_group);
    s_pl_entry = box(s_pl_scr, 5, 29, 470, 251);
    lv_obj_set_style_bg_opa(s_pl_entry, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_pl_entry, rgb(CHASSIS), 0);
    text_entry(s_pl_entry, "Station name (radio-browser.info)", s_find.c_str(), [](const std::string *text) {
        lv_obj_delete(s_pl_entry);
        s_pl_entry = nullptr;
        if (text && !text->empty()) {
            s_find = *text;
            s_found.clear();
            s_find_status = "Searching \"" + s_find + "\"...";
            net::post([gen = s_pl_gen, q = s_find] {
                std::string error;
                std::vector<media::Station> found = media::search_stations(q, &error);
                if (!bsp::lock()) return;
                if (gen == s_pl_gen && s_pl_scr) {
                    s_found = std::move(found);
                    s_find_status = s_found.empty() ? error : "";
                    if (s_pl_tab == SEARCH && !s_pl_entry) pl_fill(SEARCH);
                }
                bsp::unlock();
            });
        }
        pl_fill(SEARCH);
    });
    lv_group_set_default(nullptr);
}

void search_rows(lv_obj_t *&focus, int &count)
{
    lv_obj_t *again = list_row(s_pl_list, 0, s_find.empty() ? LV_SYMBOL_KEYBOARD "  Search stations by name..."
                                                           : (LV_SYMBOL_KEYBOARD "  New search  (last: " + s_find + ")").c_str(), "", false);
    lv_obj_add_event_cb(again, [](lv_event_t *) { later(station_search); }, LV_EVENT_CLICKED, nullptr);
    focus = again;
    if (!s_find_status.empty()) label(s_pl_list, ("  " + s_find_status).c_str(), s_find_status.starts_with("Searching") ? GREEN : AMBER, FONT_SMALL);
    for (int i = 0; i < int(s_found.size()); i++, count++) {
        const media::Station &st = s_found[i];
        const std::string meta = st.genre + (st.genre.empty() || st.country.empty() ? "" : " - ") + st.country;
        lv_obj_t *r = list_row(s_pl_list, i + 1, st.name.c_str(), meta.c_str(), false);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            if (i < int(s_found.size())) media::play_station(media::add_station(s_found[i]));
            later(back);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        if (i == 0) focus = r;
    }
}

void pl_fill(int tab)
{
    s_pl_tab = PlTab(tab);
    for (uint32_t i = 0; i < lv_obj_get_child_count(s_pl_tabs); i++)
        lv_obj_set_state(lv_obj_get_child(s_pl_tabs, i), LV_STATE_CHECKED, int(i) == tab);
    lv_obj_clean(s_pl_list);
    lv_group_set_default(s_pl_group);
    lv_obj_t *focus = nullptr;
    int count = 0;
    const media::Now now = media::now();
    if (s_pl_tab == SEARCH) {
        search_rows(focus, count);
    } else if (s_pl_tab == PODCASTS) {
        const std::vector<media::Podcast> pods = media::subscriptions();
        for (int i = 0; i < int(pods.size()); i++, count++) {
            lv_obj_t *r = list_row(s_pl_list, i + 1, pods[i].title.c_str(), pods[i].author.c_str(),
                                   now.mode == media::Mode::Podcast && now.podcast.feed_url == pods[i].feed_url);
            lv_obj_add_event_cb(r, [](lv_event_t *e) {
                const int i = int(uintptr_t(lv_event_get_user_data(e)));
                later([i] { pod_show_podcast(i); });
            }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        }
        if (!count) label(s_pl_list, "  No subscriptions yet: search in POD.", LABEL, FONT_SMALL);
    } else {
        const std::vector<media::Station> list = media::stations();
        for (int i = 0; i < int(list.size()); i++) {
            if (s_pl_tab == FAVORITES && !list[i].favorite) continue;
            const bool current = now.mode == media::Mode::Radio && now.station == i;
            lv_obj_t *r = list_row(s_pl_list, i + 1, list[i].name.c_str(), list[i].genre.c_str(), current);
            lv_obj_add_event_cb(r, [](lv_event_t *e) {
                media::play_station(int(uintptr_t(lv_event_get_user_data(e))));
                later(back);
            }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
            if (current) focus = r;
            count++;
        }
        if (!count && s_pl_tab == FAVORITES) label(s_pl_list, "  No favorites: press FAV while a station plays.", LABEL, FONT_SMALL);
    }
    lv_group_set_default(nullptr);
    if (focus) {
        lv_group_focus_obj(focus);
        lv_obj_scroll_to_view(focus, LV_ANIM_OFF);
    }
    lv_label_set_text_fmt(s_pl_count, "%d", count);
}

// ---------------------------------------------------------------------------------------------------- POD

lv_obj_t *s_pod_scr, *s_pod_body, *s_pod_status;
lv_group_t *s_pod_group;
uint32_t s_gen;  // bumped on every view change and on close: late net results for an old view are dropped
media::Directory s_dir = media::Directory::ITunes;
std::vector<media::Podcast> s_results;
media::Podcast s_show;
std::vector<media::Episode> s_episodes;
std::string s_entry;
void (*s_on_entry)(const std::string &);

void pod_home();
void pod_episodes();

void set_status(const std::string &text, uint32_t color = GREEN)
{
    lv_label_set_text(s_pod_status, text.c_str());
    lv_obj_set_style_text_color(s_pod_status, rgb(color), 0);
}

// Starts a new view: clears the body, makes new controls join the encoder group.
void begin_view()
{
    s_gen++;
    lv_obj_clean(s_pod_body);
    lv_group_set_default(s_pod_group);
    s_pod_status = label(s_pod_body, "", GREEN, FONT_SMALL);
    lv_label_set_long_mode(s_pod_status, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s_pod_status, 460);
    lv_obj_set_pos(s_pod_status, 2, 26);
}

// Runs work on the net task; done() runs back on the UI only if this view is still showing.
void run(std::function<void()> work, std::function<void()> done)
{
    net::post([gen = s_gen, work = std::move(work), done = std::move(done)] {
        work();
        if (!bsp::lock()) return;
        if (gen == s_gen && s_pod_scr) {
            lv_group_set_default(s_pod_group);
            done();
            lv_group_set_default(nullptr);
        }
        bsp::unlock();
    });
}

void ask(const char *prompt, const char *initial, void (*on_entry)(const std::string &))
{
    s_on_entry = on_entry;
    begin_view();
    lv_obj_set_pos(label(s_pod_body, prompt, GREEN), 2, 2);
    lv_obj_t *ta = lv_textarea_create(s_pod_body);
    style_textarea(ta);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_text(ta, initial);
    lv_obj_set_width(ta, 466);
    lv_obj_set_pos(ta, 0, 20);
    lv_obj_t *kb = lv_keyboard_create(s_pod_body);
    style_keyboard(kb);
    lv_obj_set_size(kb, 470, 196);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);
    lv_group_focus_obj(kb);
    lv_obj_add_event_cb(ta, [](lv_event_t *e) {
        s_entry = lv_textarea_get_text(lv_event_get_target_obj(e));
        later([] { s_on_entry(s_entry); });
    }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ta, [](lv_event_t *) { later(pod_home); }, LV_EVENT_CANCEL, nullptr);
    lv_group_set_default(nullptr);
}

void open_show(const media::Podcast &p)
{
    s_show = p;
    s_episodes.clear();
    pod_episodes();
    set_status("Loading " + p.title + "...");
    auto feed = std::make_shared<media::Feed>();
    auto error = std::make_shared<std::string>();
    auto ok = std::make_shared<bool>();
    run([feed, error, ok, url = p.feed_url] { *ok = media::fetch_feed(url, *feed, error.get()); },
        [feed, error, ok] {
            if (!*ok) return set_status("Could not load feed: " + *error, AMBER);
            if (s_show.title.empty()) s_show.title = feed->title;  // manual RSS URL
            if (s_show.author.empty()) s_show.author = feed->author;
            s_episodes = std::move(feed->episodes);
            pod_episodes();
        });
}

void search(const std::string &query)
{
    if (query.empty()) return pod_home();
    s_results.clear();
    pod_home();
    set_status("Searching \"" + query + "\"...");
    auto res = std::make_shared<std::vector<media::Podcast>>();
    auto error = std::make_shared<std::string>();
    run([res, error, query, dir = s_dir] { *res = media::search(query, dir, error.get()); },
        [res, error] {
            s_results = std::move(*res);
            pod_home();
            if (s_results.empty()) set_status(*error, AMBER);
        });
}

void pod_home()
{
    begin_view();
    lv_obj_t *bar = hbox(s_pod_body, 4);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_KEYBOARD " Search", 84, 22, FONT_SMALL), [](lv_event_t *) {
        later([] { ask("Search podcasts", "", search); });
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *dirs = hbox(bar, 0);
    for (int i = 0; i < 3; i++) {
        static const char *const names[] = {"iTunes", "PodIndex", "Fyyd"};
        lv_obj_t *b = button(dirs, names[i], 66, 22, FONT_SMALL);
        if (i == int(s_dir)) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            s_dir = media::Directory(uintptr_t(lv_event_get_user_data(e)));
            lv_obj_t *box = lv_obj_get_parent(lv_event_get_target_obj(e));
            for (uint32_t k = 0; k < lv_obj_get_child_count(box); k++)
                lv_obj_set_state(lv_obj_get_child(box, k), LV_STATE_CHECKED, int(k) == int(s_dir));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    lv_obj_add_event_cb(button(bar, "RSS URL...", 84, 22, FONT_SMALL), [](lv_event_t *) {
        later([] {
            ask("Feed URL (https://...)", "https://", [](const std::string &url) {
                if (url.size() < 10) return pod_home();
                open_show({"", "", url, ""});
            });
        });
    }, LV_EVENT_CLICKED, nullptr);

    const bool results = !s_results.empty();
    const std::vector<media::Podcast> shows = results ? s_results : media::subscriptions();
    lv_obj_t *l = list(s_pod_body, 0, 40, 470, 211);
    for (int i = 0; i < int(shows.size()); i++) {
        const std::string meta = media::subscribed(shows[i].feed_url) && results ? LV_SYMBOL_OK : "";
        lv_obj_t *r = list_row(l, i + 1, shows[i].title.c_str(), meta.c_str(), false);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            later([i] {
                const std::vector<media::Podcast> shows = s_results.empty() ? media::subscriptions() : s_results;
                if (i < int(shows.size())) open_show(shows[i]);
            });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    set_status(results ? std::to_string(shows.size()) + " results" : shows.empty() ? "Search a directory, or add a feed by URL." : "SUBSCRIPTIONS");
    lv_group_set_default(nullptr);
}

void pod_episodes()
{
    begin_view();
    lv_obj_t *bar = hbox(s_pod_body, 4);
    lv_obj_add_event_cb(button(bar, LV_SYMBOL_LEFT " Shows", 70, 22, FONT_SMALL), [](lv_event_t *) { later(pod_home); },
                        LV_EVENT_CLICKED, nullptr);
    lv_obj_t *sub = button(bar, media::subscribed(s_show.feed_url) ? "Unsubscribe" : "Subscribe", 90, 22, FONT_SMALL);
    lv_obj_add_event_cb(sub, [](lv_event_t *e) {
        lv_obj_t *label = lv_obj_get_child(lv_event_get_target_obj(e), 0);
        if (media::subscribed(s_show.feed_url)) media::unsubscribe(s_show.feed_url);
        else if (!s_show.title.empty()) media::subscribe(s_show);
        lv_label_set_text(label, media::subscribed(s_show.feed_url) ? "Unsubscribe" : "Subscribe");
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *title = label(bar, s_show.title.c_str(), AMBER, FONT_UI);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(title, 290);

    lv_obj_t *l = list(s_pod_body, 0, 40, 470, 211);
    const media::Now now = media::now();
    for (int i = 0; i < int(s_episodes.size()); i++) {
        const media::Episode &ep = s_episodes[i];
        const uint32_t resume = media::resume_ms(ep.url) / 1000;
        char meta[32];
        if (resume) snprintf(meta, sizeof meta, LV_SYMBOL_PLAY "%lu:%02lu", (unsigned long)(resume / 60), (unsigned long)(resume % 60));
        else if (ep.duration_s) snprintf(meta, sizeof meta, "%lum", (unsigned long)((ep.duration_s + 59) / 60));
        else snprintf(meta, sizeof meta, "%s", ep.date.c_str());
        lv_obj_t *r = list_row(l, i + 1, ep.title.c_str(), meta, now.mode == media::Mode::Podcast && now.episode.url == ep.url);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            media::play_episode(s_show, s_episodes, int(uintptr_t(lv_event_get_user_data(e))));
            later(back);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    if (!s_episodes.empty()) set_status(s_show.author + (s_show.author.empty() ? "" : "  -  ") + std::to_string(s_episodes.size()) + " episodes");
    lv_group_set_default(nullptr);
}

}  // namespace

lv_obj_t *pl_open()
{
    lv_obj_t *scr = s_pl_scr = screen();
    s_pl_group = lv_group_create();
    titlebar(scr, "WINAMP PLAYLIST", Page::PL);
    lv_group_set_default(s_pl_group);
    s_pl_tabs = tab_bar(scr, {"Favorites", "Stations", "Podcasts", LV_SYMBOL_KEYBOARD " Search"}, s_pl_tab, [](int tab) {
        pl_fill(tab);
        if (tab == SEARCH && s_find.empty()) station_search();  // nothing to show yet: straight to the keyboard
    });
    s_pl_list = list(scr, 5, 54, 470, 226);
    bottom_back(scr);
    s_pl_count = corner_pill(scr, "ITEMS");
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        s_pl_scr = s_pl_entry = nullptr;
        s_pl_gen++;
    }, LV_EVENT_DELETE, nullptr);
    pl_fill(s_pl_tab);
    submenu_opened(scr, s_pl_group);
    return scr;
}

lv_obj_t *pod_open()
{
    lv_obj_t *scr = s_pod_scr = screen();
    s_pod_group = lv_group_create();
    titlebar(scr, "WINAMP PODCASTS", Page::POD);
    s_pod_body = box(scr, 5, 29, 470, 251);
    lv_group_set_default(s_pod_group);
    bottom_back(scr);
    lv_group_set_default(nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        s_pod_scr = nullptr;
        s_gen++;
    }, LV_EVENT_DELETE, nullptr);
    const media::Now now = media::now();
    if (now.mode == media::Mode::Podcast && !now.podcast.feed_url.empty()) {  // reopen on the show playing
        s_show = now.podcast;
        s_episodes = media::episodes();
        pod_episodes();
    } else {
        pod_home();
    }
    submenu_opened(scr, s_pod_group);
    return scr;
}

void pod_show_podcast(int subscription)
{
    const std::vector<media::Podcast> pods = media::subscriptions();
    if (subscription < 0 || subscription >= int(pods.size())) return;
    nav(Page::POD);
    open_show(pods[subscription]);
}

// Diagnostics: everything needed to check a fresh board by eye. Corner labels show orientation, swatches show
// RGB order and inversion, the readout shows touch coordinates, encoder, SD, power, Wi-Fi, audio and memory.
lv_obj_t *diag_open()
{
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_text_color(scr, lv_color_white(), 0);
    lv_obj_set_style_text_font(scr, FONT_UI, 0);
    lv_group_t *g = lv_group_create();
    static const char *const corners[] = {"TL", "TR", "BL", "BR"};
    static const lv_align_t aligns[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT, LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT};
    for (int i = 0; i < 4; i++) lv_obj_align(label(scr, corners[i], WHITE), aligns[i], 0, 0);
    const uint32_t swatches[] = {0xFF0000, 0x00FF00, 0x0000FF};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *sw = panel(scr, 0, 0, 60, 24, Bevel::Raised, 0);
        lv_obj_set_style_bg_color(sw, rgb(swatches[i]), 0);
        lv_obj_align(sw, LV_ALIGN_TOP_MID, (i - 1) * 70, 6);
    }
    static lv_obj_t *info;
    info = label(scr, "", WHITE, FONT_UI);
    lv_obj_set_width(info, 340);
    lv_obj_align(info, LV_ALIGN_LEFT_MID, 12, 0);

    // Touch-only buttons on the right; the encoder (group in edit mode) drives the brightness slider.
    struct Btn {
        const char *text;
        lv_event_cb_t cb;
    };
    const Btn btns[] = {
        {LV_SYMBOL_WIFI " Wi-Fi", [](lv_event_t *) { open_wifi_setup(); }},
        {LV_SYMBOL_PLAY " / " LV_SYMBOL_STOP, [](lv_event_t *) {
             const audio::State st = audio::status().state;
             if (st == audio::State::Stopped || st == audio::State::Error) audio::play(app::TEST_STREAM_URL);
             else audio::stop();
         }},
        {LV_SYMBOL_LEFT " Exit", [](lv_event_t *) { back(); }},
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = button(scr, btns[i].text, 100, 32);
        lv_obj_align(b, LV_ALIGN_RIGHT_MID, -10, -50 + i * 44);
        lv_obj_add_event_cb(b, btns[i].cb, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_t *s = slider(scr, 360, 5, 100);
    lv_obj_align(s, LV_ALIGN_BOTTOM_MID, 0, -32);
    lv_slider_set_value(s, bsp::brightness(), LV_ANIM_OFF);
    lv_obj_add_event_cb(s, [](lv_event_t *e) {
        const int v = lv_slider_get_value(lv_event_get_target_obj(e));
        bsp::set_brightness(v);
        settings::update([v](settings::Settings &s) { s.brightness = v; });
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_group_add_obj(g, s);
    lv_group_set_editing(g, true);

    lv_timer_t *t = lv_timer_create([](lv_timer_t *) {
        lv_point_t p = {-1, -1};
        if (bsp::touch() && lv_indev_get_state(bsp::touch()) == LV_INDEV_STATE_PRESSED) lv_indev_get_point(bsp::touch(), &p);
        const bsp::PowerStatus pw = bsp::power_status();
        const bool pressed = bsp::encoder() && lv_indev_get_state(bsp::encoder()) == LV_INDEV_STATE_PRESSED;
        const wifi::Status w = wifi::status();
        const char *wstate = w.state == wifi::State::Connected ? "connected" : w.state == wifi::State::SetupAP ? "setup AP" : "connecting";
        static const char *const states[] = {"stopped", "connecting", "buffering", "playing", "paused", "reconnecting", "ERROR"};
        const audio::Status a = audio::status();
        const audio::Levels lv = audio::levels();
        lv_label_set_text_fmt(info,
                              "AUDIO   %s %s %dk %d Hz  buf %d%%  VU %d/%d\n        %s\n"
                              "WIFI    %s %s  %s  %d dBm\nTOUCH   %d, %d\nENCODER %s  (brightness %d%%)\nSD      %s\n"
                              "POWER   %s, BAT pin %.2f V\nHEAP    %u KB int, %u KB PSRAM",
                              states[int(a.state)], a.codec, a.bitrate_kbps, a.sample_rate, a.buffer_percent, lv.vu_left,
                              lv.vu_right, a.state == audio::State::Error ? a.error.c_str() : a.title.c_str(),
                              wstate, w.ssid.c_str(), w.ip.c_str(), w.rssi,
                              int(p.x), int(p.y), pressed ? "PRESSED" : "released", bsp::brightness(),
                              bsp::sd_mounted() ? "mounted at /sdcard" : "not mounted",
                              pw.source == bsp::PowerSource::External5V ? "EXT 5V" : "BATTERY", double(pw.battery_voltage),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    }, 200, nullptr);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) { lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e))); },
                        LV_EVENT_DELETE, t);
    submenu_opened(scr, g);
    return scr;
}

}  // namespace ui
