// Weather runtime: a 1-minute esp_timer decides when a refresh is due and posts it as a net job; reports live in
// memory (PSRAM via malloc) under a mutex, rebuilt from settings.cities whenever the list changes.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <ctime>
#include <mutex>

#include "esp_log.h"
#include "esp_timer.h"
#include "net.h"
#include "settings.h"
#include "timekeep.h"
#include "weather.h"
#include "weather_logic.h"
#include "wifi.h"

namespace weather {
namespace {

using namespace detail;
const char *TAG = "weather";
std::mutex s_mutex;
std::vector<Report> s_reports;
std::atomic<uint32_t> s_revision;
std::atomic<bool> s_queued, s_located;
int64_t s_last_fetch_us = -1;  // -1: never
constexpr int64_t WEATHER_RETRY_US = 60 * 1000000LL;
esp_timer_handle_t s_timer;

bool located(const settings::City &c) { return c.lat != 0 || c.lon != 0; }

// Keeps reports in step with the city list: same order, keeps data for cities that stay.
void sync_reports(const settings::Settings &conf)
{
    std::lock_guard lock(s_mutex);
    std::vector<Report> next;
    for (size_t i = 0; i < conf.cities.size(); i++) {
        const settings::City &c = conf.cities[i];
        Report r;
        for (const Report &old : s_reports)
            if (old.name == c.name && old.country == c.country) r = old;
        r.name = c.name;
        r.country = c.country;
        r.home = i == 0;
        next.push_back(std::move(r));
    }
    s_reports = std::move(next);
    s_revision++;
}

bool locate()
{
    Place p;
    for (const char *url : {app::IP_GEO_URL, app::IP_GEO_FALLBACK_URL}) {
        const net::Response r = net::get(url, 8192);
        if (r.ok() && parse_ip_location(r.body.c_str(), p)) break;
        p = {};
    }
    if (p.name.empty()) {
        ESP_LOGW(TAG, "IP geolocation failed");
        return false;
    }
    ESP_LOGI(TAG, "home located by IP");
    settings::update([&](settings::Settings &s) {
        const settings::City home{p.name, p.country, p.lat, p.lon};
        if (s.cities.empty()) s.cities.push_back(home);
        else s.cities[0] = home;
    });
    return true;
}

void fetch_all()
{
    s_queued = false;
    if (wifi::status().state != wifi::State::Connected) return;
    if (settings::get().home_auto_ip && !s_located) s_located = locate();  // once per boot, or on demand
    const settings::Settings conf = settings::get();
    sync_reports(conf);
    bool any = false;
    for (size_t i = 0; i < conf.cities.size(); i++) {
        const settings::City c = conf.cities[i];
        if (!located(c)) continue;
        const net::Response resp = net::get(forecast_url(c.lat, c.lon), 16 * 1024);
        Report r;
        if (!resp.ok() || !parse_forecast(resp.body.c_str(), r)) {
            ESP_LOGW(TAG, "%s: %s", c.name.c_str(), resp.ok() ? "bad forecast" : resp.error.c_str());
            continue;
        }
        any = true;
        if (i == 0) timekeep::set_home_offset(r.utc_offset_s);  // automatic time zone
        std::lock_guard lock(s_mutex);
        if (i < s_reports.size() && s_reports[i].name == c.name) {  // the list may have changed meanwhile
            r.name = c.name;
            r.country = c.country;
            r.home = i == 0;
            s_reports[i] = r;
            s_revision++;
        }
    }
    // Nothing fetched (network not ready at boot, a hiccup): try again in a minute, not a whole refresh period later.
    const int64_t period_us = int64_t(conf.weather_refresh_min) * 60 * 1000000;
    s_last_fetch_us = esp_timer_get_time() - (any ? 0 : std::max<int64_t>(0, period_us - WEATHER_RETRY_US));
}

void queue_fetch()
{
    if (!s_queued.exchange(true)) net::post_background(fetch_all);
}

void tick(void *)
{
    if (wifi::status().state != wifi::State::Connected) return;
    const int64_t period_us = int64_t(settings::get().weather_refresh_min) * 60 * 1000000;
    if (s_last_fetch_us < 0 || esp_timer_get_time() - s_last_fetch_us >= period_us) queue_fetch();
}

}  // namespace

void init()
{
    sync_reports(settings::get());
    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "weather";
    esp_timer_create(&args, &s_timer);
    esp_timer_start_periodic(s_timer, 10 * 1000000);  // checks every 10 s; fetches only when due
}

uint32_t revision() { return s_revision; }

std::vector<Report> reports()
{
    std::lock_guard lock(s_mutex);
    return s_reports;
}

void refresh()
{
    sync_reports(settings::get());
    queue_fetch();
}

void locate_home()
{
    s_located = false;
    refresh();
}

bool add_city(const Place &p)
{
    bool added = false;
    settings::update([&](settings::Settings &s) {
        if (s.home_auto_ip && s.cities.empty()) s.cities.push_back({"Home", "", 0, 0});  // slot 0 waits for the IP lookup
        if (int(s.cities.size()) >= app::MAX_CITIES) return;
        s.cities.push_back({p.name, p.country, p.lat, p.lon});
        added = true;
    });
    refresh();
    return added;
}

void remove_city(int index)
{
    settings::update([&](settings::Settings &s) {
        if (index < 0 || index >= int(s.cities.size()) || (index == 0 && s.home_auto_ip)) return;
        s.cities.erase(s.cities.begin() + index);
    });
    refresh();
}

std::vector<Place> search(const std::string &query, std::string *error)
{
    const net::Response r = net::get(geocoding_url(query, settings::get().language), 32 * 1024);
    if (!r.ok()) {
        *error = r.error;
        return {};
    }
    std::vector<Place> out = parse_places(r.body.c_str());
    if (out.empty()) *error = "no place called \"" + query + "\"";
    return out;
}

}  // namespace weather
