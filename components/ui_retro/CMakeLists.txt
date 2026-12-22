idf_component_register(
    SRCS "wifi_setup.cpp" "pixel_art.cpp" "theme.cpp" "ui.cpp" "input.cpp" "pin_lock.cpp" "touch_cal.cpp" "player.cpp" "weather.cpp" "cfg.cpp" "menus.cpp" "eq.cpp" "news_card.cpp"
         "i18n.cpp" "countries.cpp" "clock.cpp" "clock_face.cpp" "clock_menu.cpp" "about.cpp" "splash.cpp" "savers.cpp" "radar.cpp" "lyrics.cpp" "nasa_logic.cpp" "lv_mem_psram.c"
         "fonts/font_latin_10.c" "fonts/font_latin_12.c" "fonts/font_latin_16.c" "fonts/font_latin_24.c" "fonts/font_unscii_latin_8.c" "fonts/font_unscii_latin_16.c" "fonts/font_clock_120.c" "fonts/font_cjk_12.c" "fonts/font_icons_14.c" "fonts/font_pixel_10.c" "fonts/font_pixel_12.c"
         "images/logo_splash.c" "images/logo_about.c" "images/logo_small.c"
    INCLUDE_DIRS "include"
    EMBED_FILES "images/chassis.rgb565.z"  # tools/gen_chassis.py
                "images/radar_map.bin.z"  # tools/gen_radar_map.py
                "../../assets/off_chime.pcm.z"  # tools/gen_boot_chime.py
    WHOLE_ARCHIVE  # lv_mem_psram.c: LVGL links after this lib and must still find lv_malloc_core
    PRIV_REQUIRES app_core media_dir weather_service news_service board_bsp audio_engine lvgl__lvgl espressif__libjpeg-turbo espressif__cjson esp_app_format app_update esp_timer esp_driver_spi esp_driver_i2c esp_driver_gpio nvs_flash esp_wifi)
