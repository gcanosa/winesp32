#include "wifi.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

#include "app_config.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "timekeep.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs.h"
#include "sdkconfig.h"

namespace wifi {
namespace {

const char *TAG = "wifi";
constexpr EventBits_t CONNECTED_BIT = BIT0;

std::mutex s_mutex;
State s_state = State::Connecting;
std::string s_ip;
EventGroupHandle_t s_events;
esp_timer_handle_t s_retry_timer;
int s_backoff_ms = app::WIFI_RECONNECT_MIN_MS;
std::atomic<int> s_last_reason;
std::atomic<bool> s_scanning;  // a station can't scan while a connect attempt runs, so retries wait for the scan
int64_t s_down_since;          // esp_timer us of the first failed attempt in a row, 0 while connected
esp_err_t start_setup_ap();

void set_state(State st, std::string ip = {})
{
    std::lock_guard lock(s_mutex);
    s_state = st;
    s_ip = std::move(ip);
}

std::string saved_ssid()
{
    wifi_config_t cfg = {};
    if (esp_wifi_get_config(WIFI_IF_STA, &cfg) != ESP_OK) return {};
    return std::string(reinterpret_cast<const char *>(cfg.sta.ssid), strnlen(reinterpret_cast<const char *>(cfg.sta.ssid), sizeof cfg.sta.ssid));
}

// The strongest access point of the network (a mesh has several), not the first one heard. Looks at every channel, so
// connecting takes a second or two longer.
void pick_strongest(wifi_config_t &cfg)
{
    cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
}

void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (!saved_ssid().empty()) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        if (status().state != State::SetupAP) set_state(State::Connecting);
        const auto *ev = static_cast<const wifi_event_sta_disconnected_t *>(data);
        if (ev->reason != WIFI_REASON_ASSOC_LEAVE) s_last_reason = ev->reason;  // ASSOC_LEAVE = our own disconnect()
        ESP_LOGW(TAG, "disconnected (%s), retry in %d ms", reason_text(ev->reason), s_backoff_ms);
        // Out of reach for a while (moved house, router down): the AP too, so the Web Console and uploads still work.
        const int64_t now = esp_timer_get_time();
        if (!s_down_since) s_down_since = now;
        if (status().state != State::SetupAP && now - s_down_since >= int64_t(app::WIFI_FALLBACK_AP_S) * 1000000) start_setup_ap();
        esp_timer_stop(s_retry_timer);
        if (!s_scanning) esp_timer_start_once(s_retry_timer, uint64_t(s_backoff_ms) * 1000);
        s_backoff_ms = std::min(s_backoff_ms * 2, app::WIFI_RECONNECT_MAX_MS);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const auto *ev = static_cast<const ip_event_got_ip_t *>(data);
        char ip[16];
        esp_ip4addr_ntoa(&ev->ip_info.ip, ip, sizeof ip);
        ESP_LOGI(TAG, "connected, IP %s", ip);
        s_backoff_ms = app::WIFI_RECONNECT_MIN_MS;
        s_last_reason = 0;
        s_down_since = 0;
        wifi_mode_t mode;
        if (esp_wifi_get_mode(&mode) == ESP_OK && mode == WIFI_MODE_APSTA) esp_wifi_set_mode(WIFI_MODE_STA);  // setup done
        set_state(State::Connected, ip);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
        timekeep::start();
    }
}

esp_err_t start_setup_ap()
{
    wifi_config_t ap = {};
    const size_t n = strlen(app::FALLBACK_AP_SSID);
    memcpy(ap.ap.ssid, app::FALLBACK_AP_SSID, n);
    ap.ap.ssid_len = uint8_t(n);
    ap.ap.channel = 1;
    const std::string pw = ap_password();
    memcpy(ap.ap.password, pw.data(), pw.size());
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 4;
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_APSTA), TAG, "APSTA mode");  // STA side stays up for scanning
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap), TAG, "AP config");
    set_state(State::SetupAP, app::AP_ADDRESS);
    ESP_LOGW(TAG, "setup AP \"%s\" at http://%s (password on the device: CFG > Wi-Fi)", app::FALLBACK_AP_SSID, app::AP_ADDRESS);
    return ESP_OK;
}

}  // namespace

esp_err_t init()
{
    s_events = xEventGroupCreate();
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "event loop");
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(sta, app::DEVICE_NAME);

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init_cfg), TAG, "wifi init");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr, nullptr), TAG, "events");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr, nullptr), TAG, "events");

    esp_timer_create_args_t retry = {};
    retry.callback = [](void *) { esp_wifi_connect(); };
    retry.name = "wifi_retry";
    ESP_RETURN_ON_ERROR(esp_timer_create(&retry, &s_retry_timer), TAG, "retry timer");

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "STA mode");
    // First boot: take the network from menuconfig ("WinESP32" menu) if one was set there.
    if (saved_ssid().empty() && strlen(CONFIG_WINESP_WIFI_SSID) > 0) {
        wifi_config_t cfg = {};
        strncpy(reinterpret_cast<char *>(cfg.sta.ssid), CONFIG_WINESP_WIFI_SSID, sizeof cfg.sta.ssid);
        strncpy(reinterpret_cast<char *>(cfg.sta.password), CONFIG_WINESP_WIFI_PASSWORD, sizeof cfg.sta.password);
        pick_strongest(cfg);
        ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &cfg), TAG, "default STA config");
    }
    // A network saved by an older version: written once, only when it differs
    if (wifi_config_t cfg = {}; esp_wifi_get_config(WIFI_IF_STA, &cfg) == ESP_OK && cfg.sta.ssid[0] && cfg.sta.scan_method != WIFI_ALL_CHANNEL_SCAN) {
        pick_strongest(cfg);
        if (const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &cfg); err != ESP_OK) ESP_LOGW(TAG, "scan method: %s", esp_err_to_name(err));
    }
    ap_password();
    if (saved_ssid().empty()) ESP_RETURN_ON_ERROR(start_setup_ap(), TAG, "setup AP");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start");
    esp_wifi_set_ps(WIFI_PS_NONE);  // modem sleep adds latency spikes that starve the audio stream
    return ESP_OK;
}

std::string ap_password()
{
    static std::string pw;  // made in init(), before any other task can ask: only read after that
    if (!pw.empty()) return pw;
    nvs_handle_t h;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return pw = "winesp32";  // NVS broken: still WPA2
    char buf[32] = {};
    size_t len = sizeof buf;
    if (nvs_get_str(h, app::AP_PASSWORD_KEY, buf, &len) == ESP_OK && strlen(buf) >= 8) {
        pw = buf;
    } else {
        constexpr char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";  // no 0/o, 1/l/i: read off a screen and typed
        for (int i = 0; i < app::AP_PASSWORD_LEN; i++) pw += ALPHABET[esp_random() % (sizeof ALPHABET - 1)];
        nvs_set_str(h, app::AP_PASSWORD_KEY, pw.c_str());
        nvs_commit(h);
    }
    nvs_close(h);
    return pw;
}

Status status()
{
    Status st;
    {
        std::lock_guard lock(s_mutex);
        st = {s_state, {}, s_ip, 0, s_last_reason};
    }
    st.ssid = st.state == State::SetupAP ? app::FALLBACK_AP_SSID : saved_ssid();
    if (st.state == State::Connected) esp_wifi_sta_get_rssi(&st.rssi);
    return st;
}

bool wait_connected(int timeout_ms)
{
    return xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) & CONNECTED_BIT;
}

bool has_saved_network() { return !saved_ssid().empty(); }

const char *reason_text(int reason)
{
    switch (reason) {
    case 0: return "ok";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT: return "wrong password";
    case WIFI_REASON_NO_AP_FOUND: return "network not found";
    case WIFI_REASON_BEACON_TIMEOUT: return "signal lost";
    default: return "connection failed";
    }
}

std::vector<Network> scan()
{
    const bool connected = xEventGroupGetBits(s_events) & CONNECTED_BIT;
    s_scanning = true;
    if (!connected) {  // abort a pending/ongoing connect attempt so the radio is free to scan
        esp_timer_stop(s_retry_timer);
        esp_wifi_disconnect();
    }
    std::vector<wifi_ap_record_t> recs;
    esp_err_t err = esp_wifi_scan_start(nullptr, true);
    if (err == ESP_OK) {
        uint16_t n = 0;
        esp_wifi_scan_get_ap_num(&n);
        recs.resize(n);
        esp_wifi_scan_get_ap_records(&n, recs.data());
        recs.resize(n);
    } else {
        ESP_LOGW(TAG, "scan failed: %s", esp_err_to_name(err));
    }
    s_scanning = false;
    if (!connected && has_saved_network()) esp_timer_start_once(s_retry_timer, 500 * 1000);  // resume reconnecting

    std::sort(recs.begin(), recs.end(), [](const auto &a, const auto &b) { return a.rssi > b.rssi; });
    std::vector<Network> out;
    for (const wifi_ap_record_t &r : recs) {
        std::string ssid(reinterpret_cast<const char *>(r.ssid));
        // Skip hidden networks and repeats (mesh/repeaters broadcast one SSID many times; keep the strongest).
        if (ssid.empty() || std::any_of(out.begin(), out.end(), [&](const Network &x) { return x.ssid == ssid; })) continue;
        out.push_back({std::move(ssid), r.rssi, r.authmode != WIFI_AUTH_OPEN});
    }
    return out;
}

esp_err_t connect(const std::string &ssid, const std::string &password)
{
    wifi_config_t cfg = {};
    if (ssid.empty() || ssid.size() > sizeof cfg.sta.ssid || password.size() >= sizeof cfg.sta.password) return ESP_ERR_INVALID_ARG;
    memcpy(cfg.sta.ssid, ssid.data(), ssid.size());
    memcpy(cfg.sta.password, password.data(), password.size());
    pick_strongest(cfg);
    esp_timer_stop(s_retry_timer);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &cfg);
    const bool busy = err == ESP_ERR_WIFI_STATE;  // refused while an attempt on the old network runs: stop that first
    for (int i = 0; i < 10 && err == ESP_ERR_WIFI_STATE; i++) {
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(50));
        err = esp_wifi_set_config(WIFI_IF_STA, &cfg);
    }
    if (err != ESP_OK && has_saved_network()) esp_timer_start_once(s_retry_timer, 500 * 1000);
    ESP_RETURN_ON_ERROR(err, TAG, "STA config");
    if (status().state != State::SetupAP) set_state(State::Connecting);
    s_backoff_ms = app::WIFI_RECONNECT_MIN_MS;
    s_last_reason = 0;
    esp_timer_stop(s_retry_timer);
    // Connected: drop the link and let the DISCONNECTED handler reconnect with the new config.
    // Not connected: no disconnect event will come, so connect directly.
    if (xEventGroupGetBits(s_events) & CONNECTED_BIT) return esp_wifi_disconnect();
    if (busy) return esp_timer_start_once(s_retry_timer, 500 * 1000);  // as after a scan
    return esp_wifi_connect();
}

}  // namespace wifi
