#include "storage.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>

#include "app_config.h"
#include "bsp.h"
#include "esp_littlefs.h"
#include "esp_log.h"

namespace storage {
namespace {
const char *TAG = "storage";
bool s_lfs;

std::string path(const char *name)
{
    return std::string(bsp::sd_mounted() ? app::SETTINGS_DIR : app::LFS_MOUNT) + "/" + name;
}
}  // namespace

void init()
{
    esp_vfs_littlefs_conf_t conf = {};
    conf.base_path = app::LFS_MOUNT;
    conf.partition_label = app::LFS_PARTITION;
    conf.format_if_mount_failed = true;
    const esp_err_t err = esp_vfs_littlefs_register(&conf);
    s_lfs = err == ESP_OK;
    if (!s_lfs) ESP_LOGE(TAG, "LittleFS mount failed: %s", esp_err_to_name(err));
}

bool lfs_mounted() { return s_lfs; }
bool on_sd() { return bsp::sd_mounted(); }

std::string read(const char *name)
{
    FILE *f = fopen(path(name).c_str(), "r");
    if (!f) return {};
    std::string text;
    char buf[1024];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) text.append(buf, n);
    fclose(f);
    return text;
}

bool write(const char *name, const std::string &text)
{
    if (bsp::sd_mounted() && mkdir(app::SETTINGS_DIR, 0775) != 0 && errno != EEXIST) return false;
    const std::string p = path(name), tmp = p + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    const bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) fclose(f);
    if (!ok) {
        ESP_LOGE(TAG, "write %s failed", p.c_str());
        return false;
    }
    unlink(p.c_str());  // FAT rename() won't replace an existing file
    if (rename(tmp.c_str(), p.c_str()) != 0) {
        ESP_LOGE(TAG, "rename %s failed (errno %d)", p.c_str(), errno);
        return false;
    }
    return true;
}

}  // namespace storage
