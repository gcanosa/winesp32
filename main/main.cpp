// Boot sequence + bring-up diagnostics screen (verify each peripheral by eye).
// The real UI (ui_winamp) replaces this screen in Phase 6.
#include "app_config.h"
#include "audio.h"
#include "board_config.h"
#include "bsp.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "nvs_flash.h"
#include "settings.h"
#include "wifi.h"
#include "wifi_setup.h"

static const char *TAG = "main";

namespace {
lv_obj_t *s_info;

// Corner markers check orientation: "TL" must appear top-left, etc. Tapping prints the point; it should land on your finger.
void build_bringup_screen()
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x29293D), 0);
    lv_obj_set_style_text_color(scr, lv_color_hex(0x00FF41), 0);

    const char *corners[] = {"TL", "TR", "BL", "BR"};
    const lv_align_t aligns[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT, LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *label = lv_label_create(scr);
        lv_label_set_text(label, corners[i]);
        lv_obj_align(label, aligns[i], 0, 0);
    }

    // Red / green / blue swatches check RGB vs BGR order and color inversion.
    const uint32_t rgb[] = {0xFF0000, 0x00FF00, 0x0000FF};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *sw = lv_obj_create(scr);
        lv_obj_set_size(sw, 60, 30);
        lv_obj_set_style_bg_color(sw, lv_color_hex(rgb[i]), 0);
        lv_obj_set_style_border_width(sw, 0, 0);
        lv_obj_align(sw, LV_ALIGN_TOP_MID, (i - 1) * 70, 24);
    }

    s_info = lv_label_create(scr);
    lv_obj_set_width(s_info, 336);
    lv_obj_align(s_info, LV_ALIGN_LEFT_MID, 16, 0);

    // Encoder: rotate adjusts this slider (brightness) because the group is in edit mode; touch can drag it too.
    lv_obj_t *slider = lv_slider_create(scr);
    lv_obj_set_width(slider, 360);
    lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_slider_set_range(slider, 5, 100);
    lv_slider_set_value(slider, settings::get().brightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(slider, [](lv_event_t *e) {
        const int v = lv_slider_get_value(static_cast<lv_obj_t *>(lv_event_get_target(e)));
        bsp::set_brightness(v);
        settings::update([v](settings::Settings &s) { s.brightness = v; });  // saved ~2 s after the last change
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    // Right column, touch only (the encoder keeps driving the slider).
    lv_obj_t *wifi_btn = lv_button_create(scr);
    lv_obj_set_width(wifi_btn, 100);
    lv_obj_align(wifi_btn, LV_ALIGN_RIGHT_MID, -10, -30);
    lv_label_set_text(lv_label_create(wifi_btn), LV_SYMBOL_WIFI " Wi-Fi");
    lv_obj_add_event_cb(wifi_btn, [](lv_event_t *) { ui::open_wifi_setup(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *play_btn = lv_button_create(scr);
    lv_obj_set_width(play_btn, 100);
    lv_obj_align(play_btn, LV_ALIGN_RIGHT_MID, -10, 20);
    lv_label_set_text(lv_label_create(play_btn), LV_SYMBOL_PLAY " / " LV_SYMBOL_STOP);
    lv_obj_add_event_cb(play_btn, [](lv_event_t *) {
        const audio::State st = audio::status().state;
        if (st == audio::State::Stopped || st == audio::State::Error) audio::play(app::TEST_STREAM_URL);
        else audio::stop();
    }, LV_EVENT_CLICKED, nullptr);

    lv_group_t *g = lv_group_create();
    lv_group_add_obj(g, slider);
    lv_group_set_editing(g, true);
    if (bsp::encoder()) lv_indev_set_group(bsp::encoder(), g);

    lv_timer_create([](lv_timer_t *) {
        lv_point_t p = {-1, -1};
        if (bsp::touch() && lv_indev_get_state(bsp::touch()) == LV_INDEV_STATE_PRESSED) lv_indev_get_point(bsp::touch(), &p);
        const bsp::PowerStatus pw = bsp::power_status();
        const bool pressed = bsp::encoder() && lv_indev_get_state(bsp::encoder()) == LV_INDEV_STATE_PRESSED;
        const wifi::Status w = wifi::status();
        const char *wstate = w.state == wifi::State::Connected ? "connected" : w.state == wifi::State::SetupAP ? "setup AP" : "connecting";
        static const char *const states[] = {"stopped", "connecting", "buffering", "playing", "paused", "reconnecting", "ERROR"};
        const audio::Status a = audio::status();
        const audio::Levels lv = audio::levels();
        lv_label_set_text_fmt(s_info,
                              "AUDIO   %s %s %dk %d Hz  buf %d%%  VU %d/%d\n        %s\n"
                              "WIFI    %s %s  %s  %d dBm\nTOUCH   %d, %d\nENCODER %s  (brightness %d%%)\nSD      %s\n"
                              "POWER   %s, BAT pin %.2f V\nHEAP    %u KB int, %u KB PSRAM",
                              states[int(a.state)], a.codec, a.bitrate_kbps, a.sample_rate, a.buffer_percent, lv.vu_left,
                              lv.vu_right, a.state == audio::State::Error ? a.error.c_str() : a.title.c_str(),
                              wstate, w.ssid.c_str(), w.ip.c_str(), w.rssi,
                              int(p.x), int(p.y), pressed ? "PRESSED" : "released", bsp::brightness(),
                              bsp::sd_mounted() ? "mounted at /sdcard" : "not mounted",
                              pw.source == bsp::PowerSource::External5V ? "EXT 5V" : "BATTERY", double(pw.battery_voltage),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    }, 200, nullptr);
}
// After an OTA update the new image boots in PENDING_VERIFY. Keep it only if the core services come up;
// otherwise roll back to the previous slot. (A crash before this point also rolls back: the bootloader
// treats a reboot of an unverified image as a failure.)
void validate_ota()
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK || state != ESP_OTA_IMG_PENDING_VERIFY) return;
    const bool ok = wifi::status().state == wifi::State::SetupAP || wifi::wait_connected(app::OTA_VALIDATE_TIMEOUT_S * 1000);
    if (ok) {
        ESP_LOGI(TAG, "new firmware passed self-test, rollback cancelled");
        esp_ota_mark_app_valid_cancel_rollback();
    } else {
        ESP_LOGE(TAG, "new firmware could not reach Wi-Fi in %d s, rolling back", app::OTA_VALIDATE_TIMEOUT_S);
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
}
}  // namespace

extern "C" void app_main()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "%s booting from %s", app::DEVICE_NAME, esp_ota_get_running_partition()->label);

    ESP_ERROR_CHECK(bsp::init());  // display, touch, encoder, SD
    settings::init();               // after SD mount
    ESP_ERROR_CHECK(wifi::init());
    ESP_ERROR_CHECK(audio::init());
    if (bsp::lock()) {
        build_bringup_screen();
        if (!wifi::has_saved_network()) ui::open_wifi_setup();  // first boot: pick a network on screen
        bsp::unlock();
    }
    bsp::set_brightness(settings::get().brightness);  // backlight on only once there is something to show
    validate_ota();
}
