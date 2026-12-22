#pragma once
// Audio engine: HTTP(S) streamer (redirects, ICY metadata, .m3u/.pls playlists) -> PSRAM ring buffer ->
// MP3/AAC(+)/M4A/OGG decoder -> downmix/EQ/volume -> I2S (onboard ES8311 or external DAC/amps), plus spectrum/VU.
// All calls are thread-safe and return immediately; the work happens in the `stream` and `audio` tasks.

#include <cstdint>
#include <optional>
#include <string>

#include "app_config.h"
#include "esp_err.h"
#include "settings.h"

namespace audio {

enum class State : uint8_t { Stopped, Connecting, Buffering, Playing, Paused, Reconnecting, Error };

inline constexpr char CARD_ERROR[] = "SD card read error";  // Status::error when the card failed, not the file

struct Status {
    State state = State::Stopped;
    std::string url;
    std::string station;       // icy-name header, if the server sends one
    std::string title;         // live ICY StreamTitle ("Artist - Song"), or a card file's ID3 tag
    std::string error;         // why, in State::Error
    const char *codec = "";    // "MP3", "AAC", "M4A", "OGG"
    int bitrate_kbps = 0;
    int sample_rate = 0;
    int channels = 0;
    int buffer_percent = 0;    // ring buffer fill
    int buffer_ms = -1;        // the same in seconds of audio (by bitrate_kbps), -1 while the bitrate is unknown
    uint32_t position_ms = 0;
    uint32_t duration_ms = 0;  // 0 for live streams or when unknown
    bool seekable = false;     // a file (Content-Length known) in MP3 or AAC: seek() and resume positions work
    int32_t title_ms = 0;      // live streams: position_ms when `title` began to be heard (< 0: before we tuned in)...
    bool title_joined = true;  // ...or, when true, the song was already on when the stream was joined (its start isn't known)
    int64_t joined_at = 0;     // live streams: the clock (epoch ms) when the audio at position 0 came in; 0 = not known, or a gap since
    bool ended = false;        // stopped because a file played to its end (for auto-next / marking played)
};

struct Levels {
    uint8_t bands[app::SPECTRUM_BANDS];  // 0..255, log-spaced 50 Hz..16 kHz
    uint8_t vu_left, vu_right;           // 0..255 (-60..0 dBFS)
    int8_t wave[app::SCOPE_POINTS];      // mono waveform for the oscilloscope, -128..127
};

esp_err_t init();  // after bsp::init() (I2C bus) and settings::init() (output, volume, ring size)

// Starts a stream or file: an http(s) URL, or "file:/sdcard/..." for one on the card (pausable in any format).
// start_ms resumes a podcast; it is honored once the bitrate is known (MP3/AAC files).
// speed: percent, 100 = as recorded (podcasts; the pitch stays). It holds for what this call starts.
void play(const std::string &url, uint32_t start_ms = 0, int speed = 100);
void set_speed(int percent);      // of what plays now; positions and seeks stay in the file's own time
// Plays an MP3 already in memory (a short clip); status().url reads "mem:". The data must stay valid until it ends.
void play_memory(const uint8_t *data, size_t size);
void stop();
// The power-off sound: what plays fades out over app::OFF_FADE_MS and the clip (mono 16-bit PCM at app::OFF_CHIME_RATE,
// valid until power off) comes in over its tail; nothing playing, the clip at once. Never quieter than
// app::OFF_CHIME_MIN_VOLUME unless muted. The music stays silent afterwards. Returns the ms until both have ended.
uint32_t farewell(const int16_t *pcm, size_t frames);
// The picture in an MP3's ID3 tag (JPEG or PNG bytes; the front cover if there are several), "" without one or
// past app::ART_LOCAL_MAX_BYTES. path: "/sdcard/...". Reads the card: not on the LVGL task.
std::string embedded_picture(const std::string &path);
// A ringing alarm, rising from quiet over app::ALARM_RAMP_S and never below app::ALARM_MIN_VOLUME. With a tone it
// sounds whatever the player is doing (stopped, buffering, paused, playing): music ducks to ALARM_DUCK_PERCENT under
// it and glides back when the alarm stops. Without one the stream being played is the alarm, and it fades in.
void alarm_start(std::optional<app::AlarmTone> tone);
void alarm_stop();
void pause();   // live streams stop instead (there is nothing to resume into); resume() reconnects them
void resume();
void seek(uint32_t position_ms);  // ignored unless Status::seekable
void set_volume(int percent);     // 0..app::MAX_VOLUME, saved to settings
int volume();
void set_balance(int balance);    // -100 (left) .. 100 (right), saved to settings; only the external output is stereo, so only it uses it
void set_fade(float gain);        // 0..1 on top of the volume, glides over ~1 s; not saved (the sleep timer's fade-out)
void set_eq(const settings::Eq &eq);  // applies within one decoded chunk, saved to settings
settings::Eq eq();

Status status();
Levels levels();

}  // namespace audio
