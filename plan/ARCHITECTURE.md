# Architecture: tasks, cores and memory

Board: ES3C40P (ESP32-S3-N16R8: 16 MB flash, 8 MB octal PSRAM). Pins in `include/board_config.h`, task numbers in `include/app_config.h`.

## Audio data path

```
[stream task, core 0]                         [audio task, core 1]
esp_http_client (HTTP/HTTPS, redirects, ICY) ─▶ PSRAM ring buffer ─▶ esp_audio_codec (MP3/AAC) ─▶ volume/downmix ─▶ i2s_channel_write
                     │                          512 KB default        decode buffers in internal RAM          │
                     └─ ICY metadata ─▶ player state (mutex) ◀─ spectrum (19 bands) ───────────────────────────┘
                                                     │
                                         read by LVGL timer + web status
```

- Onboard output: I2S (MCLK on) → ES8311 codec (set up over the shared I2C bus via `esp_codec_dev`) → FM8002E amp (enable IO1, active low).
- External output: I2S without MCLK → 2× MAX98357A or PCM5102A on IO21/IO43/IO44. Chosen at runtime by `app::AudioOutput`; one driver, two pin sets.
- Decoding starts once `STREAM_PREBUFFER_MS` of audio is buffered (from `icy-br`, capped at `STREAM_PREBUFFER_BYTES`); if the ring buffer runs dry, the state goes to BUFFERING and the I2S channel plays silence instead of stopping.

## Tasks

| Task | Core | Prio | Stack | Notes |
|---|---|---|---|---|
| Wi-Fi / lwIP (IDF) | 0 | IDF default | IDF | — |
| `stream` | 0 | 8 | 8 KB | HTTP(S) reader → ring buffer, reconnect with backoff. TLS needs the 8 KB. |
| `httpd` (IDF) | 0 | 5 | 8 KB | Web Console + REST API. OTA upload runs in its handler. |
| `net` | 0 | 3 | 8 KB | One job queue for weather, geocoding, IP geolocation, podcast search and RSS. One at a time, so only one TLS session's memory is in use. Refreshes (`post_background`: news, one job per feed; weather; rates) run only when no user request (`post`) waits. |
| `audio` | 1 | 10 | 8 KB | Decode + I2S write. Highest app priority, alone on core 1. |
| `lvgl` (esp_lvgl_port) | 0 | 4 | 16 KB | UI rendering; reads player/weather state snapshots under a mutex. On core 1 its drawing starved the I2S DMA and cut the audio on every screen switch. |
| `settings` | 0 | 1 | 6 KB | Debounced save: waits until there have been no changes for 2 s, then writes JSON to SD and NVS. |
| main | — | — | 8 KB | Init only. Marks the OTA image valid, then returns. |

No task for the encoder, touch, backlight or battery: the encoder uses PCNT plus a GPIO for the switch, touch is polled by the LVGL input device, and battery/Wi-Fi icons refresh from an LVGL timer every few seconds.

## Memory

Internal SRAM (~320 KB usable) is reserved for things that must not stall:
- Task stacks (6 × 8 KB) and decoder working state.
- LCD draw buffers: 2 × 480 × 40 × 2 B = 75 KB, DMA-capable.
- I2S DMA descriptors/buffers (~24 KB).
- `CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL` keeps 64 KB of internal RAM free for DMA.

PSRAM (8 MB) holds everything big or slow:
- Stream ring buffer (512 KB, configurable 256 KB–1 MB).
- HTTP/JSON/RSS response buffers (RSS capped at 2 MB per feed).
- Weather cache (4 cities), station list, podcast/episode lists.
- LVGL object heap (`LV_USE_CLIB_MALLOC` → `malloc` → PSRAM for allocations over 4 KB).
- Wi-Fi/lwIP buffers (`SPIRAM_TRY_ALLOCATE_WIFI_LWIP`) and mbedTLS buffers (`MBEDTLS_EXTERNAL_MEM_ALLOC`).

## Shared state

One `PlayerState` struct guarded by a mutex. Writers: the audio/stream tasks and command handlers. Readers: LVGL timer and the web status endpoint, which take copies. Commands (play, stop, tune, volume) go through one FreeRTOS queue to the audio side, so UI, encoder and web all control playback the same way.

## Storage

- SD card (SDMMC 4-bit, FAT) at `/sdcard`: primary JSON files for settings, stations, subscriptions and resume positions.
- LittleFS `storage` partition at `/storage`: Web Console assets, plus fallback copies of the JSON files when no card is present.
- NVS (64 KB): Wi-Fi credentials and small settings, always available.

## OTA

`POST /api/ota` streams into `esp_ota_write()` in 4 KB chunks. Before writing, it stops playback, pauses `stream` and `net`, and frees the ring buffer. After `esp_ota_end()` it switches the boot partition and reboots. On the next boot, `app_main` calls `esp_ota_mark_app_valid_cancel_rollback()` once Wi-Fi, display and storage are up. If that doesn't happen within `OTA_VALIDATE_TIMEOUT_S`, the device restarts and the bootloader rolls back.
