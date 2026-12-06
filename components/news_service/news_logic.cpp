#include "news_logic.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "app_config.h"
#include "cJSON.h"
#include "xml.h"

namespace news::detail {
namespace {

using xml::trim;

// ------------------------------------------------------------------------------------------------- dates

// Days since 1970-01-01 for a proleptic Gregorian date (H. Hinnant's algorithm), and back.
int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = unsigned(153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + unsigned(d) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return int64_t(era) * 146097 + int64_t(doe) - 719468;
}

void civil_from_days(int64_t z, int &y, int &m, int &d)
{
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = unsigned(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = int(doy - (153 * mp + 2) / 5 + 1);
    m = int(mp < 10 ? mp + 3 : mp - 9);
    y = int(int64_t(yoe) + era * 400 + (m <= 2));
}

bool digits(std::string_view s, size_t at, size_t n, int &v)
{
    if (at + n > s.size()) return false;
    v = 0;
    for (size_t i = at; i < at + n; i++) {
        if (!std::isdigit(uint8_t(s[i]))) return false;
        v = v * 10 + (s[i] - '0');
    }
    return true;
}

int64_t make_time(int y, int mo, int d, int h, int mi, int sec, int offset_s)
{
    if (y < 1970 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || sec > 60) return 0;
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - offset_s;
}

// "+0100", "-05:00", "+01" -> seconds east of UTC; false if s isn't a numeric offset.
bool numeric_offset(std::string_view s, int &offset)
{
    if (s.empty() || (s[0] != '+' && s[0] != '-')) return false;
    int h = 0, m = 0;
    if (!digits(s, 1, 2, h)) return false;
    const size_t at = s.size() > 3 && s[3] == ':' ? 4 : 3;
    if (at < s.size() && !digits(s, at, 2, m)) return false;
    offset = (h * 3600 + m * 60) * (s[0] == '-' ? -1 : 1);
    return true;
}

// 2026-11-12T14:03:00Z, 2026-11-12T14:03:00.123+01:00, 2026-11-12 14:03, 2026-11-12
int64_t rfc3339(std::string_view s)
{
    int y, mo, d, h = 0, mi = 0, sec = 0, off = 0;
    if (!digits(s, 0, 4, y) || s.size() < 10 || s[4] != '-' || !digits(s, 5, 2, mo) || s[7] != '-' || !digits(s, 8, 2, d)) return 0;
    size_t i = 10;
    if (i < s.size() && (s[i] == 'T' || s[i] == 't' || s[i] == ' ')) {
        if (!digits(s, i + 1, 2, h) || i + 3 >= s.size() || s[i + 3] != ':' || !digits(s, i + 4, 2, mi)) return 0;
        i += 6;
        if (i < s.size() && s[i] == ':') {
            if (!digits(s, i + 1, 2, sec)) return 0;
            i += 3;
        }
        if (i < s.size() && s[i] == '.')
            for (i++; i < s.size() && std::isdigit(uint8_t(s[i]));) i++;
        if (i < s.size() && s[i] == ' ') i++;
        if (i < s.size() && s[i] != 'Z' && s[i] != 'z' && !numeric_offset(s.substr(i), off)) return 0;
    }
    return make_time(y, mo, d, h, mi, sec, off);
}

// Tue, 12 Nov 2026 14:03:00 +0100 (weekday optional, seconds optional, 2-digit years, named US/EU zones)
int64_t rfc822(std::string_view s)
{
    if (const size_t comma = s.find(','); comma != std::string_view::npos && comma < 10) s = trim(s.substr(comma + 1));
    std::string_view tok[5];
    int n = 0;
    while (n < 5 && !s.empty()) {
        const size_t sp = s.find(' ');
        tok[n++] = s.substr(0, sp);
        s = sp == std::string_view::npos ? std::string_view{} : trim(s.substr(sp));
    }
    if (n < 3) return 0;
    const int d = atoi(std::string(tok[0]).c_str()), mo = xml::month_number(tok[1]);
    int y = atoi(std::string(tok[2]).c_str());
    if (tok[2].size() <= 2) y += y < 70 ? 2000 : 1900;
    int h = 0, mi = 0, sec = 0, off = 0;
    if (n >= 4) {
        const std::string_view t = tok[3];
        if (!digits(t, 0, 2, h) && !(digits(t, 0, 1, h) && t.size() > 1 && t[1] == ':')) return 0;
        const size_t c = t.find(':');
        if (c == std::string_view::npos || !digits(t, c + 1, 2, mi)) return 0;
        if (c + 3 < t.size() && t[c + 3] == ':' && !digits(t, c + 4, 2, sec)) return 0;
    }
    if (n >= 5 && !numeric_offset(tok[4], off)) {
        static const struct {
            const char *name;
            int hours;
        } zones[] = {{"EST", -5}, {"EDT", -4}, {"CST", -6}, {"CDT", -5}, {"MST", -7}, {"MDT", -6},
                     {"PST", -8}, {"PDT", -7}, {"CET", 1},  {"CEST", 2}, {"BST", 1}};
        for (const auto &z : zones)
            if (tok[4] == z.name) off = z.hours * 3600;  // GMT, UT, UTC, Z and unknown names: UTC
    }
    return make_time(y, mo, d, h, mi, sec, off);
}

// --------------------------------------------------------------------------------------------- parsing

bool tracking_param(std::string_view key)
{
    std::string k(key);
    for (char &c : k) c = char(std::tolower(uint8_t(c)));
    static const char *const names[] = {"fbclid", "gclid", "mc_cid", "mc_eid", "_ga", "igshid"};
    if (k.rfind("utm_", 0) == 0) return true;
    for (const char *n : names)
        if (k == n) return true;
    return false;
}

// Atom: the entry's rel="alternate" link (or one without rel).
std::string atom_link(std::string_view entry)
{
    std::string_view any;
    for (size_t at = xml::find_tag(entry, "link"); at != std::string_view::npos; at = xml::find_tag(entry, "link", at + 1)) {
        const std::string_view el = entry.substr(at), rel = xml::attr(el, "rel"), href = xml::attr(el, "href");
        if (href.empty()) continue;
        if (rel.empty() || rel == "alternate") return xml::unescape(href);
        if (any.empty()) any = href;
    }
    return xml::unescape(any);
}

std::string first_text(std::string_view el, std::initializer_list<const char *> tags, size_t max_bytes)
{
    for (const char *t : tags)
        if (std::string text = xml::to_text(xml::tag_text(el, t), max_bytes); !text.empty()) return text;
    return {};
}

int64_t item_time(std::string_view el)
{
    for (const char *t : {"pubDate", "dc:date", "published", "updated", "atom:updated", "a10:updated"})
        if (const int64_t v = parse_date(xml::unescape(xml::tag_text(el, t)))) return v;
    return 0;
}

// ----------------------------------------------------------------------------------------------- merge

std::vector<std::string> keys(const Item &it)
{
    std::vector<std::string> k;
    if (std::string link = normalize_link(it.link); !link.empty()) k.push_back("l" + link);
    if (!it.guid.empty()) k.push_back("g" + it.feed + '\x1f' + it.guid);
    if (!it.title.empty()) {
        std::string t = "t" + it.feed + '\x1f' + it.title;
        for (char &c : t) c = char(std::tolower(uint8_t(c)));
        k.push_back(std::move(t));
    }
    return k;
}

using Json = std::unique_ptr<cJSON, void (*)(cJSON *)>;

std::string str(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

}  // namespace

int64_t parse_date(std::string_view s)
{
    s = trim(s);
    if (s.size() >= 10 && s[4] == '-' && std::isdigit(uint8_t(s[0]))) return rfc3339(s);
    return s.empty() ? 0 : rfc822(s);
}

std::string normalize_link(std::string_view url)
{
    url = trim(url);
    const size_t sep = url.find("://");
    if (sep == std::string_view::npos) return {};
    std::string scheme(url.substr(0, sep));
    for (char &c : scheme) c = char(std::tolower(uint8_t(c)));
    if (scheme != "http" && scheme != "https") return {};
    const std::string_view rest = url.substr(sep + 3);
    const size_t host_end = rest.find_first_of("/?#");
    std::string_view host = rest.substr(0, host_end);
    if (const size_t at = host.rfind('@'); at != std::string_view::npos) host = host.substr(at + 1);
    host = host.substr(0, host.find(':'));  // ponytail: no IPv6 literals in feed links
    if (host.empty()) return {};
    std::string_view tail = host_end == std::string_view::npos ? std::string_view{} : rest.substr(host_end);
    tail = tail.substr(0, tail.find('#'));
    const size_t q = tail.find('?');
    std::string path(tail.substr(0, q));
    if (path.empty()) path = "/";
    if (path.size() > 1 && path.back() == '/') path.pop_back();
    std::vector<std::string_view> params;
    for (std::string_view query = q == std::string_view::npos ? std::string_view{} : tail.substr(q + 1); !query.empty();) {
        const size_t amp = query.find('&');
        const std::string_view p = query.substr(0, amp);
        if (!p.empty() && !tracking_param(p.substr(0, p.find('=')))) params.push_back(p);
        query = amp == std::string_view::npos ? std::string_view{} : query.substr(amp + 1);
    }
    std::sort(params.begin(), params.end());
    std::string out = "https://";
    for (char c : host) out += char(std::tolower(uint8_t(c)));
    out += path;
    for (size_t i = 0; i < params.size(); i++) (out += i ? '&' : '?') += params[i];
    return out;
}

std::string age(int64_t t, int64_t now)
{
    const int64_t d = std::max<int64_t>(0, now - t);
    if (d < 60) return "now";
    if (d < 3600) return std::to_string(d / 60) + "m";
    if (d < 86400) return std::to_string(d / 3600) + "h";
    if (d < 7 * 86400) return std::to_string(d / 86400) + "d";
    static const char *const names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int y, m, day;
    civil_from_days(t / 86400, y, m, day);
    return std::to_string(day) + " " + names[m - 1];
}

bool parse_feed(std::string_view xml, Parsed &out, size_t max_items)
{
    out = {};
    const bool rss = xml::find_tag(xml, "rss") != std::string_view::npos || xml::find_tag(xml, "rdf:RDF") != std::string_view::npos ||
                     xml::find_tag(xml, "channel") != std::string_view::npos;
    if (!rss && xml::find_tag(xml, "feed") == std::string_view::npos) return false;
    const char *tag = rss ? "item" : "entry";
    const std::string close = rss ? "</item>" : "</entry>";
    const size_t first = xml::find_tag(xml, tag);
    out.title = xml::to_text(xml::tag_text(xml.substr(0, first), "title"), 80);
    for (size_t at = first; at != std::string_view::npos;) {
        const size_t end = xml.find(close, at);
        if (end == std::string_view::npos) break;  // cut-off download: keep what came before
        const std::string_view el = xml.substr(at, end - at);
        at = xml::find_tag(xml, tag, end);
        Item it;
        it.title = xml::to_text(xml::tag_text(el, "title"), app::NEWS_TITLE_MAX_BYTES);
        it.summary = first_text(el, {"description", "summary", "content", "media:description"}, app::NEWS_SUMMARY_MAX_BYTES);
        if (rss) {
            it.guid = xml::unescape(xml::tag_text(el, "guid"));
            it.link = std::string(trim(xml::unescape(xml::tag_text(el, "link"))));
            if (it.link.empty()) it.link = xml::unescape(xml::attr(el, "rdf:about"));
            if (it.link.empty() && it.guid.rfind("http", 0) == 0) it.link = it.guid;
        } else {
            it.guid = xml::unescape(xml::tag_text(el, "id"));
            it.link = atom_link(el);
        }
        it.time = item_time(el);
        if (it.title.empty()) it.title = xml::to_text(it.summary, app::NEWS_TITLE_MAX_BYTES);
        if (it.summary == it.title) it.summary.clear();
        if (!it.title.empty()) out.items.push_back(std::move(it));
    }
    std::stable_sort(out.items.begin(), out.items.end(), [](const Item &a, const Item &b) { return a.time > b.time; });
    if (out.items.size() > max_items) out.items.resize(max_items);
    return true;
}

std::vector<Item> merge(const std::vector<Item> &previous, std::vector<Item> fetched, const std::set<std::string> &known,
                        int64_t now, size_t max_items)
{
    std::unordered_map<std::string, const Item *> before;
    for (const Item &p : previous)
        for (std::string &k : keys(p)) before.emplace(std::move(k), &p);

    std::unordered_set<std::string> taken;
    std::vector<Item> out;
    const auto add = [&](Item it) {
        std::vector<std::string> ks = keys(it);
        for (const std::string &k : ks)
            if (taken.count(k)) return;
        for (std::string &k : ks) taken.insert(std::move(k));
        out.push_back(std::move(it));
    };
    for (Item &it : fetched) {
        const Item *old = nullptr;
        for (const std::string &k : keys(it))
            if (const auto f = before.find(k); f != before.end()) {
                old = f->second;
                break;
            }
        const bool undated = it.time == 0;
        it.fresh = old ? old->fresh : known.count(it.feed) > 0;
        if (undated) it.time = old ? old->time : now;
        it.time = std::min(it.time, now);
        add(std::move(it));
    }
    for (const Item &p : previous) add(p);  // older items still worth showing, and feeds that failed this time
    for (Item &it : out)
        if (now - it.time > app::NEWS_NEW_MAX_AGE_S) it.fresh = false;  // else a headline nobody opens stays NEW for ever
    std::stable_sort(out.begin(), out.end(), [](const Item &a, const Item &b) { return a.time > b.time; });
    if (out.size() > max_items) out.resize(max_items);
    return out;
}

std::string to_json(const std::vector<Item> &items, const std::set<std::string> &known)
{
    Json root(cJSON_CreateObject(), cJSON_Delete);
    cJSON *k = cJSON_AddArrayToObject(root.get(), "known");
    for (const std::string &u : known) cJSON_AddItemToArray(k, cJSON_CreateString(u.c_str()));
    cJSON *arr = cJSON_AddArrayToObject(root.get(), "items");
    for (const Item &it : items) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", it.title.c_str());
        cJSON_AddStringToObject(o, "link", it.link.c_str());
        cJSON_AddStringToObject(o, "summary", it.summary.c_str());
        cJSON_AddStringToObject(o, "guid", it.guid.c_str());
        cJSON_AddStringToObject(o, "feed", it.feed.c_str());
        cJSON_AddStringToObject(o, "source", it.source.c_str());
        cJSON_AddNumberToObject(o, "time", double(it.time));
        cJSON_AddBoolToObject(o, "fresh", it.fresh);
        cJSON_AddItemToArray(arr, o);
    }
    char *text = cJSON_PrintUnformatted(root.get());
    std::string out = text ? text : "{}";
    cJSON_free(text);
    return out;
}

void from_json(const char *json, std::vector<Item> &items, std::set<std::string> &known)
{
    items.clear();
    known.clear();
    const Json root(json ? cJSON_Parse(json) : nullptr, cJSON_Delete);
    const cJSON *o;
    cJSON_ArrayForEach(o, cJSON_GetObjectItemCaseSensitive(root.get(), "known"))
    {
        if (cJSON_IsString(o)) known.insert(o->valuestring);
    }
    cJSON_ArrayForEach(o, cJSON_GetObjectItemCaseSensitive(root.get(), "items"))
    {
        Item it{str(o, "title"), str(o, "link"), str(o, "summary"), str(o, "guid"), str(o, "feed"), str(o, "source"), 0, false};
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(o, "time");
        it.time = cJSON_IsNumber(t) ? int64_t(t->valuedouble) : 0;
        it.fresh = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "fresh")) != 0;
        if (!it.title.empty()) items.push_back(std::move(it));
    }
}

}  // namespace news::detail
