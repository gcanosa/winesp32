idf_component_register(
    SRCS "news.cpp" "news_logic.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_core espressif__cjson esp_timer)
