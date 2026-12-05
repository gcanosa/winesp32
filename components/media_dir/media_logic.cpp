#include "media_logic.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "app_config.h"
#include "cJSON.h"
#include "xml.h"

namespace media::detail {
namespace {

using Json = std::unique_ptr<cJSON, void (*)(cJSON *)>;
Json parse(const char *text) { return Json(text ? cJSON_Parse(text) : nullptr, cJSON_Delete); }

std::string str(const cJSON *obj, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

std::string print(cJSON *root)
{
    char *text = cJSON_PrintUnformatted(root);
    std::string out = text ? text : "";
    cJSON_free(text);
    cJSON_Delete(root);
    return out;
}

const cJSON *array_in(const cJSON *root, const char *key)
{
    if (cJSON_IsArray(root)) return root;
    const cJSON *a = cJSON_GetObjectItemCaseSensitive(root, key);
    return cJSON_IsArray(a) ? a : nullptr;
}

using xml::iequals_prefix;
using xml::month_number;
using xml::tag_attr;
using xml::tag_text;
using xml::trim;

}  // namespace

// ------------------------------------------------------------------------------------------------- JSON

std::string stations_to_json(const std::vector<Station> &list)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "stations");
    for (const Station &s : list) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", s.name.c_str());
        cJSON_AddStringToObject(o, "url", s.url.c_str());
        cJSON_AddStringToObject(o, "genre", s.genre.c_str());
        cJSON_AddStringToObject(o, "country", s.country.c_str());
        cJSON_AddBoolToObject(o, "favorite", s.favorite);
        if (s.temp) cJSON_AddBoolToObject(o, "temp", true);
        cJSON_AddItemToArray(arr, o);
    }
    return print(root);
}

std::vector<Station> stations_from_json(const char *json)
{
    std::vector<Station> out;
    const Json root = parse(json);
    const cJSON *arr = array_in(root.get(), "stations");
    const cJSON *o;
    cJSON_ArrayForEach(o, arr)
    {
        Station s{str(o, "name"), str(o, "url"), str(o, "genre"), str(o, "country"),
                  cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "favorite")) != 0,
                  cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "temp")) != 0};
        if (s.url.empty()) continue;
        if (s.name.empty()) s.name = s.url;
        out.push_back(std::move(s));
    }
    return out;
}

std::string podcasts_to_json(const std::vector<Podcast> &list)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "podcasts");
    for (const Podcast &p : list) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", p.title.c_str());
        cJSON_AddStringToObject(o, "author", p.author.c_str());
        cJSON_AddStringToObject(o, "feed_url", p.feed_url.c_str());
        cJSON_AddStringToObject(o, "image", p.image.c_str());
        cJSON_AddItemToArray(arr, o);
    }
    return print(root);
}

std::vector<Podcast> podcasts_from_json(const char *json)
{
    std::vector<Podcast> out;
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, array_in(root.get(), "podcasts"))
    {
        Podcast p{str(o, "title"), str(o, "author"), str(o, "feed_url"), str(o, "image")};
        if (!p.feed_url.empty()) out.push_back(std::move(p));
    }
    return out;
}

std::string resume_to_json(const ResumeDb &db)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *pos = cJSON_AddObjectToObject(root, "positions");
    for (const auto &[url, ms] : db.positions) cJSON_AddNumberToObject(pos, url.c_str(), ms);
    cJSON *hist = cJSON_AddArrayToObject(root, "history");
    for (const HistoryItem &h : db.history) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", h.title.c_str());
        cJSON_AddStringToObject(o, "url", h.url.c_str());
        cJSON_AddStringToObject(o, "podcast", h.podcast.c_str());
        cJSON_AddNumberToObject(o, "at", double(h.at));
        cJSON_AddItemToArray(hist, o);
    }
    return print(root);
}

ResumeDb resume_from_json(const char *json)
{
    ResumeDb db;
    const Json root = parse(json);
    const cJSON *v;
    cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(root.get(), "positions"))
    {
        if (cJSON_IsNumber(v) && v->valuedouble > 0) db.positions[v->string] = uint32_t(v->valuedouble);
    }
    cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(root.get(), "history"))
    {
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(v, "at");
        HistoryItem h{str(v, "title"), str(v, "url"), str(v, "podcast"), cJSON_IsNumber(at) ? int64_t(at->valuedouble) : 0};
        if (!h.url.empty()) db.history.push_back(std::move(h));
    }
    return db;
}

// -------------------------------------------------------------------------------------------------- M3U

std::string to_m3u(const std::vector<Station> &list)
{
    std::string out = "#EXTM3U\n";
    for (const Station &s : list) {
        out += "#EXTINF:-1";
        if (!s.genre.empty()) out += " group-title=\"" + s.genre + "\"";
        out += "," + s.name + "\n" + s.url + "\n";
    }
    return out;
}

std::vector<Station> from_m3u(std::string_view text)
{
    std::vector<Station> out;
    std::string name, genre;
    while (!text.empty()) {
        const size_t eol = text.find_first_of("\r\n");
        const std::string_view line = trim(text.substr(0, eol));
        text = eol == std::string_view::npos ? std::string_view{} : text.substr(eol + 1);
        if (iequals_prefix(line, "#EXTINF:")) {
            const size_t comma = line.rfind(',');  // attribute values may contain commas, the title follows the last
            name = comma == std::string_view::npos ? "" : std::string(trim(line.substr(comma + 1)));
            genre = std::string(tag_attr(std::string("<x ") + std::string(line.substr(0, comma)) + ">", "x", "group-title"));
        } else if (!line.empty() && line[0] != '#') {
            if (line.find("://") != std::string_view::npos) out.push_back({name.empty() ? std::string(line) : name, std::string(line), genre, "", false});
            name.clear();
            genre.clear();
        }
    }
    return out;
}

// -------------------------------------------------------------------------------------------------- RSS

uint32_t parse_duration(std::string_view s)
{
    s = trim(s);
    uint32_t total = 0, part = 0;
    bool any = false;
    for (char c : s) {
        if (c >= '0' && c <= '9') part = part * 10 + uint32_t(c - '0'), any = true;
        else if (c == ':') total = (total + part) * 60, part = 0;
        else if (c == '.') break;  // "3723.5"
        else return 0;
    }
    return any ? total + part : 0;
}

namespace {
// "Tue, 12 Nov 2026 ..." -> day, month, year (the weekday is optional).
bool split_date(std::string_view d, int &day, int &month, int &year)
{
    d = trim(d);
    if (const size_t comma = d.find(','); comma != std::string_view::npos && comma < 10) d = trim(d.substr(comma + 1));
    const size_t a = d.find(' ');
    if (a == std::string_view::npos) return false;
    const size_t b = d.find(' ', a + 1);
    day = atoi(std::string(d.substr(0, a)).c_str());
    month = month_number(d.substr(a + 1));
    year = atoi(std::string(d.substr(b == std::string_view::npos ? d.size() : b + 1, 4)).c_str());
    return day > 0 && month > 0 && year > 1900;
}
}  // namespace

std::string short_date(std::string_view rfc822)
{
    int day, month, year;
    if (!split_date(rfc822, day, month, year)) return std::string(trim(rfc822));
    static const char *const names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    return std::to_string(day) + " " + names[month - 1] + " " + std::to_string(year);
}

int date_key(std::string_view rfc822)
{
    int day, month, year;
    return split_date(rfc822, day, month, year) ? year * 10000 + month * 100 + day : 0;
}

bool parse_rss(std::string_view xml, Feed &out, size_t max_episodes)
{
    out = {};
    const size_t channel = xml.find("<channel");
    if (channel == std::string_view::npos) return false;
    xml.remove_prefix(channel);
    const size_t first_item = xml.find("<item");
    const std::string_view head = xml.substr(0, first_item);
    out.title = xml::unescape(tag_text(head, "title"));
    out.author = xml::unescape(tag_text(head, "itunes:author"));
    std::vector<std::pair<int, Episode>> items;  // date key, episode
    for (size_t at = first_item; at != std::string_view::npos; at = xml.find("<item", at + 1)) {
        if (at + 5 < xml.size() && xml[at + 5] != '>' && xml[at + 5] != ' ') continue;  // <items>, <itemref>
        const size_t end = xml.find("</item>", at);
        if (end == std::string_view::npos) break;
        const std::string_view item = xml.substr(at, end - at);
        Episode e;
        e.url = xml::unescape(tag_attr(item, "enclosure", "url"));
        if (e.url.empty()) continue;  // no audio
        e.title = xml::unescape(tag_text(item, "title"));
        const std::string date = xml::unescape(tag_text(item, "pubDate"));
        e.date = short_date(date);
        e.guid = xml::unescape(tag_text(item, "guid"));
        e.duration_s = parse_duration(xml::unescape(tag_text(item, "itunes:duration")));
        items.emplace_back(date_key(date), std::move(e));
    }
    // Most feeds list newest first; some go oldest first. Order by date so the newest episodes are kept.
    std::stable_sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (size_t i = 0; i < items.size() && i < max_episodes; i++) out.episodes.push_back(std::move(items[i].second));
    return true;
}

// ---------------------------------------------------------------------------------------------- search

namespace {
std::string encode(const std::string &query)
{
    std::string q;
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned char c : query) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') q += char(c);
        else q += '%', q += hex[c >> 4], q += hex[c & 15];
    }
    return q;
}
}  // namespace

std::string search_url(Directory dir, const std::string &query)
{
    const std::string q = encode(query);
    switch (dir) {
    case Directory::PodcastIndex: return std::string(app::PODCAST_INDEX_URL) + "/search/byterm?max=25&q=" + q;
    case Directory::Fyyd: return std::string(app::FYYD_URL) + "/search/podcast?count=25&title=" + q;
    default: return std::string(app::ITUNES_SEARCH_URL) + "?media=podcast&entity=podcast&limit=25&term=" + q;
    }
}

std::string radio_search_url(const StationQuery &q)
{
    static const char *const orders[] = {"clickcount", "clicktrend", "votes"};  // order = StationOrder
    std::string url = std::string(app::RADIO_BROWSER_URL) + "/stations/search?hidebroken=true&reverse=true&order=" +
                      orders[int(q.order)] + "&limit=" + std::to_string(app::RADIO_SEARCH_LIMIT);
    if (!q.name.empty()) url += "&name=" + encode(q.name);
    if (!q.tag.empty()) url += "&tag=" + encode(q.tag);
    if (!q.country.empty()) url += "&countrycode=" + encode(q.country);
    return url;
}

std::string radio_countries_url()
{
    return std::string(app::RADIO_BROWSER_URL) + "/countries?order=stationcount&reverse=true&hidebroken=true";
}

std::vector<Country> parse_countries(const char *json)
{
    std::vector<Country> out;
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, root.get())
    {
        Country c{str(o, "name"), str(o, "iso_3166_1"), int(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "stationcount")))};
        if (c.code.size() != 2 || c.stations <= 0) continue;
        if (c.name.starts_with("The ")) c.name.erase(0, 4);
        if (c.name.empty()) c.name = c.code;
        out.push_back(std::move(c));
    }
    std::stable_sort(out.begin(), out.end(), [](const Country &a, const Country &b) { return a.stations > b.stations; });
    return out;
}

std::vector<Station> parse_radio_search(const char *json)
{
    std::vector<Station> out;
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, root.get())
    {
        const std::string codec = str(o, "codec");
        const bool hls = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "hls")) ||
                         cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "hls")) == 1;
        if (!hls && codec != "MP3" && codec != "AAC" && codec != "AAC+") continue;
        Station s{str(o, "name"), str(o, "url_resolved"), str(o, "tags"), str(o, "countrycode"), false};
        if (s.url.empty()) s.url = str(o, "url");
        if (s.url.empty() || std::any_of(out.begin(), out.end(), [&](const Station &x) { return x.url == s.url; })) continue;
        s.genre = s.genre.substr(0, s.genre.find(','));  // first tag
        if (!s.genre.empty()) s.genre[0] = char(std::toupper((unsigned char)s.genre[0]));
        size_t a = s.name.find_first_not_of(" \t\r\n"), b = s.name.find_last_not_of(" \t\r\n");
        s.name = a == std::string::npos ? s.url : s.name.substr(a, b - a + 1);
        if (s.name.size() > 64 && s.name.rfind(' ', 64) != std::string::npos) s.name.resize(s.name.rfind(' ', 64));  // SEO tag lists
        out.push_back(std::move(s));
    }
    return out;
}

std::vector<Podcast> parse_search(Directory dir, const char *json)
{
    std::vector<Podcast> out;
    const Json root = parse(json);
    const char *list = dir == Directory::ITunes ? "results" : dir == Directory::PodcastIndex ? "feeds" : "data";
    const cJSON *o;
    cJSON_ArrayForEach(o, cJSON_GetObjectItemCaseSensitive(root.get(), list))
    {
        Podcast p;
        switch (dir) {
        case Directory::ITunes: p = {str(o, "collectionName"), str(o, "artistName"), str(o, "feedUrl"), str(o, "artworkUrl100")}; break;
        case Directory::PodcastIndex: p = {str(o, "title"), str(o, "author"), str(o, "url"), str(o, "image")}; break;
        case Directory::Fyyd: p = {str(o, "title"), str(o, "author"), str(o, "xmlURL"), str(o, "imgURL")}; break;
        }
        if (!p.feed_url.empty()) out.push_back(std::move(p));
    }
    return out;
}

}  // namespace media::detail
