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
// For refreshes nobody waits for: runs once no post() job is left. A long one does a piece and posts the rest again.
void post_background(std::function<void()> job);
bool waiting();                           // a post() job is waiting its turn

struct Response {
    int status = 0;     // HTTP status, 0 if the request failed
    std::string body;   // capped at max_bytes (PSRAM when large)
    std::string error;  // set when status is not 2xx
    bool ok() const { return status >= 200 && status < 300; }
};
using Headers = std::vector<std::pair<std::string, std::string>>;
// A connection kept open between get()s to the same host (no new TLS handshake). Use it from one task at a time.
struct Keep {
    void *client = nullptr;
    Keep() = default;
    Keep(const Keep &) = delete;
    Keep &operator=(const Keep &) = delete;
    ~Keep() { close(); }
    void close();
};
// Blocking GET with redirects and the certificate bundle. Needs ~8 KB of stack (TLS): call it from net jobs.
Response get(const std::string &url, size_t max_bytes, const Headers &headers = {}, Keep *keep = nullptr);
// The same as a POST of a form body ("a=1&b=2", already encoded): for sites that answer only POST (SHOUTcast's directory).
Response post_form(const std::string &url, const std::string &form, size_t max_bytes);
// The same, handing the body over piece by piece as it arrives instead of holding it (a 3 MB feed needs no 3 MB block).
// An empty piece means start over (a redirect). Response::body stays empty; max_bytes still caps what is passed on.
Response get_chunks(const std::string &url, const std::function<void(std::string_view)> &on_chunk, size_t max_bytes,
                    const Headers &headers = {});

}  // namespace net
