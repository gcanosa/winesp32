// Boot splash: the app logo, a tagline, a segmented progress bar and the firmware
// version. It lives on the top layer, so the screens underneath (Player, Wi-Fi setup, Diagnostics) load while it shows.
// The bar follows splash_progress() but fills no faster than app::SPLASH_MIN_MS (or splash_hold(), the boot chime);
// once full, the splash slides up.
#include <algorithm>
#include <string>

#include "esp_app_desc.h"
#include "settings.h"
#include "ui.h"
#include "ui_internal.h"

namespace ui {
namespace {

constexpr int SEGS = 30, SEG_W = 8, SEG_GAP = 2, BAR_W = SEGS * (SEG_W + SEG_GAP) - SEG_GAP, BAR_H = 12;

lv_obj_t *s_splash, *s_bar, *s_pct;
int s_target, s_shown;  // percent
uint32_t s_t0, s_min_ms;  // when it opened; how long the bar takes to fill at the soonest

void draw_bar(lv_event_t *e)
{
    lv_layer_t *L = lv_event_get_layer(e);
    const lv_area_t a = coords(e);
    const int lit = s_shown * SEGS / 100;
    for (int i = 0; i < SEGS; i++)  // green, turning amber over the last third
        fill(L, a.x1 + i * (SEG_W + SEG_GAP), a.y1, SEG_W, BAR_H,
             i < lit ? (i < SEGS * 2 / 3 ? GREEN : AMBER) : UNLIT);
}

void leave()
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_splash);
    lv_anim_set_values(&a, 0, -320);
    lv_anim_set_duration(&a, 350);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_exec_cb(&a, [](void *obj, int32_t v) { lv_obj_set_style_translate_y(static_cast<lv_obj_t *>(obj), v, 0); });
    lv_anim_set_completed_cb(&a, [](lv_anim_t *) {
        lv_obj_delete(s_splash);  // its timer goes with it (LV_EVENT_DELETE)
        s_splash = s_bar = s_pct = nullptr;
    });
    lv_anim_start(&a);
}

void tick(lv_timer_t *t)
{
    const int cap = int(std::min<uint32_t>(100, lv_tick_elaps(s_t0) * 100 / s_min_ms));
    const int want = std::min(s_target, cap);
    if (want != s_shown) {
        s_shown += std::max(1, (want - s_shown) / 3);
        lv_label_set_text_fmt(s_pct, "%d%%", s_shown);
        lv_obj_invalidate(s_bar);
    }
    if (s_shown >= 100) {
        lv_timer_pause(t);
        leave();
    }
}

}  // namespace

void splash_show()
{
    set_language(settings::get().language);
    init_fonts();
    s_splash = window(lv_layer_top());
    lv_obj_set_clickable(s_splash, true);  // swallows taps until the UI is ready

    lv_obj_align(app_logo(s_splash, Logo::Large), LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_align(label(s_splash, "RADIO  //  PODCASTS  //  WEATHER  //  NEWS", LABEL, FONT_SMALL), LV_ALIGN_TOP_MID, 0, 218);

    lv_obj_t *groove = panel(s_splash, (480 - BAR_W - 8) / 2 - 18, 240, BAR_W + 8, BAR_H + 8, Bevel::Sunken);
    s_bar = canvas_obj(groove, BAR_W, BAR_H);
    lv_obj_set_pos(s_bar, 4, 4);
    lv_obj_add_event_cb(s_bar, draw_bar, LV_EVENT_DRAW_MAIN, nullptr);
    s_pct = label(s_splash, "0%", GREEN, FONT_MONO);
    lv_obj_align_to(s_pct, groove, LV_ALIGN_OUT_RIGHT_MID, 8, 0);

    lv_obj_t *ver = label(s_splash, "", AMBER, FONT_MONO);
    lv_label_set_text(ver, (std::string("FIRMWARE ") + esp_app_get_description()->version).c_str());
    lv_obj_align(ver, LV_ALIGN_BOTTOM_MID, 0, -16);

    s_target = s_shown = 0;
    s_t0 = lv_tick_get();
    s_min_ms = app::SPLASH_MIN_MS;
    lv_timer_t *t = lv_timer_create(tick, 30, nullptr);
    lv_obj_add_event_cb(s_splash, [](lv_event_t *e) { lv_timer_delete(static_cast<lv_timer_t *>(lv_event_get_user_data(e))); },
                        LV_EVENT_DELETE, t);
}

void splash_hold(uint32_t ms)
{
    if (s_splash) s_min_ms = std::max(s_min_ms, lv_tick_elaps(s_t0) + ms);
}

void splash_progress(int percent)
{
    if (s_splash) s_target = std::clamp(percent, s_target, 100);
}

}  // namespace ui
