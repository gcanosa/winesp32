// Winamp 2.x widgets: bevels, buttons, pills, sliders, lists, 7-segment readouts, pixel sprites, spectrum and the
// title bar with its Wi-Fi / power mini icons. Ported from web/mockup.html + web/winamp.css.
#include <algorithm>
#include <span>
#include <vector>

#include "audio.h"
#include "bsp.h"
#include "ui_internal.h"
#include "wifi.h"

extern "C" {
LV_FONT_DECLARE(font_latin_10)  // fonts/font_latin_*.c, made by tools/gen_fonts.sh
LV_FONT_DECLARE(font_latin_12)
LV_FONT_DECLARE(font_latin_16)
LV_FONT_DECLARE(font_unscii_latin_8)
LV_FONT_DECLARE(font_unscii_latin_16)
}

namespace ui {
namespace {

lv_style_t s_btn, s_btn_on, s_focus, s_edit, s_disabled;
bool s_styles_ready;

void init_styles()
{
    if (s_styles_ready) return;
    s_styles_ready = true;
    lv_style_init(&s_btn);
    lv_style_set_bg_opa(&s_btn, LV_OPA_COVER);
    lv_style_set_bg_color(&s_btn, rgb(BTN_TOP));
    lv_style_set_bg_grad_color(&s_btn, rgb(CHASSIS));
    lv_style_set_bg_grad_dir(&s_btn, LV_GRAD_DIR_VER);
    lv_style_set_text_color(&s_btn, rgb(LABEL));
    lv_style_init(&s_btn_on);
    lv_style_set_bg_color(&s_btn_on, rgb(CHASSIS_DK));
    lv_style_set_bg_grad_dir(&s_btn_on, LV_GRAD_DIR_NONE);
    lv_style_set_text_color(&s_btn_on, rgb(GREEN));
    lv_style_init(&s_focus);  // encoder focus: dotted green outline in the mockup
    lv_style_set_outline_width(&s_focus, 1);
    lv_style_set_outline_color(&s_focus, rgb(GREEN));
    lv_style_set_outline_pad(&s_focus, -2);
    lv_style_init(&s_edit);   // encoder editing a value: amber
    lv_style_set_outline_width(&s_edit, 1);
    lv_style_set_outline_color(&s_edit, rgb(AMBER));
    lv_style_set_outline_pad(&s_edit, -2);
    lv_style_init(&s_disabled);
    lv_style_set_opa(&s_disabled, LV_OPA_40);
}

void add_state_styles(lv_obj_t *obj, lv_part_t part = LV_PART_MAIN)
{
    lv_obj_add_style(obj, &s_focus, lv_style_selector_t(part) | LV_STATE_FOCUS_KEY);
    lv_obj_add_style(obj, &s_edit, lv_style_selector_t(part) | LV_STATE_EDITED);
    lv_obj_add_style(obj, &s_disabled, LV_STATE_DISABLED);
}

// A bare object for custom drawing: no theme styles, not clickable, not scrollable.
lv_obj_t *canvas_obj(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

lv_area_t coords(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &a);
    return a;
}

uint32_t lerp(uint32_t a, uint32_t b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const float ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        out |= uint32_t(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

// ---------------------------------------------------------------------------------------- mini icons
struct IconCache {
    int wifi = -1;     // -2 connecting, -1 off / setup AP, 1..4 bars
    bool battery = false, charging = false;
    int percent = -1;
};
IconCache s_icons;
std::vector<lv_obj_t *> s_icon_objs;
lv_timer_t *s_icon_timer;

void refresh_icons(lv_timer_t *)
{
    const wifi::Status w = wifi::status();
    s_icons.wifi = w.state == wifi::State::Connected ? (w.rssi > -60 ? 4 : w.rssi > -70 ? 3 : w.rssi > -80 ? 2 : 1)
                   : w.state == wifi::State::Connecting ? -2 : -1;
    const bsp::PowerStatus p = bsp::power_status();
    s_icons.battery = p.source == bsp::PowerSource::Battery;
    s_icons.charging = p.is_charging;
    s_icons.percent = p.battery_percent;
    for (lv_obj_t *o : s_icon_objs) lv_obj_invalidate(o);
}

void track_icon(lv_obj_t *o)
{
    s_icon_objs.push_back(o);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        auto *obj = lv_event_get_current_target_obj(e);
        s_icon_objs.erase(std::remove(s_icon_objs.begin(), s_icon_objs.end(), obj), s_icon_objs.end());
    }, LV_EVENT_DELETE, nullptr);
    if (!s_icon_timer) {
        s_icon_timer = lv_timer_create(refresh_icons, 300, nullptr);
        refresh_icons(nullptr);
    }
}

void draw_wifi(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x0 = a.x1 + 4, y0 = a.y1 + 2;
    const int st = s_icons.wifi;
    const uint32_t body = st == -1 ? BEV_HI : LABEL;
    fill(L, x0, y0, 1, 2, body);  // antenna
    fill(L, x0 + 4, y0, 1, 2, body);
    fill(L, x0 + 1, y0 + 2, 3, 1, body);
    fill(L, x0 + 2, y0 + 3, 1, 9, body);
    const int heights[4] = {3, 5, 8, 11};
    const int phase = int(lv_tick_get() / 300 % 5);  // connecting: bars light up in turn
    for (int i = 0; i < 4; i++) {
        const bool lit = st == -2 ? i < phase : i < st;
        fill(L, x0 + 6 + i * 3, y0 + 12 - heights[i], 2, heights[i], lit ? GREEN : UNLIT);
    }
    if (st == -1)
        for (int k = 0; k < 9; k++) {  // red cross over the bars
            fill(L, x0 + 7 + k, y0 + 3 + k, 1, 1, RED);
            fill(L, x0 + 15 - k, y0 + 3 + k, 1, 1, RED);
        }
}

void draw_power(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int x0 = a.x1 + 3, y0 = a.y1 + 2;
    if (!s_icons.battery) {  // plug: external 5 V, no cell
        fill(L, x0 + 1, y0, 1, 3, LABEL);
        fill(L, x0 + 5, y0, 1, 3, LABEL);
        fill(L, x0, y0 + 3, 7, 4, LABEL);
        fill(L, x0 + 3, y0 + 7, 1, 5, LABEL);
        return;
    }
    const int pct = std::max(0, s_icons.percent);
    const uint32_t col = pct < 20 ? RED : pct < 40 ? AMBER : GREEN;
    const int y = y0 + 1;
    fill(L, x0, y, 18, 1, LABEL);
    fill(L, x0, y + 9, 18, 1, LABEL);
    fill(L, x0, y, 1, 10, LABEL);
    fill(L, x0 + 17, y, 1, 10, LABEL);
    fill(L, x0 + 18, y + 3, 2, 4, LABEL);
    for (int i = 0; i < 4; i++) fill(L, x0 + 2 + i * 4, y + 2, 3, 6, pct > i * 25 ? col : UNLIT);
}

lv_obj_t *mini(lv_obj_t *parent, int glyph_w, lv_event_cb_t draw)
{
    lv_obj_t *box = canvas_obj(parent, LV_SIZE_CONTENT, 16);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, rgb(LCD), 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_right(box, 3, 0);
    bevel(box, Bevel::Sunken);
    lv_obj_t *g = canvas_obj(box, glyph_w, 16);
    lv_obj_add_event_cb(g, draw, LV_EVENT_DRAW_MAIN, nullptr);
    track_icon(g);
    return box;
}

// -------------------------------------------------------------------------------------------- spectrum
float s_lvl[16], s_peak[16], s_pv[16];
lv_obj_t *s_spectrum;

void spectrum_tick(lv_timer_t *)
{
    if (!s_spectrum) return;
    const audio::Status st = audio::status();
    if (st.state == audio::State::Paused) return;  // freeze, like Winamp
    const audio::Levels lv = audio::levels();
    const bool live = st.state == audio::State::Playing;
    bool moving = false;
    for (int i = 0; i < 16; i++) {
        const float tgt = live ? lv.bands[i] / 255.0f : 0;
        s_lvl[i] = std::max(tgt, s_lvl[i] * 0.86f);
        if (s_lvl[i] < 0.01f) s_lvl[i] = 0;
        if (s_lvl[i] >= s_peak[i]) {
            s_peak[i] = s_lvl[i];
            s_pv[i] = 0;
        } else {
            s_pv[i] += 0.0025f;
            s_peak[i] = std::max(0.0f, s_peak[i] - s_pv[i]);
        }
        moving |= s_lvl[i] > 0 || s_peak[i] > 0;
    }
    static bool was_moving = true;
    if (moving || was_moving) lv_obj_invalidate(s_spectrum);
    was_moving = moving;
}

uint32_t spectrum_color(float frac)  // 0 = bottom, 1 = top
{
    return frac < 0.5f ? lerp(SPEC_LO, SPEC_MID, frac * 2) : lerp(SPEC_MID, SPEC_HI, (frac - 0.5f) * 2);
}

void grad_rect(lv_layer_t *L, int x, int y, int w, int h, uint32_t top, uint32_t bottom)
{
    if (h <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = rgb(top);
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = {rgb(top), LV_OPA_COVER, 0};
    d.bg_grad.stops[1] = {rgb(bottom), LV_OPA_COVER, 255};
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(L, &d, &a);
}

void draw_spectrum(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
    fill(L, a.x1, a.y1, W, H, LCD);
    for (int y = H - 3; y > 0; y -= 6) fill(L, a.x1, a.y1 + y, W, 1, 0x14141F);
    const int bar = (W + 2) / 16;  // 12 px pitch at 190 px: 10 px bar + 2 px gap
    for (int i = 0; i < 16; i++) {
        const int x = a.x1 + i * bar, h = int(s_lvl[i] * (H - 2));
        const int bottom = a.y1 + H;
        // The gradient is fixed to the full height (green bottom, yellow middle, red top), so a bar's colors
        // depend on how tall it is. Two segments because LVGL gradients have two stops here.
        const int mid_h = std::min(h, H / 2);
        grad_rect(L, x, bottom - mid_h, bar - 2, mid_h, spectrum_color(float(mid_h) / H), SPEC_LO);
        if (h > mid_h) grad_rect(L, x, bottom - h, bar - 2, h - mid_h, spectrum_color(float(h) / H), SPEC_MID);
        if (s_peak[i] > 0) fill(L, x, a.y1 + H - 2 - int(s_peak[i] * (H - 2)), bar - 2, 2, LABEL);
    }
}

}  // namespace

// ------------------------------------------------------------------------------------------- primitives

void fill(lv_layer_t *layer, int x, int y, int w, int h, uint32_t color)
{
    if (w <= 0 || h <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = rgb(color);
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(layer, &d, &a);
}

void bevel(lv_obj_t *obj, Bevel b, int width)
{
    const uintptr_t v = uintptr_t(width) << 1 | (b == Bevel::Raised);
    lv_obj_add_event_cb(obj, [](lv_event_t *e) {
        const uintptr_t v = uintptr_t(lv_event_get_user_data(e));
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        bool raised = v & 1;
        if (raised && (lv_obj_has_state(o, LV_STATE_PRESSED) || lv_obj_has_state(o, LV_STATE_CHECKED))) raised = false;
        const int w = int(v >> 1);
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        const uint32_t tl = raised ? BEV_HI : BEV_LO, br = raised ? BEV_LO : BEV_HI;
        const int W = lv_area_get_width(&a), H = lv_area_get_height(&a);
        fill(L, a.x1, a.y1, W, w, tl);
        fill(L, a.x1, a.y1, w, H, tl);
        fill(L, a.x1, a.y2 - w + 1, W, w, br);
        fill(L, a.x2 - w + 1, a.y1, w, H, br);
    }, LV_EVENT_DRAW_POST, reinterpret_cast<void *>(v));
}

lv_font_t font_ui, font_small, font_mono, font_big;

void init_fonts()
{
    const auto with = [](lv_font_t &dst, const lv_font_t &base, const lv_font_t &latin) {
        dst = base;
        dst.fallback = &latin;
    };
    with(font_ui, lv_font_montserrat_12, font_latin_12);
    with(font_small, lv_font_montserrat_10, font_latin_10);
    with(font_mono, lv_font_unscii_8, font_unscii_latin_8);  // pixel accents on the same grid (then font_latin_10)
    with(font_big, lv_font_unscii_16, font_unscii_latin_16);
}

lv_obj_t *screen()
{
    init_styles();
    lv_obj_t *s = lv_obj_create(nullptr);
    lv_obj_remove_style_all(s);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s, rgb(CHASSIS), 0);
    lv_obj_set_style_bg_grad_color(s, rgb(CHASSIS_DK), 0);
    lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_text_font(s, FONT_UI, 0);
    lv_obj_set_style_text_color(s, rgb(LABEL), 0);
    lv_obj_set_scrollable(s, false);
    return s;
}

lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, Bevel b, int bevel_width)
{
    lv_obj_t *p = canvas_obj(parent, w, h);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(p, rgb(b == Bevel::Raised ? CHASSIS : LCD), 0);
    bevel(p, b, bevel_width);
    return p;
}

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *b = canvas_obj(parent, w, h);
    lv_obj_set_pos(b, x, y);
    return b;
}

lv_obj_t *hbox(lv_obj_t *parent, int gap)
{
    lv_obj_t *b = canvas_obj(parent, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, gap, 0);
    return b;
}

lv_obj_t *label(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *font)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const char *text, int w, int h, const lv_font_t *font)
{
    init_styles();
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, w, h);
    lv_obj_add_style(b, &s_btn, 0);
    lv_obj_add_style(b, &s_btn_on, LV_STATE_PRESSED);
    lv_obj_add_style(b, &s_btn_on, LV_STATE_CHECKED);
    add_state_styles(b);
    bevel(b, Bevel::Raised);
    lv_obj_set_ext_click_area(b, 3);
    if (text) {
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, text);
        lv_obj_set_style_text_font(l, font, 0);
        lv_obj_center(l);
    }
    return b;
}

lv_obj_t *pill(lv_obj_t *parent, const char *key)
{
    lv_obj_t *p = canvas_obj(parent, LV_SIZE_CONTENT, 16);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(p, rgb(LCD), 0);
    lv_obj_set_style_pad_hor(p, 5, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p, 4, 0);
    bevel(p, Bevel::Sunken);
    if (key) label(p, key, LABEL, FONT_SMALL);
    return label(p, "", GREEN, FONT_MONO);
}

lv_obj_t *slider(lv_obj_t *parent, int w, int min, int max)
{
    init_styles();
    lv_obj_t *s = lv_slider_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_set_size(s, w, 10);
    lv_slider_set_range(s, min, max);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s, rgb(LCD), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, rgb(SPEC_LO), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(s, rgb(SPEC_MID), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_bg_color(s, rgb(CHASSIS), LV_PART_KNOB);
    lv_obj_set_style_border_width(s, 1, LV_PART_KNOB);
    lv_obj_set_style_border_color(s, rgb(BEV_HI), LV_PART_KNOB);
    lv_obj_set_style_pad_hor(s, 1, LV_PART_KNOB);  // knob 12 x 16 on a 10 px track
    lv_obj_set_style_pad_ver(s, 3, LV_PART_KNOB);
    add_state_styles(s);
    bevel(s, Bevel::Sunken);
    lv_obj_set_ext_click_area(s, 8);
    return s;
}

// --------------------------------------------------------------------------------------- custom drawing

namespace {
struct Seg7Data {
    std::string text;
    int height;
};
}  // namespace

lv_obj_t *seg7(lv_obj_t *parent, int height, const char *initial)
{
    lv_obj_t *o = canvas_obj(parent, 1, height);
    auto *d = new Seg7Data{"", height};
    lv_obj_set_user_data(o, d);
    lv_obj_add_event_cb(o, [](lv_event_t *e) { delete static_cast<Seg7Data *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e))); },
                        LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        const auto *d = static_cast<Seg7Data *>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
        const lv_area_t a = coords(e);
        lv_layer_t *L = lv_event_get_layer(e);
        art::seg7(d->text, d->height, [&](int x, int y, int w, int h, bool lit) { fill(L, a.x1 + x, a.y1 + y, w, h, lit ? GREEN : GHOST); });
    }, LV_EVENT_DRAW_MAIN, nullptr);
    seg7_set(o, initial);
    return o;
}

void seg7_set(lv_obj_t *obj, const char *text)
{
    auto *d = static_cast<Seg7Data *>(lv_obj_get_user_data(obj));
    if (d->text == text) return;
    d->text = text;
    lv_obj_set_width(obj, std::max(1, art::seg7(d->text, d->height, [](int, int, int, int, bool) {})));
    lv_obj_invalidate(obj);
}

lv_obj_t *sprite(lv_obj_t *parent, int size, art::Icon icon)
{
    lv_obj_t *o = canvas_obj(parent, size, size);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        lv_obj_t *o = lv_event_get_current_target_obj(e);
        static uint32_t px[16][16];
        art::sprite(art::Icon(uintptr_t(lv_obj_get_user_data(o))), px);
        const lv_area_t a = coords(e);
        const int s = lv_area_get_width(&a) / 16;
        lv_layer_t *L = lv_event_get_layer(e);
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16;) {  // one rect per horizontal run of equal color
                const uint32_t c = px[y][x];
                int end = x + 1;
                while (end < 16 && px[y][end] == c) end++;
                if (c) fill(L, a.x1 + x * s, a.y1 + y * s, (end - x) * s, s, c);
                x = end;
            }
    }, LV_EVENT_DRAW_MAIN, nullptr);
    sprite_set(o, icon);
    return o;
}

void sprite_set(lv_obj_t *obj, art::Icon icon)
{
    lv_obj_set_user_data(obj, reinterpret_cast<void *>(uintptr_t(icon)));
    lv_obj_invalidate(obj);
}

lv_obj_t *spectrum(lv_obj_t *parent, int x, int y, int w, int h)
{
    s_spectrum = canvas_obj(parent, w, h);
    lv_obj_set_pos(s_spectrum, x, y);
    lv_obj_add_event_cb(s_spectrum, draw_spectrum, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(s_spectrum, [](lv_event_t *) { s_spectrum = nullptr; }, LV_EVENT_DELETE, nullptr);
    static lv_timer_t *timer = lv_timer_create(spectrum_tick, 33, nullptr);
    (void)timer;
    return s_spectrum;
}

void style_keyboard(lv_obj_t *kb)
{
    constexpr lv_style_selector_t ITEMS = LV_PART_ITEMS;
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS), 0);
    lv_obj_set_style_radius(kb, 0, 0);
    lv_obj_set_style_border_width(kb, 0, 0);
    lv_obj_set_style_pad_all(kb, 3, 0);
    lv_obj_set_style_pad_gap(kb, 3, 0);
    lv_obj_set_style_radius(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, rgb(BTN_TOP), LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, rgb(BEV_HI), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, rgb(LABEL), LV_PART_ITEMS);
    lv_obj_set_style_text_font(kb, FONT_UI, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS_DK), ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(kb, rgb(CHASSIS_DK), ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, rgb(GREEN), ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, rgb(GREEN), ITEMS | LV_STATE_PRESSED);
}

void style_textarea(lv_obj_t *ta)
{
    lv_obj_set_style_bg_color(ta, rgb(LCD), 0);
    lv_obj_set_style_radius(ta, 0, 0);
    lv_obj_set_style_border_width(ta, 1, 0);
    lv_obj_set_style_border_color(ta, rgb(BEV_LO), 0);
    lv_obj_set_style_text_color(ta, rgb(GREEN), 0);
    lv_obj_set_style_text_font(ta, FONT_UI, 0);
    lv_obj_set_style_pad_all(ta, 4, 0);
    lv_obj_set_style_border_color(ta, rgb(GREEN), LV_PART_CURSOR);
}

void defer(void (*fn)())
{
    lv_async_call([](void *p) { reinterpret_cast<void (*)()>(p)(); }, reinterpret_cast<void *>(fn));
}

void text_entry(lv_obj_t *parent, const char *prompt, const char *initial, void (*done)(const std::string *text))
{
    static void (*s_done)(const std::string *);
    static std::string s_text;
    s_done = done;
    lv_obj_update_layout(parent);
    lv_obj_set_pos(label(parent, prompt, GREEN), 2, 2);
    lv_obj_t *ta = lv_textarea_create(parent);
    style_textarea(ta);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_text(ta, initial);
    lv_obj_set_width(ta, lv_obj_get_width(parent) - 4);
    lv_obj_set_pos(ta, 0, 20);
    lv_obj_t *kb = lv_keyboard_create(parent);
    style_keyboard(kb);
    lv_obj_set_size(kb, lv_obj_get_width(parent), std::max(120, int(lv_obj_get_height(parent)) - 52));
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);
    if (lv_group_get_default()) lv_group_focus_obj(kb);
    // The keyboard forwards OK / close to the textarea as READY / CANCEL.
    lv_obj_add_event_cb(ta, [](lv_event_t *e) {
        s_text = lv_textarea_get_text(lv_event_get_target_obj(e));
        defer([] { s_done(&s_text); });
    }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ta, [](lv_event_t *) { defer([] { s_done(nullptr); }); }, LV_EVENT_CANCEL, nullptr);
}

lv_obj_t *list(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *l = panel(parent, x, y, w, h, Bevel::Sunken);
    lv_obj_set_scrollable(l, true);
    lv_obj_set_scroll_dir(l, LV_DIR_VER);
    lv_obj_set_flex_flow(l, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(l, 1, 0);
    lv_obj_set_style_text_color(l, rgb(GREEN), 0);
    return l;
}

lv_obj_t *list_row(lv_obj_t *list, int number, const char *name, const char *meta, bool current, int height)
{
    init_styles();
    lv_obj_t *r = lv_button_create(list);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), height);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(r, 6, 0);
    lv_obj_set_style_pad_column(r, 6, 0);
    lv_obj_set_style_text_color(r, rgb(current ? WHITE : GREEN), 0);
    for (lv_state_t st : {LV_STATE_PRESSED, LV_STATE_CHECKED, LV_STATE_FOCUS_KEY}) {  // selected row: navy + white
        lv_obj_set_style_bg_opa(r, LV_OPA_COVER, st);
        lv_obj_set_style_bg_color(r, rgb(SEL_BG), st);
        lv_obj_set_style_text_color(r, rgb(WHITE), st);
    }
    if (number > 0) {
        lv_obj_t *n = lv_label_create(r);
        lv_label_set_text_fmt(n, "%d.", number);
        lv_obj_set_width(n, 22);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_RIGHT, 0);
    }
    lv_obj_t *t = lv_label_create(r);
    lv_label_set_text(t, name);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_flex_grow(t, 1);
    if (meta && *meta) label(r, meta, LABEL, FONT_MONO);
    return r;
}

lv_obj_t *titlebar(lv_obj_t *parent, const char *title, Page active)
{
    init_styles();
    lv_obj_t *bar = canvas_obj(parent, 480, 24);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, rgb(TITLE_A), 0);
    lv_obj_set_style_bg_grad_color(bar, rgb(TITLE_B), 0);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, rgb(BEV_LO), 0);
    lv_obj_set_style_pad_hor(bar, 3, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    mini(bar, 22, draw_wifi);
    mini(bar, s_icons.battery ? 22 : 9, draw_power);
    lv_obj_t *t = label(bar, title, WHITE, FONT_UI);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_letter_space(t, 1, 0);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);

    struct Nav {
        const char *text;
        Page page;
    };
    static const Nav menu[] = {{"PL", Page::PL}, {"POD", Page::POD}, {"WTH", Page::Weather}, {"NEWS", Page::News}, {"CFG", Page::CFG}};
    static const Nav player[] = {{"PLAYER", Page::Player}};
    if (active == Page::WiFi) return bar;  // the Wi-Fi setup manages its own exits
    const bool card = active == Page::Weather || active == Page::News;  // swipe cards get one PLAYER button
    for (const Nav &n : card ? std::span<const Nav>(player) : std::span<const Nav>(menu)) {
        lv_obj_t *b = button(bar, n.text, card ? 54 : n.page == Page::News ? 36 : 32, 18, FONT_SMALL);
        if (n.page == active || (active == Page::Story && n.page == Page::News)) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, [](lv_event_t *e) { nav(Page(uintptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(uintptr_t(n.page)));
    }
    return bar;
}

}  // namespace ui
