#pragma once
// Version compare for the GitHub update check. No ESP-IDF headers: host-tested (test/update_logic_test.cpp).
#include <cstdio>
#include <string>

namespace update {

// "v1.2.3", "1.2.3" or git describe's "v1.2.3-4-gabc1234-dirty" -> 1002003; -1 for anything else (a bare commit hash).
inline long version_number(const std::string &v)
{
    int a, b, c;
    const char *s = v.c_str() + (v.starts_with('v') ? 1 : 0);
    if (std::sscanf(s, "%d.%d.%d", &a, &b, &c) != 3 || a < 0 || b < 0 || c < 0) return -1;
    return a * 1000000L + b * 1000L + c;
}

// A release beats an untagged dev build; a build past a tag ("v1.0.0-3-g...") counts as that tag.
inline bool newer(const std::string &latest, const std::string &current)
{
    const long l = version_number(latest);
    return l >= 0 && l > version_number(current);
}

}  // namespace update
