#include "media_logic.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <strings.h>

#include "app_config.h"
#include "cJSON.h"
#include "lyrics.h"
#include "xml.h"

namespace media::detail {

bool is_music_file(std::string_view name)
{
    const size_t dot = name.rfind('.');
    if (dot == std::string_view::npos) return false;
    std::string ext(name.substr(dot + 1));
    for (char &c : ext) c = char(tolower(static_cast<unsigned char>(c)));
    for (const char *e : {"mp3", "aac", "m4a", "ogg", "opus", "flac"})
        if (ext == e) return true;
    return false;
}

bool is_stream_url(std::string_view u)
{
    for (const std::string_view prefix : {std::string_view("http://"), std::string_view("https://")})
        if (u.size() > prefix.size() && strncasecmp(u.data(), prefix.data(), prefix.size()) == 0) return true;
    return false;
}

std::string clean_logo(std::string url)
{
    const auto it = std::find_if(url.begin(), url.end(), [](unsigned char c) { return c <= ' ' || c == 0x7F || c == '"'; });
    return is_stream_url(url) && url.size() <= app::LOGO_URL_MAX && it == url.end() ? url : "";
}

std::string webp_original_url(std::string_view url)
{
    if (url.find("://upload.wikimedia.org/") != std::string_view::npos && url.find("/thumb/") != std::string_view::npos) {
        const size_t slash = url.rfind('/'), px = url.find("px-", slash);  // ".../1024px-Logo.svg.png"
        if (px == std::string_view::npos || px == slash + 1 || url.substr(slash + 1, px - slash - 1).find_first_not_of("0123456789") != std::string_view::npos) return "";
        return std::string(url.substr(0, slash + 1)) + "250" + std::string(url.substr(px));
    }
    const size_t at = url.find("/files/webp_");
    if (at == std::string_view::npos) return "";
    size_t i = at + 12;  // past "/files/webp_": digits "_" digits "/"
    const auto digits = [&] { const size_t from = i; while (i < url.size() && std::isdigit((unsigned char)url[i])) i++; return i > from; };
    if (!digits() || i >= url.size() || url[i++] != '_' || !digits() || i >= url.size() || url[i] != '/') return "";
    return std::string(url.substr(0, at)) + "/files/image_" + std::string(url.substr(at + 12));
}

std::string logo_source(std::string_view url)
{
    const std::string_view pre = app::LOGO_PROXY_URL;
    if (url.substr(0, pre.size()) != pre) return std::string(url);
    const auto hex = [](char c) { return c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0'; };
    std::string out;
    for (size_t i = pre.size(); i < url.size() && url[i] != '&'; i++)
        if (url[i] == '%' && i + 2 < url.size() && std::isxdigit((unsigned char)url[i + 1]) && std::isxdigit((unsigned char)url[i + 2]))
            out += char(hex(url[i + 1]) << 4 | hex(url[i + 2])), i += 2;
        else out += url[i];
    return out;
}

std::string favicon_url(std::string_view url)
{
    const std::string source = logo_source(url);  // a proxy link: the original site's icon, not the proxy's
    const std::string_view logo_url = source;
    size_t at = logo_url.find("://");
    if (at == std::string_view::npos) return "";
    at += 3;
    const size_t end = logo_url.find_first_of("/?#:", at);
    const std::string_view host = logo_url.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
    if (host.find('.') == std::string_view::npos) return "";
    for (const std::string_view shared : {"wikimedia.org", "ibb.co", "imgur.com", "postimg.cc", "gstatic.com", "wixstatic.com", "ui-avatars.com",
                                          "tunein.com", "mytuner.mobi", "onlineradiobox.com"})
        if (host == shared || (host.ends_with(shared) && host[host.size() - shared.size() - 1] == '.')) return "";  // hosts anyone's pictures: its icon isn't the station's
    return std::string(app::FAVICON_URL) + std::string(host) + "&sz=128";
}

std::string compose_accents(std::string_view text)
{
    struct Mark {
        uint8_t second;      // the mark's UTF-8 second byte (first is 0xCC): U+03xx = CC 80 + xx
        const char *bases;   // letters it composes with
        const uint8_t *out;  // their Latin-1 code points, in the same order
    };
    static constexpr uint8_t GRAVE[] = {0xC0, 0xC8, 0xCC, 0xD2, 0xD9, 0xE0, 0xE8, 0xEC, 0xF2, 0xF9},
                             ACUTE[] = {0xC1, 0xC9, 0xCD, 0xD3, 0xDA, 0xDD, 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0xFD},
                             CIRC[] = {0xC2, 0xCA, 0xCE, 0xD4, 0xDB, 0xE2, 0xEA, 0xEE, 0xF4, 0xFB},
                             TILDE[] = {0xC3, 0xD1, 0xD5, 0xE3, 0xF1, 0xF5},
                             DIAER[] = {0xC4, 0xCB, 0xCF, 0xD6, 0xDC, 0xE4, 0xEB, 0xEF, 0xF6, 0xFC, 0xFF},
                             RING[] = {0xC5, 0xE5}, CEDIL[] = {0xC7, 0xE7};
    static constexpr Mark MARKS[] = {{0x80, "AEIOUaeiou", GRAVE}, {0x81, "AEIOUYaeiouy", ACUTE}, {0x82, "AEIOUaeiou", CIRC},
                                     {0x83, "ANOano", TILDE},     {0x88, "AEIOUaeiouy", DIAER}, {0x8A, "Aa", RING},
                                     {0xA7, "Cc", CEDIL}};
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++) {
        int c = -1;  // the composed Latin-1 letter, if text[i] and the mark after it make one
        if (i + 2 < text.size() && uint8_t(text[i + 1]) == 0xCC && text[i])
            for (const Mark &m : MARKS)
                if (const char *at = uint8_t(text[i + 2]) == m.second ? strchr(m.bases, text[i]) : nullptr) {
                    c = m.out[at - m.bases];
                    break;
                }
        if (c < 0) {
            out += text[i];
            continue;
        }
        out += char(0xC3), out += char(0x80 | (c & 0x3F));  // Latin-1 0xC0-0xFF in UTF-8
        i += 2;
    }
    return out;
}

int track_after_end(settings::PlayMode mode, int track, int count)
{
    if (count <= 0) return -1;
    if (mode == settings::PlayMode::Track) return track;
    if (track + 1 < count) return track + 1;
    return mode == settings::PlayMode::Folder ? 0 : -1;
}

int shuffle_pick(std::vector<bool> &played, int current, uint32_t rnd, bool wrap)
{
    const int count = int(played.size());
    if (count == 0) return -1;
    const bool valid = current >= 0 && current < count;
    if (valid) played[current] = true;
    int left = int(std::count(played.begin(), played.end(), false));
    if (left == 0) {  // everything played: a new round, but not the track that just ended
        if (!wrap) return -1;
        std::fill(played.begin(), played.end(), false);
        if (valid) played[current] = true;
        left = count - (valid ? 1 : 0);
        if (left == 0) return current;  // the only track
    }
    int k = int(rnd % uint32_t(left));
    for (int i = 0; i < count; i++)
        if (!played[i] && k-- == 0) return played[i] = true, i;
    return -1;  // unreachable
}

std::string track_title(std::string_view name)
{
    if (const size_t tab = name.find('\t'); tab != std::string_view::npos && is_stream_url(name)) return std::string(name.substr(tab + 1));
    name = name.substr(name.rfind('/') == std::string_view::npos ? 0 : name.rfind('/') + 1);  // a queue entry is a path
    const size_t dot = name.rfind('.');
    return compose_accents(dot == 0 || dot == std::string_view::npos ? name : name.substr(0, dot));
}

std::string queue_path(std::string_view root, std::string_view folder, std::string_view name)
{
    if (name.empty() || name.find('/') != std::string_view::npos) return "";
    if (folder == root) return std::string(name);
    if (folder.size() <= root.size() + 1 || folder.substr(0, root.size()) != root || folder[root.size()] != '/') return "";
    return std::string(folder.substr(root.size() + 1)) + "/" + std::string(name);
}

std::string queue_to_text(const std::vector<std::string> &paths)
{
    std::string out;
    for (const std::string &p : paths) out += p + "\n";
    return out;
}

std::vector<std::string> queue_from_text(std::string_view text)
{
    std::vector<std::string> out;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos) end = text.size();
        std::string line(text.substr(at, end - at));
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        // card-relative music files only: nothing absolute, nothing that climbs out of the card
        if (line.empty() || line[0] == '/' || line.find("..") != std::string::npos || !is_music_file(line)) continue;
        out.push_back(std::move(line));
    }
    return out;
}

namespace {

// Natural order without case: digit runs compare by value (leading zeros ignored), the rest byte by byte lowered.
bool natural_less(std::string_view a, std::string_view b)
{
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (isdigit(static_cast<unsigned char>(a[i])) && isdigit(static_cast<unsigned char>(b[j]))) {
            while (i < a.size() && a[i] == '0') i++;
            while (j < b.size() && b[j] == '0') j++;
            size_t ei = i, ej = j;
            while (ei < a.size() && isdigit(static_cast<unsigned char>(a[ei]))) ei++;
            while (ej < b.size() && isdigit(static_cast<unsigned char>(b[ej]))) ej++;
            if (ei - i != ej - j) return ei - i < ej - j;  // more digits: a bigger number
            if (const int c = a.substr(i, ei - i).compare(b.substr(j, ej - j))) return c < 0;
            i = ei, j = ej;
            continue;
        }
        const int ca = tolower(static_cast<unsigned char>(a[i])), cb = tolower(static_cast<unsigned char>(b[j]));
        if (ca != cb) return ca < cb;
        i++, j++;
    }
    return a.size() - i < b.size() - j;
}

}  // namespace

std::string music_upload_path(std::string_view root, std::string_view folder, std::string_view name)
{
    const auto bad = [](std::string_view part) {
        return part.empty() || part == "." || part == ".." || part.find_first_of("/\\:") != std::string_view::npos ||
               part.find('\0') != std::string_view::npos;
    };
    if (bad(name) || !is_music_file(name)) return {};
    std::string path(root);
    for (size_t at = 0; at < folder.size();) {
        const size_t slash = std::min(folder.find('/', at), folder.size());
        const std::string_view part = folder.substr(at, slash - at);
        if (bad(part) || (at == 0 && part == "winesp")) return {};  // the app's data folder (app::SETTINGS_DIR)
        path += '/';
        path += part;
        at = slash + 1;
    }
    return path + "/" + std::string(name);
}

void sort_folder(std::vector<DirEntry> &entries)
{
    std::stable_sort(entries.begin(), entries.end(), [](const DirEntry &a, const DirEntry &b) {
        if (a.folder != b.folder) return a.folder;
        return natural_less(a.name, b.name);
    });
}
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
        if (!s.logo.empty()) cJSON_AddStringToObject(o, "logo", s.logo.c_str());
        if (s.lyrics_ms) cJSON_AddNumberToObject(o, "lyrics_ms", s.lyrics_ms);
        if (s.cue_ms) cJSON_AddNumberToObject(o, "cue_ms", s.cue_ms);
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
                  cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "temp")) != 0, clean_logo(str(o, "logo"))};
        if (s.url.empty()) continue;
        if (s.name.empty()) s.name = s.url;
        if (const cJSON *ms = cJSON_GetObjectItemCaseSensitive(o, "lyrics_ms"); cJSON_IsNumber(ms))
            s.lyrics_ms = std::clamp(ms->valueint, -app::LYRICS_STATION_MAX_MS, app::LYRICS_STATION_MAX_MS);
        if (const cJSON *ms = cJSON_GetObjectItemCaseSensitive(o, "cue_ms"); cJSON_IsNumber(ms))
            s.cue_ms = std::clamp(ms->valueint, 0, app::LYRICS_CUE_LAG_MAX_MS);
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
        if (p.since) cJSON_AddNumberToObject(o, "since", p.since);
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
        if (const cJSON *since = cJSON_GetObjectItemCaseSensitive(o, "since"); cJSON_IsNumber(since)) p.since = int(since->valuedouble);
        if (!p.feed_url.empty()) out.push_back(std::move(p));
    }
    return out;
}

uint32_t url_hash(std::string_view url)
{
    uint32_t h = 2166136261u;
    for (unsigned char c : url) h = (h ^ c) * 16777619u;
    return h;
}

std::string resume_to_json(const ResumeDb &db)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *pos = cJSON_AddObjectToObject(root, "positions");
    for (const auto &[url, ms] : db.positions) cJSON_AddNumberToObject(pos, url.c_str(), ms);
    cJSON *done = cJSON_AddArrayToObject(root, "finished");
    for (const uint32_t h : db.finished) cJSON_AddItemToArray(done, cJSON_CreateNumber(h));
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
    cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(root.get(), "finished"))
    {
        if (cJSON_IsNumber(v)) db.finished.push_back(uint32_t(v->valuedouble));
    }
    cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(root.get(), "history"))
    {
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(v, "at");
        HistoryItem h{str(v, "title"), str(v, "url"), str(v, "podcast"), cJSON_IsNumber(at) ? int64_t(at->valuedouble) : 0};
        if (!h.url.empty()) db.history.push_back(std::move(h));
    }
    return db;
}

// -------------------------------------------------------------------------------------------------- playlists

bool clean_playlist_item(PlaylistItem &it)
{
    it.url = std::string(trim(it.url));
    it.name = std::string(trim(it.name));
    constexpr const char *CONTROL = "\t\r\n";
    for (char &c : it.name)
        if (strchr(CONTROL, c)) c = ' ';
    if (is_stream_url(it.url)) {
        if (it.url.find_first_of(CONTROL) != std::string::npos) return false;
        if (it.name.empty()) it.name = it.url;
        return true;
    }
    it.name.clear();  // a card file is shown by its file name
    return !it.url.empty() && it.url[0] != '/' && it.url.find("..") == std::string::npos &&
           it.url.find_first_of("\t\r\n\\:") == std::string::npos && is_music_file(it.url);  // no drive letters
}

std::string playlist_entry(const PlaylistItem &it)
{
    return is_stream_url(it.url) ? it.url + "\t" + (it.name.empty() ? it.url : it.name) : it.url;
}

std::string_view entry_stream_url(std::string_view entry)
{
    return is_stream_url(entry) ? entry.substr(0, entry.find('\t')) : std::string_view{};
}

std::string playlists_to_json(const std::vector<Playlist> &lists)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "playlists");
    for (const Playlist &p : lists) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", p.name.c_str());
        cJSON *items = cJSON_AddArrayToObject(o, "items");
        for (const PlaylistItem &it : p.items) {
            cJSON *i = cJSON_CreateObject();
            cJSON_AddStringToObject(i, "url", it.url.c_str());
            if (!it.name.empty()) cJSON_AddStringToObject(i, "name", it.name.c_str());
            cJSON_AddItemToArray(items, i);
        }
        cJSON_AddItemToArray(arr, o);
    }
    return print(root);
}

std::vector<Playlist> playlists_from_json(const char *json, bool *valid)
{
    std::vector<Playlist> out;
    const Json root = parse(json);
    const cJSON *lists = array_in(root.get(), "playlists"), *o;
    if (valid) *valid = lists != nullptr;
    cJSON_ArrayForEach(o, lists)
    {
        if (out.size() >= size_t(app::PLAYLISTS_MAX)) break;
        Playlist p;
        p.name = std::string(trim(str(o, "name")));
        if (p.name.empty()) p.name = "Playlist " + std::to_string(out.size() + 1);
        const cJSON *i;
        cJSON_ArrayForEach(i, array_in(o, "items"))
        {
            if (p.items.size() >= size_t(app::PLAYLIST_ITEMS_MAX)) break;
            PlaylistItem it{str(i, "url"), str(i, "name")};
            if (clean_playlist_item(it)) p.items.push_back(std::move(it));
        }
        out.push_back(std::move(p));
    }
    return out;
}

std::string playlist_to_m3u(const Playlist &list)
{
    std::string out = "#EXTM3U\n#PLAYLIST:" + list.name + "\n";
    for (const PlaylistItem &it : list.items)
        out += "#EXTINF:-1," + (is_stream_url(it.url) ? it.name : track_title(it.url)) + "\n" + it.url + "\n";
    return out;
}

Playlist playlist_from_m3u(std::string_view name, std::string_view text)
{
    Playlist out;
    out.name = std::string(trim(name));
    std::string title;
    while (!text.empty()) {
        const size_t eol = text.find_first_of("\r\n");
        const std::string_view line = trim(text.substr(0, eol));
        text = eol == std::string_view::npos ? std::string_view{} : text.substr(eol + 1);
        if (iequals_prefix(line, "#EXTINF:")) {
            const size_t comma = line.rfind(',');
            title = comma == std::string_view::npos ? "" : std::string(trim(line.substr(comma + 1)));
        } else if (iequals_prefix(line, "#PLAYLIST:")) {
            if (out.name.empty()) out.name = std::string(trim(line.substr(10)));
        } else if (!line.empty() && line[0] != '#') {
            PlaylistItem it{std::string(line), title};
            if (!is_stream_url(it.url)) std::replace(it.url.begin(), it.url.end(), '\\', '/');  // made on Windows
            if (clean_playlist_item(it) && out.items.size() < size_t(app::PLAYLIST_ITEMS_MAX)) out.items.push_back(std::move(it));
            title.clear();
        }
    }
    return out;
}

// -------------------------------------------------------------------------------------------------- M3U

std::string to_m3u(const std::vector<Station> &list)
{
    std::string out = "#EXTM3U\n";
    for (const Station &s : list) {
        out += "#EXTINF:-1";
        if (!s.genre.empty()) out += " group-title=\"" + s.genre + "\"";
        if (!s.logo.empty() && s.logo.find('"') == std::string::npos) out += " tvg-logo=\"" + s.logo + "\"";
        out += "," + s.name + "\n" + s.url + "\n";
    }
    return out;
}

std::vector<Station> from_m3u(std::string_view text)
{
    std::vector<Station> out;
    std::string name, genre, logo;
    while (!text.empty()) {
        const size_t eol = text.find_first_of("\r\n");
        const std::string_view line = trim(text.substr(0, eol));
        text = eol == std::string_view::npos ? std::string_view{} : text.substr(eol + 1);
        if (iequals_prefix(line, "#EXTINF:")) {
            const size_t comma = line.rfind(',');  // attribute values may contain commas, the title follows the last
            name = comma == std::string_view::npos ? "" : std::string(trim(line.substr(comma + 1)));
            const std::string attrs = std::string("<x ") + std::string(line.substr(0, comma)) + ">";
            genre = std::string(tag_attr(attrs, "x", "group-title"));
            logo = clean_logo(std::string(tag_attr(attrs, "x", "tvg-logo")));
        } else if (!line.empty() && line[0] != '#') {
            if (line.find("://") != std::string_view::npos) out.push_back({name.empty() ? std::string(line) : name, std::string(line), genre, "", false, false, logo});
            name.clear();
            genre.clear();
            logo.clear();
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

int64_t unix_time(std::string_view rfc822)
{
    int day, month, year;
    if (!split_date(rfc822, day, month, year)) return 0;
    const auto digits = [&](size_t at, size_t n) {  // n digits at `at`, -1 when there are not that many
        if (at + n > rfc822.size()) return -1;
        int v = 0;
        for (size_t i = at; i < at + n; i++) {
            if (rfc822[i] < '0' || rfc822[i] > '9') return -1;
            v = v * 10 + (rfc822[i] - '0');
        }
        return v;
    };
    const int y = year - (month <= 2);  // days from the civil calendar (Howard Hinnant's algorithm)
    const int era = y / 400, yoe = y - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t t = (int64_t(era) * 146097 + doe - 719468) * 86400;
    const size_t colon = rfc822.find(':');  // "hh:mm[:ss]" and a "+0100" zone when there; "GMT" and the rest count as UTC
    if (colon != std::string_view::npos && colon >= 2 && digits(colon - 2, 2) >= 0 && digits(colon + 1, 2) >= 0) {
        t += digits(colon - 2, 2) * 3600 + digits(colon + 1, 2) * 60;
        if (colon + 3 < rfc822.size() && rfc822[colon + 3] == ':' && digits(colon + 4, 2) >= 0) t += digits(colon + 4, 2);
        if (const size_t z = rfc822.find_first_of("+-", colon); z != std::string_view::npos && digits(z + 1, 4) >= 0) {
            const int off = digits(z + 1, 4);
            t -= (rfc822[z] == '-' ? -1 : 1) * (off / 100 * 3600 + off % 100 * 60);
        }
    }
    return t;
}

// items_ stays the newest max_ episodes, newest first (ties keep feed order). An item older than all of them is dropped
// before any string is built: the small strings land in internal RAM, and a 1300-episode feed once filled it.
void RssReader::add_item(std::string_view item)
{
    if (max_ == 0) return;
    std::string url = xml::unescape(tag_attr(item, "enclosure", "url"));
    if (url.empty()) return;  // no audio
    const std::string date = xml::unescape(tag_text(item, "pubDate"));
    const int key = date_key(date);
    if (items_.size() >= max_ && key <= items_.back().first) return;
    Episode e;
    e.url = std::move(url);
    e.title = xml::unescape(tag_text(item, "title"));
    e.date = short_date(date);
    e.published = unix_time(date);
    e.guid = xml::unescape(tag_text(item, "guid"));
    e.duration_s = parse_duration(xml::unescape(tag_text(item, "itunes:duration")));
    const auto at = std::partition_point(items_.begin(), items_.end(), [&](const auto &it) { return it.first >= key; });
    items_.emplace(at, key, std::move(e));
    if (items_.size() > max_) items_.pop_back();
}

void RssReader::push(std::string_view chunk)
{
    buf_.append(chunk);
    size_t at = 0;  // consumed so far
    for (;;) {
        std::string_view rest = std::string_view(buf_).substr(at);
        if (!head_done_) {
            if (!channel_) {
                const size_t c = rest.find("<channel");
                if (c == std::string_view::npos) {  // keep a possible half "<channel"
                    at = buf_.size() - std::min<size_t>(buf_.size(), 8);
                    break;
                }
                channel_ = true;
                at += c;
                rest = std::string_view(buf_).substr(at);
            }
            const size_t first = rest.find("<item");
            if (first == std::string_view::npos && rest.size() < 64 * 1024) break;  // the channel head is still arriving
            const std::string_view head = rest.substr(0, first);
            feed_.title = xml::unescape(tag_text(head, "title"));
            feed_.author = xml::unescape(tag_text(head, "itunes:author"));
            head_done_ = true;
            if (first == std::string_view::npos) {  // no items in 64 KB: give up on them
                at = buf_.size();
                break;
            }
            at += first;
            continue;
        }
        const size_t item = rest.find("<item");
        if (item == std::string_view::npos) {  // keep a possible half "<item"
            at = buf_.size() - std::min<size_t>(buf_.size(), 5);
            break;
        }
        at += item;
        rest = std::string_view(buf_).substr(at);
        if (rest.size() > 5 && rest[5] != '>' && rest[5] != ' ') {  // <items>, <itemref>
            at += 1;
            continue;
        }
        const size_t end = rest.find("</item>");
        if (end == std::string_view::npos) {
            if (rest.size() > 256 * 1024) at += 5;  // an item this big is not one: skip it
            break;
        }
        add_item(rest.substr(0, end));
        at += end + 7;  // past </item>
    }
    buf_.erase(0, at);
}

bool RssReader::finish(Feed &out)
{
    out = {};
    if (!channel_) return false;
    if (!head_done_) {  // a channel with no items at all
        feed_.title = xml::unescape(tag_text(buf_, "title"));
        feed_.author = xml::unescape(tag_text(buf_, "itunes:author"));
    }
    out = std::move(feed_);
    for (auto &[key, episode] : items_) out.episodes.push_back(std::move(episode));
    return true;
}

bool parse_rss(std::string_view xml, Feed &out, size_t max_episodes)
{
    RssReader reader(max_episodes);
    reader.push(xml);
    return reader.finish(out);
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

std::string proxy_logo_url(std::string_view url)
{
    if (url.find("://") == std::string_view::npos || logo_source(url) != url) return "";  // already through the proxy
    return std::string(app::LOGO_PROXY_URL) + encode(std::string(url)) + "&w=192&h=192&output=png&af&l=9";
}

std::string search_url(Directory dir, const std::string &query)
{
    const std::string q = encode(query);
    switch (dir) {
    case Directory::PodcastIndex: return std::string(app::PODCAST_INDEX_URL) + "/search/byterm?max=25&q=" + q;
    case Directory::Fyyd: return std::string(app::FYYD_URL) + "/search/podcast?count=25&title=" + q;
    default: return std::string(app::ITUNES_SEARCH_URL) + "?media=podcast&entity=podcast&limit=25&term=" + q;
    }
}

std::string cover_search_url(const std::string &term, bool podcast)
{
    // A show's own name can rank below five look-alikes ("Historia en Podcast"), so podcasts ask for 25 (about 40 KB;
    // parse_cover only takes a result whose name matches).
    return std::string(app::ITUNES_SEARCH_URL) + (podcast ? "?media=podcast&entity=podcast&limit=25" : "?media=music&entity=song&limit=5") +
           "&term=" + encode(term);
}

namespace {
std::string lower(std::string_view s)
{
    std::string out(s);
    for (char &c : out) c = char(std::tolower((unsigned char)c));
    return out;
}
}  // namespace

// One result at a time: cJSON allocates a node per field from internal RAM, and a whole 25-result answer (40 KB) took the board
// down to 16 free bytes. Each object is cut out of the text (braces counted outside strings) and parsed alone, a few KB at most.
// `key` names the array ("results"), or null for an answer that is the array. fn(object) returns true to stop.
namespace {
template <typename F> void each_result(std::string_view body, const char *key, F fn)
{
    size_t i = 0;
    if (key && (i = body.find(std::string("\"") + key + "\"")) == std::string_view::npos) return;
    if ((i = body.find('[', i)) == std::string_view::npos) return;
    while ((i = body.find('{', i)) != std::string_view::npos) {
        size_t j = i;
        int depth = 0;
        bool in_string = false;
        for (; j < body.size(); j++) {
            const char c = body[j];
            if (in_string) {
                if (c == '\\') j++;
                else if (c == '"') in_string = false;
            } else if (c == '"') in_string = true;
            else if (c == '{') depth++;
            else if (c == '}' && --depth == 0) break;
        }
        if (j >= body.size()) break;  // cut off mid-object
        const Json o = parse(std::string(body.substr(i, j - i + 1)).c_str());
        i = j + 1;
        if (fn(o.get())) return;
    }
}

// An artist or show name that is in the search term (or the term in it): so a jingle never gets a stranger's cover.
bool name_in(std::string_view name, const std::string &term_lower)
{
    const std::string n = lower(name);
    return n.size() >= 2 && (term_lower.find(n) != std::string::npos || n.find(term_lower) != std::string::npos);
}
}  // namespace

std::string parse_cover(const char *json, std::string_view term)
{
    const std::string t = lower(term);
    std::string art;
    each_result(json ? json : "", "results", [&](const cJSON *o) {
        for (const char *key : {"artistName", "collectionName"})
            if (const std::string a = str(o, "artworkUrl100"); !a.empty() && name_in(str(o, key), t)) return !(art = a).empty();
        return false;
    });
    return art;
}

std::string deezer_search_url(const std::string &term) { return std::string(app::DEEZER_SEARCH_URL) + "?limit=5&q=" + encode(term); }

std::string parse_deezer_cover(const char *json, std::string_view term, int px)
{
    const std::string t = lower(term);
    std::string art;
    each_result(json ? json : "", "data", [&](const cJSON *o) {
        const std::string a = str(cJSON_GetObjectItemCaseSensitive(o, "album"), "cover_big");
        return !a.empty() && name_in(str(cJSON_GetObjectItemCaseSensitive(o, "artist"), "name"), t) && !(art = a).empty();
    });
    return art.empty() ? art : cover_sized(art, px);
}

std::string radio_by_url_url(const std::string &stream_url) { return std::string(app::RADIO_BROWSER_URL) + "/stations/byurl?url=" + encode(stream_url); }

std::string other_scheme(std::string_view url)
{
    if (url.substr(0, 7) == "http://") return "https://" + std::string(url.substr(7));
    if (url.substr(0, 8) == "https://") return "http://" + std::string(url.substr(8));
    return "";
}

std::string parse_radio_logo(const char *json)
{
    std::string logo;
    each_result(json ? json : "", nullptr, [&](const cJSON *o) { return !(logo = clean_logo(str(o, "favicon"))).empty(); });
    return logo;
}

std::string radio_by_name_url(const std::string &name) { return std::string(app::RADIO_BROWSER_URL) + "/stations/search?limit=20&name=" + encode(name); }

std::string parse_radio_logo_for(const char *json, const std::string &stream_url)
{
    const std::string twin = other_scheme(stream_url);
    std::string logo;
    each_result(json ? json : "", nullptr, [&](const cJSON *o) {
        for (const char *key : {"url_resolved", "url"})
            if (const std::string u = str(o, key); !u.empty() && (u == stream_url || u == twin)) return !(logo = clean_logo(str(o, "favicon"))).empty();
        return false;
    });
    return logo;
}

static void tidy(Station &s);

Station parse_radio_record(const char *json)
{
    Station s;
    each_result(json ? json : "", nullptr, [&](const cJSON *o) {
        s.name = str(o, "name"), s.genre = str(o, "tags"), s.country = str(o, "countrycode");
        tidy(s);
        return !s.name.empty();
    });
    s.logo = parse_radio_logo(json);
    return s;
}

std::string cover_sized(std::string_view url, int px)
{
    const size_t slash = url.rfind('/');  // ".../100x100bb.jpg": the last segment starts with the size
    if (slash == std::string_view::npos || (url.find("mzstatic.com") == std::string_view::npos && url.find("dzcdn.net") == std::string_view::npos))
        return std::string(url);
    size_t i = slash + 1;
    const auto digits = [&] { const size_t from = i; while (i < url.size() && std::isdigit((unsigned char)url[i])) i++; return i > from; };
    if (!digits() || i >= url.size() || url[i++] != 'x' || !digits()) return std::string(url);
    return std::string(url.substr(0, slash + 1)) + std::to_string(px) + "x" + std::to_string(px) + std::string(url.substr(i));
}

std::pair<std::string, std::string> split_title(std::string_view text)
{
    const size_t at = text.find(" - ");
    if (at == std::string_view::npos) return {"", std::string(text)};
    return {std::string(text.substr(0, at)), std::string(text.substr(at + 3))};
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

// A directory result made fit for the list: the first genre tag capitalized, the name trimmed (the URL if none) and SEO
// tag lists cut at a word near 64 characters.
static void tidy(Station &s)
{
    s.genre = s.genre.substr(0, s.genre.find(','));
    if (!s.genre.empty()) s.genre[0] = char(std::toupper((unsigned char)s.genre[0]));
    size_t a = s.name.find_first_not_of(" \t\r\n"), b = s.name.find_last_not_of(" \t\r\n");
    s.name = a == std::string::npos ? s.url : s.name.substr(a, b - a + 1);
    if (s.name.size() > 64 && s.name.rfind(' ', 64) != std::string::npos) s.name.resize(s.name.rfind(' ', 64));
}

std::string station_key(std::string_view name)
{
    std::vector<std::string> words(1);
    for (size_t i = 0; i < name.size(); i++) {
        const unsigned char c = name[i];
        if (c == 0xE2 && i + 2 < name.size() && (unsigned char)name[i + 1] == 0x80) {  // U+2000..203F: curly quotes, dashes
            i += 2;
            continue;
        }
        if (c == '\'') continue;
        if (c >= 0x80 || c == '+' || std::isalnum(c)) words.back() += char(std::tolower(c));
        else if (!words.back().empty()) words.emplace_back();
    }
    const auto is_codec = [](const std::string &w) {
        for (const char *k : {"mp3", "aac", "aac+", "aacp", "heaac", "flac", "hls", "kbps", "kbit", "kb", "hq", "hd"})
            if (w == k) return true;
        return false;
    };
    const auto is_rate = [](const std::string &w, bool bare) {  // "128k", "128kbps"; a bare "128" only next to a codec word
        const size_t end = w.find_first_not_of("0123456789");
        if (end == 0 || w.empty()) return false;
        const std::string unit = end == std::string::npos ? "" : w.substr(end);
        return unit == "k" || unit == "kbps" || unit == "kbit" || unit == "kb" || (bare && unit.empty() && end == std::string::npos && w.size() >= 2);
    };
    std::string key;
    for (size_t i = 0; i < words.size(); i++) {
        const bool beside = (i > 0 && is_codec(words[i - 1])) || (i + 1 < words.size() && is_codec(words[i + 1]));
        if (!is_codec(words[i]) && !is_rate(words[i], beside)) key += words[i];
    }
    return key;
}

namespace {
struct Listed {
    Station st;
    std::string key, host;  // host: of its homepage, "" if none
    int score;              // how good it sounds, roughly
};

std::string homepage_host(std::string_view url)
{
    const size_t at = url.find("://");
    if (at == std::string_view::npos) return "";
    url.remove_prefix(at + 3);
    const std::string host = lower(url.substr(0, url.find_first_of("/:?#")));
    return host.rfind("www.", 0) == 0 ? host.substr(4) : host;
}

Listed listed(Station s, const std::string &codec, double bitrate, const std::string &homepage)
{
    const bool flac = codec == "FLAC", aac = codec.rfind("AAC", 0) == 0;
    if (bitrate >= 8000) bitrate /= 1000;  // some entries are in bits/s
    const int kbps = flac || (bitrate >= 8 && bitrate <= 512) ? int(bitrate) : 0;  // else unknown or nonsense
    s.quality = codec + (kbps > 0 && !flac ? " " + std::to_string(kbps) : "");
    tidy(s);
    // AAC does with about two thirds of MP3's bits; unknown counts as the usual 128; FLAC never goes first by itself.
    const int score = flac ? -1 : (kbps ? kbps : 128) * (aac && kbps ? 3 : 2);
    std::string key = station_key(s.name);
    return {std::move(s), std::move(key), homepage_host(homepage), score};
}

// Keeps the order of the stations, but puts the streams of one (same name, country and homepage) together where its
// first one is, the best first.
std::vector<Station> best_first(std::vector<Listed> list)
{
    std::vector<Station> out;
    std::vector<bool> used(list.size());
    for (size_t i = 0; i < list.size(); i++) {
        if (used[i]) continue;
        std::vector<size_t> same;
        for (size_t k = i; k < list.size(); k++) {
            const Listed &a = list[i], &b = list[k];
            if (k != i && (used[k] || a.key.empty() || a.key != b.key || a.st.country != b.st.country || a.host != b.host)) continue;
            used[k] = true;
            same.push_back(k);
        }
        std::stable_sort(same.begin(), same.end(), [&](size_t a, size_t b) { return list[a].score > list[b].score; });
        for (const size_t k : same) out.push_back(std::move(list[k].st));
    }
    return out;
}
}  // namespace

std::vector<Station> parse_radio_search(const char *json, bool flac)
{
    std::vector<Listed> found;
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, root.get())
    {
        std::string codec = str(o, "codec");
        const double bitrate = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "bitrate"));
        const bool hls = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "hls")) ||
                         cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "hls")) == 1;
        if (hls) codec = "HLS";
        // Ogg FLAC is listed as OGG, like Opus and Vorbis: told by its bitrate or its name.
        else if (codec == "OGG" && (bitrate >= 600 || lower(str(o, "name")).find("flac") != std::string::npos)) codec = "FLAC";
        if (!hls && codec != "MP3" && codec != "AAC" && codec != "AAC+" && !(flac && codec == "FLAC")) continue;
        Station s{str(o, "name"), str(o, "url_resolved"), str(o, "tags"), str(o, "countrycode"), false, false, clean_logo(str(o, "favicon"))};
        if (s.url.empty()) s.url = str(o, "url");
        if (s.url.empty() || std::any_of(found.begin(), found.end(), [&](const Listed &x) { return x.st.url == s.url; })) continue;
        found.push_back(listed(std::move(s), codec, bitrate, str(o, "homepage")));
    }
    return best_first(std::move(found));
}

}  // namespace media::detail

std::vector<int> media::sorted_stations(const std::vector<Station> &list, StationSort by)
{
    struct Key {
        int kbps, index;
        std::string name;
    };
    std::vector<Key> keys;
    for (const Station &s : list) {
        const size_t rate = s.quality.find_last_of(' ');  // "AAC 320"; FLAC first, no bitrate last
        const size_t from = std::find_if(s.name.begin(), s.name.end(), [](unsigned char c) { return c >= 0x80 || std::isalnum(c); }) - s.name.begin();
        keys.push_back({s.quality == "FLAC" ? 9999 : rate == std::string::npos ? 0 : atoi(s.quality.c_str() + rate + 1), int(keys.size()),
                        detail::lower(std::string_view(s.name).substr(from))});  // "-- # Top 100" goes under T
    }
    if (by == StationSort::Bitrate) std::stable_sort(keys.begin(), keys.end(), [](const Key &a, const Key &b) { return a.kbps > b.kbps; });
    if (by == StationSort::Name) std::stable_sort(keys.begin(), keys.end(), [](const Key &a, const Key &b) { return a.name < b.name; });
    std::vector<int> out;
    for (const Key &k : keys) out.push_back(k.index);
    return out;
}

namespace media::detail {

std::pair<std::string, std::string> shoutcast_request(const StationQuery &q)
{
    const std::string base = app::SHOUTCAST_DIR_URL;
    if (!q.name.empty()) return {base + "/Search/UpdateSearch", "query=" + encode(q.name)};
    if (!q.tag.empty()) return {base + "/Home/BrowseByGenre", "genrename=" + encode(q.tag)};
    return {base + "/Home/Top", ""};
}

std::vector<Station> parse_shoutcast_search(const char *json)
{
    std::vector<std::pair<int, Listed>> found;  // listeners, station
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, root.get())
    {
        const std::string format = str(o, "Format");
        const double id = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "ID"));
        if ((format != "audio/mpeg" && format != "audio/aacp" && format != "audio/aac") || !(id > 0)) continue;
        Station s{str(o, "Name"), app::SHOUTCAST_TUNEIN_URL + std::to_string((long long)id), str(o, "Genre"), "", false, false, ""};
        found.emplace_back(int(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "Listeners"))),
                           listed(std::move(s), format == "audio/mpeg" ? "MP3" : format == "audio/aacp" ? "AAC+" : "AAC",
                                  cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(o, "Bitrate")), str(o, "IceUrl")));
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<Listed> top;
    for (auto &[listeners, s] : found)
        if (top.size() < size_t(app::RADIO_SEARCH_LIMIT)) top.push_back(std::move(s));
    return best_first(std::move(top));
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

// ------------------------------------------------------------------------------------------- songs heard

namespace {
std::string one_cell(std::string_view text, size_t max)  // no tabs or line ends, cut at a character
{
    if (text.size() > max) {
        while (max > 0 && (uint8_t(text[max]) & 0xC0) == 0x80) max--;
        text = text.substr(0, max);
    }
    std::string out(text);
    for (char &c : out)
        if ((unsigned char)c < ' ') c = ' ';
    return out;
}

void add_line(std::string &log, const HeardSong &s)
{
    log += std::to_string(s.at) + (s.kept ? "\t1\t" : "\t0\t");
    log.append(s.song).append("\t").append(s.station).append("\n");
}

// The log with fn(song) deciding which lines stay (and, through the reference, how).
template <typename F> std::string filter_log(const std::string &log, F fn)
{
    std::string out;
    out.reserve(log.size() + 512);
    each_song(log, [&](HeardSong s) {
        if (fn(s)) add_line(out, s);
    });
    return out;
}
}  // namespace

bool log_song(std::string &log, int64_t at, std::string_view song, std::string_view station)
{
    const std::string name = one_cell(song, 200), from = one_cell(station, 80);
    if (name.empty()) return false;
    bool repeat = false;
    int64_t newest = 0;
    each_song(log, [&](const HeardSong &s) {
        newest = std::max(newest, s.at);
        repeat |= s.song == name && s.station == from && at - s.at < app::SONG_REPEAT_S;
    });
    if (repeat) return false;
    std::string top;
    add_line(top, {std::max(at, newest + 1), false, name, from});  // the time names the song: never the same twice
    int count[2] = {1, 0};
    log = top + filter_log(log, [&](const HeardSong &s) { return ++count[s.kept] <= app::SONG_LOG_MAX; });
    return true;
}

bool log_keep(std::string &log, int64_t at, bool on)
{
    bool changed = false;
    std::string out = filter_log(log, [&](HeardSong &s) {
        if (s.at == at && s.kept != on) s.kept = on, changed = true;
        return true;
    });
    if (changed) log = std::move(out);
    return changed;
}

void log_clear(std::string &log)
{
    log = filter_log(log, [](const HeardSong &s) { return s.kept; });
}

std::string csv_cell(std::string_view text)
{
    std::string out = "\"";
    if (!text.empty() && std::string_view("=+-@").find(text[0]) != std::string_view::npos) out += '\'';
    for (const char c : text) out.append(c == '"' ? 2 : 1, c);
    return out + '"';
}

}  // namespace media::detail

// ------------------------------------------------------------------------------------------------ lyrics

namespace lyrics::detail {
namespace {
using namespace media::detail;

void add_line(Text &out, uint32_t ms, std::string_view text)
{
    while (!text.empty() && (unsigned char)text.front() <= ' ') text.remove_prefix(1);
    while (!text.empty() && (unsigned char)text.back() <= ' ') text.remove_suffix(1);
    out.lines.push_back({ms, uint32_t(out.text.size())});
    out.text.append(text).push_back('\0');
}

template <typename F> void each_line(std::string_view s, F fn)
{
    while (!s.empty()) {
        const size_t end = std::min(s.find('\n'), s.size());
        fn(s.substr(0, end));
        s.remove_prefix(std::min(end + 1, s.size()));
    }
}

// "mm:ss.xx" (also "mm:ss" and "mm:ss:xx") -> ms, -1 if it isn't one.
int stamp(std::string_view s)
{
    int part[3] = {}, digits = 0, n = 0;
    for (const char c : s) {
        if (c >= '0' && c <= '9') {
            if (++digits > 3) return -1;
            part[n] = part[n] * 10 + (c - '0');
        } else if ((c == ':' || (c == '.' && n == 1)) && digits && n < 2) n++, digits = 0;
        else return -1;
    }
    if (n == 0 || digits == 0) return -1;
    const int frac = n < 2 ? 0 : digits == 1 ? part[2] * 100 : digits == 2 ? part[2] * 10 : part[2];
    return (part[0] * 60 + part[1]) * 1000 + frac;
}

std::string letters(std::string_view s)  // lower case, letters and digits only: "AC/DC" = "acdc"
{
    std::string out;
    for (const unsigned char c : s)
        if (c >= 0x80 || std::isalnum(c)) out += char(std::tolower(c));
    return out;
}

bool alike(std::string_view a, std::string_view b)  // one within the other: "The Beatles" and "Beatles"
{
    const std::string x = letters(a), y = letters(b);
    return !x.empty() && !y.empty() && (x.find(y) != std::string::npos || y.find(x) != std::string::npos);
}
}  // namespace

bool parse_lrc(std::string_view lrc, Text &out)
{
    out = {};
    each_line(lrc, [&](std::string_view line) {
        std::vector<int> at;
        while (!line.empty() && line[0] == '[') {
            const size_t end = line.find(']');
            const int ms = end == std::string_view::npos ? -1 : stamp(line.substr(1, end - 1));
            if (ms < 0) break;
            at.push_back(ms);
            line.remove_prefix(end + 1);
            while (!line.empty() && line[0] == ' ' && line.find('[') == 1) line.remove_prefix(1);
        }
        if (at.empty()) return;
        std::string text;
        while (!line.empty()) {  // "<01:02.50>word": the stamp goes
            const size_t end = line[0] == '<' ? line.find('>') : std::string_view::npos;
            if (end != std::string_view::npos && stamp(line.substr(1, end - 1)) >= 0) line.remove_prefix(end + 1);
            else text += line[0], line.remove_prefix(1);
        }
        for (const int ms : at) add_line(out, uint32_t(ms), text);
    });
    std::stable_sort(out.lines.begin(), out.lines.end(), [](const Text::Line &a, const Text::Line &b) { return a.ms < b.ms; });
    return out.synced = !out.lines.empty();
}

bool parse_plain(std::string_view plain, Text &out)
{
    out = {};
    each_line(plain, [&](std::string_view line) { add_line(out, 0, line); });
    while (!out.lines.empty() && !*out.line(out.count() - 1)) out.lines.pop_back();
    return !out.lines.empty();
}

std::string plain_name(std::string_view name)
{
    std::string out;
    int depth = 0;
    for (const char c : name) {
        if (c == '(' || c == '[') depth++;
        else if ((c == ')' || c == ']') && depth) depth--;
        else if (!depth) out += c;
    }
    std::string low = out;
    for (char &c : low) c = char(std::tolower((unsigned char)c));
    size_t end = out.size();
    for (const char *cut : {" feat. ", " feat ", " ft. ", " ft ", " featuring ", " - "})
        if (const size_t at = low.find(cut); at != std::string::npos && at > 0) end = std::min(end, at);
    out.resize(end);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    const size_t from = out.find_first_not_of(' ');
    return from == std::string::npos ? std::string(name) : out.substr(from);  // "(Untitled)": all of it
}

std::pair<std::string, std::string> file_song(std::string_view name)
{
    const size_t digits = std::min(name.find_first_not_of("0123456789"), name.size()), text = name.find_first_not_of(" .-_", digits);
    if (digits > 0 && digits <= 3 && text != std::string_view::npos && text > digits && name.substr(text).find(" - ") != std::string_view::npos &&
        (name[0] == '0' || name.substr(digits, text - digits).find_first_of(".-_") != std::string_view::npos))
        name.remove_prefix(text);
    return split_title(name);
}

std::string get_url(const std::string &artist, const std::string &song, uint32_t duration_s)
{
    return std::string(app::LRCLIB_URL) + "/get?artist_name=" + encode(artist) + "&track_name=" + encode(song) +
           (duration_s ? "&duration=" + std::to_string(duration_s) : "");
}

std::string search_url(const std::string &artist, const std::string &song)
{
    return std::string(app::LRCLIB_URL) + "/search?artist_name=" + encode(plain_name(artist)) + "&track_name=" + encode(plain_name(song));
}

bool parse_lrclib(const char *json, const std::string &artist, uint32_t duration_s, Text &out)
{
    out = {};
    int best = -1;
    const std::string_view body = json ? json : "";
    const size_t start = body.find_first_not_of(" \r\n\t");
    const bool list = start != std::string_view::npos && body[start] == '[';
    if (!duration_s && list) {  // a radio: most likely the usual version, not the live or the extended one
        std::vector<int> all;
        each_result(body, nullptr, [&](const cJSON *o) {
            const cJSON *d = cJSON_GetObjectItemCaseSensitive(o, "duration");
            if (cJSON_IsNumber(d) && d->valueint > 0 && !str(o, "syncedLyrics").empty() && alike(str(o, "artistName"), plain_name(artist))) all.push_back(d->valueint);
            return false;
        });
        const auto near = [&](int d) { return std::count_if(all.begin(), all.end(), [d](int x) { return std::abs(x - d) <= 3; }); };
        const auto usual = std::max_element(all.begin(), all.end(), [&](int a, int b) { return near(a) < near(b); });
        if (usual != all.end() && near(*usual) > 1) duration_s = uint32_t(*usual);
    }
    const auto consider = [&](const cJSON *o) {
        if (!alike(str(o, "artistName"), plain_name(artist))) return false;
        Text t;
        const bool synced = parse_lrc(str(o, "syncedLyrics"), t);
        if (!synced && !parse_plain(str(o, "plainLyrics"), t)) return false;
        const cJSON *d = cJSON_GetObjectItemCaseSensitive(o, "duration");
        const int off = duration_s && cJSON_IsNumber(d) ? std::min(std::abs(d->valueint - int(duration_s)), 100) : 0;
        if (const int score = (synced ? 1000 : 0) + 100 - off; score > best) best = score, out = std::move(t);
        return false;
    };
    if (list) each_result(body, nullptr, consider);
    else consider(parse(json).get());
    return best >= 0;
}

std::string triton_mount(std::string_view url)
{
    if (url.find("streamtheworld.com") == url.npos) return "";
    url = url.substr(0, url.find('?'));
    url.remove_prefix(std::min(url.rfind('/') + 1, url.size()));
    for (const std::string_view end : {".aac", ".mp3", "_SC"})
        if (url.ends_with(end)) url.remove_suffix(end.size());
    return std::string(url);
}

std::string triton_url(const std::string &mount) { return std::string(app::TRITON_URL) + "?eventType=track&numberToFetch=3&mountName=" + encode(mount); }

bool parse_triton(std::string_view xml, const std::string &song, int64_t &start_ms, uint32_t &duration_s)
{
    while (!xml.empty()) {
        const size_t end = std::min(xml.find("</nowplaying-info>"), xml.size());
        const std::string_view one = xml.substr(0, end);
        xml.remove_prefix(std::min(end + 1, xml.size()));
        const auto value = [&](std::string_view name) {
            size_t at = one.find("name=\"" + std::string(name) + "\"><![CDATA[");
            if (at == one.npos) return std::string();
            at = one.find("[CDATA[", at) + 7;
            return std::string(one.substr(at, one.find("]]>", at) - at));
        };
        if (!alike(plain_name(value("cue_title")), plain_name(song))) continue;
        start_ms = strtoll(value("cue_time_start").c_str(), nullptr, 10);
        duration_s = uint32_t(strtoul(value("cue_time_duration").c_str(), nullptr, 10) / 1000);
        return start_ms > 0;
    }
    return false;
}

int line_at(const Text &t, int ms)
{
    int i = -1;
    while (i + 1 < t.count() && int(t.lines[size_t(i + 1)].ms) <= ms) i++;
    return i;
}

float line_progress(const Text &t, int i, int ms)
{
    if (i < 0 || i >= t.count()) return 0;
    const int from = int(t.lines[size_t(i)].ms), next = i + 1 < t.count() ? int(t.lines[size_t(i + 1)].ms) : from + 5000;
    // Most of the time to the next line, but a short line before a long break isn't stretched over it.
    const std::string_view text = t.line(i);  // its characters, not bytes: Cyrillic has two each
    const int chars = int(std::count_if(text.begin(), text.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; }));
    const int sung = std::min((next - from) * 85 / 100, 1500 + 120 * chars);
    return sung <= 0 ? 1 : std::clamp(float(ms - from) / float(sung), 0.f, 1.f);
}

}  // namespace lyrics::detail
