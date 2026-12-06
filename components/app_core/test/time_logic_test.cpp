// Host check for the clock helpers (run by tools/host_tests.sh).
#include <cassert>
#include <cstdio>

#include "time_logic.h"

int main()
{
    using namespace timekeep;
    assert(posix_from_offset(32400) == "<+09>-9");
    assert(posix_from_offset(-10800) == "<-03>3");
    assert(posix_from_offset(19800) == "<+0530>-5:30");
    assert(posix_from_offset(-12600) == "<-0330>3:30");
    assert(posix_from_offset(0) == "<+00>0");

    settings::Alarm weekdays{7, 30, 0b0111110, true, "", "", ""};  // Mon..Fri
    assert(alarm_due(weekdays, 1, 7, 30) && !alarm_due(weekdays, 0, 7, 30) && !alarm_due(weekdays, 1, 7, 31));
    settings::Alarm once{22, 0, 0, true, "", "", ""};
    assert(alarm_due(once, 6, 22, 0));
    once.on = false;
    assert(!alarm_due(once, 6, 22, 0));

    // Friday 08:00 -> next weekday alarm is Monday 07:30: 2 days + 23.5 h.
    assert(minutes_to_next({weekdays}, 5, 8, 0) == 2 * 1440 + 23 * 60 + 30);
    assert(minutes_to_next({weekdays}, 1, 7, 0) == 30);
    assert(minutes_to_next({weekdays}, 1, 7, 30) == 1440);              // just rang: tomorrow
    assert(minutes_to_next({{6, 0, 0, true, "", "", ""}}, 3, 7, 0) == 23 * 60);  // one-off: tomorrow 06:00
    assert(minutes_to_next({once}, 3, 7, 0) == -1);
    assert(minutes_to_next({{6, 0, 0b0000001, true, "", "", ""}}, 0, 5, 0) == 60);  // Sunday only, later today
    assert(seconds_until(23, 0, 22, 30, 0) == 1800 && seconds_until(23, 0, 22, 30, 15) == 1785);
    assert(seconds_until(7, 0, 23, 0, 0) == 8 * 3600 && seconds_until(22, 30, 22, 30, 10) == 86400 - 10);
    puts("time_logic: OK");
}
