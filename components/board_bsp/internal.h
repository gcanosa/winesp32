#pragma once
#include "esp_err.h"
#include "lvgl.h"

namespace bsp::detail {
esp_err_t encoder_init(lv_display_t *disp, lv_indev_t **out);
esp_err_t sd_init();
esp_err_t power_init();
}  // namespace bsp::detail
