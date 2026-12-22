// Settings storage: JSON on the SD card while it holds the data (storage::on_sd(), user-editable) plus an NVS copy,
// always written (Wi-Fi-free, so it can stay in flash when the card goes).
// Saves run in a small task, debounced, so turning the volume knob doesn't write flash on every click.
#include <atomic>
#include <mutex>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "settings.h"
#include "storage.h"

namespace settings {
namespace {

const char *TAG = "settings";
constexpr char NVS_KEY[] = "settings";
constexpr char SD_NAME[] = "settings.json";  // in app::SETTINGS_DIR, editable on a PC
std::mutex s_mutex;
Settings s_current;
TaskHandle_t s_saver;
std::atomic<uint32_t> s_revision;

std::string read_nvs()
{
    nvs_handle_t h;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return {};
    size_t len = 0;
    std::string text;
    if (nvs_get_blob(h, NVS_KEY, nullptr, &len) == ESP_OK && len > 0) {
        text.resize(len);
        if (nvs_get_blob(h, NVS_KEY, text.data(), &len) != ESP_OK) text.clear();
    }
    nvs_close(h);
    return text;
}

void write_nvs(const std::string &json)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_blob(h, NVS_KEY, json.data(), json.size());
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if (err != ESP_OK) ESP_LOGE(TAG, "NVS save failed: %s", esp_err_to_name(err));
}

void save()
{
    const std::string json = to_json(get());
    if (json == "{}") {  // written over the saved ones, it would reset them all
        ESP_LOGE(TAG, "out of memory: settings not saved");
        return;
    }
    write_nvs(json);
    const bool sd = storage::write_sd_only(SD_NAME, json);
    ESP_LOGI(TAG, "saved (%u bytes)%s", unsigned(json.size()), sd ? "" : ", NVS only");
}

void saver_task(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // Keep waiting while changes keep coming; save once things are quiet.
        while (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(app::SETTINGS_SAVE_DELAY_MS)) > 0) {}
        save();
    }
}

}  // namespace

void init()
{
    std::string text;
    const char *source = "SD";
    if (storage::on_sd()) text = storage::read(SD_NAME);
    if (text.empty()) {
        text = read_nvs();
        source = "NVS";
    }
    {
        std::lock_guard lock(s_mutex);
        s_current = from_json(text.empty() ? nullptr : text.c_str());
    }
    ESP_LOGI(TAG, "loaded from %s", text.empty() ? "defaults" : source);
    xTaskCreatePinnedToCore(saver_task, app::TASK_SETTINGS.name, app::TASK_SETTINGS.stack, nullptr,
                            app::TASK_SETTINGS.prio, &s_saver, app::TASK_SETTINGS.core);
}

Settings get()
{
    std::lock_guard lock(s_mutex);
    return s_current;
}

void update(const std::function<void(Settings &)> &change)
{
    {
        std::lock_guard lock(s_mutex);
        Settings next = s_current;
        change(next);
        if (next == s_current) return;
        s_current = std::move(next);
        s_revision++;
    }
    if (s_saver) xTaskNotifyGive(s_saver);
}

uint32_t revision() { return s_revision; }

void flush() { save(); }

}  // namespace settings
