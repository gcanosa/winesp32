#pragma once
// Pure weather_service parsing (no ESP-IDF headers), host-tested by test/weather_logic_test.cpp.

#include <string>
#include <vector>

#include "weather.h"

namespace weather::detail {

bool parse_forecast(const char *json, Report &r);       // fills the measurements, keeps name/country/home
std::vector<Place> parse_places(const char *json);      // Open-Meteo geocoding results
bool parse_ip_location(const char *json, Place &out);   // ipwho.is or ip-api.com
const char *day_of_week(int y, int m, int d);           // "MON".."SUN"
std::string forecast_url(double lat, double lon);
std::string geocoding_url(const std::string &query, const std::string &lang = "en");  // lang: names in results

}  // namespace weather::detail
