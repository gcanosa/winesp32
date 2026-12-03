idf_component_register(
    SRCS "media.cpp" "media_logic.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core audio_engine espressif__cjson esp_timer mbedtls)
