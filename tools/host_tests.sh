#!/bin/sh
# Builds and runs every host test (pure logic, no ESP-IDF). Run from anywhere after one `idf.py build` fetched cJSON.
set -e
cd "$(dirname "$0")/.."
OUT=$(mktemp -d)
CXX="c++ -std=c++20 -Wall -Wextra -Werror -Iinclude -Imanaged_components/espressif__cjson/cJSON"
cc -c managed_components/espressif__cjson/cJSON/cJSON.c -o "$OUT/cJSON.o"
$CXX -Icomponents/app_core/include components/app_core/test/settings_json_test.cpp components/app_core/settings_json.cpp "$OUT/cJSON.o" -o "$OUT/settings"; "$OUT/settings"
$CXX -Icomponents/app_core/include components/app_core/test/time_logic_test.cpp -o "$OUT/time"; "$OUT/time"
$CXX -Icomponents/board_bsp/include components/board_bsp/test/touch_logic_test.cpp -o "$OUT/touch"; "$OUT/touch"
$CXX -Icomponents/audio_engine components/audio_engine/test/audio_logic_test.cpp components/audio_engine/audio_logic.cpp -o "$OUT/audio"; "$OUT/audio"
$CXX -Icomponents/app_core/include -Icomponents/media_dir -Icomponents/media_dir/include components/media_dir/test/media_logic_test.cpp components/media_dir/media_logic.cpp components/app_core/xml.cpp "$OUT/cJSON.o" -o "$OUT/media"; "$OUT/media"
$CXX -Icomponents/weather_service -Icomponents/weather_service/include components/weather_service/test/weather_logic_test.cpp components/weather_service/weather_logic.cpp "$OUT/cJSON.o" -o "$OUT/weather"; "$OUT/weather"
$CXX -Icomponents/weather_service components/weather_service/test/rates_logic_test.cpp components/weather_service/rates_logic.cpp "$OUT/cJSON.o" -o "$OUT/rates"; "$OUT/rates"
$CXX -Icomponents/app_core/include -Icomponents/news_service -Icomponents/news_service/include components/news_service/test/news_logic_test.cpp components/news_service/news_logic.cpp components/app_core/xml.cpp "$OUT/cJSON.o" -o "$OUT/news"; "$OUT/news"
$CXX -Icomponents/ui_retro components/ui_retro/test/pixel_art_test.cpp components/ui_retro/pixel_art.cpp -o "$OUT/pixel_art"; "$OUT/pixel_art"
$CXX -Icomponents/ui_retro components/ui_retro/test/maze_logic_test.cpp -o "$OUT/maze"; "$OUT/maze"
$CXX -Icomponents/ui_retro components/ui_retro/test/logo_logic_test.cpp components/ui_retro/pixel_art.cpp -o "$OUT/logo"; "$OUT/logo"
$CXX -Icomponents/app_core/include -Icomponents/ui_retro components/ui_retro/test/nasa_logic_test.cpp components/ui_retro/nasa_logic.cpp components/app_core/xml.cpp -o "$OUT/nasa"; "$OUT/nasa"
$CXX -Icomponents/ui_retro components/ui_retro/test/radar_logic_test.cpp "$OUT/cJSON.o" -o "$OUT/radar"; "$OUT/radar"
$CXX -Icomponents/web_server components/web_server/test/update_logic_test.cpp -o "$OUT/update"; "$OUT/update"
$CXX -Icomponents/ui_retro components/ui_retro/test/i18n_test.cpp components/ui_retro/i18n.cpp components/ui_retro/countries.cpp -o "$OUT/i18n"; "$OUT/i18n"
rm -rf "$OUT"
echo "all host tests passed"
