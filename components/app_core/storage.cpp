#include "storage.h"

#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <map>
#include <mutex>

#include "app_config.h"
#include "bsp.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "net.h"
#include "nvs.h"
#include "settings.h"

namespace storage {
namespace {

const char *TAG = "storage";
constexpr char HOME_KEY[] = "data_home";  // NVS: where the newest data is, "sd:<card serial>" or "internal"
constexpr char INTERNAL[] = "internal";

std::recursive_mutex s_mutex;  // every file operation and the card state
bool s_lfs, s_on_sd;
std::string s_home;
std::map<std::string, std::string> s_pending;  // not in internal flash yet: written to the card, or held while audio plays
int64_t s_mirror_after_us;  // after a failed copy to internal flash (full?): not on every poll
std::atomic<Question> s_question{Question::None};
std::atomic<FormatState> s_format{FormatState::Idle};
std::atomic<int64_t> s_format_end_us;  // esp_timer, when Done / Failed was set
bool (*s_quiet)();
esp_timer_handle_t s_poll;

std::string sd_path(const char *name) { return std::string(app::SETTINGS_DIR) + "/" + name; }
std::string lfs_path(const char *name) { return std::string(app::LFS_MOUNT) + "/" + name; }
bool exists(const std::string &path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

std::string read_file(const std::string &path)
{
    FILE *f = fopen(path.c_str(), "r");
    if (!f) f = fopen((path + ".tmp").c_str(), "r");  // power cut between write_file()'s unlink and rename
    if (!f) return {};
    std::string text;
    char buf[1024];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) text.append(buf, n);
    fclose(f);
    return text;
}

// Temp file, then rename: a power cut mid-write leaves the old file.
bool write_file(const std::string &path, const std::string &text)
{
    const std::string tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f && fclose(f) != 0) ok = false;  // a full disk may only show here
    if (!ok) {
        unlink(tmp.c_str());
        ESP_LOGE(TAG, "write %s failed", path.c_str());
        return false;
    }
    if (rename(tmp.c_str(), path.c_str()) == 0) return true;  // LittleFS replaces in one step
    unlink(path.c_str());  // FAT rename() won't replace an existing file
    if (rename(tmp.c_str(), path.c_str()) != 0) {
        ESP_LOGE(TAG, "rename %s failed (errno %d)", path.c_str(), errno);
        return false;
    }
    return true;
}

bool sd_dir() { return mkdir(app::SETTINGS_DIR, 0775) == 0 || errno == EEXIST; }
std::string card_home() { return "sd:" + std::to_string(bsp::sd_serial()); }

bool any_data(std::string (*path)(const char *))
{
    for (const char *name : app::DATA_FILES)
        if (exists(path(name))) return true;
    return false;
}

void set_home(const std::string &home)
{
    if (home == s_home) return;
    s_home = home;
    nvs_handle_t h;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_str(h, HOME_KEY, home.c_str());
    nvs_commit(h);
    nvs_close(h);
}

std::string load_home()
{
    nvs_handle_t h;
    char buf[32] = "";
    size_t len = sizeof buf;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return {};
    if (nvs_get_str(h, HOME_KEY, buf, &len) != ESP_OK) buf[0] = 0;
    nvs_close(h);
    return buf;
}

// The card's files written since the last copy, to internal flash. Caller holds the lock.
void mirror()
{
    const size_t copied = std::erase_if(s_pending, [](const auto &p) { return write_file(lfs_path(p.first.c_str()), p.second); });
    if (copied) ESP_LOGI(TAG, "%u file(s) copied to internal flash", unsigned(copied));
    s_mirror_after_us = s_pending.empty() ? 0 : esp_timer_get_time() + app::STORAGE_RETRY_S * 1000000;
}

// Writes held back while audio played, once it is quiet; what didn't fit is kept in RAM and tried again now and then.
void mirror_if_quiet()
{
    if (!s_pending.empty() && s_quiet && s_quiet() && esp_timer_get_time() >= s_mirror_after_us) mirror();
}

// The card went away while in use: internal flash from here on, with everything RAM wrote. Caller holds the lock.
void fail_over()
{
    ESP_LOGW(TAG, "SD card gone: data to internal flash");
    s_on_sd = false;
    bsp::sd_unmount();
    mirror();
    set_home(INTERNAL);
    s_question = Question::Removed;
}

// Internal data onto the card (its older files kept as *.old), then use it. Caller holds the lock.
bool move_to_sd()
{
    if (!sd_dir()) return false;
    for (const char *name : app::DATA_FILES) {
        const std::string to = sd_path(name), old = to + ".old";
        if (exists(to)) unlink(old.c_str()), rename(to.c_str(), old.c_str());
        const auto held = s_pending.find(name);  // newer than internal flash, if audio held it back
        const std::string text = held != s_pending.end() ? held->second : read_file(lfs_path(name));
        if (!text.empty() && !write_file(to, text)) return false;
    }
    s_on_sd = true;
    s_pending.clear();
    set_home(card_home());
    ESP_LOGI(TAG, "data moved to the SD card");
    return true;
}

// A card was mounted, at boot or by the poll: use it, or ask first. Caller holds the lock.
void card_found(bool boot)
{
    const bool newest = s_home == card_home(), sd_data = any_data(sd_path), lfs_data = any_data(lfs_path);
    if (!newest && lfs_data) {
        s_question = Question::UseSd;  // internal flash holds data the card may not have: ask before using it
        return;
    }
    // This card was last in use (nothing newer since), or there is nothing internal to keep.
    if (!sd_data) {
        move_to_sd();  // a new card, or its folder went missing: give it the internal copy
    } else if (!boot) {
        s_question = Question::Restart;  // what runs came from internal flash: load the card's newer data
    } else {
        s_on_sd = true;
        set_home(card_home());
        for (const char *name : app::DATA_FILES)  // internal flash gets the card's copy when things are quiet
            if (std::string text = read_file(sd_path(name)); !text.empty()) s_pending[name] = std::move(text);
    }
}

// Net task, every STORAGE_POLL_S: a card that came or went, and the copy to internal flash while nothing plays.
void poll()
{
    if (s_format == FormatState::Running) return;  // the card is being erased: not a pull-out
    std::lock_guard lock(s_mutex);
    if (bsp::sd_mounted()) {
        if (bsp::sd_present()) {
            mirror_if_quiet();
        } else if (s_on_sd) {
            fail_over();
        } else {
            bsp::sd_unmount();  // an unused (ejected or declined) card came out
            Question q = Question::UseSd;
            s_question.compare_exchange_strong(q, Question::None);
            q = Question::Restart;
            s_question.compare_exchange_strong(q, Question::None);
        }
        return;
    }
    mirror_if_quiet();
    if (bsp::sd_mount()) card_found(false);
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
    std::lock_guard lock(s_mutex);
    s_home = load_home();
    if (bsp::sd_mounted()) card_found(true);
    ESP_LOGI(TAG, "data on %s", s_on_sd ? "the SD card" : "internal flash");
}

void start(bool (*quiet)())
{
    s_quiet = quiet;
    for (const char *tag : {"sdmmc_common", "vfs_fat_sdmmc", "sd"}) esp_log_level_set(tag, ESP_LOG_NONE);  // the poll's misses
    esp_timer_create_args_t args = {};
    args.callback = [](void *) { net::post(poll); };
    args.name = "storage";
    esp_timer_create(&args, &s_poll);
    esp_timer_start_periodic(s_poll, uint64_t(app::STORAGE_POLL_S) * 1000000);
}

bool on_sd() { return s_on_sd; }
bool card_unused() { return bsp::sd_mounted() && !s_on_sd; }

std::string read(const char *name)
{
    std::lock_guard lock(s_mutex);
    if (!s_on_sd)
        if (const auto it = s_pending.find(name); it != s_pending.end()) return it->second;  // newer than the file
    return read_file(s_on_sd ? sd_path(name) : lfs_path(name));
}

bool write(const char *name, const std::string &text)
{
    std::lock_guard lock(s_mutex);
    if (s_on_sd) {
        s_pending[name] = text;  // for internal flash later, whatever happens here
        if (sd_dir() && write_file(sd_path(name), text)) return true;
        if (bsp::sd_present()) return false;  // a write error, the card is still in: keep using it
        fail_over();  // pulled out: this file and the pending ones go to internal flash
        return true;
    }
    set_home(INTERNAL);  // internal flash holds the newest data now (one NVS write, the first time)
    // A flash write pauses both cores: an audible gap. While audio plays, the poll writes it once things are quiet.
    if (s_quiet && !s_quiet()) {
        s_pending[name] = text;
        return true;
    }
    s_pending.erase(name);
    return write_file(lfs_path(name), text);
}

bool write_sd_only(const char *name, const std::string &text)
{
    std::lock_guard lock(s_mutex);
    if (!s_on_sd) return false;
    if (sd_dir() && write_file(sd_path(name), text)) return true;
    if (!bsp::sd_present()) fail_over();
    return false;
}

void flush()
{
    std::lock_guard lock(s_mutex);
    mirror();
}

Question take_question() { return s_question.exchange(Question::None); }

void use_sd()
{
    {
        std::lock_guard lock(s_mutex);
        if (s_on_sd || !bsp::sd_mounted() || !move_to_sd()) return;
    }
    settings::flush();  // settings.json too
}

void eject()
{
    std::lock_guard lock(s_mutex);
    if (!s_on_sd) return;
    mirror();
    s_on_sd = false;  // stays mounted, unused: the poll unmounts it once it is out
    set_home(INTERNAL);
    s_question = Question::Ejected;
    ESP_LOGI(TAG, "SD card ejected");
}

FormatState format_state()
{
    const FormatState s = s_format;
    if ((s == FormatState::Done || s == FormatState::Failed) && esp_timer_get_time() - s_format_end_us > 60 * 1000000LL) return FormatState::Idle;
    return s;
}

void format_sd()
{
    {
        std::lock_guard lock(s_mutex);
        if (s_format == FormatState::Running) return;
        if (!bsp::sd_mounted()) {
            s_format_end_us = esp_timer_get_time();
            s_format = FormatState::Failed;
            return;
        }
        s_format = FormatState::Running;
        if (s_on_sd) {  // what the card held for us goes to internal flash, and everything else too from here on
            mirror();
            s_on_sd = false;
            set_home(INTERNAL);
        }
    }
    ESP_LOGW(TAG, "formatting the SD card");
    const bool ok = bsp::sd_format();  // the lock is free meanwhile: writes go to internal flash
    std::lock_guard lock(s_mutex);
    if (ok) card_found(false);  // blank card: use it again (or ask, when internal flash holds data)
    else bsp::sd_unmount();     // the poll tries to mount it again
    s_format_end_us = esp_timer_get_time();
    s_format = ok ? FormatState::Done : FormatState::Failed;
    ESP_LOGI(TAG, "format %s", ok ? "done" : "failed");
}

}  // namespace storage
