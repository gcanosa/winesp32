#pragma once
// Pure clock helpers: no ESP-IDF, host-tested (test/time_logic_test.cpp).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "settings.h"

namespace timekeep {

// POSIX TZ for a fixed UTC offset (POSIX counts west as positive): +32400 -> "<+09>-9", -10800 -> "<-03>3",
// +19800 -> "<+0530>-5:30".
inline std::string posix_from_offset(int seconds)
{
    const int a = std::abs(seconds), h = a / 3600, m = a % 3600 / 60;
    const char sign = seconds < 0 ? '-' : '+';
    char buf[24];
    if (m) snprintf(buf, sizeof buf, "<%c%02d%02d>%s%d:%02d", sign, h, m, seconds > 0 ? "-" : "", h, m);
    else snprintf(buf, sizeof buf, "<%c%02d>%s%d", sign, h, seconds > 0 ? "-" : "", h);
    return buf;
}

// Does the alarm ring at this local minute? wday: 0 = Sunday.
inline bool alarm_due(const settings::Alarm &a, int wday, int hour, int minute)
{
    return a.on && a.hour == hour && a.minute == minute && (a.days == 0 || (a.days >> wday & 1));
}

// Minutes from now (local wday/hour/minute) to the next ring of any enabled alarm, or -1. A ring this very minute
// counts as a week (or a day, for one-off alarms) away: it has just happened.
inline int minutes_to_next(const std::vector<settings::Alarm> &alarms, int wday, int hour, int minute)
{
    int best = -1;
    for (const settings::Alarm &a : alarms) {
        if (!a.on) continue;
        for (int d = 0; d <= 7; d++) {
            const int t = d * 1440 + a.hour * 60 + a.minute - (hour * 60 + minute);
            if (t <= 0 || (a.days && !(a.days >> ((wday + d) % 7) & 1))) continue;
            best = best < 0 ? t : std::min(best, t);
            break;
        }
    }
    return best;
}

// Seconds from now (local hour:minute:second) to the next hh:mm; a time that is this very minute (or past) means tomorrow.
inline int seconds_until(int hh, int mm, int hour, int minute, int second)
{
    int m = hh * 60 + mm - (hour * 60 + minute);
    if (m <= 0) m += 1440;
    return m * 60 - second;
}

}  // namespace timekeep
