// Weather card (spec §4.3.3): one vertical tile per city inside the second tileview column, so up/down swipes
// change city and left/right swipes chain to the outer tileview (Player <-> Weather).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "bsp.h"
#include "settings.h"
#include "ui_internal.h"
#include "weather.h"

namespace ui {
namespace {

using weather::Report;
std::vector<Report> s_cities;
uint32_t s_shown_rev = ~0u;
lv_obj_t *s_column, *s_inner;
int s_city;

float to_unit(float c, bool f) { return f ? c * 9 / 5 + 32 : c; }

void dot(lv_obj_t *parent, int x, int y, bool on)
{
    lv_obj_t *d = panel(parent, x, y, 6, 6, Bevel::Sunken, 0);
    lv_obj_set_style_bg_color(d, rgb(on ? GREEN : UNLIT), 0);
}

void build_city(lv_obj_t *tile, const Report &c, int index, bool f)
{
    const std::string name = upper(c.name);
    titlebar(tile, (tr("WINESP32 WEATHER") + " // " + name).c_str(), Page::Weather);

    const art::Wmo w = art::wmo(c.code, c.day);
    lv_obj_t *now = panel(tile, 5, 29, 470, 150, Bevel::Sunken, 2);
    lv_obj_set_pos(sprite(now, 96, c.valid ? w.icon : art::Icon::Cloud), 12, 14);

    lv_obj_t *radar = button(now, "RADAR", 96, 26, FONT_SMALL);
    lv_obj_set_pos(radar, 12, 116);
    lv_obj_add_event_cb(radar, [](lv_event_t *) { nav(Page::Radar); }, LV_EVENT_CLICKED, nullptr);

    // Where, top right: flag, city, country. Kept above the condition line (y 82) and right of the temperature.
    constexpr int RIGHT = 444, WIDTH = 140;
    if (const Country *k = country(c.country)) {
        lv_obj_t *frame = panel(now, RIGHT - k->flag_w * 3 - 2, 8, k->flag_w * 3 + 2, FLAG_H * 3 + 2, Bevel::Sunken);
        lv_obj_set_pos(flag(frame, *k, 3), 1, 1);
    }
    const char *land = country_name(c.country);
    const std::string where = std::string(c.home ? LV_SYMBOL_HOME "  " : "") + (land ? land : c.country.c_str());
    lv_obj_t *place = label(now, where.c_str(), LABEL, FONT_UI);
    lv_label_set_long_mode(place, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(place, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(place, WIDTH);
    lv_obj_set_pos(place, RIGHT - WIDTH, 78);

    char buf[48];
    if (c.valid) snprintf(buf, sizeof buf, "%.1f^%c", double(to_unit(c.temp_c, f)), f ? 'F' : 'C');
    else snprintf(buf, sizeof buf, "--.-^%c", f ? 'F' : 'C');
    lv_obj_set_pos(seg7(now, 44, buf), 124, 24);
    // The city takes the room left of the flag up to the temperature, so a name like BARCELONA fits without scrolling.
    const int city_w = std::max(WIDTH, RIGHT - (124 + art::seg7(buf, 44, [](int, int, int, int, bool) {})) - 12);
    lv_obj_t *city = label(now, name.c_str(), AMBER, FONT_BIG);
    lv_label_set_long_mode(city, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(city, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(city, city_w);
    lv_obj_set_pos(city, RIGHT - city_w, 60);
    lv_obj_set_pos(label(now, c.valid ? w.label : "NO DATA YET", GREEN, FONT_BIG), 124, 80);
    if (c.valid)
        lv_obj_set_pos(label(now, trf("FEELS LIKE %.1f %c", double(to_unit(c.feels_c, f)), f ? 'F' : 'C').c_str(), LABEL, FONT_SMALL), 124, 99);

    lv_obj_t *pills = hbox(now, 4);
    lv_obj_set_pos(pills, 124, 117);
    lv_obj_t *hum = pill(pills, "HUM"), *wind = pill(pills, "WIND"), *upd = pill(pills, "UPDATED");
    if (c.valid) {
        lv_label_set_text_fmt(hum, "%d%%", c.humidity);
        if (f) lv_label_set_text_fmt(wind, "%d mph", int(std::lround(c.wind_kmh * 0.621f)));
        else lv_label_set_text_fmt(wind, "%d km/h", int(std::lround(c.wind_kmh)));
        lv_label_set_text(upd, c.updated.c_str());
    } else {
        lv_label_set_text(hum, "--");
        lv_label_set_text(wind, "--");
        lv_label_set_text(upd, "--:--");
    }

    const int n = int(s_cities.size());  // city pagination: vertical dots, matching the vertical swipe
    const int top = (150 - (n * 6 + (n - 1) * 5)) / 2;
    for (int i = 0; i < n && n > 1; i++) dot(now, 470 - 4 - 7 - 6, top + i * 11, i == index);

    for (int d = 0; d < 4; d++) {
        lv_obj_t *col = panel(tile, 5 + d * 119, 183, 113, 99, Bevel::Raised);
        const weather::Day &day = c.days[d];
        lv_obj_t *dow = label(col, c.valid ? day.dow : "---", LABEL, FONT_UI);
        lv_obj_set_style_text_letter_space(dow, 2, 0);
        lv_obj_align(dow, LV_ALIGN_TOP_MID, 0, 5);
        lv_obj_t *box = panel(col, (113 - 56) / 2, 22, 56, 56, Bevel::Sunken);
        lv_obj_center(sprite(box, 48, c.valid ? art::wmo(day.code, true).icon : art::Icon::Cloud));
        lv_obj_t *t = label(col, "", LABEL, FONT_UI);
        lv_label_set_recolor(t, true);
        if (c.valid)
            lv_label_set_text_fmt(t, "#FFB000 %d\xC2\xB0#  %d\xC2\xB0", int(std::lround(to_unit(day.hi_c, f))),
                                  int(std::lround(to_unit(day.lo_c, f))));
        else lv_label_set_text(t, "--  --");
        lv_obj_align(t, LV_ALIGN_BOTTOM_MID, 0, -4);
    }
}

void rebuild()
{
    if (s_inner) lv_obj_delete(s_inner);
    s_shown_rev = weather::revision();
    s_cities = weather::reports();
    if (s_cities.empty()) {  // nothing configured yet: one placeholder card
        s_cities.emplace_back();
        s_cities[0].name = tr(settings::get().home_auto_ip ? "Locating..." : "Add a city in CFG");
        s_cities[0].home = true;
    }
    const bool f = settings::get().fahrenheit;
    s_inner = lv_tileview_create(s_column);
    lv_obj_move_to_index(s_inner, 0);  // under the mini player
    lv_obj_remove_style_all(s_inner);
    lv_obj_set_size(s_inner, 480, 320);
    lv_obj_set_scrollbar_mode(s_inner, LV_SCROLLBAR_MODE_OFF);
    const int n = int(s_cities.size());
    for (int i = 0; i < n; i++) {
        const lv_dir_t dir = lv_dir_t((i > 0 ? LV_DIR_TOP : 0) | (i < n - 1 ? LV_DIR_BOTTOM : 0));
        build_city(lv_tileview_add_tile(s_inner, 0, uint8_t(i), dir), s_cities[i], i, f);
    }
    lv_obj_add_event_cb(s_inner, [](lv_event_t *e) {
        s_city = lv_obj_get_y(lv_tileview_get_tile_active(lv_event_get_target_obj(e))) / 320;
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    s_city = std::min(s_city, n - 1);
    lv_tileview_set_tile_by_index(s_inner, 0, s_city, LV_ANIM_OFF);
}

}  // namespace

void weather_build(lv_obj_t *column)
{
    s_column = column;
    rebuild();
    mini_player(column);
    lv_timer_create([](lv_timer_t *) {
        if (weather::revision() != s_shown_rev) rebuild();
    }, 1000, nullptr);
}

void weather_rebuild() { rebuild(); }
int weather_city_count() { return int(s_cities.size()); }
int weather_city() { return s_city; }

void weather_show_city(int index, bool anim)
{
    s_city = std::clamp(index, 0, int(s_cities.size()) - 1);
    lv_tileview_set_tile_by_index(s_inner, 0, s_city, anim ? LV_ANIM_ON : LV_ANIM_OFF);
}

void weather_encoder(int steps, bool click, bool long_press)
{
    const int n = int(s_cities.size());
    if (steps) weather_show_city(((s_city + steps) % n + n) % n, true);  // the knob wraps, swipes don't
    if (click || long_press) show_tile(0);
}

}  // namespace ui
