// Audio engine: the `stream` task (core 0) fills a PSRAM ring buffer from HTTP; the `audio` task (core 1)
// decodes it and writes I2S. They hand over through atomics: the stream task bumps s_session whenever it
// resets the pipeline (new URL, seek, stop) and waits until the audio task has let go of the old session.
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <deque>
#include <sys/time.h>
#include <mutex>
#include <optional>
#include <vector>

#include "audio.h"
#include "audio_logic.h"
#include "esp_attr.h"
#include "esp_audio_dec_default.h"
#include "esp_audio_simple_dec_default.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include "miniz.h"
#include "output.h"
#include "settings.h"

namespace audio {
namespace {

using namespace detail;
const char *TAG = "audio";

enum class Cmd : uint8_t { Play, Stop, Seek };
struct Request {
    Cmd cmd;
    std::string url;
    uint32_t ms;
    int speed = 100;
};

std::mutex s_mutex;  // guards s_status, s_levels, s_request
Status s_status;
Levels s_levels;
Request s_request;
std::atomic<bool> s_has_request;
TaskHandle_t s_stream_task;
StreamBufferHandle_t s_ring;
size_t s_ring_size;

std::atomic<uint32_t> s_session;          // bumped by the stream task at every pipeline reset
std::atomic<uint32_t> s_audio_ack;        // last session the audio task has let go of
std::atomic<bool> s_feeding;              // this session's format is known and data is arriving
std::atomic<bool> s_eos;                  // the producer reached the end of a file
std::atomic<Format> s_format;
std::atomic<size_t> s_prebuffer;
std::atomic<uint32_t> s_starved_at;       // tick when the decoder ran dry and began rebuffering, 0 = it isn't

// A fresh connection gets the full STREAM_STARVED_RECONNECT_MS; only if the audio task is still waiting (it clears
// the mark when fed, and that must win).
void restart_starve_clock()
{
    uint32_t at = s_starved_at;
    if (at) s_starved_at.compare_exchange_strong(at, xTaskGetTickCount() | 1);
}
std::atomic<uint32_t> s_base_ms;          // position of the session's first byte
std::atomic<uint32_t> s_total;            // file size in bytes, 0 for live streams
std::atomic<uint32_t> s_audio_start;      // bytes before the first audio frame (ID3 tag)
std::atomic<uint32_t> s_bitrate;          // bits/s from the decoder, for byte-offset seeks
std::atomic<uint32_t> s_resume_ms;        // start position waiting for the bitrate (0 = none)
std::atomic<bool> s_paused;
std::atomic<int> s_speed{100};            // percent, see play()
std::atomic<int> s_volume;
std::atomic<int> s_balance;
std::atomic<float> s_fade{1.f};
// farewell(): set before s_farewell, not changed after.
struct {
    const int16_t *pcm;
    size_t frames;
    uint32_t fade_ms, at_ms;  // the music's fade, and when the clip comes in over it
} s_bye;
std::atomic<bool> s_farewell;
settings::Eq s_eq;                 // under s_mutex
std::atomic<uint32_t> s_eq_rev;    // bumped by set_eq(); the audio task reconfigures when it changes
constexpr int ALARM_OFF = -1, ALARM_STREAM = -2;
std::atomic<int> s_alarm{ALARM_OFF};  // ALARM_OFF, ALARM_STREAM (the station fades in) or an app::AlarmTone
std::atomic<uint32_t> s_alarm_at;     // tick count when it started

// Audio task only.
uint32_t s_out_rate;  // the output's sample rate, 0 = never started
struct {
    ToneGen tone;          // the ringing alarm's sound
    uint32_t started = 0;  // s_alarm_at it was started for
    float duck = 1;        // music gain under the tone, gliding
    float fade = 1;        // set_fade(), gliding
    float side[2] = {1, 1};  // balance, left and right, gliding
    float carry[2] = {};     // to_pcm16()
    uint32_t bye = 0;      // frames since farewell()
} s_mix;

// A live stream's titles wait until their audio is heard (the ring holds up to half a minute of it). Applied by status().
struct Title {
    uint32_t at;  // bytes put in the ring before it
    std::string text;
    bool joined;  // the first of a connection: that song was already on
    int into_ms;  // how far into the song it was sent, -1 = not known
};
std::deque<Title> s_titles;          // under s_mutex
std::atomic<uint32_t> s_sent;        // bytes put in the ring this session (wraps)
// The s_sent at which a new connection goes on after a lost one: half a frame, then the middle of another. The AAC decoder
// takes the two for one and, with HE-AAC, gives noise for good ("robotic"), so it is replaced there. 0 = none.
// ponytail: only the last one; a second drop within one ring of audio leaves the noise until that one is reached.
std::atomic<uint32_t> s_splice;

// Under s_mutex. The same title sent again changes nothing (the song goes on), unless it tells where in a joined song we are.
void show_title(Title t, uint32_t ago_ms = 0)
{
    if (t.text == s_status.title && (!s_status.title_joined || t.into_ms < 0)) return;
    s_status.title = std::move(t.text);
    s_status.title_ms = int32_t(s_status.position_ms) - int32_t(ago_ms) - std::max(t.into_ms, 0);
    s_status.title_joined = t.joined && t.into_ms < 0;
}

// Stream task. first: of this connection. A session's very first title shows at once: there is nothing on screen to keep.
void queue_title(std::string text, bool first, int into_ms = -1)
{
    std::lock_guard lock(s_mutex);
    if (first && s_status.title.empty() && s_titles.empty()) return show_title({0, std::move(text), true, into_ms});
    s_titles.push_back({s_sent, std::move(text), first, into_ms});
}

template <typename F> void edit_status(F f)
{
    std::lock_guard lock(s_mutex);
    f(s_status);
}
void set_state(State st) { edit_status([st](Status &s) { s.state = st; }); }
// Retrying: the screen says why ("cannot connect", "connection lost"), not only RECONNECTING.
// A paused file stays Paused: it reconnects behind the scenes, and play has to find it paused to go on.
void set_reconnecting(const std::string &why)
{
    edit_status([&](Status &s) {
        s.joined_at = 0;
        if (!s_paused) s.state = State::Reconnecting, s.error = why;
    });
}

// yield: the engine's own request, dropped when the user's is already waiting in the single slot.
void request(Cmd cmd, const std::string &url = {}, uint32_t ms = 0, bool yield = false, int speed = 100)
{
    {
        std::lock_guard lock(s_mutex);
        if (yield && s_has_request) return;
        s_request = {cmd, url, ms, speed};
        s_has_request = true;
    }
    xTaskNotifyGive(s_stream_task);
}

bool take_request(Request &r)
{
    std::lock_guard lock(s_mutex);
    if (!s_has_request) return false;
    r = std::move(s_request);
    s_has_request = false;
    return true;
}

bool seekable_format() { return s_format == Format::MP3 || s_format == Format::AAC; }

// ---------------------------------------------------------------------------------------------- stream task

void reset_pipeline()
{
    s_feeding = false;
    s_eos = false;
    const uint32_t next = s_session + 1;
    s_session = next;
    for (int i = 0; i < 200 && s_audio_ack != next; i++) vTaskDelay(pdMS_TO_TICKS(5));
    std::lock_guard lock(s_mutex);  // status() compares these
    xStreamBufferReset(s_ring);  // safe: the audio task is no longer reading
    s_titles.clear();
    s_sent = 0;
    s_splice = 0;
}

struct Headers {
    int metaint = 0;
    int bitrate_kbps = 0;
    std::string name, content_type, location;
};

esp_err_t on_http_event(esp_http_client_event_t *e)
{
    if (e->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
    auto *h = static_cast<Headers *>(e->user_data);
    if (!strcasecmp(e->header_key, "icy-metaint")) h->metaint = atoi(e->header_value);
    else if (!strcasecmp(e->header_key, "icy-br")) h->bitrate_kbps = atoi(e->header_value);
    else if (!strcasecmp(e->header_key, "icy-name")) h->name = e->header_value;
    else if (!strcasecmp(e->header_key, "content-type")) h->content_type = e->header_value;
    else if (!strcasecmp(e->header_key, "location")) h->location = e->header_value;
    return ESP_OK;
}

void close_client(esp_http_client_handle_t c)
{
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
}

// RTP (Portugal) sends about half of its playlists gzipped, asked for or not: unpacked in place, by the ROM's tinfl.
void gunzip(std::string &body)
{
    const size_t at = gzip_data_offset(body);
    if (!at) return;
    uint32_t size;  // the last 4 bytes
    memcpy(&size, body.data() + body.size() - 4, 4);
    if (!size || size > app::PLAYLIST_MAX_BYTES) return;
    auto *inf = static_cast<tinfl_decompressor *>(heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM));  // ~11 KB
    if (!inf) return;
    tinfl_init(inf);
    std::string out(size, '\0');
    auto *const to = reinterpret_cast<uint8_t *>(out.data());
    size_t in = body.size() - at - 8, got = size;
    if (tinfl_decompress(inf, reinterpret_cast<const uint8_t *>(body.data()) + at, &in, to, to, &got,
                         TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == TINFL_STATUS_DONE && got == size)
        body = std::move(out);
    heap_caps_free(inf);
}

// Stream task only: the servers of the last .m3u / .pls opened this session, and the one in use. When it doesn't answer,
// run_session() goes to the next (SHOUTcast stations list several, and the first may be down).
std::vector<std::string> s_servers;
size_t s_server;

// Opens url at a byte offset, following redirects and .m3u/.pls playlists (url is updated to the final one).
// On failure returns nullptr with *error set; *permanent means retrying won't help (4xx, bad playlist).
// An HLS playlist also returns nullptr, with its text in *hls. `raw` returns whatever the URL serves, playlists
// included, unread.
esp_http_client_handle_t connect(std::string &url, uint32_t offset, Headers &h, int &code, int64_t &length,
                                 std::string *error, bool *permanent, std::string *hls = nullptr, bool raw = false)
{
    *permanent = false;
    const size_t free_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    for (int hop = 0; hop <= app::STREAM_MAX_REDIRECTS; hop++) {
        if (hop && s_has_request) {  // another station was picked meanwhile: don't wait for the rest of the chain
            *error = "cancelled";
            return nullptr;
        }
        esp_http_client_config_t cfg = {};
        cfg.url = url.c_str();
        cfg.timeout_ms = app::STREAM_HTTP_TIMEOUT_MS;
        cfg.buffer_size = 4096;
        cfg.buffer_size_tx = 4096;  // redirects to ad-tracking URLs run to 2 KB: "Out of buffer" at 1 KB
        cfg.user_agent = app::STREAM_USER_AGENT;
        cfg.event_handler = on_http_event;
        cfg.user_data = &h;
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        if (!c) {
            *error = "bad URL";
            *permanent = true;
            return nullptr;
        }
        esp_http_client_set_header(c, "Icy-MetaData", "1");
        if (offset > 0) {
            char range[32];
            snprintf(range, sizeof range, "bytes=%lu-", (unsigned long)offset);
            esp_http_client_set_header(c, "Range", range);
        }
        h = {};
        if (esp_http_client_open(c, 0) != ESP_OK) {
            *error = "cannot connect";
            esp_http_client_cleanup(c);
            return nullptr;
        }
        ESP_LOGI(TAG, "open: internal RAM free %u -> %u", unsigned(free_before), unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
        length = esp_http_client_fetch_headers(c);
        code = esp_http_client_get_status_code(c);
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            // esp_http_client_get_url() drops the ?query, and signed audio links (?secure=...) then answer 403, so use the
            // Location header itself: absolute as is, "/path" on the current origin.
            // ponytail: a path-relative Location ("next.mp3") still goes through get_url (no query).
            std::string next = h.location;
            if (next.rfind("/", 0) == 0 && next.rfind("//", 0) != 0) {
                const size_t host = url.find("://");
                const size_t slash = host == std::string::npos ? host : url.find('/', host + 3);
                next = slash == std::string::npos ? std::string() : url.substr(0, slash) + next;
            }
            if (next.rfind("http", 0) != 0) {
                esp_http_client_set_redirection(c);
                EXT_RAM_BSS_ATTR static char fallback[2048];  // tracking redirect URLs run to 500+ characters
                esp_http_client_get_url(c, fallback, sizeof fallback);
                next = fallback;
            }
            ESP_LOGI(TAG, "redirect %d -> %s", code, next.c_str());
            url = std::move(next);
            close_client(c);
            continue;
        }
        if (code >= 400) {
            *error = "HTTP " + std::to_string(code);
            *permanent = code < 500 && code != 408 && code != 429;
            close_client(c);
            return nullptr;
        }
        if (raw || detect_format(h.content_type, url) != Format::Playlist) return c;

        std::string body;
        char buf[512];
        for (int n; body.size() < app::PLAYLIST_MAX_BYTES && (n = esp_http_client_read(c, buf, sizeof buf)) > 0;) body.append(buf, n);
        close_client(c);
        gunzip(body);
        if (hls && is_hls(body)) {
            *hls = std::move(body);
            *error = "HLS";
            return nullptr;
        }
        s_servers = playlist_urls(body);
        s_server = 0;
        if (s_servers.empty()) {
            *error = "empty playlist";
            *permanent = true;
            return nullptr;
        }
        url = s_servers[0];
        ESP_LOGI(TAG, "playlist -> %s (%u servers)", url.c_str(), unsigned(s_servers.size()));
    }
    *error = "too many redirects";
    *permanent = true;
    return nullptr;
}

// HLS (stream task only): one keep-alive connection carries the playlist reloads and every segment, so the TLS
// handshake (CPU on core 0, at a priority above LVGL: the screen stalled) happens once per session, not about three
// times every target duration. Redirects are followed on it; a connection the server dropped, or that answers anything
// else, is replaced by a fresh one from connect().
esp_http_client_handle_t s_hls_conn;

void hls_drop()
{
    if (s_hls_conn) close_client(s_hls_conn);
    s_hls_conn = nullptr;
}

esp_http_client_handle_t hls_get(std::string &url, Headers &h, std::string *error)
{
    if (s_hls_conn) {
        esp_http_client_set_user_data(s_hls_conn, &h);  // the handler still pointed at the last caller's Headers
        // Redirects are followed on the same connection too: ad-inserting servers (Rock FM) 301 every segment to
        // another path on the same host, and a fresh TLS connection for each cut the audio.
        for (int hop = 0; hop <= app::STREAM_MAX_REDIRECTS; hop++) {
            h = {};
            if (esp_http_client_set_url(s_hls_conn, url.c_str()) != ESP_OK || esp_http_client_open(s_hls_conn, 0) != ESP_OK ||
                esp_http_client_fetch_headers(s_hls_conn) < 0)
                break;
            const int code = esp_http_client_get_status_code(s_hls_conn);
            if (code == 200) return s_hls_conn;
            const bool absolute = h.location.rfind("http", 0) == 0, rooted = h.location.rfind("/", 0) == 0 && h.location.rfind("//", 0) != 0;
            if ((code != 301 && code != 302 && code != 307 && code != 308) || !(absolute || rooted)) break;
            int discarded = 0;
            if (esp_http_client_flush_response(s_hls_conn, &discarded) != ESP_OK || !esp_http_client_is_persistent_connection(s_hls_conn)) break;
            if (rooted) {
                const size_t slash = url.find('/', url.find("://") + 3);
                if (slash == std::string::npos) break;
                url = url.substr(0, slash) + h.location;
            } else
                url = h.location;
        }
        hls_drop();
    }
    int code;
    int64_t length;
    bool permanent;
    s_hls_conn = connect(url, 0, h, code, length, error, &permanent, nullptr, true);
    if (s_hls_conn) ESP_LOGI(TAG, "HLS: new connection");
    return s_hls_conn;
}

// After a response: kept open only when it was read to the end and the server keeps the connection.
void hls_done(bool complete)
{
    if (!complete || !esp_http_client_is_persistent_connection(s_hls_conn)) hls_drop();
}

// Downloads a text file (HLS playlist reloads). url is updated if redirected.
bool fetch_text(std::string &url, std::string &body, std::string *error)
{
    Headers h;
    esp_http_client_handle_t c = hls_get(url, h, error);
    if (!c) return false;
    body.clear();
    char buf[512];
    int n = 0;
    while (body.size() < app::PLAYLIST_MAX_BYTES && (n = esp_http_client_read(c, buf, sizeof buf)) > 0) body.append(buf, n);
    hls_done(n == 0 && esp_http_client_is_complete_data_received(c));
    if (n < 0) *error = "playlist read failed";
    gunzip(body);
    return n >= 0;
}

// Sets the session's format, prebuffer and status once the first data is about to arrive.
void begin_feeding(Format f, const Headers &h, int bitrate_kbps, uint32_t total, int prebuffer_ms = app::STREAM_PREBUFFER_MS)
{
    s_format = f == Format::Unknown ? Format::MP3 : f;  // most untyped radio streams are MP3
    // STREAM_PREBUFFER_MS of audio when the bitrate is known (FLAC radio runs ~1.4 Mbps: ~350 KB), else a fixed amount;
    // within half the ring either way.
    const size_t two_s = size_t(bitrate_kbps) * 125 * prebuffer_ms / 1000;
    const size_t unknown = s_format == Format::FLAC ? s_ring_size / 2 : app::STREAM_PREBUFFER_BYTES;
    s_prebuffer = std::min(bitrate_kbps ? std::max<size_t>(two_s, 8192) : unknown, s_ring_size / 2);
    s_total = total;
    edit_status([&](Status &s) {
        if (!h.name.empty()) s.station = h.name;
        s.codec = format_name(s_format);
        if (bitrate_kbps) s.bitrate_kbps = bitrate_kbps;
        s.seekable = s_total > 0 && seekable_format();
    });
    ESP_LOGI(TAG, "%s %s, %lu bytes, metaint %d", format_name(s_format), h.content_type.c_str(), (unsigned long)total, h.metaint);
    s_feeding = true;
}

// Stream task only: the HTTP read buffer of run_session() and feed_segment() (never both at once).
uint8_t s_net_buf[4096];

// Streams one HLS segment into the ring buffer. False (with *error) if it could not be fetched completely.
bool feed_segment(std::string url, int bitrate_kbps, int prebuffer_ms, bool &started, std::string *error)
{
    Headers h;
    esp_http_client_handle_t c = hls_get(url, h, error);
    if (!c) return false;
    if (!started) {
        started = true;
        const Format f = detect_format(h.content_type, url);
        // Packed audio segments (.aac/.mp3) decode as they are; anything else is taken as MPEG-TS.
        begin_feeding(f == Format::AAC || f == Format::MP3 ? f : Format::TS, h, bitrate_kbps, 0, prebuffer_ms);
    }
    uint8_t *const buf = s_net_buf;
    constexpr size_t BUF = sizeof s_net_buf;
    int n = 0;
    for (bool first = true; !s_has_request && (n = esp_http_client_read(c, reinterpret_cast<char *>(buf), BUF)) > 0; first = false) {
        // Packed audio segments start with an ID3 timestamp tag; keep it out of the AAC/MP3 decoder.
        int sent = first && s_format != Format::TS ? int(std::min<size_t>(id3v2_run(buf, size_t(n)), size_t(n))) : 0;
        while (sent < n && !s_has_request) {
            const size_t k = xStreamBufferSend(s_ring, buf + sent, size_t(n - sent), pdMS_TO_TICKS(100));
            sent += int(k), s_sent += uint32_t(k);
        }
    }
    const bool complete = n == 0 && esp_http_client_is_complete_data_received(c);
    hls_done(complete);
    if (!complete && !s_has_request) *error = "segment download failed";
    return complete;
}

// HLS: resolves a master playlist to one variant, then fetches its segments in order into the ring buffer,
// reloading the playlist every half target duration while live. Returns on a request, at the end of a VOD
// playlist, or on an unsupported stream.
void run_hls(std::string url, std::string body)
{
    auto fail = [&](const char *why) {
        ESP_LOGE(TAG, "%s: %s", url.c_str(), why);
        edit_status([&](Status &s) {
            s.state = State::Error;
            s.error = why;
        });
    };
    struct Drop {
        ~Drop() { hls_drop(); }  // every return: a new session starts on a clean slate
    } drop;
    HlsPlaylist pl = parse_hls(body, url);
    int bitrate_kbps = 0;
    uint64_t next = UINT64_MAX;  // sequence number of the next segment to fetch
    bool started = false, master = pl.master;
    std::string title;  // the last one queued
    bool titled = false;
    int backoff = app::STREAM_RECONNECT_MIN_MS, failures = 0;  // failures: in a row, without one good segment
    TickType_t fed_at = xTaskGetTickCount();                   // the last good segment
    std::string error;
    for (;;) {
        if (master) {  // first pass only (and after errors before the media playlist loaded)
            if (pl.variant.empty()) return fail("HLS: no playable variant");
            url = pl.variant;
            bitrate_kbps = pl.bandwidth / 1000;
            if (!fetch_text(url, body, &error)) goto retry;
            pl = parse_hls(body, url);
            master = false;
        }
        if (pl.master) return fail("HLS: nested master playlist");
        if (pl.encrypted) return fail("encrypted HLS is not supported");
        if (pl.fmp4) return fail("HLS with MP4 segments is not supported");
        {
            const uint64_t first = pl.media_sequence, end = first + pl.segments.size();
            // Far past the end: the server restarted its numbering (an encoder reboot). Join at the live point again.
            if (!pl.endlist && !pl.segments.empty() && next > end + pl.segments.size()) next = UINT64_MAX;
            if (next == UINT64_MAX) {
                next = first + (pl.endlist ? 0 : hls_live_start(pl, app::HLS_LIVE_START_TARGETS * std::max(1, pl.target_duration)));
            }
            if (next < first) next = first;  // fell behind the live window: skip ahead
            for (; next < end; next++) {
                // Live segments only arrive in real time: the cushion is whatever playback waits for, at the start and
                // after an underrun (one longer gap instead of a cut at every late segment).
                const int prebuffer_ms = pl.endlist ? app::STREAM_PREBUFFER_MS : app::HLS_LIVE_PREBUFFER_MS;
                const std::string *now = nullptr;
                for (const auto &[from, text] : pl.titles)
                    if (from <= next - first) now = &text;
                if (now && *now != title) {
                    title = *now;
                    queue_title(title, !titled);
                    titled = true;
                }
                if (!feed_segment(pl.segments[next - first], bitrate_kbps, prebuffer_ms, started, &error)) goto retry;
                if (s_has_request) return;
                backoff = app::STREAM_RECONNECT_MIN_MS;
                failures = 0;
                fed_at = xTaskGetTickCount();
            }
            if (pl.endlist) {
                if (started) s_eos = true;  // the audio task drains the buffer and reports the end
                else fail("empty HLS playlist");
                return;
            }
        }
        // The playlist still answers but nothing new comes (a stuck encoder, an expired session): from the station's address.
        if (xTaskGetTickCount() - fed_at > pdMS_TO_TICKS(std::max(app::HLS_STALE_MS, 4000 * pl.target_duration))) {
            ESP_LOGW(TAG, "HLS: no new segments, starting over");
            return request(Cmd::Play, status().url, 0, true);
        }
        // Live: reload after half a target duration (RFC 8216 6.3.4), the ring buffer covers the gap.
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(std::max(1, pl.target_duration) * 500));
        if (s_has_request) return;
        if (fetch_text(url, body, &error)) {
            pl = parse_hls(body, url);
            continue;
        }
    retry:
        if (s_has_request) return;
        ESP_LOGW(TAG, "HLS: %s, retry in %d ms", error.c_str(), backoff);
        set_reconnecting(error);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(backoff));
        if (s_has_request) return;
        // The variant's address may carry a session or token that ran out: start over from the station's own address.
        if (++failures >= app::HLS_RESTART_FAILURES && !pl.endlist) return request(Cmd::Play, status().url, 0, true);
        backoff = std::min(backoff * 2, app::STREAM_RECONNECT_MAX_MS);
        if (!master && fetch_text(url, body, &error)) pl = parse_hls(body, url);
    }
}

// Feeds the ring buffer from url, starting at byte `offset` (= position base_ms). Returns when a request
// arrives, a file has been fully downloaded, or a permanent error occurs. Live streams reconnect forever.
const uint8_t *s_mem_data;  // play_memory()
size_t s_mem_size;

// "file:/sdcard/...": a file on the card, through the same pipeline as an HTTP file (byte-offset seeks, the end
// reported once drained). The ID3 tag's artist and title, if it has them, stand in for the ICY title.
void run_file(const std::string &path, uint32_t offset)
{
    FILE *f = fopen(path.c_str(), "rb");
    long size = -1;
    if (f && fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (!f || size <= 0 || fseek(f, offset, SEEK_SET) != 0) {
        if (f) fclose(f);
        ESP_LOGE(TAG, "can't open %s", path.c_str());
        edit_status([](Status &s) {
            s.state = State::Error;
            s.error = "can't open the file";
        });
        return;
    }
    std::string lower = path;  // FAT names are often upper case: .MP3
    for (char &c : lower) c = char(tolower(static_cast<unsigned char>(c)));
    begin_feeding(detect_format("", lower), {}, 0, uint32_t(size));
    bool failed = false;
    for (bool first = offset == 0;; first = false) {
        const size_t n = fread(s_net_buf, 1, sizeof s_net_buf, f);
        if (s_has_request) break;
        if (n == 0) {
            failed = ferror(f);
            if (!failed) s_eos = true;  // the audio task drains the buffer and reports the end
            break;
        }
        if (first) {
            s_audio_start = id3v2_size(s_net_buf, n);
            if (std::string title = id3v2_title(s_net_buf, n); !title.empty())
                edit_status([&](Status &s) { s.title = std::move(title); });
        }
        for (size_t sent = 0; sent < n && !s_has_request;)
            sent += xStreamBufferSend(s_ring, s_net_buf + sent, n - sent, pdMS_TO_TICKS(100));
    }
    fclose(f);
    if (failed) {  // the card was pulled out, most likely
        ESP_LOGE(TAG, "read error in %s", path.c_str());
        edit_status([](Status &s) {
            s.state = State::Error;
            s.error = CARD_ERROR;
        });
    }
}

void run_session(std::string url, uint32_t offset, uint32_t base_ms)
{
    reset_pipeline();
    s_servers.clear();
    s_paused = false;
    s_base_ms = base_ms;
    edit_status([&](Status &s) {
        if (s.url != url) {  // a new item rather than a seek within the current one
            s_bitrate = 0;
            s = Status{};
            s.url = url;
        }
        s.state = State::Connecting;
        s.error.clear();
        s.ended = false;
        s.position_ms = base_ms;
        s.title_ms = 0;
        s.title_joined = true;
        s.joined_at = 0;
    });
    if (url.rfind("file:", 0) == 0) return run_file(url.substr(5), offset);
    if (url == "mem:") {  // no network: the whole clip into the ring, then the end
        begin_feeding(Format::MP3, {}, 0, uint32_t(s_mem_size));
        for (size_t sent = 0; sent < s_mem_size && !s_has_request;)
            sent += xStreamBufferSend(s_ring, s_mem_data + sent, s_mem_size - sent, pdMS_TO_TICKS(100));
        s_eos = true;
        return;
    }

    uint8_t *const buf = s_net_buf;
    int backoff = app::STREAM_RECONNECT_MIN_MS;
    bool started = false, sniffed = false;
    bool live = false;  // radio: no length, and the ICY headers say so
    std::optional<OggFlac> ogg;  // Ogg FLAC: unwrapped to native FLAC for the decoder
    std::string flac;            // the unwrapped bytes of one read (reused)
    for (;;) {
        if (live) offset = 0;  // a radio has no position to go back to: reconnecting plays what is on now
        Headers h;
        int code = 0;
        int64_t length = 0;
        std::string error;
        bool permanent;
        std::string hls;
        esp_http_client_handle_t c = connect(url, offset, h, code, length, &error, &permanent, &hls);
        // Old servers offer only RSA key exchange, which Mbed TLS 4 dropped. Plain HTTP for this connection only: the
        // saved address and the next connection stay https, and a failure here never turns into a permanent error.
        if (std::string plain = plain_http_url(url); !c && !permanent && hls.empty() && !plain.empty() && !s_has_request) {
            ESP_LOGW(TAG, "%s: %s, trying plain HTTP", url.c_str(), error.c_str());
            std::string plain_error;
            bool plain_permanent;
            c = connect(plain, offset, h, code, length, &plain_error, &plain_permanent, &hls);
            if (!hls.empty()) url = plain;  // HLS resolves its segments against this
        }
        if (s_has_request) {
            if (c) close_client(c);
            return;
        }
        if (!hls.empty()) return run_hls(url, std::move(hls));
        if (!c && s_servers.size() > 1) {
            s_server = (s_server + 1) % s_servers.size();
            if (s_server) permanent = false;  // a refusal only counts once every server was asked
            url = s_servers[s_server];
            ESP_LOGW(TAG, "%s, next server: %s", error.c_str(), url.c_str());
        }
        if (!c && permanent && !live) {  // a radio that was playing answers 404 while its source restarts: keep trying
            ESP_LOGE(TAG, "%s: %s", url.c_str(), error.c_str());
            edit_status([&](Status &s) {
                s.state = State::Error;
                s.error = error;
            });
            return;
        }
        if (c) {
            restart_starve_clock();  // connecting took time of its own
            // A server that ignores Range sends the whole file again: skip up to where we were.
            // ponytail: without a length (chunked, no ICY) there is no telling a file from a radio: it plays from what comes.
            uint32_t skip = (offset > 0 && code == 200 && (!started || s_total > 0)) ? offset : 0;
            if (started && code != 206 && !skip) s_splice = uint32_t(s_sent);
            if (!started) {
                started = true;
                live = length <= 0 && (h.metaint || h.bitrate_kbps || !h.name.empty());
                if (offset == 0) s_audio_start = 0;
                begin_feeding(detect_format(h.content_type, url), h, h.bitrate_kbps,
                              length > 0 ? uint32_t(code == 206 ? offset + length : length) : 0);
            }
            if (ogg) ogg->resync();  // the new connection starts on a page boundary
            IcyDemux demux(h.metaint);
            bool titled = false;  // on this connection
            for (;;) {
                const int n = esp_http_client_read(c, reinterpret_cast<char *>(buf), sizeof s_net_buf);
                if (n <= 0 || s_has_request) break;
                // Connected but too slow: a server that dribbles below the bitrate never errors out, and only a
                // new connection (Stop/Play by hand, before) got the stream back. Signed: the mark can be a tick ahead (| 1).
                if (const uint32_t at = s_starved_at; at && int32_t(xTaskGetTickCount() - at) > int32_t(pdMS_TO_TICKS(app::STREAM_STARVED_RECONNECT_MS))) {
                    error = "stream too slow";
                    break;
                }
                std::string meta;
                bool got_meta;
                size_t len = demux.feed(buf, size_t(n), &meta, &got_meta);
                if (got_meta) {
                    // A connection's first record is whatever the server had last, up to a minute old: its elapsed time is wrong.
                    queue_title(icy_stream_title(meta), !titled, titled ? icy_elapsed_ms(meta) : -1);
                    titled = true;
                }
                const uint8_t *data = buf;
                if (skip) {
                    const size_t drop = std::min<size_t>(skip, len);
                    skip -= drop, data += drop, len -= drop;  // offset already counts them
                }
                if (offset == 0 && len > 0 && s_total > 0) s_audio_start = id3v2_size(data, len);
                if (!sniffed && len > 0) {  // Ogg carries Vorbis, Opus or FLAC: only the first page tells
                    sniffed = true;
                    if (s_format == Format::OGG && is_ogg_flac(data, len)) {
                        ogg.emplace();
                        s_format = Format::FLAC;  // before any byte reaches the ring: the decoder isn't open yet
                        edit_status([](Status &s) { s.codec = "FLAC"; });
                    }
                }
                const uint8_t *out = data;
                size_t out_len = len;
                if (ogg) {
                    flac.clear();
                    std::string title;
                    if (!ogg->feed(data, len, flac, &title)) {
                        error = "bad Ogg stream";
                        break;
                    }
                    if (!title.empty()) {
                        queue_title(std::move(title), !titled);
                        titled = true;
                    }
                    out = reinterpret_cast<const uint8_t *>(flac.data()), out_len = flac.size();
                }
                for (size_t sent = 0; sent < out_len && !s_has_request;) {
                    const size_t k = xStreamBufferSend(s_ring, out + sent, out_len - sent, pdMS_TO_TICKS(100));
                    if (k && s_sent == 0) {
                        timeval now;
                        gettimeofday(&now, nullptr);
                        if (now.tv_sec > 1700000000) edit_status([&](Status &s) { s.joined_at = int64_t(now.tv_sec) * 1000 + now.tv_usec / 1000; });
                    }
                    sent += k, s_sent += uint32_t(k);
                }
                offset += len;
                backoff = app::STREAM_RECONNECT_MIN_MS;
            }
            close_client(c);
            if (s_has_request) return;
            if (s_total > 0 && offset >= s_total) {
                s_eos = true;  // the audio task drains the buffer and reports the end
                return;
            }
            if (error.empty()) error = "connection lost";
        }
        ESP_LOGW(TAG, "%s, retry in %d ms", error.c_str(), backoff);
        set_reconnecting(error);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(backoff));
        if (s_has_request) return;
        backoff = std::min(backoff * 2, app::STREAM_RECONNECT_MAX_MS);
    }
}

void stream_task(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        Request r;
        while (take_request(r)) {  // a request arriving during a session ends it and is handled here
            if (r.cmd == Cmd::Play) {
                s_resume_ms = r.ms;
                s_speed = r.speed;
                run_session(r.url, 0, 0);
            } else if (r.cmd == Cmd::Stop) {
                reset_pipeline();
                s_paused = false;
                s_resume_ms = 0;
                edit_status([](Status &s) {
                    if (s.state != State::Error) s.state = State::Stopped;
                    s.position_ms = 0;
                });
            } else if (r.cmd == Cmd::Seek) {
                const Status st = status();
                if (!st.seekable || s_bitrate == 0) continue;
                const uint32_t ms = st.duration_ms ? std::min(r.ms, st.duration_ms) : r.ms;
                const uint64_t bytes = s_audio_start + uint64_t(ms) * s_bitrate / 8000;
                if (bytes >= s_total) continue;
                run_session(st.url, uint32_t(bytes), ms);
            }
        }
    }
}

// ----------------------------------------------------------------------------------------------- audio task

// Volume and the alarm, in place on interleaved stereo at `rate`: the tone over the music, which glides down under it
// and back up after, or the alarm station fading in.
void mix(int16_t *stereo, size_t frames, uint32_t rate)
{
    const int alarm = s_alarm, vol = s_volume;
    const uint32_t at = s_alarm_at;
    const bool tone = alarm >= 0;
    const float ramp = alarm == ALARM_OFF ? 1 : alarm_ramp(pdTICKS_TO_MS(xTaskGetTickCount() - at));
    const float loud = volume_gain_q15(std::max(vol, app::ALARM_MIN_VOLUME)) / 32768.f * ramp;
    const float music = alarm == ALARM_STREAM ? loud : volume_gain_q15(vol) / 32768.f;
    const float duck_to = tone ? app::ALARM_DUCK_PERCENT / 100.f : 1, step = 1000.f / (rate * app::ALARM_DUCK_GLIDE_MS);
    // A new alarm, or the output's rate changed under it (a stream started): its pattern from the top.
    if (tone && (at != s_mix.started || rate != s_mix.tone.rate() || app::AlarmTone(alarm) != s_mix.tone.tone())) {
        s_mix.tone.start(app::AlarmTone(alarm), rate);
        s_mix.started = at;
    }
    const float fade_to = s_fade, fade_step = 1.f / rate;  // a full swing takes a second: no steps in a slow fade
    // An alarm plays on both sides whatever the balance.
    const int balance = alarm == ALARM_OFF && output::stereo() ? int(s_balance) : 0;
    const float side_to[2] = {balance_gain(balance, 0), balance_gain(balance, 1)}, side_step = 20.f / rate;  // 50 ms: no clicks
    const float tone_gain = loud * 32767;
    const bool bye = s_farewell;
    const float bye_gain = vol ? volume_gain_q15(std::max(vol, app::OFF_CHIME_MIN_VOLUME)) / 32768.f : 0;  // muted stays muted
    for (size_t i = 0; i < frames; i++) {
        s_mix.duck += std::clamp(duck_to - s_mix.duck, -step, step);
        s_mix.fade += std::clamp(fade_to - s_mix.fade, -fade_step, fade_step);
        float add = tone ? s_mix.tone.next() * tone_gain : 0;
        float g = music * s_mix.duck * s_mix.fade;
        if (bye) {
            const float ms = s_mix.bye++ * 1000.f / rate;
            const float left = s_bye.fade_ms ? std::max(0.f, 1 - ms / s_bye.fade_ms) : 0;
            g *= left * left;  // squared: sounds even to the ear
            const float at = (ms - s_bye.at_ms) * app::OFF_CHIME_RATE / 1000;
            if (at >= 0 && at + 1 < s_bye.frames) {
                const size_t k = size_t(at);
                add += (s_bye.pcm[k] + (s_bye.pcm[k + 1] - s_bye.pcm[k]) * (at - k)) * bye_gain;
            }
        }
        for (int c = 0; c < 2; c++) {
            s_mix.side[c] += std::clamp(side_to[c] - s_mix.side[c], -side_step, side_step);
            stereo[2 * i + c] = to_pcm16(stereo[2 * i + c] * g * s_mix.side[c] + add, s_mix.carry[c]);
        }
    }
}

// Every wait in the audio task (nothing to play, buffering, paused, ended, failed): 20 ms of silence with the amp
// off, or a slice of the alarm tone while one rings, so an alarm sounds whatever the player is doing.
void idle_step()
{
    if (s_alarm < 0 && !s_farewell) {
        output::idle();
        vTaskDelay(pdMS_TO_TICKS(20));
        return;
    }
    if (!s_out_rate && output::start(settings::get().audio_output, 16000) == ESP_OK) s_out_rate = 16000;
    if (!s_out_rate) return vTaskDelay(pdMS_TO_TICKS(20));
    constexpr size_t N = 256;  // 5-16 ms, paced by the DMA
    static int16_t buf[N * 2];
    std::fill(std::begin(buf), std::end(buf), 0);
    mix(buf, N, s_out_rate);
    output::write(buf, N);
}

bool wait_prebuffer(uint32_t session)
{
    edit_status([](Status &s) {  // keep showing Connecting/Reconnecting while the stream task is on it
        if (s.state == State::Playing) s.state = State::Buffering;
    });
    s_starved_at = xTaskGetTickCount() | 1;  // the stream task reconnects if this lasts (never 0: 0 means fed)
    while (s_session == session && !s_eos && xStreamBufferBytesAvailable(s_ring) < s_prebuffer) idle_step();
    s_starved_at = 0;
    return s_session == session;
}

esp_audio_simple_dec_type_t decoder_type(Format f)
{
    switch (f) {
    case Format::AAC: return ESP_AUDIO_SIMPLE_DEC_TYPE_AAC;
    case Format::M4A: return ESP_AUDIO_SIMPLE_DEC_TYPE_M4A;
    case Format::OGG: return ESP_AUDIO_SIMPLE_DEC_TYPE_OGG;
    case Format::TS: return ESP_AUDIO_SIMPLE_DEC_TYPE_TS;
    case Format::FLAC: return ESP_AUDIO_SIMPLE_DEC_TYPE_FLAC;
    default: return ESP_AUDIO_SIMPLE_DEC_TYPE_MP3;
    }
}

void fail(uint32_t session, const char *why)
{
    ESP_LOGE(TAG, "%s", why);
    edit_status([why](Status &s) {
        s.state = State::Error;
        s.error = why;
    });
    while (s_session == session) idle_step();  // until stop/play resets the pipeline
}

// 24- or 32-bit little-endian samples -> 16-bit, in place (the top two bytes of each).
// ponytail: assumes packed samples of bits_per_sample / 8 bytes; not yet heard with a hi-res stream.
void to_16bit(uint8_t *pcm, size_t samples, int width)
{
    auto *out = reinterpret_cast<int16_t *>(pcm);
    for (size_t i = 0; i < samples; i++) out[i] = int16_t(pcm[i * width + width - 2] | pcm[i * width + width - 1] << 8);
}

// Decoded PCM (1 or 2 channels) -> stereo with downmix.
void to_stereo(const int16_t *in, size_t frames, int channels, bool downmix, std::vector<int16_t> &out)
{
    out.resize(frames * 2);
    for (size_t i = 0; i < frames; i++) {
        int32_t l = in[i * channels];
        int32_t r = channels > 1 ? in[i * channels + 1] : l;
        if (downmix) l = r = (l + r) / 2;
        out[2 * i] = int16_t(l);
        out[2 * i + 1] = int16_t(r);
    }
}

void play_session(uint32_t session, uint8_t *in, size_t in_size)
{
    if (!wait_prebuffer(session)) return;
    esp_aac_dec_cfg_t aac = {};
    aac.aac_plus_enable = true;  // HE-AAC (AAC+) is common on low-bitrate radio
    esp_ts_dec_cfg_t ts = {};
    ts.aac_plus_enable = true;
    esp_audio_simple_dec_handle_t dec = nullptr;
    // A transport stream with AAC in it is demuxed here and decoded as plain ADTS (the built-in TS decoder failed on every
    // frame of some radios); other transport streams, once the PMT says so, go to the built-in one. Opened on the first chunk.
    TsAudio ts_audio;
    std::vector<uint8_t> adts;
    bool ts_as_adts = false;
    size_t ts_probed = 0;  // bytes seen without a PAT / PMT: past 32 KB it is not a transport stream we can read
    const auto open_decoder = [&](Format as) {
        esp_audio_simple_dec_cfg_t cfg = {};
        cfg.dec_type = decoder_type(as);
        if (as == Format::AAC) {
            cfg.dec_cfg = &aac;
            cfg.cfg_size = sizeof aac;
        } else if (as == Format::TS) {
            cfg.dec_cfg = &ts;
            cfg.cfg_size = sizeof ts;
        }
        return esp_audio_simple_dec_open(&cfg, &dec) == ESP_AUDIO_ERR_OK;
    };
    if (s_format != Format::TS && !open_decoder(s_format)) return fail(session, "decoder unavailable");

    const settings::Settings conf = settings::get();
    const bool downmix = conf.channel_mode == app::ChannelMode::MonoDownmix;
    std::vector<uint8_t> pcm(8192);
    std::vector<int16_t> stereo;
    esp_audio_simple_dec_info_t info = {};
    bool have_info = false;
    uint64_t played = 0, played_ms = 0;  // frames of the recording x 100 at the current rate, and the time before its last change
    Stretch stretch;                     // another speed than 100%
    std::vector<int16_t> stretched;
    int bad = 0;
    size_t silent = 0;  // bytes in since the last sound out
    Equalizer eq;
    uint32_t eq_rev = s_eq_rev - 1;  // configure on the first chunk
    bool muted = false;  // a resume seek is pending: the session is about to restart elsewhere
    uint64_t meas_bytes = 0, meas_frames = 0;  // compressed bytes in, PCM frames out: bitrate when the decoder has none

    uint32_t taken = 0;  // bytes out of the ring, as s_sent counts them in
    while (s_session == session) {
        if (s_paused) {
            idle_step();
            continue;
        }
        size_t want = in_size;
        if (const uint32_t splice = s_splice; splice && s_format == Format::AAC) {
            const int32_t left = int32_t(splice - taken);
            if (left > 0) want = std::min(want, size_t(left));  // up to it, then a new decoder
            else {
                s_splice = 0;
                ESP_LOGI(TAG, "reconnected: new AAC decoder");
                esp_audio_simple_dec_close(dec);
                dec = nullptr;
                if (!open_decoder(Format::AAC)) return fail(session, "decoder unavailable");
            }
        }
        const size_t n = xStreamBufferReceive(s_ring, in, want, pdMS_TO_TICKS(20));
        taken += uint32_t(n);
        if (n == 0) {
            if (s_eos) {  // a file played to its end
                edit_status([](Status &s) {
                    s.state = State::Stopped;
                    s.ended = true;
                });
                while (s_session == session) idle_step();
                break;
            }
            output::idle();
            if (!wait_prebuffer(session)) break;  // underrun: rebuffer before playing on
            continue;
        }
        esp_audio_simple_dec_raw_t raw = {};
        raw.buffer = in;
        raw.len = n;
        if (s_format == Format::TS) {
            if (!dec || ts_as_adts) {
                adts.clear();
                ts_audio.feed(in, n, adts);
            }
            if (!dec) {
                ts_probed += n;
                if (ts_audio.kind() == TsAudio::Kind::Unknown && ts_probed < 32768) continue;  // the PAT / PMT start every segment
                ts_as_adts = ts_audio.kind() == TsAudio::Kind::Aac;  // else the built-in decoder, which says what is wrong with it
                if (!open_decoder(ts_as_adts ? Format::AAC : Format::TS)) return fail(session, "decoder unavailable");
            }
            if (ts_as_adts) {
                if (adts.empty()) continue;
                raw.buffer = adts.data();
                raw.len = adts.size();
            }
        }
        // The MP3 decoder goes silent for good after the length in a file's Xing / Info header. What is joined on behind it
        // (a radio that sends whole files, a podcast with an ad in front) needs a new decoder.
        if (have_info && s_format == Format::MP3 && silent > app::MP3_SILENT_BYTES) {
            ESP_LOGW(TAG, "MP3 decoder stopped: opening a new one");
            esp_audio_simple_dec_close(dec);
            dec = nullptr;
            if (!open_decoder(Format::MP3)) return fail(session, "decoder unavailable");
            silent = 0;
        }
        silent += n;
        while (raw.len > 0 && s_session == session) {
            esp_audio_simple_dec_out_t out = {};
            out.buffer = pcm.data();
            out.len = pcm.size();
            const esp_audio_err_t ret = esp_audio_simple_dec_process(dec, &raw, &out);
            if (ret == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
                pcm.resize(out.needed_size);
                continue;
            }
            if (ret != ESP_AUDIO_ERR_OK) {
                if (++bad > 100) {  // a stream of garbage, not one corrupt frame
                    esp_audio_simple_dec_close(dec);
                    return fail(session, "cannot decode this stream");
                }
                break;  // drop the rest of this chunk; the parser resyncs on the next frame header
            }
            raw.buffer += raw.consumed;
            raw.len -= raw.consumed;
            meas_bytes += raw.consumed;
            if (out.decoded_size == 0) {
                if (raw.consumed == 0) break;
                continue;
            }
            bad = 0;
            silent = 0;
            // No bitrate from the decoder: measure it over the first 2 s of audio (exact for CBR, an average for VBR).
            if (have_info && s_bitrate == 0 && meas_frames >= 2 * info.sample_rate) {
                s_bitrate = uint32_t(meas_bytes * 8 * info.sample_rate / meas_frames);
                edit_status([](Status &s) { if (!s.bitrate_kbps) s.bitrate_kbps = int((s_bitrate + 500) / 1000); });
            }
            if (!have_info) {
                esp_audio_simple_dec_get_info(dec, &info);
                // Documented as bits/s, but the MP3 decoder reports kbps (128 for a 128 kbps stream).
                if (info.bitrate && info.bitrate < 2000) info.bitrate *= 1000;
                if (info.bits_per_sample < 16 || info.bits_per_sample > 32 || info.bits_per_sample % 8 || info.channel == 0) {
                    esp_audio_simple_dec_close(dec);
                    return fail(session, "unsupported sample format");
                }
                if (output::start(conf.audio_output, info.sample_rate) != ESP_OK) {
                    esp_audio_simple_dec_close(dec);
                    return fail(session, "audio output failed");
                }
                s_out_rate = info.sample_rate;
                have_info = true;
                s_bitrate = info.bitrate;
                const uint32_t total = s_total, start = s_audio_start;
                edit_status([&](Status &s) {
                    s.sample_rate = int(info.sample_rate);
                    s.channels = info.channel;
                    if (info.bitrate) s.bitrate_kbps = int(info.bitrate / 1000);
                    if (total > start && info.bitrate && seekable_format())
                        s.duration_ms = uint32_t(uint64_t(total - start) * 8000 / info.bitrate);
                });
                ESP_LOGI(TAG, "%lu Hz, %d ch, %lu kbps (%u samples a block)", (unsigned long)info.sample_rate, info.channel,
                         (unsigned long)(info.bitrate / 1000), unsigned(out.decoded_size / (info.bits_per_sample / 8 * info.channel)));
                if (const uint32_t resume = s_resume_ms.exchange(0); resume > 0) {
                    if (status().seekable && info.bitrate) {
                        request(Cmd::Seek, {}, resume, true);  // restarts the session at the right byte offset
                        muted = true;
                    } else {
                        ESP_LOGW(TAG, "can't resume at %lu ms: not seekable", (unsigned long)resume);
                    }
                }
            }
            {   // The format can change mid-stream (HLS radio stitches in ads encoded differently: mono, another rate, SBR on or
                // off). Played on at the old rate or channel count it sounds pitched and digital: follow the decoder.
                esp_audio_simple_dec_info_t now = {};
                esp_audio_simple_dec_get_info(dec, &now);
                if (now.sample_rate && now.channel && now.bits_per_sample >= 16 && now.bits_per_sample <= 32 && now.bits_per_sample % 8 == 0 &&
                    (now.sample_rate != info.sample_rate || now.channel != info.channel || now.bits_per_sample != info.bits_per_sample)) {
                    ESP_LOGW(TAG, "format changed: %lu Hz %d ch -> %lu Hz %d ch (%u samples a block)", (unsigned long)info.sample_rate, info.channel,
                             (unsigned long)now.sample_rate, now.channel, unsigned(out.decoded_size / (now.bits_per_sample / 8 * now.channel)));
                    played_ms += played * 10 / info.sample_rate;
                    played = 0;
                    info.sample_rate = now.sample_rate;
                    info.channel = now.channel;
                    info.bits_per_sample = now.bits_per_sample;
                    if (output::start(conf.audio_output, info.sample_rate) != ESP_OK) {
                        esp_audio_simple_dec_close(dec);
                        return fail(session, "audio output failed");
                    }
                    s_out_rate = info.sample_rate;
                    eq_rev = s_eq_rev - 1;  // the filters are tuned to the old rate
                    edit_status([&](Status &st) {
                        st.sample_rate = int(info.sample_rate);
                        st.channels = info.channel;
                    });
                }
            }
            const int width = info.bits_per_sample / 8;  // 2, or 3 / 4 for hi-res FLAC
            const size_t frames = out.decoded_size / (width * info.channel);
            meas_frames += frames;
            if (muted) continue;
            if (width > 2) to_16bit(pcm.data(), frames * info.channel, width);
            const auto *samples = reinterpret_cast<const int16_t *>(pcm.data());
            Levels lv;
            {
                std::lock_guard lock(s_mutex);
                lv = s_levels;
            }
            if (eq_rev != s_eq_rev) {
                eq_rev = s_eq_rev;
                const settings::Eq e = audio::eq();
                const settings::Eq flat;
                const settings::Eq &use = e.on ? e : flat;
                eq.configure(int(info.sample_rate), use.preamp, use.bands.data());
            }
            to_stereo(samples, frames, info.channel, downmix, stereo);
            const int speed = s_speed;
            if (speed != 100) {
                stretch.feed(stereo.data(), frames, int(info.sample_rate), speed, stretched);
                stereo.swap(stretched);
            } else
                stretch.reset();
            const size_t out_frames = stereo.size() / 2;  // in bursts while stretching: may be none
            eq.process(stereo.data(), out_frames);
            // Out in slices of about one MP3 frame: a FLAC block (4096 frames, 93 ms) would otherwise update the meters
            // and the scope a third as often as MP3 does.
            for (size_t at = 0; at < out_frames; at += app::AUDIO_SLICE_FRAMES) {
                int16_t *slice = stereo.data() + 2 * at;
                const size_t n = std::min(out_frames - at, app::AUDIO_SLICE_FRAMES);
                analyze(slice, n, 2, int(info.sample_rate), lv.bands, lv.vu_left, lv.vu_right);  // shows the EQ
                waveform(slice, n, lv.wave, app::SCOPE_POINTS);
                mix(slice, n, info.sample_rate);
                output::write(slice, n);
                played += uint64_t(n) * speed;
                const uint32_t pos = s_base_ms + uint32_t(played_ms + played * 10 / info.sample_rate);
                std::lock_guard lock(s_mutex);
                s_levels = lv;
                s_status.position_ms = pos;
                if (s_status.state != State::Playing && !s_paused) s_status.state = State::Playing;
            }
        }
    }
    if (dec) esp_audio_simple_dec_close(dec);
}

void audio_task(void *)
{
    static uint8_t in[2048];
    for (;;) {
        const uint32_t session = s_session;
        s_audio_ack = session;
        output::idle();
        {
            std::lock_guard lock(s_mutex);
            s_levels = {};
        }
        while (s_session == session && !s_feeding) idle_step();
        if (s_session == session) play_session(session, in, sizeof in);
    }
}

}  // namespace

// ------------------------------------------------------------------------------------------------ public API

esp_err_t init()
{
    const settings::Settings conf = settings::get();
    s_volume = conf.volume;
    s_balance = conf.balance;
    s_eq = conf.eq;
    s_ring_size = size_t(conf.ring_buffer_kb) * 1024;  // ponytail: size fixed at boot; a change applies after reboot
    s_ring = xStreamBufferCreateWithCaps(s_ring_size, 1, MALLOC_CAP_SPIRAM);
    if (!s_ring) return ESP_ERR_NO_MEM;
    esp_audio_dec_register_default();
    esp_audio_simple_dec_register_default();
    const auto &st = app::TASK_STREAM, &au = app::TASK_AUDIO;
    if (xTaskCreatePinnedToCore(stream_task, st.name, st.stack, nullptr, st.prio, &s_stream_task, st.core) != pdPASS ||
        xTaskCreatePinnedToCore(audio_task, au.name, au.stack, nullptr, au.prio, nullptr, au.core) != pdPASS)
        return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "ready: %u KB ring buffer in PSRAM", unsigned(s_ring_size / 1024));
    return ESP_OK;
}

void play(const std::string &url, uint32_t start_ms, int speed) { request(Cmd::Play, url, start_ms, false, speed); }
void set_speed(int percent) { s_speed = percent; }
void play_memory(const uint8_t *data, size_t size)
{
    s_mem_data = data, s_mem_size = size;
    request(Cmd::Play, "mem:");
}
void stop() { request(Cmd::Stop); }
uint32_t farewell(const int16_t *pcm, size_t frames)
{
    const bool playing = status().state == State::Playing;
    s_bye = {pcm, frames, playing ? app::OFF_FADE_MS : 0, playing ? app::OFF_CHIME_AT_MS : 0};
    s_farewell = true;
    return std::max<uint32_t>(s_bye.fade_ms, s_bye.at_ms + uint32_t(frames * 1000 / app::OFF_CHIME_RATE));
}
void alarm_start(std::optional<app::AlarmTone> tone)
{
    s_alarm_at = xTaskGetTickCount();
    s_alarm = tone ? int(*tone) : ALARM_STREAM;
}
void alarm_stop() { s_alarm = ALARM_OFF; }
void seek(uint32_t position_ms) { request(Cmd::Seek, {}, position_ms); }

void pause()
{
    const Status st = status();
    if (st.state == State::Stopped || st.state == State::Paused || st.state == State::Error) return;
    if (!st.seekable && st.url.rfind("file:", 0) != 0) return stop();  // a card file just waits, in any format
    s_paused = true;
    set_state(State::Paused);
}

void resume()
{
    if (s_paused.exchange(false)) return set_state(State::Playing);
    const Status st = status();
    if (st.state == State::Stopped || st.state == State::Error) {
        if (!st.url.empty()) play(st.url, st.ended ? 0 : st.position_ms, s_speed);
    }
}

void set_volume(int percent)
{
    percent = std::clamp(percent, 0, app::MAX_VOLUME);
    s_volume = percent;
    settings::update([percent](settings::Settings &s) { s.volume = percent; });
}

int volume() { return s_volume; }

void set_balance(int balance)
{
    balance = std::clamp(balance, -100, 100);
    s_balance = balance;
    settings::update([balance](settings::Settings &s) { s.balance = balance; });
}

void set_fade(float gain) { s_fade = std::clamp(gain, 0.f, 1.f); }

void set_eq(const settings::Eq &e)
{
    {
        std::lock_guard lock(s_mutex);
        s_eq = e;
    }
    s_eq_rev++;
    settings::update([e](settings::Settings &s) { s.eq = e; });
}

settings::Eq eq()
{
    std::lock_guard lock(s_mutex);
    return s_eq;
}

Status status()
{
    std::lock_guard lock(s_mutex);
    if (s_ring && !s_titles.empty()) {
        const uint32_t heard = s_sent - uint32_t(xStreamBufferBytesAvailable(s_ring));
        for (; !s_titles.empty() && int32_t(heard - s_titles.front().at) >= 0; s_titles.pop_front()) {
            const uint32_t since = heard - s_titles.front().at;  // status() isn't called at the exact byte
            show_title(std::move(s_titles.front()), s_status.bitrate_kbps > 0 ? since * 8 / uint32_t(s_status.bitrate_kbps) : 0);
        }
    }
    Status st = s_status;
    if (s_ring) {
        const size_t bytes = xStreamBufferBytesAvailable(s_ring);
        st.buffer_percent = int(bytes * 100 / s_ring_size);
        if (st.bitrate_kbps > 0) st.buffer_ms = int(bytes * 8 / size_t(st.bitrate_kbps));
    }
    return st;
}

Levels levels()
{
    std::lock_guard lock(s_mutex);
    return s_levels;
}

std::string embedded_picture(const std::string &path)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return {};
    uint8_t head[10];
    std::string tag;
    if (fread(head, 1, 10, f) == 10) {
        const size_t size = id3v2_size(head, 10);
        if (size > 10 && size <= app::ART_LOCAL_MAX_BYTES) {
            tag.resize(size);  // PSRAM (big)
            memcpy(tag.data(), head, 10);
            if (fread(tag.data() + 10, 1, size - 10, f) != size - 10) tag.clear();
        }
    }
    fclose(f);
    const auto [at, len] = id3v2_picture(reinterpret_cast<const uint8_t *>(tag.data()), tag.size());
    if (!len) return {};
    tag.resize(at + len);
    tag.erase(0, at);
    return tag;
}

}  // namespace audio
