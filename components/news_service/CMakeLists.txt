idf_component_register(
    SRCS "news.cpp" "news_logic.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core media_dir espressif__cjson esp_timer)
