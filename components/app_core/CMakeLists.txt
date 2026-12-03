idf_component_register(
    SRCS "settings.cpp" "settings_json.cpp" "wifi.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES board_bsp espressif__cjson nvs_flash esp_wifi esp_netif esp_event esp_timer lwip)
