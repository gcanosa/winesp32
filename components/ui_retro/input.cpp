// Encoder routing and idle screensaver (spec §2.3, §3.4).
//   Player:   rotate = volume (or station dial), press = play/pause, long press = PL
//   Weather:  rotate = city (wraps), press / long press = back to the player
//   News:     rotate = headline, press = open the story, long press = back to the player
//   Menus:    rotate = move focus, press = activate (LVGL group), long press = back
// The filter runs inside the encoder's read in the LVGL task; actions run right after via lv_async_call, so they
// can change screens and groups freely.
#include <algorithm>
#include <atomic>
#include <optional>
#include <utility>

#include "app_config.h"
#include "audio.h"
#include "bsp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "net.h"
#include "news.h"
#include "settings.h"
#include "storage.h"
#include "ui.h"
#include "ui_internal.h"

namespace ui {
namespace {

bool s_down, s_long_sent, s_release_next;
uint32_t s_down_at, s_last_input;
int s_steps;
bool s_click, s_long, s_action_pending;
bool s_saver;
std::atomic<bool> s_blank;  // the saver is the backlight switched off (the Player's LCD button or the Blank screensaver)
uint32_t s_saver_cycled_at;
// The settings the shown screensaver was started from (none: the display-off blank). Changed while it shows (the Web
// Console), it is swapped for the new one at once.
std::optional<std::pair<settings::SaverMode, settings::ComputerSaver>> s_saver_for;
int s_tour_step;
lv_obj_t *s_saver_catcher;
lv_obj_t *s_pc_screen;  // a PC screensaver's screen, shown instead of the cards
bool s_dim;              // backlight at DIM_BRIGHTNESS after dim_min idle, over whatever is shown (a saver too)
lv_obj_t *s_dim_catcher;

void wake();
void wake_tap();

// With the backlight off nothing is drawn: the Player's scrolling title and the clocks still rendered and sent frames
// nobody saw. Back on, the whole screen is drawn before it lights up.
void draw_frames(bool on)
{
    static bool s_on = true;
    if (on == s_on) return;
    s_on = on;
    lv_display_enable_invalidation(bsp::display(), on);
    if (!on) return;
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(bsp::display());
}

// A transparent layer over everything: the tap that wakes the device must not also press a button.
lv_obj_t *catcher()
{
    lv_obj_t *c = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, 480, 320);
    lv_obj_add_event_cb(c, [](lv_event_t *) { lv_async_call([](void *) { wake_tap(); }, nullptr); }, LV_EVENT_PRESSED, nullptr);
    return c;
}

void undim()
{
    if (!s_dim) return;
    s_dim = false;
    s_last_input = lv_tick_get();
    if (s_dim_catcher) lv_obj_delete_async(s_dim_catcher);
    s_dim_catcher = nullptr;
    if (!s_blank) bsp::set_brightness(settings::get().brightness);
}

void wake()
{
    undim();
    if (!s_saver) return;
    pin_close();
    s_saver = false;
    s_saver_for.reset();
    s_last_input = lv_tick_get();
    if (s_saver_catcher) lv_obj_delete_async(s_saver_catcher);
    s_saver_catcher = nullptr;
    radar_forget();
    if (s_blank) {  // back where it was, at the brightness it had
        s_blank = false;
        draw_frames(true);
        bsp::set_brightness(settings::get().brightness);
        return;
    }
    if (s_pc_screen) {
        lv_screen_load(main_screen());
        // Now, not async: a saver started before a deferred delete ran (wake, then straight back to sleep) shared the
        // savers' globals with the dying one, whose cleanup then freed the new canvas under the old frame timer.
        lv_obj_delete(s_pc_screen);
        s_pc_screen = nullptr;
    }
    if (page() == Page::Radar) back();
    show_tile(0);
}

// A touch or the knob on a screensaver: with a PIN set, the keypad first (pin_lock.cpp). The Web Console, an alarm
// and the display-off timer still call wake() directly.
void wake_tap()
{
    if (!s_saver || !conf().screen_lock || conf().screen_pin.empty()) return wake();
    undim();
    if (pin_open() || pin_blocked()) return;  // three wrong PINs: taps do nothing for a while
    pin_ask(wake, [] {
        if (!s_blank) return;
        bsp::set_brightness(0);
        draw_frames(false);
    });
    if (!s_blank) return;
    draw_frames(true);
    bsp::set_brightness(settings::get().brightness);  // light up for the keypad
}

void start_saver(bool blank)
{
    s_saver = true;
    s_blank = blank;
    s_saver_cycled_at = lv_tick_get();
    if (blank) bsp::set_brightness(0);  // not saved: settings keep the brightness to come back to
    s_saver_catcher = catcher();
    if (blank) draw_frames(false);
}

void run_actions(void *)
{
    s_action_pending = false;
    const int steps = s_steps;
    const bool click = s_click, long_press = s_long;
    s_steps = 0;
    s_click = s_long = false;
    if (s_saver || s_dim) return wake_tap();
    if (touch_cal_on()) {
        if (click || long_press) touch_cal_cancel();
        return;
    }
    if (clock_ringing()) return clock_ring_encoder(steps, click, long_press);
    switch (page()) {
    case Page::Player: player_encoder(steps, click, long_press); break;
    case Page::Weather: weather_encoder(steps, click, long_press); break;
    case Page::News: news_encoder(steps, click, long_press); break;
    case Page::Clock: clock_encoder(steps, click, long_press); break;
    case Page::Lyrics: lyrics_encoder(steps, click, long_press); break;
    case Page::Radar: radar_encoder(steps, click, long_press); break;
    default:
        if (long_press) back();
        break;
    }
}

void filter(int &steps, bool &pressed)
{
    const uint32_t now = lv_tick_get();
    bool click = false, long_press = false;
    if (pressed && !s_down) {
        s_down = true;
        s_down_at = now;
        s_long_sent = false;
    } else if (pressed && !s_long_sent && now - s_down_at >= uint32_t(app::ENCODER_LONG_PRESS_MS)) {
        s_long_sent = long_press = true;
    } else if (!pressed && s_down) {
        s_down = false;
        click = !s_long_sent;
    }
    if (steps || pressed) s_last_input = now;

    // LVGL only ever sees a press as one short click, delivered on release: a long press must not also click.
    const bool menu = !s_saver && !s_dim && !clock_ringing() && !touch_cal_on() && page() != Page::Player && page() != Page::Weather &&
                      page() != Page::News && page() != Page::Clock && page() != Page::Lyrics &&
                      page() != Page::Radar;
    const bool lvgl_click = menu && click;
    if (!menu || long_press || click) {
        s_steps += menu ? 0 : steps;
        s_click |= click && !lvgl_click;
        s_long |= long_press;
        if ((s_steps || s_click || s_long || ((s_saver || s_dim) && (steps || click))) && !s_action_pending) {
            s_action_pending = true;
            lv_async_call(run_actions, nullptr);
        }
    }
    if (!menu) steps = 0;
    pressed = lvgl_click;  // one read pressed ...
    if (s_release_next) pressed = false;  // ... and the next one released
    s_release_next = lvgl_click;
}

// Tour: each Weather city in turn, then News (when there are feeds), then the Clock, and around again.
void tour_next()
{
    const int cities = std::max(1, weather_city_count());
    const bool news = !settings::get().news_feeds.empty() || !::news::items().empty();  // feeds, or podcast alerts
    s_tour_step = (s_tour_step + 1) % (cities + news + 1);
    if (s_tour_step < cities) {
        if (weather_city_count() > 1) weather_show_city(s_tour_step, page() == Page::Weather);  // slide only when visible
        show_tile(1);
    } else {
        if (news && s_tour_step == cities) news_tour_arrive();
        show_tile(news && s_tour_step == cities ? 2 : 3);
    }
}

// Somebody reads along: neither dimmed nor covered by a screensaver while it plays (the display-off timer still counts).
bool reading_lyrics()
{
    const audio::State st = audio::status().state;
    return page() == Page::Lyrics && st != audio::State::Stopped && st != audio::State::Paused && st != audio::State::Error;
}

bool busy_with_setup() { return page() == Page::WiFi || page() == Page::Diag || touch_cal_on(); }

// The card came, went, or was ejected (storage.h): tell or ask, once nobody is in the middle of something else.
void storage_question()
{
    if (asking() || s_saver || clock_ringing() || touch_cal_on()) return;
    using Q = storage::Question;
    switch (storage::take_question()) {
    case Q::UseSd:
        ask("SD card found", tr("Keep your stations, podcasts and settings on it? Faster saves, no audio gaps."),
            "Use SD card", "Not now", [] { net::post(storage::use_sd); });
        break;
    case Q::Restart:
        ask("SD card found", tr("It holds newer stations and podcasts. Restart to use them?"), "Restart", "Not now", [] {
            settings::flush();
            storage::flush();
            esp_restart();
        });
        break;
    case Q::Removed: ask("SD card removed", tr("Everything was saved to the internal memory."), "OK", nullptr, nullptr); break;
    case Q::Ejected: ask("SD card ejected", tr("Everything is in the internal memory: you can remove the card now."), "OK", nullptr, nullptr); break;
    case Q::None: break;
    }
}

// Screen off and nothing playing: Wi-Fi modem sleep (wifi.cpp keeps it off for the audio stream). Checked every tick,
// so a stream started while blank (Web Console, alarm) gets full Wi-Fi back within a second.
void wifi_power_save()
{
    static bool s_ps;
    const audio::State st = audio::status().state;
    const bool want = s_blank && (st == audio::State::Stopped || st == audio::State::Paused || st == audio::State::Error);
    if (want == s_ps) return;
    s_ps = want;
    esp_wifi_set_ps(want ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
}

// BOOT held for 3 s opens the touch calibration: the only way in when touch is unusable, there is no knob, and Wi-Fi is
// not set up yet. (It skips the screen lock, as a restart does.)
void boot_key_tick()
{
    static int held;
    held = bsp::boot_key() ? held + 1 : 0;
    if (held == 3) calibrate_touch();
}

void idle_tick(lv_timer_t *)
{
    boot_key_tick();
    storage_question();
    wifi_power_save();
    const uint32_t now = lv_tick_get();
    const uint32_t idle = std::min(lv_display_get_inactive_time(nullptr), now - s_last_input);
    // Nobody around for display_off_min: backlight off, over a screensaver or the playing player alike.
    if (const int off = conf().display_off_min;
        off > 0 && !s_blank && idle >= uint32_t(off) * 60000 && !busy_with_setup() && !clock_ringing()) {
        const uint32_t last = s_last_input;
        wake();  // closes a screensaver first (a PC saver's screen and timers go too)
        s_last_input = last;
        return start_saver(true);
    }
    // Nobody around for dim_min: backlight down first; the screensaver (if any) still comes at its own time.
    if (const int dim = conf().dim_min;
        dim > 0 && !s_dim && !s_blank && idle >= uint32_t(dim) * 60000 && !busy_with_setup() && (s_saver || !reading_lyrics()) && !clock_ringing()) {
        s_dim = true;
        bsp::set_brightness(app::DIM_BRIGHTNESS);  // not saved, like the blank saver
        s_dim_catcher = catcher();
    }
    if (s_saver) {
        const settings::Settings &conf = ui::conf();
        if (s_saver_for && (conf.screensaver_mode != s_saver_for->first || conf.screensaver_computer != s_saver_for->second)) {
            const uint32_t last = s_last_input;  // still idle: the new one dims and blanks on the old schedule
            wake();
            s_last_input = last;
            return screensaver_now();
        }
        if (s_blank) return;
        if (now - s_saver_cycled_at < uint32_t(conf.screensaver_cycle_s) * 1000) return;
        s_saver_cycled_at = now;
        // Weather and Tour: each city's card is followed by its radar.
        if (conf.screensaver_mode == settings::SaverMode::Weather || conf.screensaver_mode == settings::SaverMode::Tour) {
            if (page() == Page::Weather && radar_available()) return nav(Page::Radar);
            if (page() == Page::Radar) back();  // to the card, then on to what is next
        }
        if (conf.screensaver_mode == settings::SaverMode::Tour) tour_next();
        else if (conf.screensaver_mode == settings::SaverMode::Weather && conf.screensaver_cycle && weather_city_count() > 1)
            weather_show_city((weather_city() + 1) % weather_city_count(), true);
        return;
    }
    const settings::Settings &conf = ui::conf();
    if (conf.screensaver_min <= 0 || busy_with_setup() || reading_lyrics()) return;
    const audio::State st = audio::status().state;
    const bool playing = st != audio::State::Stopped && st != audio::State::Paused && st != audio::State::Error;
    if (playing && !conf.screensaver_during_playback) return;
    if (idle < uint32_t(conf.screensaver_min) * 60000) return;
    screensaver_now();
}

}  // namespace

// The configured screensaver, now (after the idle time, or asked for by GET /api/screenshot?page=saver).
void screensaver_now()
{
    if (s_saver || clock_ringing()) return;
    settings::Settings conf = settings::get();
    s_saver_for = {{conf.screensaver_mode, conf.screensaver_computer}};  // as configured, before the fallbacks below
    const audio::State st = audio::status().state;
    if ((conf.screensaver_mode == settings::SaverMode::Vu || conf.screensaver_mode == settings::SaverMode::Art || conf.screensaver_mode == settings::SaverMode::Lyrics) &&
        (st == audio::State::Stopped || st == audio::State::Paused || st == audio::State::Error))
        conf.screensaver_mode = settings::SaverMode::Clock;  // still meters / no cover say nothing: the clock instead
    if (conf.screensaver_mode == settings::SaverMode::Blank) return start_saver(true);  // stays on the page it was
    if (conf.screensaver_mode == settings::SaverMode::Computer || conf.screensaver_mode == settings::SaverMode::Nasa ||
        conf.screensaver_mode == settings::SaverMode::Vu || conf.screensaver_mode == settings::SaverMode::Art ||
        conf.screensaver_mode == settings::SaverMode::Lyrics) {
        nav(Page::Player);  // closes any open submenu; waking lands here
        lv_obj_t *scr = conf.screensaver_mode == settings::SaverMode::Nasa ? nasa_saver_open()
                        : conf.screensaver_mode == settings::SaverMode::Vu ? vu_saver_open()
                        : conf.screensaver_mode == settings::SaverMode::Art ? art_saver_open()
                        : conf.screensaver_mode == settings::SaverMode::Lyrics ? art_saver_open(true)
                                                                            : computer_saver_open(conf.screensaver_computer);
        if (!scr) return start_saver(true);  // no PSRAM to spare: blank instead
        start_saver(false);
        s_pc_screen = scr;
        lv_screen_load(scr);
        return;
    }
    nav(conf.screensaver_mode == settings::SaverMode::Clock ? Page::Clock : Page::Weather);  // closes any open submenu
    start_saver(false);
    if (conf.screensaver_mode == settings::SaverMode::Tour) {
        s_tour_step = -1;
        tour_next();
    }
}

void wake_screensaver() { wake(); }
bool screensaver_on() { return s_saver; }
bool screen_blank() { return s_blank; }

void screen_off()
{
    if (!s_saver && !clock_ringing()) start_saver(true);
}

void input_init()
{
    s_last_input = lv_tick_get();
    bsp::set_encoder_filter(filter);
    lv_timer_create(idle_tick, 1000, nullptr);
}

}  // namespace ui
