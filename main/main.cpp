// Phase 2 skeleton: boots, initializes NVS, reports memory. Services are added phase by phase (plan/TODO.md).
#include "app_config.h"
#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "nvs_flash.h"

static const char *TAG = "main";

extern "C" void app_main()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    const esp_partition_t *running = esp_ota_get_running_partition();
    ESP_LOGI(TAG, "%s booting from %s, LCD %dx%d", app::DEVICE_NAME, running->label, board::LCD_H_RES, board::LCD_V_RES);
    ESP_LOGI(TAG, "internal free %u KB, PSRAM free %u KB",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}
