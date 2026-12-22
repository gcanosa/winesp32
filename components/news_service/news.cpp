// News runtime: a 10 s esp_timer decides when a refresh is due and posts it as a net job (one feed download at a
// time, like every other net job). Items live in memory under a mutex and are cached in news.json.
#include <algorithm>
#include <atomic>
#include <ctime>
#include <map>
#include <mutex>
#include <utility>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "media.h"
#include "net.h"
#include "news.h"
#include "news_logic.h"
#include "settings.h"
#include "storage.h"
#include "wifi.h"
#include "xml.h"

namespace news {
namespace {

using namespace detail;
const char *TAG = "news";
constexpr char CACHE[] = "news.json";
constexpr time_t CLOCK_VALID = 1735689600;  // 2025-01-01: before SNTP sets the clock, ages and dates mean nothing
const net::Headers HEADERS = {{"Accept", "application/rss+xml, application/atom+xml, application/xml;q=0.9, text/xml;q=0.9, */*;q=0.8"}};

std::mutex s_mutex;
std::vector<Item> s_items;
std::set<std::string> s_known;          // feeds fetched at least once: only their new items get NEW marks
std::map<std::string, FeedState> s_state;  // by URL, last result since boot
std::atomic<uint32_t> s_revision;
std::atomic<bool> s_queued;
std::atomic<bool> s_all_failed;  // the last fetch got no feed at all: try again soon
int64_t s_last_fetch_us = -1;
esp_timer_handle_t s_timer;

void save()
{
    std::string text;
    {
        std::lock_guard lock(s_mutex);
        text = to_json(s_items, s_known);
    }
    // Writing internal flash pauses both cores for the whole write (0.3-0.8 s, an audible gap), and the cache only
    // saves a few seconds of fetching after a reboot: on the SD card only, and only when something changed.
    if (!storage::on_sd()) return;
    static size_t saved_hash;
    const size_t h = std::hash<std::string>{}(text);
    if (h == saved_hash) return;
    if (storage::write_sd_only(CACHE, text)) saved_hash = h;
}

// no_connection given: reports that and leaves the second try to the caller.
bool fetch(const std::string &url, size_t max_items, Parsed &out, std::string &error, bool *no_connection = nullptr)
{
    net::Response r = net::get(url, app::NEWS_FEED_MAX_BYTES, HEADERS);
    if (no_connection) *no_connection = r.status == 0;
    else if (r.status == 0) {  // no connection (busy TLS at boot, a Wi-Fi hiccup): one more try before reporting it
        vTaskDelay(pdMS_TO_TICKS(3000));
        r = net::get(url, app::NEWS_FEED_MAX_BYTES, HEADERS);
    }
    if (!r.ok()) {
        error = r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error;
        return false;
    }
    if (!parse_feed(r.body, out, max_items)) {
        error = "not an RSS or Atom feed";
        return false;
    }
    return true;
}

// A feed whose items stay in the list: a news feed, or a subscribed podcast (its new episodes are listed like headlines).
bool configured(const settings::Settings &conf, const std::string &url)
{
    return std::any_of(conf.news_feeds.begin(), conf.news_feeds.end(), [&](const settings::NewsFeed &f) { return f.enabled && f.url == url; }) ||
           media::subscribed(url);
}

// One refresh. Every feed and podcast is a net job of its own, so a search waits for one download and not for all of them.
struct Run {
    bool on = false, asked = false, answered = false;
    std::vector<Item> next;
    std::set<std::string> known;
    std::vector<std::string> good;
    std::map<std::string, int> tries;  // by feed URL; 1 = had no connection, once more after the others
    std::set<std::string> shows;       // podcasts asked in this run
};
Run s_run;                    // net task only
std::atomic<bool> s_cleared;  // clear() while a run is on: what it holds goes too

void fetch_feed(const settings::Settings &conf, const settings::NewsFeed &f)
{
    FeedState st{f.name, f.url, true, false, "", 0};
    Parsed p;
    bool no_connection;
    int &tries = s_run.tries[f.url];
    s_run.asked = true;
    if (fetch(f.url, size_t(conf.news_max_items), p, st.error, &no_connection)) {
        st.ok = true;
        st.items = int(p.items.size());
        for (Item &it : p.items) {
            it.feed = f.url;
            it.source = f.name.empty() ? p.title : f.name;
        }
        // One feed at a time: at most 2 x news_max_items items in memory (small strings land in internal RAM).
        s_run.next = merge(s_run.next, std::move(p.items), s_run.known, time(nullptr), size_t(conf.news_max_items));
        s_run.good.push_back(f.url);
        s_run.answered = true;
    } else {
        ESP_LOGW(TAG, "%s: %s", f.url.c_str(), st.error.c_str());
    }
    tries = no_connection ? tries + 1 : 2;
    std::lock_guard lock(s_mutex);
    s_state[f.url] = std::move(st);
}

// New episodes of a subscribed podcast, as headlines (source = the show). False when it was asked less than
// PODCAST_CHECK_S ago; a feed that didn't answer is asked again at the next refresh.
bool fetch_show(const settings::Settings &conf, const media::Podcast &show)
{
    static std::map<std::string, int64_t> checked;  // by feed URL, esp_timer us
    const auto last = checked.find(show.feed_url);
    if (last != checked.end() && esp_timer_get_time() - last->second < app::PODCAST_CHECK_S * 1000000) return false;
    s_run.asked = true;
    std::vector<media::Episode> episodes;
    if (!media::new_episodes(show, episodes)) return true;
    checked[show.feed_url] = esp_timer_get_time();
    s_run.answered = true;
    if (episodes.empty()) return true;
    std::vector<Item> items;
    for (media::Episode &e : episodes) {
        Item it;
        it.title = std::move(e.title);
        it.link = e.url;
        it.guid = e.guid.empty() ? e.url : std::move(e.guid);
        it.feed = show.feed_url;
        it.source = show.title;
        it.time = e.published;
        items.push_back(std::move(it));
    }
    s_run.known.insert(show.feed_url), s_run.good.push_back(show.feed_url);  // only newer episodes get here: NEW, not a first import
    s_run.next = merge(s_run.next, std::move(items), s_run.known, time(nullptr), size_t(conf.news_max_items));
    return true;
}

// Fetches the next thing due. False when nothing is left. The settings are read every time: a feed added meanwhile is in.
bool fetch_next()
{
    const settings::Settings conf = settings::get();
    for (int pass = 0; pass < 2; pass++)
        for (const settings::NewsFeed &f : conf.news_feeds) {
            if (!f.enabled || s_run.tries[f.url] != pass) continue;
            // No connection (busy TLS at boot, a Wi-Fi hiccup): give it a moment, but not while someone waits
            for (int i = 0; pass && i < 30; i++) {
                if (net::waiting()) return true;
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            fetch_feed(conf, f);
            return true;
        }
    std::vector<media::Podcast> shows = media::subscriptions();
    if (shows.size() > app::PODCAST_MAX_CHECKED) shows.resize(app::PODCAST_MAX_CHECKED);
    for (const media::Podcast &show : shows)
        if (s_run.shows.insert(show.feed_url).second && fetch_show(conf, show)) return true;
    return false;
}

void publish()
{
    {
        const settings::Settings latest = settings::get();  // a feed removed meanwhile stays removed
        std::erase_if(s_run.next, [&](const Item &it) { return !configured(latest, it.feed); });
        std::lock_guard lock(s_mutex);
        for (const Item &seen : s_items)  // read while this fetch ran: stays read
            if (!seen.fresh)
                for (Item &it : s_run.next)
                    if (it.feed == seen.feed && it.title == seen.title) it.fresh = false;
        s_items = std::move(s_run.next);
        for (const std::string &u : s_run.good)
            if (configured(latest, u)) s_known.insert(u);
        s_revision++;
    }
    save();
}

void fetch_all()
{
    if (!s_run.on) {
        if (wifi::status().state != wifi::State::Connected || time(nullptr) < CLOCK_VALID) {
            s_queued = false;
            return;
        }
        const settings::Settings conf = settings::get();
        s_run.on = true;
        std::lock_guard lock(s_mutex);
        s_cleared = false;
        for (const Item &it : s_items)
            if (configured(conf, it.feed)) s_run.next.push_back(it);
        s_run.known = s_known;
    }
    if (s_cleared.exchange(false)) s_run.next.clear();
    if (fetch_next()) return net::post_background(fetch_all);
    s_all_failed = s_run.asked && !s_run.answered;
    publish();
    s_run = {};
    s_last_fetch_us = esp_timer_get_time();
    s_queued = false;  // when done, not when started: the tick would queue a second run while this one is on
}

void queue_fetch()
{
    if (!settings::get().news_enabled) return;
    if (!s_queued.exchange(true)) net::post_background(fetch_all);
}

void tick(void *)
{
    const settings::Settings conf = settings::get();
    const bool any_feed = std::any_of(conf.news_feeds.begin(), conf.news_feeds.end(), [](const settings::NewsFeed &f) { return f.enabled; });
    if (!conf.news_enabled || (!any_feed && media::subscriptions().empty()) || wifi::status().state != wifi::State::Connected || time(nullptr) < CLOCK_VALID) return;
    const int64_t period_us = int64_t(s_all_failed ? std::min(conf.news_refresh_min, app::FETCH_RETRY_MIN) : conf.news_refresh_min) * 60 * 1000000;
    if (s_last_fetch_us < 0 || esp_timer_get_time() - s_last_fetch_us >= period_us) queue_fetch();
}

}  // namespace

void init()
{
    {
        std::lock_guard lock(s_mutex);
        from_json(storage::read(CACHE).c_str(), s_items, s_known);
    }
    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "news";
    esp_timer_create(&args, &s_timer);
    esp_timer_start_periodic(s_timer, 10 * 1000000);  // checks every 10 s; fetches only when due
}

uint32_t revision() { return s_revision; }

std::vector<Item> items()
{
    std::lock_guard lock(s_mutex);
    return s_items;
}

std::vector<FeedState> feeds()
{
    const settings::Settings conf = settings::get();
    std::lock_guard lock(s_mutex);
    std::vector<FeedState> out;
    for (const settings::NewsFeed &f : conf.news_feeds) {
        const auto it = s_state.find(f.url);
        out.push_back(it == s_state.end() ? FeedState{f.name, f.url, false, false, "", 0} : it->second);
        out.back().name = f.name;
        out.back().enabled = f.enabled;
    }
    return out;
}

void refresh() { queue_fetch(); }

bool add_feed(const std::string &input, std::string *error)
{
    std::string url(xml::trim(input));
    if (url.find("://") == std::string::npos) url = "https://" + url;
    const settings::Settings conf = settings::get();
    if (int(conf.news_feeds.size()) >= app::NEWS_MAX_FEEDS) {
        *error = "already " + std::to_string(app::NEWS_MAX_FEEDS) + " feeds";
        return false;
    }
    for (const settings::NewsFeed &f : conf.news_feeds)
        if (f.url == url) {
            *error = "already added";
            return false;
        }
    Parsed p;
    if (!fetch(url, 1, p, *error)) return false;
    std::string name = p.title;
    if (name.empty()) {  // the host, without "www."
        name = url.substr(url.find("://") + 3);
        name = name.substr(0, name.find('/'));
        if (name.rfind("www.", 0) == 0) name = name.substr(4);
    }
    bool added = false;
    settings::update([&](settings::Settings &s) {
        if (int(s.news_feeds.size()) >= app::NEWS_MAX_FEEDS) return;
        s.news_feeds.push_back({name, url});
        added = true;
    });
    if (!added) {
        *error = "feed list is full";
        return false;
    }
    ESP_LOGI(TAG, "added %s", url.c_str());
    s_revision++;
    queue_fetch();
    return true;
}

void remove_feed(int index)
{
    std::string url;
    settings::update([&](settings::Settings &s) {
        if (index < 0 || index >= int(s.news_feeds.size())) return;
        url = s.news_feeds[index].url;
        s.news_feeds.erase(s.news_feeds.begin() + index);
    });
    if (url.empty()) return;
    {
        std::lock_guard lock(s_mutex);
        std::erase_if(s_items, [&](const Item &it) { return it.feed == url; });
        s_known.erase(url);  // re-adding it later starts without NEW marks again
        s_state.erase(url);
        s_revision++;
    }
    net::post(save);
}

void set_feed_enabled(int index, bool on)
{
    bool changed = false;
    settings::update([&](settings::Settings &s) {
        if (index >= 0 && index < int(s.news_feeds.size())) changed = std::exchange(s.news_feeds[index].enabled, on) != on;
    });
    if (!changed) return;
    {
        std::lock_guard lock(s_mutex);
        s_revision++;
    }
    queue_fetch();  // off: its headlines are dropped; on: it is read now
}

void clear()
{
    {
        std::lock_guard lock(s_mutex);
        std::vector<Item>().swap(s_items);  // frees the memory, not just the count
        s_cleared = true;
        s_revision++;
    }
    net::post(save);
}

void mark_viewed()
{
    bool changed = false;
    {
        std::lock_guard lock(s_mutex);
        for (Item &it : s_items) changed |= std::exchange(it.fresh, false);
        if (changed) s_revision++;
    }
    // ponytail: not saved here (a flash write is an audible gap); the next fetch saves the cleared marks
}

std::string age(int64_t t)
{
    const time_t now = time(nullptr);
    return now < CLOCK_VALID ? "" : detail::age(t, now);
}

}  // namespace news
