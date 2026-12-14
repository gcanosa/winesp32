idf_component_register(
    SRCS "web.cpp"
    INCLUDE_DIRS "include"
    EMBED_FILES "../../web/manifest.webmanifest" "../../web/icon-192.png" "../../docs/logo.png"
    PRIV_REQUIRES ui_retro app_core audio_engine media_dir weather_service news_service board_bsp esp_http_server app_update esp_app_format esp_https_ota esp_http_client mbedtls nvs_flash
                  espressif__cjson esp_timer esp_driver_spi esp_driver_i2c)

# The page, script and style go in gzipped (102 KB -> 31 KB) and are sent with Content-Encoding: gzip.
foreach(name console.html console.js retro.css lyrics.html)
    set(src ${CMAKE_CURRENT_SOURCE_DIR}/../../web/${name})
    set(gz ${CMAKE_CURRENT_BINARY_DIR}/${name}.gz)
    add_custom_command(OUTPUT ${gz}
        COMMAND ${python} -c "import gzip,sys; open(sys.argv[2],'wb').write(gzip.compress(open(sys.argv[1],'rb').read(),9,mtime=0))" ${src} ${gz}
        DEPENDS ${src} VERBATIM)
    list(APPEND web_gz ${gz})
endforeach()
add_custom_target(web_gz DEPENDS ${web_gz})
foreach(gz ${web_gz})
    target_add_binary_data(${COMPONENT_LIB} ${gz} BINARY DEPENDS web_gz)
endforeach()
