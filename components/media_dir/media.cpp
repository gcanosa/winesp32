// media_dir runtime: in-memory lists under one mutex, saved as JSON files (storage::write) from the net task,
// directory and RSS fetches, and the now-playing state that turns next/prev/play into audio::play() calls.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <mutex>
#include <set>

#include "app_config.h"
#include "audio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "media.h"
#include "media_logic.h"
#include "net.h"
#include "psa/crypto.h"
#include "settings.h"
#include "storage.h"

namespace media {
namespace {

using namespace detail;
const char *TAG = "media";
using app::STATIONS_FILE, app::PODCASTS_FILE, app::RESUME_FILE, app::QUEUE_FILE, app::PLAYLISTS_FILE;
constexpr size_t MAX_HISTORY = 30, MAX_POSITIONS = 200, MAX_FINISHED = 300;
constexpr uint32_t FINISHED_TAIL_MS = 30000;  // stopping this close to the end counts as finished

enum Dirty : uint8_t { STATIONS = 1, PODCASTS = 2, RESUME = 4, QUEUE = 8, PLAYLISTS = 16 };

std::recursive_mutex s_mutex;
std::vector<Station> s_stations;
std::vector<Podcast> s_podcasts;
ResumeDb s_db;
Now s_now;
std::vector<Episode> s_episodes;  // the list the current episode was started from
std::vector<std::string> s_queue;   // files picked by hand: card-relative paths
std::vector<Playlist> s_playlists;
std::vector<std::string> s_tracks;  // what the current track was started with: card files (names in s_now.folder) or "url\tname" streams
std::atomic<uint8_t> s_dirty;
std::atomic<uint32_t> s_revision;
std::atomic<bool> s_save_queued;
esp_timer_handle_t s_tick;
std::vector<bool> s_played;  // Shuffle: the tracks of this folder played in the current round
std::string s_played_folder;
std::set<std::string> s_offline;  // station URLs that failed to start this boot (cleared when one plays)
bool s_watching;                  // the picked station hasn't played yet
int64_t s_picked_at;              // esp_timer us
int s_skips;                      // offline stations skipped in a row

void save_now()
{
    s_save_queued = false;
    const uint8_t dirty = s_dirty.exchange(0);
    std::string stations, podcasts, resume, queue_text, playlists_text;
    {
        std::lock_guard lock(s_mutex);
        if (dirty & STATIONS) stations = stations_to_json(s_stations);
        if (dirty & PODCASTS) podcasts = podcasts_to_json(s_podcasts);
        if (dirty & RESUME) resume = resume_to_json(s_db);
        if (dirty & QUEUE) queue_text = queue_to_text(s_queue);
        if (dirty & PLAYLISTS) playlists_text = playlists_to_json(s_playlists);
    }
    if (dirty & STATIONS) storage::write(STATIONS_FILE, stations);
    if (dirty & PODCASTS) storage::write(PODCASTS_FILE, podcasts);
    if (dirty & RESUME) storage::write(RESUME_FILE, resume);
    if (dirty & QUEUE) storage::write(QUEUE_FILE, queue_text);
    if (dirty & PLAYLISTS) storage::write(PLAYLISTS_FILE, playlists_text);
}

void mark(uint8_t what, bool visible = true)  // visible: the lists show the change (UI and Web Console redraw)
{
    s_dirty |= what;
    if (visible) s_revision++;
    if (!s_save_queued.exchange(true)) net::post(save_now);
}

void add_history(const std::string &title, const std::string &url, const std::string &podcast)
{
    std::erase_if(s_db.history, [&](const HistoryItem &h) { return h.url == url; });
    s_db.history.insert(s_db.history.begin(), {title, url, podcast, int64_t(time(nullptr))});
    if (s_db.history.size() > MAX_HISTORY) s_db.history.resize(MAX_HISTORY);
    mark(RESUME);
}

// Stores (or clears, when finished) the playing episode's position. Caller holds the lock.
void remember_position(const audio::Status &st)
{
    if (s_now.mode != Mode::Podcast || st.url != s_now.episode.url || st.url.empty()) return;
    const bool finished = st.ended || (st.duration_ms > FINISHED_TAIL_MS && st.position_ms + FINISHED_TAIL_MS >= st.duration_ms);
    auto it = s_db.positions.find(st.url);
    const uint32_t hash = url_hash(st.url);
    const auto done = std::find(s_db.finished.begin(), s_db.finished.end(), hash);
    if (finished) {  // forget the position, remember that it is done (called every tick while it stays stopped: only a change saves)
        if (it == s_db.positions.end() && done != s_db.finished.end()) return;
        if (it != s_db.positions.end()) s_db.positions.erase(it);
        if (done == s_db.finished.end()) {
            if (s_db.finished.size() >= MAX_FINISHED) s_db.finished.erase(s_db.finished.begin());
            s_db.finished.push_back(hash);
        }
    } else {
        if (st.position_ms < 5000 || (it != s_db.positions.end() && it->second == st.position_ms)) return;
        if (it == s_db.positions.end() && s_db.positions.size() >= MAX_POSITIONS) s_db.positions.erase(s_db.positions.begin());
        s_db.positions[st.url] = st.position_ms;
        if (done != s_db.finished.end()) s_db.finished.erase(done);  // listened to again: no longer done
    }
    // While it plays only the saved copy needs it: shown on pause / stop / end, not by rebuilding the lists every 15 s.
    mark(RESUME, finished || st.state != audio::State::Playing);
}

void play_station_at(int index, bool skipping);

// The picked station either plays (its offline mark goes), or is refused / silent for STATION_OFFLINE_MS: then it
// is marked and the next working one is tried, at most STATION_SKIP_MAX in a row. Caller holds the lock.
void watch_station(const audio::Status &st)
{
    if (!s_watching || s_now.mode != Mode::Radio || s_now.station < 0 || s_now.station >= int(s_stations.size())) return;
    const std::string &url = s_stations[s_now.station].url;
    if (st.url != url) return;  // the request hasn't reached the audio task yet
    using S = audio::State;
    if (st.state == S::Playing) {
        s_watching = false;
        s_skips = 0;
        if (s_offline.erase(url)) s_revision++;
        return;
    }
    if (st.state == S::Stopped || st.state == S::Paused) {
        s_watching = false;
        return;
    }
    if (st.state != S::Error && esp_timer_get_time() - s_picked_at < app::STATION_OFFLINE_MS * 1000LL) return;
    s_watching = false;
    s_offline.insert(url);
    s_revision++;
    ESP_LOGW(TAG, "%s offline (%s)", s_now.title.c_str(), st.error.empty() ? "no audio" : st.error.c_str());
    if (++s_skips > app::STATION_SKIP_MAX) return;  // many in a row: likely the network; this one keeps retrying
    const int next = next_working(s_now.station, int(s_stations.size()),
                                  [](int i) { return s_offline.count(s_stations[i].url) > 0; });
    if (next >= 0) net::post([next] { play_station_at(next, true); });
}

std::string track_url(const Now &n)
{
    if (n.track < 0 || n.track >= int(s_tracks.size())) return "";
    const std::string &entry = s_tracks[n.track];
    if (const std::string_view stream = entry_stream_url(entry); !stream.empty()) return std::string(stream);  // a playlist's stream
    return "file:" + n.folder + "/" + entry;
}

void tick(void *)
{
    static uint32_t n;
    const audio::Status st = audio::status();
    std::unique_lock lock(s_mutex);
    // Save every RESUME_SAVE_INTERVAL_S while playing, and right away on pause / stop / end.
    const bool playing = st.state == audio::State::Playing;
    if (!playing || ++n % app::RESUME_SAVE_INTERVAL_S == 0) remember_position(st);
    watch_station(st);
    // A track played to its end: settings.play_mode / shuffle (next, stop after the last, repeat the folder or the
    // track, random). Once only: a new play clears "ended" before the next tick (a repeated track included).
    if (s_now.mode == Mode::Music && st.ended && st.url == track_url(s_now)) {
        const settings::Settings conf = settings::get();
        const int next = conf.shuffle && conf.play_mode != settings::PlayMode::Track
                             ? shuffle_pick(s_played, s_now.track, esp_random(), conf.play_mode == settings::PlayMode::Folder)
                             : track_after_end(conf.play_mode, s_now.track, int(s_tracks.size()));
        const std::string folder = s_now.folder, subtitle = s_now.subtitle;  // copies: play_track resets s_now
        const std::vector<std::string> files = s_tracks;
        if (next >= 0) play_track(folder, files, next, subtitle);
    }
    // An episode played to its end: the next one in the list, nothing after the last. Once only: s_now moves to the new
    // url (until then the audio task still reports the old one, which no longer matches).
    if (s_now.mode == Mode::Podcast && st.ended && st.url == s_now.episode.url && s_now.episode_index + 1 < int(s_episodes.size())) {
        const Podcast show = s_now.podcast;  // copies: play_episode takes the lock and resets s_now
        const std::vector<Episode> list = s_episodes;
        const int next = s_now.episode_index + 1;
        lock.unlock();
        play_episode(show, list, next);
    }
}

void set_now_station(int index)
{
    const Station &s = s_stations[index];
    s_now = {};
    s_now.mode = Mode::Radio;
    s_now.station = index;
    s_now.title = s.name;
    s_now.subtitle = s.genre;
    s_now.favorite = s.favorite;
    s_revision++;
}

std::string sha1_hex(const std::string &text)
{
    uint8_t hash[20];
    size_t len = 0;
    psa_crypto_init();  // no-op once initialized
    if (psa_hash_compute(PSA_ALG_SHA_1, reinterpret_cast<const uint8_t *>(text.data()), text.size(), hash, sizeof hash, &len) != PSA_SUCCESS)
        return {};
    char hex[41];
    for (int i = 0; i < 20; i++) snprintf(hex + i * 2, 3, "%02x", hash[i]);
    return hex;
}

template <typename T, typename Key> int append_new(std::vector<T> &to, std::vector<T> from, Key key)
{
    int added = 0;
    for (T &item : from) {
        if (std::any_of(to.begin(), to.end(), [&](const T &t) { return key(t) == key(item); })) continue;
        to.push_back(std::move(item));
        added++;
    }
    return added;
}

}  // namespace

void init()
{
    const std::string st = storage::read(STATIONS_FILE), pods = storage::read(PODCASTS_FILE), res = storage::read(RESUME_FILE), queue_text = storage::read(QUEUE_FILE),
                      lists = storage::read(PLAYLISTS_FILE);
    {
        std::lock_guard lock(s_mutex);
        s_stations = stations_from_json(st.c_str());
        if (st.empty())  // first boot: preloaded list
            for (const app::StationDef &d : app::DEFAULT_STATIONS) s_stations.push_back({d.name, d.url, d.genre, "", false});
        s_podcasts = podcasts_from_json(pods.c_str());
        s_db = resume_from_json(res.c_str());
        s_queue = queue_from_text(queue_text);
        s_playlists = playlists_from_json(lists.c_str());
        if (!s_stations.empty()) set_now_station(0);
    }
    ESP_LOGI(TAG, "%u stations, %u podcasts, %u resume positions", unsigned(s_stations.size()), unsigned(s_podcasts.size()),
             unsigned(s_db.positions.size()));
    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "media";
    esp_timer_create(&args, &s_tick);
    esp_timer_start_periodic(s_tick, 1000000);
}

uint32_t revision() { return s_revision; }

// ---------------------------------------------------------------------------------------------- stations

std::vector<Station> stations()
{
    std::lock_guard lock(s_mutex);
    return s_stations;
}

void set_stations(std::vector<Station> list)
{
    std::lock_guard lock(s_mutex);
    const std::string playing = s_now.mode == Mode::Radio && s_now.station >= 0 && s_now.station < int(s_stations.size())
                                    ? s_stations[s_now.station].url : "";
    s_stations = std::move(list);
    for (Station &s : s_stations) s.logo = detail::clean_logo(std::move(s.logo));  // from the Web Console: not trusted
    if (s_now.mode == Mode::Radio) {  // keep pointing at the same station after a reorder
        s_now.station = -1;
        for (size_t i = 0; i < s_stations.size(); i++)
            if (s_stations[i].url == playing) set_now_station(int(i));
    }
    mark(STATIONS);
}

void set_favorite(const std::string &url, bool on)
{
    std::lock_guard lock(s_mutex);
    for (Station &s : s_stations)
        if (s.url == url) {
            s.favorite = on;
            s.temp &= !on;  // a favorite is kept
        }
    if (s_now.mode == Mode::Radio && s_now.station >= 0) s_now.favorite = s_stations[s_now.station].favorite;
    mark(STATIONS);
}

std::string export_m3u() { return to_m3u(stations()); }
std::string export_json() { return stations_to_json(stations()); }

int import_m3u(const std::string &text)
{
    std::lock_guard lock(s_mutex);
    const int added = append_new(s_stations, from_m3u(text), [](const Station &s) { return s.url; });
    if (added) mark(STATIONS);
    return added;
}

int import_json(const std::string &text)
{
    std::lock_guard lock(s_mutex);
    const int added = append_new(s_stations, stations_from_json(text.c_str()), [](const Station &s) { return s.url; });
    if (added) mark(STATIONS);
    return added;
}

int add_station(const Station &added)
{
    Station st = added;
    st.logo = detail::clean_logo(std::move(st.logo));
    st.quality.clear();  // a search result's label
    std::lock_guard lock(s_mutex);
    for (size_t i = 0; i < s_stations.size(); i++)
        if (s_stations[i].url == st.url) {
            if (s_stations[i].logo.empty() && !st.logo.empty()) s_stations[i].logo = st.logo, mark(STATIONS);
            if (!st.temp && s_stations[i].temp) {  // added for good after a trial
                s_stations[i].temp = false;
                mark(STATIONS);
            }
            return int(i);
        }
    for (size_t i = 0; st.temp && i < s_stations.size(); i++)
        if (s_stations[i].temp && !s_stations[i].favorite) {  // one station on trial: the new pick takes the old one's row, no index shifts
            s_stations[i] = st;
            mark(STATIONS);
            return int(i);
        }
    s_stations.push_back(st);
    mark(STATIONS);
    return int(s_stations.size()) - 1;
}

void remove_station(const std::string &url)
{
    std::lock_guard lock(s_mutex);
    std::vector<Station> list = s_stations;
    std::erase_if(list, [&](const Station &s) { return s.url == url; });
    set_stations(std::move(list));  // keeps pointing at what plays (or nothing, if that was removed)
}

Station station(int index)
{
    std::lock_guard lock(s_mutex);
    return index >= 0 && index < int(s_stations.size()) ? s_stations[index] : Station{};
}

// radio-browser's entry for a stream, name "" when it isn't listed. *answered as in find_station_logo.
static Station find_station(const std::string &stream_url, bool *answered)
{
    // The directory lists http:// and https:// as different streams, and often only one has the logo: both are asked.
    Station out;
    for (const std::string &url : {stream_url, detail::other_scheme(stream_url)}) {
        if (url.empty()) continue;
        const net::Response r = net::get(detail::radio_by_url_url(url), 8 * 1024);  // a few records, parsed one at a time
        *answered = r.ok();
        if (!r.ok()) break;
        Station found = detail::parse_radio_record(r.body.c_str());
        if (out.name.empty()) out = std::move(found);
        else out.logo = std::move(found.logo);
        if (!out.logo.empty()) break;
    }
    out.url = stream_url;
    return out;
}

std::string find_station_logo(const std::string &stream_url, bool *answered)
{
    const std::string logo = find_station(stream_url, answered).logo;
    if (!logo.empty() || !*answered) return logo;
    // A station listed by its playlist (.m3u / .pls) isn't found by the stream inside it: by name then, same stream.
    std::string name;
    for (const Station &s : stations())
        if (s.url == stream_url) name = s.name;
    if (name.empty()) return "";
    const net::Response r = net::get(detail::radio_by_name_url(name), 64 * 1024);
    *answered = r.ok();
    return r.ok() ? detail::parse_radio_logo_for(r.body.c_str(), stream_url) : "";
}

void set_station_logo(const std::string &stream_url, const std::string &logo)
{
    std::lock_guard lock(s_mutex);
    bool changed = false;
    for (Station &s : s_stations)
        if (s.url == stream_url && s.logo != logo) s.logo = logo, changed = true;
    if (s_now.listed.url == stream_url) s_now.listed.logo = logo;  // a pasted URL: else the Art saver sees an edit and reloads forever
    if (changed) mark(STATIONS);
}

std::vector<Station> find_stations(const StationQuery &q, std::string *error)
{
    const auto [sc_url, sc_form] = shoutcast_request(q);
    const net::Response r = q.shoutcast ? net::post_form(sc_url, sc_form, 256 * 1024) : net::get(radio_search_url(q), 256 * 1024);
    if (!r.ok()) {
        *error = r.error;
        return {};
    }
    std::vector<Station> out = q.shoutcast ? parse_shoutcast_search(r.body.c_str()) : parse_radio_search(r.body.c_str(), q.flac);
    if (out.empty()) *error = "no stations found";
    return out;
}

std::vector<Country> station_countries(std::string *error)
{
    const net::Response r = net::get(radio_countries_url(), 64 * 1024);
    if (!r.ok()) {
        *error = r.error;
        return {};
    }
    std::vector<Country> out = parse_countries(r.body.c_str());
    if (out.empty()) *error = "no countries";
    return out;
}

// ---------------------------------------------------------------------------------------------- podcasts

std::vector<Podcast> subscriptions()
{
    std::lock_guard lock(s_mutex);
    return s_podcasts;
}

namespace {
int today_key()  // 20261204 (UTC), 0 until the clock is set
{
    const time_t now = time(nullptr);
    if (now < 1700000000) return 0;
    tm t;
    gmtime_r(&now, &t);
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}
}  // namespace

void subscribe(const Podcast &p)
{
    std::lock_guard lock(s_mutex);
    Podcast saved = p;
    if (saved.since == 0) saved.since = today_key();  // only episodes after today are "new"
    if (append_new(s_podcasts, {saved}, [](const Podcast &x) { return x.feed_url; })) mark(PODCASTS);
}

void unsubscribe(const std::string &feed_url)
{
    std::lock_guard lock(s_mutex);
    if (std::erase_if(s_podcasts, [&](const Podcast &p) { return p.feed_url == feed_url; })) mark(PODCASTS);
}

bool subscribed(const std::string &feed_url)
{
    std::lock_guard lock(s_mutex);
    return std::any_of(s_podcasts.begin(), s_podcasts.end(), [&](const Podcast &p) { return p.feed_url == feed_url; });
}

bool finished(const std::string &url)
{
    std::lock_guard lock(s_mutex);
    return std::find(s_db.finished.begin(), s_db.finished.end(), url_hash(url)) != s_db.finished.end();
}

std::vector<NewEpisode> new_episodes()
{
    std::vector<Podcast> shows = subscriptions();
    if (shows.size() > app::PODCAST_MAX_CHECKED) shows.resize(app::PODCAST_MAX_CHECKED);
    std::vector<NewEpisode> out;
    for (const Podcast &show : shows) {
        RssReader reader(app::PODCAST_NEW_PER_SHOW);  // newest first, just the top few
        const net::Response r = net::get_chunks(
            show.feed_url, [&](std::string_view piece) { piece.empty() ? reader.reset() : reader.push(piece); }, app::PODCAST_PEEK_BYTES,
            {{"Range", "bytes=0-" + std::to_string(app::PODCAST_PEEK_BYTES - 1)}});
        Feed feed;
        const bool read = r.ok() && reader.finish(feed);
        ESP_LOGI(TAG, "new episodes: %s: %s, %u read, subscribed since %d", show.title.c_str(), read ? "ok" : r.error.c_str(),
                 unsigned(feed.episodes.size()), show.since);
        if (!read) continue;  // a show that is down now is looked at again at the next check
        if (show.since == 0) {  // subscribed before this existed: from today on
            const int today = today_key();
            std::lock_guard lock(s_mutex);
            for (Podcast &p : s_podcasts)
                if (p.feed_url == show.feed_url && p.since == 0 && today) p.since = today, mark(PODCASTS);
            continue;
        }
        for (Episode &e : feed.episodes)
            if (date_key(e.date) > show.since && !finished(e.url) && resume_ms(e.url) == 0) out.push_back({show, std::move(e)});
    }
    return out;
}

std::vector<Podcast> search(const std::string &query, Directory dir, std::string *error)
{
    net::Headers headers;
    if (dir == Directory::PodcastIndex) {
        const settings::Settings conf = settings::get();
        if (conf.podcast_index_key.empty() || conf.podcast_index_secret.empty()) {
            *error = "Podcast Index needs an API key and secret (Web Console > Podcasts)";
            return {};
        }
        const std::string now = std::to_string(time(nullptr));
        headers = {{"X-Auth-Key", conf.podcast_index_key},
                   {"X-Auth-Date", now},
                   {"Authorization", sha1_hex(conf.podcast_index_key + conf.podcast_index_secret + now)}};
    }
    const net::Response r = net::get(search_url(dir, query), 256 * 1024, headers);
    if (!r.ok()) {
        *error = r.error;
        return {};
    }
    std::vector<Podcast> out = parse_search(dir, r.body.c_str());
    if (out.empty()) *error = "no podcasts found";
    return out;
}

std::string cover_url(const std::string &term, bool podcast, int px, const std::string &hint)
{
    if (hint.find("mzstatic.com") != std::string::npos) return detail::cover_sized(hint, px);
    if (term.empty()) return "";
    const net::Response r = net::get(detail::cover_search_url(term, podcast), 64 * 1024);
    if (!r.ok()) return "";
    if (const std::string art = detail::parse_cover(r.body.c_str(), term); !art.empty()) return detail::cover_sized(art, px);
    if (podcast) return "";
    const net::Response d = net::get(detail::deezer_search_url(term), 24 * 1024);  // iTunes has no such song: Deezer
    return d.ok() ? detail::parse_deezer_cover(d.body.c_str(), term, px) : "";
}

bool fetch_feed(const std::string &feed_url, Feed &out, std::string *error)
{
    RssReader reader(app::RSS_MAX_EPISODES);  // parsed as it arrives: the feed itself is never held
    const net::Response r = net::get_chunks(
        feed_url, [&](std::string_view piece) { piece.empty() ? reader.reset() : reader.push(piece); }, app::RSS_MAX_BYTES);
    if (!r.ok()) {
        *error = r.error;
        return false;
    }
    const bool ok = reader.finish(out);
    if (!ok) *error = "not a podcast feed";
    else if (out.episodes.empty()) *error = "feed has no audio episodes";
    return ok && !out.episodes.empty();
}

// ------------------------------------------------------------------------------------- resume / history

uint32_t resume_ms(const std::string &url)
{
    std::lock_guard lock(s_mutex);
    const auto it = s_db.positions.find(url);
    return it == s_db.positions.end() ? 0 : it->second;
}

std::vector<HistoryItem> history()
{
    std::lock_guard lock(s_mutex);
    return s_db.history;
}

// ------------------------------------------------------------------------------------------ now playing

Now now()
{
    Now n;
    {
        std::lock_guard lock(s_mutex);
        n = s_now;
    }
    // a pasted URL: once the stream sends its icy-name, that is its title (and what FAV saves it as)
    if (n.mode == Mode::Radio && n.station < 0 && n.listed.url.empty())
        if (const audio::Status st = audio::status(); !st.station.empty()) n.title = st.station;
    return n;
}

std::vector<Episode> episodes()
{
    std::lock_guard lock(s_mutex);
    return s_episodes;
}

bool station_offline(const std::string &url)
{
    std::lock_guard lock(s_mutex);
    return s_offline.count(url) > 0;
}

void play_station(int index) { play_station_at(index, false); }

void play_url(const std::string &url)
{
    const std::vector<Station> list = stations();
    const auto it = std::find_if(list.begin(), list.end(), [&](const Station &s) { return s.url == url; });
    if (it != list.end()) return play_station(int(it - list.begin()));
    {
        std::lock_guard lock(s_mutex);
        remember_position(audio::status());
        s_now = {};
        s_now.mode = Mode::Radio;  // station -1: not in the list until FAV saves it
        s_now.title = url;
        s_revision++;
    }
    audio::play(url);
    if (url.find_first_of("?@") != std::string::npos) return;  // may hold a token or a password: not sent to the directory
    net::post([url] {
        bool answered = false;
        Station st = find_station(url, &answered);
        std::lock_guard lock(s_mutex);
        if (st.name.empty() || s_now.mode != Mode::Radio || s_now.station >= 0 || s_now.title != url) return;  // unlisted, or something else plays by now
        s_now.title = st.name;
        s_now.subtitle = st.genre;
        s_now.listed = std::move(st);
        s_revision++;
    });
}

namespace {

void play_station_at(int index, bool skipping)
{
    std::string url;
    {
        std::lock_guard lock(s_mutex);
        if (s_stations.empty()) return;
        if (!skipping) s_skips = 0;  // picked by hand: a fresh run of skips
        s_watching = true;
        s_picked_at = esp_timer_get_time();
        remember_position(audio::status());
        index = (index % int(s_stations.size()) + int(s_stations.size())) % int(s_stations.size());
        set_now_station(index);
        url = s_stations[index].url;
        add_history(s_now.title, url, "");
    }
    audio::play(url);
}

}  // namespace

void play_episode(const Podcast &p, const std::vector<Episode> &episodes, int index)
{
    if (index < 0 || index >= int(episodes.size())) return;
    std::string url;
    uint32_t start = 0;
    {
        std::lock_guard lock(s_mutex);
        remember_position(audio::status());
        s_episodes = episodes;
        s_now = {};
        s_now.mode = Mode::Podcast;
        s_now.podcast = p;
        s_now.episode = episodes[index];
        s_now.episode_index = index;
        s_now.title = s_now.episode.title;
        s_now.subtitle = p.title;
        s_revision++;
        url = s_now.episode.url;
        const auto it = s_db.positions.find(url);
        if (it != s_db.positions.end()) start = it->second;
        add_history(s_now.title, url, p.title);
    }
    audio::play(url, start);
}

void play_history(const std::string &url)
{
    HistoryItem h;
    int station = -1;
    {
        std::lock_guard lock(s_mutex);
        const auto it = std::find_if(s_db.history.begin(), s_db.history.end(), [&](const HistoryItem &i) { return i.url == url; });
        if (it == s_db.history.end()) return;
        h = *it;
        for (int i = 0; i < int(s_stations.size()); i++)
            if (s_stations[i].url == url) station = i;
    }
    if (h.podcast.empty()) {
        if (station >= 0) play_station(station);
        else play_url(url);
        return;
    }
    // ponytail: history keeps no feed address, so the episode plays alone (Next/Prev stay on it); open the show for the rest.
    play_episode({h.podcast, "", "", ""}, {Episode{h.title, url, "", "", 0}}, 0);
}

void forget(const std::string &url)
{
    std::lock_guard lock(s_mutex);
    std::erase_if(s_db.history, [&](const HistoryItem &h) { return h.url == url; });
    s_db.positions.erase(url);
    std::erase(s_db.finished, url_hash(url));
    mark(RESUME);
}

void restore_history(const char *json)
{
    ResumeDb db = resume_from_json(json);
    std::lock_guard lock(s_mutex);
    s_db.history = std::move(db.history);
    if (s_db.history.size() > MAX_HISTORY) s_db.history.resize(MAX_HISTORY);
    mark(RESUME);
}

std::vector<DirEntry> list_folder(const std::string &path)
{
    std::vector<DirEntry> out;
    DIR *d = opendir(path.c_str());
    if (!d) return out;
    while (const dirent *e = readdir(d)) {
        const std::string name = e->d_name;
        if (name.empty() || name[0] == '.' || name == "System Volume Information") continue;
        const bool folder = e->d_type == DT_DIR;
        if (folder ? path + "/" + name == app::SETTINGS_DIR : !is_music_file(name)) continue;
        out.push_back({name, folder});
        if (out.size() >= size_t(app::MUSIC_MAX_ENTRIES)) break;
    }
    closedir(d);
    sort_folder(out);
    return out;
}

void play_track(const std::string &folder, const std::vector<std::string> &files, int index, const std::string &subtitle)
{
    if (index < 0 || index >= int(files.size())) return;
    std::string url;
    {
        std::lock_guard lock(s_mutex);
        remember_position(audio::status());
        if (folder != s_played_folder || s_played.size() != files.size()) {  // another folder: a new round
            s_played_folder = folder;
            s_played.assign(files.size(), false);
        }
        s_played[index] = true;
        s_tracks = files;
        s_now = {};
        s_now.mode = Mode::Music;
        s_now.folder = folder;
        s_now.track = index;
        s_now.title = track_title(files[index]);
        s_now.subtitle = !subtitle.empty() ? subtitle : folder == app::SD_MOUNT ? "SD" : compose_accents(folder.substr(folder.rfind('/') + 1));
        s_revision++;
        url = track_url(s_now);
    }
    audio::play(url);
}

bool queue_toggle(const std::string &folder, const std::string &name)
{
    const std::string path = queue_path(app::SD_MOUNT, folder, name);
    if (path.empty()) return false;
    std::lock_guard lock(s_mutex);
    const auto it = std::find(s_queue.begin(), s_queue.end(), path);
    const bool add = it == s_queue.end();
    if (add) s_queue.push_back(path);
    else s_queue.erase(it);
    mark(QUEUE, false);
    return add;
}

bool queued(const std::string &folder, const std::string &name)
{
    const std::string path = queue_path(app::SD_MOUNT, folder, name);
    std::lock_guard lock(s_mutex);
    return !path.empty() && std::find(s_queue.begin(), s_queue.end(), path) != s_queue.end();
}

std::vector<std::string> queue()
{
    std::lock_guard lock(s_mutex);
    return s_queue;
}

void queue_remove(int index)
{
    std::lock_guard lock(s_mutex);
    if (index < 0 || index >= int(s_queue.size())) return;
    s_queue.erase(s_queue.begin() + index);
    mark(QUEUE, false);
}

void queue_clear()
{
    std::lock_guard lock(s_mutex);
    s_queue.clear();
    mark(QUEUE, false);
}

void play_queue(int index) { play_track(app::SD_MOUNT, queue(), index, "QUEUE"); }

// ---------------------------------------------------------------------------------------------- playlists

std::vector<Playlist> playlists()
{
    std::lock_guard lock(s_mutex);
    return s_playlists;
}

std::string playlists_json()
{
    std::lock_guard lock(s_mutex);
    return playlists_to_json(s_playlists);
}

bool set_playlists_json(const std::string &json)
{
    bool valid = false;
    std::vector<Playlist> lists = playlists_from_json(json.c_str(), &valid);
    if (!valid) return false;  // never wipe the lists on a malformed body
    std::lock_guard lock(s_mutex);
    if (lists != s_playlists) {
        s_playlists = std::move(lists);
        mark(PLAYLISTS);
    }
    return true;
}

void play_playlist(int list, int item)
{
    std::vector<std::string> entries;
    std::string name;
    {
        std::lock_guard lock(s_mutex);
        if (list < 0 || list >= int(s_playlists.size())) return;
        name = s_playlists[list].name;
        for (const PlaylistItem &it : s_playlists[list].items) entries.push_back(playlist_entry(it));
        s_played_folder.clear();  // a new shuffle round, even over the same card root as the queue
    }
    play_track(app::SD_MOUNT, entries, item, name);
}

std::string playlist_m3u(int list)
{
    std::lock_guard lock(s_mutex);
    return list >= 0 && list < int(s_playlists.size()) ? playlist_to_m3u(s_playlists[list]) : "";
}

int import_playlist(const std::string &name, const std::string &m3u)
{
    Playlist p = playlist_from_m3u(name, m3u);
    std::lock_guard lock(s_mutex);
    if (p.items.empty() || s_playlists.size() >= size_t(app::PLAYLISTS_MAX)) return -1;
    if (p.name.empty()) p.name = "Playlist " + std::to_string(s_playlists.size() + 1);
    s_playlists.push_back(std::move(p));
    mark(PLAYLISTS);
    return int(s_playlists.size()) - 1;
}

void remove_playlist(int list)
{
    std::lock_guard lock(s_mutex);
    if (list < 0 || list >= int(s_playlists.size())) return;
    s_playlists.erase(s_playlists.begin() + list);
    mark(PLAYLISTS);
}

int playlist_from_queue()
{
    std::lock_guard lock(s_mutex);
    if (s_queue.empty() || s_playlists.size() >= size_t(app::PLAYLISTS_MAX)) return -1;
    Playlist p{"Queue " + std::to_string(s_playlists.size() + 1), {}};
    for (const std::string &path : s_queue) {
        if (p.items.size() >= size_t(app::PLAYLIST_ITEMS_MAX)) break;
        p.items.push_back({path, ""});
    }
    s_playlists.push_back(std::move(p));
    mark(PLAYLISTS);
    return int(s_playlists.size()) - 1;
}

std::string display_name(const std::string &name, bool folder) { return folder ? compose_accents(name) : track_title(name); }

std::string music_path(const std::string &folder, const std::string &name)
{
    return music_upload_path(app::SD_MOUNT, folder, name);
}

std::vector<std::string> tracks()
{
    std::lock_guard lock(s_mutex);
    return s_tracks;
}

void next()
{
    Now n = now();
    if (n.mode == Mode::Radio) return play_station(n.station + 1);
    if (n.mode == Mode::Music) {  // round the folder
        const std::vector<std::string> list = tracks();
        if (settings::get().shuffle) {  // Next in shuffle: a random one
            std::lock_guard lock(s_mutex);
            const int pick = shuffle_pick(s_played, n.track, esp_random(), true);
            if (pick >= 0) return play_track(n.folder, list, pick, n.subtitle);
        }
        return play_track(n.folder, list, list.empty() ? 0 : (n.track + 1) % int(list.size()), n.subtitle);
    }
    play_episode(n.podcast, episodes(), std::min(n.episode_index + 1, int(episodes().size()) - 1));
}

void prev()
{
    Now n = now();
    if (n.mode == Mode::Radio) return play_station(std::max(n.station, 0) - 1);  // not in the list: as from the first
    if (n.mode == Mode::Music) {
        const std::vector<std::string> list = tracks();
        return play_track(n.folder, list, list.empty() ? 0 : (n.track + int(list.size()) - 1) % int(list.size()), n.subtitle);
    }
    play_episode(n.podcast, episodes(), std::max(n.episode_index - 1, 0));
}

void play_pause()
{
    const audio::Status st = audio::status();
    switch (st.state) {
    case audio::State::Paused: return audio::resume();
    case audio::State::Stopped:
    case audio::State::Error: {
        const Now n = now();
        if (n.mode == Mode::Podcast && n.episode_index >= 0) return play_episode(n.podcast, episodes(), n.episode_index);
        if (n.mode == Mode::Music) return play_track(n.folder, tracks(), n.track, n.subtitle);
        if (n.station < 0 && st.url.rfind("http", 0) == 0) return audio::play(st.url);  // a pasted address, not in the list
        return play_station(std::max(0, n.station));
    }
    default: {
        std::lock_guard lock(s_mutex);
        remember_position(st);
    }
        audio::pause();  // live streams stop, files pause
    }
}

void stop()
{
    {
        std::lock_guard lock(s_mutex);
        remember_position(audio::status());
    }
    audio::stop();
}

void toggle_favorite()
{
    const Now n = now();
    if (n.mode != Mode::Radio) return;
    if (n.station < 0) {  // a pasted URL: save it as a favorite station, named after its icy-name when it sends one
        const audio::Status st = audio::status();
        if (st.url.empty()) return;
        Station add = n.listed.url.empty() ? Station{st.station.empty() ? st.url : st.station, st.url, "", ""} : n.listed;
        add.favorite = true;
        const int index = add_station(add);
        set_favorite(add.url, true);  // it may already be in the list
        std::lock_guard lock(s_mutex);
        if (index < int(s_stations.size())) set_now_station(index);
        return;
    }
    const std::vector<Station> list = stations();
    if (n.station < int(list.size())) set_favorite(list[n.station].url, !list[n.station].favorite);
}

}  // namespace media
