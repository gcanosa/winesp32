#pragma once
// Winamp 2.x UI: Player and Weather cards in a tileview (swipe left/right), cities stacked vertically inside
// Weather, PL / POD / CFG submenus, idle screensaver and encoder handling.

namespace ui {

// Builds the UI and loads it. Call once with the LVGL lock held, after settings, Wi-Fi and audio are up.
void start();
// Diagnostics screen (touch coordinates, encoder, colors, SD, heap, test stream). Call with the LVGL lock held.
void open_diagnostics();

}  // namespace ui
