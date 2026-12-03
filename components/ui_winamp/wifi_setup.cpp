// Wi-Fi setup screen. All LVGL work runs in the LVGL task; the blocking scan runs in a one-shot task that
// takes the LVGL lock to hand its result back. View switches triggered from a widget's own event are deferred
// with lv_async_call, because they delete that widget.
#include "wifi_setup.h"

#include <string>
#include <vector>

#include "app_config.h"
#include "bsp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "wifi.h"

namespace ui {
namespace {

// ponytail: local Winamp tokens (spec §4); move to a shared theme when Phase 6 adds one.
const lv_color_t CHASSIS = lv_color_hex(0x29293D);
const lv_color_t SUNKEN = lv_color_hex(0x0A0A12);
const lv_color_t GREEN = lv_color_hex(0x00FF41);
const lv_color_t AMBER = lv_color_hex(0xFFB000);

lv_obj_t *s_scr, *s_prev, *s_status, *s_body, *s_close;
lv_group_t *s_group, *s_prev_group, *s_prev_default;
lv_timer_t *s_poll;
std::vector<wifi::Network> s_nets;
std::string s_ssid;        // network being set up
bool s_scanning;           // one scan at a time; its result fills the list if the screen is still open
uint32_t s_connect_start;

// Text entry handoff: the textarea's READY/CANCEL handler stores these, then defers.
std::string s_entry;
void (*s_on_entry)(const std::string &);

void defer(void (*fn)()) { lv_async_call([](void *p) { reinterpret_cast<void (*)()>(p)(); }, reinterpret_cast<void *>(fn)); }

void set_status(const std::string &text, lv_color_t color = GREEN)
{
    lv_label_set_text(s_status, text.c_str());
    lv_obj_set_style_text_color(s_status, color, 0);
}

void show_list(bool rescan);
void start_connect(const std::string &password);

lv_obj_t *new_list()
{
    lv_obj_clean(s_body);
    lv_obj_t *list = lv_obj_create(s_body);
    lv_obj_set_size(list, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 2, 0);
    lv_obj_set_style_bg_color(list, SUNKEN, 0);
    lv_obj_set_style_text_color(list, GREEN, 0);
    lv_obj_set_style_radius(list, 0, 0);
    return list;
}

// One list row: icon + name on the left, detail on the right.
lv_obj_t *add_row(lv_obj_t *list, const char *icon_and_name, const char *detail)
{
    lv_obj_t *btn = lv_button_create(list);
    lv_obj_set_size(btn, LV_PCT(100), 36);
    lv_obj_set_style_bg_color(btn, SUNKEN, 0);
    lv_obj_set_style_text_color(btn, GREEN, 0);
    lv_obj_t *name = lv_label_create(btn);
    lv_label_set_text(name, icon_and_name);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, 300);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *info = lv_label_create(btn);
    lv_label_set_text(info, detail);
    lv_obj_align(info, LV_ALIGN_RIGHT_MID, 0, 0);
    return btn;
}

void ask(const char *prompt, bool password, void (*on_entry)(const std::string &))
{
    s_on_entry = on_entry;
    lv_obj_clean(s_body);
    lv_obj_t *label = lv_label_create(s_body);
    lv_label_set_text(label, prompt);
    lv_obj_set_style_text_color(label, GREEN, 0);
    lv_obj_t *ta = lv_textarea_create(s_body);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_password_mode(ta, password);  // each character shows briefly as it is typed
    lv_obj_set_width(ta, LV_PCT(100));
    lv_obj_align(ta, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_t *kb = lv_keyboard_create(s_body);
    lv_obj_set_size(kb, LV_PCT(100), 180);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);
    lv_group_focus_obj(kb);
    // The keyboard forwards its OK/close keys to the textarea, and Enter in a one-line textarea also fires READY.
    lv_obj_add_event_cb(ta, [](lv_event_t *e) {
        s_entry = lv_textarea_get_text(static_cast<lv_obj_t *>(lv_event_get_target(e)));
        defer([] { s_on_entry(s_entry); });
    }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ta, [](lv_event_t *) { defer([] { show_list(false); }); }, LV_EVENT_CANCEL, nullptr);
}

void fill_list()
{
    lv_obj_t *list = new_list();
    for (size_t i = 0; i < s_nets.size(); i++) {
        char detail[24];
        snprintf(detail, sizeof detail, "%d dBm  %s", s_nets[i].rssi, s_nets[i].secure ? "secured" : "open");
        lv_obj_t *btn = add_row(list, (LV_SYMBOL_WIFI "  " + s_nets[i].ssid).c_str(), detail);
        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            const auto &net = s_nets[uintptr_t(lv_event_get_user_data(e))];
            s_ssid = net.ssid;
            if (!net.secure) return defer([] { start_connect(""); });
            defer([] {
                ask(("Password for " + s_ssid).c_str(), true, [](const std::string &pw) { start_connect(pw); });
            });
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(i));
    }
    lv_obj_t *hidden = add_row(list, LV_SYMBOL_PLUS "  Hidden network...", "type name");
    lv_obj_add_event_cb(hidden, [](lv_event_t *) {
        defer([] {
            ask("Network name (SSID)", false, [](const std::string &ssid) {
                if (ssid.empty()) return show_list(false);
                s_ssid = ssid;
                ask(("Password for " + s_ssid + " (empty if open)").c_str(), true, [](const std::string &pw) { start_connect(pw); });
            });
        });
    }, LV_EVENT_CLICKED, nullptr);
    if (s_nets.empty()) set_status("No networks found. Rescan, or add a hidden one.", AMBER);
    else set_status("Choose a network");
}

void scan_task(void *)
{
    std::vector<wifi::Network> nets = wifi::scan();
    if (bsp::lock()) {
        s_scanning = false;
        if (s_scr) {
            s_nets = std::move(nets);
            fill_list();
        }
        bsp::unlock();
    }
    vTaskDelete(nullptr);
}

void show_list(bool rescan)
{
    if (!rescan && !s_scanning) return fill_list();
    lv_label_set_text(lv_label_create(new_list()), "  Scanning...");
    set_status("Scanning...");
    if (s_poll) lv_timer_delete(s_poll);  // a rescan abandons a connect attempt that is still being watched
    s_poll = nullptr;
    if (s_scanning) return;  // the running scan fills the list when it finishes
    s_scanning = true;
    const auto &t = app::TASK_WIFI_SCAN;
    if (xTaskCreatePinnedToCore(scan_task, t.name, t.stack, nullptr, t.prio, nullptr, t.core) != pdPASS) {
        s_scanning = false;
        set_status("Out of memory, scan not started", AMBER);
    }
}

void close_screen()
{
    if (s_poll) lv_timer_delete(s_poll);
    s_poll = nullptr;
    lv_group_set_default(s_prev_default);
    if (bsp::encoder()) lv_indev_set_group(bsp::encoder(), s_prev_group);
    lv_screen_load(s_prev);
    lv_obj_delete(s_scr);
    lv_group_delete(s_group);
    s_scr = nullptr;
}

void poll_cb(lv_timer_t *)
{
    const wifi::Status st = wifi::status();
    std::string failure;
    if (st.state == wifi::State::Connected && st.ssid == s_ssid) {
        lv_timer_delete(s_poll);
        s_poll = nullptr;
        set_status("Connected to " + s_ssid + ", IP " + st.ip);
        lv_timer_set_repeat_count(lv_timer_create([](lv_timer_t *) { if (s_scr) close_screen(); }, 1500, nullptr), 1);
        return;
    }
    if (st.last_reason != 0) failure = wifi::reason_text(st.last_reason);
    else if (lv_tick_elaps(s_connect_start) > uint32_t(app::WIFI_CONNECT_TIMEOUT_MS)) failure = "no answer";
    else return;
    lv_timer_delete(s_poll);
    s_poll = nullptr;
    show_list(false);
    set_status("Could not connect to " + s_ssid + ": " + failure, AMBER);
}

void start_connect(const std::string &password)
{
    if (wifi::connect(s_ssid, password) != ESP_OK) {
        show_list(false);
        set_status("Name or password too long", AMBER);
        return;
    }
    lv_obj_clean(s_body);
    lv_obj_t *label = lv_label_create(s_body);
    lv_label_set_text_fmt(label, "Connecting to %s...", s_ssid.c_str());
    lv_obj_set_style_text_color(label, GREEN, 0);
    lv_obj_center(label);
    set_status("Connecting...");
    lv_obj_set_hidden(s_close, false);  // a network is saved now
    s_connect_start = lv_tick_get();
    if (s_poll) lv_timer_delete(s_poll);
    s_poll = lv_timer_create(poll_cb, 500, nullptr);
}

lv_obj_t *header_button(const char *text, int x, void (*on_click)())
{
    lv_obj_t *btn = lv_button_create(s_scr);
    lv_obj_set_size(btn, 90, 36);
    lv_obj_align(btn, LV_ALIGN_TOP_RIGHT, x, 8);
    lv_label_set_text(lv_label_create(btn), text);
    lv_obj_add_event_cb(btn, [](lv_event_t *e) { defer(reinterpret_cast<void (*)()>(lv_event_get_user_data(e))); },
                        LV_EVENT_CLICKED, reinterpret_cast<void *>(on_click));
    return btn;
}

}  // namespace

void open_wifi_setup()
{
    if (s_scr) return;
    s_prev = lv_screen_active();
    s_prev_group = bsp::encoder() ? lv_indev_get_group(bsp::encoder()) : lv_group_get_default();
    s_prev_default = lv_group_get_default();
    s_group = lv_group_create();
    lv_group_set_default(s_group);  // buttons, list items and keyboard created below join it for the encoder
    if (bsp::encoder()) lv_indev_set_group(bsp::encoder(), s_group);

    s_scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(s_scr, CHASSIS, 0);
    lv_obj_t *title = lv_label_create(s_scr);
    lv_label_set_text(title, "WI-FI SETUP");
    lv_obj_set_style_text_color(title, GREEN, 0);
    lv_obj_set_pos(title, 8, 6);
    s_status = lv_label_create(s_scr);
    lv_label_set_long_mode(s_status, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s_status, 270);
    lv_obj_set_pos(s_status, 8, 28);

    header_button(LV_SYMBOL_REFRESH " Scan", -104, [] { show_list(true); });
    s_close = header_button(LV_SYMBOL_CLOSE " Close", -8, close_screen);
    if (!wifi::has_saved_network()) lv_obj_set_hidden(s_close, true);  // nothing to fall back to yet

    s_body = lv_obj_create(s_scr);
    lv_obj_set_size(s_body, 480, 264);
    lv_obj_set_pos(s_body, 0, 56);
    lv_obj_set_style_pad_all(s_body, 4, 0);
    lv_obj_set_style_bg_opa(s_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_body, 0, 0);

    lv_screen_load(s_scr);
    show_list(true);
}

}  // namespace ui
