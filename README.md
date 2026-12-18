# WinESP32

A retro 90s desktop-player style internet radio, podcast player and weather dashboard for the LCDwiki ES3C40P
(ESP32-S3-N16R8, 4.0" 480 × 320 ST7796S, FT6336 touch, ES8311 codec), with a rotary encoder and a browser Web Console.

- Radio: MP3 / AAC / AAC+ / OGG streams, `.m3u` / `.pls` playlists, HLS (`.m3u8`, packed AAC or MPEG-TS), ICY titles, favorites.
  Station search in radio-browser.info or SHOUTcast; station logos found automatically when missing or broken.
- Podcasts: search iTunes, Podcast Index (free key) or Fyyd, or paste an RSS URL. Subscriptions, resume positions, history.
- Weather: Open-Meteo, Home found by IP or set by hand, plus 3 cities. Each city has a rain radar: the past 2 hours over a coastline map (RADAR; data by [RainViewer](https://www.rainviewer.com/), for personal use; the city's coordinates are sent to it).
- News: your RSS / Atom feeds (up to 8) merged into one list by publication date, duplicates removed, NEW marks, and a story
  view with a QR code to open the article on a phone. Text renders in Latin (with accents), Cyrillic, Greek, Chinese,
  Japanese and Korean (a 12 px pixel font for the last three).
- Clock: a fourth card with seven skins (RGB LED, grey LCD, flip cards, Nixie tubes, a weather station with forecast,
  analog dial + calendar, and an LED news ticker with EUR/USD and the Argentine official and blue dollar), also usable as the screensaver.
  Up to 8 alarms (once or on chosen weekdays) that play a station or one of three tones (classic, chime, buzzer; rising from quiet, over any music, which ducks under it), snooze, and a countdown timer. An alarm or the timer can carry a reminder text, shown full-screen when it goes off, with or without sound. Time from NTP
  (server configurable), time zone automatic from the Home city or picked from a list / any POSIX TZ string.
- Lyrics: tap the scrolling title on the Player. Words in time with the music (karaoke) for card files and radio songs,
  from [LRCLIB](https://lrclib.net) (free, no key; it receives the artist and title, only while the lyrics are shown). On the radio, if the song was
  already on when you tuned in, tap the line you hear; - and + correct the timing, remembered per station. Also a screensaver (SHOW > LYRICS), and
  a big-screen page for a TV or monitor at `http://<device>/lyrics` (Web Console > Player > Karaoke), where lines can be tapped and nudged too. Both have color themes (LCD, Amber, Cover, Neon, Blue, Paper, or Random with each song); the page also has moving patterns.
- Songs heard: every "Artist - Song" the radio played for 20 s or more, in PL > Music > Songs heard and in the Web Console (CSV
  export). A heart keeps a song when the list of 200 rolls over.
- Podcast speed: 1x to 2x at the same pitch, with the Player's mode button during an episode or in the Web Console.
- Screensaver after 1-30 idle minutes (optionally also while playing): the Weather card cycling its cities (each followed by its radar), the Clock,
  or a Tour that slides through every city, News and the Clock in turn, every 20 s, 1 min or 5 min; or Blank, the backlight off.
  The Player's moon button turns the backlight off at any time; a touch or the knob brings it back at the same brightness.
- Web Console on port 80: player, station editor (M3U/JSON import and export), podcasts, weather, news feeds, clock and alarms, settings, Wi-Fi, OTA.
- Web Console login (System → WEB LOGIN): an admin password for everything, and an optional user password that plays, picks podcasts, sets EQ and alarms, but can't delete or change the system. Open until an admin password is set; CFG → Wi-Fi → Reset passwords on the device clears them. Plain HTTP, meant for a trusted home network: for access from outside use a VPN (WireGuard, Tailscale), don't forward the port.

The spec is `plan/IMPLEMENTATION.md`, and progress is in `plan/TODO.md`.

### On the device

| Player | Equalizer |
|---|---|
| ![Player with spectrum and playlist](docs/screenshots/player.png) | ![10-band graphic equalizer](docs/screenshots/eq.png) |
| **Weather** | **News** |
| ![Weather card](docs/screenshots/weather.png) | ![News headlines](docs/screenshots/news.png) |
| **Playlist: stations, podcasts, browse, SD music** | **Podcasts** |
| ![Playlist screen](docs/screenshots/playlist.png) | ![Podcast subscriptions](docs/screenshots/podcasts.png) |

The equalizer has ten built-in presets plus your own: PRESETS > Save current... stores the sliders under a name (up to 8,
the same name replaces), a long press on one of yours deletes it. The Web Console has the same Save / Delete next to the
preset list.

### Screensavers

| Cover art (what plays, tinted from the cover) | VU meter (the Player's visualizer, full screen, with the station logo) |
|---|---|
| ![Cover art screensaver](docs/screenshots/saver-cover.png) | ![VU meter screensaver](docs/screenshots/saver-vu.png) |
| **NASA Image of the Day slideshow** | **PC screensaver: pipes** |
| ![NASA slideshow screensaver](docs/screenshots/saver-nasa.png) | ![Pipes screensaver](docs/screenshots/saver-pipes.png) |
| **PC screensaver: 3D maze** | **PC screensaver: code rain** (mirrored katakana; the station logo and what plays in the corner) |
| ![3D maze screensaver](docs/screenshots/saver-maze.png) | ![Code rain screensaver](docs/screenshots/saver-matrix.png) |

Captured from a running board with `GET /api/screenshot` (`?page=player|weather|news|clock|pl|eq|pod|cfg|about|saver`,
optional `&wait=ms`), which returns the screen as a BMP.

### Clock skins

| RGB LED | Grey LCD |
|---|---|
| ![RGB LED clock](docs/screenshots/clock-led.png) | ![Grey LCD clock](docs/screenshots/clock-lcd.png) |
| **Flip cards** | **Nixie tubes** |
| ![Flip clock](docs/screenshots/clock-flip.png) | ![Nixie tube clock](docs/screenshots/clock-nixie.png) |
| **Weather station** (Home city, 3-day forecast) | **Analog + calendar** |
| ![Weather station clock](docs/screenshots/clock-weather.png) | ![Analog clock with calendar page](docs/screenshots/clock-analog.png) |
| **News ticker** (exchange rates with daily change, scrolling headlines; needs a news feed) | **Tap the time to change its colors** (kept until changed again) |
| ![LED news ticker clock](docs/screenshots/clock-ticker.png) | ![The ticker's eight color palettes](docs/screenshots/clock-ticker-palettes.png) |

Rendered from the firmware's own drawing code (`components/ui_retro/clock_face.cpp`) with LVGL on a desktop, in the
panel's 16-bit color; the real screen's colors and glow will differ a little.

## Build and flash

```sh
. ../toolchain/activate.sh        # ESP-IDF v6.1.1
idf.py set-target esp32s3         # once per fresh checkout
idf.py build
idf.py -p /dev/cu.usbmodem* flash monitor   # macOS
idf.py -p /dev/ttyACM0 flash monitor        # Linux
tools/host_tests.sh               # pure-logic tests on the host (parsers, JSON, HLS, pixel art)
```

The console runs on USB Serial/JTAG, so use the board's native USB port.

To flash a release without building, from the browser (Chrome, Edge, Firefox 151+) or a Linux / macOS terminal, follow
[Flash](https://gcanosa.github.io/winesp32/#flash) on the project page. On Linux your user must be in the `dialout` group
(`uucp` on Arch), and Ubuntu's snap Firefox can't reach serial ports.

## First boot

1. Open **Diagnostics** from CFG > Display (or set `CONFIG_WINESP_BOOT_DIAGNOSTICS` in menuconfig to boot into it on a new
   board). Work through the checks below, then press Exit to reach the Player.
2. With no saved network, the **Wi-Fi setup** opens: pick a scanned network, or type a hidden one, and enter the password.
   For bench work you can also set a first-boot network in `idf.py menuconfig` → *WinESP32* (it is saved in `sdkconfig`,
   which is not committed).
3. Once connected, the title bar shows the IP. Open `http://<ip>/` for the Web Console.

Data lives on the microSD card under `/sdcard/winesp/` (`settings.json`, `stations.json`, `podcasts.json`, `resume.json`).
With no card it falls back to LittleFS (`storage` partition) and NVS. Wi-Fi credentials are only ever stored in NVS.

## Hardware checks

Values marked `VERIFY` in `include/board_config.h` are guesses from the pin table. Check them in this order and fix the constant
if one is wrong:

| Check | If wrong |
|---|---|
| Image upright, not mirrored | `LCD_SWAP_XY`, `LCD_MIRROR_X/Y` |
| Colors correct: readouts phosphor green, not magenta; chassis grey-blue | `LCD_INVERT_COLOR`, `LCD_BGR_ORDER` |
| Tapping the TL/TR/BL/BR corner marks shows matching TOUCH coordinates in Diagnostics | `TOUCH_SWAP_XY`, `TOUCH_MIRROR_X/Y` |
| Taps land where the finger is | Calibrate touch (below) |
| One encoder detent = one step | `ENCODER_STEPS_PER_DETENT` (4 or 2) |
| Diagnostics SD line says "mounted at /sdcard" | `SD_D0_PIN`..`SD_D3_PIN` order |
| No ES8311 error in the boot log | `ES8311_I2C_ADDR` (0x18 or 0x19) |
| Diagnostics Play (`TEST_STREAM_URL`) is heard from the speaker and AUDIO shows `playing` | amp enable (IO1, active low), I2S pins |
| BAT pin voltage matches a meter (only with a battery fitted) | `BATTERY_DIVIDER_RATIO`, `BATTERY_FITTED` |

### Calibrate touch

For a similar board whose touch is mirrored, turned or off by some pixels. Hold the **BOOT** key for 3 seconds, or use
Web Console → System → Calibrate touch, or CFG > Display. Tap the four crosses, check that the dot follows your finger, and
press Keep. Without Keep the previous calibration comes back by itself. It is stored on the board (NVS), so it survives
updates. It can't help when the touch controller is a different chip or wired to other pins (`touch init failed` in the log).

After that, run the "Verify on hardware" items for each phase in `plan/TODO.md`.

## OTA

Build, then upload `build/winesp32.bin` from Web Console → System → Firmware. Playback stops, the image goes to the other slot,
and the device reboots. The new firmware stays only once Wi-Fi comes up within `OTA_VALIDATE_TIMEOUT_S` (60 s). A crash or a
timeout boots the previous slot again.

To test rollback, flash a build that never connects (for example, one with a wrong first-boot network after
`idf.py erase-flash`), or one that aborts in `app_main` before `validate_ota()`. Then confirm the device comes back on the
old slot. The System tab shows the running slot.

## Stability

Every minute the log prints one `health` line: internal heap free, its minimum and largest block, PSRAM free and minimum,
audio state, buffer level and uptime. For a long-run test, play a stream overnight with `idf.py monitor | tee run.log`, then
look at the trend. Steady `min` and `largest` values mean no leak and no fragmentation. Pull the router's plug once to
check that the stream reconnects. Core dumps are written to flash, and `idf.py coredump-info` reads them after a crash.

## License

MIT, see `LICENSE`. Bundled fonts keep their own terms: Montserrat under the SIL Open Font License (`fonts/OFL.txt`),
Unscii in the public domain, the heart and moon icons from Font Awesome 5 Free (SIL Open Font License, the same
font LVGL's built-in symbols come from). Country flags (`components/ui_retro/countries.cpp`, generated from flagcdn.com)
are public domain.
