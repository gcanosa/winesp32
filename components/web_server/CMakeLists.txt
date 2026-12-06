idf_component_register(
    SRCS "web.cpp"
    INCLUDE_DIRS "include"
    EMBED_FILES "../../web/console.html" "../../web/console.js" "../../web/retro.css" "../../web/manifest.webmanifest" "../../web/icon-192.png"
    PRIV_REQUIRES ui_retro app_core audio_engine media_dir weather_service news_service board_bsp esp_http_server app_update esp_app_format esp_https_ota esp_http_client mbedtls nvs_flash
                  espressif__cjson esp_timer esp_driver_spi esp_driver_i2c)
