cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# board_config.h / app_config.h are visible to every component.
idf_build_set_property(INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include" APPEND)
project(winesp32)

# Everything is built for size (it runs from PSRAM through a 32 KB cache), what draws and what handles sound for speed.
foreach(component lvgl__lvgl espressif__esp_lvgl_port espressif__libjpeg-turbo ui_retro audio_engine)
    idf_component_get_property(lib ${component} COMPONENT_LIB)
    get_target_property(type ${lib} TYPE)
    if(NOT type STREQUAL "INTERFACE_LIBRARY")
        target_compile_options(${lib} PRIVATE -O2)
    endif()
endforeach()
