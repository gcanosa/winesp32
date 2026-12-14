#pragma once
// User settings: one struct, saved as JSON on the SD card (editable on a PC) with a copy in NVS, so they
// survive the card being removed. Wi-Fi credentials are not here: esp_wifi keeps them in NVS itself.

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "app_config.h"

namespace settings {

enum class EncoderDial : uint8_t { Volume, Station };
enum class ClockSkin : uint8_t { Led, Lcd, Flip, Nixie, Weather, Analog, Ticker };  // Ticker needs news feeds
enum class SaverMode : uint8_t { Weather, Clock, Tour, Blank, Computer, Nasa, Vu, Art, Lyrics };  // Tour: cities, News (with feeds), Clock in turn; Blank: backlight off; Nasa: photo slideshow; Vu: the Player visualizer full screen; Art: the cover of what plays; Lyrics: its words, the cover when there are none
enum class LyricsTheme : uint8_t { Lcd, Amber, Cover, Neon, Blue, Paper, Random };  // the Lyrics screen; Cover: from the cover of what plays; Random: another with each song
enum class PlayMode : uint8_t { Once, Folder, Track };  // SD music repeat: stop after the last track, repeat the folder, repeat the track
enum class ComputerSaver : uint8_t { Maze, Pipes, Stars, Matrix, Random };  // SaverMode::Computer; Random picks one each time

struct Alarm {
    int hour = 7, minute = 0;
    uint8_t days = 0;          // bit 0 = Sunday .. bit 6 = Saturday; 0 = once (switches itself off after ringing)
    bool on = true;
    std::string label;         // the reminder text shown when it rings (up to app::REMINDER_MAX_LEN bytes)
    std::string station_name;  // what to play; empty = the tone
    std::string station_url;
    app::AlarmTone tone = app::AlarmTone::Classic;  // without a station, and over music already playing
    bool operator==(const Alarm &) const = default;
};

struct City {
    std::string name;
    std::string country;
    double lat = 0;
    double lon = 0;
    bool operator==(const City &) const = default;
};

struct NewsFeed {
    std::string name;  // shown on headlines; the feed's own title when added
    std::string url;
    bool enabled = true;  // false: kept in the list but not fetched, its headlines leave the News card
    bool operator==(const NewsFeed &) const = default;
};

struct Eq {
    bool on = false;
    int preamp = 0;                       // dB, +/-app::EQ_MAX_DB
    std::array<int, app::EQ_BANDS> bands{};  // dB at app::EQ_FREQS
    bool operator==(const Eq &) const = default;
};

struct EqCustom {  // a preset the user saved
    std::string name;
    int preamp = 0;
    std::array<int, app::EQ_BANDS> bands{};
    bool operator==(const EqCustom &) const = default;
};

struct Settings {
    // audio
    int volume = app::DEFAULT_VOLUME;
    int balance = 0;  // -100 (left only) .. 100 (right only), 0 = both; heard on the external output, the onboard speaker is mono
    app::AudioOutput audio_output = app::DEFAULT_AUDIO_OUTPUT;
    app::ChannelMode channel_mode = app::DEFAULT_CHANNEL_MODE;
    int ring_buffer_kb = int(app::STREAM_RING_BYTES / 1024);
    Eq eq;
    std::vector<EqCustom> eq_presets;  // at most app::EQ_CUSTOM_MAX, names unique (case-insensitive)
    // display / input
    int brightness = app::DEFAULT_BRIGHTNESS;
    EncoderDial encoder_dial = EncoderDial::Volume;
    std::string language = app::LANGUAGES[0].code;  // always one of app::LANGUAGES
    // clock
    std::string ntp_server = app::NTP_SERVER;
    std::string timezone;      // POSIX TZ string; "" = automatic (home city's UTC offset)
    ClockSkin clock_skin = ClockSkin::Nixie;
    bool clock_24h = true;
    std::array<int, 7> clock_palette{};  // per ClockSkin: color scheme, cycled by tapping the face
    int scroll_speed = 25;   // px/s of the scrolling "now playing" text (Player marquee, VU saver)
    int visualizer = 0;      // Player visualizer, cycled by tapping it: 0 spectrum, 1 oscilloscope, 2 LED VU meters, 3 off, 4 continuous spectrum, 5 needle VU meters
    std::vector<Alarm> alarms;  // at most app::MAX_ALARMS
    // weather + screensaver
    bool fahrenheit = false;
    int weather_refresh_min = app::DEFAULT_WEATHER_REFRESH_MIN;
    bool home_auto_ip = true;
    std::vector<City> cities;  // [0] is home; at most app::MAX_CITIES
    int screensaver_min = app::DEFAULT_SCREENSAVER_MIN;  // 0 = off
    int dim_min = 0;          // backlight down to app::DIM_BRIGHTNESS after this long idle (before / without a saver); 0 = never
    int display_off_min = 0;  // backlight off after this long idle, whatever is shown (saver or not); 0 = never
    bool screensaver_during_playback = app::DEFAULT_SCREENSAVER_DURING_PLAYBACK;
    bool screensaver_cycle = true;  // Weather mode: rotate through the cities
    int screensaver_cycle_s = app::DEFAULT_SCREENSAVER_CYCLE_S;
    SaverMode screensaver_mode = SaverMode::Weather;
    ComputerSaver screensaver_computer = ComputerSaver::Random;
    bool screen_lock = false;  // with a screen_pin: a touch or the knob must type it to leave the screensaver
    std::string screen_pin;    // 4 digits, kept while the lock is off; empty = none set
    // news
    bool news_enabled = true;          // false: nothing is fetched (feeds, podcast new-episode checks), what is cached stays
    std::vector<NewsFeed> news_feeds;  // at most app::NEWS_MAX_FEEDS
    int news_refresh_min = app::DEFAULT_NEWS_REFRESH_MIN;
    int news_max_items = app::DEFAULT_NEWS_MAX_ITEMS;
    bool news_mark_new = app::DEFAULT_NEWS_MARK_NEW;
    bool boot_chime = true;    // the arpeggio under the boot splash
    PlayMode play_mode = PlayMode::Once;
    bool shuffle = false;  // SD music: random order, every track once per round (Once: then stop; Folder: another round)
    bool news_slides = false;  // News card: one headline at a time, rotating, instead of the list
    LyricsTheme lyrics_theme = LyricsTheme::Lcd;
    bool lyrics_words = false;  // the line being sung fills word by word (a guess: only lines are timed), else it lights up whole
    int podcast_speed = 100;  // percent, one of app::PODCAST_SPEEDS
    // podcasts (Podcast Index API is free but needs a key pair)
    std::string podcast_index_key;
    std::string podcast_index_secret;

    bool operator==(const Settings &) const = default;
};

// JSON codec. from_json starts from defaults, ignores unknown keys and clamps out-of-range values, so an old,
// hand-edited or corrupt file always yields valid settings.
std::string to_json(const Settings &s);
Settings from_json(const char *json);

void init();     // load SD file, else the NVS copy, else defaults. Call after bsp::init() (SD mount).
Settings get();  // thread-safe copy
uint32_t revision();  // changes whenever the settings do: cache a copy of get() until it moves
void update(const std::function<void(Settings &)> &change);  // apply under lock, save SETTINGS_SAVE_DELAY_MS later
void flush();    // save now (before reboot / OTA)

}  // namespace settings
