idf_component_register(
    SRCS "bsp.cpp" "encoder.cpp" "storage.cpp" "power.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lvgl__lvgl esp_driver_i2c
    PRIV_REQUIRES esp_lcd esp_driver_spi esp_driver_ledc esp_driver_pcnt esp_driver_gpio esp_driver_sdmmc fatfs esp_adc nvs_flash
                  espressif__esp_lvgl_port espressif__esp_lcd_st7796 espressif__esp_lcd_touch_ft5x06)
