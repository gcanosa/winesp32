// Equalizer submenu (Page::EQ), laid out like a classic 90s player: ON toggle with an LED, the response curve, PRESETS,
// then the preamp and ten band sliders (+/-12 dB). Every change goes to audio::set_eq() at once, so it is heard
// while dragging; settings save it (debounced). Coordinates match web/mockup.html.
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <iterator>
#include <string>

#include "app_config.h"
#include "audio.h"
#include "settings.h"
#include "ui_internal.h"

namespace ui {
namespace {

constexpr int PREAMP = app::EQ_BANDS;  // slider index of the preamp
constexpr int SLIDER_H = 176;
// Knob center for a dB value, from the top of a slider.
constexpr int level_y(int db)
{
    return VSLIDER_KNOB_H / 2 + (app::EQ_MAX_DB - db) * (SLIDER_H - VSLIDER_KNOB_H) / (2 * app::EQ_MAX_DB);
}
const char *const FREQ_LABELS[app::EQ_BANDS] = {"60", "170", "310", "600", "1K", "3K", "6K", "12K", "14K", "16K"};

lv_obj_t *s_scr, *s_on, *s_curve, *s_read_key, *s_read, *s_presets, *s_preset_btn, *s_entry;
lv_obj_t *s_sliders[app::EQ_BANDS + 1];
lv_group_t *s_group;
bool s_long;  // a long press (delete) just fired: LVGL still sends CLICKED on release
settings::Eq s_eq;

int value_of(int i) { return i == PREAMP ? s_eq.preamp : s_eq.bands[i]; }

void show_band(int i)
{
    char buf[16];
    snprintf(buf, sizeof buf, "%+d dB", value_of(i));
    lv_label_set_text(s_read_key, i == PREAMP ? "PREAMP" : (std::string(FREQ_LABELS[i]) + " Hz").c_str());
    lv_label_set_text(s_read, buf);
}

void show_preset(const char *name)
{
    lv_label_set_text(s_read_key, "PRESET");
    lv_label_set_text(s_read, tr(name).c_str());
}

void sync_widgets()
{
    lv_obj_set_state(s_on, LV_STATE_CHECKED, s_eq.on);
    for (int i = 0; i <= PREAMP; i++) lv_slider_set_value(s_sliders[i], value_of(i), LV_ANIM_OFF);
    lv_obj_invalidate(s_curve);
}

void apply()
{
    audio::set_eq(s_eq);
    lv_obj_invalidate(s_curve);
}

// Response curve: the ten band gains joined by lines (green when on, dim when off), preamp as a dashed amber line.
void draw_curve(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &a);
    const int x0 = a.x1 + 6, W = lv_area_get_width(&a) - 12, mid = (a.y1 + a.y2) / 2, half = lv_area_get_height(&a) / 2 - 3;
    const auto y_of = [&](int db) { return mid - db * half / app::EQ_MAX_DB; };
    fill(L, a.x1 + 2, mid, lv_area_get_width(&a) - 4, 1, UNLIT);
    for (int i = 0; i < app::EQ_BANDS; i++) fill(L, x0 + i * W / (app::EQ_BANDS - 1), a.y1 + 2, 1, lv_area_get_height(&a) - 4, UNLIT);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 1;
    d.color = rgb(AMBER);
    d.dash_width = 2;
    d.dash_gap = 2;
    d.p1 = {lv_value_precise_t(a.x1 + 2), lv_value_precise_t(y_of(s_eq.preamp))};
    d.p2 = {lv_value_precise_t(a.x2 - 2), lv_value_precise_t(y_of(s_eq.preamp))};
    lv_draw_line(L, &d);
    d.dash_width = d.dash_gap = 0;
    d.color = rgb(s_eq.on ? GREEN : 0x3A6A48);
    for (int i = 0; i + 1 < app::EQ_BANDS; i++) {
        d.p1 = {lv_value_precise_t(x0 + i * W / (app::EQ_BANDS - 1)), lv_value_precise_t(y_of(s_eq.bands[i]))};
        d.p2 = {lv_value_precise_t(x0 + (i + 1) * W / (app::EQ_BANDS - 1)), lv_value_precise_t(y_of(s_eq.bands[i + 1]))};
        lv_draw_line(L, &d);
    }
}

void close_presets()
{
    if (!s_presets) return;
    lv_obj_delete(s_presets);
    s_presets = nullptr;
    lv_obj_set_state(s_preset_btn, LV_STATE_CHECKED, false);
    lv_group_focus_obj(s_preset_btn);
}

template <typename Bands> void load_values(const char *name, int preamp, const Bands &bands)
{
    s_eq.on = true;
    s_eq.preamp = preamp;
    for (int b = 0; b < app::EQ_BANDS; b++) s_eq.bands[b] = bands[b];
    sync_widgets();
    apply();
    show_preset(name);
}

void load_preset(int i) { load_values(app::EQ_PRESETS[i].name, app::EQ_PRESETS[i].preamp, app::EQ_PRESETS[i].bands); }

void load_custom(int i)
{
    const settings::Settings s = settings::get();
    if (i < int(s.eq_presets.size())) load_values(s.eq_presets[i].name.c_str(), s.eq_presets[i].preamp, s.eq_presets[i].bands);
}

// Keyboard over the sliders; OK stores the current sliders under that name (the same name replaces that preset).
void save_current()
{
    lv_group_set_default(s_group);
    s_entry = box(s_scr, 5, 29, 470, 251);
    lv_obj_set_style_bg_opa(s_entry, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_entry, rgb(CHASSIS), 0);
    text_entry(s_entry, "Preset name", "", [](const std::string *text) {
        lv_obj_delete(s_entry);
        s_entry = nullptr;
        lv_group_focus_obj(s_preset_btn);
        if (!text) return;
        std::string name = *text;
        name.erase(0, name.find_first_not_of(' '));
        name.erase(name.find_last_not_of(' ') + 1);
        while (name.size() >= size_t(app::EQ_CUSTOM_NAME_MAX)) {  // cut at a character boundary
            size_t cut = app::EQ_CUSTOM_NAME_MAX - 1;
            while (cut > 0 && (uint8_t(name[cut]) & 0xC0) == 0x80) cut--;
            name.resize(cut);
        }
        if (name.empty()) return;
        bool full = false;
        settings::update([&](settings::Settings &s) {
            settings::EqCustom c{name, s_eq.preamp, s_eq.bands};
            for (settings::EqCustom &o : s.eq_presets)
                if (strcasecmp(o.name.c_str(), name.c_str()) == 0) return void(o = c);
            if (int(s.eq_presets.size()) >= app::EQ_CUSTOM_MAX) full = true;
            else s.eq_presets.push_back(c);
        });
        if (full) {
            lv_label_set_text(s_read_key, "PRESET");
            lv_label_set_text(s_read, tr("FULL").c_str());
        } else {
            show_preset(name.c_str());
        }
    });
    lv_group_set_default(nullptr);
}

void open_presets()
{
    if (s_presets) return close_presets();
    lv_obj_set_state(s_preset_btn, LV_STATE_CHECKED, true);
    s_long = false;
    s_presets = panel(s_scr, 315, 52, 160, 228, Bevel::Raised);
    lv_group_set_default(s_group);
    lv_obj_t *l = list(s_presets, 3, 3, 154, 222);
    lv_obj_t *first = list_row(l, 0, tr("Save current...").c_str(), "", false, 21);
    lv_obj_add_event_cb(first, [](lv_event_t *) {
        defer([] {
            close_presets();
            save_current();
        });
    }, LV_EVENT_CLICKED, nullptr);
    const settings::Settings cfg = settings::get();
    for (int i = 0; i < int(cfg.eq_presets.size()); i++) {  // the user's own: tap loads, a long press deletes
        lv_obj_t *r = list_row(l, 0, cfg.eq_presets[i].name.c_str(), "USER", false, 21);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            if (s_long) return;
            load_custom(int(uintptr_t(lv_event_get_user_data(e))));
            defer(close_presets);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            s_long = true;
            settings::update([i](settings::Settings &s) { if (i < int(s.eq_presets.size())) s.eq_presets.erase(s.eq_presets.begin() + i); });
            defer(close_presets);
        }, LV_EVENT_LONG_PRESSED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    for (int i = 0; i < int(std::size(app::EQ_PRESETS)); i++) {
        lv_obj_t *r = list_row(l, 0, tr(app::EQ_PRESETS[i].name).c_str(), "", false, 21);
        lv_obj_add_event_cb(r, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            load_preset(i);
            defer(close_presets);  // deletes the row that fired
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
    }
    lv_group_set_default(nullptr);
    lv_group_focus_obj(first);
}

// A soft dark band behind a slider, as if the slot were cut into the plate: black fading in, then out (two gradients,
// LVGL here allows two stops each).
void slot_shadow(lv_obj_t *parent, int center, int y, int h)
{
    static lv_grad_dsc_t in, out;
    in.dir = out.dir = LV_GRAD_DIR_HOR;
    in.stops_count = out.stops_count = 2;
    in.stops[0] = {rgb(0x000000), 0, 0};
    in.stops[1] = {rgb(0x000000), 70, 255};
    out.stops[0] = {rgb(0x000000), 70, 0};
    out.stops[1] = {rgb(0x000000), 0, 255};
    for (int side = 0; side < 2; side++) {
        lv_obj_t *o = box(parent, center - 17 + side * 17, y, 17, h);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_grad(o, side ? &out : &in, 0);
    }
}

lv_obj_t *small(lv_obj_t *parent, const char *text, int x, int y, int w, lv_text_align_t align)
{
    lv_obj_t *l = label(parent, text, LABEL, FONT_MONO);
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, align, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

}  // namespace

lv_obj_t *eq_open()
{
    s_eq = audio::eq();
    lv_obj_t *scr = s_scr = screen();
    s_group = lv_group_create();
    titlebar(scr, "EQUALIZER", Page::EQ);
    lv_group_set_default(s_group);

    s_on = led_button(scr, "ON", 52, 20);
    lv_obj_set_pos(s_on, 5, 30);
    lv_obj_add_event_cb(s_on, [](lv_event_t *e) {
        s_eq.on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
        apply();
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_group_set_default(nullptr);
    s_curve = panel(scr, 63, 29, 318, 22, Bevel::Sunken);
    lv_obj_add_event_cb(s_curve, draw_curve, LV_EVENT_DRAW_MAIN_END, nullptr);
    lv_group_set_default(s_group);
    s_preset_btn = button(scr, "PRESETS " LV_SYMBOL_DOWN, 88, 20, FONT_SMALL);
    lv_obj_set_pos(s_preset_btn, 387, 30);
    lv_obj_add_event_cb(s_preset_btn, [](lv_event_t *) { defer(open_presets); }, LV_EVENT_CLICKED, nullptr);

    // Slider panel: preamp, dB scale, ten bands. Columns 36 px apart, dashed guides at +12, 0 and -12 dB behind them.
    lv_obj_t *body = panel(scr, 5, 56, 470, 224, Bevel::Raised);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);  // the metal shows through, framed by the bevel
    lv_obj_t *guides = canvas_obj(body, 466, SLIDER_H);
    lv_obj_set_pos(guides, 0, 10);
    lv_obj_add_event_cb(guides, [](lv_event_t *e) {
        const lv_area_t a = coords(e);
        for (const int y : {level_y(app::EQ_MAX_DB), level_y(0), level_y(-app::EQ_MAX_DB)})
            for (int x = a.x1 + 6; x < a.x2 - 4; x += 6)
                if (x < a.x1 + 44 || x > a.x1 + 96) fill(lv_event_get_layer(e), x, a.y1 + y, 3, 1, BEV_HI);  // not under the dB labels
    }, LV_EVENT_DRAW_MAIN, nullptr);
    for (int i = 0; i <= PREAMP; i++) slot_shadow(body, i == PREAMP ? 28 : 118 + i * 36, 6, SLIDER_H + 8);
    for (int i = 0; i <= PREAMP; i++) {
        const int center = i == PREAMP ? 28 : 118 + i * 36;
        lv_obj_t *s = s_sliders[i] = vslider(body, SLIDER_H, -app::EQ_MAX_DB, app::EQ_MAX_DB);
        lv_obj_set_pos(s, center - 5, 10);
        lv_obj_add_event_cb(s, [](lv_event_t *e) {
            const int i = int(uintptr_t(lv_event_get_user_data(e)));
            const int v = lv_slider_get_value(lv_event_get_target_obj(e));
            (i == PREAMP ? s_eq.preamp : s_eq.bands[i]) = v;
            show_band(i);
            apply();
        }, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(s, [](lv_event_t *e) { show_band(int(uintptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_FOCUSED,
                            reinterpret_cast<void *>(uintptr_t(i)));
        small(body, i == PREAMP ? "PRE" : FREQ_LABELS[i], center - 22, 10 + SLIDER_H + 9, 44, LV_TEXT_ALIGN_CENTER);
    }
    lv_group_set_default(nullptr);
    small(body, "+12 dB", 46, 10 + level_y(app::EQ_MAX_DB) - 4, 44, LV_TEXT_ALIGN_RIGHT);
    small(body, "+0 dB", 46, 10 + level_y(0) - 4, 44, LV_TEXT_ALIGN_RIGHT);
    small(body, "-12 dB", 46, 10 + level_y(-app::EQ_MAX_DB) - 4, 44, LV_TEXT_ALIGN_RIGHT);
    lv_obj_t *sep = box(body, 94, 8, 2, SLIDER_H + 4);  // engraved divider: dark line, light line
    lv_obj_add_event_cb(sep, [](lv_event_t *e) {
        lv_area_t a;
        lv_obj_get_coords(lv_event_get_current_target_obj(e), &a);
        fill(lv_event_get_layer(e), a.x1, a.y1, 1, lv_area_get_height(&a), BEV_LO);
        fill(lv_event_get_layer(e), a.x1 + 1, a.y1, 1, lv_area_get_height(&a), BEV_HI);
    }, LV_EVENT_DRAW_MAIN, nullptr);

    lv_group_set_default(s_group);
    lv_obj_t *back_btn = button(scr, LV_SYMBOL_LEFT " Player", 80, 26, FONT_SMALL);
    lv_obj_set_pos(back_btn, 5, 287);
    lv_obj_add_event_cb(back_btn, [](lv_event_t *) { back(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *flat = button(scr, "FLAT", 64, 26, FONT_SMALL);
    lv_obj_set_pos(flat, 91, 287);
    lv_obj_add_event_cb(flat, [](lv_event_t *) {
        const bool on = s_eq.on;
        load_preset(0);
        s_eq.on = on;  // FLAT resets the sliders, it doesn't switch the EQ on
        sync_widgets();
        apply();
    }, LV_EVENT_CLICKED, nullptr);
    lv_group_set_default(nullptr);

    s_read = pill(scr, "PRESET");
    s_read_key = lv_obj_get_child(lv_obj_get_parent(s_read), 0);
    lv_obj_align(lv_obj_get_parent(s_read), LV_ALIGN_BOTTOM_RIGHT, -5, -10);
    lv_label_set_text(s_read, s_eq.on ? "ON" : "OFF");

    lv_obj_add_event_cb(scr, [](lv_event_t *) {
        s_scr = s_presets = s_entry = nullptr;
    }, LV_EVENT_DELETE, nullptr);
    sync_widgets();
    submenu_opened(scr, s_group);
    return scr;
}

}  // namespace ui
