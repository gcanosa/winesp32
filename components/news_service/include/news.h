#pragma once
// News: RSS / Atom feeds from settings.news_feeds, fetched every news_refresh_min as net jobs and merged into one
// list of the newest headlines, sorted by publication date only. The same story listed twice (in one feed or in two)
// shows once. The list is cached in news.json, so headlines show right after boot.

#include <cstdint>
#include <string>
#include <vector>

namespace news {

struct Item {
    std::string title;
    std::string link;
    std::string summary;  // plain text, at most app::NEWS_SUMMARY_MAX_BYTES
    std::string guid;
    std::string feed;     // URL of the feed it came from
    std::string source;   // that feed's name
    int64_t time = 0;     // published, Unix seconds UTC (first seen, if the feed gives no date)
    bool fresh = false;   // arrived since the News card was last viewed
    bool operator==(const Item &) const = default;
};

struct FeedState {
    std::string name, url;
    bool fetched = false;  // false until the first attempt since boot
    bool ok = false;
    std::string error;
    int items = 0;         // items in the last good download
    bool enabled = true;   // settings.news_feeds[i].enabled
};

void init();
uint32_t revision();               // bumps whenever items() or feeds() change
std::vector<Item> items();         // newest first
std::vector<FeedState> feeds();    // settings.news_feeds in order, with their last fetch result
void refresh();                    // fetch every enabled feed now, in the background (nothing while settings.news_enabled is off)
void set_feed_enabled(int index, bool on);  // a disabled feed is not fetched and its headlines go at the next fetch
// Blocking: call from a net job. Downloads url to check it is a feed, then adds it, named by its own title.
bool add_feed(const std::string &url, std::string *error);
void remove_feed(int index);
void clear();                      // drops every loaded headline (and the cached copy); a fetch while FETCH is on brings them back
void mark_viewed();                // clears the NEW marks
std::string age(int64_t time);     // "now", "5m", "3h", "2d", "12 Nov"; "" until the clock is set

}  // namespace news
