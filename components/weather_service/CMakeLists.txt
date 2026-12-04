idf_component_register(
    SRCS "weather.cpp" "weather_logic.cpp" "rates.cpp" "rates_logic.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core espressif__cjson esp_timer)
