// Web Console backend: static assets embedded in the firmware (so OTA updates them too), a JSON REST API over
// the same functions the device UI uses, and POST /api/ota. Slow calls (podcast search, RSS, geocoding, Wi-Fi
// scan) run as net jobs on async requests, so status polling stays responsive meanwhile.
#include "web.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lyrics.h"
#include "media.h"
#include "net.h"
#include "news.h"
#include "nvs.h"
#include "origin_logic.h"
#include "psa/crypto.h"
#include "settings.h"
#include "storage.h"
#include "timekeep.h"
#include "ui.h"
#include "update_logic.h"
#include "weather.h"
#include "wifi.h"

extern const uint8_t console_html_start[] asm("_binary_console_html_gz_start");
extern const uint8_t console_html_end[] asm("_binary_console_html_gz_end");
extern const uint8_t console_js_start[] asm("_binary_console_js_gz_start");
extern const uint8_t console_js_end[] asm("_binary_console_js_gz_end");
extern const uint8_t logo_start[] asm("_binary_logo_png_start");  // transparent, for the Lyrics page
extern const uint8_t logo_end[] asm("_binary_logo_png_end");
extern const uint8_t lyrics_html_start[] asm("_binary_lyrics_html_gz_start");
extern const uint8_t lyrics_html_end[] asm("_binary_lyrics_html_gz_end");
extern const uint8_t retro_css_start[] asm("_binary_retro_css_gz_start");
extern const uint8_t retro_css_end[] asm("_binary_retro_css_gz_end");
extern const uint8_t manifest_start[] asm("_binary_manifest_webmanifest_start");
extern const uint8_t manifest_end[] asm("_binary_manifest_webmanifest_end");
extern const uint8_t icon_start[] asm("_binary_icon_192_png_start");
extern const uint8_t icon_end[] asm("_binary_icon_192_png_end");

namespace web {
namespace {

const char *TAG = "web";
constexpr size_t MAX_BODY = 96 * 1024;  // JSON bodies (station lists, episode lists); OTA streams instead
constexpr char SECRET_MASK[] = "********";
constexpr char PIN_MASK[] = "****";  // never a valid PIN (digits only): posted back unchanged, it is skipped

// ------------------------------------------------------------------------------------------------ helpers

using Json = std::unique_ptr<cJSON, void (*)(cJSON *)>;
Json obj() { return Json(cJSON_CreateObject(), cJSON_Delete); }

std::string print(const cJSON *j)
{
    char *text = cJSON_PrintUnformatted(j);
    std::string out = text ? text : "null";
    cJSON_free(text);
    return out;
}

esp_err_t send(httpd_req_t *req, const std::string &body, const char *type = "application/json")
{
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body.data(), ssize_t(body.size()));
}

esp_err_t send(httpd_req_t *req, const Json &j) { return send(req, print(j.get())); }

esp_err_t fail(httpd_req_t *req, const char *status, const std::string &message)
{
    Json j = obj();
    cJSON_AddStringToObject(j.get(), "error", message.c_str());
    httpd_resp_set_status(req, status);
    return send(req, j);
}

esp_err_t ok(httpd_req_t *req)
{
    Json j = obj();
    cJSON_AddBoolToObject(j.get(), "ok", true);
    return send(req, j);
}

bool read_body(httpd_req_t *req, std::string &body)
{
    if (req->content_len > MAX_BODY) return false;
    body.resize(req->content_len);
    int timeouts = 0;
    for (size_t got = 0; got < body.size();) {
        const int n = httpd_req_recv(req, body.data() + got, body.size() - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;  // a client gone mid-request held the only server task
        if (n <= 0) return false;
        timeouts = 0;
        got += size_t(n);
    }
    return true;
}

// Parsed JSON body, or nullptr (after sending 400).
Json json_body(httpd_req_t *req)
{
    std::string body;
    Json j(read_body(req, body) ? cJSON_Parse(body.c_str()) : nullptr, cJSON_Delete);
    if (!j) fail(req, "400 Bad Request", "expected a JSON body");
    return j;
}

std::string query(httpd_req_t *req, const char *key)
{
    const size_t len = httpd_req_get_url_query_len(req);
    if (!len) return {};
    std::string q(len + 1, '\0');
    httpd_req_get_url_query_str(req, q.data(), q.size());
    std::string value(len + 1, '\0');
    if (httpd_query_key_value(q.c_str(), key, value.data(), value.size()) != ESP_OK) return {};
    value.resize(strlen(value.c_str()));
    // URL-decode (+ and %XX)
    std::string out;
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] == '+') out += ' ';
        else if (value[i] == '%' && i + 2 < value.size()) out += char(strtol(value.substr(i + 1, 2).c_str(), nullptr, 16)), i += 2;
        else out += value[i];
    }
    return out;
}

std::string str(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : "";
}

int num(const cJSON *o, const char *key, int fallback = 0)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valueint : fallback;
}

// Runs work() on the net task and sends its JSON there; the request stays open meanwhile.
esp_err_t async_json(httpd_req_t *req, std::function<Json()> work)
{
    httpd_req_t *copy = nullptr;
    if (httpd_req_async_handler_begin(req, &copy) != ESP_OK) return fail(req, "500 Internal Server Error", "busy");
    net::post([copy, work = std::move(work)] {
        const Json j = work();
        send(copy, j);
        httpd_req_async_handler_complete(copy);
    });
    return ESP_OK;
}

// ------------------------------------------------------------------------------------------------- login
// Two roles: the admin may do anything; the user plays, picks podcasts, EQ, alarms, but deletes nothing and doesn't
// touch the system (Wi-Fi, settings, firmware). Without an admin password the console is open and everyone is admin.
// Sessions are a random cookie in a small table, touched only from the httpd task; a reboot logs everyone out.

enum class Role : uint8_t { None, User, Admin };
enum Account { ADMIN_PW, USER_PW };

std::string s_hash[2];  // "salt:sha256", from NVS; empty = no password
struct Session {
    char token[33];
    Role role;
};
Session s_sessions[app::WEB_SESSIONS];
int s_next_session;

std::string hex(const uint8_t *data, size_t len)
{
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < len; i++) out += digits[data[i] >> 4], out += digits[data[i] & 15];
    return out;
}

std::string random_hex(size_t bytes)
{
    uint8_t buf[16];
    esp_fill_random(buf, bytes);
    return hex(buf, bytes);
}

// ponytail: one salted SHA-256, no key stretching: whoever can read the flash owns the device anyway.
std::string hash_password(const std::string &salt, const std::string &password)
{
    const std::string in = salt + password;
    uint8_t h[32];
    size_t len = 0;
    psa_crypto_init();  // no-op once initialized
    psa_hash_compute(PSA_ALG_SHA_256, reinterpret_cast<const uint8_t *>(in.data()), in.size(), h, sizeof h, &len);
    return salt + ":" + hex(h, sizeof h);
}

bool same(const std::string &a, const std::string &b)  // constant time
{
    if (a.size() != b.size()) return false;
    uint8_t diff = 0;
    for (size_t i = 0; i < a.size(); i++) diff |= uint8_t(a[i] ^ b[i]);
    return diff == 0;
}

bool matches(Account who, const std::string &password)
{
    const std::string &stored = s_hash[who];
    const size_t colon = stored.find(':');
    return colon != std::string::npos && same(stored, hash_password(stored.substr(0, colon), password));
}

void load_passwords()
{
    nvs_handle_t h;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return;
    for (int who : {ADMIN_PW, USER_PW}) {
        char buf[128];
        size_t len = sizeof buf;
        s_hash[who] = nvs_get_str(h, app::WEB_AUTH_KEYS[who], buf, &len) == ESP_OK ? buf : "";
    }
    nvs_close(h);
}

esp_err_t save_password(Account who, const std::string &password)  // empty = remove
{
    const std::string stored = password.empty() ? "" : hash_password(random_hex(16), password);
    nvs_handle_t h;
    esp_err_t err = nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = stored.empty() ? nvs_erase_key(h, app::WEB_AUTH_KEYS[who]) : nvs_set_str(h, app::WEB_AUTH_KEYS[who], stored.c_str());
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) s_hash[who] = stored;
    return err;
}

bool login_enabled() { return !s_hash[ADMIN_PW].empty(); }

std::string cookie_token(httpd_req_t *req)
{
    char tok[40];
    size_t len = sizeof tok;
    return httpd_req_get_cookie_val(req, "sid", tok, &len) == ESP_OK ? tok : "";
}

Role role_of(httpd_req_t *req)
{
    if (!login_enabled()) return Role::Admin;
    const std::string tok = cookie_token(req);
    if (tok.size() != 32) return Role::None;
    for (const Session &s : s_sessions)
        if (s.role != Role::None && same(s.token, tok)) return s.role;
    return Role::None;
}

bool is_admin(httpd_req_t *req) { return role_of(req) == Role::Admin; }
esp_err_t admin_only(httpd_req_t *req) { return fail(req, "403 Forbidden", "admin only"); }

// A new session for this browser, answered with {"role": ...} and its cookie.
esp_err_t start_session(httpd_req_t *req, Role role)
{
    Session &s = s_sessions[s_next_session++ % app::WEB_SESSIONS];  // ponytail: round robin, oldest login drops first
    strcpy(s.token, random_hex(16).c_str());
    s.role = role;
    const std::string cookie = std::string("sid=") + s.token + "; Path=/; HttpOnly; SameSite=Strict";
    httpd_resp_set_hdr(req, "Set-Cookie", cookie.c_str());
    Json j = obj();
    cJSON_AddStringToObject(j.get(), "role", role == Role::Admin ? "admin" : "user");
    return send(req, j);
}

void end_sessions() { for (Session &s : s_sessions) s.role = Role::None; }

// POST /api/login {"password": "..."}: the password picks the role.
esp_err_t post_login(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string password = str(j.get(), "password");
    if (!login_enabled() || matches(ADMIN_PW, password)) return start_session(req, Role::Admin);
    if (matches(USER_PW, password)) return start_session(req, Role::User);
    vTaskDelay(pdMS_TO_TICKS(app::WEB_LOGIN_FAIL_DELAY_MS));  // ponytail: stalls the whole server, fine for one household
    return fail(req, "401 Unauthorized", "wrong password");
}

esp_err_t post_logout(httpd_req_t *req)
{
    const std::string tok = cookie_token(req);
    for (Session &s : s_sessions)
        if (s.role != Role::None && same(s.token, tok)) s.role = Role::None;
    httpd_resp_set_hdr(req, "Set-Cookie", "sid=; Path=/; Max-Age=0");
    return ok(req);
}

// POST /api/auth {"account": "admin" | "user", "password": "..."} (admin only). An empty user password removes the
// user login. Every other browser is logged out; this one gets a fresh admin session.
esp_err_t post_auth(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const Account who = str(j.get(), "account") == "user" ? USER_PW : ADMIN_PW;
    const std::string password = str(j.get(), "password");
    if ((who == ADMIN_PW || !password.empty()) && password.size() < app::WEB_PASSWORD_MIN)
        return fail(req, "400 Bad Request", "password too short");
    if (!password.empty() && matches(who == ADMIN_PW ? USER_PW : ADMIN_PW, password))
        return fail(req, "400 Bad Request", "admin and user passwords must differ");
    if (who == USER_PW && !login_enabled()) return fail(req, "400 Bad Request", "set the admin password first");
    if (save_password(who, password) != ESP_OK) return fail(req, "500 Internal Server Error", "could not save");
    end_sessions();
    return start_session(req, Role::Admin);
}

// Internet update state (see get_update / post_update below).
std::mutex s_update_mutex;
std::string s_update_url;            // the release file the last check found newer; nothing else is ever installed
std::string s_update_error;
std::atomic<int> s_update_pct{-1};   // -1 idle, 0..100 while downloading

void add_update_status(cJSON *sys)
{
    std::lock_guard lock(s_update_mutex);
    cJSON_AddNumberToObject(sys, "update_progress", s_update_pct);
    cJSON_AddStringToObject(sys, "update_error", s_update_error.c_str());
}

cJSON *podcast_json(const media::Podcast &p)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "title", p.title.c_str());
    cJSON_AddStringToObject(o, "author", p.author.c_str());
    cJSON_AddStringToObject(o, "feed_url", p.feed_url.c_str());
    cJSON_AddStringToObject(o, "image", p.image.c_str());
    return o;
}

media::Podcast podcast_from(const cJSON *o) { return {str(o, "title"), str(o, "author"), str(o, "feed_url"), str(o, "image")}; }

cJSON *episode_json(const media::Episode &e)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "title", e.title.c_str());
    cJSON_AddStringToObject(o, "url", e.url.c_str());
    cJSON_AddStringToObject(o, "date", e.date.c_str());
    cJSON_AddStringToObject(o, "guid", e.guid.c_str());
    cJSON_AddNumberToObject(o, "duration_s", e.duration_s);
    cJSON_AddNumberToObject(o, "resume_ms", media::resume_ms(e.url));
    if (media::finished(e.url)) cJSON_AddBoolToObject(o, "done", true);
    return o;
}

media::Episode episode_from(const cJSON *o)
{
    return {str(o, "title"), str(o, "url"), str(o, "date"), str(o, "guid"), uint32_t(num(o, "duration_s"))};
}

// ------------------------------------------------------------------------------------------- static files

esp_err_t asset(httpd_req_t *req, const uint8_t *start, const uint8_t *end, const char *type, bool gz = false)
{
    httpd_resp_set_type(req, type);
    if (gz) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");  // gzipped at build time (CMakeLists.txt)
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, reinterpret_cast<const char *>(start), end - start);
}

esp_err_t get_index(httpd_req_t *req) { return asset(req, console_html_start, console_html_end, "text/html; charset=utf-8", true); }
esp_err_t get_lyrics_page(httpd_req_t *req) { return asset(req, lyrics_html_start, lyrics_html_end, "text/html; charset=utf-8", true); }
esp_err_t get_js(httpd_req_t *req) { return asset(req, console_js_start, console_js_end, "text/javascript", true); }
esp_err_t get_css(httpd_req_t *req) { return asset(req, retro_css_start, retro_css_end, "text/css", true); }
esp_err_t get_manifest(httpd_req_t *req) { return asset(req, manifest_start, manifest_end, "application/manifest+json"); }
esp_err_t get_logo(httpd_req_t *req) { return asset(req, logo_start, logo_end, "image/png"); }
esp_err_t get_icon(httpd_req_t *req) { return asset(req, icon_start, icon_end, "image/png"); }

// ------------------------------------------------------------------------------------------------- status

// GET /api/screenshot[?page=player|weather|news|clock|pl|eq|pod|cfg|about|saver[&wait=ms]]: the screen as a BMP
// (16-bit RGB565, top-down). With a page, that page is shown first and given `wait` ms (default 800) to draw.
esp_err_t get_screenshot(httpd_req_t *req)
{
    const std::string page = query(req, "page"), wait = query(req, "wait");
    httpd_resp_set_type(req, "image/bmp");
    std::vector<uint8_t> chunk;
    bool header = false;
    const bool ok = ui::screenshot(page.c_str(), wait.empty() ? 800 : std::clamp(atoi(wait.c_str()), 0, 30000),
                                   [&](const uint16_t *pixels, int w) {
        if (!header) {  // BITMAPFILEHEADER + BITMAPINFOHEADER (BI_BITFIELDS) + the three masks: 66 bytes
            header = true;
            const auto le = [&](uint32_t v, int n) { for (int i = 0; i < n; i++) chunk.push_back(uint8_t(v >> (8 * i))); };
            const int h = 320 /* the panel */, row = (w * 2 + 3) & ~3;
            chunk.push_back('B'), chunk.push_back('M');
            le(66 + row * h, 4), le(0, 4), le(66, 4);
            le(40, 4), le(w, 4), le(uint32_t(-h), 4), le(1, 2), le(16, 2), le(3, 4), le(row * h, 4), le(2835, 4), le(2835, 4), le(0, 4), le(0, 4);
            le(0xF800, 4), le(0x07E0, 4), le(0x001F, 4);
        }
        const auto *b = reinterpret_cast<const uint8_t *>(pixels);
        chunk.insert(chunk.end(), b, b + w * 2);
        chunk.resize((chunk.size() + 3) & ~size_t(3));  // rows end on 4 bytes (480 px: already)
        if (chunk.size() < 16 * 960) return true;
        const bool sent = httpd_resp_send_chunk(req, reinterpret_cast<const char *>(chunk.data()), chunk.size()) == ESP_OK;
        chunk.clear();
        return sent;
    });
    if (!ok) return fail(req, "500 Internal Server Error", "screenshot failed");
    if (!chunk.empty()) httpd_resp_send_chunk(req, reinterpret_cast<const char *>(chunk.data()), chunk.size());
    return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t get_status(httpd_req_t *req)
{
    static const char *const states[] = {"stopped", "connecting", "buffering", "playing", "paused", "reconnecting", "error"};
    const audio::Status st = audio::status();
    const media::Now now = media::now();
    const wifi::Status w = wifi::status();
    Json j = obj();
    cJSON *a = cJSON_AddObjectToObject(j.get(), "audio");
    cJSON_AddStringToObject(a, "state", states[int(st.state)]);
    cJSON_AddStringToObject(a, "url", st.url.c_str());
    cJSON_AddStringToObject(a, "station", st.station.c_str());
    cJSON_AddStringToObject(a, "title", st.title.c_str());
    cJSON_AddStringToObject(a, "error", st.error.c_str());
    cJSON_AddStringToObject(a, "codec", st.codec);
    cJSON_AddNumberToObject(a, "bitrate_kbps", st.bitrate_kbps);
    cJSON_AddNumberToObject(a, "sample_rate", st.sample_rate);
    cJSON_AddNumberToObject(a, "channels", st.channels);
    cJSON_AddNumberToObject(a, "buffer_percent", st.buffer_percent);
    cJSON_AddNumberToObject(a, "position_ms", st.position_ms);
    cJSON_AddNumberToObject(a, "duration_ms", st.duration_ms);
    if (!st.title.empty() && !st.title_joined) cJSON_AddNumberToObject(a, "title_ms", st.title_ms);  // a live stream's song: where it began
    cJSON_AddBoolToObject(a, "seekable", st.seekable);
    cJSON_AddNumberToObject(a, "volume", audio::volume());
    const settings::Settings conf = settings::get();
    cJSON_AddNumberToObject(a, "balance", conf.balance);
    cJSON_AddNumberToObject(a, "podcast_speed", conf.podcast_speed);
    cJSON_AddBoolToObject(a, "external", conf.audio_output == app::AudioOutput::ExternalI2S);  // two speakers: the balance works
    cJSON *n = cJSON_AddObjectToObject(j.get(), "now");
    cJSON_AddStringToObject(n, "mode", now.mode == media::Mode::Radio ? "radio" : now.mode == media::Mode::Music ? "music" : "podcast");
    cJSON_AddNumberToObject(n, "station", now.station);
    cJSON_AddNumberToObject(n, "episode_index", now.episode_index);
    cJSON_AddStringToObject(n, "title", now.title.c_str());
    cJSON_AddStringToObject(n, "subtitle", now.subtitle.c_str());
    cJSON_AddBoolToObject(n, "favorite", now.favorite);
    cJSON_AddNumberToObject(n, "revision", media::revision());
    cJSON *wj = cJSON_AddObjectToObject(j.get(), "wifi");
    cJSON_AddStringToObject(wj, "state", w.state == wifi::State::Connected ? "connected" : w.state == wifi::State::SetupAP ? "setup_ap" : "connecting");
    cJSON_AddStringToObject(wj, "ssid", w.ssid.c_str());
    cJSON_AddStringToObject(wj, "ip", w.ip.c_str());
    cJSON_AddNumberToObject(wj, "rssi", w.rssi);
    cJSON *sys = cJSON_AddObjectToObject(j.get(), "system");
    cJSON_AddStringToObject(sys, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(sys, "slot", esp_ota_get_running_partition()->label);
    add_update_status(sys);
    cJSON_AddNumberToObject(sys, "heap", double(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    cJSON_AddNumberToObject(sys, "heap_min", double(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    cJSON_AddNumberToObject(sys, "psram", double(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    cJSON_AddNumberToObject(sys, "uptime_s", double(esp_timer_get_time() / 1000000));
    cJSON_AddBoolToObject(sys, "sd", bsp::sd_mounted());
    static const char *const FORMAT_STATE[] = {"", "running", "done", "failed"};
    cJSON_AddStringToObject(sys, "sd_format", FORMAT_STATE[int(storage::format_state())]);
    cJSON_AddStringToObject(sys, "role", is_admin(req) ? "admin" : "user");
    cJSON_AddBoolToObject(sys, "login", login_enabled());
    cJSON_AddBoolToObject(sys, "user_login", !s_hash[USER_PW].empty());
    cJSON_AddBoolToObject(sys, "data_on_sd", storage::on_sd());
    cJSON_AddNumberToObject(sys, "brightness", bsp::brightness());
    const bsp::PowerStatus p = bsp::power_status();
    cJSON_AddStringToObject(sys, "power", p.source == bsp::PowerSource::Battery ? "battery" : "5v");
    cJSON_AddNumberToObject(sys, "battery_percent", p.battery_percent);
    cJSON *c = cJSON_AddObjectToObject(j.get(), "clock");
    cJSON_AddBoolToObject(c, "valid", timekeep::valid());
    const time_t now_s = time(nullptr);
    tm local;
    localtime_r(&now_s, &local);
    char when[40];
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &local);
    cJSON_AddStringToObject(c, "local", when);  // in the device's zone, which the browser can't know
    cJSON_AddNumberToObject(c, "last_sync", double(timekeep::last_sync()));
    cJSON_AddStringToObject(c, "zone", timekeep::zone().c_str());
    cJSON_AddBoolToObject(c, "auto_zone", timekeep::auto_zone());
    cJSON_AddNumberToObject(c, "sleep_left", ui::sleep_left());  // seconds to power off, -1 = no sleep timer
    return send(req, j);
}

// POST /api/sleep {"minutes": n} | {"at": "HH:MM"} | {"cmd": "cancel" | "now"}: the sleep timer (power off); "now" is the admin's.
esp_err_t post_sleep(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd"), at = str(j.get(), "at");
    const int minutes = num(j.get(), "minutes");
    if (cmd == "cancel") ui::sleep_in(0);
    else if (cmd == "now") {
        if (!is_admin(req)) return admin_only(req);
        ui::sleep_in(1);
    }
    else if (minutes > 0) ui::sleep_in(std::min(minutes, 24 * 60) * 60);
    else if (!at.empty()) {
        int h = 0, m = 0;
        if (sscanf(at.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return fail(req, "400 Bad Request", "at: HH:MM");
        if (!timekeep::valid()) return fail(req, "409 Conflict", "the clock is not set yet");
        const time_t t = time(nullptr);
        tm now;
        localtime_r(&t, &now);
        ui::sleep_in(timekeep::seconds_until(h, m, now.tm_hour, now.tm_min, now.tm_sec));
    }
    else return fail(req, "400 Bad Request", "minutes, at or cmd missing");
    return ok(req);
}

// POST /api/player {"cmd": "play_pause" | "stop" | "next" | "prev" | "seek" | "skip" | "volume" | "station" | "url" | "history" |
//                   "forget" | "history_restore" | "favorite" | "add_station", "value": n, "url": "...", "station": {...}}
esp_err_t post_player(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    const int value = num(j.get(), "value");
    if (cmd == "play_pause") media::play_pause();
    else if (cmd == "stop") media::stop();
    else if (cmd == "next") media::next();
    else if (cmd == "prev") media::prev();
    else if (cmd == "seek") audio::seek(uint32_t(std::max(0, value)));
    else if (cmd == "skip") audio::seek(uint32_t(std::max<int64_t>(0, int64_t(audio::status().position_ms) + int64_t(value) * 1000)));
    else if (cmd == "volume") audio::set_volume(value);
    else if (cmd == "speed") media::set_podcast_speed(value);  // percent, one of app::PODCAST_SPEEDS; podcasts only
    else if (cmd == "station") media::play_station(value);
    else if (cmd == "url" && !str(j.get(), "url").empty()) media::play_url(str(j.get(), "url"));
    else if (cmd == "history" && !str(j.get(), "url").empty()) media::play_history(str(j.get(), "url"));
    else if (cmd == "forget" && !str(j.get(), "url").empty()) {  // undoes a test play (admin: it deletes)
        if (!is_admin(req)) return admin_only(req);
        media::forget(str(j.get(), "url"));
    }
    else if (cmd == "history_restore") {  // {"history": [...]} as GET /api/podcasts gave it, after a test sweep
        if (!is_admin(req)) return admin_only(req);
        char *text = cJSON_PrintUnformatted(j.get());
        if (text) media::restore_history(text);
        cJSON_free(text);
    }
    else if (cmd == "playlist") media::play_playlist(value, num(j.get(), "item", 0));  // value: the list
    else if (cmd == "favorite") media::toggle_favorite();
    else if (cmd == "add_station") {  // a search result: {"station": {...}, "value": 1 to try it now (on trial), 0 to keep it}
        const cJSON *o = cJSON_GetObjectItemCaseSensitive(j.get(), "station");
        media::Station st{str(o, "name"), str(o, "url"), str(o, "genre"), str(o, "country"), false, value != 0, str(o, "logo")};
        if (st.url.empty()) return fail(req, "400 Bad Request", "missing station.url");
        if (st.name.empty()) st.name = st.url;
        const int index = media::add_station(st);
        if (value) media::play_station(index);
    }
    else return fail(req, "400 Bad Request", "unknown cmd");
    return ok(req);
}

// ----------------------------------------------------------------------------------------------- stations

esp_err_t get_stations(httpd_req_t *req)
{
    const std::string format = query(req, "format");
    if (format == "m3u") {
        httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"stations.m3u\"");
        return send(req, media::export_m3u(), "audio/x-mpegurl");
    }
    if (format == "json") httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"stations.json\"");
    return send(req, media::export_json());
}

// PUT /api/stations {"stations": [...]}: the whole edited list (add / edit / delete / reorder / favorites).
// Saving keeps every row: one still "on trial" must not be replaced by the next search pick afterwards.
esp_err_t put_stations(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const cJSON *stations = cJSON_GetObjectItemCaseSensitive(j.get(), "stations");
    if (!cJSON_IsArray(stations)) return fail(req, "400 Bad Request", "missing stations array");  // never wipe the list
    std::vector<media::Station> list;
    const cJSON *o;
    cJSON_ArrayForEach(o, stations)
    {
        media::Station s{str(o, "name"), str(o, "url"), str(o, "genre"), str(o, "country"),
                         cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "favorite")) != 0, false, str(o, "logo")};
        if (s.url.empty()) continue;
        if (s.name.empty()) s.name = s.url;
        list.push_back(std::move(s));
    }
    media::set_stations(std::move(list));
    return ok(req);
}

// GET /api/stations/search?q=name&tag=jazz&country=BR&order=popular|trending|votes (all optional): radio-browser.info,
// playable codecs only. No parameters = the most played stations worldwide. &source=shoutcast asks SHOUTcast's
// directory instead (name, else genre, else its top list; country and order don't apply there). &flac=1 lists
// radio-browser's FLAC streams too. "quality" is the directory's codec and bitrate ("AAC 320").
esp_err_t get_station_search(httpd_req_t *req)
{
    const std::string order = query(req, "order");
    media::StationQuery q{query(req, "q"), query(req, "tag"), query(req, "country"),
                          order == "votes" ? media::StationOrder::Votes : order == "trending" ? media::StationOrder::Trending
                                                                                               : media::StationOrder::Popular,
                          query(req, "source") == "shoutcast", query(req, "flac") == "1"};
    return async_json(req, [q] {
        std::string error;
        const std::vector<media::Station> found = media::find_stations(q, &error);
        Json j = obj();
        cJSON *arr = cJSON_AddArrayToObject(j.get(), "results");
        for (const media::Station &st : found) {
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "name", st.name.c_str());
            cJSON_AddStringToObject(o, "url", st.url.c_str());
            cJSON_AddStringToObject(o, "genre", st.genre.c_str());
            cJSON_AddStringToObject(o, "country", st.country.c_str());
            cJSON_AddStringToObject(o, "logo", st.logo.c_str());
            cJSON_AddStringToObject(o, "quality", st.quality.c_str());
            cJSON_AddItemToArray(arr, o);
        }
        if (found.empty()) cJSON_AddStringToObject(j.get(), "error", error.c_str());
        return j;
    });
}

esp_err_t get_station_countries(httpd_req_t *req)
{
    return async_json(req, [] {
        std::string error;
        const std::vector<media::Country> list = media::station_countries(&error);
        Json j = obj();
        cJSON *arr = cJSON_AddArrayToObject(j.get(), "countries");
        for (const media::Country &c : list) {
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "name", c.name.c_str());
            cJSON_AddStringToObject(o, "code", c.code.c_str());
            cJSON_AddNumberToObject(o, "stations", c.stations);
            cJSON_AddItemToArray(arr, o);
        }
        if (list.empty()) cJSON_AddStringToObject(j.get(), "error", error.c_str());
        return j;
    });
}

// POST /api/stations/import: raw .m3u or stations.json text; appends stations whose URL is new.
esp_err_t post_import(httpd_req_t *req)
{
    std::string body;
    if (!read_body(req, body)) return fail(req, "400 Bad Request", "body too large");
    const size_t first = body.find_first_not_of(" \t\r\n");
    const int added = first != std::string::npos && (body[first] == '{' || body[first] == '[') ? media::import_json(body)
                                                                                                : media::import_m3u(body);
    Json j = obj();
    cJSON_AddNumberToObject(j.get(), "added", added);
    return send(req, j);
}

// ----------------------------------------------------------------------------------------------- playlists

// GET /api/playlists, or ?format=m3u&list=n for one list as a file.
esp_err_t get_playlists(httpd_req_t *req)
{
    if (query(req, "format") == "m3u") {
        const std::string m3u = media::playlist_m3u(atoi(query(req, "list").c_str()));
        if (m3u.empty()) return fail(req, "404 Not Found", "no such playlist");
        httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"playlist.m3u\"");
        return send(req, m3u, "audio/x-mpegurl");
    }
    return send(req, media::playlists_json());
}

// PUT /api/playlists {"playlists": [{"name", "items": [{"url", "name"}]}]}: the whole edited set.
esp_err_t put_playlists(httpd_req_t *req)
{
    std::string body;
    if (!read_body(req, body)) return fail(req, "400 Bad Request", "body too large");
    if (!media::set_playlists_json(body)) return fail(req, "400 Bad Request", "missing playlists array");
    return ok(req);
}

// POST /api/playlists/import?name=Jazz: raw .m3u text; a new playlist.
esp_err_t post_playlist_import(httpd_req_t *req)
{
    std::string body;
    if (!read_body(req, body)) return fail(req, "400 Bad Request", "body too large");
    const int index = media::import_playlist(query(req, "name"), body);
    if (index < 0) return fail(req, "400 Bad Request", "no playable streams or music files (or too many playlists)");
    Json j = obj();
    cJSON_AddNumberToObject(j.get(), "index", index);
    return send(req, j);
}

// GET /api/lyrics: what song, and where in it we are (the page asks every second); ?text=1 adds the words, [[ms, "line"], ...].
esp_err_t get_lyrics(httpd_req_t *req)
{
    static const char *const states[] = {"none", "loading", "missing", "ready"};  // order = lyrics::State
    const lyrics::View v = lyrics::view();
    Json j = obj();
    cJSON_AddStringToObject(j.get(), "state", states[int(v.state)]);
    cJSON_AddStringToObject(j.get(), "artist", v.artist.c_str());
    cJSON_AddStringToObject(j.get(), "song", v.song.c_str());
    const media::Now now = media::now();
    cJSON_AddStringToObject(j.get(), "station", (now.mode == media::Mode::Radio ? now.title : now.subtitle).c_str());  // or the folder, the show
    cJSON_AddBoolToObject(j.get(), "playing", audio::status().state == audio::State::Playing);
    cJSON_AddBoolToObject(j.get(), "radio", now.mode == media::Mode::Radio);
    cJSON_AddBoolToObject(j.get(), "synced", v.text && v.text->synced);
    cJSON_AddBoolToObject(j.get(), "timed", v.timed);
    cJSON_AddNumberToObject(j.get(), "ms", v.ms);
    cJSON_AddNumberToObject(j.get(), "offset_ms", v.offset_ms);
    cJSON_AddNumberToObject(j.get(), "lines", v.text ? v.text->count() : 0);
    if (v.text && !query(req, "text").empty()) {
        cJSON *text = cJSON_AddArrayToObject(j.get(), "text");
        for (int i = 0; i < v.text->count(); i++) {
            cJSON *l = cJSON_CreateArray();
            cJSON_AddItemToArray(l, cJSON_CreateNumber(v.text->lines[size_t(i)].ms));
            cJSON_AddItemToArray(l, cJSON_CreateString(v.text->line(i)));
            cJSON_AddItemToArray(text, l);
        }
    }
    return send(req, j);
}

// POST /api/lyrics {"cmd": "sync", "line": 12}: that line is being sung now; {"cmd": "nudge", "ms": 500}.
esp_err_t post_lyrics(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    if (cmd == "sync") lyrics::sync_to(num(j.get(), "line", -1));
    else if (cmd == "nudge") lyrics::nudge(std::clamp(num(j.get(), "ms"), -60000, 60000));
    else return fail(req, "400 Bad Request", "unknown cmd");
    return ok(req);
}

// GET /api/songs: what the radio played, newest first, as songs.tsv has it (media.h); ?format=csv for a spreadsheet.
esp_err_t get_songs(httpd_req_t *req)
{
    if (query(req, "format") != "csv") return send(req, media::song_log(), "text/tab-separated-values; charset=utf-8");
    httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"songs.csv\"");
    return send(req, "\xEF\xBB\xBF" + media::songs_csv(), "text/csv; charset=utf-8");  // the mark: Excel reads UTF-8 by it
}

// POST /api/songs {"cmd": "keep", "at": <its time>, "on": true} or {"cmd": "clear"} (all but the kept ones).
esp_err_t post_songs(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    const cJSON *at = cJSON_GetObjectItemCaseSensitive(j.get(), "at");
    if (cmd == "keep" && cJSON_IsNumber(at)) media::keep_song(int64_t(at->valuedouble), cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j.get(), "on")));
    else if (cmd == "clear") {
        if (!is_admin(req)) return admin_only(req);
        media::clear_songs();
    }
    else return fail(req, "400 Bad Request", "unknown cmd");
    return ok(req);
}

// ----------------------------------------------------------------------------------------------- podcasts

esp_err_t get_podcasts(httpd_req_t *req)
{
    Json j = obj();
    cJSON *subs = cJSON_AddArrayToObject(j.get(), "subscriptions");
    for (const media::Podcast &p : media::subscriptions()) cJSON_AddItemToArray(subs, podcast_json(p));
    cJSON *hist = cJSON_AddArrayToObject(j.get(), "history");
    for (const media::HistoryItem &h : media::history()) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", h.title.c_str());
        cJSON_AddStringToObject(o, "podcast", h.podcast.c_str());
        cJSON_AddStringToObject(o, "url", h.url.c_str());
        cJSON_AddNumberToObject(o, "at", double(h.at));
        cJSON_AddNumberToObject(o, "resume_ms", media::resume_ms(h.url));
        cJSON_AddItemToArray(hist, o);
    }
    const media::Now now = media::now();
    if (now.mode == media::Mode::Podcast) {  // the list the current episode came from
        cJSON_AddItemToObject(j.get(), "playing_podcast", podcast_json(now.podcast));
        cJSON *eps = cJSON_AddArrayToObject(j.get(), "playing_episodes");
        for (const media::Episode &e : media::episodes()) cJSON_AddItemToArray(eps, episode_json(e));
    }
    return send(req, j);
}

esp_err_t get_search(httpd_req_t *req)
{
    const std::string q = query(req, "q"), dir = query(req, "dir");
    const media::Directory d = dir == "podcastindex" ? media::Directory::PodcastIndex
                               : dir == "fyyd"       ? media::Directory::Fyyd
                                                     : media::Directory::ITunes;
    if (q.empty()) return fail(req, "400 Bad Request", "missing q");
    return async_json(req, [q, d] {
        std::string error;
        const std::vector<media::Podcast> found = media::search(q, d, &error);
        Json j = obj();
        cJSON *arr = cJSON_AddArrayToObject(j.get(), "results");
        for (const media::Podcast &p : found) {
            cJSON *o = podcast_json(p);
            cJSON_AddBoolToObject(o, "subscribed", media::subscribed(p.feed_url));
            cJSON_AddItemToArray(arr, o);
        }
        if (found.empty()) cJSON_AddStringToObject(j.get(), "error", error.c_str());
        return j;
    });
}

esp_err_t get_feed(httpd_req_t *req)
{
    const std::string url = query(req, "url");
    if (url.empty()) return fail(req, "400 Bad Request", "missing url");
    return async_json(req, [url] {
        media::Feed feed;
        std::string error;
        Json j = obj();
        if (!media::fetch_feed(url, feed, &error)) {
            cJSON_AddStringToObject(j.get(), "error", error.c_str());
            return j;
        }
        cJSON_AddItemToObject(j.get(), "podcast", podcast_json({feed.title, feed.author, url, ""}));
        cJSON_AddBoolToObject(j.get(), "subscribed", media::subscribed(url));
        cJSON *eps = cJSON_AddArrayToObject(j.get(), "episodes");
        for (const media::Episode &e : feed.episodes) cJSON_AddItemToArray(eps, episode_json(e));
        return j;
    });
}

// POST /api/podcasts {"cmd": "subscribe" | "unsubscribe" | "play", "podcast": {...}, "episodes": [...], "index": n}
esp_err_t post_podcasts(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    const media::Podcast p = podcast_from(cJSON_GetObjectItemCaseSensitive(j.get(), "podcast"));
    if (p.feed_url.empty()) return fail(req, "400 Bad Request", "missing podcast.feed_url");
    if (cmd == "subscribe") media::subscribe(p);
    else if (cmd == "unsubscribe") {
        if (!is_admin(req)) return admin_only(req);
        media::unsubscribe(p.feed_url);
    }
    else if (cmd == "play") {
        std::vector<media::Episode> eps;
        const cJSON *o;
        cJSON_ArrayForEach(o, cJSON_GetObjectItemCaseSensitive(j.get(), "episodes")) eps.push_back(episode_from(o));
        media::play_episode(p, eps, num(j.get(), "index"));
    } else {
        return fail(req, "400 Bad Request", "unknown cmd");
    }
    return ok(req);
}

// ------------------------------------------------------------------------------------------------ weather

esp_err_t get_weather(httpd_req_t *req)
{
    const settings::Settings conf = settings::get();
    Json j = obj();
    cJSON_AddBoolToObject(j.get(), "fahrenheit", conf.fahrenheit);
    cJSON_AddBoolToObject(j.get(), "home_auto_ip", conf.home_auto_ip);
    cJSON_AddNumberToObject(j.get(), "refresh_min", conf.weather_refresh_min);
    cJSON *arr = cJSON_AddArrayToObject(j.get(), "cities");
    for (const weather::Report &r : weather::reports()) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", r.name.c_str());
        cJSON_AddStringToObject(o, "country", r.country.c_str());
        cJSON_AddBoolToObject(o, "home", r.home);
        cJSON_AddBoolToObject(o, "valid", r.valid);
        cJSON_AddNumberToObject(o, "temp_c", r.temp_c);
        cJSON_AddNumberToObject(o, "feels_c", r.feels_c);
        cJSON_AddNumberToObject(o, "humidity", r.humidity);
        cJSON_AddNumberToObject(o, "wind_kmh", r.wind_kmh);
        cJSON_AddNumberToObject(o, "code", r.code);
        cJSON_AddBoolToObject(o, "day", r.day);
        cJSON_AddStringToObject(o, "updated", r.updated.c_str());
        cJSON *days = cJSON_AddArrayToObject(o, "days");
        for (const weather::Day &d : r.days) {
            cJSON *dj = cJSON_CreateObject();
            cJSON_AddStringToObject(dj, "dow", d.dow);
            cJSON_AddNumberToObject(dj, "code", d.code);
            cJSON_AddNumberToObject(dj, "hi_c", d.hi_c);
            cJSON_AddNumberToObject(dj, "lo_c", d.lo_c);
            cJSON_AddItemToArray(days, dj);
        }
        cJSON_AddItemToArray(arr, o);
    }
    return send(req, j);
}

esp_err_t get_places(httpd_req_t *req)
{
    const std::string q = query(req, "q");
    if (q.empty()) return fail(req, "400 Bad Request", "missing q");
    return async_json(req, [q] {
        std::string error;
        const std::vector<weather::Place> found = weather::search(q, &error);
        Json j = obj();
        cJSON *arr = cJSON_AddArrayToObject(j.get(), "results");
        for (const weather::Place &p : found) {
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "name", p.name.c_str());
            cJSON_AddStringToObject(o, "country", p.country.c_str());
            cJSON_AddStringToObject(o, "region", p.region.c_str());
            cJSON_AddNumberToObject(o, "lat", p.lat);
            cJSON_AddNumberToObject(o, "lon", p.lon);
            cJSON_AddItemToArray(arr, o);
        }
        if (found.empty()) cJSON_AddStringToObject(j.get(), "error", error.c_str());
        return j;
    });
}

// POST /api/weather {"cmd": "refresh" | "locate" | "add" | "remove", "place": {...}, "index": n}
esp_err_t post_weather(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    if (cmd == "refresh") weather::refresh();
    else if (cmd == "locate") weather::locate_home();
    else if (cmd == "remove") {
        if (!is_admin(req)) return admin_only(req);
        weather::remove_city(num(j.get(), "index", -1));
    }
    else if (cmd == "add") {
        const cJSON *p = cJSON_GetObjectItemCaseSensitive(j.get(), "place");
        const cJSON *lat = cJSON_GetObjectItemCaseSensitive(p, "lat"), *lon = cJSON_GetObjectItemCaseSensitive(p, "lon");
        if (str(p, "name").empty() || !cJSON_IsNumber(lat) || !cJSON_IsNumber(lon)) return fail(req, "400 Bad Request", "bad place");
        if (!weather::add_city({str(p, "name"), str(p, "country"), str(p, "region"), lat->valuedouble, lon->valuedouble}))
            return fail(req, "409 Conflict", "already 4 cities");
    } else {
        return fail(req, "400 Bad Request", "unknown cmd");
    }
    return ok(req);
}

// --------------------------------------------------------------------------------------------------- news

esp_err_t get_news(httpd_req_t *req)
{
    const settings::Settings conf = settings::get();
    Json j = obj();
    cJSON_AddNumberToObject(j.get(), "refresh_min", conf.news_refresh_min);
    cJSON_AddNumberToObject(j.get(), "max_items", conf.news_max_items);
    cJSON_AddBoolToObject(j.get(), "mark_new", conf.news_mark_new);
    cJSON_AddBoolToObject(j.get(), "enabled", conf.news_enabled);
    cJSON_AddNumberToObject(j.get(), "max_feeds", app::NEWS_MAX_FEEDS);
    cJSON *feeds = cJSON_AddArrayToObject(j.get(), "feeds");
    for (const news::FeedState &f : news::feeds()) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", f.name.c_str());
        cJSON_AddStringToObject(o, "url", f.url.c_str());
        cJSON_AddBoolToObject(o, "fetched", f.fetched);
        cJSON_AddBoolToObject(o, "ok", f.ok);
        cJSON_AddStringToObject(o, "error", f.error.c_str());
        cJSON_AddNumberToObject(o, "items", f.items);
        cJSON_AddBoolToObject(o, "enabled", f.enabled);
        cJSON_AddItemToArray(feeds, o);
    }
    cJSON *items = cJSON_AddArrayToObject(j.get(), "items");
    for (const news::Item &it : news::items()) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", it.title.c_str());
        cJSON_AddStringToObject(o, "link", it.link.c_str());
        cJSON_AddStringToObject(o, "summary", it.summary.c_str());
        cJSON_AddStringToObject(o, "source", it.source.c_str());
        cJSON_AddNumberToObject(o, "time", double(it.time));
        cJSON_AddStringToObject(o, "age", news::age(it.time).c_str());
        cJSON_AddBoolToObject(o, "fresh", it.fresh);
        cJSON_AddItemToArray(items, o);
    }
    return send(req, j);
}

// POST /api/news {"cmd": "add", "url": "..."} | {"cmd": "remove", "index": n} | {"cmd": "feed", "index": n, "enabled": bool} | {"cmd": "refresh"} | {"cmd": "viewed"} | {"cmd": "clear"}
esp_err_t post_news(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    if (cmd == "add") {
        const std::string url = str(j.get(), "url");
        if (url.empty()) return fail(req, "400 Bad Request", "missing url");
        return async_json(req, [url] {  // downloads the feed to check it
            std::string error;
            Json r = obj();
            if (news::add_feed(url, &error)) cJSON_AddBoolToObject(r.get(), "ok", true);
            else cJSON_AddStringToObject(r.get(), "error", error.c_str());
            return r;
        });
    }
    if (cmd == "remove") {
        if (!is_admin(req)) return admin_only(req);
        news::remove_feed(num(j.get(), "index", -1));
    }
    else if (cmd == "feed") news::set_feed_enabled(num(j.get(), "index", -1), cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j.get(), "enabled")));
    else if (cmd == "refresh") news::refresh();
    else if (cmd == "viewed") news::mark_viewed();
    else if (cmd == "clear") news::clear();
    else return fail(req, "400 Bad Request", "unknown cmd");
    return ok(req);
}

// ----------------------------------------------------------------------------------------------- settings

esp_err_t get_settings(httpd_req_t *req)
{
    Json j(cJSON_Parse(settings::to_json(settings::get()).c_str()), cJSON_Delete);
    if (cJSON *secret = cJSON_GetObjectItemCaseSensitive(j.get(), "podcast_index_secret"); cJSON_IsString(secret) && *secret->valuestring)
        cJSON_SetValuestring(secret, SECRET_MASK);  // write-only from the browser's point of view
    if (cJSON *pin = cJSON_GetObjectItemCaseSensitive(j.get(), "screen_pin"); cJSON_IsString(pin) && *pin->valuestring)
        cJSON_SetValuestring(pin, PIN_MASK);  // write-only too: the browser only learns that one is set
    cJSON *zones = cJSON_AddArrayToObject(j.get(), "time_zones");  // read-only: the choices for "timezone"
    for (const app::TimeZone &z : app::TIME_ZONES) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", z.name);
        cJSON_AddStringToObject(o, "posix", z.posix);
        cJSON_AddItemToArray(zones, o);
    }
    return send(req, j);
}

// POST /api/settings {any subset of the settings keys}: merged into the current settings, then applied.
esp_err_t post_settings(httpd_req_t *req)
{
    const Json patch = json_body(req);
    if (!patch) return ESP_OK;
    if (!cJSON_IsObject(patch.get())) return fail(req, "400 Bad Request", "expected a JSON object");  // [..] has unnamed items
    if (!is_admin(req))
        for (const cJSON *item = patch->child; item; item = item->next)
            if (std::none_of(std::begin(app::WEB_USER_SETTINGS), std::end(app::WEB_USER_SETTINGS),
                             [item](const char *key) { return !strcmp(key, item->string); }))
                return admin_only(req);
    Json merged(cJSON_Parse(settings::to_json(settings::get()).c_str()), cJSON_Delete);
    for (cJSON *item = patch->child; item; item = item->next) {
        if (!strcmp(item->string, "podcast_index_secret") && cJSON_IsString(item) && !strcmp(item->valuestring, SECRET_MASK)) continue;
        if (!strcmp(item->string, "screen_pin") && cJSON_IsString(item) && !strcmp(item->valuestring, PIN_MASK)) continue;
        if (!strcmp(item->string, "cities") || !strcmp(item->string, "news_feeds") || !strcmp(item->string, "time_zones")) continue;  // edited through /api/weather, /api/news
        cJSON *copy = cJSON_Duplicate(item, true);
        if (!cJSON_ReplaceItemInObjectCaseSensitive(merged.get(), item->string, copy)) cJSON_Delete(copy);  // no such setting
    }
    const settings::Settings next = settings::from_json(print(merged.get()).c_str());
    const settings::Settings before = settings::get();
    settings::update([&](settings::Settings &s) {
        const std::vector<settings::City> cities = s.cities;
        s = next;
        s.cities = cities;
    });
    if (next.brightness != before.brightness && !ui::screen_blank()) bsp::set_brightness(next.brightness);
    if (next.volume != before.volume) audio::set_volume(next.volume);
    if (next.balance != before.balance) audio::set_balance(next.balance);
    if (next.eq != before.eq) audio::set_eq(next.eq);
    if (next.home_auto_ip && !before.home_auto_ip) weather::locate_home();
    if (next.fahrenheit != before.fahrenheit || next.weather_refresh_min != before.weather_refresh_min) weather::refresh();
    if (next.ntp_server != before.ntp_server || next.timezone != before.timezone) timekeep::apply();
    if (next.news_max_items != before.news_max_items || next.news_mark_new != before.news_mark_new) news::refresh();  // also redraws the card
    return get_settings(req);
}

// ------------------------------------------------------------------------------------------- Wi-Fi, system

esp_err_t get_scan(httpd_req_t *req)
{
    return async_json(req, [] {
        Json j = obj();
        cJSON *arr = cJSON_AddArrayToObject(j.get(), "networks");
        for (const wifi::Network &n : wifi::scan()) {
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "ssid", n.ssid.c_str());
            cJSON_AddNumberToObject(o, "rssi", n.rssi);
            cJSON_AddBoolToObject(o, "secure", n.secure);
            cJSON_AddItemToArray(arr, o);
        }
        return j;
    });
}

esp_err_t post_wifi(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    if (wifi::connect(str(j.get(), "ssid"), str(j.get(), "password")) != ESP_OK)
        return fail(req, "400 Bad Request", "name or password too long");
    return ok(req);
}

void restart_soon()
{
    xTaskCreate([](void *) {
        vTaskDelay(pdMS_TO_TICKS(1000));  // let the response reach the browser (and playback stop)
        storage::flush();
        esp_restart();
    }, "restart", 6144, nullptr, 1, nullptr);
}

// GET /api/storage: the card's size and free space (a FAT scan, so on the net task), for the format warning.
esp_err_t get_storage(httpd_req_t *req)
{
    return async_json(req, [] {
        uint64_t total = 0, free = 0;
        const bool card = storage::format_state() != storage::FormatState::Running && bsp::sd_usage(total, free);
        Json j = obj();
        cJSON_AddBoolToObject(j.get(), "sd", card);
        cJSON_AddNumberToObject(j.get(), "total_mb", double(total >> 20));
        cJSON_AddNumberToObject(j.get(), "free_mb", double(free >> 20));
        return j;
    });
}

// POST /api/storage {"cmd": "eject" | "use_sd"}: the card's data to internal flash and leave it unused / move the data
// onto the inserted card. Done on the net task; the device screen tells the result.
// {"cmd": "format", "confirm": "FORMAT", "password": "..."}: erases the card (admin; the password again when a login is set).
esp_err_t post_storage(httpd_req_t *req)
{
    const Json j = json_body(req);
    if (!j) return ESP_OK;
    const std::string cmd = str(j.get(), "cmd");
    if (cmd == "eject") net::post(storage::eject);
    else if (cmd == "use_sd") net::post(storage::use_sd);
    else if (cmd == "format") {
        if (str(j.get(), "confirm") != "FORMAT") return fail(req, "400 Bad Request", "type FORMAT to confirm");
        if (login_enabled() && !matches(ADMIN_PW, str(j.get(), "password"))) {
            vTaskDelay(pdMS_TO_TICKS(app::WEB_LOGIN_FAIL_DELAY_MS));
            return fail(req, "403 Forbidden", "wrong password");
        }
        if (!bsp::sd_mounted()) return fail(req, "409 Conflict", "no SD card");
        if (storage::format_state() == storage::FormatState::Running) return fail(req, "409 Conflict", "already formatting");
        if (audio::status().url.rfind("file:", 0) == 0) media::stop();  // a card track plays: let go of the card
        net::post(storage::format_sd);
    }
    else return fail(req, "400 Bad Request", "unknown cmd");
    return ok(req);
}

// POST /api/touch: opens the touch calibration on the device's screen (the taps happen there).
esp_err_t post_touch(httpd_req_t *req)
{
    if (!bsp::touch()) return fail(req, "409 Conflict", "no touch controller found");
    ui::calibrate_touch();
    return ok(req);
}

esp_err_t post_reboot(httpd_req_t *req)
{
    media::stop();
    settings::flush();
    ok(req);
    restart_soon();
    return ESP_OK;
}

// GET /api/update: the latest GitHub release against this build. POST /api/update installs it: the download runs on
// the net task with progress in /api/status (system.update_progress), with the same safety as POST /api/ota below.
esp_err_t get_update(httpd_req_t *req)
{
    return async_json(req, [] {
        Json j = obj();
        const char *current = esp_app_get_description()->version;
        cJSON_AddStringToObject(j.get(), "current", current);
        const net::Response r = net::get(app::UPDATE_RELEASES_URL, app::UPDATE_RELEASE_MAX_BYTES,
                                         {{"Accept", "application/vnd.github+json"}});
        if (!r.ok()) {
            cJSON_AddStringToObject(j.get(), "error", r.status == 404 ? "no release published yet" : r.error.c_str());
            return j;
        }
        const Json rel(cJSON_Parse(r.body.c_str()), cJSON_Delete);
        const std::string tag = str(rel.get(), "tag_name");
        std::string url, notes = str(rel.get(), "body");
        const cJSON *a;
        cJSON_ArrayForEach(a, cJSON_GetObjectItemCaseSensitive(rel.get(), "assets"))
            if (str(a, "name") == app::UPDATE_ASSET) url = str(a, "browser_download_url");
        if (notes.size() > app::UPDATE_NOTES_MAX) {
            notes.resize(app::UPDATE_NOTES_MAX);
            while (!notes.empty() && (uint8_t(notes.back()) & 0x80)) notes.pop_back();  // no cut UTF-8 sequence
            notes += "...";
        }
        const bool newer = update::newer(tag, current) && url.starts_with("https://");
        cJSON_AddStringToObject(j.get(), "latest", tag.c_str());
        cJSON_AddStringToObject(j.get(), "notes", notes.c_str());
        cJSON_AddStringToObject(j.get(), "page", str(rel.get(), "html_url").c_str());
        cJSON_AddBoolToObject(j.get(), "newer", newer);
        std::lock_guard lock(s_update_mutex);
        s_update_url = newer ? url : "";
        return j;
    });
}

void install_update(const std::string &url)  // net task
{
    vTaskDelay(pdMS_TO_TICKS(200));  // let playback stop
    esp_http_client_config_t http = {};
    http.url = url.c_str();
    http.crt_bundle_attach = esp_crt_bundle_attach;
    http.timeout_ms = app::STREAM_HTTP_TIMEOUT_MS;
    http.user_agent = app::STREAM_USER_AGENT;
    http.buffer_size = 4096;     // GitHub redirects the download with long headers
    http.buffer_size_tx = 2048;  // to a long signed URL
    esp_https_ota_config_t cfg = {};
    cfg.http_config = &http;
    esp_https_ota_handle_t ota = nullptr;
    esp_err_t err = esp_https_ota_begin(&cfg, &ota);
    if (err == ESP_OK) {
        while ((err = esp_https_ota_perform(ota)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
            const int size = esp_https_ota_get_image_size(ota), got = esp_https_ota_get_image_len_read(ota);
            if (size > 0) s_update_pct = std::min(99, int(int64_t(got) * 100 / size));
        }
        if (err == ESP_OK && !esp_https_ota_is_complete_data_received(ota)) err = ESP_ERR_INVALID_SIZE;
        if (err == ESP_OK) err = esp_https_ota_finish(ota);  // checks the image, then sets the boot slot
        else esp_https_ota_abort(ota);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "update from %s: %s", url.c_str(), esp_err_to_name(err));
        std::lock_guard lock(s_update_mutex);
        s_update_error = std::string("update failed: ") + esp_err_to_name(err);
        s_update_pct = -1;
        return;
    }
    ESP_LOGI(TAG, "update installed, rebooting");
    s_update_pct = 100;
    restart_soon();
}

esp_err_t post_update(httpd_req_t *req)
{
    std::string url;
    {
        std::lock_guard lock(s_update_mutex);
        url = s_update_url;
        if (url.empty()) return fail(req, "400 Bad Request", "check for updates first");
        if (s_update_pct >= 0) return fail(req, "409 Conflict", "already updating");
        s_update_pct = 0;
        s_update_error.clear();
    }
    media::stop();
    settings::flush();
    net::post([url] { install_update(url); });
    return ok(req);
}

// POST /api/ota: the raw .bin as the body. Playback stops first so the flash writes don't starve audio, and the
// image is checked by esp_ota_end() before the boot slot changes. The new firmware must then confirm itself
// (main.cpp validate_ota) or the bootloader rolls back.
// POST /api/music?path=Folder/Sub&name=Song.mp3, the file as the body: into that card folder (made if missing), through
// a .part file so an interrupted upload leaves nothing half written. Replaces a file of the same name.
esp_err_t post_music(httpd_req_t *req)
{
    const std::string path = media::music_path(query(req, "path"), query(req, "name"));
    if (path.empty()) return fail(req, "400 Bad Request", "not a music file name, or a folder outside the card");
    if (!bsp::sd_mounted()) return fail(req, "409 Conflict", "no SD card");
    if (storage::format_state() == storage::FormatState::Running) return fail(req, "409 Conflict", "the card is being formatted");
    if (req->content_len == 0 || req->content_len > app::MUSIC_UPLOAD_MAX_BYTES) return fail(req, "400 Bad Request", "empty or too big");
    for (size_t slash = strlen(app::SD_MOUNT) + 1; (slash = path.find('/', slash)) != std::string::npos; slash++)
        mkdir(path.substr(0, slash).c_str(), 0775);  // each folder on the way; an existing one just fails
    const std::string part = path + ".part";
    FILE *f = fopen(part.c_str(), "wb");
    if (!f) return fail(req, "500 Internal Server Error", "can't create the file");
    std::unique_ptr<char[]> buf(new char[app::OTA_CHUNK_BYTES]);
    size_t left = req->content_len;
    const char *error = nullptr;
    for (int timeouts = 0; left > 0 && !error;) {
        const int n = httpd_req_recv(req, buf.get(), std::min(left, app::OTA_CHUNK_BYTES));
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
        timeouts = 0;
        if (n <= 0) error = "upload interrupted";
        else if (fwrite(buf.get(), 1, size_t(n), f) != size_t(n)) error = "write failed (card full?)";
        else left -= size_t(n);
    }
    if (fclose(f) != 0 && !error) error = "write failed (card full?)";
    if (!error) unlink(path.c_str());  // FAT can't rename over a file; a failed upload keeps the old one
    if (!error && rename(part.c_str(), path.c_str()) != 0) error = "can't rename the file";
    if (error) {
        unlink(part.c_str());
        return fail(req, "500 Internal Server Error", error);
    }
    ESP_LOGI(TAG, "music: %s (%u bytes)", path.c_str(), unsigned(req->content_len));
    return ok(req);
}

esp_err_t post_ota(httpd_req_t *req)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
    if (!slot) return fail(req, "500 Internal Server Error", "no OTA slot");
    if (req->content_len == 0 || req->content_len > slot->size) return fail(req, "400 Bad Request", "image size does not fit the OTA slot");
    ESP_LOGI(TAG, "OTA: %u bytes -> %s", unsigned(req->content_len), slot->label);
    media::stop();
    settings::flush();
    vTaskDelay(pdMS_TO_TICKS(200));

    esp_ota_handle_t ota = 0;
    esp_err_t err = esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota);
    if (err != ESP_OK) return fail(req, "500 Internal Server Error", std::string("ota begin: ") + esp_err_to_name(err));
    std::unique_ptr<char[]> buf(new char[app::OTA_CHUNK_BYTES]);
    size_t left = req->content_len;
    int timeouts = 0;
    while (left > 0) {
        const int n = httpd_req_recv(req, buf.get(), std::min(left, app::OTA_CHUNK_BYTES));
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
        if (n <= 0) {
            esp_ota_abort(ota);
            return fail(req, "400 Bad Request", "upload interrupted");
        }
        timeouts = 0;
        if ((err = esp_ota_write(ota, buf.get(), size_t(n))) != ESP_OK) {
            esp_ota_abort(ota);
            return fail(req, "500 Internal Server Error", std::string("ota write: ") + esp_err_to_name(err));
        }
        left -= size_t(n);
    }
    if ((err = esp_ota_end(ota)) != ESP_OK) return fail(req, "400 Bad Request", std::string("image rejected: ") + esp_err_to_name(err));
    if ((err = esp_ota_set_boot_partition(slot)) != ESP_OK)
        return fail(req, "500 Internal Server Error", std::string("set boot: ") + esp_err_to_name(err));
    ESP_LOGI(TAG, "OTA written, rebooting into %s", slot->label);
    ok(req);
    restart_soon();
    return ESP_OK;
}

struct Route {
    const char *uri;
    httpd_method_t method;
    esp_err_t (*handler)(httpd_req_t *);
    Role need;
};

// A web page from another site must not drive the device through the visitor's browser: with no password set, anyone on
// the network is the admin. Browsers send Origin with every POST and PUT; curl and scripts send none and still work.
bool cross_site(httpd_req_t *req)
{
    if (req->method == HTTP_GET || !httpd_req_get_hdr_value_len(req, "Origin")) return false;
    char origin[128], host[128];
    return httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof origin) != ESP_OK ||
           httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) != ESP_OK || !same_origin(origin, host);
}

esp_err_t guarded(httpd_req_t *req)
{
    if (cross_site(req)) return fail(req, "403 Forbidden", "request from another site");
    const Route &r = *static_cast<const Route *>(req->user_ctx);
    const Role have = role_of(req);
    if (have < r.need) return have == Role::None ? fail(req, "401 Unauthorized", "login") : admin_only(req);
    return r.handler(req);
}

}  // namespace

esp_err_t start()
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = app::HTTP_PORT;
    constexpr int MAX_ROUTES = 48;
    cfg.max_uri_handlers = MAX_ROUTES;
    cfg.stack_size = 8192;
    cfg.core_id = 0;
    cfg.lru_purge_enable = true;
    cfg.max_open_sockets = 7;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server = nullptr;
    esp_err_t err = httpd_start(&server, &cfg);
    if (err != ESP_OK) return err;
    load_passwords();
    constexpr Role ANY = Role::None, USER = Role::User, ADMIN = Role::Admin;
    static const Route routes[] = {
        {"/", HTTP_GET, get_index, ANY},
        {"/console.js", HTTP_GET, get_js, ANY},
        {"/retro.css", HTTP_GET, get_css, ANY},
        {"/manifest.webmanifest", HTTP_GET, get_manifest, ANY},
        {"/icon-192.png", HTTP_GET, get_icon, ANY},
        {"/logo.png", HTTP_GET, get_logo, ANY},
        {"/api/status", HTTP_GET, get_status, USER},
        {"/api/screenshot", HTTP_GET, get_screenshot, USER},
        {"/api/player", HTTP_POST, post_player, USER},
        {"/api/sleep", HTTP_POST, post_sleep, USER},
        {"/api/stations", HTTP_GET, get_stations, USER},
        {"/api/stations", HTTP_PUT, put_stations, ADMIN},
        {"/api/stations/import", HTTP_POST, post_import, ADMIN},
        {"/api/stations/search", HTTP_GET, get_station_search, USER},
        {"/api/stations/countries", HTTP_GET, get_station_countries, USER},
        {"/api/playlists", HTTP_GET, get_playlists, USER},
        {"/api/playlists", HTTP_PUT, put_playlists, ADMIN},
        {"/api/playlists/import", HTTP_POST, post_playlist_import, ADMIN},
        {"/lyrics", HTTP_GET, get_lyrics_page, ANY},
        {"/api/lyrics", HTTP_GET, get_lyrics, USER},
        {"/api/lyrics", HTTP_POST, post_lyrics, USER},
        {"/api/songs", HTTP_GET, get_songs, USER},
        {"/api/songs", HTTP_POST, post_songs, USER},
        {"/api/podcasts", HTTP_GET, get_podcasts, USER},
        {"/api/podcasts", HTTP_POST, post_podcasts, USER},
        {"/api/podcasts/search", HTTP_GET, get_search, USER},
        {"/api/podcasts/feed", HTTP_GET, get_feed, USER},
        {"/api/weather", HTTP_GET, get_weather, USER},
        {"/api/weather", HTTP_POST, post_weather, USER},
        {"/api/weather/search", HTTP_GET, get_places, USER},
        {"/api/news", HTTP_GET, get_news, USER},
        {"/api/news", HTTP_POST, post_news, USER},
        {"/api/settings", HTTP_GET, get_settings, USER},
        {"/api/settings", HTTP_POST, post_settings, USER},
        {"/api/wifi/scan", HTTP_GET, get_scan, ADMIN},
        {"/api/wifi", HTTP_POST, post_wifi, ADMIN},
        {"/api/touch", HTTP_POST, post_touch, ADMIN},
        {"/api/reboot", HTTP_POST, post_reboot, ADMIN},
        {"/api/storage", HTTP_GET, get_storage, ADMIN},
        {"/api/storage", HTTP_POST, post_storage, ADMIN},
        {"/api/ota", HTTP_POST, post_ota, ADMIN},
        {"/api/music", HTTP_POST, post_music, ADMIN},
        {"/api/update", HTTP_GET, get_update, ADMIN},
        {"/api/update", HTTP_POST, post_update, ADMIN},
        {"/api/login", HTTP_POST, post_login, ANY},
        {"/api/logout", HTTP_POST, post_logout, ANY},
        {"/api/auth", HTTP_POST, post_auth, ADMIN},
    };
    static_assert(std::size(routes) <= MAX_ROUTES);  // the ones over it are dropped with only a log line
    for (const Route &r : routes) {
        httpd_uri_t u = {};
        u.uri = r.uri;
        u.method = r.method;
        u.handler = guarded;
        u.user_ctx = const_cast<Route *>(&r);
        httpd_register_uri_handler(server, &u);
    }
    ESP_LOGI(TAG, "Web Console on port %d", app::HTTP_PORT);
    return ESP_OK;
}

}  // namespace web
