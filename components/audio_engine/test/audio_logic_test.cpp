// Host check for the audio engine's pure logic. Run from the repo root:
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/audio_engine components/audio_engine/test/audio_logic_test.cpp \
//       components/audio_engine/audio_logic.cpp -o /tmp/audio_logic_test && /tmp/audio_logic_test
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "audio_logic.h"

using namespace audio::detail;

struct Levels {
    uint8_t bands[app::SPECTRUM_BANDS];
    uint8_t vu_left, vu_right;
};
static void analyze(const int16_t *pcm, size_t frames, int ch, int rate, Levels &l)
{
    analyze(pcm, frames, ch, rate, l.bands, l.vu_left, l.vu_right);
}

static void test_format()
{
    assert(detect_format("audio/mpeg", "") == Format::MP3);
    assert(detect_format("audio/aacp", "") == Format::AAC);
    assert(detect_format("audio/x-m4a", "") == Format::M4A);
    assert(detect_format("Audio/X-MpegURL", "") == Format::Playlist);
    assert(detect_format("audio/x-scpls", "") == Format::Playlist);
    assert(detect_format("application/ogg", "") == Format::OGG);
    assert(detect_format("", "https://x.org/ep1.MP3?token=a.m4a") == Format::MP3);
    assert(detect_format("application/octet-stream", "http://x/ep.m4a") == Format::M4A);
    assert(detect_format("", "http://x/listen.pls") == Format::Playlist);
    assert(detect_format("", "http://x/stream") == Format::Unknown);
}

static void test_playlist()
{
    assert(playlist_first_url("#EXTM3U\n#EXTINF:-1,Radio\r\nhttp://a.b/stream\n") == "http://a.b/stream");
    assert(playlist_first_url("[playlist]\nNumberOfEntries=2\nFile1=https://s1/x \nTitle1=X\nFile2=http://s2\n") == "https://s1/x");
    assert(playlist_first_url("#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1\nhttp://a/v.m3u8\n").empty());
    assert(playlist_first_url("garbage").empty());
}

static void test_icy_title()
{
    assert(icy_stream_title("StreamTitle='Daft Punk - One More Time';StreamUrl='';") == "Daft Punk - One More Time");
    assert(icy_stream_title("StreamTitle='Guns N' Roses - Don't Cry';") == "Guns N' Roses - Don't Cry");
    assert(icy_stream_title("StreamTitle='';").empty());
    assert(icy_stream_title("nothing").empty());
}

static void test_id3()
{
    const uint8_t tag[10] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0x02, 0x01};  // body 257 bytes
    assert(id3v2_size(tag, 10) == 267);
    const uint8_t footer[10] = {'I', 'D', '3', 4, 0, 0x10, 0, 0, 0, 5};
    assert(id3v2_size(footer, 10) == 25);
    const uint8_t mp3[10] = {0xFF, 0xFB, 0x90, 0x64, 0, 0, 0, 0, 0, 0};
    assert(id3v2_size(mp3, 10) == 0 && id3v2_size(tag, 5) == 0);
}

static void test_demux()
{
    // metaint 4: AAAA <len=1> 16 bytes meta, AAAA <len=0>, AA...
    std::vector<uint8_t> s;
    const char *meta = "StreamTitle='x';";  // exactly 16 bytes
    for (char c : std::string("abcd")) s.push_back(uint8_t(c));
    s.push_back(1);
    for (size_t i = 0; i < 16; i++) s.push_back(uint8_t(meta[i]));
    for (char c : std::string("efgh")) s.push_back(uint8_t(c));
    s.push_back(0);
    for (char c : std::string("ij")) s.push_back(uint8_t(c));

    // Feed in awkward chunk sizes to exercise state carried across calls.
    for (size_t chunk : {1u, 3u, 7u, 100u}) {
        IcyDemux d(4);
        std::string audio, got;
        bool any = false;
        for (size_t i = 0; i < s.size(); i += chunk) {
            std::vector<uint8_t> buf(s.begin() + i, s.begin() + std::min(s.size(), i + chunk));
            std::string m;
            bool g;
            const size_t n = d.feed(buf.data(), buf.size(), &m, &g);
            audio.append(reinterpret_cast<char *>(buf.data()), n);
            if (g) got = m, any = true;
        }
        assert(audio == "abcdefghij");
        assert(any && icy_stream_title(got) == "x");
    }
    IcyDemux none(0);  // no metaint: passthrough
    uint8_t b[3] = {1, 2, 3};
    std::string m;
    bool g;
    assert(none.feed(b, 3, &m, &g) == 3 && !g);
}

static void test_spectrum()
{
    const int rate = 44100;
    std::vector<int16_t> pcm(1152 * 2);
    for (size_t i = 0; i < 1152; i++) {
        const int16_t v = int16_t(32000 * std::sin(2 * M_PI * 1000.0 * i / rate));
        pcm[2 * i] = v;   // left: 1 kHz
        pcm[2 * i + 1] = 0;  // right: silent
    }
    Levels lv{};
    analyze(pcm.data(), 1152, 2, rate, lv);
    int peak = 0;
    for (int b = 1; b < app::SPECTRUM_BANDS; b++)
        if (lv.bands[b] > lv.bands[peak]) peak = b;
    const double f = 50.0 * std::pow(16000.0 / 50.0, double(peak) / (app::SPECTRUM_BANDS - 1));
    assert(f > 700 && f < 1400);                     // the 1 kHz band (mono mix is half amplitude)
    assert(lv.bands[0] < 60 && lv.bands[15] < 60);   // far bands stay low
    assert(lv.vu_left > 240 && lv.vu_right == 0);

    Levels quiet{};
    std::vector<int16_t> silence(1024 * 2, 0);
    analyze(silence.data(), 1024, 2, rate, quiet);
    for (uint8_t b : quiet.bands) assert(b == 0);

    assert(volume_gain_q15(0) == 0 && volume_gain_q15(100) == 32768 && volume_gain_q15(50) == 8192);
    assert(volume_gain_q15(150) == 32768);
}

int main()
{
    test_format();
    test_playlist();
    test_icy_title();
    test_id3();
    test_demux();
    test_spectrum();
    puts("audio_logic: OK");
}
