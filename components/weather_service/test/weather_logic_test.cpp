// Host check for weather_service parsing. Run from the repo root (after one `idf.py build` fetched cJSON):
//   cc -c managed_components/espressif__cjson/cJSON/cJSON.c -o /tmp/cJSON.o && \
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/weather_service -Icomponents/weather_service/include \
//       -Imanaged_components/espressif__cjson/cJSON components/weather_service/test/weather_logic_test.cpp \
//       components/weather_service/weather_logic.cpp /tmp/cJSON.o -o /tmp/weather_logic_test && /tmp/weather_logic_test
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "weather_logic.h"

using namespace weather;
using namespace weather::detail;

int main()
{
    assert(!strcmp(day_of_week(2026, 12, 3), "THU") && !strcmp(day_of_week(2024, 2, 29), "THU") && !strcmp(day_of_week(2000, 1, 1), "SAT"));

    // Shape of a real Open-Meteo answer (Berlin).
    const char *fc = R"({"latitude":52.5,"utc_offset_seconds":3600,"current":{"time":"2026-12-03T21:45","interval":900,"temperature_2m":2.6,
        "apparent_temperature":0.2,"relative_humidity_2m":97,"wind_speed_10m":4.4,"weather_code":45,"is_day":0},
        "daily":{"time":["2026-12-03","2026-12-04","2026-12-05","2026-12-06","2026-12-07"],"weather_code":[61,51,45,45,3],
        "temperature_2m_max":[6.5,2.8,3.2,0.5,2.0],"temperature_2m_min":[2.1,1.1,0.5,-0.8,-0.7]}})";
    Report r;
    r.name = "Berlin";
    assert(parse_forecast(fc, r) && r.valid && r.name == "Berlin");
    assert(std::fabs(r.temp_c - 2.6f) < 1e-4 && std::fabs(r.feels_c - 0.2f) < 1e-4 && r.humidity == 97 && r.code == 45 && !r.day);
    assert(r.updated == "21:45" && r.utc_offset_s == 3600);
    assert(!strcmp(r.days[0].dow, "FRI") && r.days[0].code == 51 && std::fabs(r.days[3].lo_c + 0.7f) < 1e-4 && !strcmp(r.days[3].dow, "MON"));
    Report bad;
    assert(!parse_forecast(R"({"error":true,"reason":"x"})", bad) && !bad.valid && !parse_forecast(nullptr, bad));

    const auto places = parse_places(R"({"results":[{"name":"Buenos Aires","latitude":-34.61,"longitude":-58.37,
        "country_code":"AR","country":"Argentina","admin1":"Buenos Aires F.D."},{"name":"no coords"}]})");
    assert(places.size() == 1 && places[0].country == "AR" && places[0].region == "Buenos Aires F.D." && places[0].lat < -34);
    assert(parse_places(R"({"generationtime_ms":0.1})").empty());

    Place p;
    assert(parse_ip_location(R"({"success":true,"city":"Lyon","country_code":"FR","region":"ARA","latitude":45.76,"longitude":4.83})", p) && p.name == "Lyon");
    assert(parse_ip_location(R"({"status":"success","city":"Porto","countryCode":"PT","lat":41.15,"lon":-8.61})", p) && p.country == "PT" && p.lon < -8);
    assert(!parse_ip_location(R"({"success":false,"message":"limit"})", p));
    assert(geocoding_url("São Paulo").find("name=S%C3%A3o%20Paulo") != std::string::npos);
    assert(geocoding_url("x", "es").find("language=es&") != std::string::npos);
    assert(forecast_url(52.52, 13.41).find("latitude=52.5200&longitude=13.4100") != std::string::npos);
    puts("weather_logic: OK");
}
