#pragma once
// Retro UI: Player and Weather cards in a tileview (swipe left/right), cities stacked vertically inside
// Weather, PL / POD / CFG submenus, idle screensaver and encoder handling.

namespace ui {

// Boot splash on the top layer: badge, name, version and a progress bar. Show it once settings are loaded, advance it
// between init steps (percent), and start() fills it; it slides away by itself after app::SPLASH_MIN_MS. Lock held.
void splash_show();
void splash_progress(int percent);
// Builds the UI and loads it. Call once with the LVGL lock held, after settings, Wi-Fi and audio are up.
void start();
// Diagnostics screen (touch coordinates, encoder, colors, SD, heap, test stream). Call with the LVGL lock held.
void open_diagnostics();

}  // namespace ui
