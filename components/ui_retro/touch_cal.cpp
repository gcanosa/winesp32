// Touch calibration, for boards whose panel reports touches differently: four crosses to tap (raw coordinates, so it works
// however wrong the current map is), then the new map live, with a Keep button that has to be hit with it. No tap for a
// while, or the knob, puts the old map back, so a bad calibration can't lock anyone out. On the top layer: it may open
// over any screen, the Wi-Fi setup included, and leaves it as it was.
#include "bsp.h"
#include "esp_log.h"
#include "ui.h"
#include "ui_internal.h"

namespace ui {
namespace {

constexpr int W = 480, H = 320, INSET = 40, ARM = 16, DOT = 9, STEP_S = 30, KEEP_S = 20;
constexpr float MAX_ERROR = 20;  // px a tap may miss what the four together say

lv_obj_t *s_root, *s_cross, *s_text, *s_left, *s_dot;
lv_timer_t *s_timer;
bsp::TouchMap s_old;
bsp::TouchPoint s_taps[4], s_sum;
int s_samples, s_step, s_seconds;  // s_step: the cross waiting for its tap, 4 = trying the new map

void close()
{
    lv_timer_delete(s_timer);
    lv_obj_delete_async(s_root);  // may run in an event of its own
    s_root = nullptr;
}

void show_left() { lv_label_set_text(s_left, trf("Goes back by itself in %d s", s_seconds).c_str()); }

void show_step(int step, const char *text, uint32_t color = GREEN)
{
    s_step = step;
    s_samples = 0;
    s_seconds = STEP_S;
    lv_obj_set_pos(s_cross, (step & 1 ? W - INSET : INSET) - ARM, (step & 2 ? H - INSET : INSET) - ARM);
    lv_label_set_text(s_text, tr(text).c_str());
    lv_obj_set_style_text_color(s_text, rgb(color), 0);
    show_left();
}

void move_dot()
{
    lv_point_t p;
    lv_indev_get_point(bsp::touch(), &p);
    lv_obj_set_pos(s_dot, p.x - DOT / 2, p.y - DOT / 2);
    lv_obj_set_hidden(s_dot, false);
}

void try_map()
{
    s_step = 4;
    s_seconds = KEEP_S;
    show_left();
    lv_obj_set_hidden(s_cross, true);
    lv_label_set_text(s_text, tr("Tap around: the dot should follow. Then Keep.").c_str());
    lv_obj_set_style_text_color(s_text, rgb(GREEN), 0);
    lv_obj_t *keep = button(s_root, "Keep", 110, 36);
    lv_obj_set_pos(keep, 300, 220);  // off the centre, where a mirrored map would also hit
    lv_obj_add_event_cb(keep, [](lv_event_t *) {
        const esp_err_t err = bsp::save_touch_map();
        close();
        if (err != ESP_OK) ask("Not saved", esp_err_to_name(err), "OK", nullptr, nullptr);
    }, LV_EVENT_CLICKED, nullptr);
}

void on_touch(lv_event_t *e)
{
    if (!s_root) return;
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) s_sum = {}, s_samples = 0;
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        if (s_step == 4) return move_dot();
        const bsp::TouchPoint p = bsp::touch_raw();
        s_sum = {s_sum.x + p.x, s_sum.y + p.y};
        s_samples++;
        return;
    }
    if (code != LV_EVENT_RELEASED || s_step == 4 || !s_samples) return;
    s_taps[s_step] = {s_sum.x / float(s_samples), s_sum.y / float(s_samples)};
    ESP_LOGI("touch", "cross %d: raw %.0f, %.0f", s_step, double(s_taps[s_step].x), double(s_taps[s_step].y));
    if (s_step < 3) return show_step(s_step + 1, "Tap the centre of the cross");
    bsp::TouchMap map;
    if (!bsp::fit_touch(s_taps, W, H, INSET, MAX_ERROR, map)) return show_step(0, "The taps don't match: again, slowly", AMBER);
    bsp::set_touch_map(map);
    try_map();
}

}  // namespace

bool touch_cal_on() { return s_root != nullptr; }

void touch_cal_cancel()
{
    if (!s_root) return;
    bsp::set_touch_map(s_old);
    close();
}

void touch_cal_open()
{
    if (s_root || !bsp::touch()) return;
    wake_screensaver();
    s_old = bsp::touch_map();
    s_root = canvas_obj(lv_layer_top(), W, H);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_root, rgb(LCD), 0);
    lv_obj_set_clickable(s_root, true);
    lv_obj_add_event_cb(s_root, on_touch, LV_EVENT_ALL, nullptr);
    s_cross = canvas_obj(s_root, 2 * ARM + 1, 2 * ARM + 1);
    lv_obj_add_event_cb(s_cross, [](lv_event_t *e) {
        const lv_area_t a = coords(e);
        fill(lv_event_get_layer(e), a.x1, a.y1 + ARM, 2 * ARM + 1, 1, AMBER);
        fill(lv_event_get_layer(e), a.x1 + ARM, a.y1, 1, 2 * ARM + 1, AMBER);
    }, LV_EVENT_DRAW_MAIN, nullptr);
    s_text = label(s_root, "", GREEN);
    lv_obj_align(s_text, LV_ALIGN_CENTER, 0, -12);
    s_left = label(s_root, "", LABEL, FONT_SMALL);
    lv_obj_align(s_left, LV_ALIGN_CENTER, 0, 12);
    s_dot = canvas_obj(s_root, DOT, DOT);
    lv_obj_set_style_bg_opa(s_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_dot, rgb(RED), 0);
    lv_obj_set_hidden(s_dot, true);
    show_step(0, "Tap the centre of the cross");
    s_timer = lv_timer_create([](lv_timer_t *) {
        if (--s_seconds <= 0) return touch_cal_cancel();
        show_left();
    }, 1000, nullptr);
}

void calibrate_touch()
{
    bsp::lock();
    lv_async_call([](void *) { touch_cal_open(); }, nullptr);
    bsp::unlock();
}

}  // namespace ui
