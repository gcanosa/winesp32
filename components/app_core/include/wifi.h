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
    int last_reason; // wifi_err_reason_t of the last failed attempt, 0 after a successful connect
};

// Readable cause for Status::last_reason, e.g. for "Could not connect: wrong password".
const char *reason_text(int reason);

struct Network {
    std::string ssid;
    int rssi;
    bool secure;
};

esp_err_t init();  // needs nvs_flash_init() first
Status status();
bool wait_connected(int timeout_ms);
bool has_saved_network();
// Blocks ~2-3 s: call from a worker task, never from LVGL. Sorted by signal, strongest first; hidden networks
// (empty SSID) are left out because they have to be typed in. Pauses reconnect attempts while scanning.
std::vector<Network> scan();
esp_err_t connect(const std::string &ssid, const std::string &password);  // saves and switches network

}  // namespace wifi
