// Rain radar of the Weather card's current city (RainViewer, the past 2 hours). A frame is one RainViewer image centred on
// the city, composed over our own coastline map into RGB565 (PSRAM) on the net task; the screen loops over them.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <memory>

#include "app_config.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include "net.h"
#include "radar_logic.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi.h"

// LVGL's patched LodePNG (see savers.cpp): *out is an lv_draw_buf_t of RGBA bytes.
extern "C" unsigned lodepng_decode32(unsigned char **out, unsigned *w, unsigned *h, const unsigned char *in, size_t insize);
extern const uint8_t radar_map_start[] asm("_binary_radar_map_bin_z_start");
extern const uint8_t radar_map_end[] asm("_binary_radar_map_bin_z_end");

namespace ui {
namespace {

constexpr int MAP_W = 468, MAP_H = 250;
constexpr int N = app::RADAR_FRAMES;

void *psram(size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM); }

// One load, shared with its net jobs: it outlives the screen until the job in flight is done.
struct Session {
    float lat = 0, lon = 0;
    net::Keep keep;  // the tiles' connection; net task only
    std::vector<radar_logic::Frame> list;  // complete before count is set
    std::atomic<int> count{0}, fetched{0};
    std::atomic<bool> closed{false}, done{false};
    uint8_t *mask = nullptr;
    std::atomic<uint16_t *> px[N]{};
    lv_image_dsc_t dsc[N]{};  // LVGL task only
    uint32_t loaded_at = 0;
    ~Session()
    {
        heap_caps_free(mask);
        for (auto &p : px) heap_caps_free(p);
    }
};
using Ref = std::shared_ptr<Session>;

// The downloaded pictures (URL, PNG; PSRAM), so a screensaver coming round again asks only for the new frame. Kept while
// the radar or a screensaver is up: at most 13 per city. Net task only.
std::vector<std::pair<std::string, std::string>> s_pngs;

uint16_t *render(const std::string &png, const uint8_t *mask)
{
    const auto *b = reinterpret_cast<const uint8_t *>(png.data());
    const auto be32 = [&](int at) { return uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3]; };
    // the size is checked in the header, before anything is inflated
    if (png.size() < 24 || memcmp(b, "\x89PNG\r\n\x1a\n", 8) || be32(16) != app::RADAR_TILE_PX || be32(20) != app::RADAR_TILE_PX) return nullptr;
    lv_draw_buf_t *rgba = nullptr;
    unsigned w = 0, h = 0;
    uint16_t *out = nullptr;
    if (!lodepng_decode32(reinterpret_cast<unsigned char **>(&rgba), &w, &h, b, png.size()) && rgba &&
        (out = static_cast<uint16_t *>(psram(MAP_W * MAP_H * 2))))
        radar_logic::compose(rgba->data, app::RADAR_TILE_PX, mask, out, MAP_W, MAP_H);
    if (rgba) lv_draw_buf_destroy(rgba);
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
    auto it = std::find_if(s_pngs.begin(), s_pngs.end(), [&](const auto &p) { return p.first == url; });
    if (it == s_pngs.end()) {
        net::Response r = net::get(url, app::RADAR_MAX_BYTES, {}, &s->keep);
        if (r.ok()) it = s_pngs.insert(s_pngs.end(), {url, std::move(r.body)});
    }
    if (it != s_pngs.end()) s->px[i] = render(it->second, s->mask);
    s->fetched++;
    if (i > 0) net::post([s, i] { fetch_frame(s, i - 1); });
    else s->keep.close(), s->done = true;
}

void fetch_list(const Ref &s)
{
    if (s->closed) return;
    const net::Response r = net::get(app::RADAR_MAPS_URL, 16 * 1024);
    if (r.ok()) s->list = radar_logic::parse_maps(r.body.c_str(), N);
    // drop the pictures that have aged out
    if (!s->list.empty()) std::erase_if(s_pngs, [&](const auto &p) {
        return std::none_of(s->list.begin(), s->list.end(), [&](const auto &f) { return p.first.starts_with(f.url + "/"); });
    });
    // the file starts with the unzipped length
    const uint8_t *z = radar_map_start;
    const size_t raw = z[0] | z[1] << 8 | z[2] << 16 | size_t(z[3]) << 24;
    const uint8_t *map = s->list.empty() ? nullptr : inflate_psram(z + 4, size_t(radar_map_end - z) - 4, raw);
    s->mask = static_cast<uint8_t *>(psram(MAP_W * MAP_H));
    const bool ok = map && s->mask;
    if (ok)
        radar_logic::draw_map(map, raw, radar_logic::View(s->lat, s->lon, app::RADAR_ZOOM, app::RADAR_TILE_PX, MAP_W, MAP_H), s->mask);
    heap_caps_free(const_cast<uint8_t *>(map));
    if (!ok) {
        s->done = true;
        return;
    }
    s->count = int(s->list.size());
    fetch_frame(s, int(s->list.size()) - 1);
}

Ref s_load;
lv_obj_t *s_scr, *s_img, *s_msg, *s_time, *s_bar, *s_play;
int s_at, s_hold;  // the frame on screen (-1: none), and ticks left on the newest
bool s_playing;

bool has(int i) { return i >= 0 && i < s_load->count && s_load->px[i]; }

void show(int i)
{
    if (!has(i)) return;
    s_at = i;
    lv_image_dsc_t &d = s_load->dsc[i];
    d.header.magic = LV_IMAGE_HEADER_MAGIC;
    d.header.cf = LV_COLOR_FORMAT_RGB565;
    d.header.w = MAP_W;
    d.header.h = MAP_H;
    d.header.stride = MAP_W * 2;
    d.data_size = MAP_W * MAP_H * 2;
    d.data = reinterpret_cast<const uint8_t *>(s_load->px[i].load());
    lv_image_set_src(s_img, &d);
    lv_obj_set_hidden(s_img, false);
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
    net::post([s = s_load] { fetch_list(s); });
}

void tick(lv_timer_t *)
{
    if (!s_load) return;
    const int n = s_load->count;
    if (n && lv_slider_get_max_value(s_bar) != n - 1) lv_slider_set_range(s_bar, 0, n - 1);
    if (!s_load->done) {  // loading: the newest stays on screen
        if (s_at < 0 && has(n - 1)) show(n - 1);
        lv_label_set_text(s_msg, trf("LOADING %d/%d", s_load->fetched.load(), N).c_str());
        return;
    }
    if (s_at < 0) step(-1);
    lv_label_set_text(s_msg, s_at < 0 ? tr("NO RADAR DATA").c_str() : "");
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
        s_pngs.clear();
        s_pngs.shrink_to_fit();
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
