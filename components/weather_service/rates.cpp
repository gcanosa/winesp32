// Exchange-rate runtime: a 10 s esp_timer posts a fetch as a net job when one is due and the Ticker face is in use.
// The previous day's ARS rate is fetched once per new quote date (argentinadatos.com, skipping back over weekends).
#include "rates.h"

#include <atomic>
#include <ctime>
#include <mutex>

#include "esp_log.h"
#include "esp_timer.h"
#include "net.h"
#include "rates_logic.h"
#include "settings.h"
#include "timekeep.h"
#include "wifi.h"

namespace rates {
namespace {

using namespace detail;
const char *TAG = "rates";

struct Def {
    const char *label, *from, *to;
    int decimals;
    const char *casa;  // dolarapi.com house, or nullptr for EUR -> USD from Frankfurter
};
constexpr Def DEFS[] = {{"EUR/USD", "EU", "US", 4, nullptr}, {"OFFICIAL", "US", "AR", 0, "oficial"}, {"BLUE", "US", "AR", 0, "blue"}};
constexpr size_t MAX_BYTES = 4096;

std::mutex s_mutex;
std::vector<Rate> s_rates;
std::atomic<uint32_t> s_revision;
std::atomic<bool> s_queued;
std::atomic<bool> s_all_failed;         // the last fetch got nothing: try again soon
int64_t s_last_fetch_us = -1;           // -1: never
std::string s_prev_date[std::size(DEFS)];  // quote date whose previous-day rate we hold (net task only)
esp_timer_handle_t s_timer;

bool fetch_euro(Rate &r)
{
    const time_t from = time(nullptr) - 10 * 86400;  // a week and a bit: the last two business days are in it
    tm t;
    gmtime_r(&from, &t);
    char start[16];
    strftime(start, sizeof start, "%Y-%m-%d", &t);
    const net::Response resp = net::get(std::string(app::FRANKFURTER_URL) + start + "..?base=EUR&symbols=USD", MAX_BYTES);
    double last, prev;
    if (!resp.ok() || !parse_series(resp.body.c_str(), "USD", last, prev)) {
        ESP_LOGW(TAG, "EUR/USD: %s", resp.error.c_str());
        return false;
    }
    r.value = last;
    r.prev = prev;
    r.valid = true;
    return true;
}

bool fetch_peso(Rate &r, size_t i)
{
    const std::string casa = DEFS[i].casa;
    const net::Response resp = net::get(app::DOLAR_API_URL + casa, MAX_BYTES);
    double sell;
    std::string date;
    if (!resp.ok() || !parse_quote(resp.body.c_str(), sell, date)) {
        ESP_LOGW(TAG, "%s: %s", casa.c_str(), resp.error.c_str());
        return false;
    }
    r.value = sell;
    r.valid = true;
    if (s_prev_date[i] == date) return true;
    for (int back = 1; back <= 5; back++) {  // the latest earlier business day
        const net::Response p = net::get(app::ARGENTINA_DATOS_URL + casa + "/" + shift_date(date, -back, '/'), MAX_BYTES);
        double prev;
        std::string prev_date;
        if (p.ok() && parse_quote(p.body.c_str(), prev, prev_date) && prev_date < date) {
            r.prev = prev;
            s_prev_date[i] = date;
            break;
        }
    }
    return true;
}

void fetch_all()
{
    s_queued = false;
    if (wifi::status().state != wifi::State::Connected || !timekeep::valid()) return;
    std::vector<Rate> next = rates();  // a failed fetch keeps the last good value
    bool any = false;
    for (size_t i = 0; i < std::size(DEFS); i++) any |= DEFS[i].casa ? fetch_peso(next[i], i) : fetch_euro(next[i]);
    s_all_failed = !any;
    {
        std::lock_guard lock(s_mutex);
        s_rates = std::move(next);
    }
    s_revision++;
    s_last_fetch_us = esp_timer_get_time();
}

void tick(void *)
{
    const settings::Settings conf = settings::get();
    const bool shown = conf.clock_skin == settings::ClockSkin::Ticker && !conf.news_feeds.empty();
    if (!shown || wifi::status().state != wifi::State::Connected) return;
    if (s_last_fetch_us >= 0 && esp_timer_get_time() - s_last_fetch_us < int64_t(s_all_failed ? app::FETCH_RETRY_MIN : app::RATES_REFRESH_MIN) * 60 * 1000000) return;
    if (!s_queued.exchange(true)) net::post_background(fetch_all);
}

}  // namespace

void init()
{
    for (const Def &d : DEFS) s_rates.push_back({d.label, d.from, d.to, d.decimals});
    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "rates";
    esp_timer_create(&args, &s_timer);
    esp_timer_start_periodic(s_timer, 10 * 1000000);
}

uint32_t revision() { return s_revision; }

std::vector<Rate> rates()
{
    std::lock_guard lock(s_mutex);
    return s_rates;
}

}  // namespace rates
