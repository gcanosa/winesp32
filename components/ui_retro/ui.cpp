// Navigation: one main screen holds the Player / Weather / News tileview; PL, EQ, POD, CFG and Diagnostics are separate
// screens built on open and deleted on close, so only one submenu's objects exist at a time.
#include "ui.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>

#include "bsp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "settings.h"
#include "ui_internal.h"
#include "wifi_setup.h"

namespace ui {
namespace {

lv_obj_t *s_main, *s_tv;
Page s_page = Page::Player;
lv_obj_t *s_sub;

constexpr Page CARDS[] = {Page::Player, Page::Weather, Page::News, Page::Clock};  // tileview columns, left to right

Page tile_page() { return CARDS[std::clamp(int(lv_obj_get_x(lv_tileview_get_tile_active(s_tv)) / 480), 0, 3)]; }

void close_sub()
{
    if (!s_sub) return;
    lv_screen_load(s_main);
    lv_obj_delete_async(s_sub);  // may be called from one of its own buttons; its group goes with it (submenu_opened)
    if (bsp::encoder()) lv_indev_set_group(bsp::encoder(), nullptr);
    s_sub = nullptr;
    s_page = tile_page();
}

}  // namespace

lv_obj_t *main_screen() { return s_main; }
Page page() { return s_page; }
void set_page(Page p) { s_page = p; }

void show_tile(int column)
{
    lv_tileview_set_tile_by_index(s_tv, column, 0, LV_ANIM_ON);
    if (!s_sub) s_page = CARDS[column];
}

void submenu_opened(lv_obj_t *scr, lv_group_t *group)
{
    s_sub = scr;
    // The group dies with its screen, not in close_sub(): the screen is deleted async, and a net result landing in
    // between (PL Browse, POD, CFG lookups) still calls lv_group_set_default() on it.
    lv_obj_add_event_cb(scr, [](lv_event_t *e) { lv_group_delete(static_cast<lv_group_t *>(lv_event_get_user_data(e))); },
                        LV_EVENT_DELETE, group);
    lv_group_set_default(nullptr);
    if (bsp::encoder()) lv_indev_set_group(bsp::encoder(), group);
    lv_screen_load(scr);
}

Page s_about_from = Page::CFG;  // About opens from CFG or from the Player logo

void nav(Page to)
{
    if (s_page == Page::WiFi) return;  // the Wi-Fi setup has its own exits
    if (to == s_page && s_sub) return back();  // a lit title button closes its own menu
    if (to == Page::About) s_about_from = s_page == Page::CFG ? Page::CFG : Page::Player;  // where Back returns
    close_sub();
    switch (to) {
    case Page::Player: show_tile(0); break;
    case Page::Weather: show_tile(1); break;
    case Page::News: show_tile(2); break;
    case Page::Clock: show_tile(3); break;
    case Page::Alarms: s_page = to, clock_menu_open(); break;
    case Page::Story: break;  // opened from the News card
    case Page::PL: s_page = to, pl_open(); break;
    case Page::EQ: s_page = to, eq_open(); break;
    case Page::POD: s_page = to, pod_open(); break;
    case Page::CFG: s_page = to, cfg_open(); break;
    case Page::Diag: s_page = to, diag_open(); break;
    case Page::About: s_page = to, about_open(); break;
    case Page::Lyrics: s_page = to, lyrics_open(); break;
    case Page::Radar: s_page = to, radar_open(); break;
    case Page::WiFi: open_wifi_setup(); break;
    }
}

void back()
{
    if (s_page == Page::WiFi) return wifi_back();
    if (s_page == Page::About) return nav(s_about_from);
    if (s_sub) {
        const bool over_card = s_page == Page::Story || s_page == Page::Radar;
        close_sub();
        if (!over_card) show_tile(0);  // a story or the radar goes back to its card, menus to the player
    } else if (s_page == Page::Weather || s_page == Page::News || s_page == Page::Clock) {
        show_tile(0);
    }
}

void start()
{
    set_language(settings::get().language);
    init_fonts();
    s_main = screen();
    s_tv = lv_tileview_create(s_main);
    lv_obj_remove_style_all(s_tv);
    lv_obj_set_size(s_tv, 480, 320);
    lv_obj_set_scrollbar_mode(s_tv, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t *player = lv_tileview_add_tile(s_tv, 0, 0, LV_DIR_RIGHT);
    lv_obj_t *weather = lv_tileview_add_tile(s_tv, 1, 0, LV_DIR_HOR);
    lv_obj_t *news = lv_tileview_add_tile(s_tv, 2, 0, LV_DIR_HOR);
    lv_obj_t *clock = lv_tileview_add_tile(s_tv, 3, 0, LV_DIR_LEFT);
    lv_obj_add_event_cb(s_tv, [](lv_event_t *) {
        if (!s_sub && s_page != Page::WiFi) s_page = tile_page();
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    player_build(player);
    weather_build(weather);
    news_build(news);
    clock_build(clock);
    input_init();
    lv_timer_create([](lv_timer_t *) { apply_language(); }, 1000, nullptr);  // the Web Console can change it too
    lv_screen_load(s_main);
    splash_progress(100);
}

const settings::Settings &conf()
{
    static settings::Settings cached;
    static uint32_t rev = settings::revision() - 1;
    if (const uint32_t now = settings::revision(); now != rev) {
        rev = now;
        cached = settings::get();
    }
    return cached;
}

void apply_language()
{
    const std::string code = conf().language;
    if (code == app::LANGUAGES[language()].code) return;
    set_language(code);
    weather_rebuild();
    news_rebuild();
    clock_rebuild();
    if (!s_sub || s_page == Page::Story) return;  // the story keeps its text until closed
    // Rebuild the open menu now: deleting it synchronously runs its LV_EVENT_DELETE cleanup before the new one opens.
    const Page p = s_page;
    lv_obj_t *old = s_sub;
    lv_screen_load(s_main);
    s_sub = nullptr;
    lv_obj_delete(old);
    s_page = tile_page();
    nav(p);
}

void open_diagnostics() { nav(Page::Diag); }

namespace {

// Runs fn in the LVGL task and waits up to 5 s for it. The call owns its copy of fn and its semaphore, shared with the
// LVGL side: one that runs after a timeout finds both still alive, and a later call can't take its done signal.
bool in_lvgl_task(std::function<void()> fn)
{
    struct Call {
        std::function<void()> fn;
        SemaphoreHandle_t done = xSemaphoreCreateBinary();
        ~Call() { vSemaphoreDelete(done); }
    };
    const auto call = std::make_shared<Call>();
    call->fn = std::move(fn);
    if (!call->done) return false;
    bsp::lock();
    lv_async_call([](void *p) {
        const std::unique_ptr<std::shared_ptr<Call>> c(static_cast<std::shared_ptr<Call> *>(p));
        (*c)->fn();
        xSemaphoreGive((*c)->done);
    }, new std::shared_ptr<Call>(call));
    bsp::unlock();
    return xSemaphoreTake(call->done, pdMS_TO_TICKS(5000)) == pdTRUE;
}

}  // namespace

bool screenshot(const char *page, int settle_ms, const std::function<bool(const uint16_t *pixels, int width)> &row)
{
    static constexpr struct { const char *name; Page page; } PAGES[] = {
        {"player", Page::Player}, {"weather", Page::Weather}, {"news", Page::News}, {"clock", Page::Clock}, {"pl", Page::PL},
        {"eq", Page::EQ}, {"pod", Page::POD}, {"cfg", Page::CFG}, {"about", Page::About}, {"lyrics", Page::Lyrics},
        {"radar", Page::Radar}};
    if (page && *page) {
        in_lvgl_task([name = std::string(page)] {  // a copy: the request's string may be gone if this runs late
            wake_screensaver();
            if (name == "saver") return screensaver_now();
            for (const auto &e : PAGES)
                if (name == e.name) return nav(e.page);
        });
        vTaskDelay(pdMS_TO_TICKS(settle_ms));
    }
    static lv_draw_buf_t *shot;  // LVGL task only, but for the row reads in between
    const auto drop = [] {
        if (shot) lv_draw_buf_destroy(shot);
        shot = nullptr;
    };
    if (!in_lvgl_task([drop] {
            drop();  // one left by a call that timed out
            shot = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
        }) || !shot)
        return false;
    bool ok = true;
    for (uint32_t y = 0; ok && y < shot->header.h; y++)
        ok = row(reinterpret_cast<const uint16_t *>(shot->data + y * shot->header.stride), int(shot->header.w));
    in_lvgl_task(drop);
    return ok;
}

}  // namespace ui
