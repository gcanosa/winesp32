#pragma once
// Pure News logic (no ESP-IDF headers), host-tested by test/news_logic_test.cpp. Duplicate detection follows the
// botIAask RSS fetcher: two items are the same story when any of their keys match (normalized link, guid within a
// feed, or title within a feed), so a changed guid or a link with new tracking parameters doesn't show a story twice.

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "news.h"

namespace news::detail {

struct Parsed {
    std::string title;        // the feed's own title
    std::vector<Item> items;  // newest first, at most max_items; time 0 when undated
};
// RSS 2.0, RSS 1.0 (RDF) or Atom. False if the text is none of them (an HTML page, an error body).
bool parse_feed(std::string_view xml, Parsed &out, size_t max_items);

int64_t parse_date(std::string_view s);              // RFC 822 or RFC 3339 -> Unix seconds UTC, 0 if unparseable
std::string normalize_link(std::string_view url);    // https, lower-case host, no port/fragment/tracking params, sorted query
std::string age(int64_t t, int64_t now);             // "now", "5m", "3h", "2d", then "12 Nov"

// Next list: `fetched` (this cycle's items, feed and source set) merged with `previous` (items of feeds still
// configured), duplicates dropped, sorted by time (newest first) and cut to max_items. A fetched item already in
// `previous` keeps its NEW mark and, if undated, its first-seen time. New items are NEW only when their feed is in
// `known` (fetched before), so adding a feed doesn't flood the card with marks. Future dates are cut to `now`.
std::vector<Item> merge(const std::vector<Item> &previous, std::vector<Item> fetched, const std::set<std::string> &known,
                        int64_t now, size_t max_items);

std::string to_json(const std::vector<Item> &items, const std::set<std::string> &known);
void from_json(const char *json, std::vector<Item> &items, std::set<std::string> &known);

}  // namespace news::detail
