#pragma once
// Cross-site request check. No ESP-IDF headers: host-tested (test/origin_logic_test.cpp).
#include <string_view>
#include <strings.h>

namespace web {

// Whether a browser's Origin ("http://192.168.1.50") is the site the request went to (Host: "192.168.1.50"). "null"
// (a sandboxed page, a local file) is not.
inline bool same_origin(std::string_view origin, std::string_view host)
{
    const size_t at = origin.find("://");
    if (at == std::string_view::npos || host.empty()) return false;
    origin.remove_prefix(at + 3);
    return origin.size() == host.size() && strncasecmp(origin.data(), host.data(), host.size()) == 0;
}

}  // namespace web
