// PL (playlist: favorites, stations, saved podcasts, Browse the radio-browser.info directory, Music on the SD card) and POD (podcast search, feeds, episodes) submenus, plus the
// Diagnostics screen used for board bring-up. Network work (search, RSS) runs as net jobs; results come back
// under the LVGL lock and are dropped if the screen was closed or moved on meanwhile (s_gen).
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <iterator>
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

lv_obj_t *tab_bar(lv_obj_t *parent, int x, int w, std::initializer_list<const char *> names, int active, void (*on_pick)(int))
{
    lv_obj_t *bar = hbox(parent, 2);
    lv_obj_set_pos(bar, x, 29);
    int i = 0;
    for (const char *n : names) {
        lv_obj_t *b = button(bar, n, w, 20, FONT_SMALL);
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

enum PlTab { FAVORITES, STATIONS, PODCASTS, BROWSE, MUSIC };
PlTab s_pl_tab = STATIONS;
lv_obj_t *s_pl_scr, *s_pl_list, *s_pl_count, *s_pl_tabs, *s_pl_entry;
lv_group_t *s_pl_group;

// ---- Browse (radio-browser.info): Popular / Trending / Top voted, genres, name search, all filtered by one country.
// Or SHOUTcast's directory (SOURCE row): name search, genres and its top list, no country or order, as in the Web Console.
// State outlives the screen, so reopening PL shows the last results; s_qid drops answers to superseded queries.
enum class BView : uint8_t { Home, Countries, Results };
BView s_bview = BView::Home;
std::string s_country, s_country_name;      // "" = anywhere
std::string s_title, s_status, s_cstatus;   // results heading; "Loading..." or an error ("" once rows are shown)
std::string s_last_name;                     // last name search, to edit
std::vector<media::Station> s_found;
std::vector<media::Country> s_countries;     // fetched once per boot
uint32_t s_qid;
bool s_shoutcast;  // Browse asks SHOUTcast instead of radio-browser.info
media::StationSort s_sort = media::StationSort::Default;  // of the results shown
bool s_flac;       // radio-browser: FLAC streams too

void pl_fill(int tab);

// ---- Music: the SD card's folders and playable files, from its root down. The folder outlives the screen.
std::string s_music_dir = app::SD_MOUNT;
std::vector<media::DirEntry> s_music;  // what the tab shows of it

void music_open(const std::string &dir)
{
    s_music_dir = dir;
    if (s_pl_scr && !s_pl_entry) pl_fill(MUSIC);
}

std::string upper(std::string s)
{
    for (char &c : s) c = char(toupper(static_cast<unsigned char>(c)));
    return s;
}

// The queue (files picked by long press) is shown as a pseudo folder of the card's root.
constexpr const char QUEUE_VIEW[] = "queue:";
constexpr const char SONGS_VIEW[] = "songs:";  // what the radio played (media::song_log)
// The playlists too: the list of them, and one of them ("playlist:" + its index), which work without a card.
constexpr const char PLAYLISTS_VIEW[] = "playlists:", PLAYLIST_VIEW[] = "playlist:";
int s_open_list;  // the playlist PLAYLIST_VIEW shows

lv_obj_t *back_row(const std::string &text, std::function<void()> go)
{
    lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_LEFT "  " + text).c_str(), "", false);
    lv_obj_set_style_text_color(r, rgb(AMBER), 0);
    auto *fn = new std::function<void()>(std::move(go));  // ponytail: one per rebuild, freed with the row
    lv_obj_add_event_cb(r, [](lv_event_t *e) { later(*static_cast<std::function<void()> *>(lv_event_get_user_data(e))); }, LV_EVENT_CLICKED, fn);
    lv_obj_add_event_cb(r, [](lv_event_t *e) { delete static_cast<std::function<void()> *>(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, fn);
    return r;
}

// "Music/Rock/a.mp3" -> "Rock", "a.mp3" -> "SD": where a queued file lives.
std::string parent_name(const std::string &path)
{
    const size_t end = path.rfind('/');
    if (end == std::string::npos) return "SD";
    const size_t start = end == 0 ? std::string::npos : path.rfind('/', end - 1);
    const size_t from = start == std::string::npos ? 0 : start + 1;
    return media::display_name(path.substr(from, end - from), true);
}

// The queue's files in order: tap plays from there on, long press takes one out.
int queue_fill(lv_obj_t *&focus)
{
    const std::vector<std::string> q = media::queue();
    const media::Now now = media::now();
    const std::vector<std::string> tracks = media::tracks();
    const std::string playing = now.mode == media::Mode::Music && now.folder == app::SD_MOUNT && now.track >= 0 &&
                                now.track < int(tracks.size()) ? tracks[now.track] : "";
    focus = back_row(tr("Queue"), [] { music_open(app::SD_MOUNT); });
    if (!q.empty()) label(s_pl_list, "  Tap: play from here. Long press: remove.", LABEL, FONT_SMALL);
    for (int i = 0; i < int(q.size()); i++) {
        const std::string where = parent_name(q[i]);
        lv_obj_t *r = list_row(s_pl_list, i + 1, media::display_name(q[i], false).c_str(), where.c_str(), q[i] == playing);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            media::play_queue(i);
            later(back);
        }, LV_EVENT_SHORT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            media::queue_remove(int(uintptr_t(lv_event_get_user_data(e))));
            later([] { music_open(QUEUE_VIEW); });
        }, LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
        if (!focus || q[i] == playing) focus = r;
    }
    if (q.empty()) label(s_pl_list, "  Long press a file in the Music list to queue it.", LABEL, FONT_SMALL);
    else {
        lv_obj_t *keep = list_row(s_pl_list, 0, tr("Save as playlist").c_str(), "", false);
        lv_obj_set_style_text_color(keep, rgb(AMBER), 0);
        lv_obj_add_event_cb(keep, [](lv_event_t *) {
            const int made = media::playlist_from_queue();
            later([made] { music_open(made < 0 ? QUEUE_VIEW : PLAYLISTS_VIEW); });
        }, LV_EVENT_CLICKED, nullptr);
        lv_obj_t *c = list_row(s_pl_list, 0, tr("Clear queue").c_str(), "", false);
        lv_obj_set_style_text_color(c, rgb(AMBER), 0);
        lv_obj_add_event_cb(c, [](lv_event_t *) {
            ask("Clear the queue?", "", "Clear", "Cancel", [] {
                media::queue_clear();
                music_open(QUEUE_VIEW);
            });
        }, LV_EVENT_CLICKED, nullptr);
    }
    return int(q.size());
}

bool is_stream(const std::string &url) { return url.rfind("http", 0) == 0; }

// The playlists: tap opens one, long press deletes it.
int playlists_fill(lv_obj_t *&focus)
{
    const std::vector<media::Playlist> all = media::playlists();
    const media::Now now = media::now();
    focus = back_row(tr("Playlists"), [] { music_open(app::SD_MOUNT); });
    if (!all.empty()) label(s_pl_list, "  Tap: open. Long press: delete.", LABEL, FONT_SMALL);
    for (int i = 0; i < int(all.size()); i++) {
        const bool playing = now.mode == media::Mode::Music && now.subtitle == all[i].name;
        lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_LIST "  " + all[i].name).c_str(), std::to_string(all[i].items.size()).c_str(), playing);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            later([i] { music_open(PLAYLIST_VIEW + std::to_string(i)); });
        }, LV_EVENT_SHORT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            ask("Delete this playlist?", "", "Delete", "Cancel", [i] {
                media::remove_playlist(i);
                music_open(PLAYLISTS_VIEW);
            });
        }, LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
        if (playing) focus = r;
    }
    if (all.empty()) {
        label(s_pl_list, "  No playlists yet. Make them in the Web Console (PLAYLISTS), or save the queue as one.", LABEL, FONT_SMALL);
    }
    return int(all.size());
}

// One playlist: streams and card files in order; tap plays from there on (loop, shuffle and next/prev apply).
int playlist_fill(lv_obj_t *&focus, int index)
{
    const std::vector<media::Playlist> all = media::playlists();
    if (index < 0 || index >= int(all.size())) return playlists_fill(focus);
    const media::Playlist &list = all[index];
    const media::Now now = media::now();
    const int playing = now.mode == media::Mode::Music && now.subtitle == list.name ? now.track : -1;
    s_open_list = index;
    focus = back_row(list.name, [] { music_open(PLAYLISTS_VIEW); });
    for (int i = 0; i < int(list.items.size()); i++) {
        const media::PlaylistItem &it = list.items[i];
        const bool stream = is_stream(it.url);
        lv_obj_t *r = list_row(s_pl_list, i + 1, stream ? it.name.c_str() : media::display_name(it.url, false).c_str(),
                               stream ? "STREAM" : parent_name(it.url).c_str(), i == playing);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            media::play_playlist(s_open_list, int(uintptr_t(lv_event_get_user_data(e))));
            later(back);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        if (i == playing || (!focus && i == 0)) focus = r;
    }
    if (list.items.empty()) label(s_pl_list, "  Empty: add streams and files in the Web Console (PLAYLISTS).", LABEL, FONT_SMALL);
    return int(list.items.size());
}

// Songs heard on the radio, newest first, a heading for each day; a tap keeps one (heart) or lets it go.
int songs_fill(lv_obj_t *&focus)
{
    constexpr int ROWS = 100;  // ponytail: the rest is in the Web Console
    const std::string log = media::song_log();
    focus = back_row(tr("Songs heard"), [] { music_open(app::SD_MOUNT); });
    if (!log.empty()) label(s_pl_list, "  Tap: keep a song. All of them, and a CSV file, in the Web Console.", LABEL, FONT_SMALL);
    int count = 0, day = -1;
    media::each_song(log, [&](const media::HeardSong &s) {
        if (++count > ROWS) return;
        const time_t at = time_t(s.at);
        tm t;
        localtime_r(&at, &t);
        char text[40];
        if (t.tm_yday != day) {
            day = t.tm_yday;
            static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
            snprintf(text, sizeof text, "  %s %04d-%02d-%02d", tr(DAYS[t.tm_wday]).c_str(), t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
            label(s_pl_list, text, AMBER, FONT_SMALL);
        }
        std::string from(s.station.substr(0, 18));  // the column is short: cut at a character
        while (from.size() < s.station.size() && !from.empty() && (uint8_t(s.station[from.size()]) & 0xC0) == 0x80) from.pop_back();
        snprintf(text, sizeof text, " %02d:%02d", t.tm_hour, t.tm_min);
        lv_obj_t *r = list_row(s_pl_list, 0, std::string(s.song).c_str(), ((s.kept ? std::string(MONO_HEART) + " " : "") + from + text).c_str(), false);
        if (s.kept) lv_obj_set_style_text_color(r, rgb(AMBER), 0);
        auto *id = new media::HeardSong{s.at, s.kept, {}, {}};
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            auto *id = static_cast<media::HeardSong *>(lv_event_get_user_data(e));
            id->kept = !id->kept;
            media::keep_song(id->at, id->kept);
            lv_obj_t *r = lv_event_get_target_obj(e), *meta = lv_obj_get_child(r, -1);
            const std::string text = lv_label_get_text(meta), heart = std::string(MONO_HEART) + " ";
            lv_label_set_text(meta, (id->kept ? heart + text : text.substr(heart.size())).c_str());
            lv_obj_set_style_text_color(r, rgb(id->kept ? AMBER : GREEN), 0);
        }, LV_EVENT_CLICKED, id);
        lv_obj_add_event_cb(r, [](lv_event_t *e) { delete static_cast<media::HeardSong *>(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, id);
    });
    if (!count) label(s_pl_list, "  Nothing yet: songs show up here as the radio plays them.", LABEL, FONT_SMALL);
    return count;
}

lv_obj_t *songs_row()
{
    lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_AUDIO "  " + tr("Songs heard")).c_str(), "", false);
    lv_obj_set_style_text_color(r, rgb(AMBER), 0);
    lv_obj_add_event_cb(r, [](lv_event_t *) { later([] { music_open(SONGS_VIEW); }); }, LV_EVENT_CLICKED, nullptr);
    return r;
}

lv_obj_t *playlists_row()
{
    lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_LIST "  " + tr("Playlists")).c_str(), std::to_string(media::playlists().size()).c_str(), false);
    lv_obj_set_style_text_color(r, rgb(AMBER), 0);
    lv_obj_add_event_cb(r, [](lv_event_t *) { later([] { music_open(PLAYLISTS_VIEW); }); }, LV_EVENT_CLICKED, nullptr);
    return r;
}

int music_fill(lv_obj_t *&focus)
{
    if (s_music_dir == SONGS_VIEW) return songs_fill(focus);
    if (s_music_dir == PLAYLISTS_VIEW) return playlists_fill(focus);  // streams need no card
    if (s_music_dir.rfind(PLAYLIST_VIEW, 0) == 0) return playlist_fill(focus, atoi(s_music_dir.c_str() + sizeof PLAYLIST_VIEW - 1));
    if (!bsp::sd_mounted()) {
        playlists_row();
        songs_row();
        label(s_pl_list, "  No SD card.", AMBER, FONT_SMALL);
        return 0;
    }
    if (s_music_dir == QUEUE_VIEW) return queue_fill(focus);
    // ponytail: read on the UI task, fine for a few hundred entries; a net-task job if big folders stall the screen
    s_music = media::list_folder(s_music_dir);
    if (s_music_dir != app::SD_MOUNT) {  // up a level
        focus = back_row(media::display_name(s_music_dir.substr(s_music_dir.rfind('/') + 1), true),
                         [] { music_open(s_music_dir.substr(0, s_music_dir.rfind('/'))); });
    } else {  // the card root: the playlists, then the queue
        playlists_row();
        songs_row();
        if (const size_t queued = media::queue().size()) {
            lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_LIST "  " + tr("Queue")).c_str(), std::to_string(queued).c_str(), false);
            lv_obj_set_style_text_color(r, rgb(AMBER), 0);
            lv_obj_add_event_cb(r, [](lv_event_t *) { later([] { music_open(QUEUE_VIEW); }); }, LV_EVENT_CLICKED, nullptr);
        }
    }
    const media::Now now = media::now();
    const std::vector<std::string> tracks = media::tracks();
    const std::string playing = now.mode == media::Mode::Music && now.folder == s_music_dir && now.track >= 0 &&
                                now.track < int(tracks.size()) ? tracks[now.track] : "";
    int number = 0;
    for (int i = 0; i < int(s_music.size()); i++) {
        const media::DirEntry &e = s_music[i];
        const bool current = !e.folder && e.name == playing;
        lv_obj_t *r = e.folder ? list_row(s_pl_list, 0, (LV_SYMBOL_DIRECTORY "  " + media::display_name(e.name, true)).c_str(), "", false)
                               : list_row(s_pl_list, ++number, media::display_name(e.name, false).c_str(),
                                          ((media::queued(s_music_dir, e.name) ? "+ " : "") + upper(e.name.substr(e.name.rfind('.') + 1))).c_str(), current);
        lv_obj_add_event_cb(r, [](lv_event_t *ev) {
            const int i = int(uintptr_t(lv_event_get_user_data(ev)));
            if (i >= int(s_music.size())) return;
            if (s_music[i].folder) return later([name = s_music[i].name] { music_open(s_music_dir + "/" + name); });
            std::vector<std::string> files;  // the folder's files are its playlist
            int at = 0;
            for (int k = 0; k < int(s_music.size()); k++) {
                if (s_music[k].folder) continue;
                if (k == i) at = int(files.size());
                files.push_back(s_music[k].name);
            }
            media::play_track(s_music_dir, files, at);
            later(back);
        }, LV_EVENT_SHORT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));  // CLICKED follows a long press too
        if (!e.folder)  // long press: in or out of the queue; the "+" on the row says which
            lv_obj_add_event_cb(r, [](lv_event_t *ev) {
                const int i = int(uintptr_t(lv_event_get_user_data(ev)));
                if (i >= int(s_music.size())) return;
                const std::string &name = s_music[i].name;
                const bool on = media::queue_toggle(s_music_dir, name);
                lv_obj_t *meta = lv_obj_get_child(lv_event_get_target_obj(ev), -1);
                lv_label_set_text(meta, ((on ? "+ " : "") + upper(name.substr(name.rfind('.') + 1))).c_str());
            }, LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
        if (current || (!focus && i == 0)) focus = r;
    }
    if (s_music.empty()) label(s_pl_list, "  No music here: MP3, AAC, M4A, OGG and FLAC files show up, with their folders.", LABEL, FONT_SMALL);
    return int(s_music.size());
}

void browse_show(BView v)
{
    s_bview = v;
    if (s_pl_scr && !s_pl_entry && s_pl_tab == BROWSE) pl_fill(BROWSE);  // a late answer doesn't pull another tab over
}

void run_query(media::StationQuery q, const std::string &what)
{
    q.shoutcast = s_shoutcast;
    q.flac = s_flac;
    q.country = s_shoutcast ? "" : s_country;
    s_title = tr(what) + "  -  " + (s_shoutcast ? std::string("SHOUTcast") : s_country.empty() ? tr("anywhere") : s_country_name);
    s_found.clear();
    s_status = "Loading...";
    browse_show(BView::Results);
    net::post([id = ++s_qid, q] {
        std::string error;
        std::vector<media::Station> found = media::find_stations(q, &error);
        if (!bsp::lock()) return;
        if (id == s_qid) {
            s_found = std::move(found);
            s_status = s_found.empty() ? error : "";
            if (s_bview == BView::Results) browse_show(BView::Results);
            // The website endpoints we use aren't an official API: a failure (not an empty search) may mean they changed.
            if (q.shoutcast && s_found.empty() && error != "no stations found" && !asking())
                ask("SHOUTcast search failed", tr("SHOUTcast may have changed its directory. Please report an issue on the "
                                                  "WinESP32 GitHub page so it can be looked into.") + "\n\n" + error,
                    "OK", nullptr, [] {});
        }
        bsp::unlock();
    });
}

void show_countries()
{
    if (s_countries.empty() && s_cstatus != "Loading...") {
        s_cstatus = "Loading...";
        net::post([] {
            std::string error;
            std::vector<media::Country> list = media::station_countries(&error);
            if (!bsp::lock()) return;
            s_countries = std::move(list);
            s_cstatus = s_countries.empty() ? error : "";
            if (s_bview == BView::Countries) browse_show(BView::Countries);
            bsp::unlock();
        });
    }
    browse_show(BView::Countries);
}

// Keyboard over the list; OK runs a name search in the chosen country.
void name_search()
{
    lv_group_set_default(s_pl_group);
    s_pl_entry = box(s_pl_scr, 5, 29, 470, 251);
    lv_obj_set_style_bg_opa(s_pl_entry, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_pl_entry, rgb(CHASSIS), 0);
    text_entry(s_pl_entry, "Station name", s_last_name.c_str(), [](const std::string *text) {
        lv_obj_delete(s_pl_entry);
        s_pl_entry = nullptr;
        if (text && !text->empty()) {
            s_last_name = *text;
            run_query({*text, "", "", media::StationOrder::Popular}, "\"" + *text + "\"");
        } else {
            pl_fill(BROWSE);
        }
    });
    lv_group_set_default(nullptr);
}

lv_obj_t *button_grid(lv_obj_t *parent)
{
    lv_obj_t *g = hbox(parent, 3);
    lv_obj_set_width(g, LV_PCT(100));
    lv_obj_set_flex_flow(g, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(g, 3, 0);
    lv_obj_set_style_pad_all(g, 2, 0);
    return g;
}

lv_obj_t *back_row(const std::string &text)
{
    lv_obj_t *r = list_row(s_pl_list, 0, (LV_SYMBOL_LEFT "  " + tr(text)).c_str(), "", false);
    lv_obj_set_style_text_color(r, rgb(AMBER), 0);
    lv_obj_add_event_cb(r, [](lv_event_t *) { later([] { browse_show(BView::Home); }); }, LV_EVENT_CLICKED, nullptr);
    return r;
}

void status_line(const std::string &text)
{
    if (!text.empty()) label(s_pl_list, ("  " + text).c_str(), text == "Loading..." ? GREEN : AMBER, FONT_SMALL);
}

void browse_home(lv_obj_t *&focus)
{
    struct Quick {
        const char *text;
        int width;
    };
    lv_obj_t *src = hbox(s_pl_list, 6);
    lv_obj_set_style_pad_all(src, 2, 0);
    label(src, "  SOURCE", LABEL, FONT_SMALL);
    segmented(src, {"radio-browser.info", "SHOUTcast"}, s_shoutcast, [](int i) {
        s_shoutcast = i == 1;
        later([] { browse_show(BView::Home); });  // SHOUTcast has no order or country buttons
    });
    if (!s_shoutcast) {
        label(src, " FLAC", LABEL, FONT_SMALL);
        checkbox(src, s_flac, [](bool on) { s_flac = on; });
    }
    const std::string where = LV_SYMBOL_GPS " " + (s_country.empty() ? tr("Anywhere") : s_country_name);
    const Quick quick[] = {{LV_SYMBOL_KEYBOARD " Name", 82}, {s_shoutcast ? "Top" : "Popular", 82}, {"Trending", 82}, {"Top voted", 82}, {where.c_str(), 124}};
    lv_obj_t *top = button_grid(s_pl_list);
    for (int i = 0; i < (s_shoutcast ? 2 : 5); i++) {
        lv_obj_t *b = button(top, quick[i].text, quick[i].width, 26, FONT_SMALL);
        if (i == 4) {
            lv_obj_t *l = lv_obj_get_child(b, 0);
            lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_width(l, quick[i].width - 8);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_color(l, rgb(AMBER), 0);
        }
        if (i == 1) focus = b;
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            switch (int(uintptr_t(lv_event_get_user_data(e)))) {
            case 0: later(name_search); break;
            case 1: later([] { run_query({}, s_shoutcast ? "Top" : "Popular"); }); break;
            case 2: later([] { run_query({"", "", "", media::StationOrder::Trending}, "Trending"); }); break;
            case 3: later([] { run_query({"", "", "", media::StationOrder::Votes}, "Top voted"); }); break;
            default: later(show_countries); break;
            }
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    lv_obj_t *head = label(s_pl_list, "  GENRES", LABEL, FONT_SMALL);
    lv_obj_set_style_pad_top(head, 3, 0);
    lv_obj_t *grid = button_grid(s_pl_list);
    for (int i = 0; i < int(std::size(app::RADIO_GENRES)); i++) {
        lv_obj_t *b = button(grid, app::RADIO_GENRES[i].label, 113, 28, FONT_UI);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            const app::Genre &g = app::RADIO_GENRES[uintptr_t(lv_event_get_user_data(e))];
            later([&g] { run_query({"", g.tag, "", media::StationOrder::Popular}, g.label); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
}

std::string local_name(const media::Country &c)  // in the UI language; the directory's English name if unknown
{
    const char *name = country_name(c.code);
    return name ? name : c.name;
}

int browse_countries(lv_obj_t *&focus)
{
    focus = back_row("Country filter");
    status_line(s_cstatus);
    // Anywhere, then home (the weather's home city, if the directory has it), then the countries with most stations.
    const settings::Settings conf = settings::get();
    const std::string home = conf.cities.empty() ? "" : conf.cities[0].country;
    std::vector<int> order = {-1};
    for (int i = 0; i < int(s_countries.size()); i++)
        if (s_countries[i].code == home) order.push_back(i);
    for (int i = 0; i < int(s_countries.size()) && i < app::RADIO_COUNTRIES_SHOWN; i++)
        if (s_countries[i].code != home) order.push_back(i);
    for (int i : order) {
        const bool any = i < 0;
        const std::string name = any ? tr("Anywhere") : local_name(s_countries[i]) + (s_countries[i].code == home ? "  " + tr("(home)") : "");
        const std::string meta = any ? tr("all countries") : std::to_string(s_countries[i].stations);
        const bool current = any ? s_country.empty() : s_countries[i].code == s_country;
        lv_obj_t *r = list_row(s_pl_list, 0, name.c_str(), meta.c_str(), current);
        if (current) focus = r;
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(intptr_t(lv_event_get_user_data(e)));
            s_country = i < 0 ? "" : s_countries[i].code;
            s_country_name = i < 0 ? "" : local_name(s_countries[i]);
            later([] { browse_show(BView::Home); });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(intptr_t(i)));
    }
    return int(order.size()) - 1;
}

int browse_results(lv_obj_t *&focus)
{
    focus = back_row(s_title);
    status_line(s_status);
    if (s_found.size() > 1) {
        lv_obj_t *bar = hbox(s_pl_list, 6);
        lv_obj_set_style_pad_all(bar, 2, 0);
        label(bar, "  SORT", LABEL, FONT_SMALL);
        segmented(bar, {"Default", "Bitrate", "Name"}, int(s_sort), [](int i) {
            s_sort = media::StationSort(i);
            later([] { browse_show(BView::Results); });
        });
    }
    int row = 0;
    for (const int i : media::sorted_stations(s_found, s_sort)) {
        const media::Station &st = s_found[i];
        std::string meta = st.genre;
        for (const std::string &part : {st.country, st.quality})
            if (!part.empty()) meta += (meta.empty() ? "" : " - ") + part;
        lv_obj_t *r = list_row(s_pl_list, ++row, st.name.c_str(), meta.c_str(), false);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            if (i < int(s_found.size())) {  // pick = try it: on trial until FAV keeps it
                media::Station st = s_found[i];
                st.temp = true;
                media::play_station(media::add_station(st));
            }
            later(back);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        if (row == 1) focus = r;
    }
    return int(s_found.size());
}

// A modal question on the top layer, over any screen: touches around the box are swallowed. The answers run deferred,
// once the box is gone. In PL the knob reaches the buttons too, with the second (safe) one focused.
lv_obj_t *s_confirm;
std::function<void()> s_on_yes, s_on_no;

void answer(std::function<void()> &fn)
{
    std::function<void()> f = std::move(fn);
    s_on_yes = s_on_no = nullptr;
    lv_obj_delete(s_confirm);
    s_confirm = nullptr;
    if (f) f();
}

}  // namespace

bool asking() { return s_confirm; }

void ask(const char *question, const std::string &detail, const char *yes, const char *no, std::function<void()> on_yes,
         std::function<void()> on_no)
{
    if (s_confirm) return;
    s_on_yes = std::move(on_yes);
    s_on_no = std::move(on_no);
    s_confirm = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_confirm);
    lv_obj_set_size(s_confirm, 480, 320);
    lv_obj_add_flag(s_confirm, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *p = panel(s_confirm, 50, 85, 380, 150, Bevel::Raised, 2);
    lv_obj_t *q = label(p, question, AMBER);
    lv_obj_align(q, LV_ALIGN_TOP_MID, 0, 14);
    lv_obj_t *d = lv_label_create(p);  // a station name from the network, or text the caller translated
    lv_label_set_text(d, detail.c_str());
    lv_label_set_long_mode(d, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(d, 350);
    lv_obj_set_style_text_align(d, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(d, rgb(GREEN), 0);
    lv_obj_align(d, LV_ALIGN_TOP_MID, 0, 40);
    if (s_pl_scr) lv_group_set_default(s_pl_group);
    lv_obj_t *bar = hbox(p, 12);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_t *b = button(bar, yes, 130, 28, FONT_SMALL);
    lv_obj_add_event_cb(b, [](lv_event_t *) { later([] { answer(s_on_yes); }); }, LV_EVENT_CLICKED, nullptr);
    if (no) {
        b = button(bar, no, 130, 28, FONT_SMALL);
        lv_obj_add_event_cb(b, [](lv_event_t *) { later([] { answer(s_on_no); }); }, LV_EVENT_CLICKED, nullptr);
    }
    if (s_pl_scr) lv_group_focus_obj(b);
    lv_group_set_default(nullptr);
}

// Long press on a saved station (PL rows, the Player's list). Keyed by URL, so a list change meanwhile can't hit
// another row. Touch only: a knob long press in a menu goes back.
void confirm_remove_station(int index)
{
    const std::vector<media::Station> list = media::stations();
    if (index < 0 || index >= int(list.size())) return;
    ask("Remove this station?", list[index].name, LV_SYMBOL_TRASH " Remove", "Cancel", [url = list[index].url] {
        media::remove_station(url);  // the Player's list follows media::revision()
        if (s_pl_scr && !s_pl_entry) pl_fill(s_pl_tab);
    });
}

namespace {

// ---- The playlist's bottom buttons: ADD / REM / MISC open a small menu above the button, SEL shows what plays.
struct MenuItem {
    std::string text;  // translated
    std::function<void()> run;
};
lv_obj_t *s_popup;
std::vector<MenuItem> s_popup_items;

void popup_close()
{
    if (s_popup) lv_obj_delete(s_popup);
    s_popup = nullptr;
}

void popup(lv_obj_t *anchor, std::vector<MenuItem> items)
{
    popup_close();
    if (items.empty()) return;
    s_popup_items = std::move(items);
    s_popup = lv_obj_create(lv_layer_top());  // a touch outside the menu closes it
    lv_obj_remove_style_all(s_popup);
    lv_obj_set_size(s_popup, 480, 320);
    lv_obj_add_flag(s_popup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_popup, [](lv_event_t *) { later(popup_close); }, LV_EVENT_CLICKED, nullptr);
    const int n = int(s_popup_items.size()), h = n * 26 + 8;
    lv_area_t a;
    lv_obj_get_coords(anchor, &a);
    lv_obj_t *p = panel(s_popup, a.x1, a.y1 - h - 2, 190, h, Bevel::Raised, 2);
    lv_group_set_default(s_pl_group);
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = button(p, s_popup_items[i].text.c_str(), 182, 24, FONT_SMALL);
        lv_obj_set_pos(b, 4, 4 + i * 26);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            later([i] {
                std::function<void()> run = s_popup_items[i].run;
                popup_close();
                run();
            });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        if (i == 0) lv_group_focus_obj(b);
    }
    lv_group_set_default(nullptr);
}

void play_url_entry()
{
    lv_group_set_default(s_pl_group);
    s_pl_entry = box(s_pl_scr, 5, 29, 470, 251);
    lv_obj_set_style_bg_opa(s_pl_entry, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_pl_entry, rgb(CHASSIS), 0);
    text_entry(s_pl_entry, "Stream URL (https://...)", "https://", [](const std::string *text) {
        lv_obj_delete(s_pl_entry);
        s_pl_entry = nullptr;
        if (text && text->rfind("http", 0) == 0 && text->size() > 10) media::play_url(*text);
        pl_fill(s_pl_tab);
    });
    lv_group_set_default(nullptr);
}

std::vector<MenuItem> add_items()
{
    const media::Now n = media::now();
    std::vector<MenuItem> m = {{tr("Play URL..."), play_url_entry}, {tr("Find stations"), [] { pl_fill(BROWSE); }}};
    if (n.mode == media::Mode::Radio && !n.favorite && audio::status().state != audio::State::Stopped)
        m.push_back({tr("Playing to favorites"), [] { media::toggle_favorite(); pl_fill(s_pl_tab); }});
    return m;
}

std::vector<MenuItem> rem_items()
{
    const media::Now n = media::now();
    std::vector<MenuItem> m;
    if (n.mode == media::Mode::Radio && n.favorite) m.push_back({tr("Playing from favorites"), [] { media::toggle_favorite(); pl_fill(s_pl_tab); }});
    if (n.mode == media::Mode::Radio && n.station >= 0) m.push_back({tr("Remove playing station"), [s = n.station] { confirm_remove_station(s); }});
    if (!media::queue().empty())
        m.push_back({tr("Clear queue"), [] { ask("Clear the queue?", "", "Clear", "Cancel", [] { media::queue_clear(); pl_fill(s_pl_tab); }); }});
    return m;
}

std::vector<MenuItem> misc_items()
{
    std::vector<MenuItem> m = {
        {tr(conf().shuffle ? "Shuffle: on" : "Shuffle: off"), [] { settings::update([](settings::Settings &s) { s.shuffle = !s.shuffle; }); }},
        {tr("Sort stations A-Z"), [] {
             ask("Sort the stations by name?", "", "Sort", "Cancel", [] {
                 std::vector<media::Station> list = media::stations();
                 const auto key = [](std::string s) {
                     for (char &c : s) c = char(std::tolower((unsigned char)c));
                     return s;
                 };
                 std::stable_sort(list.begin(), list.end(), [&](const media::Station &a, const media::Station &b) { return key(a.name) < key(b.name); });
                 media::set_stations(std::move(list));
                 pl_fill(s_pl_tab);
             });
         }}};
    m.push_back({tr("Songs heard"), [] { music_open(SONGS_VIEW); }});
    if (!media::queue().empty()) m.push_back({tr("Save as playlist"), [] { media::playlist_from_queue(); }});
    return m;
}

// SEL: the tab (and folder) of what plays, scrolled to it.
void show_playing()
{
    const media::Now n = media::now();
    if (n.mode == media::Mode::Music) {
        if (!n.folder.empty()) s_music_dir = n.folder;
        return pl_fill(MUSIC);
    }
    if (n.mode == media::Mode::Podcast) return pl_fill(PODCASTS);
    pl_fill(s_pl_tab == FAVORITES && n.favorite ? FAVORITES : STATIONS);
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
    if (s_pl_tab == MUSIC) {
        count = music_fill(focus);
    } else if (s_pl_tab == BROWSE) {
        if (s_bview == BView::Home) browse_home(focus);
        else count = s_bview == BView::Countries ? browse_countries(focus) : browse_results(focus);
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
            if (media::station_offline(list[i].url)) lv_obj_set_style_text_color(r, rgb(RED), 0);  // failed to start
            lv_obj_add_event_cb(r, [](lv_event_t *e) {  // short: a long press asks to remove instead
                media::play_station(int(uintptr_t(lv_event_get_user_data(e))));
                later(back);
            }, LV_EVENT_SHORT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
            lv_obj_add_event_cb(r, [](lv_event_t *e) { confirm_remove_station(int(uintptr_t(lv_event_get_user_data(e)))); },
                                LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
            if (current) focus = r;
            count++;
        }
        if (!count && s_pl_tab == FAVORITES) label(s_pl_list, "  No favorites: press FAV while a station plays.", LABEL, FONT_SMALL);
        if (count && s_pl_tab == STATIONS) label(s_pl_list, "  Hold a station to remove it. Browse picks stay once you press FAV.", LABEL, FONT_SMALL);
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
    lv_label_set_text(s_pod_status, tr(text).c_str());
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
    set_status(trf("Loading %s...", p.title.c_str()));
    auto feed = std::make_shared<media::Feed>();
    auto error = std::make_shared<std::string>();
    auto ok = std::make_shared<bool>();
    run([feed, error, ok, url = p.feed_url] { *ok = media::fetch_feed(url, *feed, error.get()); },
        [feed, error, ok] {
            if (!*ok) return set_status(trf("Could not load feed: %s", error->c_str()), AMBER);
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
    set_status(trf("Searching \"%s\"...", query.c_str()));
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
        const std::string meta = media::subscribed(shows[i].feed_url) && results ? MONO_CHECK : "";
        lv_obj_t *r = list_row(l, i + 1, shows[i].title.c_str(), meta.c_str(), false);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            later([i] {
                const std::vector<media::Podcast> shows = s_results.empty() ? media::subscriptions() : s_results;
                if (i < int(shows.size())) open_show(shows[i]);
            });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    set_status(results ? trf("%d results", int(shows.size())) : shows.empty() ? "Search a directory, or add a feed by URL." : "SUBSCRIPTIONS");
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
        lv_label_set_text(label, tr(media::subscribed(s_show.feed_url) ? "Unsubscribe" : "Subscribe").c_str());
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
        if (resume) snprintf(meta, sizeof meta, "%s%lu:%02lu", MONO_PLAY, (unsigned long)(resume / 60), (unsigned long)(resume % 60));
        else if (ep.duration_s) snprintf(meta, sizeof meta, "%lum", (unsigned long)((ep.duration_s + 59) / 60));
        else snprintf(meta, sizeof meta, "%s", ep.date.c_str());
        lv_obj_t *r = list_row(l, i + 1, ep.title.c_str(), meta, now.mode == media::Mode::Podcast && now.episode.url == ep.url);
        if (media::finished(ep.url) && !(now.mode == media::Mode::Podcast && now.episode.url == ep.url)) lv_obj_set_style_text_color(r, rgb(PLAYED), 0);  // played to the end
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            media::play_episode(s_show, s_episodes, int(uintptr_t(lv_event_get_user_data(e))));
            later(back);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    if (!s_episodes.empty()) set_status(s_show.author + (s_show.author.empty() ? "" : "  -  ") + trf("%d episodes", int(s_episodes.size())));
    lv_group_set_default(nullptr);
}

}  // namespace

lv_obj_t *pl_open()
{
    lv_obj_t *scr = s_pl_scr = screen();
    s_pl_group = lv_group_create();
    titlebar(scr, "PLAYLIST", Page::PL);
    lv_group_set_default(s_pl_group);
    lv_obj_t *player = button(scr, LV_SYMBOL_LEFT " Player", 66, 20, FONT_SMALL);  // back, top left
    lv_obj_set_pos(player, 5, 29);
    lv_obj_add_event_cb(player, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    s_pl_tabs = tab_bar(scr, 73, 78, {"Favorites", "Stations", "Podcasts", LV_SYMBOL_AUDIO " Browse", LV_SYMBOL_SD_CARD " Music"}, s_pl_tab, [](int tab) {
        if (tab == BROWSE && s_pl_tab == BROWSE) s_bview = BView::Home;  // the lit tab goes back to the top
        pl_fill(tab);
    });
    s_pl_list = list(scr, 5, 54, 470, 226);
    // Bottom bar: ADD / REM / SEL / MISC, a green LCD with the time played (/ the length), mini transport buttons,
    // the item count.
    lv_obj_t *actions = hbox(scr, 2);
    lv_obj_set_pos(actions, 5, 289);
    static const char *const ACTIONS[] = {"ADD", "REM", "SEL", "MISC"};  // the classic labels, untranslated
    for (int i = 0; i < 4; i++)
        lv_obj_add_event_cb(button(actions, ACTIONS[i], 38, 22, FONT_SMALL), [](lv_event_t *e) {
            lv_obj_t *b = lv_event_get_target_obj(e);
            switch (uintptr_t(lv_event_get_user_data(e))) {
            case 0: return popup(b, add_items());
            case 1: return popup(b, rem_items());
            case 2: return later(show_playing);
            default: return popup(b, misc_items());
            }
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    lv_obj_t *lcd = panel(scr, 167, 287, 104, 26, Bevel::Sunken);
    lv_obj_t *time = label(lcd, "", GREEN, FONT_MONO);
    lv_obj_center(time);
    lv_obj_t *mini = hbox(scr, 2);
    lv_obj_set_pos(mini, 275, 290);
    static const char *const SYMBOLS[] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY, LV_SYMBOL_PAUSE, LV_SYMBOL_STOP, LV_SYMBOL_NEXT};
    for (int i = 0; i < 5; i++)
        lv_obj_add_event_cb(button(mini, SYMBOLS[i], 22, 20, FONT_SMALL), [](lv_event_t *e) {
            player_control(Control(uintptr_t(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    s_pl_count = corner_pill(scr, "ITEMS");
    lv_timer_t *tick = lv_timer_create([](lv_timer_t *t) {
        const audio::Status st = audio::status();
        const bool on = st.state != audio::State::Stopped && st.state != audio::State::Error;
        const std::string text = !on ? "--:--" : st.duration_ms ? time_text(st.position_ms) + "/" + time_text(st.duration_ms) : time_text(st.position_ms);
        lv_obj_t *l = static_cast<lv_obj_t *>(lv_timer_get_user_data(t));
        if (text != lv_label_get_text(l)) lv_label_set_text(l, text.c_str());
    }, 500, time);
    lv_timer_ready(tick);
    lv_obj_add_event_cb(scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        popup_close();
        s_pl_scr = s_pl_entry = nullptr;
    }, LV_EVENT_DELETE, tick);
    pl_fill(s_pl_tab);
    submenu_opened(scr, s_pl_group);
    return scr;
}

lv_obj_t *pod_open()
{
    lv_obj_t *scr = s_pod_scr = screen();
    s_pod_group = lv_group_create();
    titlebar(scr, "PODCASTS", Page::POD);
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

void pl_show_music()
{
    const media::Now now = media::now();
    if (now.mode == media::Mode::Music) s_music_dir = now.folder;  // the folder playing
    s_pl_tab = MUSIC;
    nav(Page::PL);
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
    lv_slider_set_value(s, settings::get().brightness, LV_ANIM_OFF);  // opened at boot, before main restores the backlight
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
