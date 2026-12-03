#pragma once

namespace ui {

// Full-screen Wi-Fi picker: scans, lists networks by signal, asks for a password on the on-screen keyboard,
// and has a "Hidden network..." entry for SSIDs that aren't broadcast. Returns to the previous screen when
// connected (or on Close, offered once a network is saved). Call with the LVGL lock held.
void open_wifi_setup();

}  // namespace ui
