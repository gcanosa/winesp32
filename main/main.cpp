// Boot sequence: NVS, board, settings, Wi-Fi, audio, UI, then OTA self-test.
#include <algorithm>
#include <cstdio>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "esp_ota_ops.h"
#include "media.h"
#include "net.h"
#include "news.h"
#include "rates.h"
#include "nvs_flash.h"
#include "settings.h"
#include "storage.h"
#include "timekeep.h"
#include "weather.h"
#include "web.h"
#include "ui.h"
#include "wifi.h"
#include "wifi_setup.h"

static const char *TAG = "main";

namespace {

extern const uint8_t boot_chime_start[] asm("_binary_boot_chime_mp3_start");
extern const uint8_t boot_chime_end[] asm("_binary_boot_chime_mp3_end");
// After an OTA update the new image boots in PENDING_VERIFY. Keep it only if the core services come up;
// otherwise roll back to the previous slot. (A crash before this point also rolls back: the bootloader
// treats a reboot of an unverified image as a failure.)
void validate_ota()
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK || state != ESP_OTA_IMG_PENDING_VERIFY) return;
    const bool ok = wifi::status().state == wifi::State::SetupAP || wifi::wait_connected(app::OTA_VALIDATE_TIMEOUT_S * 1000);
    if (ok) {
        ESP_LOGI(TAG, "new firmware passed self-test, rollback cancelled");
        esp_ota_mark_app_valid_cancel_rollback();
    } else {
        ESP_LOGE(TAG, "new firmware could not reach Wi-Fi in %d s, rolling back", app::OTA_VALIDATE_TIMEOUT_S);
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
}
// One line a minute for the long-run stability test: a falling min or largest block means a leak or fragmentation.
void log_health(void *)
{
    const audio::Status st = audio::status();
    TaskHandle_t lvgl = xTaskGetHandle("taskLVGL");
    ESP_LOGI("health", "heap %u (min %u, largest %u) psram %u (min %u) lvgl stack free %u audio %d buf %d%% up %lld min",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)), lvgl ? unsigned(uxTaskGetStackHighWaterMark(lvgl)) : 0,
             int(st.state), st.buffer_percent,
             esp_timer_get_time() / 60000000);

    // Where the CPU went since the last line: the busiest tasks, as % of one core, with the core they're pinned to
    // ("-" = either). Run time is in esp_timer microseconds, so u32 deltas over a minute are exact.
    constexpr int MAX = 40, SHOW = 8;
    EXT_RAM_BSS_ATTR static TaskStatus_t now[MAX];  // ~2 KB between them, once a minute: not internal RAM
    EXT_RAM_BSS_ATTR static struct { TaskHandle_t task; uint32_t run; } before[MAX];
    static int before_n;
    static int64_t before_at;
    const int n = int(uxTaskGetSystemState(now, MAX, nullptr));
    const int64_t at = esp_timer_get_time();
    struct Use { const char *name; uint32_t us; int core; } use[MAX];
    for (int i = 0; i < n; i++) {
        uint32_t prev = now[i].ulRunTimeCounter;  // a task born since the last line: counted from zero
        for (int j = 0; j < before_n; j++)
            if (before[j].task == now[i].xHandle) prev = before[j].run;
        const BaseType_t core = xTaskGetCoreID(now[i].xHandle);
        use[i] = {now[i].pcTaskName, now[i].ulRunTimeCounter - prev, core == tskNO_AFFINITY ? -1 : int(core)};
    }
    if (before_at) {
        std::sort(use, use + n, [](const Use &a, const Use &b) { return a.us > b.us; });
        char line[256];
        int len = 0;
        for (int i = 0; i < std::min(n, SHOW) && len < int(sizeof line) - 40; i++)
            len += snprintf(line + len, sizeof line - len, " %s %c:%d%%", use[i].name, use[i].core < 0 ? '-' : char('0' + use[i].core),
                            int(uint64_t(use[i].us) * 100 / uint64_t(at - before_at)));
        ESP_LOGI("health", "cpu%s", line);
    }
    for (int i = 0; i < n; i++) before[i] = {now[i].xHandle, now[i].ulRunTimeCounter};
    before_n = n;
    before_at = at;
}
}  // namespace

// cJSON makes a node (64 bytes) and a short string for every value: with SPIRAM_MALLOC_ALWAYSINTERNAL they all landed in
// internal RAM, and parsing one station search (1600 nodes) took all of it for a moment, starving Wi-Fi and TLS.
void *json_alloc(size_t n)
{
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(n);
}

extern "C" void app_main()
{
    cJSON_Hooks json_hooks = {json_alloc, free};
    cJSON_InitHooks(&json_hooks);
    // Names the allocation behind a "-0x008D" TLS error or a bad_alloc (internal RAM runs thin while streaming).
    heap_caps_register_failed_alloc_callback([](size_t size, uint32_t caps, const char *fn) {
        ESP_LOGW(TAG, "alloc failed: %u bytes caps 0x%x in %s (internal free %u, largest %u)", unsigned(size), unsigned(caps),
                 fn ? fn : "?", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                 unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
    });
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "%s booting from %s", app::DEVICE_NAME, esp_ota_get_running_partition()->label);

    ESP_ERROR_CHECK(bsp::init());  // display, touch, encoder, SD
    storage::init();                // LittleFS, and whether the card holds the data (before settings read it)
    settings::init();
    const auto progress = [](int percent) {
        if (bsp::lock()) ui::splash_progress(percent), bsp::unlock();
    };
    if (bsp::lock()) ui::splash_show(), bsp::unlock();
    vTaskDelay(pdMS_TO_TICKS(60));                    // let LVGL draw it before the backlight comes on
    bsp::set_brightness(settings::get().brightness);
    timekeep::apply();              // time zone (SNTP starts with Wi-Fi)
    progress(15);
    net::init();                    // background HTTP jobs (podcasts, weather)
    storage::start([] {             // the card poll; internal flash copies only while nothing plays
        const audio::State st = audio::status().state;
        return st == audio::State::Stopped || st == audio::State::Paused || st == audio::State::Error;
    });
    progress(25);
    ESP_ERROR_CHECK(wifi::init());
    progress(40);
    ESP_ERROR_CHECK(audio::init());
    // Under the splash, which stays up until it ends (else the Player's meters dance to it); a station picked meanwhile replaces it
    if (settings::get().boot_chime) {
        audio::play_memory(boot_chime_start, size_t(boot_chime_end - boot_chime_start));
        if (bsp::lock()) ui::splash_hold(app::BOOT_CHIME_MS + 300), bsp::unlock();
    }
    progress(55);
    media::init();                  // stations, podcasts, resume positions
    progress(65);
    weather::init();                // background refresh once Wi-Fi is up
    progress(75);
    news::init();                   // RSS / Atom headlines, cached in news.json
    rates::init();                  // exchange rates, fetched only while the Ticker clock face is in use
    progress(85);
    if (web::start() != ESP_OK) ESP_LOGE(TAG, "Web Console failed to start");
    if (bsp::lock()) {
        ui::start();
#if CONFIG_WINESP_BOOT_DIAGNOSTICS
        ui::open_diagnostics();
#endif
        if (!wifi::has_saved_network()) ui::open_wifi_setup();  // first boot: pick a network on screen
        bsp::unlock();
    }
    validate_ota();
    esp_timer_create_args_t health = {};
    health.callback = log_health;
    health.name = "health";
    esp_timer_handle_t timer;
    if (esp_timer_create(&health, &timer) == ESP_OK) esp_timer_start_periodic(timer, 60 * 1000000);
}
