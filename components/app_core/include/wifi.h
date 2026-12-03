#pragma once
// Wi-Fi station manager. Credentials are persisted by esp_wifi in NVS. With no saved network the device opens an
// open setup AP (app::FALLBACK_AP_SSID) so the Web Console is reachable at http://192.168.4.1.

#include <string>
#include <vector>

#include "esp_err.h"

namespace wifi {

enum class State { Connecting, Connected, SetupAP };

struct Status {
    State state;
    std::string ssid;
    std::string ip;  // empty unless connected (or the AP address in SetupAP)
    int rssi;        // dBm, 0 unless connected
};

struct Network {
    std::string ssid;
    int rssi;
    bool secure;
};

esp_err_t init();  // needs nvs_flash_init() first
Status status();
bool wait_connected(int timeout_ms);
std::vector<Network> scan();  // blocks ~2-3 s: call from a worker task, never from LVGL
esp_err_t connect(const std::string &ssid, const std::string &password);  // saves and switches network

}  // namespace wifi
