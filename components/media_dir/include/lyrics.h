#pragma once
// Lyrics of what plays, from LRCLIB (free, no key; it is sent the artist and the title). Looked up only while something
// asks for view(): the Lyrics screen and the Lyrics screensaver. The last song's text stays in memory.
//
// Where in the song we are: a card file says so itself. A radio doesn't: the song starts when its title changes, give or
// take what the user corrected for that station; a song already on when the station was tuned in has no known place until
// the user taps the line being sung (sync_to).

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lyrics {

struct Text {
    struct Line {
        uint32_t ms;  // 0 when not synced
        uint32_t at;  // in `text`
    };
    bool synced = false;
    std::string text;         // the lines, each ended by a '\0' (one block: PSRAM, not one small string a line)
    std::vector<Line> lines;  // in time order; an empty line is a pause in the singing
    const char *line(int i) const { return text.c_str() + lines[size_t(i)].at; }
    int count() const { return int(lines.size()); }
};

enum class State : uint8_t { None, Loading, Missing, Ready };  // None: nothing that has lyrics (stopped, podcast, no song title)
struct View {
    State state = State::None;
    std::string artist, song;
    std::shared_ptr<const Text> text;  // State::Ready
    bool timed = false;                // synced, and where the song is is known: karaoke
    int ms = 0;                        // into the song, the correction and the head start (app::LYRICS_LEAD_MS) included; may be negative
    int offset_ms = 0;                 // the correction in use
    bool radio = false;
};

View view();              // any task, as often as wanted
void sync_to(int line);   // "this line is being sung now"
void nudge(int ms);       // > 0: the words come earlier. Only while timed.

namespace detail {  // pure, in media_logic.cpp
// "[01:02.50]Text" lines (several stamps on a line allowed, word stamps dropped). False without a stamped line.
bool parse_lrc(std::string_view lrc, Text &out);
bool parse_plain(std::string_view plain, Text &out);
// The song's name without what stations and files add: "(Remastered 2011)", "[Live]", "- Radio Edit", "feat. X".
std::string plain_name(std::string_view name);
// A card file's name: "03 - Artist - Song", "03. Artist - Song" and "01 Artist - Song" lose the number, "50 Cent - Song" doesn't.
std::pair<std::string, std::string> file_song(std::string_view name);
std::string get_url(const std::string &artist, const std::string &song, uint32_t duration_s);
std::string search_url(const std::string &artist, const std::string &song);
// The best entry of a get (one object) or a search (a list): the artist must match, timed lyrics first, then the nearest
// length (duration_s 0 = not known: the length most versions have). False when there is none.
bool parse_lrclib(const char *json, const std::string &artist, uint32_t duration_s, Text &out);
// StreamTheWorld stations: Triton's list of what a mount played. The name in a stream's address, "" for other hosts.
std::string triton_mount(std::string_view url);
std::string triton_url(const std::string &mount);
// When (epoch ms) `song` began, and its length; false when it isn't in the list.
bool parse_triton(std::string_view xml, const std::string &song, int64_t &start_ms, uint32_t &duration_s);
int line_at(const Text &t, int ms);               // -1 before the first one
float line_progress(const Text &t, int i, int ms);  // 0..1 of line i sung by then: a guess, only lines are timed
}  // namespace detail
}  // namespace lyrics
