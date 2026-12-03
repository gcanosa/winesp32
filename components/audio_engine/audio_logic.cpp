#include "audio_logic.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace audio::detail {
namespace {

bool contains(std::string_view hay, std::string_view needle)
{
    return std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
                       [](char a, char b) { return std::tolower(uint8_t(a)) == std::tolower(uint8_t(b)); }) != hay.end();
}

bool ends_with(std::string_view s, std::string_view suffix)
{
    return s.size() >= suffix.size() && contains(s.substr(s.size() - suffix.size()), suffix);
}

std::string_view trim(std::string_view s)
{
    while (!s.empty() && std::isspace(uint8_t(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(uint8_t(s.back()))) s.remove_suffix(1);
    return s;
}

uint8_t to_level(double ratio)  // ratio of full scale -> 0..255 over -60..0 dB
{
    if (ratio <= 1e-3) return 0;
    const double db = 20.0 * std::log10(ratio);
    return uint8_t(std::clamp((db + 60.0) / 60.0 * 255.0, 0.0, 255.0));
}

}  // namespace

const char *format_name(Format f)
{
    switch (f) {
    case Format::MP3: return "MP3";
    case Format::AAC: return "AAC";
    case Format::M4A: return "M4A";
    case Format::OGG: return "OGG";
    case Format::Playlist: return "PLS";
    default: return "?";
    }
}

Format detect_format(std::string_view content_type, std::string_view url)
{
    if (contains(content_type, "mpegurl") || contains(content_type, "scpls")) return Format::Playlist;
    if (contains(content_type, "mpeg") || contains(content_type, "mp3")) return Format::MP3;
    if (contains(content_type, "aac")) return Format::AAC;  // audio/aac, audio/aacp
    if (contains(content_type, "mp4") || contains(content_type, "m4a")) return Format::M4A;
    if (contains(content_type, "ogg") || contains(content_type, "opus")) return Format::OGG;

    std::string_view path = url.substr(0, url.find_first_of("?#"));
    if (ends_with(path, ".m3u") || ends_with(path, ".m3u8") || ends_with(path, ".pls")) return Format::Playlist;
    if (ends_with(path, ".mp3")) return Format::MP3;
    if (ends_with(path, ".aac")) return Format::AAC;
    if (ends_with(path, ".m4a") || ends_with(path, ".mp4")) return Format::M4A;
    if (ends_with(path, ".ogg") || ends_with(path, ".opus")) return Format::OGG;
    return Format::Unknown;
}

bool is_hls(std::string_view body) { return contains(body, "#EXT-X-"); }

std::string playlist_first_url(std::string_view body)
{
    if (is_hls(body)) return {};
    while (!body.empty()) {
        const size_t eol = body.find_first_of("\r\n");
        std::string_view line = trim(body.substr(0, eol));
        body = eol == std::string_view::npos ? std::string_view{} : body.substr(eol + 1);
        if (const size_t eq = line.find('='); contains(line.substr(0, 4), "file") && eq != std::string_view::npos)
            line = trim(line.substr(eq + 1));  // .pls: File1=http://...
        if (contains(line.substr(0, 7), "http://") || contains(line.substr(0, 8), "https://")) return std::string(line);
    }
    return {};
}

size_t id3v2_size(const uint8_t *p, size_t n)
{
    if (n < 10 || memcmp(p, "ID3", 3) != 0 || ((p[6] | p[7] | p[8] | p[9]) & 0x80)) return 0;
    const size_t body = size_t(p[6]) << 21 | size_t(p[7]) << 14 | size_t(p[8]) << 7 | p[9];  // "syncsafe" 7-bit bytes
    return 10 + body + ((p[5] & 0x10) ? 10 : 0);
}

std::string icy_stream_title(std::string_view meta)
{
    constexpr std::string_view key = "StreamTitle='";
    const size_t start = meta.find(key);
    if (start == std::string_view::npos) return {};
    meta.remove_prefix(start + key.size());
    // The title itself may contain apostrophes, so the end is the "';" that closes the field.
    size_t end = meta.find("';");
    if (end == std::string_view::npos) end = meta.rfind('\'');
    return std::string(trim(meta.substr(0, end)));
}

size_t IcyDemux::feed(uint8_t *buf, size_t n, std::string *meta, bool *got_meta)
{
    *got_meta = false;
    if (metaint_ == 0) return n;
    size_t out = 0;
    for (size_t i = 0; i < n;) {
        if (audio_left_ > 0) {
            const size_t take = std::min(audio_left_, n - i);
            memmove(buf + out, buf + i, take);
            out += take;
            i += take;
            audio_left_ -= take;
            want_len_ = audio_left_ == 0;
        } else if (want_len_) {
            meta_left_ = size_t(buf[i++]) * 16;
            want_len_ = false;
            meta_.clear();
            if (meta_left_ == 0) audio_left_ = metaint_;
        } else {
            const size_t take = std::min(meta_left_, n - i);
            meta_.append(reinterpret_cast<const char *>(buf + i), take);
            i += take;
            meta_left_ -= take;
            if (meta_left_ == 0) {
                meta_.resize(strnlen(meta_.c_str(), meta_.size()));  // blocks are NUL-padded
                *meta = meta_;
                *got_meta = true;
                audio_left_ = metaint_;
            }
        }
    }
    return out;
}

void analyze(const int16_t *pcm, size_t frames, int channels, int sample_rate, uint8_t *bands, uint8_t &vu_left,
             uint8_t &vu_right)
{
    if (channels < 1 || sample_rate <= 0 || frames == 0) return;
    // VU: RMS per channel over the whole block.
    double sum[2] = {0, 0};
    for (size_t i = 0; i < frames; i++)
        for (int c = 0; c < 2; c++) {
            const double v = pcm[i * channels + std::min(c, channels - 1)];
            sum[c] += v * v;
        }
    // A full-scale sine has RMS 1/sqrt(2); scale so it reads 0 dB.
    vu_left = to_level(std::sqrt(sum[0] / frames) * std::sqrt(2.0) / 32768.0);
    vu_right = to_level(std::sqrt(sum[1] / frames) * std::sqrt(2.0) / 32768.0);
    if (frames < SPECTRUM_WINDOW) return;

    // Spectrum: Goertzel per band over a Hann-windowed mono mix. 16 bands x 512 samples is cheaper than an FFT.
    static float hann[SPECTRUM_WINDOW];
    static float mono[SPECTRUM_WINDOW];
    if (hann[1] == 0)
        for (size_t i = 0; i < SPECTRUM_WINDOW; i++) hann[i] = 0.5f - 0.5f * std::cos(2 * float(M_PI) * i / (SPECTRUM_WINDOW - 1));
    const int16_t *start = pcm + (frames - SPECTRUM_WINDOW) * channels;
    for (size_t i = 0; i < SPECTRUM_WINDOW; i++) {
        int32_t v = 0;
        for (int c = 0; c < channels; c++) v += start[i * channels + c];
        mono[i] = float(v) / channels * hann[i];
    }
    const double nyquist = sample_rate / 2.0;
    for (int b = 0; b < app::SPECTRUM_BANDS; b++) {
        const double f = 50.0 * std::pow(16000.0 / 50.0, double(b) / (app::SPECTRUM_BANDS - 1));
        if (f >= nyquist) {
            bands[b] = 0;
            continue;
        }
        const float coeff = 2 * std::cos(2 * float(M_PI) * float(f / sample_rate));
        float s1 = 0, s2 = 0;
        for (float x : mono) {
            const float s0 = x + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double power = std::max(0.0, double(s1) * s1 + double(s2) * s2 - double(coeff) * s1 * s2);
        // A full-scale sine through a Hann window peaks at amplitude N/4.
        bands[b] = to_level(std::sqrt(power) / (SPECTRUM_WINDOW / 4.0) / 32768.0);
    }
}

}  // namespace audio::detail
