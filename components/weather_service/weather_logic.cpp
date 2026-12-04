#include "weather_logic.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "cJSON.h"

namespace weather::detail {
namespace {

using Json = std::unique_ptr<cJSON, void (*)(cJSON *)>;
Json parse(const char *text) { return Json(text ? cJSON_Parse(text) : nullptr, cJSON_Delete); }

const cJSON *item(const cJSON *o, const char *key) { return cJSON_GetObjectItemCaseSensitive(o, key); }
double num(const cJSON *o, const char *key, double fallback = 0)
{
    const cJSON *v = item(o, key);
    return cJSON_IsNumber(v) ? v->valuedouble : fallback;
}
std::string str(const cJSON *o, const char *key)
{
    const cJSON *v = item(o, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

}  // namespace

const char *day_of_week(int y, int m, int d)
{
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};  // Sakamoto's method
    static const char *const names[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    if (m < 1 || m > 12) return "---";
    if (m < 3) y -= 1;
    return names[(y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7];
}

bool parse_forecast(const char *json, Report &r)
{
    const Json root = parse(json);
    const cJSON *cur = item(root.get(), "current"), *daily = item(root.get(), "daily");
    if (!cJSON_IsObject(cur) || !cJSON_IsNumber(item(cur, "temperature_2m"))) return false;
    r.temp_c = float(num(cur, "temperature_2m"));
    r.feels_c = float(num(cur, "apparent_temperature", r.temp_c));
    r.humidity = int(num(cur, "relative_humidity_2m"));
    r.wind_kmh = float(num(cur, "wind_speed_10m"));
    r.code = int(num(cur, "weather_code"));
    r.day = num(cur, "is_day", 1) != 0;
    const std::string t = str(cur, "time");  // "2026-12-03T21:45", local to the city (timezone=auto)
    r.updated = t.size() >= 16 ? t.substr(11, 5) : "";
    r.utc_offset_s = int(num(root.get(), "utc_offset_seconds"));
    const cJSON *dates = item(daily, "time"), *codes = item(daily, "weather_code"), *hi = item(daily, "temperature_2m_max"),
                *lo = item(daily, "temperature_2m_min");
    for (int i = 0; i < app::FORECAST_DAYS; i++) {
        const int k = i + 1;  // today is the current-conditions panel; the strip starts tomorrow
        Day &d = r.days[i];
        const cJSON *date = cJSON_GetArrayItem(dates, k);
        int y = 0, m = 0, dd = 0;
        if (!cJSON_IsString(date) || sscanf(date->valuestring, "%d-%d-%d", &y, &m, &dd) != 3) {
            d = {};
            snprintf(d.dow, sizeof d.dow, "---");
            continue;
        }
        snprintf(d.dow, sizeof d.dow, "%s", day_of_week(y, m, dd));
        const cJSON *c = cJSON_GetArrayItem(codes, k), *h = cJSON_GetArrayItem(hi, k), *l = cJSON_GetArrayItem(lo, k);
        d.code = cJSON_IsNumber(c) ? c->valueint : 0;
        d.hi_c = cJSON_IsNumber(h) ? float(h->valuedouble) : 0;
        d.lo_c = cJSON_IsNumber(l) ? float(l->valuedouble) : 0;
    }
    r.valid = true;
    return true;
}

std::vector<Place> parse_places(const char *json)
{
    std::vector<Place> out;
    const Json root = parse(json);
    const cJSON *o;
    cJSON_ArrayForEach(o, item(root.get(), "results"))
    {
        Place p{str(o, "name"), str(o, "country_code"), str(o, "admin1"), num(o, "latitude"), num(o, "longitude")};
        if (!p.name.empty() && cJSON_IsNumber(item(o, "latitude"))) out.push_back(std::move(p));
    }
    return out;
}

bool parse_ip_location(const char *json, Place &out)
{
    const Json root = parse(json);
    const cJSON *r = root.get();
    if (cJSON_IsTrue(item(r, "success")))  // ipwho.is
        out = {str(r, "city"), str(r, "country_code"), str(r, "region"), num(r, "latitude"), num(r, "longitude")};
    else if (str(r, "status") == "success")  // ip-api.com
        out = {str(r, "city"), str(r, "countryCode"), str(r, "regionName"), num(r, "lat"), num(r, "lon")};
    else
        return false;
    return !out.name.empty() && (out.lat != 0 || out.lon != 0);
}

std::string forecast_url(double lat, double lon)
{
    char buf[400];
    snprintf(buf, sizeof buf,
             "%s?latitude=%.4f&longitude=%.4f&current=temperature_2m,apparent_temperature,relative_humidity_2m,"
             "wind_speed_10m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min"
             "&timezone=auto&forecast_days=%d",
             app::OPEN_METEO_FORECAST_URL, lat, lon, app::FORECAST_DAYS + 1);
    return buf;
}

std::string geocoding_url(const std::string &query, const std::string &lang)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string q;
    for (unsigned char c : query) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.') q += char(c);
        else q += '%', q += hex[c >> 4], q += hex[c & 15];
    }
    return std::string(app::OPEN_METEO_GEOCODING_URL) + "?count=8&format=json&language=" + lang + "&name=" + q;
}

}  // namespace weather::detail
