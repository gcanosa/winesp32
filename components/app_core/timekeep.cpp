#include "timekeep.h"

#include <atomic>
#include <cstdlib>
#include <ctime>
#include <mutex>

#include "esp_log.h"
#include "esp_sntp.h"
#include "settings.h"

namespace timekeep {
namespace {

constexpr const char *TAG = "time";
std::mutex s_mutex;
std::string s_server;  // esp_sntp keeps the pointer: must outlive the SNTP client
std::string s_zone = "UTC0";
std::atomic<int> s_home_offset{0};
std::atomic<bool> s_home_known{false}, s_auto{true};
std::atomic<int64_t> s_last_sync{0};

void on_sync(struct timeval *tv)
{
    s_last_sync = tv->tv_sec;
    ESP_LOGI(TAG, "SNTP sync from %s", s_server.c_str());
}

void set_zone()
{
    const std::string tz = settings::get().timezone;
    s_auto = tz.empty();
    std::lock_guard lock(s_mutex);
    s_zone = !tz.empty() ? tz : s_home_known ? posix_from_offset(s_home_offset) : "UTC0";
    setenv("TZ", s_zone.c_str(), 1);
    tzset();
}

}  // namespace

void start()
{
    if (esp_sntp_enabled()) return;
    {
        std::lock_guard lock(s_mutex);
        s_server = settings::get().ntp_server;
        esp_sntp_setservername(0, s_server.c_str());
    }
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    sntp_set_time_sync_notification_cb(on_sync);
    esp_sntp_init();
}

void apply()
{
    set_zone();
    const std::string server = settings::get().ntp_server;
    std::lock_guard lock(s_mutex);
    if (server == s_server || !esp_sntp_enabled()) return;
    esp_sntp_stop();  // new server: restart the client so it syncs from it now
    s_server = server;
    esp_sntp_setservername(0, s_server.c_str());
    esp_sntp_init();
    ESP_LOGI(TAG, "NTP server now %s", s_server.c_str());
}

void set_home_offset(int seconds)
{
    const bool changed = !s_home_known || s_home_offset != seconds;
    s_home_offset = seconds;
    s_home_known = true;
    if (changed && s_auto) set_zone();
}

bool valid() { return s_last_sync > 0; }
int64_t last_sync() { return s_last_sync; }
bool auto_zone() { return s_auto; }

std::string zone()
{
    std::lock_guard lock(s_mutex);
    return s_zone;
}

}  // namespace timekeep
