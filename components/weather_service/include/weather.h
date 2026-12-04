#pragma once
// Weather for Home + up to 3 saved cities (settings.cities, [0] = Home) from Open-Meteo (no key), refreshed in
// the background every settings.weather_refresh_min; Home can come from IP geolocation (ipwho.is, ip-api.com).

#include <cstdint>
#include <string>
#include <vector>

#include "app_config.h"

namespace weather {

struct Day {
    char dow[4] = "";  // "TUE"
    int code = 0;      // WMO weather code
    float hi_c = 0, lo_c = 0;
};

struct Report {
    std::string name, country;
    bool home = false;
    bool valid = false;  // false until the first successful fetch
    float temp_c = 0, feels_c = 0, wind_kmh = 0;
    int humidity = 0, code = 0;
    bool day = true;
    std::string updated;  // local time of the observation at that city, "14:05"
    int utc_offset_s = 0; // that city's UTC offset now (DST included)
    Day days[app::FORECAST_DAYS];  // from tomorrow on
};

struct Place {
    std::string name, country, region;
    double lat = 0, lon = 0;
};

void init();             // starts the refresh timer; the first fetch runs once Wi-Fi is up
uint32_t revision();     // changes whenever reports() changes
std::vector<Report> reports();  // one per city, same order as settings.cities

void refresh();          // fetch now (net job)
void locate_home();      // IP geolocation now (net job), then refresh
// City list edits: update settings and refresh. In auto-IP mode slot 0 stays reserved for Home.
bool add_city(const Place &p);  // false if the list is full
void remove_city(int index);

std::vector<Place> search(const std::string &query, std::string *error);  // geocoding, blocking: call from a net job

}  // namespace weather
