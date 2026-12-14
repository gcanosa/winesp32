// Host check for the settings JSON codec. Run from the repo root (after one `idf.py build` fetched cJSON):
//   cc -c managed_components/espressif__cjson/cJSON/cJSON.c -o /tmp/cJSON.o && \
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/app_core/include -Imanaged_components/espressif__cjson/cJSON \
//       components/app_core/test/settings_json_test.cpp components/app_core/settings_json.cpp /tmp/cJSON.o \
//       -o /tmp/settings_json_test && /tmp/settings_json_test
#include <cassert>
#include <cstdio>

#include "settings.h"

int main()
{
    using namespace settings;
    const Settings d;
    assert(from_json(nullptr) == d);
    assert(from_json("not json {") == d);
    assert(from_json("[1,2]") == d);

    Settings s;
    s.volume = 33;
    s.balance = -35;
    s.fahrenheit = true;
    s.audio_output = app::AudioOutput::ExternalI2S;
    s.encoder_dial = EncoderDial::Station;
    s.language = "es";
    s.timezone = "CET-1CEST,M3.5.0,M10.5.0/3";
    s.clock_skin = ClockSkin::Ticker;
    s.clock_palette = {1, 0, 2, 3, 0, 1, 7};
    s.screensaver_mode = SaverMode::Computer;
    s.podcast_speed = 150;
    s.lyrics_words = true;
    s.lyrics_theme = LyricsTheme::Neon;
    s.screensaver_computer = ComputerSaver::Pipes;
    s.screensaver_cycle_s = 60;
    s.display_off_min = 60;
    s.dim_min = 2;
    s.screen_lock = true;
    s.screen_pin = "0420";
    s.alarms = {{6, 45, 0b0111110, true, "Work", "Groove Salad", "http://x/gs"}, {9, 0, 0, false, "", "", "", app::AlarmTone::Buzzer}};
    s.cities = {{"London", "GB", 51.5072, -0.1276}, {"Tokyo", "JP", 35.6895, 139.6917}};
    s.podcast_index_key = "key \"with\" quotes";
    s.news_feeds = {{"BBC News", "https://feeds.bbci.co.uk/news/rss.xml"}, {"Caf\xC3\xA9", "https://example.org/atom", false}};
    s.news_enabled = false;
    s.news_refresh_min = 60;
    s.news_mark_new = false;
    s.news_slides = true;
    s.boot_chime = false;
    s.play_mode = settings::PlayMode::Track;
    s.shuffle = true;
    s.eq = {true, -3, {5, 3, -2, -4, -1, 2, 5, 6, 6, -12}};
    assert(from_json(to_json(s).c_str()) == s);

    // Out-of-range values clamp, extra cities are dropped, unknown enum names and keys are ignored.
    const Settings c = from_json(R"({"volume": 250, "brightness": -3, "audio_output": "bogus", "unknown": 1,
        "cities": [{"name": "a"}, {"name": ""}, {"name": "b", "lat": 123}, {"name": "c"}, {"name": "d"}, {"name": "e"}]})");
    assert(from_json(R"({"language": "xx"})").language == "en");
    assert(from_json(R"({"screen_pin": "12a4"})").screen_pin.empty() && from_json(R"({"screen_pin": "12345"})").screen_pin.empty());
    const Settings al = from_json(R"({"ntp_server": "", "clock_skin": "?", "alarms": [{"hour": 30, "minute": -1, "days": 999}]})");
    assert(al.ntp_server == app::NTP_SERVER && al.clock_skin == d.clock_skin);
    // A long reminder is cut to REMINDER_MAX_LEN bytes, never inside a character (here a 2-byte "é" at the edge).
    const std::string text = std::string(size_t(app::REMINDER_MAX_LEN) - 1, 'a') + "\xC3\xA9";
    const Settings rem = from_json((R"({"alarms": [{"label": ")" + text + R"(", "tone": "none"}]})").c_str());
    assert(rem.alarms[0].label == text.substr(0, size_t(app::REMINDER_MAX_LEN) - 1) && rem.alarms[0].tone == app::AlarmTone::None);
    assert(al.alarms.size() == 1 && al.alarms[0].hour == 23 && al.alarms[0].minute == 0 && al.alarms[0].days == 127 && al.alarms[0].on);
    assert(c.volume == app::MAX_VOLUME && c.brightness == 5 && c.audio_output == d.audio_output);
    assert(c.cities.size() == 4 && c.cities[1].name == "b" && c.cities[1].lat == 90 && c.cities[3].name == "d");
    const Settings n = from_json(R"({"news_refresh_min": 1, "news_max_items": 999, "news_feeds": [{"name": "no url"},
        {"url": "u1"}, {"url": "u2"}, {"url": "u3"}, {"url": "u4"}, {"url": "u5"}, {"url": "u6"}, {"url": "u7"}, {"url": "u8"}, {"url": "u9"}]})");
    assert(n.news_refresh_min == 15 && n.news_max_items == 50 && n.news_mark_new == d.news_mark_new);
    assert(int(n.news_feeds.size()) == app::NEWS_MAX_FEEDS && n.news_feeds[0].url == "u1");

    assert(from_json(R"({"balance": -900})").balance == -100 && from_json(R"({"balance": 101})").balance == 100);
    const Settings e = from_json(R"({"eq_on": true, "eq_preamp": 40, "eq_bands": [20, -20, "x", 4]})");
    assert(e.eq.on && e.eq.preamp == 12 && e.eq.bands[0] == 12 && e.eq.bands[1] == -12 && e.eq.bands[2] == 0);
    assert(e.eq.bands[3] == 4 && e.eq.bands[9] == 0);

    const Settings cu = from_json(R"({"eq_presets": [{"name": "Mine", "preamp": -30, "bands": [3, 99, "x"]}, {"name": "MINE"}, {"name": ""}, {"preamp": 1}]})");
    assert(cu.eq_presets.size() == 1 && cu.eq_presets[0].name == "Mine" && cu.eq_presets[0].preamp == -12);
    assert(cu.eq_presets[0].bands[0] == 3 && cu.eq_presets[0].bands[1] == 12 && cu.eq_presets[0].bands[2] == 0);
    assert(from_json(to_json(cu).c_str()).eq_presets == cu.eq_presets);  // survives a save and load

    assert(from_json(R"({"ticker_palette": 5})").clock_palette[int(ClockSkin::Ticker)] == 5);  // older settings file
    const Settings pal = from_json(R"({"clock_palettes": [2, 99, -1, "x"]})");
    assert(pal.clock_palette[0] == 2 && pal.clock_palette[1] == 15 && pal.clock_palette[2] == 0 && pal.clock_palette[3] == 0);

    std::puts("settings_json: OK");
}
