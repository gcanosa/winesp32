// Settings <-> JSON. No ESP-IDF dependencies so it can be tested on the host (test/settings_json_test.cpp).
#include <algorithm>
#include <cctype>
#include <memory>

#include "cJSON.h"
#include "settings.h"

namespace settings {
namespace {

using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

int get_int(const cJSON *o, const char *key, int def, int lo, int hi)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? std::clamp(v->valueint, lo, hi) : def;
}
double get_num(const cJSON *o, const char *key, double def, double lo, double hi)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? std::clamp(v->valuedouble, lo, hi) : def;
}
bool get_bool(const cJSON *o, const char *key, bool def)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsBool(v) ? cJSON_IsTrue(v) : def;
}
std::string get_str(const cJSON *o, const char *key, const std::string &def)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : def;
}
// At most `max` bytes, cut at a character boundary.
std::string utf8_prefix(std::string s, size_t max)
{
    if (s.size() <= max) return s;
    while (max > 0 && (uint8_t(s[max]) & 0xC0) == 0x80) max--;
    return s.substr(0, max);
}
// Enums are stored as names so the file stays readable; an unknown name keeps the default.
template <typename E, size_t N>
E get_enum(const cJSON *o, const char *key, E def, const char *const (&names)[N])
{
    const std::string s = get_str(o, key, "");
    for (size_t i = 0; i < N; i++)
        if (s == names[i]) return E(i);
    return def;
}

constexpr const char *OUTPUT_NAMES[] = {"onboard", "external"};  // order = app::AudioOutput
constexpr const char *CHANNEL_NAMES[] = {"stereo", "mono"};      // order = app::ChannelMode
constexpr const char *DIAL_NAMES[] = {"volume", "station"};      // order = EncoderDial
constexpr const char *SKIN_NAMES[] = {"led", "lcd", "flip", "nixie", "weather", "analog", "ticker"};  // order = ClockSkin
constexpr const char *LYRICS_THEMES[] = {"lcd", "amber", "cover", "neon", "blue", "paper", "random"};  // order = LyricsTheme
constexpr const char *SAVER_NAMES[] = {"weather", "clock", "tour", "blank", "computer", "nasa", "vu", "art", "lyrics"}; // order = SaverMode
constexpr const char *PLAY_NAMES[] = {"once", "folder", "track"};  // order = PlayMode
constexpr const char *COMPUTER_NAMES[] = {"maze", "pipes", "stars", "matrix", "random"};  // order = ComputerSaver
constexpr const char *TONE_NAMES[] = {"classic", "chime", "buzzer", "none"};  // order = app::AlarmTone

}  // namespace

std::string to_json(const Settings &s)
{
    Json root(cJSON_CreateObject(), cJSON_Delete);
    cJSON *r = root.get();
    cJSON_AddNumberToObject(r, "volume", s.volume);
    cJSON_AddNumberToObject(r, "balance", s.balance);
    cJSON_AddStringToObject(r, "audio_output", OUTPUT_NAMES[int(s.audio_output)]);
    cJSON_AddStringToObject(r, "channel_mode", CHANNEL_NAMES[int(s.channel_mode)]);
    cJSON_AddNumberToObject(r, "ring_buffer_kb", s.ring_buffer_kb);
    cJSON_AddBoolToObject(r, "eq_on", s.eq.on);
    cJSON_AddNumberToObject(r, "eq_preamp", s.eq.preamp);
    cJSON *bands = cJSON_AddArrayToObject(r, "eq_bands");
    for (int b : s.eq.bands) cJSON_AddItemToArray(bands, cJSON_CreateNumber(b));
    cJSON *customs = cJSON_AddArrayToObject(r, "eq_presets");
    for (const EqCustom &c : s.eq_presets) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", c.name.c_str());
        cJSON_AddNumberToObject(o, "preamp", c.preamp);
        cJSON *b = cJSON_AddArrayToObject(o, "bands");
        for (int v : c.bands) cJSON_AddItemToArray(b, cJSON_CreateNumber(v));
        cJSON_AddItemToArray(customs, o);
    }
    cJSON_AddNumberToObject(r, "brightness", s.brightness);
    cJSON_AddStringToObject(r, "encoder_dial", DIAL_NAMES[int(s.encoder_dial)]);
    cJSON_AddStringToObject(r, "language", s.language.c_str());
    cJSON_AddStringToObject(r, "ntp_server", s.ntp_server.c_str());
    cJSON_AddStringToObject(r, "timezone", s.timezone.c_str());
    cJSON_AddStringToObject(r, "clock_skin", SKIN_NAMES[int(s.clock_skin)]);
    cJSON_AddBoolToObject(r, "clock_24h", s.clock_24h);
    cJSON *pal = cJSON_AddArrayToObject(r, "clock_palettes");
    for (int p : s.clock_palette) cJSON_AddItemToArray(pal, cJSON_CreateNumber(p));
    cJSON_AddNumberToObject(r, "visualizer", s.visualizer);
    cJSON_AddNumberToObject(r, "scroll_speed", s.scroll_speed);
    cJSON *alarms = cJSON_AddArrayToObject(r, "alarms");
    for (const Alarm &a : s.alarms) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "hour", a.hour);
        cJSON_AddNumberToObject(o, "minute", a.minute);
        cJSON_AddNumberToObject(o, "days", a.days);
        cJSON_AddBoolToObject(o, "on", a.on);
        cJSON_AddStringToObject(o, "label", a.label.c_str());
        cJSON_AddStringToObject(o, "station_name", a.station_name.c_str());
        cJSON_AddStringToObject(o, "station_url", a.station_url.c_str());
        cJSON_AddStringToObject(o, "tone", TONE_NAMES[int(a.tone)]);
        cJSON_AddItemToArray(alarms, o);
    }
    cJSON_AddBoolToObject(r, "fahrenheit", s.fahrenheit);
    cJSON_AddNumberToObject(r, "weather_refresh_min", s.weather_refresh_min);
    cJSON_AddBoolToObject(r, "home_auto_ip", s.home_auto_ip);
    cJSON *cities = cJSON_AddArrayToObject(r, "cities");
    for (const City &c : s.cities) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", c.name.c_str());
        cJSON_AddStringToObject(o, "country", c.country.c_str());
        cJSON_AddNumberToObject(o, "lat", c.lat);
        cJSON_AddNumberToObject(o, "lon", c.lon);
        cJSON_AddItemToArray(cities, o);
    }
    cJSON_AddNumberToObject(r, "screensaver_min", s.screensaver_min);
    cJSON_AddNumberToObject(r, "dim_min", s.dim_min);
    cJSON_AddNumberToObject(r, "display_off_min", s.display_off_min);
    cJSON_AddBoolToObject(r, "screensaver_during_playback", s.screensaver_during_playback);
    cJSON_AddBoolToObject(r, "screensaver_cycle", s.screensaver_cycle);
    cJSON_AddNumberToObject(r, "screensaver_cycle_s", s.screensaver_cycle_s);
    cJSON_AddStringToObject(r, "screensaver_mode", SAVER_NAMES[int(s.screensaver_mode)]);
    cJSON_AddStringToObject(r, "screensaver_computer", COMPUTER_NAMES[int(s.screensaver_computer)]);
    cJSON_AddBoolToObject(r, "screen_lock", s.screen_lock);
    cJSON_AddStringToObject(r, "screen_pin", s.screen_pin.c_str());
    cJSON *feeds = cJSON_AddArrayToObject(r, "news_feeds");
    for (const NewsFeed &f : s.news_feeds) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", f.name.c_str());
        cJSON_AddStringToObject(o, "url", f.url.c_str());
        cJSON_AddBoolToObject(o, "enabled", f.enabled);
        cJSON_AddItemToArray(feeds, o);
    }
    cJSON_AddBoolToObject(r, "news_enabled", s.news_enabled);
    cJSON_AddNumberToObject(r, "news_refresh_min", s.news_refresh_min);
    cJSON_AddNumberToObject(r, "news_max_items", s.news_max_items);
    cJSON_AddBoolToObject(r, "news_mark_new", s.news_mark_new);
    cJSON_AddBoolToObject(r, "news_slides", s.news_slides);
    cJSON_AddBoolToObject(r, "boot_chime", s.boot_chime);
    cJSON_AddStringToObject(r, "play_mode", PLAY_NAMES[int(s.play_mode)]);
    cJSON_AddBoolToObject(r, "shuffle", s.shuffle);
    cJSON_AddStringToObject(r, "lyrics_theme", LYRICS_THEMES[int(s.lyrics_theme)]);
    cJSON_AddBoolToObject(r, "lyrics_words", s.lyrics_words);
    cJSON_AddNumberToObject(r, "podcast_speed", s.podcast_speed);
    cJSON_AddStringToObject(r, "podcast_index_key", s.podcast_index_key.c_str());
    cJSON_AddStringToObject(r, "podcast_index_secret", s.podcast_index_secret.c_str());

    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_Print(r), cJSON_free);
    return text ? text.get() : "{}";
}

Settings from_json(const char *json)
{
    const Settings d;
    Json root(json ? cJSON_Parse(json) : nullptr, cJSON_Delete);
    const cJSON *r = root.get();
    if (!cJSON_IsObject(r)) return d;

    Settings s;
    s.volume = get_int(r, "volume", d.volume, 0, app::MAX_VOLUME);
    s.balance = get_int(r, "balance", d.balance, -100, 100);
    s.audio_output = get_enum(r, "audio_output", d.audio_output, OUTPUT_NAMES);
    s.channel_mode = get_enum(r, "channel_mode", d.channel_mode, CHANNEL_NAMES);
    s.ring_buffer_kb = get_int(r, "ring_buffer_kb", d.ring_buffer_kb, 256, 1024);
    s.eq.on = get_bool(r, "eq_on", d.eq.on);
    s.eq.preamp = get_int(r, "eq_preamp", 0, -app::EQ_MAX_DB, app::EQ_MAX_DB);
    const cJSON *band = nullptr;
    size_t i = 0;
    cJSON_ArrayForEach(band, cJSON_GetObjectItemCaseSensitive(r, "eq_bands"))
    {
        if (i == s.eq.bands.size()) break;
        s.eq.bands[i++] = cJSON_IsNumber(band) ? std::clamp(band->valueint, -app::EQ_MAX_DB, app::EQ_MAX_DB) : 0;
    }
    const cJSON *cp = nullptr;
    cJSON_ArrayForEach(cp, cJSON_GetObjectItemCaseSensitive(r, "eq_presets"))
    {
        if (int(s.eq_presets.size()) == app::EQ_CUSTOM_MAX) break;
        EqCustom c;
        c.name = utf8_prefix(get_str(cp, "name", ""), app::EQ_CUSTOM_NAME_MAX - 1);
        const bool dup = std::any_of(s.eq_presets.begin(), s.eq_presets.end(), [&](const EqCustom &o) {
            return std::equal(o.name.begin(), o.name.end(), c.name.begin(), c.name.end(), [](char a, char b) { return tolower(a) == tolower(b); });
        });
        if (c.name.empty() || dup) continue;
        c.preamp = get_int(cp, "preamp", 0, -app::EQ_MAX_DB, app::EQ_MAX_DB);
        size_t k = 0;
        const cJSON *v = nullptr;
        cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(cp, "bands"))
        {
            if (k == c.bands.size()) break;
            c.bands[k++] = cJSON_IsNumber(v) ? std::clamp(v->valueint, -app::EQ_MAX_DB, app::EQ_MAX_DB) : 0;
        }
        s.eq_presets.push_back(std::move(c));
    }
    s.brightness = get_int(r, "brightness", d.brightness, 0, 100);
    s.encoder_dial = get_enum(r, "encoder_dial", d.encoder_dial, DIAL_NAMES);
    const std::string lang = get_str(r, "language", d.language);
    for (const app::Language &l : app::LANGUAGES)
        if (lang == l.code) s.language = lang;
    s.ntp_server = get_str(r, "ntp_server", d.ntp_server);
    if (s.ntp_server.empty() || s.ntp_server.size() > 63) s.ntp_server = d.ntp_server;
    s.timezone = get_str(r, "timezone", d.timezone);
    if (s.timezone.size() > 63) s.timezone = d.timezone;
    s.clock_skin = get_enum(r, "clock_skin", d.clock_skin, SKIN_NAMES);
    s.clock_24h = get_bool(r, "clock_24h", d.clock_24h);
    s.clock_palette[int(ClockSkin::Ticker)] = get_int(r, "ticker_palette", 0, 0, 15);  // before clock_palettes existed
    size_t pi = 0;
    const cJSON *pal;
    cJSON_ArrayForEach(pal, cJSON_GetObjectItemCaseSensitive(r, "clock_palettes"))
    {
        if (pi == s.clock_palette.size()) break;
        s.clock_palette[pi++] = cJSON_IsNumber(pal) ? std::clamp(pal->valueint, 0, 15) : 0;
    }
    s.visualizer = get_int(r, "visualizer", 0, 0, 5);
    s.scroll_speed = get_int(r, "scroll_speed", d.scroll_speed, 5, 100);
    const cJSON *a;
    cJSON_ArrayForEach(a, cJSON_GetObjectItemCaseSensitive(r, "alarms"))
    {
        if (s.alarms.size() == size_t(app::MAX_ALARMS)) break;
        s.alarms.push_back({get_int(a, "hour", 7, 0, 23), get_int(a, "minute", 0, 0, 59), uint8_t(get_int(a, "days", 0, 0, 127)),
                            get_bool(a, "on", true), utf8_prefix(get_str(a, "label", ""), app::REMINDER_MAX_LEN), get_str(a, "station_name", ""), get_str(a, "station_url", ""),
                            get_enum(a, "tone", app::AlarmTone::Classic, TONE_NAMES)});
    }
    s.fahrenheit = get_bool(r, "fahrenheit", d.fahrenheit);
    s.weather_refresh_min = get_int(r, "weather_refresh_min", d.weather_refresh_min, 30, 60);
    s.home_auto_ip = get_bool(r, "home_auto_ip", d.home_auto_ip);
    const cJSON *c;
    cJSON_ArrayForEach(c, cJSON_GetObjectItemCaseSensitive(r, "cities"))
    {
        if (s.cities.size() == size_t(app::MAX_CITIES)) break;
        City city{get_str(c, "name", ""), get_str(c, "country", ""), get_num(c, "lat", 0, -90, 90), get_num(c, "lon", 0, -180, 180)};
        if (!city.name.empty()) s.cities.push_back(std::move(city));
    }
    s.screensaver_min = get_int(r, "screensaver_min", d.screensaver_min, 0, 240);
    s.dim_min = get_int(r, "dim_min", d.dim_min, 0, 240);
    s.display_off_min = get_int(r, "display_off_min", d.display_off_min, 0, 1440);
    s.screensaver_during_playback = get_bool(r, "screensaver_during_playback", d.screensaver_during_playback);
    s.screensaver_cycle = get_bool(r, "screensaver_cycle", d.screensaver_cycle);
    s.screensaver_cycle_s = get_int(r, "screensaver_cycle_s", d.screensaver_cycle_s, 10, 3600);
    s.screensaver_mode = get_enum(r, "screensaver_mode", d.screensaver_mode, SAVER_NAMES);
    s.screensaver_computer = get_enum(r, "screensaver_computer", d.screensaver_computer, COMPUTER_NAMES);
    s.screen_lock = get_bool(r, "screen_lock", d.screen_lock);
    s.screen_pin = get_str(r, "screen_pin", "");
    if (s.screen_pin.size() != 4 || s.screen_pin.find_first_not_of("0123456789") != std::string::npos) s.screen_pin.clear();
    cJSON_ArrayForEach(c, cJSON_GetObjectItemCaseSensitive(r, "news_feeds"))
    {
        if (s.news_feeds.size() == size_t(app::NEWS_MAX_FEEDS)) break;
        NewsFeed f{get_str(c, "name", ""), get_str(c, "url", ""), get_bool(c, "enabled", true)};
        if (!f.url.empty()) s.news_feeds.push_back(std::move(f));
    }
    s.news_enabled = get_bool(r, "news_enabled", d.news_enabled);
    s.news_refresh_min = get_int(r, "news_refresh_min", d.news_refresh_min, 15, 120);
    s.news_max_items = get_int(r, "news_max_items", d.news_max_items, 10, 50);
    s.news_mark_new = get_bool(r, "news_mark_new", d.news_mark_new);
    s.news_slides = get_bool(r, "news_slides", d.news_slides);
    s.boot_chime = get_bool(r, "boot_chime", d.boot_chime);
    s.play_mode = get_enum(r, "play_mode", d.play_mode, PLAY_NAMES);
    s.shuffle = get_bool(r, "shuffle", d.shuffle);
    s.lyrics_theme = get_enum(r, "lyrics_theme", d.lyrics_theme, LYRICS_THEMES);
    s.lyrics_words = get_bool(r, "lyrics_words", d.lyrics_words);
    const int speed = get_int(r, "podcast_speed", d.podcast_speed, 0, 1000);
    for (const int p : app::PODCAST_SPEEDS)
        if (speed == p) s.podcast_speed = speed;
    s.podcast_index_key = get_str(r, "podcast_index_key", d.podcast_index_key);
    s.podcast_index_secret = get_str(r, "podcast_index_secret", d.podcast_index_secret);
    return s;
}

}  // namespace settings
