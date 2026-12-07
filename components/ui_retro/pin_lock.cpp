// Screen lock (settings.screen_pin): a 4-digit keypad over the screensaver before a touch or the knob can leave it,
// and the same keypad sets the PIN from CFG > Display. Typed digits never show: each slot scrambles through noise
// glyphs, then settles on # or *. Touch only; the Web Console keeps full control (and can clear a forgotten PIN).
#include <cstring>

#include "ui_internal.h"

namespace ui {
namespace {

constexpr int SLOTS = 4, FRAMES = 7, MAX_FAILS = 3, X = 140, Y = 22;
constexpr uint32_t TIMEOUT_MS = 10000, BLOCK_MS = 10000, SHAKE_MS = 700;
constexpr char NOISE[] = "#*%@&$?!+=<>";
constexpr char REST[] = "#*";

lv_obj_t *s_root, *s_panel, *s_title, *s_slot[SLOTS];
lv_timer_t *s_timer;
char s_typed[SLOTS + 1];
int s_len, s_frames[SLOTS], s_fails;  // s_fails outlives the keypad: closing it doesn't reset the count
uint32_t s_touched_at, s_close_at, s_blocked_until;  // s_close_at: the last wrong try, closing once it has shaken
bool s_set_mode;
std::function<void()> s_on_ok, s_on_cancel;

void title(const char *text, uint32_t color)
{
    lv_label_set_text(s_title, tr(text).c_str());
    lv_obj_set_style_text_color(s_title, rgb(color), 0);
}

void clear_slots()
{
    s_len = 0;
    for (int i = 0; i < SLOTS; i++) {
        s_frames[i] = 0;
        lv_label_set_text(s_slot[i], "_");
        lv_obj_set_style_text_color(s_slot[i], rgb(UNLIT), 0);
    }
}

void finish(std::function<void()> &fn)
{
    std::function<void()> f = std::move(fn);
    s_on_ok = s_on_cancel = nullptr;
    pin_close();
    if (f) f();
}

void shake()
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_panel);
    lv_anim_set_values(&a, 0, 8);
    lv_anim_set_duration(&a, 320);
    lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_x(static_cast<lv_obj_t *>(o), X + (v == 8 ? 0 : v & 1 ? 7 : -7)); });
    lv_anim_start(&a);
}

void check()
{
    if (s_set_mode) {
        const std::string pin(s_typed, SLOTS);
        settings::update([&pin](settings::Settings &s) {
            s.screen_pin = pin;
            s.screen_lock = true;  // a new PIN means wanting the lock
        });
        return finish(s_on_ok);
    }
    if (!strncmp(s_typed, conf().screen_pin.c_str(), SLOTS)) {
        s_fails = 0;
        return finish(s_on_ok);
    }
    shake();
    clear_slots();
    title("WRONG PIN", RED);
    if (++s_fails >= MAX_FAILS) {  // ponytail: a pause, not a lockout: this keeps fingers out, not a determined thief
        s_fails = 0;
        s_close_at = lv_tick_get() + SHAKE_MS;  // back to the screensaver, deaf to taps for BLOCK_MS
        s_blocked_until = s_close_at + BLOCK_MS;
    }
}

void tick(lv_timer_t *)
{
    const uint32_t now = lv_tick_get();
    if (s_close_at ? int32_t(now - s_close_at) >= 0 : now - s_touched_at > TIMEOUT_MS) return finish(s_on_cancel);
    for (int i = 0; i < SLOTS; i++) {
        if (!s_frames[i]) continue;
        const bool last = --s_frames[i] == 0;
        const char c[2] = {last ? REST[lv_rand(0, 1)] : NOISE[lv_rand(0, sizeof NOISE - 2)], 0};
        lv_label_set_text(s_slot[i], c);
        lv_obj_set_style_text_color(s_slot[i], rgb(last ? GREEN : lv_rand(0, 1) ? AMBER : WHITE), 0);
    }
    if (s_len == SLOTS && !s_frames[SLOTS - 1]) check();  // the verdict once the last glyph has landed
}

void key(char k)
{
    s_touched_at = lv_tick_get();
    if (s_close_at) return;
    if (k == 'x') return finish(s_on_cancel);
    if (k == '<') {
        if (s_len > 0 && s_len < SLOTS) {
            s_len--;
            s_frames[s_len] = 0;
            lv_label_set_text(s_slot[s_len], "_");
            lv_obj_set_style_text_color(s_slot[s_len], rgb(UNLIT), 0);
        }
        return;
    }
    if (s_len == SLOTS) return;  // checking
    if (s_len == 0 && !s_set_mode) title("ENTER PIN", AMBER);
    s_typed[s_len] = k;
    s_frames[s_len++] = FRAMES;
}

void show_pad(bool set_mode, std::function<void()> on_ok, std::function<void()> on_cancel)
{
    pin_close();
    s_set_mode = set_mode;
    s_on_ok = std::move(on_ok);
    s_on_cancel = std::move(on_cancel);
    s_touched_at = lv_tick_get();
    s_close_at = 0;
    lv_group_t *group = lv_group_get_default();
    lv_group_set_default(nullptr);  // touch only: the keys stay out of a menu's encoder group

    s_root = lv_obj_create(lv_layer_top());  // swallows touches around the box
    lv_obj_remove_style_all(s_root);
    lv_obj_set_size(s_root, 480, 320);
    lv_obj_set_clickable(s_root, true);
    s_panel = panel(s_root, X, Y, 200, 276, Bevel::Window);
    s_title = label(s_panel, "", AMBER);
    lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, 9);
    title(set_mode ? "NEW PIN" : "ENTER PIN", AMBER);
    lv_obj_t *lcd = panel(s_panel, 20, 32, 160, 44, Bevel::Sunken);
    for (int i = 0; i < SLOTS; i++) {
        s_slot[i] = label(lcd, "", GREEN, FONT_BIG);
        lv_obj_set_style_transform_scale(s_slot[i], 512, 0);  // 2x the 16 px pixel font, growing right and down
        lv_obj_set_style_transform_pivot_x(s_slot[i], 0, 0);
        lv_obj_set_style_transform_pivot_y(s_slot[i], 0, 0);
        lv_obj_set_pos(s_slot[i], 14 + i * 38, 6);
    }
    clear_slots();
    static const char KEYS[] = "123456789x0<";
    for (int i = 0; i < 12; i++) {
        const char k = KEYS[i];
        const char text[2] = {k, 0};
        lv_obj_t *b = button(s_panel, k == 'x' ? LV_SYMBOL_CLOSE : k == '<' ? LV_SYMBOL_BACKSPACE : text, 56, 38, FONT_UI);
        lv_obj_set_pos(b, 10 + i % 3 * 62, 86 + i / 3 * 44);
        lv_obj_add_event_cb(b, [](lv_event_t *e) { key(char(uintptr_t(lv_event_get_user_data(e)))); }, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(uintptr_t(k)));
    }
    lv_group_set_default(group);
    s_timer = lv_timer_create(tick, 45, nullptr);
}

}  // namespace

void pin_ask(std::function<void()> on_ok, std::function<void()> on_cancel) { show_pad(false, std::move(on_ok), std::move(on_cancel)); }
void pin_set(std::function<void()> on_done) { show_pad(true, on_done, on_done); }
bool pin_open() { return s_root; }
bool pin_blocked() { return s_blocked_until && int32_t(lv_tick_get() - s_blocked_until) < 0; }

void pin_close()
{
    if (!s_root) return;
    lv_timer_delete(s_timer);
    lv_obj_delete_async(s_root);  // closed from one of its own buttons
    s_root = nullptr;
    s_timer = nullptr;
}

}  // namespace ui
