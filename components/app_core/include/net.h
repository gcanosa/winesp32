#pragma once
// Background network jobs (weather, geocoding, podcast search, RSS) run one at a time on the `net` task, so only
// one TLS session's memory is in use. get() is the blocking HTTP(S) GET they share.

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace net {

void init();                              // starts the net task
void post(std::function<void()> job);     // runs job on the net task, in order

struct Response {
    int status = 0;     // HTTP status, 0 if the request failed
    std::string body;   // capped at max_bytes (PSRAM when large)
    std::string error;  // set when status is not 2xx
    bool ok() const { return status >= 200 && status < 300; }
};
using Headers = std::vector<std::pair<std::string, std::string>>;
// Blocking GET with redirects and the certificate bundle. Needs ~8 KB of stack (TLS): call it from net jobs.
Response get(const std::string &url, size_t max_bytes, const Headers &headers = {});

std::string url_encode(std::string_view s);

}  // namespace net
