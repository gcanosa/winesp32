#pragma once
// Web Console: embedded Winamp-style page + REST API (see web.cpp for the routes) + POST /api/ota.

#include "esp_err.h"

namespace web {

esp_err_t start();  // after Wi-Fi, settings, audio, media and weather are initialized

}  // namespace web
