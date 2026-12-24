#pragma once
// Pure stream/analysis logic, kept free of ESP-IDF headers so it can be tested on the host
// (test/audio_logic_test.cpp).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app_config.h"

namespace audio::detail {

enum class Format : uint8_t { Unknown, MP3, AAC, M4A, OGG, TS, Playlist, FLAC };
const char *format_name(Format f);

// From the Content-Type header first, then the URL's file extension. Unknown means "try MP3".
Format detect_format(std::string_view content_type, std::string_view url);

// The stream URLs in an .m3u or .pls playlist (a station's servers, in order). None for HLS (#EXT-X-) playlists.
std::vector<std::string> playlist_urls(std::string_view body);
bool is_hls(std::string_view body);
// Where the deflate data of a gzip file starts (its header varies in length), 0 if this isn't one.
size_t gzip_data_offset(std::string_view body);

// The same address over plain HTTP, or "" when it must stay on TLS: not https, or carrying a token or a password.
std::string plain_http_url(std::string_view url);

// Absolute URL for a reference found in a playlist at `base` (absolute, //host, /path or relative).
std::string resolve_url(std::string_view base, std::string_view ref);

// The audio of an MPEG transport stream (an HLS segment feed), in any split of bytes. AAC (stream type 0x0F) comes out
// as the ADTS frames it carries, ready for the AAC decoder; anything else is left to the generic TS decoder. The
// built-in TS decoder lost sync on some radios (Power POP: an error on every frame) that play fine as plain ADTS.
class TsAudio {
public:
    enum class Kind : uint8_t { Unknown, Aac, Other };  // Unknown until the PAT and PMT went by
    Kind kind() const { return kind_; }
    void feed(const uint8_t *data, size_t size, std::vector<uint8_t> &adts);  // appends to adts once kind() is Aac

private:
    void packet(const uint8_t *p, std::vector<uint8_t> &adts);
    uint8_t carry_[188];
    size_t have_ = 0;  // bytes of a packet held over from the last feed
    int pmt_pid_ = -1, audio_pid_ = -1;
    Kind kind_ = Kind::Unknown;
};

// One HLS playlist (RFC 8216). A master playlist only fills `variant`; a media playlist fills the rest.
struct HlsPlaylist {
    bool master = false;
    std::string variant;      // master: the best audio-only stream up to app::HLS_MAX_BANDWIDTH, or its audio rendition
    int bandwidth = 0;        // bits/s of the chosen variant, 0 if unknown
    int target_duration = 0;  // seconds
    uint64_t media_sequence = 0;            // sequence number of segments[0]
    std::vector<std::string> segments;      // absolute URLs
    std::vector<float> durations;           // #EXTINF seconds, one per segment (0 if missing)
    std::vector<std::pair<size_t, std::string>> titles;  // {segment index, "Artist - Song" or "" from there on}; empty = none sent
    bool endlist = false;     // VOD / finished event: no more segments will appear
    bool encrypted = false;   // EXT-X-KEY with a METHOD other than NONE (unsupported)
    bool fmp4 = false;        // EXT-X-MAP: fragmented MP4 segments (unsupported)
};
HlsPlaylist parse_hls(std::string_view body, std::string_view base_url);
// "Artist - Song" from what follows "#EXTINF:10,": title="...",artist="..." (iHeartRadio and others) or a plain
// "Artist - Song". "" for ads, promos, talk and anything else.
std::string extinf_title(std::string_view text);
// Index of the segment a live playlist starts at: back from the newest until at least min_seconds of audio
// (counted by #EXTINF) lie ahead, or the oldest one in a shorter window. Counting segments instead left only
// ~5 s on a station whose session opens with 2 s ad segments: every late segment was a cut.
size_t hls_live_start(const HlsPlaylist &p, float min_seconds);

// Size of an ID3v2 tag at the start of an MP3 file (header + body + footer), 0 if there is none. Byte-offset
// seeking starts counting audio after it: a tag with cover art can hold seconds' worth of bytes.
size_t id3v2_size(const uint8_t *p, size_t n);
// Bytes taken by ID3v2 tags back to back at p (HLS packed-audio segments may carry two: Apple's and Elemental's
// timestamps; the second one reaching the AAC decoder cut the audio every segment). May be more than n.
size_t id3v2_run(const uint8_t *p, size_t n);

// "Artist - Title" from the TPE1 / TIT2 frames of an ID3v2.3 or 2.4 tag at p (the title alone without an artist, ""
// without a title or a tag). Reads only what is in p[0..n), so frames after cover art in a big tag are missed. Text
// may be Latin-1, UTF-16 or UTF-8; the result is UTF-8.
std::string id3v2_title(const uint8_t *p, size_t n);

// The image of an ID3v2.3 / 2.4 tag's APIC frame (the front cover if there are several, else the first) as {offset
// from p, length}; {0, 0} without one wholly inside p[0..n).
std::pair<size_t, size_t> id3v2_picture(const uint8_t *p, size_t n);

// "StreamTitle='Artist - Song';StreamUrl='';" -> "Artist - Song". Put through clean_title().
// A stream's title made fit to show: the record formats broadcasters' systems send (iHeartRadio, United Radio, RDS, Bauer
// Portugal's XML, Hotmix, rbb) become "Artist - Song", "" for ads, jingles and junk; other text stays as it is.
std::string clean_title(std::string_view title);
std::string icy_stream_title(std::string_view meta);
// How far into the song its title was sent, where the station says so (United Radio web channels, Global's); -1 = it doesn't.
int icy_elapsed_ms(std::string_view meta);

// Removes ICY metadata blocks from a Shoutcast/Icecast stream. After every `metaint` audio bytes the server
// sends one length byte (x16) and that many bytes of metadata.
class IcyDemux {
public:
    explicit IcyDemux(size_t metaint) : metaint_(metaint), audio_left_(metaint) {}
    // Compacts the audio bytes of buf[0..n) to its front and returns their count. When a metadata block
    // completes inside this chunk, it is stored in *meta (the last one wins) and true is returned in *got_meta.
    size_t feed(uint8_t *buf, size_t n, std::string *meta, bool *got_meta);

private:
    size_t metaint_;
    size_t audio_left_;
    size_t meta_left_ = 0;
    bool want_len_ = false;
    std::string meta_;
};

// FLAC in an Ogg container (Icecast FLAC radio, RFC "Ogg FLAC" mapping) -> a native "fLaC" stream for the FLAC decoder,
// which takes no Ogg. The first STREAMINFO is kept (marked as the last metadata block), later headers are dropped (a new
// song restarts the logical stream), and Vorbis comments give the title.
bool is_ogg_flac(const uint8_t *p, size_t n);  // the first bytes of a stream: an Ogg page carrying a FLAC header
class OggFlac {
public:
    // Appends the FLAC bytes found in p[0..n) to out; a new "ARTIST - TITLE" goes to *title. False: lost Ogg sync.
    bool feed(const uint8_t *p, size_t n, std::string &out, std::string *title);
    void resync();  // a new connection starts on a page boundary; the stream header already went out
private:
    void packet_done(std::string &out, std::string *title);
    uint8_t hdr_[27 + 255];  // page header + segment table
    size_t have_ = 0, need_ = 27, left_ = 0;
    int seg_ = 0;
    bool body_ = false, started_ = false;
    std::string pkt_;  // the packet being assembled (one FLAC frame: a few KB)
};

inline constexpr size_t SPECTRUM_WINDOW = 512;  // frames analyzed per call

// Analyzes the last SPECTRUM_WINDOW frames of interleaved 16-bit PCM (1 or 2 channels). 0..255 maps -60..0 dBFS.
// Frames shorter than the window only update the VU levels. bands[] has app::SPECTRUM_BANDS entries,
// log-spaced 50 Hz..16 kHz.
void analyze(const int16_t *pcm, size_t frames, int channels, int sample_rate, uint8_t *bands, uint8_t &vu_left,
             uint8_t &vu_right);

// Oscilloscope trace: `points` samples of the mono mix of interleaved stereo, spread over up to SPECTRUM_WINDOW
// frames and starting at a rising zero crossing when there is one, so a steady tone stands still. Leaves `out`
// alone when the block is too short.
void waveform(const int16_t *stereo, size_t frames, int8_t *out, size_t points);

// Graphic equalizer (app::EQ_FREQS, peaking biquads, RBJ cookbook) on interleaved stereo, in place. Bands at 0 dB
// and bands too close to Nyquist are skipped; with everything flat the samples pass through untouched.
class Equalizer {
public:
    // Recomputes the coefficients and keeps each band's filter state, so moving a slider doesn't click.
    void configure(int sample_rate, int preamp_db, const int *bands_db);
    void process(int16_t *stereo, size_t frames);

private:
    struct Biquad {
        float b0, b1, b2, a1, a2;
        float z1[2], z2[2];
        bool on;
    };
    Biquad band_[app::EQ_BANDS] = {};
    float preamp_ = 1;
    bool active_ = false;
};

// Plays faster or slower at the same pitch (podcasts): WSOLA. Pieces of STRETCH_SEQ_MS are taken from the recording
// further apart (or closer) than they are laid down, each one slid to where it best matches the end of the last.
class Stretch {
public:
    // Takes `frames` of interleaved stereo at `rate`; out = what is ready at `percent` speed (50..300), maybe nothing.
    void feed(const int16_t *stereo, size_t frames, int rate, int percent, std::vector<int16_t> &out);
    void reset();

private:
    std::vector<int16_t> in_, tail_;  // not used yet; the end of the last piece, to be crossfaded into the next
    int rate_ = 0;
    uint32_t frac_ = 0;  // hundredths of a frame left over by the skips
};

// Software volume: 0..100 percent -> Q15 gain on a squared curve (perceptually smoother than linear).
inline int32_t volume_gain_q15(int percent)
{
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    return int32_t(percent) * percent * 32768 / 10000;
}

// The last step to 16 bits, after the volume: rounds, and carries what that lost into the same channel's next sample
// (first-order noise shaping). Cutting the fraction off left the music 46 to 61 dB above its own distortion at volume
// 15 to 28; this is some 16 dB better below 6 kHz, and full volume or silence passes through untouched.
inline int16_t to_pcm16(float v, float &carry)
{
    v = std::clamp(v + carry, -32768.f, 32767.f);
    const int q = int(v + 32768.5f) - 32768;  // floor(v + 0.5), so a carry of one half dies out in silence
    carry = v - float(q);
    return int16_t(q);
}

// Balance: -100 (left only) .. 100 (right only) -> one channel's gain, 0..1 (0 = left, 1 = right). It only turns the far
// side down, on the volume's curve, so the center changes nothing and nothing can clip.
inline float balance_gain(int balance, int channel)
{
    const int cut = channel == 0 ? balance : -balance;
    return cut > 0 ? volume_gain_q15(100 - cut) / 32768.f : 1.f;
}

// Alarm sounds, synthesized one sample at a time. Classic: four 2 kHz pips a second (the digital clock). Chime: a
// two-note bell every 2.5 s. Buzzer: a 440 Hz square wave, half a second on, half off. None: silence.
// Runs in the audio task next to the decoder, so next() is table lookups, integer phases and one multiply for the
// bell's decay: no sinf/expf or 64-bit division per sample (those cost the S3 enough to starve I2S).
class ToneGen {
public:
    void start(app::AlarmTone tone, uint32_t rate);  // from the top of the pattern
    float next();                                    // -1..1
    uint32_t rate() const { return rate_; }
    app::AlarmTone tone() const { return tone_; }

private:
    app::AlarmTone tone_ = app::AlarmTone::None;
    uint32_t rate_ = 0, frame_ = 0, period_ = 1;
    uint32_t mark_[3] = {};               // pattern frame counts (pip / pause / end, dong start, ...)
    uint32_t phase_ = 0, step_ = 0, step2_ = 0, phase2_ = 0;
    float env_ = 0, decay_ = 1;
};
// Loudness of an alarm `ms` after it started ringing: app::ALARM_RAMP_START_PERCENT rising to 1 over ALARM_RAMP_S.
float alarm_ramp(uint32_t ms);

}  // namespace audio::detail
