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
std::deque<std::function<void()>> s_jobs;
TaskHandle_t s_task;

void net_task(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            std::function<void()> job;
            {
                std::lock_guard lock(s_mutex);
                if (s_jobs.empty()) break;
                job = std::move(s_jobs.front());
                s_jobs.pop_front();
            }
            job();
        }
    }
}

struct Sink {
    std::string *body;
    size_t max;
};

esp_err_t on_event(esp_http_client_event_t *e)
{
    auto *s = static_cast<Sink *>(e->user_data);
    if (e->event_id == HTTP_EVENT_ON_DATA && s->body->empty()) {
        // One exact allocation: std::string doubles as it grows, and a big feed (3 MB, capped at 2 MiB) then asks for a
        // 4 MiB block that PSRAM can't give (bad_alloc, abort). ponytail: chunked replies (no length) still double.
        const int64_t len = esp_http_client_get_content_length(e->client);
        if (len > 0) s->body->reserve(std::min<size_t>(size_t(len), s->max) + 1);
    }
    if (e->event_id == HTTP_EVENT_ON_DATA && s->body->size() < s->max)
        s->body->append(static_cast<const char *>(e->data), std::min<size_t>(e->data_len, s->max - s->body->size()));
    if (e->event_id == HTTP_EVENT_REDIRECT) s->body->clear();  // drop the redirect page's own body
    return ESP_OK;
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

Response get(const std::string &url, size_t max_bytes, const Headers &headers)
{
    Response r;
    Sink sink{&r.body, max_bytes};
    esp_http_client_config_t cfg = {};
    cfg.url = url.c_str();
    cfg.timeout_ms = app::STREAM_HTTP_TIMEOUT_MS;
    cfg.user_agent = app::STREAM_USER_AGENT;
    cfg.event_handler = on_event;
    cfg.user_data = &sink;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.buffer_size = 2048;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) {
        r.error = "bad URL";
        return r;
    }
    for (const auto &[k, v] : headers) esp_http_client_set_header(c, k.c_str(), v.c_str());
    const int64_t t0 = esp_timer_get_time();
    const esp_err_t err = esp_http_client_perform(c);
    r.status = err == ESP_OK ? esp_http_client_get_status_code(c) : 0;
    esp_http_client_cleanup(c);
    if (err != ESP_OK) r.error = esp_err_to_name(err);
    else if (!r.ok()) r.error = "HTTP " + std::to_string(r.status);
    if (!r.ok())
        ESP_LOGW(TAG, "GET %s: %s after %lld ms, %u bytes, internal heap %u (largest %u)", url.c_str(), r.error.c_str(),
                 (long long)((esp_timer_get_time() - t0) / 1000), unsigned(r.body.size()),
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
    return r;
}

}  // namespace net
