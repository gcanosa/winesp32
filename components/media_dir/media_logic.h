#pragma once
// Pure media_dir logic (no ESP-IDF headers), host-tested by test/media_logic_test.cpp: JSON codecs, M3U, RSS and
// podcast directory results.

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "media.h"

namespace media::detail {

std::string stations_to_json(const std::vector<Station> &list);
std::vector<Station> stations_from_json(const char *json);  // [..] or {"stations":[..]}; skips entries without a URL
std::string podcasts_to_json(const std::vector<Podcast> &list);
std::vector<Podcast> podcasts_from_json(const char *json);

struct ResumeDb {
    std::map<std::string, uint32_t> positions;  // episode URL -> ms
    std::vector<HistoryItem> history;            // newest first
    bool operator==(const ResumeDb &) const = default;
};
std::string resume_to_json(const ResumeDb &db);
ResumeDb resume_from_json(const char *json);

std::string to_m3u(const std::vector<Station> &list);
std::vector<Station> from_m3u(std::string_view text);  // #EXTINF names (and group-title as genre) when present

// RSS 2.0 podcast feed: channel title/author and the items that have an audio <enclosure>, newest first,
// at most max_episodes. False if it isn't a feed.
bool parse_rss(std::string_view xml, Feed &out, size_t max_episodes);
uint32_t parse_duration(std::string_view s);         // "1:02:03", "62:03" or "3723" -> seconds
std::string short_date(std::string_view rfc822);     // "Tue, 12 Nov 2026 10:00:00 GMT" -> "12 Nov 2026"
int date_key(std::string_view rfc822);               // 20261112, 0 if unparseable (for ordering)

std::vector<Podcast> parse_search(Directory dir, const char *json);
std::string search_url(Directory dir, const std::string &query);  // without auth headers

// radio-browser.info: station query URL, and the results the decoder can play (MP3, AAC/AAC+, HLS), deduped by
// stream URL, in the order given. Countries come with the number of working stations in each.
std::string radio_search_url(const StationQuery &q);
std::vector<Station> parse_radio_search(const char *json);
std::string radio_countries_url();
std::vector<Country> parse_countries(const char *json);  // "The United States Of America" -> "United States Of America"

// The first index after `from` (wrapping around, `from` itself excluded) that isn't offline(i), or -1.
template <typename Offline> int next_working(int from, int count, Offline &&offline)
{
    for (int k = 1; k < count; k++)
        if (const int i = ((from + k) % count + count) % count; !offline(i)) return i;
    return -1;
}

}  // namespace media::detail
