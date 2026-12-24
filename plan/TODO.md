# Implementation TODO

Tracks progress against `plan/IMPLEMENTATION.md`. Tick items as they land; add notes inline.

## Board facts (resolved)
- Board is the LCDwiki **ES3C40P** (https://www.lcdwiki.com/4.0inch_ESP32-S3_Display). Pins are in `include/board_config.h`.
- Audio: ES8311 codec on I2S (MCLK IO4, data to codec IO8, mic IO6) + SC8002B amp (schematic; wiki says FM8002E; enable IO1, active low). The codec is set up over I2C (IO15/16, shared with touch).
- Encoder: CLK IO2, DT IO3, SW IO14. External stereo I2S option: IO21 + UART0 header pins IO43/IO44.
- Decoder: `espressif/esp_audio_codec`. ES8311 driver: `espressif/esp_codec_dev` (the standalone `es8311` component doesn't build on IDF 6).

## Open questions / verify on hardware
- [ ] SD data-line order D0..D3 (IO39/41/48/47 listed without mapping); fall back to 1-bit if 4-bit fails.
- [x] ES8311 I2C address 0x18 (chip ID 0x8311 read back 2026-12-05).
- [ ] Battery divider ratio (2.0 assumed).
- [x] LCD orientation/mirror/inversion/BGR flags (MIRROR_Y flipped, checked 2026-12-04).
- [x] Touch axis flags: swap_xy + mirror_y (corner test 2026-12-05).
- [x] 7-segment and UI fonts for LVGL: segments drawn as rects (`ui::seg7`), Montserrat + Unscii built-in fonts.

## Phase 1: Visual prototype (`web/`)
- [x] Shared retro theme `web/retro.css` (tokens, bevels, buttons, sliders, lists, pills), reused later by the Web Console
- [x] Main Player screen (title bar, LCD + spectrum, info + sliders, transport, playlist preview)
- [x] `PL` submenu (Favorites / Stations / Saved Podcasts tabs)
- [x] `POD` submenu (search, on-screen keyboard, results, episodes with resume)
- [x] `CFG` submenu (Wi-Fi / Audio / Display / Weather / System tabs)
- [x] Weather Dashboard (4 cities, pixel weather icons, 7-seg temp, forecast strip)
- [x] 2D navigation: horizontal swipe = card (Player ↔ Weather), vertical swipe = city (spec §3.4/§4.3 updated)
- [x] Idle screensaver logic, rotary encoder simulation, Wi-Fi + power status icons
- [x] User sign-off on the look (approved implicitly; user moved on to Phase 2 after the 2D-navigation change)

## Phase 2: Project skeleton and planning docs
- [x] `plan/ARCHITECTURE.md`: FreeRTOS task table (core, priority, stack), SRAM vs PSRAM allocation plan
- [x] Top-level `CMakeLists.txt`, `main/CMakeLists.txt`, `main/idf_component.yml` (LVGL, cJSON, LittleFS, codec)
- [x] `partitions.csv` (16 MB: nvs, otadata, ota_0/ota_1 4.5 MB each, storage LittleFS ~4 MB)
- [x] `sdkconfig.defaults` (240 MHz, octal PSRAM 8 MB, 16 MB flash, rollback, HTTP server, LVGL)
- [x] `include/board_config.h` and `include/app_config.h`
- [x] Skeleton builds clean with `idf.py build` (all managed components compile on IDF 6.1.1). Component dirs get created as each phase starts.

## Phase 3: `board_bsp` bring-up
Code written and builds clean; each item still needs checking on the board with the bring-up screen in `main.cpp`.
- [ ] SPI LCD (ST7796S) via `esp_lcd` + `esp_lvgl_port` (2 × 40-line DMA buffers): check corner labels TL/TR/BL/BR and R/G/B swatches
- [ ] FT6336 touch + LVGL pointer: tapped coordinates must match the finger position
- [ ] LEDC backlight 0–100 % (20 kHz PWM): slider changes brightness
- [ ] Rotary encoder (PCNT 4x quadrature + debounced switch) + LVGL encoder indev: rotating moves the slider one step per click
- [ ] MicroSD (SDMMC 4-bit, auto-fallback to 1-bit): "mounted at /sdcard" with a card inserted
- [ ] `PowerStatus`: shows EXT 5V; BAT pin voltage is logged for later divider calibration

## Phase 4: Core services (`components/app_core`)
Builds clean; hardware check pending.
- [x] Wi-Fi manager: STA with exponential-backoff reconnect, scan, hostname `winesp`, SNTP. Open setup AP `WINESP-SETUP` when no network is saved. First-boot credentials come from menuconfig ("WinESP32" menu).
- [x] Settings: one struct ↔ JSON (`/sdcard/winesp/settings.json`), with an NVS copy as fallback. Saves are debounced 2 s in their own task. Wi-Fi credentials stay in esp_wifi's own NVS storage, not in the JSON. Host test: `components/app_core/test/settings_json_test.cpp` (passing).
- [x] OTA rollback validation in `app_main`: keep the new image only if Wi-Fi connects within 60 s (or the setup AP is up); otherwise roll back.
- [x] On-device Wi-Fi setup screen (`components/ui_retro/wifi_setup.cpp`): scan list sorted by signal, password on the on-screen keyboard, "Hidden network..." for typed SSIDs, clear failure messages (wrong password / not found / no answer). Opens automatically on first boot; Wi-Fi button on the bring-up screen. Phase 6 restyles it into CFG → Wi-Fi.
- [ ] Verify on hardware: setup screen scan/pick/password/hidden flow, connects, reconnects after router reboot, the settings file appears on SD, brightness survives a reboot.

## Phase 5: `audio_engine`
Builds clean; pure logic host-tested (`components/audio_engine/test/audio_logic_test.cpp`), ICY demux checked on a real SomaFM capture. Hardware check pending.
- [x] HTTP/HTTPS streamer (cert bundle) with 301/302/303/307/308 redirects, .m3u/.pls playlists, ICY metadata (StreamTitle, icy-name, icy-br)
- [x] PSRAM ring buffer, reconnect with backoff (files resume with `Range`), states Connecting/Buffering/Playing/Paused/Reconnecting/Error/Stopped
- [x] MP3, AAC/HE-AAC (AAC+), M4A, OGG via `esp_audio_simple_dec`
- [x] I2S output: onboard ES8311 (+FM8002E enable) or external I2S pins, rate retune per track, stereo or mono downmix, software volume, amp off when idle
- [x] Spectrum (16 log bands, Goertzel) + VU levels
- [x] Seek and resume positions for MP3/AAC files (byte offset from bitrate, skips ID3 tags)
- [ ] Verify on hardware: bring-up Play button plays SomaFM through the speaker, title shows, no dropouts over 10 min, volume, external I2S pins
- Limits (for later if needed): M4A/OGG files can't seek or resume (decoder needs the stream from the start); VBR MP3 seeks are approximate; ring size change applies after reboot.

## Phase 6: `ui_retro` (port mockup to LVGL)
Builds clean; `pixel_art` (seg7, sprites, WMO table) host-tested (`components/ui_retro/test/pixel_art_test.cpp`). Hardware check pending.
- [x] Theme from `retro.css` tokens (`theme.cpp`): bevels drawn per object, buttons, pills, sliders, lists, 7-segment readouts, pixel sprites, spectrum with peak caps, title bar with Wi-Fi / power mini icons
- [x] Main Player: state, elapsed time, spectrum, marquee, readouts, VOL/BRI, transport, station preview list
- [x] PL (built-in stations), POD (placeholder), CFG (Wi-Fi / Audio / Display / Weather / System tabs, auto-saved), Diagnostics (old bring-up screen; opens at boot while `CONFIG_WINESP_BOOT_DIAGNOSTICS=y`)
- [x] Weather: vertical tileview of cities inside the second column, placeholders until Phase 8 calls `ui::set_weather()`
- [x] Encoder (`input.cpp`, via `bsp::set_encoder_filter`): Player rotate = volume or station dial, press = play/pause, long = PL; Weather rotate = city; menus use LVGL groups, long press = back
- [x] Screensaver: Weather after N idle minutes (setting), optional during playback, cycles cities every 20 s, first touch only wakes
- [x] Wi-Fi setup restyled with the theme; reachable from CFG → Wi-Fi
- [ ] Verify on hardware: layout vs mockup at 480×320, fonts readable, swipes (cards and cities), encoder routing, screensaver wake, frame rate with the spectrum running while audio plays

## Phase 6b: HLS (.m3u8) streams (`audio_engine`)
Builds clean; parser host-tested and checked against live iHeart (packed AAC) and Radio France FIP (MPEG-TS) playlists.
- [x] Master playlist -> audio rendition or lowest-bandwidth variant; media playlist -> segments in order into the ring buffer, reload every half target duration, track EXT-X-MEDIA-SEQUENCE (skips ahead if it falls behind the live window); live starts 3 segments back, VOD from the start and ends at EXT-X-ENDLIST
- [x] AAC-in-TS via `ESP_AUDIO_SIMPLE_DEC_TYPE_TS` (AAC+ on); packed .aac/.mp3 segments with their ID3 timestamp tag stripped
- [x] Host test (`audio_logic_test.cpp`); encrypted and fMP4 playlists fail with a clear error
- [ ] Verify on hardware: FIP (last built-in station) plays continuously for 10 min, no gaps at segment boundaries

## Phase 7: `media_dir`
Builds clean; pure logic host-tested (`components/media_dir/test/media_logic_test.cpp`) and checked against live iTunes / Fyyd search results and the Radiolab (5 MB) and Planet Money feeds.
- [x] Station list (preloaded from `app::DEFAULT_STATIONS` on first boot, then `stations.json`), favorites, M3U / JSON import + export
- [x] iTunes Search, Podcast Index (SHA-1 auth via PSA, key/secret in settings), Fyyd; manual RSS URL
- [x] RSS parser (CDATA, entities, itunes:duration, enclosure), newest 50 episodes even for oldest-first feeds
- [x] Resume positions (saved every 15 s and on pause/stop, cleared when finished) and history, `resume.json`
- [x] Files on SD (`/sdcard/winesp/`), LittleFS `/storage` when there is no card (NVS is too small for these)
- [x] UI: Player runs on `media::` (RADIO / PODCAST mode, FAV, preview = stations or episodes), PL tabs (Favorites / Stations / Podcasts), POD (keyboard search, directory choice, RSS URL, episodes with resume marks, subscribe)
- [ ] Verify on hardware: search + play an episode, resume after reboot, 5 MB feed loads (truncated at 2 MB, newest kept), redirect chains (podtrac/spotify, 5 hops) play

## Phase 8: `weather_service`
Builds clean; parsing host-tested (`components/weather_service/test/weather_logic_test.cpp`) on the shape of live Open-Meteo, geocoding, ipwho.is and ip-api answers.
- [x] IP geolocation (ipwho.is, ip-api.com fallback), once per boot in AUTO-IP mode or on "Locate now"
- [x] Open-Meteo geocoding search (CFG → Weather → Add city, on-screen keyboard)
- [x] Forecast fetch (current + 4 days from tomorrow) as net jobs, refresh every 30/60 min, Home + 3 cities from `settings.cities`
- [x] Weather card rebuilds when new data arrives (`weather::revision()`); `ui::set_weather()` is gone
- [ ] Verify on hardware: first fetch after Wi-Fi connects, auto-IP home, add/remove a city, °C/°F

## Phase 9: `web_server`
Builds clean; page tested in a browser against a mock of the API (every tab, no JS errors).
- [x] Web Console (`web/console.html` + `console.js` + `retro.css`), embedded in the firmware rather than LittleFS, so OTA updates it too
- [x] REST API: status, player, stations (PUT whole list, JSON/M3U import/export), podcasts (search, feed, subscribe, play, history), weather (cities, search, refresh, locate), settings (merged patch, Podcast Index secret write-only), Wi-Fi scan/connect, reboot
- [x] Status by polling `/api/status` every 1 s (no WebSocket needed); slow calls run as net jobs on async requests
- [x] `POST /api/ota`: raw .bin upload, stops playback, flushes settings, `esp_ota_end` checks the image, reboots; rollback via `validate_ota`
- [ ] Verify on hardware: console over Wi-Fi, OTA upload and rollback, concurrent device + browser control

## Phase 10: Hardening and docs
- [x] Bring-up guide (`README.md`: build, flash, first boot, hardware check table for the VERIFY values, OTA and rollback test)
- [x] `tools/host_tests.sh` runs every host test
- [x] Health log every minute (heap, min, largest block, PSRAM, audio state) for the long-run test; rollback, core dump to flash and task watchdog confirmed on in sdkconfig
- [ ] Long-run stability test on hardware (overnight stream, router unplug, watch `health` trend)

## Phase 11: News card (`news_service`) and accented fonts
Builds clean; parsing, dates, link normalization and merge host-tested (`components/news_service/test/news_logic_test.cpp`); Web Console News tab tested in a browser against a mock API (accents, HTML injection, `javascript:` links).
- [x] `news_service`: RSS 2.0 / RSS 1.0 / Atom, user feeds (up to 8, none by default), refresh 15/30/60/120 min, 20/30/50 headlines, cached in `news.json`
- [x] Dedupe like botIAask's RSS fetcher (normalized link, or guid / title within a feed); sorted by publication date only; undated items keep their first-seen time; future dates capped; new feeds don't flood NEW marks
- [x] NEW marks (on by default, toggle in CFG / Web Console), cleared when leaving the card
- [x] News card (third tileview column), story view with summary and QR code of the link, Prev / Next; CFG > News tab; `NEWS` titlebar button
- [x] Accented Latin text: `font_latin_*` (Montserrat) and `font_unscii_latin_*` (pixel readouts, same grid as LVGL's Unscii) fallback fonts from `tools/gen_fonts.sh`; shared `app_core/xml` helpers with HTML named entities
- [ ] Verify on hardware: add a feed from CFG (keyboard) and from the console, headlines and ages after SNTP, QR scans on a phone, accents render, knob scrolling, memory (`health` log) with 8 feeds x 50 headlines

## Phase 12: Equalizer, station search, retro window chrome
Builds clean; EQ filters host-tested (`audio_logic_test.cpp`: flat passthrough, +12 dB at the band, neighbours untouched, preamp, Nyquist skip, clipping), radio-browser.info parsing host-tested and checked against a live "jazz" search; mockup and Web Console checked in a browser.
- [x] Graphic EQ: ten classic bands (60 Hz..16 kHz, +/-12 dB) + preamp, peaking biquads in the audio task after downmix, before volume; spectrum shows the EQ'd signal. ON toggle, 10 presets (`app::EQ_PRESETS`), settings `eq_on` / `eq_preamp` / `eq_bands`
- [x] EQ screen (`ui_retro/eq.cpp`, title bar `EQ`), Web Console EQ panel on the Player tab
- [x] Custom EQ presets: settings `eq_presets` (max 8, 15-byte names, host-tested), EQ > PRESETS > Save current... (tap loads, long press deletes), Web Console Save / Delete. Verify on hardware: the on-screen list and keyboard (the Web Console path was checked against the board)
- [x] Metallic chassis: `tools/gen_chassis.py` renders `ui_retro/images/chassis.rgb565.z`, zlib, unpacked into PSRAM on first use (lit middle, dark rim, grain), drawn as every window background; soft slot shadows behind the EQ sliders; CSS twin in `web/retro.css`
- [x] Station directory (radio-browser.info, no key, ~65k stations): PL > Browse tab: Popular / Trending / Top voted, 16 curated genres (`app::RADIO_GENRES`), name search, all filtered by one country (home country first, top 80 by station count); pick = add to Stations + play. Web Console Stations tab: same filters (play / add). `GET /api/stations/search?q&tag&country&order`, `GET /api/stations/countries`, player cmd `add_station`
- [x] Window chrome: black-edged steel buttons, gold title-bar ridges, window frame on every screen, steel slider knobs with a grip groove, LEDs on toggles (LVGL theme + `retro.css`)
- [ ] Verify on hardware: EQ CPU load on core 1 with all bands at 44.1 kHz (audio must not underrun; esp-dsp biquads if it does), audible bands on the speaker, presets, browse a genre in a country + play a found station, countries list loads, new chrome legibility on the panel

## Phase 13: Languages (English / Spanish) and flags on the Weather card
Builds clean; translations, format arguments, affix handling and the country table host-tested (`components/ui_retro/test/i18n_test.cpp`); Spanish Web Console checked in a browser against a mock API.
- [x] `settings.language` (`app::LANGUAGES`: `en`, `es`), set from CFG > Display > LANGUAGE or the Web Console (System tab); the device redraws the cards and the open menu without a reboot
- [x] `ui::tr()` with the English text as key (`ui_retro/i18n.cpp`); `label()`, `button()`, `pill()` keys, titles and prompts translate themselves, network text (stations, headlines, cities) never does. Short Spanish words for the fixed-width buttons; title bar PL/EQ/POD/WTH/NEWS/CFG stay as the classic player labels
- [x] Weather card: 3x pixel-art flag, city in big amber text and country name (in the UI language) top right; geocoding results in the UI language; weekdays, conditions and news ages translated
- [x] `tools/gen_flags.py` -> `countries.cpp`: 252 flags (21.5 KB, palette + run-length) and English/Spanish country names from flagcdn.com (public domain); PL > Browse shows country names in the UI language
- [x] Web Console: dictionary in `console.js` (static page translated at load, script text through `t()`), language selector reloads the page, flag emoji on weather cards
- [ ] Verify on hardware: every screen in Spanish for clipped labels (CFG rows, tab and PL buttons, player state text), flag colors on the panel, live switch from the Web Console while a menu is open

## Phase 14: Vintage clock card, alarms, timer, NTP and time zone
Builds clean; alarm schedule and POSIX offsets host-tested (`components/app_core/test/time_logic_test.cpp`); Web Console Clock tab checked in a browser against a mock API. The LVGL faces are not rendered anywhere yet: check them on the panel.
- [x] `timekeep` (app_core): SNTP server from `settings.ntp_server` (restarted on change), TZ from `settings.timezone` (`app::TIME_ZONES` or any POSIX string) or automatic from the home city's UTC offset, refreshed with the weather
- [x] Clock card (4th tileview column, CLK in the title bar): RGB LED (rainbow segments, glow, weekday column, temperature, date), grey LCD (time, AM/PM, temperature, humidity, date, weekday, next alarm), flip cards (animated flaps), Nixie tubes (mesh, ghost numerals, glow). Encoder turns skins, click opens Alarms
- [x] Alarms: up to 8, once or on chosen weekdays, station or beep, snooze 9 min, auto-stop after 10 min, beep if the stream doesn't play within 15 s, volume raised to 40% for a muted radio; ringing screen on top of everything (encoder: turn = snooze, press = stop)
- [x] Countdown timer (works without Wi-Fi), Setup tab (skin, 12/24 h, screensaver Weather/Clock, time zone, NTP server, sync status)
- [x] Screensaver mode Clock; `audio::beep()`; Web Console Clock tab (skin, 24 h, screensaver, time zone + custom POSIX, NTP server, alarms editor), `/api/status` `clock`, `/api/settings` `time_zones`
- [x] Spanish strings for all of it (device and console)
- [x] Alarm tones: Classic / Chime / Buzzer per alarm (`settings::Alarm::tone`, synthesized in `audio_logic`, host-tested), previewed when picked in the editor; every alarm rises from 25% to full over 30 s; with music already playing the tone rings over it (music ducks to 15%, glides back after) instead of switching station; `audio::beep()` replaced by `audio::alarm_start()/alarm_stop()`, and the tone now also sounds while a podcast is paused or a stream is buffering
- [x] Reminders: an alarm's text (`label`, now up to `app::REMINDER_MAX_LEN` = 100 bytes, edited on the device keyboard or in the Web Console) and an optional timer text are shown full-screen when it rings instead of the clock face; tone "OFF" (`AlarmTone::None`) makes a silent reminder (OK instead of STOP); a reminder window outlives the 10 min ring limit (the sound stops, the text stays)
- [x] About: live meters (CPU per core from the idle tasks' run time, `CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS`; internal RAM and PSRAM used; SD used when a card is in, `bsp::sd_usage()`; Wi-Fi RSSI) and the uptime; the repository line moved to the LED strip (it's also the QR code)
- [x] Visualizer: continuous spectrum mode (2 px columns, no gaps, bands smoothed across, peak dot per column), second in the tap cycle; stored as `visualizer` 4 so saved modes don't shift
- [x] Sleep: Player moon button (pixel glyph, `GLYPH_MOON`) turns the backlight off (not saved); the first touch or knob input only wakes it, at the saved brightness, on the same page. Screensaver mode Blank does the same after the idle time. The spectrum stops redrawing while dark. FAV became an LED + heart glyph to make room (mockup matches)
- [ ] Verify on hardware: backlight fully dark at 0% (`LCD_BL_ACTIVE_HIGH`), wake by touch and knob without pressing anything underneath, an alarm waking a blank screen
- [ ] Verify on hardware: reminder window with long text (wrap, 16 px font readable from afar?), silent reminder, timer text; About meters (CPU% plausible on both cores, the info panel doesn't overflow in Spanish); the continuous spectrum's look and its LVGL cost on core 0
- [ ] Verify on hardware: the three tones on the small speaker (Chime and Buzzer levels against Classic), the duck and its glide back (no clicks), the 30 s ramp, the editor preview over music
- [ ] Verify on hardware: the four skins (layout, glow, flip animation smoothness and CPU), alarm ringing with a station and with the beep (ES8311 and external I2S), snooze/stop by touch and encoder, ringing during the screensaver and inside a menu, SNTP sync and DST with an automatic zone
- [x] Three more skins: Weather station (cyan VFD: time, date, conditions, feels-like, humidity, wind, 3-day forecast), Analog (railway dial with a red second hand, only the dial redraws each second, plus a tear-off calendar page), News ticker (red LED time and weather, newest headlines scrolling in a 5x7 LED font; offered only while news feeds exist). Rendered in the README
- [ ] Verify on hardware: ticker scroll smoothness and CPU while audio plays, second-hand redraw cost, VFD glow on the panel
- [x] Ticker face: exchange-rate tiles (EUR/USD from Frankfurter, USD/ARS official and blue from dolarapi.com, previous business day from argentinadatos.com) with flags and the daily change (green up, red down); `rates::` in weather_service, parsers host-tested (`rates_logic_test.cpp`); fetched every 30 min, only while the Ticker face is selected
- [ ] Verify on hardware: the three rate fetches over TLS (memory while audio plays), previous-day lookup over a weekend
- [x] Ticker face: tapping the time or date cycles 8 color palettes (LEDs + contrasting text), saved as `settings.ticker_palette`
- [x] Screensaver Tour mode (`SaverMode::Tour`): each Weather city, News (with feeds), then the Clock; step every 20 s / 1 min / 5 min (`settings.screensaver_cycle_s`, also the city-cycle interval); a Tour passing the News card doesn't mark headlines read. Device: CFG > Weather (EVERY), Clock > Setup (TOUR); Web Console: Clock and System tabs
- [x] Product name out of code, UI and docs: `ui_retro` component, `web/retro.css`, `CONFIG_WINESP_*`, mDNS `winesp.local`, AP `WINESP-SETUP`, data folder `/sdcard/winesp/`
- [x] PC screensavers (`SaverMode::Computer`, `settings.screensaver_computer`): 3D maze walk (raycast brick walls, right-hand rule, new maze at the far corner), pipes (perspective grid, depth-tested shaded spheres, clears after 12 pipes), starfield, code rain (mirrored 5x7 LED glyphs); Random picks one each time. Own screen and 480x320 canvas in PSRAM (`savers.cpp`), a dim now-playing line at the bottom. All screensaver settings now in one place: device CFG > Display (SCREENSAVER minutes, SHOW, PC SAVER, DURING PLAYBACK, CYCLE CITIES, EVERY; gone from CFG > Weather and Clock > Setup), Web Console System tab
- [x] List meta columns (playlist favorite, podcast resume and subscribed marks) used LV_SYMBOL_* in the Unscii font, which has none (tofu box): CP437 pixel marks ♥ ► √ added to `font_unscii_latin_*` (`MONO_HEART` / `MONO_PLAY` / `MONO_CHECK`)
- [ ] Verify on hardware: each PC saver's frame rate and LVGL cost on core 0 while a stream plays (no audio cuts), wake by touch/knob returns to the Player, an alarm during a PC saver, the now-playing line
- [x] Station list no longer grows with every Browse pick: a pick plays on trial (`Station::temp`, saved as `"temp"`), the next pick takes its row, FAV keeps it (Web Console: ▶ tries, + adds). Long press on a station row (PL Stations / Favorites, the Player's list) asks "Remove this station?" in a modal on the top layer (`media::remove_station`)
- [ ] Verify on hardware: long press on a PL or Player list row opens the dialog without also playing the station; Remove and Cancel; a second Browse pick replaces the first; FAV keeps it across a reboot
- [x] Internet update: Web Console > System > Check for updates asks GitHub for the latest release (`app::UPDATE_RELEASES_URL`), compares versions (`update_logic.h`, host-tested) and installs `winesp32.bin` with `esp_https_ota` on the net task (progress in `/api/status`, same stop / rollback as `POST /api/ota`). Releases come only from `.github/workflows/release.yml` on a `vX.Y.Z` tag: a clean build from `sdkconfig.defaults` (fails if the first-boot Wi-Fi is set), with `THIRD_PARTY_NOTICES.md` (`tools/notices.sh`)
- [ ] Verify on hardware: Check for updates from a dev build offers the release; Install downloads through GitHub's redirect (long URL), shows progress, reboots into the release; "Up to date" afterwards
- [x] NASA screensaver (`SaverMode::Nasa`, CFG > Display SHOW: NASA, Web Console "NASA photos"): Image of the Day feed, photos resized by NASA's server to 480x320 (~40 KB), decoded with libjpeg-turbo (progressive JPEGs) on the net task (~200 ms), 3.2 s RGB565 crossfade, one photo per `screensaver_cycle_s`, the next one fetched while the current shows. Random order without repeats until all were shown, kept across screensaver runs. Starfield when the first photo can't be had. Nothing on flash; ~0.9 MB PSRAM while it runs
- [ ] Verify on hardware: NASA crossfade while a stream plays (no audio cuts), no-network fallback to the starfield
- [x] SD card music (PL > Music tab): browse the card's folders from its root, MP3 / AAC / M4A / OGG / Opus / FLAC files; a picked file plays its folder in order (next/prev wrap, the end of a track plays the next, stopping after the last); seek and pause; ID3v2.3/2.4 artist - title for the Player, screensavers and Web Console; FATFS names as UTF-8
- [x] Web Console > System > SD MUSIC: upload music files into a card folder (admin, `POST /api/music`)
- [x] Board AP: WPA2 with a random per-board password (NVS `ap_pw`, CFG > Wi-Fi > Show password, big), also opened after 3 min without the saved network; About shows the Web Console address. Card names composed (Mac NFD) for display, uploads sent NFC
- [x] Boot chime: a five-note mallet-bell signature landing on an E major chord under the splash (generated, ~37 KB embedded), on/off in the Web Console
- [ ] Verify on hardware: fallback AP (router off for 3 min: join WINESP-SETUP with the shown password, upload a song), AP closes when the router is back
- [ ] Verify on hardware: SD music playback (MP3 + FLAC), seeking, auto-next, accented names, pulling the card while a track plays
- [x] VU screensaver (`SaverMode::Vu`, CFG > Display SHOW: VU, Web Console "VU meter"): the Player's visualizer full screen, station name and "artist - song" bottom right, dim clock bottom left; the Clock saver instead when nothing plays. Big needle faces get the full deck scale (every dB step, % modulation, VU); visualizer ballistics step by elapsed time, needle mode redraws only around the needles
- [x] SD card optional and hot-pluggable (`storage.h`): data on the card while in use (internal copy refreshed only while nothing plays), Eject (CFG > System, Web Console) or a pull-out moves everything to internal flash with nothing lost, an inserted card is offered ("Use SD card", older card files kept as `*.old`) or reused when it holds the newest data (NVS `data_home`), polled every 30 s. SD icon in the title bar (dim / amber unused / green in use). Tested on the board: insert + Use, Eject + remove, pull-out without eject
- [ ] Verify on hardware: boot with the card that was last in use (silent reuse), the "newer data: restart" case, Not now
- [x] Playlists: named lists mixing radio streams (http/https, with a name) and SD files (card-relative paths), up to `PLAYLISTS_MAX` x `PLAYLIST_ITEMS_MAX`, in `playlists.json` (a data file: SD or LittleFS, moves with the card like the stations). They play through SD music mode (a stream entry is `url<TAB>name` in `tracks()`), so loop / shuffle / next / prev / the preview list work as they are. Web Console > Playlists (new, add station / stream / file, reorder, play, M3U export and import; `/api/playlists`, `/api/playlists/import`, player cmd `playlist`); on the device PL > Music > Playlists (tap opens, long press deletes) and "Save as playlist" in the queue. Pure parts (item rules, JSON, M3U) host-tested
- [ ] Verify on hardware: a playlist with streams and files, next across a stream, loop and shuffle over it, playing it with the card out (streams only), the playlist surviving Eject / Use SD card
- [x] Boot chime v3: a slow D major arpeggio in a low register (D3 up to C#5, low-passed at 3.2 kHz) resolving into a D major add9 pad over a deep D2, ~5.9 s / 71 KB (`tools/gen_boot_chime.py`); it rings a little past the splash
- [x] Boot chime v4 and power-off sound: a 90s sound chip (band-limited pulse, strummed C-D-G and C-G, ~3.2 s / 1.9 s, mono), chosen by ear: the soft, nearly pure tones before sounded distorted on the unboxed external speakers
- [x] Web Console > System > SD CARD > Format (`POST /api/storage {"cmd":"format"}`, admin): shows the card's size and use, needs FORMAT typed and, when a login is set, the admin password again; stops a card track, moves the data to internal flash, `esp_vfs_fat_sdcard_format` (FAT32 on big cards), then the blank card is offered back like a new one. Status `system.sd_format` running / done / failed; uploads and the card poll stand aside while it runs. A card that doesn't mount at all (exFAT) can't be formatted this way
- [ ] Verify on hardware: the new chime on the speaker (level and length against the splash); playlists (see above); Format with a card in use (data survives on flash, "Use SD card" offered after, music upload works again), wrong password and a missing FORMAT word refused, format while a card track plays
- [x] Cover art screensaver (CFG > Display > SHOW > ART, Web Console "Cover art"): the cover of what plays, 320 x 320 at the left, the artist (radio / card: from "Artist - Song", podcast: the show) and the song (or episode) on a panel tinted from the cover's average color, a progress line for files and episodes, a clock; cover and colors crossfade at each song. Cover from the iTunes Search API (no key; `media::cover_url`, a show subscribed from iTunes uses its own artwork) decoded on the net task; a result only counts when its artist/show name is in the search term (pure `cover_search_url` / `parse_cover` / `cover_sized` / `split_title`, host-tested). No cover: a dim note and a green panel, asked again after `ART_RETRY_S`. Nothing playing: the Clock instead
- [ ] Verify on hardware: the SHOW row with the 8th ART button still fits; radio (artist - song, an ad or jingle without a cover), a podcast, an SD file with and without ID3; fade smoothness over SPI; text fits on a long artist / episode title; waking from it mid-fade (no leak: internal RAM / PSRAM before and after); Wi-Fi off
- [x] Sleep timer / power off (Clock menu > SLEEP): power off in 15 / 30 / 45 / 60 / 90 / 120 min or at a set time (`timekeep::seconds_until`, host-tested), countdown with Cancel, and "Off now". Power off = `media::stop()` (a podcast keeps its place), settings and data flushed, then `bsp::deep_sleep()`: panel SLPIN, backlight pin and amp pin held dark/off through deep sleep, RTC pull-ups on the knob press (IO14), BOOT key (IO0) and `TOUCH_WAKE_PIN` (IO17), `esp_sleep_enable_ext1_wakeup_io` any-low (a line still low when going to sleep is left out). A wake is a normal boot, chime included (`bsp::woke_from_sleep()` releases the held pins first); a tap wake was confirmed on the board 2026-12-06
- [ ] Verify on hardware: does a tap wake it (IO17 may not be driven while the FT6336 idles; if not, only the knob and BOOT key wake it and `TOUCH_WAKE_PIN` should go, or the touch IC's INT mode changes); BOOT key wake doesn't land in download mode; current draw in sleep (SD card, codec and touch IC stay powered: the real floor); backlight stays dark through the wake until the splash; the countdown while the screen is blank / a saver runs; "Off now" with a finger on it
- [x] Sleep timer extras: the music fades out over the last `SLEEP_FADE_S` (30 s) via `audio::set_fade` (a glide in `mix()`, not saved, so the volume setting is untouched); the Web Console Clock tab has a SLEEP TIMER box (presets, AT time, Cancel, admin "Power off now"; `POST /api/sleep`, `clock.sleep_left` in `/api/status`); an amber crescent moon in every title bar while the timer is armed (`draw_sleep` in `theme.cpp`). The timer's deadline is an `esp_timer` time (atomic) so the web task can set it
- [ ] Verify on hardware: the fade is smooth and ends silent; the moon shows and hides on all pages without shifting the title; the Web Console box counts down and Cancel restores the volume within ~1 s; an alarm ringing at the deadline holds the power off until stopped
- [x] Screen PIN lock: `settings.screen_lock` + `screen_pin` (4 digits; the lock toggles without losing the PIN), keypad over the screensaver on a tap or the knob (`pin_lock.cpp`, scrambled glyphs, shake on a wrong PIN; the third closes it and taps are ignored for 10 s; closes after 10 s untouched), set in CFG > Display > PIN LOCK and Web Console System > SCREEN (admin only; hidden from the user role)
- [ ] Verify on hardware: the keypad over every saver (PC/NASA canvases, Blank lights up and goes dark again on X or the 10 s timeout); the 2x scaled slot glyphs draw cleanly; SET from CFG; a wrong PIN shakes, the third goes back to the saver and taps do nothing for 10 s
- [x] Power-off sound: two sound-chip chords (`assets/off_chime.pcm.z`) on a manual power off, screen dark, over the tail of a 3 s fade of whatever plays, silent for the sleep timer; BOOT SOUND (now POWER SOUND) covers both.
- [x] Touch calibration (hold BOOT 3 s, CFG > Display, Web Console > System > DEVICE): four crosses, an affine fit (`touch_logic.h`, host-tested), a Keep button that must be hit within 20 s or the old map returns; saved in NVS `touch_map`. The Player's list dims finished episodes like POD does
- [ ] Verify on hardware: touch unchanged with the default map; calibrate and Keep, survives a reboot; timeout and knob press put the old map back; BOOT hold opens it over the Wi-Fi setup and a screensaver
- [x] Stream quality in station search: codec and bitrate on every result ("AAC 320"), the streams of one station (same cleaned-up name, country and homepage) together with the best first, and a FLAC option (off by default, PL > Browse and Web Console; `&flac=1`) that lists radio-browser's FLAC streams after the others. HLS plays the best audio-only variant up to `app::HLS_MAX_BANDWIDTH` instead of the lowest. Results can be sorted by bitrate or name on both (`sorted_stations`, no new search). All host-tested
- [x] United Radio titles (Virgin Radio Italy, Radio 105, Radio Monte Carlo): the `~` records become "Artist - Song", jingles show no song (`icy_stream_title`, host-tested)
- [x] Station logos: the lookup also asks for the stream's http / https twin (the directory lists them apart and often only one has a logo), and links up to 320 characters are kept (Virgin Radio Italy)
- [x] Checked on the board: Virgin Radio Classic Rock shows artist, song, cover and logo, the title steady between resends; HLS (FIP, PowerTurk) and FLAC (Radio Paradise) play 70 s each without underruns; search labels, FLAC and sorting in the Web Console
- [ ] Verify on hardware: PL > Browse on the panel: the SORT row works by touch and knob, the quality label leaves room for the name
- [x] Play URL: an address already in the list plays as that station; any other is looked up in radio-browser (not with `?` or `@` in it: may hold a token) and shows that entry's name, genre and logo, which FAV saves too. Checked on the board with FIP and Radio Paradise FLAC
- [x] Logos: Wikimedia thumbnails are asked for at 250 px (it refuses sizes such as 1024 px now), and the favicon fallback skips shared image hosts, whose icon is not the station's. FIP checked on the board
- [x] HLS song titles from the playlist (`extinf_title`, host-tested): `title="..",artist=".."` (iHeartRadio, Melody FM...) or a plain "Artist - Song"; ads, promos and talk show none. A title waits until its audio leaves the ring buffer. Checked on the board with Q104.3 and iHeart80s
- [x] Fixed: the Cover art saver reloaded the cover every 15 s on a pasted URL whose logo came from a fallback (counted in the log: 6 loads of one song before, 1 after)
- [x] Radio sweep on the board (2 x ~25 random search results with a screenshot each, plus the raw titles of 733 stations read on the Mac). Fixed from it: `clean_title()` for the record formats broadcasters send (iHeartRadio, RDS, Bauer Portugal XML, Hotmix, rbb, "Now On Air:", Latin-1 text); an .m3u / .pls with several servers tries the next when one is down; logos of stations the directory lists by playlist address are found by name + stream; a logo over the size limit is no longer drawn half (the resizing proxy is asked, before the favicon); station name on one line above the badge
- [x] Second radio sweep (34 more stations on the board, titles of 2200 less popular ones sampled from the Mac): gzipped HLS playlists are unpacked (RTP, Portugal, sends about half of them so: "bad URL" and no audio); titles drop what follows " | " after the song, a ".mp3", Relax FM's "- 0:00" and an "Unknown" artist; HTML entities and Windows-1251 / 1252 text are converted
- [x] Songs heard (song log): radio titles with artist and song on for `SONG_LOG_AFTER_S` go into `songs.tsv` (data file, newest first, 200 plus up to 200 kept ones; pure `log_song` / `log_keep` / `log_clear`, host-tested). PL > Music > Songs heard (also MISC), Web Console > Player > SONGS HEARD, `GET /api/songs` (TSV, `?format=csv`), `POST /api/songs` keep / clear (clear: admin)
- [x] Lyrics / karaoke (`lyrics.h`, `ui_retro/lyrics.cpp`): LRCLIB exact lookup, then its search; a tap on the Player's title opens it. ICY and Ogg titles now wait until their audio is heard, like the HLS ones (`queue_title`), which gives each radio song its start (`Status::title_ms`, `title_joined`). Correction saved per station (`lyrics_ms` in stations.json). Screensaver SHOW > LYRICS: the Cover art one with the words over it while they can be timed. Parsing checked on the Mac against real LRCLIB answers
- [x] Podcast speed 1x / 1.25x / 1.5x / 1.75x / 2x (`detail::Stretch`, WSOLA, host-tested; setting `podcast_speed`, player cmd `speed`); positions stay in the episode's own time
- [x] Lyrics timing on radio, measured: title delay found by sliding the timed lyrics along recordings of the saved stations. Automated stations send titles within ~1.5 s of the song; United Radio 8-10 s late (built in, with Radio Cuore, Radio Paradise and iHeartRadio: `LYRICS_LATE`), Radio Cuore ~8 s late, Radio Beat ~4 s; radio edits differ from the album by song. A connection's first United Radio record is stale, the next ones place the song exactly (`icy_elapsed_ms`; 0.13 s off on the board against a known stream). The offset box opens the whole text to tap the right line; LINE / WORD button (`lyrics_words`)
- [x] Lyrics placed by themselves when tuned in mid-song, where the station tells: Global's radios (start time in the ICY record) and StreamTheWorld mounts (Triton's list plus a learned lag, `Station::cue_ms`). Checked on the board with Heart 80s and .977 80s. Not done: iHeart (its list comes too late for one request).
- [ ] Verify on hardware: lyrics in time on a card file and after a song change on ICY, Ogg and HLS radios; tap a line on a song joined halfway, then - / + and the next song on that station; two-row lines fill without jitter; accents and Cyrillic in the 24 px font; the SHOW row on two lines in CFG > Display; LYRICS saver with and without words; redraw load while a stream plays (no underruns); internal RAM during a 300 KB lyrics search
- [ ] Verify on hardware: podcast speech at 1.25x-2x (clean, core 1 load, no underruns, seek and resume land right), the speed button's text fits; songs show up after 20 s, hearts survive a reboot and a card eject
- [x] Fixed: an HE-AAC radio sounded robotic for good after a dropped connection: the new connection starts mid-frame and the AAC decoder never recovers from the spliced frame. A new decoder is opened at that byte (`s_splice`). Proven on the board: PCM after a forced drop was noise before, matches a reference decode now
- [x] Lyrics: lines glide up to the next one; colors (LCD, Amber, Cover, Neon, Blue, Paper, Random: `lyrics_theme`, button on the Lyrics screen); big-screen karaoke page `/lyrics` (`web/lyrics.html`, `GET`/`POST /api/lyrics`): the browser gets the words once per song and the position every second, sync by tap / arrow keys; its own colors and patterns (stars, grid, glow, random; CSS transforms, kept in that browser), logo and station name; fits phones and tablets. Dots count down the intro and breaks of 3 s or more, on the page and the board
- [x] Weather radar per city (`ui_retro/radar.cpp`): RADAR under the weather icon; RainViewer past 2 h, coastline map in flash (`tools/gen_radar_map.py`); device only
- [x] Verified on hardware: the radar loads its frames with a stream playing (~1.4 MB PSRAM free while open), coastline and echoes drawn. v1.5.1 as first published showed nothing (LodePNG ran out of PSRAM); it was replaced by a build that decodes row by row
- [ ] Verify on hardware: power-off chime with the new sound
- [ ] Verify on hardware: a station search answers quickly while news refreshes with a dead feed in the list; headlines, NEW marks and podcast episodes still arrive; an unplayable file in a card folder is passed over (repeat-track stays put); a folder of only bad files stops after `TRACK_SKIP_MAX`; the Player's list is right after a change made under a menu or screensaver; Wi-Fi joins the strongest access point, and how long connecting takes at boot and after a drop
- [x] Closer to the classic look: pixel font for labels and buttons, steel transport keys, 19 thin spectrum bars in flat color steps, SHUFFLE and REPEAT buttons, balance beside the volume (brightness is in CFG > Display), 13 playlist rows in view, a mini player under Weather, News and Clock
- [ ] Verify on hardware: by finger, the 17 px playlist rows, SHUFFLE / REPEAT, the balance slider and the mini player's keys; swiping cards and cities still works from the mini player; News list and slides with headlines loaded
- [x] Performance: 32 KB instruction cache, Wi-Fi code out of IRAM, built for size except what draws and plays (`CMakeLists.txt`). Measured on the board on a 128k MP3 with the Player open: LVGL 28 -> 25 %, audio still 20 % (with the finer volume step below), 8 KB more internal RAM and 200 KB more PSRAM free, image 240 KB smaller
- [x] Audio checked digitally (I2S data pin read back with the driver's loopback): bit for bit what was sent, no underruns while playing. Fixed: the ES8311 added 3.6 dB and clipped loud music near full volume; low volumes lost 10-16 dB of signal to cut-off fractions (`to_pcm16`, host-tested)
- [x] Sliders: the Player's volume and balance follow the finger from the first pixel, the knob's middle under it, a taller touch strip, balance settles on the center; Web Console sliders act while dragged and polls no longer pull them back; brightness goes from 0 (= `MIN_BACKLIGHT`, never dark)
- [ ] Verify on hardware: by finger, the Player's volume / balance and the Web Console's on a phone (iPhone too); brightness 0 can still be read
