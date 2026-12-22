#include "audio_logic.h"

#include <vector>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "app_config.h"

namespace audio::detail {
namespace {

bool contains(std::string_view hay, std::string_view needle)
{
    return std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
                       [](char a, char b) { return std::tolower(uint8_t(a)) == std::tolower(uint8_t(b)); }) != hay.end();
}

bool ends_with(std::string_view s, std::string_view suffix)
{
    return s.size() >= suffix.size() && contains(s.substr(s.size() - suffix.size()), suffix);
}

std::string_view trim(std::string_view s)
{
    while (!s.empty() && std::isspace(uint8_t(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(uint8_t(s.back()))) s.remove_suffix(1);
    return s;
}

uint8_t to_level(double ratio)  // ratio of full scale -> 0..255 over -60..0 dB
{
    if (ratio <= 1e-3) return 0;
    const double db = 20.0 * std::log10(ratio);
    return uint8_t(std::clamp((db + 60.0) / 60.0 * 255.0, 0.0, 255.0));
}

}  // namespace

const char *format_name(Format f)
{
    switch (f) {
    case Format::MP3: return "MP3";
    case Format::AAC: return "AAC";
    case Format::M4A: return "M4A";
    case Format::OGG: return "OGG";
    case Format::TS: return "HLS";
    case Format::Playlist: return "PLS";
    case Format::FLAC: return "FLAC";
    default: return "?";
    }
}

Format detect_format(std::string_view content_type, std::string_view url)
{
    if (contains(content_type, "mpegurl") || contains(content_type, "scpls")) return Format::Playlist;
    if (contains(content_type, "mp2t")) return Format::TS;
    if (contains(content_type, "flac")) return Format::FLAC;  // audio/flac, audio/x-flac (Ogg FLAC is sniffed later)
    if (contains(content_type, "mpeg") || contains(content_type, "mp3")) return Format::MP3;
    if (contains(content_type, "aac")) return Format::AAC;  // audio/aac, audio/aacp
    if (contains(content_type, "mp4") || contains(content_type, "m4a")) return Format::M4A;
    if (contains(content_type, "ogg") || contains(content_type, "opus")) return Format::OGG;

    std::string_view path = url.substr(0, url.find_first_of("?#"));
    if (ends_with(path, ".m3u") || ends_with(path, ".m3u8") || ends_with(path, ".pls")) return Format::Playlist;
    if (ends_with(path, ".mp3")) return Format::MP3;
    if (ends_with(path, ".ts")) return Format::TS;
    if (ends_with(path, ".aac")) return Format::AAC;
    if (ends_with(path, ".m4a") || ends_with(path, ".mp4")) return Format::M4A;
    if (ends_with(path, ".ogg") || ends_with(path, ".opus")) return Format::OGG;
    if (ends_with(path, ".flac")) return Format::FLAC;
    return Format::Unknown;
}

bool is_hls(std::string_view body) { return contains(body, "#EXT-X-"); }

size_t gzip_data_offset(std::string_view b)
{
    if (b.size() < 18 || b.substr(0, 3) != "\x1f\x8b\x08") return 0;
    const uint8_t flags = uint8_t(b[3]);
    size_t at = 10;
    if (flags & 4) at += 2 + uint8_t(b[10]) + (uint8_t(b[11]) << 8);  // extra field
    for (const uint8_t text : {8, 16})                                // file name, comment: zero-terminated
        if (flags & text) {
            const size_t end = b.find('\0', at);
            if (end == b.npos) return 0;
            at = end + 1;
        }
    if (flags & 2) at += 2;  // header checksum
    return at + 8 < b.size() ? at : 0;
}

std::string plain_http_url(std::string_view url)
{
    if (url.substr(0, 8) != "https://" || url.find_first_of("?@") != url.npos) return {};
    std::string rest(url.substr(8));
    const size_t host_end = std::min(rest.find('/'), rest.size());
    if (host_end >= 4 && rest.compare(host_end - 4, 4, ":443") == 0) rest.erase(host_end - 4, 4);  // the TLS port
    return "http://" + rest;
}

std::vector<std::string> playlist_urls(std::string_view body)
{
    std::vector<std::string> out;
    if (is_hls(body)) return out;
    while (!body.empty()) {
        const size_t eol = body.find_first_of("\r\n");
        std::string_view line = trim(body.substr(0, eol));
        body = eol == std::string_view::npos ? std::string_view{} : body.substr(eol + 1);
        if (const size_t eq = line.find('='); contains(line.substr(0, 4), "file") && eq != std::string_view::npos)
            line = trim(line.substr(eq + 1));  // .pls: File1=http://...
        if (contains(line.substr(0, 7), "http://") || contains(line.substr(0, 8), "https://")) out.emplace_back(line);
    }
    return out;
}

void TsAudio::packet(const uint8_t *p, std::vector<uint8_t> &adts)
{
    const int pid = ((p[1] & 0x1F) << 8) | p[2];
    const bool start = p[1] & 0x40;
    size_t at = 4;
    if (p[3] & 0x20) at += 1 + p[4];  // adaptation field
    if (!(p[3] & 0x10) || at >= 188) return;  // no payload
    if (pid == 0 && pmt_pid_ < 0) {  // PAT: the first real program's PMT
        if (start) at += 1 + p[at];   // pointer field
        if (at + 12 > 188 || p[at] != 0x00) return;
        const size_t end = std::min<size_t>(at + 3 + (((p[at + 1] & 0x0F) << 8) | p[at + 2]) - 4, 188);
        for (size_t e = at + 8; e + 4 <= end; e += 4)
            if (p[e] || p[e + 1]) {
                pmt_pid_ = ((p[e + 2] & 0x1F) << 8) | p[e + 3];
                return;
            }
    } else if (pid == pmt_pid_ && kind_ == Kind::Unknown) {  // PMT: the first AAC stream, else it is something else
        if (start) at += 1 + p[at];
        if (at + 12 > 188 || p[at] != 0x02) return;
        const size_t end = std::min<size_t>(at + 3 + (((p[at + 1] & 0x0F) << 8) | p[at + 2]) - 4, 188);
        size_t e = at + 12 + (((p[at + 10] & 0x0F) << 8) | p[at + 11]);
        while (e + 5 <= end && audio_pid_ < 0) {
            if (p[e] == 0x0F) audio_pid_ = ((p[e + 1] & 0x1F) << 8) | p[e + 2];
            e += 5 + (((p[e + 3] & 0x0F) << 8) | p[e + 4]);
        }
        kind_ = audio_pid_ >= 0 ? Kind::Aac : Kind::Other;
    } else if (pid == audio_pid_ && kind_ == Kind::Aac) {
        if (start && at + 9 <= 188 && p[at] == 0 && p[at + 1] == 0 && p[at + 2] == 1) at += 9 + p[at + 8];  // PES header
        if (at < 188) adts.insert(adts.end(), p + at, p + 188);
    }
}

void TsAudio::feed(const uint8_t *data, size_t size, std::vector<uint8_t> &adts)
{
    size_t i = 0;
    while (i < size) {
        if (have_ == 0) {
            if (data[i] != 0x47) {  // lost sync: skip to the next sync byte
                i++;
                continue;
            }
            if (size - i >= 188) {
                packet(data + i, adts);
                i += 188;
                continue;
            }
        }
        const size_t take = std::min(size - i, 188 - have_);
        std::memcpy(carry_ + have_, data + i, take);
        have_ += take, i += take;
        if (have_ == 188) packet(carry_, adts), have_ = 0;
    }
}

namespace {
// RFC 3986 remove_dot_segments on an absolute URL's path: "http://h/../../x/./y/../z" -> "http://h/x/z". Servers answer 400
// to the raw form (Rock FM's HLS playlist hands out "http://host/../../../manifest/...").
std::string without_dots(std::string url)
{
    const size_t scheme = url.find("://");
    const size_t start = scheme == std::string::npos ? std::string::npos : url.find('/', scheme + 3);
    if (start == std::string::npos) return url;
    const size_t end = std::min(url.find_first_of("?#", start), url.size());
    const std::string_view path = std::string_view(url).substr(start, end - start);
    if (path.find("/.") == std::string_view::npos) return url;
    std::vector<std::string_view> out;
    bool dir = false;  // the result ends in a slash: the path did, or its last segment was . or ..
    for (size_t at = 1; at <= path.size();) {
        size_t next = path.find('/', at);
        if (next == std::string_view::npos) next = path.size();
        const std::string_view seg = path.substr(at, next - at);
        dir = next == path.size() ? seg == "." || seg == ".." || seg.empty() : false;
        if (seg == "..") {
            if (!out.empty()) out.pop_back();
        } else if (seg != "." && !(seg.empty() && next == path.size())) {
            out.push_back(seg);
        }
        at = next + 1;
    }
    std::string fixed;
    for (const std::string_view seg : out) fixed += "/" + std::string(seg);
    if (fixed.empty() || dir) fixed += "/";
    return url.substr(0, start) + fixed + url.substr(end);
}

std::string resolve_raw(std::string_view base, std::string_view ref);
}  // namespace

std::string resolve_url(std::string_view base, std::string_view ref) { return without_dots(resolve_raw(base, ref)); }

namespace {
std::string resolve_raw(std::string_view base, std::string_view ref)
{
    if (ref.find("://") != std::string_view::npos) return std::string(ref);
    const size_t scheme = base.find("://");
    if (scheme == std::string_view::npos) return std::string(ref);
    if (ref.substr(0, 2) == "//") return std::string(base.substr(0, scheme + 1)) + std::string(ref);
    const size_t host_end = base.find('/', scheme + 3);
    const std::string_view origin = base.substr(0, host_end);
    if (!ref.empty() && ref[0] == '/') return std::string(origin) + std::string(ref);
    if (host_end == std::string_view::npos) return std::string(origin) + "/" + std::string(ref);
    const std::string_view path = base.substr(0, base.find_first_of("?#"));
    return std::string(path.substr(0, path.rfind('/') + 1)) + std::string(ref);
}
}  // namespace

namespace {
// Value of KEY in an attribute list (`#TAG:A=1,KEY="v",...`), quotes removed; "" if absent.
std::string_view attr(std::string_view line, std::string_view key)
{
    for (size_t at = line.find(':'); at != std::string_view::npos; at = line.find(',', at + 1)) {
        std::string_view rest = line.substr(at + 1);
        if (rest.substr(0, key.size()) != key || rest.substr(key.size(), 1) != "=") continue;
        rest.remove_prefix(key.size() + 1);
        if (!rest.empty() && rest[0] == '"') return rest.substr(1, rest.find('"', 1) - 1);
        return rest.substr(0, rest.find(','));
    }
    return {};
}

bool starts(std::string_view s, std::string_view prefix) { return s.substr(0, prefix.size()) == prefix; }
}  // namespace

std::string extinf_title(std::string_view text)
{
    text = trim(text);
    std::string title, artist;
    bool attributes = false, talk = false;
    for (size_t i = 0; i < text.size();) {  // KEY="value, \" escaped" or KEY=value, separated by commas
        const size_t eq = text.find('=', i);
        if (eq == text.npos || text.substr(i, eq - i).find_first_of(" ,") != text.npos) break;
        const std::string_view key = text.substr(i, eq - i);
        std::string value;
        i = eq + 1;
        if (i < text.size() && text[i] == '"') {
            for (i++; i < text.size() && text[i] != '"'; i++) {
                if (text[i] == '\\' && i + 1 < text.size()) i++;
                value += text[i];
            }
        }
        i = text.find(',', i);
        i = i == text.npos ? text.size() : i + 1;
        attributes = true;
        if (key == "title") title = trim(value);
        else if (key == "artist") artist = trim(value);
        else if (key == "url") talk = contains(value, "song_spot=\"T\"");  // iHeart: M = music, T = promos and talk
    }
    if (contains(text.substr(0, 5), "<?xml")) return clean_title(text);
    if (attributes) return title.empty() || artist.empty() || talk ? "" : artist + " - " + title;
    const bool plain = contains(text, " - ") && text.size() <= 200 && text.find('<') == text.npos && text.find("://") == text.npos;
    return plain ? std::string(text) : "";
}

HlsPlaylist parse_hls(std::string_view body, std::string_view base_url)
{
    HlsPlaylist p;
    struct Rendition {
        std::string group, url;  // url "" = the audio is in the variant's own segments
        bool def;
    };
    std::vector<Rendition> audio;  // EXT-X-MEDIA audio renditions
    float extinf = 0;
    std::string title;
    // The STREAM-INF waiting for its URI line, and the best one so far. Rank: 3 audio within the cap (highest wins),
    // 2 audio above it, 1 video or a codec the decoder lacks (lowest wins in both).
    long long bw = -1, best_bw = 0;
    int rank = 0, best_rank = 0;
    std::string group, best_group;
    while (!body.empty()) {
        const size_t eol = body.find_first_of("\r\n");
        const std::string_view line = trim(body.substr(0, eol));
        body = eol == std::string_view::npos ? std::string_view{} : body.substr(eol + 1);
        if (line.empty()) continue;
        if (starts(line, "#EXT-X-STREAM-INF")) {
            p.master = true;
            bw = std::max(0LL, atoll(std::string(attr(line, "BANDWIDTH")).c_str()));
            group = attr(line, "AUDIO");
            const std::string_view codecs = attr(line, "CODECS");
            const bool video = !attr(line, "RESOLUTION").empty() || contains(codecs, "avc") || contains(codecs, "hvc") ||
                               contains(codecs, "hev") || (!codecs.empty() && !contains(codecs, "mp4a"));
            rank = video ? 1 : bw > app::HLS_MAX_BANDWIDTH ? 2 : 3;
        } else if (starts(line, "#EXT-X-MEDIA:") && attr(line, "TYPE") == "AUDIO") {
            p.master = true;
            const std::string_view uri = attr(line, "URI");
            audio.push_back({std::string(attr(line, "GROUP-ID")), uri.empty() ? "" : resolve_url(base_url, uri), attr(line, "DEFAULT") == "YES"});
        } else if (starts(line, "#EXT-X-TARGETDURATION:")) {
            p.target_duration = std::clamp(atoi(std::string(line.substr(22)).c_str()), 0, 60);  // it sets how long a reload waits
        } else if (starts(line, "#EXT-X-MEDIA-SEQUENCE:")) {
            p.media_sequence = strtoull(std::string(line.substr(22)).c_str(), nullptr, 10);
        } else if (starts(line, "#EXTINF:")) {
            extinf = strtof(std::string(line.substr(8, 16)).c_str(), nullptr);
            const size_t comma = line.find(',');
            title = comma == line.npos ? "" : extinf_title(line.substr(comma + 1));
        } else if (starts(line, "#EXT-X-ENDLIST")) {
            p.endlist = true;
        } else if (starts(line, "#EXT-X-KEY:")) {
            p.encrypted |= attr(line, "METHOD") != "NONE";
        } else if (starts(line, "#EXT-X-MAP:")) {
            p.fmp4 = true;
        } else if (line[0] != '#') {
            if (bw >= 0) {  // the URI line after a STREAM-INF
                if (rank > best_rank || (rank == best_rank && (rank == 3 ? bw > best_bw : bw < best_bw)))
                    best_rank = rank, best_bw = bw, best_group = group, p.variant = resolve_url(base_url, line);
                bw = -1;
            } else if (!p.master) {
                if (p.titles.empty() ? !title.empty() : p.titles.back().second != title) {
                    if (p.titles.empty() && !p.segments.empty()) p.titles.push_back({0, ""});
                    p.titles.push_back({p.segments.size(), title});
                }
                title.clear();
                p.segments.push_back(resolve_url(base_url, line));
                p.durations.push_back(extinf);
                extinf = 0;
            }
        }
    }
    // The chosen variant's own rendition (its group; DEFAULT=YES wins). A video variant without a group takes any.
    const Rendition *pick = nullptr;
    for (const Rendition &r : audio)
        if ((best_group.empty() ? best_rank < 2 && !r.url.empty() : r.group == best_group) && (!pick || (r.def && !pick->def))) pick = &r;
    if (pick && !pick->url.empty()) p.variant = pick->url;
    p.bandwidth = pick && best_rank != 3 ? 0 : int(std::min(best_bw, 100'000'000LL));  // a video's says nothing about its rendition
    return p;
}

size_t hls_live_start(const HlsPlaylist &p, float min_seconds)
{
    size_t i = p.segments.size();
    for (float ahead = 0; i > 0 && ahead < min_seconds;) ahead += p.durations[--i];
    return i;
}

size_t id3v2_size(const uint8_t *p, size_t n)
{
    if (n < 10 || memcmp(p, "ID3", 3) != 0 || ((p[6] | p[7] | p[8] | p[9]) & 0x80)) return 0;
    const size_t body = size_t(p[6]) << 21 | size_t(p[7]) << 14 | size_t(p[8]) << 7 | p[9];  // "syncsafe" 7-bit bytes
    return 10 + body + ((p[5] & 0x10) ? 10 : 0);
}

size_t id3v2_run(const uint8_t *p, size_t n)
{
    size_t at = 0;
    for (size_t t; at < n && (t = id3v2_size(p + at, n - at)) > 0;) at += t;
    return at;
}

namespace {

void put_utf8(std::string &out, uint32_t c)
{
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | c >> 6), out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | c >> 12), out += char(0x80 | (c >> 6 & 0x3F)), out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | c >> 18), out += char(0x80 | (c >> 12 & 0x3F)), out += char(0x80 | (c >> 6 & 0x3F)),
            out += char(0x80 | (c & 0x3F));
    }
}

// One text frame's body: an encoding byte, then the text. Ends at the first NUL (2.4 separates values with them).
std::string id3_text(const uint8_t *p, size_t n)
{
    if (!n) return {};
    const uint8_t enc = *p++;
    n--;
    std::string s;
    if (enc == 1 || enc == 2) {  // UTF-16 with a BOM / UTF-16BE
        bool big = true;
        if (enc == 1 && n >= 2 && ((p[0] == 0xFF && p[1] == 0xFE) || (p[0] == 0xFE && p[1] == 0xFF))) big = p[0] == 0xFE, p += 2, n -= 2;
        for (size_t i = 0; i + 1 < n; i += 2) {
            uint32_t c = big ? p[i] << 8 | p[i + 1] : p[i + 1] << 8 | p[i];
            if (!c) break;
            if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) {  // a surrogate pair
                const uint32_t lo = big ? p[i + 2] << 8 | p[i + 3] : p[i + 3] << 8 | p[i + 2];
                c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                i += 2;
            }
            put_utf8(s, c);
        }
    } else {
        for (size_t i = 0; i < n && p[i]; i++) {
            if (enc == 0) put_utf8(s, p[i]);  // Latin-1
            else s += char(p[i]);             // UTF-8
        }
    }
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

size_t be32(const uint8_t *p) { return size_t(p[0]) << 24 | size_t(p[1]) << 16 | size_t(p[2]) << 8 | p[3]; }
size_t syncsafe(const uint8_t *p) { return size_t(p[0] & 0x7F) << 21 | size_t(p[1] & 0x7F) << 14 | size_t(p[2] & 0x7F) << 7 | (p[3] & 0x7F); }

}  // namespace

namespace {
// Calls fn(id, body, len) for each frame of an ID3v2.3 / 2.4 tag at p that lies wholly inside p[0..n).
template <typename F> void each_frame(const uint8_t *p, size_t n, F fn)
{
    const size_t size = id3v2_size(p, n);
    const int version = size ? p[3] : 0;
    if (version != 3 && version != 4) return;  // 2.2 (3-letter frames) is rare enough
    if (p[5] & 0x80) return;                   // whole-tag unsynchronisation: rarer still
    size_t at = 10;
    const size_t end = std::min(n, size - ((p[5] & 0x10) ? 10 : 0));
    if (p[5] & 0x40) {  // an extended header: 2.4 counts its own size field, 2.3 doesn't
        if (at + 4 > end) return;
        at += version == 4 ? syncsafe(p + at) : be32(p + at) + 4;
    }
    while (at + 10 <= end && p[at]) {  // zeros: the padding after the last frame
        const size_t len = version == 4 ? syncsafe(p + at + 4) : be32(p + at + 4);
        if (len > end - at - 10) break;  // runs past what was read
        fn(p + at, p + at + 10, len);
        at += 10 + len;
    }
}
}  // namespace

std::string id3v2_title(const uint8_t *p, size_t n)
{
    std::string artist, title;
    each_frame(p, n, [&](const uint8_t *id, const uint8_t *body, size_t len) {
        if (!memcmp(id, "TIT2", 4)) title = id3_text(body, len);
        else if (!memcmp(id, "TPE1", 4)) artist = id3_text(body, len);
    });
    if (title.empty()) return {};
    return artist.empty() ? title : artist + " - " + title;
}

std::pair<size_t, size_t> id3v2_picture(const uint8_t *p, size_t n)
{
    std::pair<size_t, size_t> best{0, 0};
    bool front = false;
    each_frame(p, n, [&](const uint8_t *id, const uint8_t *body, size_t len) {
        if (front || memcmp(id, "APIC", 4) || len < 4) return;
        // encoding, MIME type (NUL-ended), picture type, description (NUL-ended, two NULs in UTF-16), the image
        const uint8_t enc = body[0];
        size_t i = 1;
        while (i < len && body[i]) i++;
        if (i + 2 >= len) return;
        const bool cover = body[i + 1] == 3;  // "front cover"
        i += 2;
        if (enc == 1 || enc == 2) {
            while (i + 1 < len && (body[i] || body[i + 1])) i += 2;
            i += 2;
        } else {
            while (i < len && body[i]) i++;
            i++;
        }
        if (i >= len || (best.second && !cover)) return;
        best = {size_t(body + i - p), len - i};
        front = cover;
    });
    return best;
}

namespace {
// "2026-12-14T09:35:07"
bool is_timestamp(std::string_view s)
{
    constexpr std::string_view shape = "0000-00-00T00:00:00";
    if (s.size() != shape.size()) return false;
    for (size_t i = 0; i < s.size(); i++)
        if (shape[i] == '0' ? !std::isdigit(uint8_t(s[i])) : s[i] != shape[i]) return false;
    return true;
}

// United Radio (Virgin Radio Italy, Radio 105, Radio Monte Carlo) sends a record, again every ~30 s with a new time:
//   web channels, 11 fields: song~artist~album~year~isrc~seconds~start~now~station~elapsed~id
//   FM simulcasts, 9 fields: artist~song~album~year~isrc~seconds~start~now~station
// -> "Artist - Song", "" for a jingle (the station's name alone). Anything else is returned as it is.
std::vector<std::string_view> tilde_fields(std::string_view title)  // empty when it isn't one
{
    std::vector<std::string_view> f;
    for (size_t from = 0;;) {
        const size_t at = title.find('~', from);
        f.push_back(trim(title.substr(from, at == title.npos ? at : at - from)));
        if (at == title.npos) break;
        from = at + 1;
    }
    if ((f.size() != 9 && f.size() != 11) || !is_timestamp(f[6]) || !is_timestamp(f[7])) f.clear();
    return f;
}

std::string tilde_record(std::string_view title)
{
    std::vector<std::string_view> f = tilde_fields(title);
    if (f.empty()) return std::string(title);
    if (f.size() == 11) std::swap(f[0], f[1]);
    return f[0].empty() || f[1].empty() ? "" : std::string(f[0]) + " - " + std::string(f[1]);
}

std::string join(std::string_view artist, std::string_view song)
{
    artist = trim(artist), song = trim(song);
    return artist.empty() || song.empty() ? "" : std::string(artist) + " - " + std::string(song);
}

// The text between two marks, "" if either is missing.
std::string_view between(std::string_view s, std::string_view open, std::string_view close)
{
    size_t at = s.find(open);
    if (at == s.npos) return {};
    at += open.size();
    const size_t end = s.find(close, at);
    return end == s.npos ? std::string_view{} : s.substr(at, end - at);
}

// &amp; &quot; &apos; &#39; ... replaced by their characters; an unknown one stays.
void unescape(std::string &s)
{
    for (size_t at = 0; (at = s.find('&', at)) != s.npos; at++) {
        const size_t end = s.find(';', at);
        if (end == s.npos || end - at > 8) continue;
        const std::string name = s.substr(at + 1, end - at - 1);
        uint32_t c = name == "amp" ? '&' : name == "quot" ? '"' : name == "apos" ? '\'' : 0;
        if (name.size() > 1 && name[0] == '#')
            c = uint32_t((name[1] | 32) == 'x' ? strtoul(name.c_str() + 2, nullptr, 16) : strtoul(name.c_str() + 1, nullptr, 10));
        if (c < 32 || c > 0x10FFFF) continue;
        std::string utf8;
        put_utf8(utf8, c);
        s.replace(at, end - at + 1, utf8);
        at += utf8.size() - 1;
    }
}

// Text that isn't UTF-8, from old encoders: Windows-1251 when letters above ASCII outnumber the ASCII ones (Russian),
// else Windows-1252 (Latin-1 and typographic quotes, dashes, bullet).
std::string from_windows(std::string_view s)
{
    int high = 0, ascii = 0;
    for (const unsigned char c : s) high += c >= 0xC0, ascii += c < 0x80 && std::isalpha(c);
    std::string out;
    for (const unsigned char c : s) {
        uint32_t u = c;
        if (c == 0x85) u = 0x2026;
        else if (c == 0x91 || c == 0x92) u = '\'';
        else if (c == 0x93 || c == 0x94) u = '"';
        else if (c == 0x95) u = 0x2022;
        else if (c == 0x96 || c == 0x97) u = '-';
        else if (high > ascii && c >= 0xC0) u = 0x410 + c - 0xC0;
        else if (high > ascii && (c == 0xA8 || c == 0xB8)) u = c == 0xA8 ? 0x401 : 0x451;
        else if (c >= 0x80 && c < 0xA0) continue;
        put_utf8(out, u);
    }
    return out;
}

// UTF-8 as it is, anything else converted: invalid text broke the Web Console's JSON too.
std::string to_utf8(std::string_view s)
{
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = uint8_t(s[i]);
        const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        bool ok = n && i + n <= s.size();
        for (size_t k = 1; ok && k < n; k++) ok = (uint8_t(s[i + k]) & 0xC0) == 0x80;
        if (!ok) return from_windows(s);
        i += n;
    }
    return std::string(s);
}
}  // namespace

std::string clean_title(std::string_view raw)
{
    std::string text = to_utf8(trim(raw));
    unescape(text);
    std::erase(text, '\r');
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::string_view t = text;
    const auto starts_with = [&](std::string_view p) { return t.size() >= p.size() && contains(t.substr(0, p.size()), p); };  // any case
    for (const std::string_view p : {"now on air:", "now playing:", "on air:"})
        if (starts_with(p)) t = trim(t.substr(p.size()));

    if (starts_with("<"))  // <RadioInfo>: Cidade FM, M80, Rádio Comercial
        return join(between(t, "<DB_DALET_ARTIST_NAME>", "<"), between(t, "<DB_DALET_TITLE_NAME>", "<"));
    if (starts_with("{\"")) return "";  // a server's JSON status
    if (starts_with("title=\"")) return contains(t, "song_spot=\"T\"") ? "" : extinf_title(t);
    // iHeartRadio: Artist - text="Song" song_spot="M" ... (T = promos and talk)
    if (const size_t at = t.find("- text=\""); at != t.npos)
        return contains(t, "song_spot=\"T\"") ? "" : join(t.substr(0, at), between(t, "text=\"", "\""));
    if (starts_with("song*")) {  // RDS: Song*title*artist*year*id
        const size_t a = t.find('*', 5), b = a == t.npos ? a : t.find('*', a + 1);
        if (b != t.npos) return join(t.substr(a + 1, b - a - 1), t.substr(5, a - 5));
    }
    if (const size_t at = t.find(" || "); at != t.npos) t = trim(t.substr(0, at));  // Hotmix: Artist - Song || 765 || S || id
    if (starts_with("\""))  // rbb: "Song" von Artist
        if (const size_t at = t.find("\" von "); at != t.npos) return join(t.substr(at + 6), t.substr(1, at - 1));
    if (std::none_of(t.begin(), t.end(), [](unsigned char c) { return c >= 0x80 || std::isalnum(c); })) return "";  // "_", "-"
    for (const std::string_view tail : {".mp3", " - 0:00"})  // a file name; Relax FM's missing length
        if (t.size() > tail.size() && contains(t.substr(t.size() - tail.size()), tail)) t = trim(t.substr(0, t.size() - tail.size()));
    if (const size_t dash = t.find(" - "); dash != t.npos)  // Artist - Song | show, next song or station
        if (const size_t bar = t.find(" | ", dash); bar != t.npos) t = trim(t.substr(0, bar));
    if (starts_with("unknown - ")) t = t.substr(8);
    if (starts_with("- ")) t = trim(t.substr(2));  // no artist
    if (t.find(" - ") == t.npos)
        if (const size_t at = t.find(" / "); at != t.npos && t.find(" / ", at + 3) == t.npos) return join(t.substr(0, at), t.substr(at + 3));
    return tilde_record(t);
}

namespace {
std::string_view raw_title(std::string_view meta)
{
    constexpr std::string_view key = "StreamTitle='";
    const size_t start = meta.find(key);
    if (start == std::string_view::npos) return {};
    meta.remove_prefix(start + key.size());
    // The title itself may contain apostrophes, so the end is the "';" that closes the field.
    size_t end = meta.find("';");
    if (end == std::string_view::npos) end = meta.rfind('\'');
    return meta.substr(0, end);
}
}  // namespace

std::string icy_stream_title(std::string_view meta) { return clean_title(raw_title(meta)); }

// Global's radios (Heart, Capital, Smooth, Classic FM...): track_info='<base64 MessagePack list: status, "@" = a time, type,
// id>' and UTC='20261222T091127.897', the moment of the record. Status H is what is on, with its start.
int global_elapsed_ms(std::string_view meta)
{
    const auto field = [&](std::string_view key) {
        const size_t at = meta.find(key);
        if (at == meta.npos) return std::string_view();
        const std::string_view v = meta.substr(at + key.size());
        return v.substr(0, v.find('\''));
    };
    const std::string_view info = field("track_info='"), utc = field("UTC='");
    if (info.empty() || utc.size() < 19 || utc[8] != 'T') return -1;
    std::string raw;
    uint32_t bits = 0;
    int have = 0;
    for (const char c : info) {
        const char *abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", *p = c ? strchr(abc, c) : nullptr;
        if (!p) break;
        bits = bits << 6 | uint32_t(p - abc), have += 6;
        if (have >= 8) have -= 8, raw += char(bits >> have);
    }
    constexpr std::string_view on("\xA6status\xA1H\xA1@\xD2", 12);  // then the start, 32 bits, epoch seconds
    const size_t at = raw.find(on);
    if (at == raw.npos || at + on.size() + 4 > raw.size()) return -1;
    uint32_t start = 0;
    for (size_t i = 0; i < 4; i++) start = start << 8 | uint8_t(raw[at + on.size() + i]);
    const auto num = [&](size_t from, size_t n) { return atoi(std::string(utc.substr(from, n)).c_str()); };
    const int y = num(0, 4) - (num(4, 2) <= 2), m = num(4, 2), d = num(6, 2);  // days since 1970 (Hinnant's civil calendar)
    const int64_t days = 365LL * y + y / 4 - y / 100 + y / 400 + (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1 - 719468;
    const int64_t ms = ((days * 24 + num(9, 2)) * 60 + num(11, 2)) * 60000 + num(13, 2) * 1000 + num(16, 3) - int64_t(start) * 1000;
    return ms >= 0 && ms < 3600000 ? int(ms) : -1;
}

int icy_elapsed_ms(std::string_view meta)
{
    if (const int ms = global_elapsed_ms(meta); ms >= 0) return ms;
    const std::vector<std::string_view> f = tilde_fields(raw_title(meta));
    if (f.size() != 11 || f[9].empty() || f[9].find_first_not_of("0123456789.") != std::string_view::npos) return -1;
    const double s = strtod(std::string(f[9]).c_str(), nullptr);  // "63.82", ".63"
    return s < 3600 ? int(s * 1000 + 0.5) : -1;
}

bool is_ogg_flac(const uint8_t *p, size_t n)
{
    // "OggS", then the BOS packet "\x7FFLAC" right after the segment table (27 bytes + p[26] lacing values).
    if (n < 27 || memcmp(p, "OggS", 4) != 0) return false;
    const size_t at = 27 + p[26];
    return n >= at + 5 && memcmp(p + at, "\x7F" "FLAC", 5) == 0;
}

void OggFlac::resync()
{
    have_ = 0, need_ = 27, left_ = 0, seg_ = 0, body_ = false;
    pkt_.clear();
}

bool OggFlac::feed(const uint8_t *p, size_t n, std::string &out, std::string *title)
{
    for (;;) {
        if (!body_) {  // the page header, then its segment table
            if (n == 0) return true;
            const size_t take = std::min(need_ - have_, n);
            memcpy(hdr_ + have_, p, take);
            have_ += take, p += take, n -= take;
            if (have_ < need_) return true;
            if (need_ == 27) {
                if (memcmp(hdr_, "OggS", 4) != 0) return false;  // ponytail: no resync inside a connection; it reconnects
                need_ += hdr_[26];
                if (need_ > 27) continue;
            }
            body_ = true, seg_ = 0;
            left_ = hdr_[26] ? hdr_[27] : 0;
        }
        const int segs = hdr_[26];
        while (seg_ < segs && left_ == 0) {  // a segment ended; under 255 bytes it ends the packet too
            if (hdr_[27 + seg_] < 255) packet_done(out, title);
            if (++seg_ < segs) left_ = hdr_[27 + seg_];
        }
        if (seg_ >= segs) {
            body_ = false, have_ = 0, need_ = 27;
            continue;
        }
        if (n == 0) return true;
        const size_t take = std::min(left_, n);
        pkt_.append(reinterpret_cast<const char *>(p), take);
        p += take, n -= take, left_ -= take;
    }
}

namespace {
uint32_t le32(const std::string &s, size_t at) { return uint8_t(s[at]) | uint8_t(s[at + 1]) << 8 | uint8_t(s[at + 2]) << 16 | uint32_t(uint8_t(s[at + 3])) << 24; }

// "ARTIST - TITLE" from a FLAC VORBIS_COMMENT block (4-byte block header first); "" if it has neither. Untrusted.
std::string comment_title(const std::string &b)
{
    std::string artist, title;
    size_t at = 4;
    if (at + 4 > b.size()) return {};
    const size_t vendor = le32(b, at);
    at += 4;
    if (b.size() - at < 4 || vendor > b.size() - at - 4) return {};  // not at + vendor: that wraps in 32 bits
    at += vendor;
    uint32_t count = le32(b, at);
    at += 4;
    for (; count > 0 && at + 4 <= b.size(); count--) {
        const size_t len = le32(b, at);
        at += 4;
        if (len > b.size() - at) break;
        const std::string_view kv(b.data() + at, len);
        at += len;
        const size_t eq = kv.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view key = kv.substr(0, eq), value = trim(kv.substr(eq + 1));
        if (key.size() == 6 && contains(key, "artist")) artist = value;
        else if (key.size() == 5 && contains(key, "title")) title = value;
    }
    return artist.empty() ? title : title.empty() ? artist : artist + " - " + title;
}
}  // namespace

void OggFlac::packet_done(std::string &out, std::string *title)
{
    const auto byte = [this](size_t i) { return uint8_t(pkt_[i]); };
    if (pkt_.size() >= 13 + 38 && byte(0) == 0x7F && pkt_.compare(1, 4, "FLAC") == 0 && pkt_.compare(9, 4, "fLaC") == 0) {
        // First header packet: 0x7F "FLAC", version (2), header count (2), "fLaC", STREAMINFO (4 + 34).
        if (!started_) {  // ponytail: later streams (a new song) are assumed to keep the format; their headers are dropped
            out += "fLaC";
            out += char(byte(13) | 0x80);  // STREAMINFO is the only metadata block the decoder gets
            out.append(pkt_, 14, 37);
            started_ = true;
        }
    } else if (!pkt_.empty() && byte(0) == 0xFF) {  // an audio frame (sync 0xFFF8 / 0xFFF9)
        if (started_) out += pkt_;
    } else if (!pkt_.empty() && (byte(0) & 0x7F) == 4 && title) {  // VORBIS_COMMENT
        if (std::string t = comment_title(pkt_); !t.empty()) *title = std::move(t);
    }
    pkt_.clear();
}

size_t IcyDemux::feed(uint8_t *buf, size_t n, std::string *meta, bool *got_meta)
{
    *got_meta = false;
    if (metaint_ == 0) return n;
    size_t out = 0;
    for (size_t i = 0; i < n;) {
        if (audio_left_ > 0) {
            const size_t take = std::min(audio_left_, n - i);
            memmove(buf + out, buf + i, take);
            out += take;
            i += take;
            audio_left_ -= take;
            want_len_ = audio_left_ == 0;
        } else if (want_len_) {
            meta_left_ = size_t(buf[i++]) * 16;
            want_len_ = false;
            meta_.clear();
            if (meta_left_ == 0) audio_left_ = metaint_;
        } else {
            const size_t take = std::min(meta_left_, n - i);
            meta_.append(reinterpret_cast<const char *>(buf + i), take);
            i += take;
            meta_left_ -= take;
            if (meta_left_ == 0) {
                meta_.resize(strnlen(meta_.c_str(), meta_.size()));  // blocks are NUL-padded
                *meta = meta_;
                *got_meta = true;
                audio_left_ = metaint_;
            }
        }
    }
    return out;
}

void analyze(const int16_t *pcm, size_t frames, int channels, int sample_rate, uint8_t *bands, uint8_t &vu_left,
             uint8_t &vu_right)
{
    if (channels < 1 || sample_rate <= 0 || frames == 0) return;
    // VU: RMS per channel over the whole block.
    // Integer sums: the S3 FPU is single precision only, double math here would be soft-float per sample.
    int64_t sum[2] = {0, 0};
    for (size_t i = 0; i < frames; i++)
        for (int c = 0; c < 2; c++) {
            const int32_t v = pcm[i * channels + std::min(c, channels - 1)];
            sum[c] += v * v;
        }
    // A full-scale sine has RMS 1/sqrt(2); scale so it reads 0 dB.
    vu_left = to_level(std::sqrt(double(sum[0]) / frames) * std::sqrt(2.0) / 32768.0);
    vu_right = to_level(std::sqrt(double(sum[1]) / frames) * std::sqrt(2.0) / 32768.0);
    if (frames < SPECTRUM_WINDOW) return;

    // Spectrum: Goertzel per band over a Hann-windowed mono mix. 16 bands x 512 samples is cheaper than an FFT.
    static float hann[SPECTRUM_WINDOW];
    static float mono[SPECTRUM_WINDOW];
    if (hann[1] == 0)
        for (size_t i = 0; i < SPECTRUM_WINDOW; i++) hann[i] = 0.5f - 0.5f * std::cos(2 * float(M_PI) * i / (SPECTRUM_WINDOW - 1));
    const int16_t *start = pcm + (frames - SPECTRUM_WINDOW) * channels;
    for (size_t i = 0; i < SPECTRUM_WINDOW; i++) {
        int32_t v = 0;
        for (int c = 0; c < channels; c++) v += start[i * channels + c];
        mono[i] = float(v) / channels * hann[i];
    }
    // Band centers 50 Hz .. 16 kHz, log spaced; Goertzel coefficients cached per sample rate (pow/cos are slow here).
    static int coeff_rate;
    static float coeff_of[app::SPECTRUM_BANDS];
    if (coeff_rate != sample_rate) {
        coeff_rate = sample_rate;
        for (int b = 0; b < app::SPECTRUM_BANDS; b++) {
            const double f = 50.0 * std::pow(16000.0 / 50.0, double(b) / (app::SPECTRUM_BANDS - 1));
            coeff_of[b] = f >= sample_rate / 2.0 ? NAN : float(2 * std::cos(2 * M_PI * f / sample_rate));
        }
    }
    for (int b = 0; b < app::SPECTRUM_BANDS; b++) {
        const float coeff = coeff_of[b];
        if (std::isnan(coeff)) {  // above Nyquist
            bands[b] = 0;
            continue;
        }
        float s1 = 0, s2 = 0;
        for (float x : mono) {
            const float s0 = x + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        // double: near coeff = 2 (lowest bands) the three terms almost cancel. 19 per call, cheap enough.
        const double power = std::max(0.0, double(s1) * s1 + double(s2) * s2 - double(coeff) * s1 * s2);
        // A full-scale sine through a Hann window peaks at amplitude N/4.
        bands[b] = to_level(std::sqrt(power) / (SPECTRUM_WINDOW / 4.0) / 32768.0);
    }
}

void waveform(const int16_t *stereo, size_t frames, int8_t *out, size_t points)
{
    if (points < 2 || frames < 2 * points) return;
    const auto mono = [stereo](size_t i) { return (int32_t(stereo[2 * i]) + stereo[2 * i + 1]) / 2; };
    const size_t span = std::min(frames / 2, SPECTRUM_WINDOW);  // frames shown; the first half is room to trigger
    size_t start = frames - span;
    for (size_t i = 1; i + span <= frames; i++)
        if (mono(i - 1) < 0 && mono(i) >= 0) {
            start = i;
            break;
        }
    for (size_t k = 0; k < points; k++) out[k] = int8_t(std::clamp<int32_t>(mono(start + k * span / points) >> 8, -128, 127));
}

// ------------------------------------------------------------------------------------------------ equalizer

void Equalizer::configure(int sample_rate, int preamp_db, const int *bands_db)
{
    preamp_ = std::pow(10.0f, preamp_db / 20.0f);
    active_ = preamp_db != 0;
    for (int i = 0; i < app::EQ_BANDS; i++) {
        Biquad &f = band_[i];
        const bool on = bands_db[i] != 0 && app::EQ_FREQS[i] < sample_rate * 0.45f;
        if (on && !f.on) f.z1[0] = f.z1[1] = f.z2[0] = f.z2[1] = 0;  // fresh band: no stale state
        f.on = on;
        active_ |= on;
        if (!on) continue;
        const float A = std::pow(10.0f, bands_db[i] / 40.0f), w0 = 2 * float(M_PI) * app::EQ_FREQS[i] / sample_rate;
        const float alpha = std::sin(w0) / (2 * app::EQ_Q), cw = std::cos(w0), a0 = 1 + alpha / A;
        f.b0 = (1 + alpha * A) / a0;
        f.b1 = -2 * cw / a0;
        f.b2 = (1 - alpha * A) / a0;
        f.a1 = f.b1;
        f.a2 = (1 - alpha / A) / a0;
    }
}

// ponytail: plain float biquads, ~10-20% of core 1 with all ten bands at 44.1 kHz. esp-dsp's dsps_biquad_f32_ae32 is
// the upgrade if decode + EQ ever starve the audio task.
void Equalizer::process(int16_t *stereo, size_t frames)
{
    if (!active_) return;
    for (size_t i = 0; i < frames * 2; i++) {
        const int ch = int(i & 1);
        float x = stereo[i] * preamp_;
        for (Biquad &f : band_) {  // transposed direct form II
            if (!f.on) continue;
            const float y = f.b0 * x + f.z1[ch];
            f.z1[ch] = f.b1 * x - f.a1 * y + f.z2[ch];
            f.z2[ch] = f.b2 * x - f.a2 * y;
            x = y;
        }
        // Clamp, then round half away from zero by hand: std::lround is a libm call, 88k times a second here.
        x = std::clamp(x, -32768.f, 32767.f);
        stereo[i] = int16_t(x + (x < 0 ? -0.5f : 0.5f));
    }
}

namespace {
float SINE[256];  // one cycle, filled on first use
constexpr float CHIME_DING = 1318.5f, CHIME_DONG = 1046.5f;
uint32_t phase_step(float hz, uint32_t rate) { return uint32_t(double(hz) * 4294967296.0 / rate); }
float sine(uint32_t phase) { return SINE[phase >> 24]; }
}  // namespace

void ToneGen::start(app::AlarmTone tone, uint32_t rate)
{
    if (SINE[64] == 0)
        for (int i = 0; i < 256; i++) SINE[i] = float(std::sin(i * 2 * M_PI / 256));
    tone_ = tone;
    rate_ = rate;
    frame_ = phase_ = phase2_ = 0;
    env_ = 0;
    switch (tone) {
    case app::AlarmTone::Classic:  // a pip every 200 ms (100 on), four of them, then quiet to the second
        period_ = rate;
        mark_[0] = rate / 5, mark_[1] = rate / 10, mark_[2] = rate * 7 / 10;
        step_ = phase_step(2000, rate);
        break;
    case app::AlarmTone::Chime:  // ding at 0, dong at 0.6 s, each struck and ringing out; again every 2.5 s
        period_ = rate * 5 / 2;
        mark_[0] = rate * 3 / 5;
        decay_ = float(std::exp(-3.0 / rate));
        break;
    case app::AlarmTone::Buzzer:
        period_ = rate;
        mark_[0] = rate / 2;
        step_ = phase_step(440, rate);
        break;
    case app::AlarmTone::None:
        period_ = rate;
        break;
    }
}

float ToneGen::next()
{
    float v = 0;
    switch (tone_) {
    case app::AlarmTone::Classic:
        if (frame_ < mark_[2] && frame_ % mark_[0] < mark_[1]) v = 0.37f * sine(phase_);
        phase_ += step_;
        break;
    case app::AlarmTone::Chime:
        if (frame_ == 0 || frame_ == mark_[0]) {  // strike: the note, its octave partial, full loudness
            const float hz = frame_ == 0 ? CHIME_DING : CHIME_DONG;
            step_ = phase_step(hz, rate_), step2_ = phase_step(2 * hz, rate_);
            phase_ = phase2_ = 0;
            env_ = 0.5f;
        }
        v = env_ * (0.8f * sine(phase_) + 0.2f * sine(phase2_));
        env_ *= decay_;
        phase_ += step_, phase2_ += step2_;
        break;
    case app::AlarmTone::Buzzer:  // a square is loud for its level: kept lower
        if (frame_ < mark_[0]) v = phase_ < 0x80000000u ? 0.25f : -0.25f;
        phase_ += step_;
        break;
    case app::AlarmTone::None:
        break;
    }
    if (++frame_ == period_) frame_ = 0;
    return v;
}

float alarm_ramp(uint32_t ms)
{
    const float start = app::ALARM_RAMP_START_PERCENT / 100.f;
    return std::min(1.f, start + (1 - start) * float(ms) / (app::ALARM_RAMP_S * 1000.f));
}

void Stretch::reset()
{
    if (in_.empty() && tail_.empty()) return;
    in_.clear();
    tail_.clear();
    frac_ = 0;
}

void Stretch::feed(const int16_t *stereo, size_t frames, int rate, int percent, std::vector<int16_t> &out)
{
    if (rate != rate_) reset();
    rate_ = rate;
    out.clear();
    in_.insert(in_.end(), stereo, stereo + frames * 2);
    const size_t seq = size_t(rate) * 40 / 1000, seek = size_t(rate) * 12 / 1000, lap = size_t(rate) * 8 / 1000;  // frames
    const size_t step = seq - lap, skip_max = step * size_t(percent) / 100 + 1, need = std::max(seek + seq, skip_max);
    const size_t have = in_.size() / 2;
    size_t at = 0;
    // How well the piece at frame `o` goes on from the tail: their correlation, normalized (every 4th frame: enough for this).
    const auto match = [&](size_t o) {
        float corr = 0, energy = 1;
        for (size_t i = 0; i < lap; i += 4) {
            const float a = float(tail_[2 * i] + tail_[2 * i + 1]), b = float(in_[2 * (o + i)] + in_[2 * (o + i) + 1]);
            corr += a * b, energy += b * b;
        }
        return corr * std::fabs(corr) / energy;
    };
    for (; have - at >= need;) {
        size_t from = at;
        if (!tail_.empty()) {
            float best = match(at);
            const auto look = [&](size_t lo, size_t hi, size_t by) {
                for (size_t o = lo; o < hi; o += by)
                    if (const float m = match(o); m > best) best = m, from = o;
            };
            look(at, at + seek, 4);
            look(from > at + 3 ? from - 3 : at, std::min(from + 4, at + seek), 1);
            for (size_t i = 0; i < lap; i++)
                for (size_t c = 0; c < 2; c++)
                    out.push_back(int16_t((tail_[2 * i + c] * int32_t(lap - i) + in_[2 * (from + i) + c] * int32_t(i)) / int32_t(lap)));
        } else
            out.insert(out.end(), in_.begin() + ptrdiff_t(2 * from), in_.begin() + ptrdiff_t(2 * (from + lap)));
        out.insert(out.end(), in_.begin() + ptrdiff_t(2 * (from + lap)), in_.begin() + ptrdiff_t(2 * (from + step)));
        tail_.assign(in_.begin() + ptrdiff_t(2 * (from + step)), in_.begin() + ptrdiff_t(2 * (from + seq)));
        const uint32_t skip = uint32_t(step) * uint32_t(percent) + frac_;
        at += skip / 100;
        frac_ = skip % 100;
    }
    in_.erase(in_.begin(), in_.begin() + ptrdiff_t(2 * at));
}

}  // namespace audio::detail
