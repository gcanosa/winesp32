#pragma once
// Winamp 2.x UI: Player and Weather cards in a tileview (swipe left/right), cities stacked vertically inside
// Weather, PL / POD / CFG submenus, idle screensaver and encoder handling.

#include <string>
#include <vector>

namespace ui {

struct DayForecast {
    char dow[4];  // "TUE"
    int code;     // WMO weather code
    float hi_c, lo_c;
};

struct CityWeather {
    std::string name, country;
    bool home = false;
    bool valid = false;  // false until the first successful fetch
    float temp_c = 0, feels_c = 0, wind_kmh = 0;
    int humidity = 0, code = 0;
    bool day = true;
    std::string updated;  // "14:05"
    DayForecast days[4] = {};
};

// Builds the UI and loads it. Call once with the LVGL lock held, after settings, Wi-Fi and audio are up.
void start();
// Replaces the weather cards (Home first). Any task: takes the LVGL lock itself.
void set_weather(const std::vector<CityWeather> &cities);
// Diagnostics screen (touch coordinates, encoder, colors, SD, heap, test stream). Call with the LVGL lock held.
void open_diagnostics();

}  // namespace ui
