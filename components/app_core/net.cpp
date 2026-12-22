#include "net.h"

#include <algorithm>
#include <deque>
#include <mutex>

#include "app_config.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace net {
namespace {

const char *TAG = "net";
std::mutex s_mutex;
std::deque<std::function<void()>> s_jobs, s_background;  // the second only when the first is empty
bool s_in_background;  // net task only: what kind of job runs now
TaskHandle_t s_task;

void net_task(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            std::function<void()> job;
            {
                std::lock_guard lock(s_mutex);
                s_in_background = s_jobs.empty();
                std::deque<std::function<void()>> &from = s_in_background ? s_background : s_jobs;
                if (from.empty()) break;
                job = std::move(from.front());
                from.pop_front();
            }
            job();
        }
    }
}

struct Sink {
    std::string *body;
    size_t max;
    const std::function<void(std::string_view)> *chunks = nullptr;  // streamed: nothing is stored
    size_t passed = 0;
    bool no_memory = false;
    size_t connected = 0, low = SIZE_MAX;  // internal RAM free once connected (TLS done), and the lowest seen during the GET
};

// A block this size can be had right now? (Without it std::string would throw, and with exceptions off that aborts.)
bool fits(size_t bytes) { return heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT) > bytes + 4096; }

esp_err_t on_event(esp_http_client_event_t *e)
{
    auto *s = static_cast<Sink *>(e->user_data);
    const size_t internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    s->low = std::min(s->low, internal_free);
    if (e->event_id == HTTP_EVENT_ON_CONNECTED) s->connected = internal_free;
    if (e->event_id == HTTP_EVENT_REDIRECT) {  // drop the redirect page's own body
        s->body->clear();
        s->passed = 0;
        if (s->chunks) (*s->chunks)({});
    }
    if (e->event_id != HTTP_EVENT_ON_DATA || s->no_memory) return ESP_OK;
    // A redirect's own page: with automatic redirects HTTP_EVENT_REDIRECT never fires, and that body (Google's favicon
    // 301 sends 341 bytes of HTML) landed in front of the real one, so a picture behind a redirect never decoded.
    if (const int st = esp_http_client_get_status_code(e->client); st >= 300 && st < 400) return ESP_OK;
    const char *data = static_cast<const char *>(e->data);
    if (s->chunks) {
        const size_t take = std::min<size_t>(e->data_len, s->max - std::min(s->max, s->passed));
        if (take) (*s->chunks)(std::string_view(data, take));
        s->passed += take;
        return ESP_OK;
    }
    std::string &body = *s->body;
    const size_t take = std::min<size_t>(e->data_len, s->max - std::min(s->max, body.size()));
    if (!take) return ESP_OK;
    if (body.empty()) {
        // One exact allocation: std::string doubles as it grows, and a 2 MiB cap then asks for 4 MiB that PSRAM can't give.
        const int64_t len = esp_http_client_get_content_length(e->client);
        if (len > 0) {
            const size_t want = std::min<size_t>(size_t(len), s->max) + 1;
            if (!fits(want)) return s->no_memory = true, ESP_OK;
            body.reserve(want);
        }
    }
    // ponytail: chunked replies (no length) still double; the check only turns an abort into "out of memory".
    if (body.capacity() < body.size() + take && !fits(std::max(body.size() + take, 2 * body.capacity()))) return s->no_memory = true, ESP_OK;
    body.append(data, take);
    return ESP_OK;
}

// A reply worth asking for again: a gateway error (radio-browser.info answers 502 from one mirror, and the next try reaches
// another) or a connection that dropped or stalled. Not a 4xx, not a full memory.
bool transient(esp_err_t err, int status)
{
    switch (err) {
    case ESP_OK: return status == 502 || status == 503 || status == 504;
    case ESP_ERR_HTTP_CONNECT:
    case ESP_ERR_HTTP_READ_TIMEOUT:
    case ESP_ERR_HTTP_CONNECTION_CLOSED:
    case ESP_ERR_HTTP_INCOMPLETE_DATA:
    case ESP_ERR_HTTP_EAGAIN: return true;
    default: return false;
    }
}

Response fetch(const std::string &url, size_t max_bytes, const Headers &headers, const std::function<void(std::string_view)> *chunks,
               const std::string *form = nullptr, Keep *keep = nullptr)
{
    Response r;
    const size_t free_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    Sink sink{&r.body, max_bytes, chunks};
    const int64_t t0 = esp_timer_get_time();
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt <= app::NET_RETRIES; attempt++) {
        if (attempt) {  // start over: whatever arrived is dropped (a chunk consumer is told with an empty piece)
            vTaskDelay(pdMS_TO_TICKS(500));
            r = {};
            sink = Sink{&r.body, max_bytes, chunks};
            if (chunks) (*chunks)({});
            ESP_LOGW(TAG, "GET %s: again (try %d)", url.c_str(), attempt + 1);
        }
        esp_http_client_config_t cfg = {};
        cfg.url = url.c_str();
        cfg.timeout_ms = app::STREAM_HTTP_TIMEOUT_MS;
        cfg.user_agent = app::STREAM_USER_AGENT;
        cfg.event_handler = on_event;
        cfg.user_data = &sink;
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
        cfg.buffer_size = 2048;
        cfg.buffer_size_tx = 2048;  // the default 512 bytes is shorter than some redirect URLs
        esp_http_client_handle_t c = keep ? static_cast<esp_http_client_handle_t>(keep->client) : nullptr;
        if (c && (esp_http_client_set_url(c, url.c_str()) != ESP_OK || esp_http_client_set_user_data(c, &sink) != ESP_OK)) {
            keep->close();
            c = nullptr;
        }
        const bool reused = c != nullptr;
        if (!c) c = esp_http_client_init(&cfg);
        if (!c) {
            r.error = "bad URL";
            return r;
        }
        for (const auto &[k, v] : headers) esp_http_client_set_header(c, k.c_str(), v.c_str());
        if (form) {
            esp_http_client_set_method(c, HTTP_METHOD_POST);
            esp_http_client_set_header(c, "Content-Type", "application/x-www-form-urlencoded");
            esp_http_client_set_post_field(c, form->data(), int(form->size()));
        }
        const int64_t tried_at = esp_timer_get_time();
        err = esp_http_client_perform(c);
        r.status = err == ESP_OK ? esp_http_client_get_status_code(c) : 0;
        // kept only when the whole reply was read; a server that has dropped it meanwhile fails once and is retried
        if (keep && err == ESP_OK && !sink.no_memory) keep->client = c;
        else {
            esp_http_client_cleanup(c);
            if (keep) keep->client = nullptr;
        }
        // a kept connection the server closed fails in more ways than a new one (no headers, a failed write): all retried
        if (sink.no_memory || !(transient(err, r.status) || (reused && err != ESP_OK))) break;
        // A host that let the connect time out won't answer the next try either: it only held the net task 8 s more.
        if (err == ESP_ERR_HTTP_CONNECT && esp_timer_get_time() - tried_at >= int64_t(app::STREAM_HTTP_TIMEOUT_MS) * 1000) break;
        if (xTaskGetCurrentTaskHandle() == s_task && s_in_background && waiting()) break;  // someone waits for the network: no more tries now
    }
    if (sink.no_memory) {
        r.status = 0;
        r.body = {};
        r.error = "out of memory";
    } else if (err != ESP_OK) r.error = esp_err_to_name(err);
    else if (!r.ok()) r.error = "HTTP " + std::to_string(r.status);
    ESP_LOG_LEVEL(r.ok() ? ESP_LOG_INFO : ESP_LOG_WARN, TAG,
                  "GET %s: %s, %u bytes, %lld ms; internal RAM free before %u, connected %u, lowest %u, after %u (largest %u)", url.c_str(),
                  r.ok() ? "ok" : r.error.c_str(), unsigned(chunks ? sink.passed : r.body.size()), (long long)((esp_timer_get_time() - t0) / 1000),
                  unsigned(free_before), unsigned(sink.connected), unsigned(sink.low), unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
    return r;
}

}  // namespace

void init()
{
    const auto &t = app::TASK_NET;
    xTaskCreatePinnedToCore(net_task, t.name, t.stack, nullptr, t.prio, &s_task, t.core);
}

void post(std::function<void()> job)
{
    {
        std::lock_guard lock(s_mutex);
        s_jobs.push_back(std::move(job));
    }
    if (s_task) xTaskNotifyGive(s_task);
}

void post_background(std::function<void()> job)
{
    {
        std::lock_guard lock(s_mutex);
        s_background.push_back(std::move(job));
    }
    if (s_task) xTaskNotifyGive(s_task);
}

bool waiting()
{
    std::lock_guard lock(s_mutex);
    return !s_jobs.empty();
}

Response get(const std::string &url, size_t max_bytes, const Headers &headers, Keep *keep)
{
    return fetch(url, max_bytes, headers, nullptr, nullptr, keep);
}

void Keep::close()
{
    if (client) esp_http_client_cleanup(static_cast<esp_http_client_handle_t>(client));
    client = nullptr;
}

Response post_form(const std::string &url, const std::string &form, size_t max_bytes) { return fetch(url, max_bytes, {}, nullptr, &form); }

Response get_chunks(const std::string &url, const std::function<void(std::string_view)> &on_chunk, size_t max_bytes, const Headers &headers)
{
    return fetch(url, max_bytes, headers, &on_chunk);
}

}  // namespace net
