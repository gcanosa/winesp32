idf_component_register(
    SRCS "wifi_setup.cpp" "pixel_art.cpp" "theme.cpp" "ui.cpp" "input.cpp" "player.cpp" "weather.cpp" "cfg.cpp" "menus.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core media_dir weather_service board_bsp audio_engine lvgl__lvgl esp_app_format app_update esp_timer esp_driver_spi esp_driver_i2c)
