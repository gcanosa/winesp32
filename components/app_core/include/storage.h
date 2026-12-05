#pragma once
// Data files (stations, podcasts, resume positions): on the SD card when one is mounted, else on the LittleFS
// `storage` partition. Settings keep their own SD + NVS scheme (settings.h).

#include <string>

namespace storage {

void init();        // mounts LittleFS (formatting it on first use). Call after bsp::init().
bool lfs_mounted();
bool on_sd();       // files go to the SD card; false: internal flash, whose writes pause both cores (audio gaps)
std::string read(const char *name);                       // "" if missing
bool write(const char *name, const std::string &text);    // atomic: temp file, then rename

}  // namespace storage
