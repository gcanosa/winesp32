#pragma once
#include <cstdint>
#include <functional>
// Retro UI: Player and Weather cards in a tileview (swipe left/right), cities stacked vertically inside
// Weather, PL / POD / CFG submenus, idle screensaver and encoder handling.

namespace ui {

// Boot splash on the top layer: badge, name, version and a progress bar. Show it once settings are loaded, advance it
// between init steps (percent), and start() fills it; it slides away by itself after app::SPLASH_MIN_MS. Lock held.
void splash_show();
void splash_progress(int percent);
void splash_hold(uint32_t ms);  // keep the splash up at least this much longer (the boot chime, so no meter moves behind it)
// Builds the UI and loads it. Call once with the LVGL lock held, after settings, Wi-Fi and audio are up.
void start();
// Diagnostics screen (touch coordinates, encoder, colors, SD, heap, test stream). Call with the LVGL lock held.
void open_diagnostics();
// Touch calibration: four crosses to tap, then a Keep button to hit; without it the old calibration comes back. Any task.
void calibrate_touch();
// Sleep timer: power off (music stops, board in deep sleep) after this many seconds; 0 cancels. Any task.
void sleep_in(int seconds);
int sleep_left();  // seconds, -1 when no timer runs
bool screen_blank();  // the backlight is off and nothing is drawn. Any task.
// Picture of the screen, for GET /api/screenshot. From any task except LVGL's (it waits for it). `page`, if set, is shown
// first and given `settle_ms` to draw: player, weather, news, clock, pl, eq, pod, cfg, about, or saver (the configured
// screensaver). The screen is rendered into PSRAM and handed to `row` (RGB565, top to bottom; false stops), then freed.
bool screenshot(const char *page, int settle_ms, const std::function<bool(const uint16_t *pixels, int width)> &row);

}  // namespace ui
