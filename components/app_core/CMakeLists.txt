idf_component_register(
    SRCS "settings.cpp" "settings_json.cpp" "wifi.cpp" "net.cpp" "storage.cpp" "xml.cpp" "timekeep.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES board_bsp espressif__cjson nvs_flash esp_wifi esp_netif esp_event esp_timer lwip esp_http_client
                  mbedtls joltwallet__littlefs esp_driver_spi esp_driver_i2c)
