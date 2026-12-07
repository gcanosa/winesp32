# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project status

Spec: `plan/IMPLEMENTATION.md` (retro 90s desktop-player style ESP32-S3 internet radio, podcast player, weather dashboard and web console). Progress: `plan/TODO.md`; tick items there as they land. Task/core/memory plan: `plan/ARCHITECTURE.md`.

All phases (10, the News card in Phase 11, and the EQ / station search / window chrome in Phase 12) are written and build clean, none yet verified on hardware: the bring-up order is in `README.md`, open items are the "Verify on hardware" lines in `plan/TODO.md`. Components under `components/`: `board_bsp`, `app_core`, `audio_engine`, `media_dir`, `weather_service`, `news_service`, `ui_retro`, `web_server`. Boot shows a splash (`splash.cpp`, top layer) while init runs, with an arpeggio under it (`assets/boot_chime.mp3`, made by `tools/gen_boot_chime.py`, embedded in `main/`; setting `boot_chime`, Web Console System > BOOT SOUND). With `CONFIG_WINESP_BOOT_DIAGNOSTICS=y` (off by default; for a new board) it then opens the Diagnostics screen, otherwise reachable from CFG > Display; Exit goes to the Player.

The mockup is the visual reference for the LVGL port. Its JS holds logic meant to be ported as-is: `seg7()` (7-segment digits drawn as rects), `sprite()`/`ICONS` (16×16 pixel-art weather icons from layers), `wmo()` (WMO code → label/icon), encoder focus/edit behavior (mirrors LVGL groups). Navigation is a 2D tileview: horizontal swipe switches cards (Player ↔ Weather), vertical swipe switches city inside Weather. Test the mockup by serving `web/` (`python3 -m http.server`) and opening `mockup.html`.

## Hardware: LCDwiki ES3C40P (ESP32-S3-N16R8)

Pinout source: https://www.lcdwiki.com/4.0inch_ESP32-S3_Display. Things that aren't obvious from the spec:
- Onboard audio is an **ES8311 codec** (I2S with MCLK, set up over I2C) plus an SC8002B amp (the wiki says FM8002E) whose enable pin (IO1) is **active low**. The wiki pin table names the I2S data lines from the codec side: audio to the codec goes out on **IO8**, IO6 is the mic. Use `espressif/esp_codec_dev` for the codec; the standalone `espressif/es8311` component doesn't build on IDF 6.
- One I2C bus (IO15/16) is shared by touch (0x38), the codec and the expansion header. IO15/16 are **not** free GPIOs.
- LCD reset is tied to EN (no GPIO). SD is SDMMC 4-bit, not SPI. Battery ADC is IO9.
- Free GPIOs: IO2/IO3/IO14 (encoder), IO21. External stereo I2S takes IO21 + UART0 header pins IO43/IO44 (console runs on USB Serial/JTAG).
- Values marked `VERIFY` in `board_config.h` are guesses that need checking on the real board.

## Toolchain and commands

ESP-IDF **v6.1.1**, target `esp32s3`, C++17/20. The full toolchain is already installed in `../toolchain/` (shared by all ESP32 projects). Don't install ESP-IDF or tools again; ask the user before adding anything. Activate it in each shell, then use the standard `idf.py` flow:

```sh
. /Users/ethernet/coding/esp32/toolchain/activate.sh   # sets IDF_TOOLS_PATH, python, runs export.sh
idf.py set-target esp32s3      # once per fresh checkout
idf.py build
idf.py -p <PORT> flash monitor
idf.py menuconfig               # persist intended changes in sdkconfig.defaults, not sdkconfig
idf.py partition-table          # print the parsed partition table
```

Host tests: pure logic is kept free of ESP-IDF headers so it can be tested on the Mac. `tools/host_tests.sh` builds and runs them all (a new test goes in that script too). Run it after changing parser, JSON or HLS logic.

For bring-up, set the first-boot Wi-Fi network in `idf.py menuconfig` → "WinESP32". It's saved in `sdkconfig`, which is not committed.

Build gotchas:
- After adding a new component directory, run `idf.py reconfigure` once, or its headers won't be found.
- IDF builds with `-Werror=missing-field-initializers`. Some vendor `*_CONFIG()` macros (e.g. `ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG`) don't compile in C++; zero-init the struct (`= {}`) and set the fields instead.
- In LVGL 9.6 the public headers are under `managed_components/lvgl__lvgl/include/lvgl/`, not `src/`.
- Editor clangd errors about `-mlongcalls` or missing `sys/features.h` come from host clang reading xtensa flags. Only `idf.py build` output counts.

After editing `sdkconfig.defaults`, delete `sdkconfig` (or run `idf.py fullclean`) so the defaults are applied, then confirm each line appears in the regenerated `sdkconfig`; misspelled options are dropped without any warning. `dependencies.lock` pins the managed component versions; `sdkconfig`, `build/` and `managed_components/` are generated.

Dependencies (e.g. `espressif/cjson`, LVGL) come from the IDF Component Manager via `idf_component.yml`, not vendored copies. Use only ESP-IDF v6.x driver APIs (`driver/i2s_std.h`, `esp_lcd`, `gptimer`/`pcnt`, etc.); legacy drivers were removed.

## Architecture (see plan/ARCHITECTURE.md)

ESP-IDF components, each isolated:

- `main/`: `app_main`, NVS/PSRAM init, SD mount, Wi-Fi manager, LVGL loop, web server start, and the **OTA rollback validation** (`esp_ota_mark_app_valid_cancel_rollback()` only after Wi-Fi, display and core services come up).
- `components/app_core/`: settings (JSON on SD plus an NVS copy, debounced saves; `settings::get()/update()`) the Wi-Fi manager (`wifi::`; its own WPA2 AP `WINESP-SETUP` with a per-board password in NVS, shown in CFG > Wi-Fi, opens with no saved network or after `WIFI_FALLBACK_AP_S` of failures) and `timekeep::` (SNTP from `settings.ntp_server`, TZ from `settings.timezone` or, when empty, the home city's Open-Meteo `utc_offset_seconds`; alarm math in pure `time_logic.h`). Not in the original spec layout: every component needs these, and components can't include `main/`.
- `components/board_bsp/`: LCD (ST7796S over SPI, `esp_lcd`), FT6336 touch, LEDC backlight, rotary encoder, MicroSD, `PowerStatus` (External5V / Battery / charging; the board runs on 5 V only for now, so "no battery" must not show as 0%).
- `components/audio_engine/`: HTTP(S) streamer with redirects, PSRAM ring buffer, MP3/AAC decode, 10-band graphic EQ (`detail::Equalizer`, float biquads), I2S output, spectrum analyzer. Output is either the onboard ES8311 codec or external I2S (MAX98357A / PCM5102A), chosen by `app::AudioOutput` with two pin sets in `board_config.h`, not separate code paths. HLS-TS radios are demuxed by `detail::TsAudio` (pure, host-tested) and decoded as ADTS: Espressif's TS decoder errored on every frame of Power POP and the BBC streams. The decoder's reported format is followed mid-stream (HLS ads switch rate: `format changed` in the log). HLS playlist reloads and segments share one keep-alive connection (`hls_get`): a TLS handshake per segment stalled the UI. Request/redirect buffers are 4 KB (ad-tracking redirects run to 2 KB: `Out of buffer`).
- `components/media_dir/`: iTunes / Podcast Index / Fyyd clients, radio-browser.info station search, RSS parser, persistence of stations, favorites and resume positions. Playlists (`playlists.json`, items = stream URL or card-relative file) play through that same Music mode: a stream entry is `url<TAB>name` in `tracks()` (`entry_stream_url`, `track_title`). Music mode: card folders (`list_folder`, natural order in pure `media_logic`) played as `file:/sdcard/...` URLs, which `audio_engine` reads like an HTTP file (seek, pause in any format, ID3 title); the end of a track starts the next in its folder. FATFS API encoding is UTF-8 for accented names.
- `components/weather_service/`: IP geolocation, Open-Meteo geocoding and forecast, 4-city cache; `rates::` exchange rates for the Ticker clock face (Frankfurter EUR/USD, dolarapi.com + argentinadatos.com USD/ARS, no keys), fetched only while that face is in use.
- `components/news_service/`: user RSS / Atom feeds merged into one headline list sorted by publication date; dedupe rules follow the botIAask RSS fetcher (`news_logic.h`). Feed text is untrusted: the Web Console only links `http(s)` URLs.
- `components/ui_retro/`: all LVGL screens, idle screensaver, encoder binding. The splash and About logos are zlib-packed by `tools/gen_logo.py` and unpacked into PSRAM by `inflate_psram()` (`theme.cpp`, ROM tinfl) on first use. Every window background is the metallic chassis texture `images/chassis.rgb565.z`, zlib, unpacked into PSRAM on first use (`tools/gen_chassis.py`, embedded with EMBED_FILES, drawn as `bg_image_src` in `window()`); regenerate it after changing the look. UI text goes through `ui::tr()` (`i18n.cpp`, English text is the key; widget helpers translate for you, `lv_label_set_text` doesn't); add new strings to every language table there and to `web/console.js` `LANG`. Flags and country names: `countries.cpp`, regenerate with `tools/gen_flags.py`. Navigation is an `lv_tileview` grid: columns are cards (Player, Weather, News, Clock), rows are pages within a card (cities). LVGL's Montserrat/Unscii are ASCII-only; `ui::init_fonts()` gives them `font_latin_*` fallbacks (Latin, Cyrillic; Greek only in the unscii ones), which end in `font_cjk_12` (Fusion Pixel 12 px, SIL OFL in `fonts/fusion-pixel/`: common Chinese, Japanese, Korean, Greek; ~310 KB, the first thing to drop if flash runs short). Regenerate with `tools/gen_fonts.sh` (needs node, downloads Fusion Pixel once). The code rain saver draws mirrored half-width katakana from `font_cjk_12`. Clock card: seven skins drawn by hand in `clock_face.cpp` (`font_clock_120` holds only `-0-9:`; the ticker uses the 5x7 LED font in `pixel_art`, `art::led_text()` folds text to it; Ticker is skipped while there are no news feeds), alarm engine and ring overlay in `clock.cpp`, Alarms/Timer/Setup menu in `clock_menu.cpp`. PC screensavers (maze, pipes, stars, code rain) and the NASA Image of the Day slideshow (feed and no-repeat shuffle in pure `nasa_logic.h`; progressive JPEGs need `espressif/libjpeg-turbo`) in `savers.cpp`, on their own screen with a PSRAM canvas. The VU saver (also `savers.cpp`) reuses the Player's `spectrum()` widget full screen, no canvas. The Cover art saver (`cover::` in `savers.cpp`, SHOW > ART) looks up what plays on the iTunes Search API (`media::cover_url`, pure parts in `media_logic`: a result only counts when its artist/show name is in the search term), decodes the JPEG on the net task with the NASA decoder (`nasa::decode` also returns the average color) and shows it as an `lv_image` beside a panel tinted from that color; a card file first uses its own picture (MP3 ID3 `APIC`, `audio::embedded_picture`, pure `id3v2_picture`; else cover/folder/front .jpg/.png in its folder) with no download; nothing playing falls back to the Clock. The Player's scope trace runs under the text (bottom right) with no background, in the cover's accent color: drawn into a small A8 buffer (`logo::wave_alpha`) and blended as one recolored `lv_image`, invalidating only the rows it covers (drawing it as rectangles cost 3x the CPU). Screen lock: `pin_lock.cpp`, a 4-digit keypad (`settings.screen_lock` + `screen_pin`) that a tap or the knob on a screensaver must pass (`wake_tap()` in `input.cpp`; the Web Console, alarms and the display-off timer call `wake()` and skip it); the web API sends the PIN only as `****`. LV_SYMBOL_* glyphs don't exist in the Unscii font (`FONT_MONO`): use the `MONO_*` marks in `ui_internal.h`.
- `components/web_server/`: `esp_http_server` REST API, `POST /api/ota`, `POST /api/music?path=&name=` (admin: a music file onto the card, via a `.part` file; path rules in pure `media_logic` `music_upload_path`). The Web Console (`web/console.html`, `console.js`, `retro.css`) is embedded in the firmware (page, script and style gzipped at build time by `web_server/CMakeLists.txt` and sent with `Content-Encoding: gzip`; `EMBED_FILES` for the rest, with `manifest.webmanifest` and `icon-192.png` so it can be added to a home screen / installed as a window; no service worker, since that needs HTTPS), so an OTA update ships the matching page; status is polled, slow calls answer from the net task via async requests.

Cross-cutting rules:

- cJSON allocates from PSRAM (`cJSON_InitHooks` in `app_main`): with `SPIRAM_MALLOC_ALWAYSINTERNAL=128` its 64-byte nodes all went to internal RAM, and one station search (1600 nodes) drained it while a stream played (Wi-Fi/TLS allocations failed). Never parse big JSON into internal RAM.
- **All** GPIOs, buses, audio settings, API endpoints and tunables live in `include/board_config.h` (namespace `board`) and `include/app_config.h` (namespace `app`), as `inline constexpr` values. The top-level `CMakeLists.txt` puts `include/` on every component's include path. Never hard-code a pin or a URL in component code.
- Core pinning: Core 0 runs Wi-Fi, HTTP, web, weather and LVGL; Core 1 runs audio decode and I2S only (LVGL drawing on core 1 starved the I2S DMA: a cut on every screen switch). Large buffers (audio ring, RSS/JSON, weather cache, web buffers, LVGL assets) go in PSRAM; keep internal SRAM for DMA and the real-time audio path.
- Persistence (`storage.h`): data files (stations, podcasts, resume) go to the SD card while one is in use, else LittleFS; settings always to NVS plus `settings.json` on the card. The card is optional and hot-pluggable (polled, no card-detect pin): Eject or a pull-out moves everything to internal flash from RAM, an inserted card is used again or offered ("Use SD card"); NVS `data_home` says which side is newest. Internal copies are written only while nothing plays (flash writes stall both cores). Wi-Fi credentials live only in esp_wifi's NVS storage (never in the JSON on the removable card).
- OTA: stop audio and suspend non-essential tasks before writing flash. Partition table is 16 MB with two 4.5 MB OTA slots, `nvs`, `otadata` and a ~4 MB LittleFS `storage` partition (data files when there is no SD card).
- ESP32-S3 has no Bluetooth Classic, so A2DP is out of scope.

## Visual design rules (LVGL and Web Console)

Strict retro 90s desktop-player look, no generic modern dark cards. Exact color tokens, bevel rules and `480 × 320` layout dimensions are in spec §4; use those values verbatim. Key tokens: chassis `#29293D`/`#1E1E2E`, sunken panels `#0A0A12`, phosphor green `#00FF41`, amber `#FFB000`. Raised bevel: top/left `#5A5A7A`, bottom/right `#101018`; sunken bevel is the reverse. Window chrome (Phase 12, same in `retro.css` and `ui_internal.h`): buttons and knobs have a black `#06060A` edge around a steel gradient with a `#7A7AA0` / `#191926` inner bevel, title bars have gold ridges (`#C8A850` / `#3A301C`) either side of the title, every screen gets a window frame (`Bevel::Window`).
