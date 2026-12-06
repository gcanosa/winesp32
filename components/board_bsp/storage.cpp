// MicroSD over SDMMC. Tries the configured bus width first and falls back to 1-bit, because the board docs
// don't say which of IO39/41/48/47 is which data line (only D0 matters in 1-bit mode).
#include "app_config.h"
#include "board_config.h"
#include "bsp.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "internal.h"
#include "sdmmc_cmd.h"

namespace bsp {
namespace {
const char *TAG = "sd";
sdmmc_card_t *s_card;

esp_err_t mount(int width)
{
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = board::SD_CLK_PIN;
    slot.cmd = board::SD_CMD_PIN;
    slot.d0 = board::SD_D0_PIN;
    slot.d1 = board::SD_D1_PIN;
    slot.d2 = board::SD_D2_PIN;
    slot.d3 = board::SD_D3_PIN;
    slot.width = width;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    esp_vfs_fat_mount_config_t mount_cfg = {};
    mount_cfg.format_if_mount_failed = false;  // never wipe the user's card
    mount_cfg.max_files = 8;
    mount_cfg.allocation_unit_size = 16 * 1024;
    return esp_vfs_fat_sdmmc_mount(app::SD_MOUNT, &host, &slot, &mount_cfg, &s_card);
}
}  // namespace

bool sd_mounted() { return s_card != nullptr; }
bool sd_usage(uint64_t &total, uint64_t &free) { return s_card && esp_vfs_fat_info(app::SD_MOUNT, &total, &free) == ESP_OK; }
bool sd_present() { return s_card && sdmmc_get_status(s_card) == ESP_OK; }
uint32_t sd_serial() { return s_card ? uint32_t(s_card->cid.serial) : 0; }
bool sd_mount() { return s_card || detail::sd_init() == ESP_OK; }
bool sd_format() { return s_card && esp_vfs_fat_sdcard_format(app::SD_MOUNT, s_card) == ESP_OK; }

void sd_unmount()
{
    if (!s_card) return;
    esp_vfs_fat_sdcard_unmount(app::SD_MOUNT, s_card);
    s_card = nullptr;
    ESP_LOGI(TAG, "unmounted");
}

namespace detail {
esp_err_t sd_init()
{
    esp_err_t err = mount(board::SD_BUS_WIDTH);
    if (err != ESP_OK && board::SD_BUS_WIDTH != 1) {
        ESP_LOGW(TAG, "%d-bit mount failed (%s), retrying 1-bit", board::SD_BUS_WIDTH, esp_err_to_name(err));
        err = mount(1);
    }
    if (err != ESP_OK) {
        s_card = nullptr;
        ESP_LOGW(TAG, "no SD card (%s); settings fall back to NVS/LittleFS", esp_err_to_name(err));
        return err;
    }
    sdmmc_card_print_info(stdout, s_card);
    return ESP_OK;
}
}  // namespace detail
}  // namespace bsp
