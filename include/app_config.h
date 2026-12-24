#pragma once
// Runtime defaults, API endpoints, task layout and buffer sizes. Pins live in board_config.h.
// Values marked "default" are first-boot values; the user can change them later (stored on SD / NVS).

#include <cstddef>
#include <cstdint>

namespace app {

// ---------------------------------------------------------------- identity
inline constexpr char DEVICE_NAME[] = "winesp";            // DHCP hostname (no mDNS)
inline constexpr char FALLBACK_AP_SSID[] = "WINESP-SETUP";  // the board's own AP: no Wi-Fi configured, or none reachable
inline constexpr char AP_PASSWORD_KEY[] = "ap_pw";      // NVS: the AP's WPA2 password, made once per board
inline constexpr int AP_PASSWORD_LEN = 8;
inline constexpr int WIFI_FALLBACK_AP_S = 180;          // a saved network failing this long opens the AP too
inline constexpr char AP_ADDRESS[] = "192.168.4.1";
inline constexpr int WIFI_RECONNECT_MIN_MS = 1000;     // backoff doubles up to the max
inline constexpr int WIFI_RECONNECT_MAX_MS = 30000;
inline constexpr char NTP_SERVER[] = "pool.ntp.org";  // default; settings.ntp_server overrides it

// ---------------------------------------------------------------- audio
enum class AudioOutput : uint8_t { OnboardCodec, ExternalI2S };  // see board_config.h for both pin sets
enum class ChannelMode : uint8_t { Stereo, MonoDownmix };
enum class AlarmTone : uint8_t { Classic, Chime, Buzzer, None };  // synthesized in audio_logic; None: a silent reminder
inline constexpr AudioOutput DEFAULT_AUDIO_OUTPUT = AudioOutput::OnboardCodec;
inline constexpr ChannelMode DEFAULT_CHANNEL_MODE = ChannelMode::MonoDownmix;  // onboard speaker is mono
inline constexpr int DEFAULT_VOLUME = 60;              // 0..100
inline constexpr int MAX_VOLUME = 100;                 // cap for small speakers
inline constexpr size_t STREAM_RING_BYTES = 512 * 1024; // PSRAM; spec range 256 KB..1 MB
inline constexpr int STREAM_PREBUFFER_MS = 5000;       // start decoding once this much audio is buffered...
inline constexpr size_t STREAM_PREBUFFER_BYTES = 64 * 1024; // ...or this much when the bitrate is unknown
// New-episode alerts for subscribed podcasts: checked once at boot (when Wi-Fi is up) and then this often per show, with the news feeds;
// a show whose feed didn't answer is asked again at the next news refresh.
inline constexpr int64_t PODCAST_CHECK_S = 12 * 3600;
inline constexpr size_t PODCAST_PEEK_BYTES = 64 * 1024;  // read from each feed: the newest episodes come first (a Range request, where the server takes one)
inline constexpr size_t PODCAST_NEW_PER_SHOW = 3;        // at most this many alerts per show
inline constexpr size_t PODCAST_MAX_CHECKED = 12;        // subscriptions looked at per check
inline constexpr int NET_RETRIES = 2;  // net::get asks again this many times after a gateway error or a dropped connection
inline constexpr int STREAM_HTTP_TIMEOUT_MS = 8000;    // a read stalled this long counts as a dropped connection
// Longer than the prebuffer: a server with no burst takes STREAM_PREBUFFER_MS just to refill after an underrun.
inline constexpr int STREAM_STARVED_RECONNECT_MS = STREAM_PREBUFFER_MS + 5000;  // rebuffering this long: slower than real
                                                         // time on a live connection, so reconnect (a fresh one bursts)
// Preloaded stations: copied into stations.json on first boot, then managed in PL / the Web Console.
struct StationDef {
    const char *name, *genre, *url;
};
inline constexpr StationDef DEFAULT_STATIONS[] = {
    {"Groove Salad", "Downtempo", "http://ice1.somafm.com/groovesalad-128-mp3"},
    {"Drone Zone", "Ambient", "http://ice1.somafm.com/dronezone-128-mp3"},
    {"Secret Agent", "Lounge", "http://ice1.somafm.com/secretagent-128-mp3"},
    {"Underground 80s", "80s", "http://ice1.somafm.com/u80s-128-mp3"},
    {"Deep Space One", "Space", "http://ice1.somafm.com/deepspaceone-128-mp3"},
    {"DEF CON Radio", "Electronic", "http://ice1.somafm.com/defcon-128-mp3"},
    {"FIP", "Eclectic", "https://stream.radiofrance.fr/fip/fip.m3u8?id=radiofrance"},  // HLS, AAC in MPEG-TS
};
inline constexpr const char *TEST_STREAM_URL = DEFAULT_STATIONS[0].url;  // diagnostics screen's Play button
inline constexpr char STREAM_USER_AGENT[] = "winesp32/1.0";  // some stream servers reject requests without one
inline constexpr int STREAM_RECONNECT_MIN_MS = 1000;   // backoff doubles up to the max
inline constexpr int STREAM_RECONNECT_MAX_MS = 30000;
// A station that hasn't started playing this long after it was picked (or that the server refuses) is marked offline
// (red in the lists) and the next one is tried; after this many in a row it stays put, retrying (network down).
inline constexpr int STATION_OFFLINE_MS = 20000;
inline constexpr int STATION_SKIP_MAX = 3;
inline constexpr int TRACK_SKIP_MAX = 10;  // unplayable tracks passed over in a row (a folder of nothing but them)
inline constexpr int STREAM_MAX_REDIRECTS = 8;         // podcast tracking chains (podtrac, spotify...) run to 5
inline constexpr size_t PLAYLIST_MAX_BYTES = 128 * 1024; // HLS playlists of long live windows run to tens of KB
inline constexpr int HLS_MAX_BANDWIDTH = 400'000;       // bits/s: the best audio variant up to this (320 kbps plus TS overhead)
inline constexpr unsigned MP3_SILENT_BYTES = 4096;     // MP3 read without a sound before a new decoder is opened (a frame is 1441 at most)
inline constexpr int HLS_RESTART_FAILURES = 4;         // live HLS: failed tries in a row before starting over from the station's address
inline constexpr int HLS_STALE_MS = 30000;              // live HLS: this long (or 4 target durations) without a new segment does too
inline constexpr int HLS_LIVE_START_TARGETS = 3;       // live HLS starts this many target durations (by #EXTINF) behind the newest (RFC 8216 6.3.3)
inline constexpr int SAVER_BUFFER_FULL_MS = 30000;   // the Art / VU savers' buffer bar on a stream is full at this much audio
inline constexpr int HLS_LIVE_PREBUFFER_MS = 12000;   // live HLS plays (and replays after an underrun) once this much is buffered
inline constexpr int SPECTRUM_BANDS = 19;
inline constexpr int SCOPE_POINTS = 64;
// Needle VU meters: the level (dBFS of RMS x sqrt 2, a sine peak) that reads 0 VU. Raise it if loud stations pin the
// needles in the red, lower it if quiet ones barely move them.
inline constexpr float NEEDLE_VU_ZERO_DB = -9.0f;
inline constexpr size_t AUDIO_SLICE_FRAMES = 1152;  // decoded audio goes out (and is metered) this much at a time: one MP3 frame  // oscilloscope trace: waveform samples per refresh
// Graphic equalizer: ten classic bands, +/-12 dB each, plus a preamp. Peaking biquads in the audio task.
inline constexpr int EQ_BANDS = 10;
inline constexpr int EQ_FREQS[EQ_BANDS] = {60, 170, 310, 600, 1000, 3000, 6000, 12000, 14000, 16000};
inline constexpr int EQ_MAX_DB = 12;
inline constexpr float EQ_Q = 1.2f;                    // band width; ~1 octave, neighbours overlap a little
inline constexpr int EQ_CUSTOM_MAX = 8;                // saved custom presets (EQ > PRESETS > Save current...)
inline constexpr int EQ_CUSTOM_NAME_MAX = 16;          // bytes of a custom preset name
struct EqPreset { const char *name; int preamp; int8_t bands[EQ_BANDS]; };
inline constexpr EqPreset EQ_PRESETS[] = {
    {"Flat",      0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Rock",     -3, {5, 3, -2, -4, -1, 2, 5, 6, 6, 6}},
    {"Pop",      -2, {-1, 2, 4, 5, 3, 0, -1, -1, -1, -1}},
    {"Jazz",     -2, {3, 2, 0, 2, -1, -1, 0, 2, 3, 3}},
    {"Classical", 0, {0, 0, 0, 0, 0, 0, -4, -4, -4, -6}},
    {"Dance",    -4, {7, 5, 2, 0, 0, -3, -4, -4, 0, 0}},
    {"Bass",     -5, {8, 7, 5, 2, 0, 0, 0, 0, 0, 0}},
    {"Treble",   -5, {-6, -6, -6, -2, 1, 5, 8, 9, 9, 9}},
    {"Speech",   -1, {-6, -4, 0, 3, 4, 4, 2, 0, -2, -4}},  // podcasts on a small speaker
    {"Loudness", -5, {6, 4, 0, 0, -2, 0, -1, 4, 6, 6}},
};
inline constexpr int PODCAST_SEEK_SHORT_S = 15;
inline constexpr int PODCAST_SEEK_LONG_S = 30;
inline constexpr int PODCAST_SPEEDS[] = {100, 125, 150, 175, 200};  // percent, the pitch stays
inline constexpr int RESUME_SAVE_INTERVAL_S = 15;      // how often the playback position is persisted

// ---------------------------------------------------------------- display / UI
inline constexpr int DEFAULT_BRIGHTNESS = 80;          // 0..100
inline constexpr int MIN_BACKLIGHT = 5;                // % of backlight at brightness 0: dim, but the screen can still be read
inline constexpr int LVGL_DRAW_BUF_LINES = 20;         // 2 buffers x 480 x 20 x 2 B, internal DMA RAM (40 left too little internal RAM)
inline constexpr int ENCODER_LONG_PRESS_MS = 600;
inline constexpr int DEFAULT_SCREENSAVER_MIN = 5;      // 0 = disabled
inline constexpr int DIM_BRIGHTNESS = 3;               // % after settings.dim_min idle; VERIFY on the panel (too low = black)
inline constexpr bool DEFAULT_SCREENSAVER_DURING_PLAYBACK = false;
inline constexpr int DEFAULT_SCREENSAVER_CYCLE_S = 20;  // screensaver step: next city, next card in Tour mode, next NASA photo
// NASA screensaver: Image of the Day photos, resized by NASA's image server to the screen (~40 KB each), kept only
// in PSRAM while it runs. The feed is fetched again after NASA_FEED_MAX_AGE_S.
inline constexpr char NASA_FEED_URL[] = "https://www.nasa.gov/feeds/iotd-feed/";
inline constexpr size_t NASA_FEED_MAX_BYTES = 192 * 1024, NASA_PHOTO_MAX_BYTES = 192 * 1024;
inline constexpr int NASA_MAX_PHOTOS = 60;
inline constexpr int NASA_FEED_MAX_AGE_S = 6 * 3600;
inline constexpr int NASA_FADE_STEPS = 32;       // crossfade: 32 alpha steps (RGB565 blend resolution)
inline constexpr int NASA_FADE_FRAME_MS = 100;   // x 32 = a 3.2 s fade (the SPI link redraws ~15 full frames a second)
inline constexpr int ART_COVER_PX = 320;             // the cover saver: iTunes artwork asked at the screen height
inline constexpr size_t ART_COVER_MAX_BYTES = 256 * 1024;
// A card file's own cover (the MP3's ID3 picture, else cover/folder/front .jpg/.png beside it): read up to this size.
inline constexpr size_t ART_LOCAL_MAX_BYTES = 1024 * 1024;
// Cover art, radio with no song title: the station's logo (radio-browser's favicon URL, kept in the station list; the
// picture itself is downloaded when the saver needs it and never stored). PNG or JPEG only, within these limits.
inline constexpr size_t LOGO_MAX_BYTES = 128 * 1024;
inline constexpr int LOGO_MAX_AREA = 256 * 256;        // JPEG: decoded pixels, scaled down by libjpeg to fit
inline constexpr int LOGO_PNG_MAX_AREA = 512 * 512;    // PNG can't be scaled while decoding: RGBA 1 MB, up to 3x that with the
                                                       // decoder's scratch, all PSRAM (~3.6 MB free while playing); 369 px logos are common
inline constexpr size_t LOGO_URL_MAX = 320;            // longer favicon URLs are dropped (Virgin Radio Italy's have 275)
inline constexpr int ART_FADE_MS = 700;              // cover and panel colors crossfade
inline constexpr int ART_RETRY_S = 60;               // no cover came (offline, or the search found none): ask again
inline constexpr int NASA_RETRY_S = 30;          // after a failed photo download
// UI languages (device and Web Console). [0] is the default and the fallback for missing text. Adding one: a table
// in ui_retro/i18n.cpp, the code in tools/gen_flags.py LANGS (country names), and a dictionary in web/console.js.
struct Language { const char *code, *name; };
inline constexpr Language LANGUAGES[] = {{"en", "English"}, {"es", "Espa\xC3\xB1ol"}};

// ---------------------------------------------------------------- clock and alarms
inline constexpr int MAX_ALARMS = 8;
inline constexpr int ALARM_SNOOZE_MIN = 9;             // the classic clock-radio snooze
inline constexpr int SLEEP_FADE_S = 30;                // the music fades out over the last seconds before the sleep timer powers off
inline constexpr int ALARM_RING_MAX_MIN = 10;          // an unanswered alarm stops by itself
inline constexpr int ALARM_STREAM_TIMEOUT_S = 15;      // a radio alarm that isn't playing by then rings its tone instead
inline constexpr int ALARM_MIN_VOLUME = 40;            // an alarm is never quieter than this (percent)
inline constexpr int ALARM_RAMP_S = 30;                // an alarm rises from quiet to full over this ...
inline constexpr int ALARM_RAMP_START_PERCENT = 25;    // ... starting at this much of its loudness
inline constexpr int ALARM_DUCK_PERCENT = 15;          // music already playing drops to this under the alarm tone
inline constexpr int ALARM_DUCK_GLIDE_MS = 500;        // full-scale glide of the duck, down and back up (no clicks)
inline constexpr int REMINDER_MAX_LEN = 100;          // bytes of an alarm's / timer's reminder text
inline constexpr int ALARM_PREVIEW_MS = 3000;          // a tone picked in the alarm editor plays this long
// Time zones offered in the UI as POSIX TZ strings (newlib). settings.timezone "" = automatic: the home city's UTC
// offset from Open-Meteo, refreshed with the weather, so DST changes follow within one refresh.
struct TimeZone { const char *name, *posix; };
inline constexpr TimeZone TIME_ZONES[] = {
    {"UTC", "UTC0"},
    {"London, Lisbon", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Madrid, Paris, Berlin, Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Athens, Helsinki, Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Moscow, Istanbul", "<+03>-3"},
    {"Dubai", "<+04>-4"},
    {"India", "IST-5:30"},
    {"Bangkok, Jakarta", "<+07>-7"},
    {"China, Singapore, Perth", "CST-8"},
    {"Tokyo, Seoul", "JST-9"},
    {"Sydney, Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"Buenos Aires, Montevideo, S\xC3\xA3o Paulo", "<-03>3"},
    {"Santiago", "<-04>4<-03>,M9.1.6/24,M4.1.6/24"},
    {"Caracas, La Paz", "<-04>4"},
    {"Bogot\xC3\xA1, Lima, Quito", "<-05>5"},
    {"Mexico City", "CST6"},
    {"New York, Toronto", "EST5EDT,M3.2.0,M11.1.0"},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"Los Angeles, Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
};

// ---------------------------------------------------------------- weather
inline constexpr int MAX_CITIES = 4;                   // home + 3
inline constexpr int DEFAULT_WEATHER_REFRESH_MIN = 30; // 30..60
inline constexpr int FORECAST_DAYS = 4;
inline constexpr int CLOCK_CITY_S = 10;  // Weather clock face: seconds per city when several are set
inline constexpr char OPEN_METEO_FORECAST_URL[] = "https://api.open-meteo.com/v1/forecast";
inline constexpr char OPEN_METEO_GEOCODING_URL[] = "https://geocoding-api.open-meteo.com/v1/search";
inline constexpr char IP_GEO_URL[] = "https://ipwho.is/";
inline constexpr char IP_GEO_FALLBACK_URL[] = "http://ip-api.com/json/";  // free tier is HTTP only

// ---------------------------------------------------------------- weather radar (RainViewer: free for personal use,
// past 2 hours only, zoom <= 7, 100 requests a minute)
inline constexpr char RADAR_MAPS_URL[] = "https://api.rainviewer.com/public/weather-maps.json";
inline constexpr int RADAR_ZOOM = 6;               // the screen then spans about 430 x 230 km at 40 degrees
inline constexpr int RADAR_TILE_PX = 512;          // one picture per frame, centred on the city
inline constexpr char RADAR_STYLE[] = "2/1_0";     // Universal Blue, smoothed, no snow colors
inline constexpr int RADAR_FRAMES = 13;            // 10 minutes apart; 3..100 KB of PSRAM each (packed)
// The firmware runs from PSRAM, which leaves ~2.2 MB: frames kept for a screensaver are capped, and loading stops (with the
// newest frames) rather than leaving less than the floor.
inline constexpr size_t RADAR_CACHE_BYTES = 768 * 1024;
inline constexpr size_t RADAR_PSRAM_FLOOR = 512 * 1024;
inline constexpr int RADAR_FRAME_MS = 500;
inline constexpr int RADAR_RELOAD_MS = 10 * 60 * 1000;
inline constexpr size_t RADAR_MAX_BYTES = 512 * 1024;

// ---------------------------------------------------------------- podcasts
inline constexpr char ITUNES_SEARCH_URL[] = "https://itunes.apple.com/search";
// Google's favicon service, no key: answers 404 (with a generic globe) for a site it has no icon for, and that is skipped.
inline constexpr char FAVICON_URL[] = "https://www.google.com/s2/favicons?domain=";
// wsrv.nl (open source, free, no key; logs IPs 7 days): the last resort for a logo nothing else could give, resized and
// re-encoded as PNG. Only asked after the station's own link and the favicon service failed.
inline constexpr char LOGO_PROXY_URL[] = "https://wsrv.nl/?url=";
inline constexpr char DEEZER_SEARCH_URL[] = "https://api.deezer.com/search";  // no key; the cover when iTunes has none
inline constexpr char PODCAST_INDEX_URL[] = "https://api.podcastindex.org/api/1.0";
inline constexpr char FYYD_URL[] = "https://api.fyyd.de/0.2";
inline constexpr char RADIO_BROWSER_URL[] = "https://all.api.radio-browser.info/json";  // free, no key, ~65k stations
// SHOUTcast's own directory (the website's endpoints: POST only, no key, not an official API, so it may change). A
// result plays through its tune-in playlist, which always names the station's current server.
inline constexpr char SHOUTCAST_DIR_URL[] = "https://directory.shoutcast.com";
inline constexpr char SHOUTCAST_TUNEIN_URL[] = "https://yp.shoutcast.com/sbin/tunein-station.m3u?id=";
inline constexpr int RADIO_SEARCH_LIMIT = 40;          // asked for; non-playable codecs are dropped from these
inline constexpr int RADIO_COUNTRIES_SHOWN = 80;       // Browse > Country: the countries with the most stations (+ home)
// Browse genres: label shown, radio-browser tag (matched as a substring, so "jazz" also finds "smooth jazz").
// Curated because the raw tags are noisy ("usa", "music", "radio" are among the most used).
struct Genre { const char *label, *tag; };
inline constexpr Genre RADIO_GENRES[] = {
    {"Pop", "pop"}, {"Rock", "rock"}, {"Jazz", "jazz"}, {"Classical", "classical"},
    {"Electronic", "electronic"}, {"Chillout", "chillout"}, {"Ambient", "ambient"}, {"Hip-hop", "hip hop"},
    {"Latin", "latin"}, {"Oldies", "oldies"}, {"80s", "80s"}, {"Metal", "metal"},
    {"Country", "country"}, {"Blues", "blues"}, {"Reggae", "reggae"}, {"News", "news"},
};
inline constexpr size_t RSS_MAX_BYTES = 4 * 1024 * 1024;   // a feed is parsed as it arrives (never held): cap on what is read
inline constexpr int RSS_MAX_EPISODES = 50;

// ---------------------------------------------------------------- songs heard, lyrics
inline constexpr int SONG_LOG_AFTER_S = 20;            // a song is logged once it was on this long (not while zapping)
inline constexpr int SONG_LOG_MAX = 200;               // songs, and as many kept (hearted) ones on top
inline constexpr int SONG_REPEAT_S = 30 * 60;          // the same song on the same station again this soon is the same play
inline constexpr char LRCLIB_URL[] = "https://lrclib.net/api";  // free, no key
inline constexpr char TRITON_URL[] = "https://np.tritondigital.com/public/nowplaying";  // when a StreamTheWorld station's song began, no key
inline constexpr int LYRICS_CUE_LAG_MAX_MS = 120000;    // how far behind that clock a station's audio can be (15 to 82 s seen)
inline constexpr size_t LYRICS_MAX_BYTES = 384 * 1024;  // a search answer: up to 20 versions, ~12 KB each
inline constexpr int LYRICS_RETRY_S = 60;              // no answer (offline): ask again
inline constexpr int LYRICS_BREAK_MS = 3000;           // a pause in the singing this long counts down in dots
inline constexpr int LYRICS_NUDGE_MS = 500;            // the - and + buttons
// Stations that send their titles steadily late, measured against LRCLIB's times over 40 minutes. Others are within a
// second or two, or get their correction from the user's tap.
struct LateTitles { const char *url; int ms; };  // part of the stream URL; on top of LYRICS_TITLE_LATE_MS
inline constexpr LateTitles LYRICS_LATE[] = {
    {"://icy.unitedradio.it/", 8500},     // the Virgin Radio Italy streams
    {".ihrhls.com/", 10500},              // iHeartRadio HLS: titles only change every 10 s segment, 7.6 to 12.8 s late on Q104.3
    {".xdevel.com/audio32s975552", 7500}, // Radio Cuore
    {".radioparadise.com/", 4500},
};
inline constexpr int LYRICS_TITLE_LATE_MS = 600;       // radio: titles come this long after the song starts (measured on 5 stations)
inline constexpr int LYRICS_TAP_LATE_MS = 600;         // a line is tapped this long after it is heard
inline constexpr int LYRICS_LEAD_MS = 600;             // a line lights up this long before it is sung: time to read it
inline constexpr int LYRICS_STATION_MAX_MS = 15000;    // a bigger correction is this song's (another version), not the station's

// ---------------------------------------------------------------- exchange rates (Ticker clock face, rates.h)
inline constexpr int RATES_REFRESH_MIN = 30;
inline constexpr int FETCH_RETRY_MIN = 5;  // news and rates, when nothing at all could be fetched
inline constexpr char FRANKFURTER_URL[] = "https://api.frankfurter.dev/v1/";                         // + "2026-11-24..?base=EUR&symbols=USD"
inline constexpr char DOLAR_API_URL[] = "https://dolarapi.com/v1/dolares/";                         // + "oficial" / "blue"
inline constexpr char ARGENTINA_DATOS_URL[] = "https://api.argentinadatos.com/v1/cotizaciones/dolares/";  // + "blue/2026/12/03"

// ---------------------------------------------------------------- news
inline constexpr int NEWS_MAX_FEEDS = 8;
inline constexpr int DEFAULT_NEWS_REFRESH_MIN = 30;    // 15, 30, 60 or 120
inline constexpr int DEFAULT_NEWS_MAX_ITEMS = 30;      // headlines kept across all feeds (20, 30 or 50)
inline constexpr bool DEFAULT_NEWS_MARK_NEW = true;    // NEW badge on headlines that arrived since the card was last seen
inline constexpr size_t NEWS_FEED_MAX_BYTES = 512 * 1024;  // per feed download; a cut-off feed still yields its first items
inline constexpr size_t NEWS_TITLE_MAX_BYTES = 200;
inline constexpr size_t NEWS_SUMMARY_MAX_BYTES = 480;
inline constexpr int64_t NEWS_NEW_MAX_AGE_S = 24 * 3600;  // a headline stops being NEW this long after it was published, viewed or not
// CFG > ABOUT credits.
inline constexpr uint32_t BOOT_CHIME_MS = 3200;  // assets/boot_chime.mp3 (tools/gen_boot_chime.py): the splash stays up this long
// Power off (audio::farewell): the music fades out, assets/off_chime.pcm (tools/gen_boot_chime.py) comes in over its tail.
inline constexpr uint32_t OFF_FADE_MS = 3000;
inline constexpr uint32_t OFF_CHIME_AT_MS = 1600;  // the music is then at a fifth of its level, and still fading
inline constexpr uint32_t OFF_CHIME_RATE = 22050;
inline constexpr int OFF_CHIME_MIN_VOLUME = 35;    // percent: never quieter than this (volume 0 still mutes it)
inline constexpr uint32_t SPLASH_MIN_MS = 2500;  // the boot splash shows at least this long, its bar filling over it
inline constexpr const char *ABOUT_AUTHOR = "Gerardo Canosa";
inline constexpr const char *ABOUT_EMAIL = "gera2k5@proton.me";
inline constexpr const char *ABOUT_REPO_URL = "https://github.com/gcanosa/winesp32";
// About: tapping the logo plays this short jingle (fetched when About opens, kept in PSRAM), then the music returns.
inline constexpr char ABOUT_JINGLE_URL[] = "https://www.myinstants.com/media/sounds/winamp-it-really-whips-the-llamas-ass.mp3";
inline constexpr uint32_t ABOUT_JINGLE_MAX_MS = 15000;  // stop waiting for it to end
inline constexpr uint32_t ABOUT_JINGLE_WAIT_MS = 5000;  // a tap before it arrived still plays it, if this recent
inline constexpr size_t ABOUT_JINGLE_MAX_BYTES = 256 * 1024;  // fetched once a boot into PSRAM (the clip is ~43 KB)
inline constexpr uint32_t NEWS_SLIDE_MS = 9000;          // News card slides: time on each headline

// ---------------------------------------------------------------- storage
inline constexpr char SD_MOUNT[] = "/sdcard";
inline constexpr char LFS_MOUNT[] = "/storage";        // LittleFS "storage" partition: data files without an SD card
inline constexpr char LFS_PARTITION[] = "storage";
inline constexpr char NVS_NAMESPACE[] = "winesp";      // settings when no SD card
inline constexpr char SETTINGS_DIR[] = "/sdcard/winesp";
inline constexpr size_t MUSIC_UPLOAD_MAX_BYTES = 1u << 30;  // one file over POST /api/music (FAT32 tops out at 4 GB)
inline constexpr int MUSIC_MAX_ENTRIES = 500;           // per card folder in the Music browser (LVGL rows are not free)
inline constexpr int SETTINGS_SAVE_DELAY_MS = 2000;    // batch rapid changes (volume knob) into one flash write
// Data files (storage::write): on the SD card while it is in use, else in LittleFS. The internal copy is refreshed
// from RAM while nothing plays (an internal flash write pauses both cores: an audible gap), and at eject.
inline constexpr char STATIONS_FILE[] = "stations.json", PODCASTS_FILE[] = "podcasts.json", RESUME_FILE[] = "resume.json", QUEUE_FILE[] = "queue.txt",
                              PLAYLISTS_FILE[] = "playlists.json", SONGS_FILE[] = "songs.tsv";
inline constexpr const char *DATA_FILES[] = {STATIONS_FILE, PODCASTS_FILE, RESUME_FILE, QUEUE_FILE, PLAYLISTS_FILE, SONGS_FILE};
inline constexpr int PLAYLISTS_MAX = 20, PLAYLIST_ITEMS_MAX = 100;  // named lists of streams and card files (playlists.json stays small)
inline constexpr int STORAGE_POLL_S = 30;              // no card-detect pin: look for a card / check it is still there
inline constexpr int64_t STORAGE_RETRY_S = 600;  // after a copy to internal flash failed

// ---------------------------------------------------------------- web console / OTA
inline constexpr uint16_t HTTP_PORT = 80;
inline constexpr size_t OTA_CHUNK_BYTES = 4096;
inline constexpr int OTA_VALIDATE_TIMEOUT_S = 60;      // rollback if services are not up by then
// Web Console login. Open (everyone is admin) until an admin password is set in System; the password decides the
// role. Salted SHA-256 hashes in NVS (never on the card); the device's CFG > Wi-Fi > Reset login erases them.
inline constexpr const char *WEB_AUTH_KEYS[] = {"web_admin", "web_user"};  // NVS keys in NVS_NAMESPACE
inline constexpr int WEB_SESSIONS = 8;                 // logged-in browsers; the oldest is dropped when full
inline constexpr int WEB_LOGIN_FAIL_DELAY_MS = 1000;   // slows password guessing
inline constexpr size_t WEB_PASSWORD_MIN = 4;
// What the "user" role may change through POST /api/settings (EQ, units, refresh, clock look, alarms).
inline constexpr const char *WEB_USER_SETTINGS[] = {"volume", "balance", "eq_on", "eq_preamp", "eq_bands", "eq_presets", "fahrenheit",
                                                    "weather_refresh_min", "home_auto_ip", "news_refresh_min",
                                                    "news_max_items", "news_mark_new", "podcast_speed", "lyrics_words", "clock_skin", "clock_24h", "alarms"};
// Internet update (Web Console > System): the latest GitHub release, built clean by .github/workflows/release.yml.
inline constexpr char UPDATE_RELEASES_URL[] = "https://api.github.com/repos/gcanosa/winesp32/releases/latest";
inline constexpr char UPDATE_ASSET[] = "winesp32.bin";     // the release file to install
inline constexpr size_t UPDATE_RELEASE_MAX_BYTES = 64 * 1024;
inline constexpr size_t UPDATE_NOTES_MAX = 1500;            // release notes shown in the console

// ---------------------------------------------------------------- tasks (see plan/ARCHITECTURE.md)
struct TaskCfg { const char *name; uint32_t stack; int prio; int core; };  // plain ints: header stays host-compilable
// I2S DMA in internal RAM: 6 x 480 frames x 4 B = 11.5 KB, 65 ms at 44.1 kHz. It was 8 x 600 (19 KB) to bridge flash
// writes, which paused both cores; with code running from PSRAM (SPIRAM_XIP_FROM_PSRAM) they don't any more. Holds
// decoded PCM: its time depends on the sample rate, not the stream's bitrate. Raise it again if underruns appear.
inline constexpr int I2S_DMA_DESC = 6, I2S_DMA_FRAMES = 480;
inline constexpr TaskCfg TASK_AUDIO  {"audio",  8192, 10, 1};  // decode + I2S write
// LVGL on core 0, not with the audio task: drawing on core 1 starved the I2S DMA and cut the sound on every screen
// switch (underruns ~300 ms after each nav, gone with LVGL on core 0). 8 KB of stack overflowed drawing the Weather card.
inline constexpr TaskCfg TASK_LVGL   {"lvgl",  16384,  4, 0};
inline constexpr TaskCfg TASK_STREAM {"stream", 8192,  8, 0};  // HTTP(S) reader -> ring buffer
inline constexpr TaskCfg TASK_NET    {"net",    8192,  3, 0};  // weather, podcasts, geo: one job queue
inline constexpr TaskCfg TASK_SETTINGS{"settings", 6144, 1, 0}; // debounced JSON save (FAT + cJSON)
inline constexpr TaskCfg TASK_WIFI_SCAN{"wifi_scan", 4096, 2, 0}; // one-shot, started by the Wi-Fi setup screen
inline constexpr int WIFI_CONNECT_TIMEOUT_MS = 20000;                // setup screen gives up waiting after this

}  // namespace app
