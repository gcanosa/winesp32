#pragma once
// Pure media_dir logic (no ESP-IDF headers), host-tested by test/media_logic_test.cpp: JSON codecs, M3U, RSS and
// podcast directory results.

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "media.h"
#include "settings.h"

namespace media::detail {

// Card music: a playable file by its extension (any case), the name shown for it (no extension), and folder order
// (folders first, then names without case, runs of digits by value: "2 Song" before "10 Song").
bool is_music_file(std::string_view name);
std::string track_title(std::string_view name);  // accents composed, see compose_accents(); a path gives its file's title
// The queue (files picked by hand): card-relative paths, one per line in queue.txt. queue_path: "Sub/name" for a file in
// `folder` (absolute, under `root`), "" if the folder isn't on the card or the name has a '/'.
std::string queue_path(std::string_view root, std::string_view folder, std::string_view name);
std::string queue_to_text(const std::vector<std::string> &paths);
std::vector<std::string> queue_from_text(std::string_view text);  // skips empty lines, absolute or ".." paths, non-music
// A letter followed by a combining accent (U+0300 grave, 0301 acute, 0302 circumflex, 0303 tilde, 0308 diaeresis,
// 030A ring, 0327 cedilla) -> the one precomposed Latin-1 letter: names written on a Mac arrive decomposed, and the
// fonts have no glyphs for lone combining marks. Anything else is left as it is.
std::string compose_accents(std::string_view text);
void sort_folder(std::vector<DirEntry> &entries);
// The track to play when `track` of `count` has ended, or -1 to stop: the next one, then (Once) stop after the last,
// (Folder) back to the first, (Track) the same one.
int track_after_end(settings::PlayMode mode, int track, int count);
// Shuffle: marks `current` as played and returns a random track (from `rnd`) not yet played. Once all were: `wrap`
// starts a new round (never `current` twice in a row unless it is the only one), else -1 (stop). -1 for an empty list.
int shuffle_pick(std::vector<bool> &played, int current, uint32_t rnd, bool wrap);
// Where an uploaded file goes: root + "/" + folder + "/" + name, or "" when that would leave the card or isn't music.
// folder: "" (the root) or names joined by '/', none empty, "." or "..", and not the app's data folder.
std::string music_upload_path(std::string_view root, std::string_view folder, std::string_view name);

std::string stations_to_json(const std::vector<Station> &list);
std::vector<Station> stations_from_json(const char *json);  // [..] or {"stations":[..]}; skips entries without a URL
std::string podcasts_to_json(const std::vector<Podcast> &list);
std::vector<Podcast> podcasts_from_json(const char *json);

struct ResumeDb {
    std::map<std::string, uint32_t> positions;  // episode URL -> ms
    std::vector<HistoryItem> history;            // newest first
    std::vector<uint32_t> finished;              // url_hash() of episodes played to the end, oldest first (a few bytes each)
    bool operator==(const ResumeDb &) const = default;
};
uint32_t url_hash(std::string_view url);  // FNV-1a
std::string resume_to_json(const ResumeDb &db);
ResumeDb resume_from_json(const char *json);

// The song log (media.h): a song added on top, unless the station played it in the last app::SONG_REPEAT_S (then false).
// Over app::SONG_LOG_MAX songs, or as many kept ones, the oldest go.
bool log_song(std::string &log, int64_t at, std::string_view song, std::string_view station);
bool log_keep(std::string &log, int64_t at, bool on);  // false if there is no such song, or it is so already
void log_clear(std::string &log);                      // all but the kept ones
// A CSV cell: quoted, and text a spreadsheet would run as a formula (a title comes from a stranger) made plain.
std::string csv_cell(std::string_view text);

// Playlists. An item plays if its url is a stream (http/https) or a card-relative music file; clean_playlist_item trims it
// and says whether it does. The player holds a playlist as plain entries (media::tracks()): a card file as its path, a
// stream as "url\tname"; entry_stream_url gives a stream entry's URL ("" for a file), track_title its name.
bool is_stream_url(std::string_view url);
bool clean_playlist_item(PlaylistItem &item);
std::string playlist_entry(const PlaylistItem &item);
std::string_view entry_stream_url(std::string_view entry);
std::string playlists_to_json(const std::vector<Playlist> &lists);
std::vector<Playlist> playlists_from_json(const char *json, bool *valid = nullptr);  // [..] or {"playlists":[..]} (valid: found);
                                                                                    // drops items that can't play, caps sizes
std::string playlist_to_m3u(const Playlist &list);
Playlist playlist_from_m3u(std::string_view name, std::string_view text);  // "\\" paths fixed, items that can't play dropped

std::string to_m3u(const std::vector<Station> &list);
std::vector<Station> from_m3u(std::string_view text);  // #EXTINF names (and group-title as genre) when present

// RSS 2.0 podcast feed: channel title/author and the items that have an audio <enclosure>, newest first,
// at most max_episodes. False if it isn't a feed.
bool parse_rss(std::string_view xml, Feed &out, size_t max_episodes);

// The same, fed in pieces as a download arrives: a feed can be 3 MB and a block that size isn't always free, while this
// holds one item at a time plus the newest max_episodes. push() any chunking, reset() on a redirect, finish() once.
class RssReader {
public:
    explicit RssReader(size_t max_episodes) : max_(max_episodes) {}
    void push(std::string_view chunk);
    void reset() { *this = RssReader(max_); }
    bool finish(Feed &out);  // false if it wasn't a feed (no <channel>)

private:
    void add_item(std::string_view item);
    size_t max_;
    std::string buf_;
    bool channel_ = false, head_done_ = false;
    Feed feed_;
    std::vector<std::pair<int, Episode>> items_;  // date key, episode; the newest max_, newest first
};
uint32_t parse_duration(std::string_view s);         // "1:02:03", "62:03" or "3723" -> seconds
std::string short_date(std::string_view rfc822);     // "Tue, 12 Nov 2026 10:00:00 GMT" -> "12 Nov 2026"
int date_key(std::string_view rfc822);               // 20261112, 0 if unparseable (for ordering)
int64_t unix_time(std::string_view rfc822);          // "Tue, 12 Nov 2026 10:00:00 +0100" -> Unix seconds UTC (no time: midnight), 0 if unparseable

std::vector<Podcast> parse_search(Directory dir, const char *json);
std::string search_url(Directory dir, const std::string &query);  // without auth headers

// Cover art from the iTunes Search API (no key). cover_search_url: a song (or, podcast=true, a show) search for a free-text
// term. parse_cover: the first result's 100 px artwork URL whose artist/show name appears in the term ("" if none, so a
// jingle never gets a stranger's cover). cover_sized: that URL asked for px x px. split_title: "Artist - Song" -> both
// parts ("", whole) when there is no " - ".
std::string cover_search_url(const std::string &term, bool podcast);
std::string parse_cover(const char *json, std::string_view term);
std::string cover_sized(std::string_view url, int px);  // iTunes and Deezer artwork URLs (Deezer serves any size)
// Deezer (no key) as the second source for songs: the search URL, and the cover (px x px) of the first result whose artist
// is in the term, "" if none.
std::string clean_logo(std::string url);
// A logo that came as WebP (not decoded here): the same size as a baseline JPEG, ".../files/webp_185_185/uploads/x.jpeg"
// -> ".../files/image_185_185/uploads/x.jpeg" (rockfm.fm's CMS; its full-size original is a 1080 px progressive JPEG,
// too big to decode while playing). Or a Wikimedia thumbnail at 250 px: it answers 400 to sizes it doesn't list, like
// 1024 px. "" for any other URL.
std::string webp_original_url(std::string_view url);  // a logo URL as kept in the list: http(s), no spaces, at most app::LOGO_URL_MAX, else ""
// The site's icon from a favicon service (by the logo URL's host), 128 px when it has one: a last try when a logo URL
// is broken or not a picture (favicon.ico links that answer 404 or a web page). "" without a host.
std::string favicon_url(std::string_view logo_url);
// The last try for a logo nothing else gave: an image proxy (wsrv.nl) fetches it and sends a PNG of at most 192 x 192,
// for WebP, ICO, SVG or pictures too big to decode here. "" for a link that is already through it. logo_source: the
// original behind such a link (else the link itself), so its site's favicon is still asked for, not the proxy's.
std::string proxy_logo_url(std::string_view url);
std::string logo_source(std::string_view url);
std::string deezer_search_url(const std::string &term);
std::string parse_deezer_cover(const char *json, std::string_view term, int px);
// radio-browser's record of a stream URL, and the logo in it: the first favicon that is a short http(s) URL, "".
std::string radio_by_url_url(const std::string &stream_url);
std::string parse_radio_logo(const char *json);
Station parse_radio_record(const char *json);  // the same records as a station without URL: first name, its genre and country, that logo
// The logo of the record whose stream or playlist address is stream_url (http or https), among a name search's results.
std::string parse_radio_logo_for(const char *json, const std::string &stream_url);
std::string radio_by_name_url(const std::string &name);
std::string other_scheme(std::string_view url);  // http://x <-> https://x, "" for anything else
std::pair<std::string, std::string> split_title(std::string_view text);

// radio-browser.info: station query URL, and the results the decoder can play (MP3, AAC/AAC+, HLS; FLAC when asked),
// deduped by stream URL, in the order given, but the streams of one station together, the best first (FLAC last). Countries come with the number of working stations in each.
std::string radio_search_url(const StationQuery &q);
std::vector<Station> parse_radio_search(const char *json, bool flac = false);
// What tells one station's entries apart from another's: the name in lower case without codec, bitrate and punctuation.
std::string station_key(std::string_view name);
std::string radio_countries_url();
// SHOUTcast's directory: the endpoint path and form body for a query, and its playable results (MP3, AAC), most
// listeners first, at most app::RADIO_SEARCH_LIMIT, each with its tune-in playlist as URL.
std::pair<std::string, std::string> shoutcast_request(const StationQuery &q);
std::vector<Station> parse_shoutcast_search(const char *json);
std::vector<Country> parse_countries(const char *json);  // "The United States Of America" -> "United States Of America"

// The first index after `from` (wrapping around, `from` itself excluded) that isn't offline(i), or -1.
template <typename Offline> int next_working(int from, int count, Offline &&offline)
{
    for (int k = 1; k < count; k++)
        if (const int i = ((from + k) % count + count) % count; !offline(i)) return i;
    return -1;
}

}  // namespace media::detail
