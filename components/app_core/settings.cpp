// Settings storage: JSON on SD (primary, user-editable) plus an NVS copy (fallback when no card).
// Saves run in a small task, debounced, so turning the volume knob doesn't write flash on every click.
#include <sys/stat.h>

#include <cerrno>
#include <cstdio>
#include <mutex>

#include "bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "settings.h"

namespace settings {
namespace {

const char *TAG = "settings";
constexpr char NVS_KEY[] = "settings";
std::mutex s_mutex;
Settings s_current;
TaskHandle_t s_saver;

std::string read_sd()
{
    FILE *f = fopen(app::SETTINGS_FILE, "r");
    if (!f) return {};
    std::string text;
    char buf[512];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) text.append(buf, n);
    fclose(f);
    return text;
}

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

// Write to a temp file and swap it in, so a power cut mid-write leaves the old file (or the NVS copy) intact.
void write_sd(const std::string &json)
{
    if (mkdir(app::SETTINGS_DIR, 0775) != 0 && errno != EEXIST) {
        ESP_LOGE(TAG, "mkdir %s failed (errno %d)", app::SETTINGS_DIR, errno);
        return;
    }
    const std::string tmp = std::string(app::SETTINGS_FILE) + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    const bool ok = f && fwrite(json.data(), 1, json.size(), f) == json.size();
    if (f) fclose(f);
    if (!ok) {
        ESP_LOGE(TAG, "SD write failed");
        return;
    }
    unlink(app::SETTINGS_FILE);  // FAT rename() won't replace an existing file
    if (rename(tmp.c_str(), app::SETTINGS_FILE) != 0) ESP_LOGE(TAG, "SD rename failed (errno %d)", errno);
}

void save()
{
    const std::string json = to_json(get());
    write_nvs(json);
    if (bsp::sd_mounted()) write_sd(json);
    ESP_LOGI(TAG, "saved (%u bytes)%s", unsigned(json.size()), bsp::sd_mounted() ? "" : ", NVS only");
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
    if (bsp::sd_mounted()) text = read_sd();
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
    }
    if (s_saver) xTaskNotifyGive(s_saver);
}

void flush() { save(); }

}  // namespace settings
