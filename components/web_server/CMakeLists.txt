idf_component_register(
    SRCS "web.cpp"
    INCLUDE_DIRS "include"
    EMBED_FILES "../../web/console.html" "../../web/console.js" "../../web/winamp.css"
    PRIV_REQUIRES app_core audio_engine media_dir weather_service news_service board_bsp esp_http_server app_update esp_app_format
                  espressif__cjson esp_timer esp_driver_spi esp_driver_i2c)
