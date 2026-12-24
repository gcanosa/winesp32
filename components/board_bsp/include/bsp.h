#pragma once
// Board support for the ES3C40P: display + LVGL, touch, backlight, rotary encoder, MicroSD, power telemetry.
// Pins come from board_config.h; nothing here is board-specific beyond that.

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lvgl.h"
#include "touch_logic.h"

namespace bsp {

enum class PowerSource { External5V, Battery };
struct PowerStatus {
    PowerSource source;
    bool is_charging;      // always false on this board: the charger status pin is not wired
    int battery_percent;   // -1 when running on external 5 V
    float battery_voltage; // measured at the BAT pin (through the divider), for diagnostics
};

// Brings up I2C, LCD, LVGL (task on core 1), touch, backlight and encoder; mounts SD (a missing card is not an error).
esp_err_t init();

i2c_master_bus_handle_t i2c_bus();  // shared with the audio codec
lv_display_t *display();
lv_indev_t *touch();                 // nullptr when the controller didn't answer
// Touch calibration (the UI's touch_cal.cpp), under the LVGL lock. set_touch_map() applies at once; save_touch_map() keeps
// the current one in NVS, so it stays with the board and not with the SD card.
TouchPoint touch_raw();              // the last contact as the controller reported it
TouchMap touch_map();
void set_touch_map(const TouchMap &map);
esp_err_t save_touch_map();
bool boot_key();                     // the BOOT key is held down
lv_indev_t *encoder();               // LV_INDEV_TYPE_ENCODER: attach a group with lv_indev_set_group()
// Lets the UI see encoder input before LVGL does (e.g. rotation = volume on the player). Runs in the LVGL task on
// every read with the detent steps and the debounced switch state; what it leaves in them goes on to LVGL.
using EncoderFilter = void (*)(int &steps, bool &pressed);
void set_encoder_filter(EncoderFilter filter);

void set_brightness(int level);      // the user's 0..100; 0 is app::MIN_BACKLIGHT, never dark
void set_backlight(int percent);     // as is: 0 = off
int backlight();

// "Power off": panel, backlight and amp off (held), then deep sleep (a few tens of uA for the chip) until the knob is
// pressed, the BOOT key is pressed or the screen is tapped. Wake = a normal boot. Callers stop audio and save first.
[[noreturn]] void deep_sleep();
bool woke_from_sleep();              // this boot is a wake from deep_sleep()

bool sd_mounted();
// Card size and free space in bytes; false without a card. Can take a moment on a big FAT32 card: call it rarely.
bool sd_usage(uint64_t &total, uint64_t &free);
// No card-detect pin on this board: storage:: polls. Mount / unmount at /sdcard, the mounted card still answering
// (false once pulled out), its CID serial number (tells cards apart). Callers serialize them (storage's lock).
bool sd_mount();
void sd_unmount();
// Erases the mounted card and makes a fresh FAT filesystem on it (FAT32 for big cards); false if it failed. Seconds to a
// couple of minutes: storage::format_sd() runs it, with everything else moved out of the way first.
bool sd_format();
bool sd_present();
uint32_t sd_serial();
PowerStatus power_status();

// LVGL is not thread-safe. Any task other than the LVGL task must hold this lock while touching LVGL objects.
bool lock(uint32_t timeout_ms = 0);  // 0 = wait forever
void unlock();

}  // namespace bsp
