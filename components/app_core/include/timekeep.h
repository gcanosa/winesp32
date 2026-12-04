#pragma once
// Wall clock: SNTP (settings.ntp_server) and the time zone (settings.timezone, or the home city's UTC offset when
// it is empty). localtime() is right everywhere once apply() has run and SNTP has synced.

#include <cstdint>
#include <string>

#include "time_logic.h"

namespace timekeep {

void start();                       // starts SNTP; Wi-Fi calls it when it gets an IP
void apply();                       // after settings.ntp_server / settings.timezone changed (and at boot)
void set_home_offset(int seconds);  // the home city's UTC offset, from the weather service
bool valid();                       // the clock has been set (SNTP synced at least once since boot)
int64_t last_sync();                // epoch seconds of the last SNTP sync, 0 = none yet
std::string zone();                 // the POSIX TZ in effect
bool auto_zone();                   // true while it comes from the home city

}  // namespace timekeep
