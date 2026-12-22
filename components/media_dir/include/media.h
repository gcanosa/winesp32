#pragma once
// Stations, favorites, podcast subscriptions, resume positions and history (persisted as JSON on SD, LittleFS
// when there is no card), free podcast directories (iTunes, Podcast Index, Fyyd), radio-browser.info station search, RSS feeds, and "now playing":
// what next/prev/play act on in RADIO, PODCAST and MUSIC (files on the SD card) mode. Thread-safe; network calls
// block (run them as net jobs).

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace media {
namespace detail {
std::pair<std::string, std::string> split_title(std::string_view text);  // "Artist - Song"; media_logic.h
std::string webp_original_url(std::string_view url);  // a WebP logo's JPEG twin on some sites; media_logic.h
std::string favicon_url(std::string_view logo_url);   // the site's icon from a favicon service; media_logic.h
std::string proxy_logo_url(std::string_view url);    // the last try: an image proxy's PNG; media_logic.h
}

struct Station {
    std::string name, url, genre, country;
    bool favorite = false;
    bool temp = false;  // a Browse pick on trial: the next pick takes its place; FAV keeps it
    std::string logo = {};  // URL of its picture (radio-browser's favicon), "" = none known
    std::string quality = {};  // "AAC 320": directory results only, as listed there; not saved
    int lyrics_ms = 0;  // how far its title changes are from the songs' real start (lyrics.h), as the user corrected it
    int cue_ms = 0;     // how late its audio is against the song starts its network publishes, measured (lyrics.h); 0 = not yet
    bool operator==(const Station &) const = default;
};

struct Podcast {
    std::string title, author, feed_url, image;
    int since = 0;  // date key (20261204) of the day it was subscribed, 0 = not known yet: only newer episodes are "new"
    bool operator==(const Podcast &) const = default;
};

struct Episode {
    std::string title, url, date, guid;
    uint32_t duration_s = 0;
    int64_t published = 0;  // Unix seconds UTC, 0 if the feed gave no usable date
    bool operator==(const Episode &) const = default;
};

struct Feed {
    std::string title, author;
    std::vector<Episode> episodes;  // newest first, at most app::RSS_MAX_EPISODES
};

struct HistoryItem {
    std::string title, url, podcast;  // podcast is empty for radio
    int64_t at = 0;                   // unix time
    bool operator==(const HistoryItem &) const = default;
};

enum class Directory : uint8_t { ITunes, PodcastIndex, Fyyd };

struct DirEntry {  // in a card folder
    std::string name;
    bool folder = false;
    bool operator==(const DirEntry &) const = default;
};

void init();  // after storage::init() and settings::init()
uint32_t revision();  // changes whenever a list or "now playing" changes (cheap UI refresh check)

// ---- stations and favorites
std::vector<Station> stations();
void set_stations(std::vector<Station> list);  // add / edit / delete / reorder (web console)
void set_favorite(const std::string &url, bool on);
std::string export_m3u();
int import_m3u(const std::string &text);      // appends stations not already present; returns how many
int import_json(const std::string &text);     // same, from a stations.json export
std::string export_json();
int add_station(const Station &s);            // appends unless its URL is already listed; returns its index.
                                              // A temp one replaces the station already on trial, if any.
void remove_station(const std::string &url);
Station station(int index);                    // a copy; empty (no URL) when out of range
// Blocking (TLS), from a net job: radio-browser's favicon for a station already in the list (looked up by stream URL), ""
// when it has none or is not in the directory. *answered tells a real answer (even "none") from a network failure.
std::string find_station_logo(const std::string &stream_url, bool *answered);
void set_station_logo(const std::string &stream_url, const std::string &logo);  // saved with the list

// ---- station directory (radio-browser.info). Blocking (TLS): call from net jobs.
enum class StationOrder : uint8_t { Popular, Trending, Votes };
struct StationQuery {
    std::string name;     // part of the station name, "" = any
    std::string tag;      // genre tag (substring), "" = any
    std::string country;  // ISO 3166-1 code, "" = anywhere
    StationOrder order = StationOrder::Popular;
    bool shoutcast = false;  // SHOUTcast's directory instead: name, else genre, else its top list (no country or order)
    bool flac = false;       // radio-browser: FLAC streams too (~1.4 Mbps, need good Wi-Fi)
};
enum class StationSort : uint8_t { Default, Bitrate, Name };  // of results already here; Default = as find_stations gave them
std::vector<int> sorted_stations(const std::vector<Station> &list, StationSort by);  // indexes into list
struct Country {
    std::string name, code;
    int stations = 0;
};
std::vector<Station> find_stations(const StationQuery &q, std::string *error);  // playable codecs only, a station's best stream first
std::vector<Country> station_countries(std::string *error);                     // most stations first

// ---- podcasts
std::vector<Podcast> subscriptions();
void subscribe(const Podcast &p);
void unsubscribe(const std::string &feed_url);
bool subscribed(const std::string &feed_url);
// Blocking (TLS): call from a net job.
std::vector<Podcast> search(const std::string &query, Directory dir, std::string *error);

// Blocking, from a net job: the cover of a song ("Artist Song") or, podcast=true, of a show, as a JPEG URL of px x px
// (iTunes; for a song it asks Deezer when iTunes has nothing). A show subscribed from iTunes already has its artwork in
// `hint`. "" when nothing matches.
std::string cover_url(const std::string &term, bool podcast, int px, const std::string &hint = {});
bool fetch_feed(const std::string &feed_url, Feed &out, std::string *error);

// ---- resume positions and history
uint32_t resume_ms(const std::string &url);  // 0 = start from the beginning
std::vector<HistoryItem> history();          // newest first

// ---- now playing
enum class Mode : uint8_t { Radio, Podcast, Music };
struct Now {
    Mode mode = Mode::Radio;
    int station = -1;            // radio: index into stations()
    Podcast podcast;             // podcast mode
    Episode episode;
    int episode_index = -1;      // into the episode list it was started from
    std::string folder;          // music: the card folder the track was started from
    int track = -1;              // music: into tracks()
    std::string title, subtitle; // what the UI shows: station name + genre, episode + podcast title, or track + folder
    bool favorite = false;
    Station listed;              // a pasted URL: its radio-browser entry (name, logo...), url "" until found
};
Now now();
std::vector<Episode> episodes();  // the episode list the current episode was started from
void play_station(int index);
void play_url(const std::string &url);  // a pasted stream: radio mode, no station until FAV adds it
                                        // (named from radio-browser when listed there); one already in the list plays as that
bool station_offline(const std::string &url);  // failed to start this boot: lists show it red
void play_episode(const Podcast &p, const std::vector<Episode> &episodes, int index);  // resumes where it stopped
void play_history(const std::string &url);
void forget(const std::string &url);  // out of history, resume positions and the finished marks
void restore_history(const char *json);  // {"history": [...]} as saved in resume.json, replaces the list

bool finished(const std::string &episode_url);  // played to the end (and not listened to again since)

// Blocking, from a net job: peeks at the first 64 KB of a subscribed feed and adds the newest episodes published after
// the day the show was subscribed that have not been played. A show seen for the first time only gets its start day.
// False when the feed couldn't be read.
bool new_episodes(const Podcast &show, std::vector<Episode> &out);
void next();          // next station (radio) or next older episode (podcast)
void prev();
void play_pause();    // starts the current item if nothing is playing
void stop();          // saves the resume position first
void toggle_favorite();  // current station, or saves a pasted URL as a favorite station

// ---- songs heard on the radio: every "Artist - Song" that stayed on for app::SONG_LOG_AFTER_S, newest first. Kept as the
// text of songs.tsv ("unix time <tab> 1 if kept <tab> Artist - Song <tab> station" a line): a list of small strings would
// sit in internal RAM.
struct HeardSong {
    int64_t at = 0;  // also what names it
    bool kept = false;
    std::string_view song, station;  // into the text
};
std::string song_log();
void keep_song(int64_t at, bool on);  // a kept song stays when the log is full or cleared
void clear_songs();
template <typename F> void each_song(std::string_view log, F fn)
{
    while (!log.empty()) {
        std::string_view line = log.substr(0, log.find('\n')), part[4];
        log.remove_prefix(line.size() < log.size() ? line.size() + 1 : line.size());
        for (std::string_view &p : part) {
            p = line.substr(0, line.find('\t'));
            line.remove_prefix(p.size() < line.size() ? p.size() + 1 : line.size());
        }
        HeardSong s{0, part[1] == "1", part[2], part[3]};
        for (const char c : part[0])
            if (c >= '0' && c <= '9' && s.at < (int64_t(1) << 40)) s.at = s.at * 10 + (c - '0');
        if (s.at && !s.song.empty()) fn(s);
    }
}
std::string songs_csv();  // local time, artist, song, station, kept

void set_lyrics_offset(const std::string &stream_url, int ms);  // Station::lyrics_ms
void set_cue_lag(const std::string &stream_url, int ms);        // Station::cue_ms

// ---- podcast speed: settings.podcast_speed, one of app::PODCAST_SPEEDS
void set_podcast_speed(int percent);  // saved, and heard at once when an episode plays

// ---- playlists: named lists of streams and card files, edited in the Web Console, played like SD music (loop, shuffle,
// next/prev all work). A stream needs no card; a card file does. Kept in playlists.json with the other data files.
struct PlaylistItem {
    std::string url;   // an http(s) stream, or a card-relative music file ("Pop/Song.mp3")
    std::string name;  // the stream's name (a card file shows its file name)
    bool operator==(const PlaylistItem &) const = default;
};
struct Playlist {
    std::string name;
    std::vector<PlaylistItem> items;
    bool operator==(const Playlist &) const = default;
};
std::vector<Playlist> playlists();
std::string playlists_json();
bool set_playlists_json(const std::string &json);  // replaces them all (items that can't play dropped); false if it has no list array
void play_playlist(int list, int item);
std::string playlist_m3u(int list);               // "" if there is no such list
int import_playlist(const std::string &name, const std::string &m3u);  // a new list from an .m3u; its index, -1 if nothing in it plays
void remove_playlist(int list);
int playlist_from_queue();                        // the queue kept as "Queue N"; its index, -1 if it is empty or the lists are full

// ---- music on the SD card (app::SD_MOUNT and below)
// A folder's subfolders, then its playable files (MP3, AAC, M4A, OGG / Opus, FLAC), each in name order with numbers
// by value; hidden and system entries and the app's own data folder left out, at most app::MUSIC_MAX_ENTRIES. Empty
// when it can't be read (no card).
std::vector<DirEntry> list_folder(const std::string &path);
// Plays files[index] of folder (names, as list_folder gives them); next/prev and the end of a track move through files.
// subtitle: what the Player shows under the title ("" = the folder's name, "SD" for the card root).
void play_track(const std::string &folder, const std::vector<std::string> &files, int index, const std::string &subtitle = {});
// The queue: files picked by hand (long press in PL > Music), kept as card-relative paths and played in that order.
bool queue_toggle(const std::string &folder, const std::string &name);  // add or remove; true when it is queued now
bool queued(const std::string &folder, const std::string &name);
std::vector<std::string> queue();
void queue_remove(int index);
void queue_clear();
void play_queue(int index);
std::vector<std::string> tracks();  // the files the current track was started with
// How a card entry is shown: accents composed (Mac names are decomposed) and, for a file, no extension.
std::string display_name(const std::string &name, bool folder);
// Card path for an uploaded music file (folder "" = the root, "A/B" below it), "" if unsafe or not music.
std::string music_path(const std::string &folder, const std::string &name);

}  // namespace media
