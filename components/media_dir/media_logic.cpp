#include "media_logic.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "app_config.h"
#include "cJSON.h"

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

std::string_view trim(std::string_view s)
{
    while (!s.empty() && std::isspace(uint8_t(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(uint8_t(s.back()))) s.remove_suffix(1);
    return s;
}

bool iequals_prefix(std::string_view s, std::string_view prefix)
{
    if (s.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); i++)
        if (std::tolower(uint8_t(s[i])) != std::tolower(uint8_t(prefix[i]))) return false;
    return true;
}

void append_utf8(std::string &out, unsigned long cp)
{
    if (cp < 0x80) out += char(cp);
    else if (cp < 0x800) out += char(0xC0 | cp >> 6), out += char(0x80 | (cp & 0x3F));
    else if (cp < 0x10000) out += char(0xE0 | cp >> 12), out += char(0x80 | (cp >> 6 & 0x3F)), out += char(0x80 | (cp & 0x3F));
    else out += char(0xF0 | cp >> 18), out += char(0x80 | (cp >> 12 & 0x3F)), out += char(0x80 | (cp >> 6 & 0x3F)), out += char(0x80 | (cp & 0x3F));
}

// Text of the first <tag ...>...</tag> in s ("" if absent). Only matches the exact tag name.
std::string_view tag_text(std::string_view s, std::string_view tag)
{
    for (size_t at = 0; (at = s.find('<', at)) != std::string_view::npos; at++) {
        if (s.substr(at + 1, tag.size()) != tag) continue;
        const char after = at + 1 + tag.size() < s.size() ? s[at + 1 + tag.size()] : 0;
        if (after != '>' && after != ' ' && after != '/' && after != '\t' && after != '\n' && after != '\r') continue;
        const size_t open_end = s.find('>', at);
        if (open_end == std::string_view::npos) return {};
        if (s[open_end - 1] == '/') return {};  // <tag/>
        const std::string close = "</" + std::string(tag) + ">";
        const size_t end = s.find(close, open_end);
        if (end == std::string_view::npos) return {};
        return s.substr(open_end + 1, end - open_end - 1);
    }
    return {};
}

// Value of attribute `name` in the first <tag ...> element of s.
std::string_view tag_attr(std::string_view s, std::string_view tag, std::string_view name)
{
    const size_t at = s.find("<" + std::string(tag));
    if (at == std::string_view::npos) return {};
    const std::string_view el = s.substr(at, s.find('>', at) - at);
    for (size_t p = 0; (p = el.find(name, p)) != std::string_view::npos; p += name.size()) {
        if (p == 0 || !std::isspace(uint8_t(el[p - 1]))) continue;
        size_t q = p + name.size();
        while (q < el.size() && std::isspace(uint8_t(el[q]))) q++;
        if (q >= el.size() || el[q] != '=') continue;
        q++;
        while (q < el.size() && std::isspace(uint8_t(el[q]))) q++;
        if (q >= el.size() || (el[q] != '"' && el[q] != '\'')) continue;
        const size_t end = el.find(el[q], q + 1);
        if (end == std::string_view::npos) return {};
        return el.substr(q + 1, end - q - 1);
    }
    return {};
}

int month_number(std::string_view m)
{
    static const char *const names[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    for (int i = 0; i < 12; i++)
        if (iequals_prefix(m, names[i])) return i + 1;
    return 0;
}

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
                  cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "favorite")) != 0};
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

std::string xml_unescape(std::string_view s)
{
    s = trim(s);
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 9, "<![CDATA[") == 0) {
            const size_t end = s.find("]]>", i + 9);
            const size_t stop = end == std::string_view::npos ? s.size() : end;
            out.append(s.substr(i + 9, stop - i - 9));
            i = end == std::string_view::npos ? s.size() : end + 3;
        } else if (s[i] == '&') {
            const size_t semi = s.find(';', i);
            const std::string_view ent = semi == std::string_view::npos || semi - i > 10 ? std::string_view{} : s.substr(i + 1, semi - i - 1);
            if (ent == "amp") out += '&';
            else if (ent == "lt") out += '<';
            else if (ent == "gt") out += '>';
            else if (ent == "quot") out += '"';
            else if (ent == "apos") out += '\'';
            else if (ent.size() > 1 && ent[0] == '#') {
                const bool hex = ent[1] == 'x' || ent[1] == 'X';
                append_utf8(out, strtoul(std::string(ent.substr(hex ? 2 : 1)).c_str(), nullptr, hex ? 16 : 10));
            } else {
                out += '&';
                i++;
                continue;
            }
            i = semi + 1;
        } else {
            out += s[i++];
        }
    }
    return out;
}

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
    out.title = xml_unescape(tag_text(head, "title"));
    out.author = xml_unescape(tag_text(head, "itunes:author"));
    std::vector<std::pair<int, Episode>> items;  // date key, episode
    for (size_t at = first_item; at != std::string_view::npos; at = xml.find("<item", at + 1)) {
        if (at + 5 < xml.size() && xml[at + 5] != '>' && xml[at + 5] != ' ') continue;  // <items>, <itemref>
        const size_t end = xml.find("</item>", at);
        if (end == std::string_view::npos) break;
        const std::string_view item = xml.substr(at, end - at);
        Episode e;
        e.url = xml_unescape(tag_attr(item, "enclosure", "url"));
        if (e.url.empty()) continue;  // no audio
        e.title = xml_unescape(tag_text(item, "title"));
        const std::string date = xml_unescape(tag_text(item, "pubDate"));
        e.date = short_date(date);
        e.guid = xml_unescape(tag_text(item, "guid"));
        e.duration_s = parse_duration(xml_unescape(tag_text(item, "itunes:duration")));
        items.emplace_back(date_key(date), std::move(e));
    }
    // Most feeds list newest first; some go oldest first. Order by date so the newest episodes are kept.
    std::stable_sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (size_t i = 0; i < items.size() && i < max_episodes; i++) out.episodes.push_back(std::move(items[i].second));
    return true;
}

// ---------------------------------------------------------------------------------------------- search

std::string search_url(Directory dir, const std::string &query)
{
    std::string q;
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned char c : query) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') q += char(c);
        else q += '%', q += hex[c >> 4], q += hex[c & 15];
    }
    switch (dir) {
    case Directory::PodcastIndex: return std::string(app::PODCAST_INDEX_URL) + "/search/byterm?max=25&q=" + q;
    case Directory::Fyyd: return std::string(app::FYYD_URL) + "/search/podcast?count=25&title=" + q;
    default: return std::string(app::ITUNES_SEARCH_URL) + "?media=podcast&entity=podcast&limit=25&term=" + q;
    }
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
