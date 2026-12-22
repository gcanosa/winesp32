// Rain radar of the Weather card's current city (RainViewer, the past 2 hours). A frame is one RainViewer image centred on
// the city, composed over our own coastline map into RGB565 (PSRAM) on the net task; the screen loops over them.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <memory>

#include "app_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "lvgl.h"
#include "miniz.h"
#include "net.h"
#include "radar_logic.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi.h"

extern const uint8_t radar_map_start[] asm("_binary_radar_map_bin_z_start");
extern const uint8_t radar_map_end[] asm("_binary_radar_map_bin_z_end");

namespace ui {
namespace {

constexpr int MAP_W = 468, MAP_H = 250;
constexpr int N = app::RADAR_FRAMES;
const char *TAG = "radar";

void *psram(size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM); }

// A frame's RGB565 pixels as runs (radar_logic::rle_row), in PSRAM.
struct Picture {
    uint16_t *rle = nullptr;
    size_t words = 0;
    ~Picture() { heap_caps_free(rle); }
};
using Shot = std::shared_ptr<const Picture>;

// One load, shared with its net jobs: it outlives the screen until the job in flight is done.
struct Session {
    float lat = 0, lon = 0;
    net::Keep keep;  // the tiles' connection; net task only
    std::vector<radar_logic::Frame> list;  // complete before count is set
    std::atomic<int> count{0}, fetched{0};
    std::atomic<bool> closed{false}, done{false}, mapped{false};  // mapped: mask is drawn
    uint8_t *mask = nullptr;
    Shot hold[N];  // net task
    std::atomic<const Picture *> px[N]{};
    uint16_t *screen = nullptr;  // the frame shown, unpacked; this and dsc: LVGL task only
    lv_image_dsc_t dsc{};
    uint32_t loaded_at = 0;
    ~Session()
    {
        heap_caps_free(mask);
        heap_caps_free(screen);
    }
};
using Ref = std::shared_ptr<Session>;

// The frames made so far (by URL), so a screensaver coming round again asks only for the new one. Kept while the radar or
// a screensaver is up, at most RADAR_CACHE_BYTES. Net task only.
std::vector<std::pair<std::string, Shot>> s_cache;

bool room() { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >= app::RADAR_PSRAM_FLOOR; }

void trim()  // oldest first
{
    size_t bytes = 0;
    for (const auto &c : s_cache) bytes += c.second->words * 2;
    while (!s_cache.empty() && (bytes > app::RADAR_CACHE_BYTES || !room())) {
        bytes -= s_cache.front().second->words * 2;
        s_cache.erase(s_cache.begin());
    }
}

// What one decode needs besides its output: ~50 KB of PSRAM.
struct Unpack {
    tinfl_decompressor inf;
    uint8_t dict[TINFL_LZ_DICT_SIZE];
    uint8_t rows[2 * app::RADAR_TILE_PX * 4];
    uint16_t line[MAP_W];
};

Shot render(const std::string &png, const uint8_t *mask)
{
    constexpr int SIZE = app::RADAR_TILE_PX, TOP = (SIZE - MAP_H) / 2, END = TOP + MAP_H;
    const auto *b = reinterpret_cast<const uint8_t *>(png.data());
    if (!radar_logic::png_rgba(b, png.size(), SIZE)) return nullptr;  // checked before anything is unzipped
    const std::unique_ptr<Unpack, void (*)(void *)> u(static_cast<Unpack *>(psram(sizeof(Unpack))), heap_caps_free);
    if (!u) return nullptr;

    auto out = std::make_shared<Picture>();
    size_t cap = 0;
    bool ok = true;
    radar_logic::PngRows rows(u->rows, SIZE);
    const auto row = [&](int y, const uint8_t *rgba) {
        if (!ok || y < TOP || y >= END) return;
        if (cap - out->words < 2 * MAP_W) {
            const size_t more = cap ? 2 * cap : 16 * 1024;
            auto *p = static_cast<uint16_t *>(heap_caps_realloc(out->rle, more * 2, MALLOC_CAP_SPIRAM));
            if (!p) return void(ok = false);
            out->rle = p, cap = more;
        }
        radar_logic::compose_row(rgba + (SIZE - MAP_W) / 2 * 4, mask + (y - TOP) * MAP_W, u->line, MAP_W);
        out->words += radar_logic::rle_row(u->line, MAP_W, out->rle + out->words);
    };

    tinfl_init(&u->inf);
    size_t at = 0;  // in the 32 KB window
    radar_logic::png_idat(b, png.size(), [&](const uint8_t *in, size_t left) {
        for (;;) {
            size_t used = left, got = TINFL_LZ_DICT_SIZE - at;
            const tinfl_status st = tinfl_decompress(&u->inf, in, &used, u->dict, u->dict + at, &got,
                                                     TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT);
            in += used, left -= used;
            ok = st >= TINFL_STATUS_DONE && rows.push(u->dict + at, got, row) && ok;
            at = (at + got) & (TINFL_LZ_DICT_SIZE - 1);
            if (!ok || rows.rows() >= END || st == TINFL_STATUS_DONE) return false;  // nothing below is shown
            if (st == TINFL_STATUS_NEEDS_MORE_INPUT && !left) return true;           // on to the next chunk
        }
    });
    if (!ok || rows.rows() < END) return nullptr;
    if (auto *p = static_cast<uint16_t *>(heap_caps_realloc(out->rle, out->words * 2, MALLOC_CAP_SPIRAM))) out->rle = p;
    return out;
}

// Newest first, one job each, so other network work gets its turn in between.
// All over one connection: a TLS handshake per frame would cost more than everything else here.
void fetch_frame(const Ref &s, int i)
{
    if (s->closed) return s->keep.close();
    char tail[80];
    snprintf(tail, sizeof tail, "/%d/%d/%.4f/%.4f/%s.png", app::RADAR_TILE_PX, app::RADAR_ZOOM, s->lat, s->lon, app::RADAR_STYLE);
    const std::string url = s->list[i].url + tail;
    const auto it = std::find_if(s_cache.begin(), s_cache.end(), [&](const auto &c) { return c.first == url; });
    Shot shot = it == s_cache.end() ? nullptr : it->second;
    if (!shot) {
        const net::Response r = net::get(url, app::RADAR_MAX_BYTES, {}, &s->keep);
        if (r.ok()) {
            shot = render(r.body, s->mask);
            if (shot) s_cache.emplace_back(url, shot);
            else ESP_LOGW(TAG, "frame %d: not decoded (%u bytes, PSRAM free %u)", i, unsigned(r.body.size()),
                          unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
        }
    }
    if (shot) {
        s->hold[i] = shot;
        s->px[i] = shot.get();
    }
    s->fetched++;
    trim();
    // short of memory: the frames there are (the newest ones) will do
    if (i > 0 && room()) net::post([s, i] { fetch_frame(s, i - 1); });
    else s->keep.close(), s->done = true;
}

void fetch_list(const Ref &s)
{
    if (s->closed) return;
    // The map first: it is on screen while the list and the frames come. The file starts with the unzipped length.
    const uint8_t *z = radar_map_start;
    const size_t raw = z[0] | z[1] << 8 | z[2] << 16 | size_t(z[3]) << 24;
    const uint8_t *map = inflate_psram(z + 4, size_t(radar_map_end - z) - 4, raw);
    s->mask = static_cast<uint8_t *>(psram(MAP_W * MAP_H));
    if (map && s->mask) {
        radar_logic::draw_map(map, raw, radar_logic::View(s->lat, s->lon, app::RADAR_ZOOM, app::RADAR_TILE_PX, MAP_W, MAP_H), s->mask);
        s->mapped = true;
    }
    heap_caps_free(const_cast<uint8_t *>(map));

    if (s->mapped) {
        const net::Response r = net::get(app::RADAR_MAPS_URL, 16 * 1024);
        if (r.ok()) s->list = radar_logic::parse_maps(r.body.c_str(), N);
    }
    if (s->list.empty()) {
        s->done = true;
        return;
    }
    // drop the frames that have aged out
    std::erase_if(s_cache, [&](const auto &p) {
        return std::none_of(s->list.begin(), s->list.end(), [&](const auto &f) { return p.first.starts_with(f.url + "/"); });
    });
    s->count = int(s->list.size());
    fetch_frame(s, int(s->list.size()) - 1);
}

Ref s_load;
lv_obj_t *s_scr, *s_img, *s_msg, *s_time, *s_bar, *s_play;
int s_at, s_hold;  // the frame on screen (-1: none), and ticks left on the newest
bool s_playing;

bool has(int i) { return i >= 0 && i < s_load->count && s_load->screen && s_load->px[i]; }

void present()  // s_load->screen has new pixels
{
    lv_image_dsc_t &d = s_load->dsc;
    d.header.magic = LV_IMAGE_HEADER_MAGIC;
    d.header.cf = LV_COLOR_FORMAT_RGB565;
    d.header.w = MAP_W;
    d.header.h = MAP_H;
    d.header.stride = MAP_W * 2;
    d.data_size = MAP_W * MAP_H * 2;
    d.data = reinterpret_cast<const uint8_t *>(s_load->screen);
    lv_image_set_src(s_img, &d);
    lv_obj_invalidate(s_img);  // the same source, new pixels
    lv_obj_set_hidden(s_img, false);
}

// The coastline alone, while the first frame is on its way (and if none comes).
void show_map()
{
    static const uint8_t NO_ECHO[MAP_W * 4] = {};
    for (int y = 0; y < MAP_H; y++) radar_logic::compose_row(NO_ECHO, s_load->mask + y * MAP_W, s_load->screen + y * MAP_W, MAP_W);
    present();
}

void show(int i)
{
    if (!has(i)) return;
    s_at = i;
    const Picture *p = s_load->px[i];
    radar_logic::rle_expand(p->rle, p->words, s_load->screen, MAP_W * MAP_H);
    present();
    lv_slider_set_value(s_bar, i, LV_ANIM_OFF);
    const time_t t = s_load->list[i].time, now = time(nullptr);
    tm when;
    localtime_r(&t, &when);
    const long age = (now - t) / 60;
    // under 15 minutes the newest is as new as the service has
    if (i == s_load->count - 1 && age < 15) lv_label_set_text_fmt(s_time, "%02d:%02d %s", when.tm_hour, when.tm_min, tr("NOW").c_str());
    else lv_label_set_text_fmt(s_time, "%02d:%02d -%ldm", when.tm_hour, when.tm_min, age);
}

void set_playing(bool on)
{
    s_playing = on;
    lv_label_set_text(lv_obj_get_child(s_play, 0), on ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
}

// The next frame that arrived, `step` away, around the ends.
void step(int by)
{
    const int n = s_load->count;
    for (int k = 1; k <= n; k++) {
        const int i = ((s_at + by * k) % n + n) % n;
        if (has(i)) return show(i);
    }
}

void load(float lat, float lon)
{
    if (s_load) s_load->closed = true;
    lv_obj_set_hidden(s_img, true);  // its pixels go with the old load
    s_load = std::make_shared<Session>();
    s_load->lat = lat;
    s_load->lon = lon;
    s_load->loaded_at = lv_tick_get();
    s_at = -1;
    s_load->screen = static_cast<uint16_t *>(psram(MAP_W * MAP_H * 2));
    net::post([s = s_load] { fetch_list(s); });
}

void message(const std::string &text)  // setting a label redraws it, changed or not
{
    if (text != lv_label_get_text(s_msg)) lv_label_set_text(s_msg, text.c_str());
}

void tick(lv_timer_t *)
{
    if (!s_load) return;
    const int n = s_load->count;
    if (s_at < 0 && lv_obj_has_flag(s_img, LV_OBJ_FLAG_HIDDEN) && s_load->mapped && s_load->screen) show_map();
    if (n && lv_slider_get_max_value(s_bar) != n - 1) lv_slider_set_range(s_bar, 0, n - 1);
    if (!s_load->done) {  // loading: the newest stays on screen
        if (s_at < 0 && has(n - 1)) show(n - 1);
        message(trf("LOADING %d/%d", s_load->fetched.load(), N));
        return;
    }
    if (s_at < 0) step(-1);
    message(s_at < 0 ? tr("NO RADAR DATA") : "");
    if (lv_screen_active() != s_scr) return;  // under a screensaver
    if (lv_tick_elaps(s_load->loaded_at) >= app::RADAR_RELOAD_MS) return load(s_load->lat, s_load->lon);
    if (!s_playing || s_at < 0) return;
    if (s_at == n - 1 && ++s_hold < 4) return;  // a pause on the newest
    s_hold = 0;
    step(1);
}

bool located()
{
    const settings::Settings &c = conf();
    const int city = weather_city();
    return city < int(c.cities.size()) && (c.cities[city].lat != 0 || c.cities[city].lon != 0);
}

}  // namespace

bool radar_available() { return located() && wifi::status().state == wifi::State::Connected; }

void radar_forget()
{
    net::post([] {
        s_cache.clear();
        s_cache.shrink_to_fit();
    });
}

void radar_open()
{
    const settings::Settings &c = conf();
    const int city = weather_city();
    const bool here = located();

    s_scr = screen();
    titlebar(s_scr, (tr("WINESP32 RADAR") + (here ? " // " + upper(c.cities[city].name) : "")).c_str(), Page::Radar);

    lv_obj_t *map = panel(s_scr, 5, 29, MAP_W + 2, MAP_H + 2, Bevel::Sunken);
    s_img = lv_image_create(map);
    lv_obj_set_pos(s_img, 1, 1);
    lv_obj_set_hidden(s_img, true);
    s_msg = label(map, "", LABEL, FONT_UI);
    lv_obj_align(s_msg, LV_ALIGN_BOTTOM_LEFT, 6, -2);

    lv_obj_t *mark = panel(map, MAP_W / 2 - 2, MAP_H / 2 - 2, 6, 6, Bevel::Sunken, 0);  // the city
    lv_obj_set_style_bg_color(mark, rgb(AMBER), 0);
    lv_obj_set_style_outline_width(mark, 1, 0);
    lv_obj_set_style_outline_color(mark, rgb(EDGE), 0);

    lv_obj_t *legend = panel(map, 5, 5, 160, 18, Bevel::Sunken);
    lv_obj_set_pos(label(legend, "LIGHT", LABEL, FONT_SMALL), 5, 3);
    static constexpr uint32_t RAMP[] = {0x88DDEE, 0x0099CC, 0x005588, 0xFFEE00, 0xFFAA00, 0xFF4400, 0xC10000};  // Universal Blue
    for (int i = 0; i < int(std::size(RAMP)); i++) {
        lv_obj_t *sw = panel(legend, 52 + i * 8, 5, 8, 8, Bevel::Sunken, 0);
        lv_obj_set_style_bg_color(sw, rgb(RAMP[i]), 0);
    }
    lv_obj_align(label(legend, "HEAVY", LABEL, FONT_SMALL), LV_ALIGN_TOP_RIGHT, -5, 3);

    lv_obj_t *credit = label(map, "", LABEL, FONT_SMALL);
    lv_label_set_text(credit, "Weather data by RainViewer");  // their terms ask for it, untranslated
    lv_obj_align(credit, LV_ALIGN_BOTTOM_RIGHT, -5, -2);

    s_play = button(s_scr, LV_SYMBOL_PAUSE, 40, 30);
    lv_obj_set_pos(s_play, 5, 285);
    lv_obj_add_event_cb(s_play, [](lv_event_t *) { set_playing(!s_playing); }, LV_EVENT_CLICKED, nullptr);
    s_bar = slider(s_scr, 290, 0, N - 1, Track::Seek);
    lv_obj_set_pos(s_bar, 62, 295);
    lv_obj_add_event_cb(s_bar, [](lv_event_t *) {
        if (!s_load) return;
        set_playing(false);
        show(lv_slider_get_value(s_bar));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    s_time = label(panel(s_scr, 368, 287, 107, 26, Bevel::Sunken), "", GREEN, FONT_MONO);
    lv_obj_center(s_time);

    s_playing = true;
    s_hold = 0;
    if (here) load(c.cities[city].lat, c.cities[city].lon);
    else lv_label_set_text(s_msg, tr("NO RADAR DATA").c_str());

    lv_timer_t *timer = lv_timer_create(tick, app::RADAR_FRAME_MS, nullptr);
    lv_obj_add_event_cb(s_scr, [](lv_event_t *e) {
        lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e)));
        if (s_load) s_load->closed = true;
        s_load.reset();
        if (!screensaver_on()) radar_forget();
    }, LV_EVENT_DELETE, timer);
    submenu_opened(s_scr, lv_group_create());
}

void radar_encoder(int steps, bool click, bool long_press)
{
    if (long_press) return back();
    if (steps && s_load && s_load->count) {
        set_playing(false);
        step(steps > 0 ? 1 : -1);
    }
    if (click) set_playing(!s_playing);
}

}  // namespace ui
