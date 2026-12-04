idf_component_register(
    SRCS "wifi_setup.cpp" "pixel_art.cpp" "theme.cpp" "ui.cpp" "input.cpp" "player.cpp" "weather.cpp" "cfg.cpp" "menus.cpp" "eq.cpp" "news_card.cpp"
         "i18n.cpp" "countries.cpp" "clock.cpp" "clock_face.cpp" "clock_menu.cpp"
         "fonts/font_latin_10.c" "fonts/font_latin_12.c" "fonts/font_latin_16.c" "fonts/font_unscii_latin_8.c" "fonts/font_unscii_latin_16.c" "fonts/font_clock_120.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core media_dir weather_service news_service board_bsp audio_engine lvgl__lvgl esp_app_format app_update esp_timer esp_driver_spi esp_driver_i2c)
