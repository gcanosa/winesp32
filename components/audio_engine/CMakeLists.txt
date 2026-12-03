idf_component_register(
    SRCS "audio.cpp" "audio_logic.cpp" "output.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core board_bsp esp_http_client mbedtls esp_driver_i2s esp_driver_gpio esp_driver_spi esp_driver_i2c
                  espressif__esp_audio_codec espressif__esp_codec_dev)
