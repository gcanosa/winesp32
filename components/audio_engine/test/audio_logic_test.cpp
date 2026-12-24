// Host check for the audio engine's pure logic. Run from the repo root:
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/audio_engine components/audio_engine/test/audio_logic_test.cpp \
//       components/audio_engine/audio_logic.cpp -o /tmp/audio_logic_test && /tmp/audio_logic_test
#undef NDEBUG
#include <algorithm>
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
    assert(detect_format("audio/flac", "") == Format::FLAC && detect_format("", "http://x/a.flac") == Format::FLAC);
    assert(detect_format("", "https://x.org/ep1.MP3?token=a.m4a") == Format::MP3);
    assert(detect_format("application/octet-stream", "http://x/ep.m4a") == Format::M4A);
    assert(detect_format("", "http://x/listen.pls") == Format::Playlist);
    assert(detect_format("", "http://x/stream") == Format::Unknown);
}

static void test_playlist()
{
    assert((playlist_urls("#EXTM3U\n#EXTINF:-1,Radio\r\nhttp://a.b/stream\n") == std::vector<std::string>{"http://a.b/stream"}));
    assert((playlist_urls("[playlist]\nNumberOfEntries=2\nFile1=https://s1/x \nTitle1=X\nFile2=http://s2\n") == std::vector<std::string>{"https://s1/x", "http://s2"}));
    assert(playlist_urls("#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1\nhttp://a/v.m3u8\n").empty());
    assert(playlist_urls("garbage").empty());
    assert(plain_http_url("https://a.b/live.mp3") == "http://a.b/live.mp3");
    assert(plain_http_url("https://a.b:443/x") == "http://a.b/x" && plain_http_url("https://a.b:8443") == "http://a.b:8443");
    assert(plain_http_url("http://a.b/x").empty() && plain_http_url("https://a.b/x?token=1").empty());
    assert(plain_http_url("https://me:pw@a.b/x").empty());
}

static void test_icy_title()
{
    assert(icy_stream_title("StreamTitle='Daft Punk - One More Time';StreamUrl='';") == "Daft Punk - One More Time");
    assert(icy_stream_title("StreamTitle='Guns N' Roses - Don't Cry';") == "Guns N' Roses - Don't Cry");
    assert(icy_stream_title("StreamTitle='';").empty());
    assert(icy_stream_title("nothing").empty());
    // United Radio records: song first on the web channels (11 fields), artist first on FM (9), no artist = a jingle.
    assert(icy_stream_title("StreamTitle='Hotel California~Eagles~~1977~~376~2026-12-14T09:35:07~2026-12-14T09:35:38~Virgin Radio Classic Rock~31.51~cd59417c-0877';StreamUrl='';") == "Eagles - Hotel California");
    assert(icy_stream_title("StreamTitle='COLDPLAY~VIOLET HILL~VIVA LA VIDA~2008~~181~2026-12-14T10:35:15~2026-12-14T10:35:15~Virgin Radio';StreamUrl='';") == "COLDPLAY - VIOLET HILL");
    assert(icy_stream_title("StreamTitle='Virgin Radio Rock 2K~~~~~13~2026-12-14T09:37:47~2026-12-14T09:37:48~Virgin Radio Rock 2K~1.06~039069f0';").empty());
    assert(icy_stream_title("StreamTitle='A~B - C';") == "A~B - C" && icy_stream_title("StreamTitle='1~2~3~4~5~6~7~8~9';") == "1~2~3~4~5~6~7~8~9");
    using namespace std::string_literals;
    const std::string gz = "\x1f\x8b\x08"s, rest = "\0\0\0\0\0\x03"s, data(20, 'x');
    assert(gzip_data_offset(gz + "\0"s + rest + data) == 10 && gzip_data_offset(gz + "\x08"s + rest + "a.m3u8\0"s + data) == 17);
    assert(gzip_data_offset("#EXTM3U\n#EXT-X-VERSION:3\n") == 0 && gzip_data_offset(gz + "\x08"s + rest + data) == 0);
    assert(clean_title("Chronic City - Key Biscayne | FM4 Conny Lee bis 1") == "Chronic City - Key Biscayne");
    assert(clean_title("Asima | a - b") == "Asima | a - b" && clean_title("MayDance - inspire - 0:00") == "MayDance - inspire");
    assert(clean_title("Unknown - Mask Off.mp3") == "Mask Off" && clean_title("Tom &amp; Jerry &#8226; It&#39;s &foo; A&B") == "Tom & Jerry \u2022 It's &foo; A&B");
    assert(clean_title("\xCA\xE0\xEC\xE5\xF0\xED\xFB\xE9 \xEE\xF0\xEA\xE5\xF1\xF2\xF0 - A") == "Камерный оркестр - A");
    assert(clean_title("Barak \x96 Bondadoso \x95 Wei\xDF" "e") == "Barak - Bondadoso \u2022 Wei\u00dfe");
    // Formats found on air (2026-12-14, 733 stations).
    assert(clean_title(R"(Gene Autry - text="Here Comes Santa Claus" song_spot="M" length="00:02:30")") == "Gene Autry - Here Comes Santa Claus");
    assert(clean_title(R"( - text="Spot Block End" amgTrackId="9876543")").empty() && clean_title(R"(LA's #1 - text="102.7 KIIS FM" song_spot="T" TAID="0")").empty());
    assert(clean_title(R"(title="Better Now",artist="POST MALONE",url="song_spot="F" MediaBaseId="0"")") == "POST MALONE - Better Now");
    assert(clean_title("<?xml version=\"1.0\"?><RadioInfo><Table><DB_DALET_ARTIST_NAME>Black &amp; Co</DB_DALET_ARTIST_NAME><DB_DALET_TITLE_NAME>Nadar</DB_DALET_TITLE_NAME></Table></RadioInfo>\r\n") == "Black & Co - Nadar");
    assert(clean_title("{\"status\":1}").empty() && clean_title("_").empty() && clean_title(" -").empty() && clean_title(" - Morning Show") == "Morning Show" && clean_title("A\r\nB") == "A B" && clean_title("").empty());
    assert(clean_title("Song*LOSE CONTROL*TEDDY SWIMS*2023*a492dcae") == "TEDDY SWIMS - LOSE CONTROL");
    assert(clean_title("SALOME DE BAHIA - Outro Lougar || 765 || S || d03c") == "SALOME DE BAHIA - Outro Lougar");
    assert(clean_title("\"Tonight\" von The Rubettes") == "The Rubettes - Tonight" && clean_title("Now On Air: EAGLES - ONE OF THESE NIGHTS") == "EAGLES - ONE OF THESE NIGHTS");
    assert(clean_title("MAANAM / WYJATKOWO ZIMNY MAJ") == "MAANAM - WYJATKOWO ZIMNY MAJ" && clean_title("Years / Years - King") == "Years / Years - King");
    assert(clean_title("Kir\xE1ly Linda - Szerelem") == "Kir\u00e1ly Linda - Szerelem" && clean_title("Ağlayayım mı") == "Ağlayayım mı" && clean_title("中国之声") == "中国之声");
}

static void test_id3()
{
    const uint8_t tag[10] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0x02, 0x01};  // body 257 bytes
    assert(id3v2_size(tag, 10) == 267);
    const uint8_t footer[10] = {'I', 'D', '3', 4, 0, 0x10, 0, 0, 0, 5};
    assert(id3v2_size(footer, 10) == 25);
    const uint8_t mp3[10] = {0xFF, 0xFB, 0x90, 0x64, 0, 0, 0, 0, 0, 0};
    assert(id3v2_size(mp3, 10) == 0 && id3v2_size(tag, 5) == 0);
    uint8_t two[40] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 2, 0, 0, 'I', 'D', '3', 4, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0xFF, 0xF1};
    assert(id3v2_run(two, sizeof two) == 25 && id3v2_run(mp3, 10) == 0 && id3v2_run(two, 12) == 12);

    // Titles: a tag of frames (id, body) with 2.3 (plain) or 2.4 (syncsafe) sizes, and some padding.
    const auto make = [](int version, std::vector<std::pair<std::string, std::string>> frames) {
        std::string body;
        for (const auto &[id, text] : frames) {
            const size_t n = text.size();
            body += id;
            body += version == 4 ? std::string{char(n >> 21 & 0x7F), char(n >> 14 & 0x7F), char(n >> 7 & 0x7F), char(n & 0x7F)}
                                 : std::string{char(n >> 24), char(n >> 16), char(n >> 8), char(n)};
            body += std::string(2, '\0') + text;
        }
        body += std::string(16, '\0');
        const size_t n = body.size();
        return std::string("ID3") + char(version) + '\0' + '\0' + char(n >> 21 & 0x7F) + char(n >> 14 & 0x7F) +
               char(n >> 7 & 0x7F) + char(n & 0x7F) + body;
    };
    const auto title = [](const std::string &tag) { return id3v2_title(reinterpret_cast<const uint8_t *>(tag.data()), tag.size()); };
    // 2.3: Latin-1 artist (e-acute), UTF-16 title with a little-endian BOM, an unrelated frame first.
    const std::string t23 = make(3, {{"TALB", std::string("\0Album", 6)}, {"TPE1", std::string("\0Beyonc\xE9", 8)},
                                     {"TIT2", std::string("\x01\xFF\xFEH\0a\0l\0o\0", 11)}});
    assert(title(t23) == "Beyonc\xC3\xA9 - Halo");
    // 2.4: UTF-8, the title alone, padded spaces and a second NUL-separated value dropped.
    assert(title(make(4, {{"TIT2", std::string("\x03  Song \0Other", 14)}})) == "Song");
    // UTF-16BE with a surrogate pair (U+1F3B5) -> 4-byte UTF-8.
    assert(title(make(4, {{"TIT2", std::string("\x02\xD8\x3C\xDF\xB5\0A", 7)}})) == "\xF0\x9F\x8E\xB5" "A");
    // No title, no tag, a frame running past the data read: nothing, and no reading past the end.
    assert(title(make(3, {{"TPE1", std::string("\0Band", 5)}})).empty());
    assert(id3v2_title(mp3, 10).empty());
    const std::string cut = t23.substr(0, 30);
    assert(title(cut).empty());

    // Pictures: an "other" one in UTF-16, then the front cover (Latin-1 description); the cover wins.
    const auto pic = [](const std::string &tag) { return id3v2_picture(reinterpret_cast<const uint8_t *>(tag.data()), tag.size()); };
    const std::string other = std::string("\x01image/png\0\x00\xFF\xFEx\0\0\0", 18) + "PNGDATA";
    const std::string front = std::string("\0image/jpeg\0\x03" "desc\0", 18) + "JPGDATA";
    const std::string tp = make(3, {{"TIT2", std::string("\0T", 2)}, {"APIC", other}, {"APIC", front}});
    const auto [at, len] = pic(tp);
    assert(tp.substr(at, len) == "JPGDATA");
    const std::string t1 = make(4, {{"APIC", other}});
    assert(t1.substr(pic(t1).first, pic(t1).second) == "PNGDATA");
    assert(pic(t23).second == 0 && pic(t1.substr(0, 25)).second == 0);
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
    assert(lv.bands[0] < 60 && lv.bands[app::SPECTRUM_BANDS - 1] < 60);   // far bands stay low
    assert(lv.vu_left > 240 && lv.vu_right == 0);

    Levels quiet{};
    std::vector<int16_t> silence(1024 * 2, 0);
    analyze(silence.data(), 1024, 2, rate, quiet);
    for (uint8_t b : quiet.bands) assert(b == 0);

    // Scope: a 1 kHz tone in both channels, triggered on a rising zero crossing.
    std::vector<int16_t> tone(1152 * 2);
    for (size_t i = 0; i < 1152; i++) tone[2 * i] = tone[2 * i + 1] = int16_t(-30000 * std::sin(2 * M_PI * 1000.0 * i / rate));
    int8_t wave[64] = {};
    waveform(tone.data(), 1152, wave, 64);
    assert(wave[0] >= 0 && wave[0] < 20 && wave[1] > wave[0]);  // starts at the crossing, going up
    int top = 0;
    for (int8_t w : wave) top = std::max<int>(top, w);
    assert(top > 100);                                          // full amplitude reaches the edge
    int8_t untouched[64] = {7};
    waveform(tone.data(), 100, untouched, 64);                  // too short: left alone
    assert(untouched[0] == 7);

    assert(volume_gain_q15(0) == 0 && volume_gain_q15(100) == 32768 && volume_gain_q15(50) == 8192);
    assert(volume_gain_q15(150) == 32768);
    assert(balance_gain(0, 0) == 1 && balance_gain(0, 1) == 1);
    assert(balance_gain(-100, 0) == 1 && balance_gain(-100, 1) == 0);  // left only
    assert(balance_gain(100, 0) == 0 && balance_gain(100, 1) == 1);    // right only
    assert(balance_gain(50, 0) == 0.25f && balance_gain(50, 1) == 1);
}

void test_hls()
{
    assert(resolve_url("https://a.com/x/y/list.m3u8?t=1", "seg1.ts") == "https://a.com/x/y/seg1.ts");
    assert(resolve_url("https://a.com/x/list.m3u8", "/root.ts") == "https://a.com/root.ts");
    assert(resolve_url("https://a.com/x/list.m3u8", "//cdn.b.com/s.ts") == "https://cdn.b.com/s.ts");
    assert(resolve_url("https://a.com/x/list.m3u8", "http://c.com/s.ts") == "http://c.com/s.ts");
    assert(resolve_url("https://a.com", "s.ts") == "https://a.com/s.ts");
    assert(resolve_url("http://h/a/list.m3u8", "http://rockfm.example/../../../manifest/ab/0.m3u8?x=../1") == "http://rockfm.example/manifest/ab/0.m3u8?x=../1");
    assert(resolve_url("https://a.com/x/y/list.m3u8", "../seg/./1.ts") == "https://a.com/x/seg/1.ts");
    assert(resolve_url("https://a.com/x/list.m3u8", "../../../s.ts") == "https://a.com/s.ts");
    assert(resolve_url("https://a.com/x/list.m3u8", "http://b.com/a/b/..") == "http://b.com/a/");
    assert(resolve_url("https://a.com/x/list.m3u8", "http://b.com/a/.hidden/c.ts") == "http://b.com/a/.hidden/c.ts");
    assert(detect_format("video/MP2T", "") == Format::TS);
    assert(detect_format("", "http://a/b/seg-12.ts?x=1") == Format::TS);

    const HlsPlaylist m = parse_hls("#EXTM3U\r\n"
                                    "#EXT-X-STREAM-INF:AVERAGE-BANDWIDTH=10,BANDWIDTH=320000,CODECS=\"mp4a.40.2\"\r\n"
                                    "hi/index.m3u8\r\n"
                                    "#EXT-X-STREAM-INF:BANDWIDTH=64000,CODECS=\"mp4a.40.5\"\r\n"
                                    "lo/index.m3u8\r\n",
                                    "https://r.example/live/master.m3u8");
    assert(m.master && m.variant == "https://r.example/live/hi/index.m3u8" && m.bandwidth == 320000);
    const auto variant = [](const std::string &text) { return parse_hls("#EXTM3U\n" + text, "http://h/m.m3u8").variant; };
    const std::string video = "#EXT-X-STREAM-INF:BANDWIDTH=200000,RESOLUTION=640x360,CODECS=\"avc1.4d401f,mp4a.40.2\"\nvideo\n";
    const std::string lo = "#EXT-X-STREAM-INF:BANDWIDTH=64000\nlo\n", big = "#EXT-X-STREAM-INF:BANDWIDTH=900000,CODECS=\"mp4a.40.2\"\nbig\n";
    assert(variant(video + lo + big) == "http://h/lo" && variant(video + big) == "http://h/big" && variant(video) == "http://h/video");
    assert(variant("#EXT-X-STREAM-INF:BANDWIDTH=300000,CODECS=\"fLaC\"\nflac\n" + lo) == "http://h/lo");
    const std::string groups = "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"l\",DEFAULT=YES,URI=\"al\"\n#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"h\",DEFAULT=YES,URI=\"ah\"\n";
    assert(variant(groups + "#EXT-X-STREAM-INF:BANDWIDTH=48000,AUDIO=\"l\"\nvl\n#EXT-X-STREAM-INF:BANDWIDTH=128000,AUDIO=\"h\"\nvh\n") == "http://h/ah");
    assert(variant("#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"x\"\n#EXT-X-STREAM-INF:BANDWIDTH=128000,AUDIO=\"x\"\nown\n") == "http://h/own");  // no URI: in the stream
    const HlsPlaylist a = parse_hls("#EXTM3U\n#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"a\",NAME=\"en\",DEFAULT=YES,URI=\"audio/en.m3u8\"\n"
                                    "#EXT-X-STREAM-INF:BANDWIDTH=900000,AUDIO=\"a\"\nvideo.m3u8\n",
                                    "https://v.example/m.m3u8");
    assert(a.master && a.variant == "https://v.example/audio/en.m3u8");

    const HlsPlaylist p = parse_hls("#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:6\n#EXT-X-MEDIA-SEQUENCE:4711\n"
                                    "#EXTINF:6.0,\nseg4711.ts\n#EXTINF:6.0,\nseg4712.ts\n#EXTINF:6.0,\nhttp://cdn/seg4713.ts\n",
                                    "http://h/a/list.m3u8");
    assert(!p.master && p.target_duration == 6 && p.media_sequence == 4711 && !p.endlist && !p.encrypted && !p.fmp4);
    assert(p.segments.size() == 3 && p.segments[0] == "http://h/a/seg4711.ts" && p.segments[2] == "http://cdn/seg4713.ts");
    assert(parse_hls("#EXTM3U\n#EXT-X-TARGETDURATION:2000000000\n#EXTINF:4,\na.ts\n", "http://h/l.m3u8").target_duration == 60);
    const HlsPlaylist e = parse_hls("#EXTM3U\n#EXT-X-KEY:METHOD=AES-128,URI=\"k\"\n#EXT-X-MAP:URI=\"init.mp4\"\n#EXTINF:4,\na.m4s\n#EXT-X-ENDLIST\n", "http://h/l.m3u8");
    assert(e.encrypted && e.fmp4 && e.endlist && e.segments.size() == 1);
    assert(!parse_hls("#EXTM3U\n#EXT-X-KEY:METHOD=NONE\n#EXTINF:4,\na.ts\n", "http://h/l.m3u8").encrypted);

    assert(extinf_title(R"(title="Cum On Feel The Noize",artist="Quiet Riot",url="song_spot=\"M\" MediaBaseId=\"1\"")") == "Quiet Riot - Cum On Feel The Noize");
    assert(extinf_title(R"(title="Say \"Hi\", Bob",artist="A, B")") == "A, B - Say \"Hi\", Bob");
    assert(extinf_title(R"(title="text=\"Spot Block End\" amgTrackId=\"9\"",artist=" ",url="length=\"00:00:00\"")").empty());
    assert(extinf_title(R"(title="700 WLW",artist="News Radio",url="song_spot=\"T\"")").empty() && extinf_title("offset=0,adContext=\"\"").empty());
    assert(extinf_title("Erkin Koray - Gitme") == "Erkin Koray - Gitme" && extinf_title(" no desc").empty() && extinf_title("X,https://a/b - c.png").empty());
    const auto titled = parse_hls("#EXTM3U\n#EXTINF:4,\na.ts\n#EXTINF:4,A - B\nb.ts\n#EXTINF:4,A - B\nc.ts\n#EXTINF:4,\nd.ts\n", "http://h/l.m3u8").titles;
    assert((titled == std::vector<std::pair<size_t, std::string>>{{0, ""}, {1, "A - B"}, {3, ""}}) && p.titles.empty());

    // Live start: 18 s back by #EXTINF, not 3 segments (Rock FM opens with 2 s ad segments, then 6 s ones).
    assert(p.durations.size() == 3 && p.durations[0] == 6.0f);
    assert(hls_live_start(p, 12) == 1 && hls_live_start(p, 18) == 0 && hls_live_start(p, 30) == 0);
    std::string ads = "#EXTM3U\n#EXT-X-TARGETDURATION:7\n";
    for (int i = 0; i < 7; i++) ads += "#EXTINF:2.005,\na" + std::to_string(i) + ".aac\n";
    assert(hls_live_start(parse_hls(ads, "http://h/l.m3u8"), 21) == 0);  // 14 s window: all of it, not the last 3
    std::string many = "#EXTM3U\n";
    for (int i = 0; i < 20; i++) many += "#EXTINF:2.0,\na" + std::to_string(i) + ".aac\n";
    assert(hls_live_start(parse_hls(many, "http://h/l.m3u8"), 21) == 9);  // 11 x 2 s = 22 s ahead
}

// RMS of the second half (filters settled) of a stereo sine run through the EQ.
static double eq_rms(Equalizer &eq, double freq, int rate, double amp = 8000)
{
    std::vector<int16_t> buf(rate / 5 * 2);
    for (size_t i = 0; i < buf.size() / 2; i++) buf[2 * i] = buf[2 * i + 1] = int16_t(amp * std::sin(2 * M_PI * freq * i / rate));
    eq.process(buf.data(), buf.size() / 2);
    double sum = 0;
    for (size_t i = buf.size() / 2; i < buf.size(); i++) sum += double(buf[i]) * buf[i];
    return std::sqrt(sum / (buf.size() / 2));
}

static void test_eq()
{
    const double ref = 8000 / std::sqrt(2.0);
    int flat[app::EQ_BANDS] = {}, boost[app::EQ_BANDS] = {}, cut[app::EQ_BANDS] = {};
    boost[4] = 12;  // 1 kHz
    cut[9] = -12;   // 16 kHz
    Equalizer eq;
    eq.configure(44100, 0, flat);
    assert(std::fabs(eq_rms(eq, 1000, 44100) - ref) < 1);  // flat: untouched
    eq.configure(44100, 0, boost);
    const double up = 20 * std::log10(eq_rms(eq, 1000, 44100, 2000) / (2000 / std::sqrt(2.0)));
    assert(up > 11.5 && up < 12.5);
    assert(std::fabs(20 * std::log10(eq_rms(eq, 60, 44100) / ref)) < 0.5);  // far from the band: unchanged
    eq.configure(44100, -6, flat);
    assert(std::fabs(20 * std::log10(eq_rms(eq, 440, 44100) / ref) + 6) < 0.1);  // preamp only
    eq.configure(22050, 0, cut);  // 16 kHz is above Nyquist at 22.05 kHz: skipped, passes through
    assert(std::fabs(eq_rms(eq, 1000, 22050) - ref) < 1);
    eq.configure(44100, 12, boost);  // +24 dB on a loud tone clips cleanly instead of wrapping
    std::vector<int16_t> loud(2000);
    for (size_t i = 0; i < loud.size(); i++) loud[i] = int16_t(20000 * std::sin(2 * M_PI * 1000 * (i / 2) / 44100.0));
    eq.process(loud.data(), loud.size() / 2);
    int peak = 0;
    for (int16_t v : loud) peak = std::max(peak, std::abs(int(v)));
    assert(peak == 32767 || peak == 32768);
}

// Error of a quiet 1 kHz tone at `gain`, averaged over 8 samples (what is left of it at the low, audible end), in dB below it.
static double quiet_snr(float gain, bool shaped)
{
    double sum = 0, sig = 0, avg = 0;
    float carry = 0;
    for (int i = 0; i < 44100; i++) {
        const float v = std::round(3277 * std::sin(2 * M_PI * 997 * i / 44100)) * gain;
        const double err = (shaped ? to_pcm16(v, carry) : int16_t(v)) - v;
        avg += (err - avg) / 8;
        sum += avg * avg, sig += v * v;
    }
    return 10 * std::log10(sig / sum);
}

static void test_pcm16()
{
    float carry = 0;
    for (int v : {-32768, -32767, -1, 0, 1, 12345, 32767}) assert(to_pcm16(float(v), carry) == v && carry == 0);  // full volume: untouched
    assert(to_pcm16(40000, carry) == 32767 && carry == 0 && to_pcm16(-40000, carry) == -32768 && carry == 0);     // clipping isn't owed later
    assert(to_pcm16(0.5f, carry) == 1);
    for (int i = 0; i < 100; i++) assert(to_pcm16(0, carry) == 0);  // silence stays silent
    const float gain = volume_gain_q15(28) / 32768.f;
    assert(quiet_snr(gain, true) > quiet_snr(gain, false) + 6);
}

static void test_alarm()
{
    using app::AlarmTone;
    for (AlarmTone tone : {AlarmTone::Classic, AlarmTone::Chime, AlarmTone::Buzzer})
        for (uint32_t rate : {16000u, 44100u, 48000u}) {
            ToneGen g;
            g.start(tone, rate);
            const uint32_t n = tone == AlarmTone::Chime ? rate * 5 / 2 : rate;
            float peak = 0;
            uint32_t loud = 0;
            for (uint32_t f = 0; f < n; f++) {
                const float v = g.next();
                peak = std::max(peak, std::fabs(v));
                loud += std::fabs(v) > 0.01f;
            }
            assert(peak > 0.2f && peak <= 0.5f);         // audible, with headroom for the music under it
            assert(loud > n / 10 && loud < n * 9 / 10);  // a pattern: sound and pauses
        }
    // Against the reference formulas: Classic is a 2 kHz sine during the pips; Chime's ding decays as exp(-3 t).
    ToneGen c;
    c.start(AlarmTone::Classic, 16000);
    for (uint32_t f = 0; f < 32000; f++) {
        const float v = c.next(), t = float(f % 16000) / 16000;
        const uint32_t ms = f % 16000 * 1000 / 16000;
        const float want = ms < 700 && ms % 200 < 100 ? 0.37f * std::sin(2 * float(M_PI) * 2000 * t) : 0;
        assert(std::fabs(v - want) < 0.02f);
    }
    ToneGen ch;
    ch.start(AlarmTone::Chime, 44100);
    float peak = 0;
    for (uint32_t f = 0; f < 44100 * 3 / 10; f++) peak = f >= 44100 / 5 ? std::max(peak, std::fabs(ch.next())) : (ch.next(), 0.f);
    // 0.2-0.3 s in: exp(-0.6) of the strike, times the waveform's own peak (0.8 sin x + 0.2 sin 2x tops at 0.881)
    assert(std::fabs(peak / (0.5f * 0.881f) - std::exp(-3 * 0.2f)) < 0.03f);
    ToneGen none;
    none.start(AlarmTone::None, 16000);
    for (int f = 0; f < 16000; f++) assert(none.next() == 0);
    assert(std::fabs(alarm_ramp(0) - app::ALARM_RAMP_START_PERCENT / 100.f) < 1e-6f);
    assert(alarm_ramp(app::ALARM_RAMP_S * 500) > alarm_ramp(0) && alarm_ramp(app::ALARM_RAMP_S * 500) < 1);
    assert(alarm_ramp(app::ALARM_RAMP_S * 1000) == 1 && alarm_ramp(3600000) == 1);
}

// One Ogg page holding whole packets (each under 255 * 255 bytes), lacing as RFC 3533 says.
static std::string ogg_page(const std::vector<std::string> &packets, bool bos)
{
    std::string lacing, body;
    for (const std::string &p : packets) {
        size_t n = p.size();
        for (; n >= 255; n -= 255) lacing += char(255);
        lacing += char(n);
        body += p;
    }
    std::string page = "OggS";
    page += char(0), page += char(bos ? 2 : 0);
    page.append(20, '\0');  // granule, serial, sequence, CRC: not checked
    page += char(lacing.size());
    return page + lacing + body;
}

static std::string le32(uint32_t v) { return {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; }

static void test_ogg_flac()
{
    const std::string info(34, '\x11');
    const std::string head = std::string("\x7F" "FLAC\x01\x00\x00\x02" "fLaC", 13) + '\x00' + std::string("\x00\x00\x22", 3) + info;
    std::string comment = std::string("\x84\x00\x00\x00", 4) + le32(3) + "abc" + le32(3);
    for (const char *kv : {"title=Song", "ARTIST=Band", "junk"}) comment += le32(uint32_t(strlen(kv))) + kv;
    std::string frame(300, '\x22');  // spans two lacing segments
    frame[0] = char(0xFF), frame[1] = char(0xF8);
    const std::string frame2 = std::string("\xFF\xF9", 2) + "xyz";
    // Song 1, then song 2 restarts the logical stream with its own headers (dropped) and a garbage page at the end.
    const std::string stream = ogg_page({head}, true) + ogg_page({comment}, false) + ogg_page({frame, frame2}, false) +
                               ogg_page({head}, true) + ogg_page({frame2}, false);
    assert(is_ogg_flac(reinterpret_cast<const uint8_t *>(stream.data()), stream.size()));
    assert(!is_ogg_flac(reinterpret_cast<const uint8_t *>("OggS"), 4));
    const std::string want = std::string("fLaC") + '\x80' + std::string("\x00\x00\x22", 3) + info + frame + frame2 + frame2;
    for (size_t chunk : {size_t(1), size_t(7), size_t(64), stream.size()}) {
        OggFlac d;
        std::string out, title;
        for (size_t at = 0; at < stream.size(); at += chunk)
            assert(d.feed(reinterpret_cast<const uint8_t *>(stream.data()) + at, std::min(chunk, stream.size() - at), out, &title));
        assert(out == want);
        assert(title == "Band - Song");
        assert(!d.feed(reinterpret_cast<const uint8_t *>("NotOgg!!" "0123456789012345678901234"), 33, out, &title));
    }
    // A truncated comment block can't read past its end.
    OggFlac d;
    std::string out, title;
    const std::string bad = ogg_page({std::string("\x84\x00\x00\x00", 4) + le32(999)}, false);
    assert(d.feed(reinterpret_cast<const uint8_t *>(bad.data()), bad.size(), out, &title));
    assert(title.empty() && out.empty());
    // A vendor length near 4 GB must not wrap past the checks (size_t is 32 bits on the device).
    OggFlac d2;
    const std::string wrap = ogg_page({std::string("\x84\x00\x00\x00", 4) + le32(0xFFFFFFF8u) + le32(1) + le32(7) + "TITLE=x"}, false);
    assert(d2.feed(reinterpret_cast<const uint8_t *>(wrap.data()), wrap.size(), out, &title));
    assert(title.empty() && out.empty());
}

// A transport stream built by hand: PAT -> PMT (stream type `type`) -> PES packets (PTS header) carrying `frames`.
static std::vector<uint8_t> ts_packet(int pid, bool start, const std::vector<uint8_t> &payload, bool stuffed = false)
{
    std::vector<uint8_t> p(188, 0xFF);
    p[0] = 0x47, p[1] = uint8_t((start ? 0x40 : 0) | (pid >> 8)), p[2] = uint8_t(pid), p[3] = stuffed ? 0x30 : 0x10;
    size_t at = 4;
    if (stuffed) {  // an adaptation field filling the packet up to the payload, like a PES tail
        const size_t af = 188 - 4 - payload.size() - 1;
        p[4] = uint8_t(af), p[5] = 0x00, at = 5 + af;
    }
    assert(at + payload.size() == 188 || !stuffed);
    std::copy(payload.begin(), payload.end(), p.begin() + long(at));
    return p;
}

static std::vector<uint8_t> make_ts(int type, int pmt_pid, int audio_pid, const std::vector<uint8_t> &es, std::vector<uint8_t> *want)
{
    std::vector<uint8_t> out;
    auto add = [&](const std::vector<uint8_t> &v) { out.insert(out.end(), v.begin(), v.end()); };
    std::vector<uint8_t> pat = {0x00, 0x00, 0xB0, 0x0D, 0x00, 0x01, 0xC1, 0x00, 0x00, 0x00, 0x01, uint8_t(0xE0 | (pmt_pid >> 8)), uint8_t(pmt_pid), 0, 0, 0, 0};
    add(ts_packet(0, true, pat));
    std::vector<uint8_t> pmt = {0x00, 0x02, 0xB0, 0x12, 0x00, 0x01, 0xC1, 0x00, 0x00, 0xE1, 0x01, 0xF0, 0x00,
                                uint8_t(type), uint8_t(0xE0 | (audio_pid >> 8)), uint8_t(audio_pid), 0xF0, 0x00, 0, 0, 0, 0};
    add(ts_packet(pmt_pid, true, pmt));
    const std::vector<uint8_t> pes_head = {0x00, 0x00, 0x01, 0xC0, 0x04, 0x7A, 0x80, 0x80, 0x05, 0x21, 0xC8, 0xF9, 0x91, 0x3B};
    for (size_t at = 0; at < es.size();) {  // 3 PES packets worth, split over TS packets of 184 payload bytes
        std::vector<uint8_t> chunk(pes_head);
        const size_t n = std::min<size_t>(es.size() - at, 400);
        chunk.insert(chunk.end(), es.begin() + long(at), es.begin() + long(at + n));
        for (size_t o = 0; o < chunk.size();) {
            const size_t m = std::min<size_t>(chunk.size() - o, 184);
            add(ts_packet(audio_pid, o == 0, std::vector<uint8_t>(chunk.begin() + long(o), chunk.begin() + long(o + m)), m < 184));
            o += m;
        }
        if (want) want->insert(want->end(), es.begin() + long(at), es.begin() + long(at + n));
        at += n;
    }
    return out;
}

static void test_ts_audio()
{
    std::vector<uint8_t> es;
    for (int i = 0; i < 1500; i++) es.push_back(uint8_t(i * 7 + 3));  // stands in for ADTS frames: only the bytes matter here
    std::vector<uint8_t> want;
    const std::vector<uint8_t> ts = make_ts(0x0F, 4095, 257, es, &want);  // Power POP's odd PMT pid
    assert(want == es);
    {   // whole, in one feed
        TsAudio a;
        std::vector<uint8_t> out;
        assert(a.kind() == TsAudio::Kind::Unknown);
        a.feed(ts.data(), ts.size(), out);
        assert(a.kind() == TsAudio::Kind::Aac && out == es);
    }
    for (const size_t step : {size_t(1), size_t(7), size_t(187), size_t(188), size_t(189), size_t(1000)}) {  // any split of the bytes
        TsAudio a;
        std::vector<uint8_t> out;
        for (size_t at = 0; at < ts.size(); at += step) a.feed(ts.data() + at, std::min(step, ts.size() - at), out);
        assert(a.kind() == TsAudio::Kind::Aac && out == es);
    }
    {   // garbage first, then a stream: it finds the sync byte
        std::vector<uint8_t> junk = {0x12, 0x34, 0x56, 0x00, 0x99};
        junk.insert(junk.end(), ts.begin(), ts.end());
        TsAudio a;
        std::vector<uint8_t> out;
        a.feed(junk.data(), junk.size(), out);
        assert(a.kind() == TsAudio::Kind::Aac && out == es);
    }
    {   // MP3 in TS (type 0x03): left to the generic decoder, nothing extracted
        const std::vector<uint8_t> mp3 = make_ts(0x03, 32, 33, es, nullptr);
        TsAudio a;
        std::vector<uint8_t> out;
        a.feed(mp3.data(), mp3.size(), out);
        assert(a.kind() == TsAudio::Kind::Other && out.empty());
    }
    {   // a feed that starts after the PAT / PMT (a mid-segment chunk): nothing is guessed
        TsAudio a;
        std::vector<uint8_t> out;
        a.feed(ts.data() + 2 * 188, ts.size() - 2 * 188, out);
        assert(a.kind() == TsAudio::Kind::Unknown && out.empty());
    }
}

// The stretcher: length by the speed, the pitch unchanged, no jumps at the joins.
void test_stretch()
{
    constexpr int RATE = 44100;
    constexpr double F = 220;
    for (int speed : {75, 125, 150, 200}) {
        Stretch s;
        std::vector<int16_t> in(2 * 1152), part, out;
        constexpr int BLOCKS = 200;
        for (int b = 0; b < BLOCKS; b++) {
            for (int i = 0; i < 1152; i++) in[2 * i] = in[2 * i + 1] = int16_t(10000 * std::sin(2 * M_PI * F * (b * 1152 + i) / RATE));
            s.feed(in.data(), 1152, RATE, speed, part);
            out.insert(out.end(), part.begin(), part.end());
        }
        const double frames = out.size() / 2, want = BLOCKS * 1152 * 100.0 / speed;
        assert(std::fabs(frames - want) < RATE / 10);
        int rising = 0, jump = 0;
        for (size_t i = 1; i < out.size() / 2; i++) {
            rising += out[2 * i - 2] < 0 && out[2 * i] >= 0;
            jump = std::max(jump, std::abs(out[2 * i] - out[2 * i - 2]));
        }
        assert(std::fabs(rising * RATE / frames - F) < 4);
        assert(jump < 900);  // a 220 Hz sine moves 313 a frame at most
    }
}

void test_icy_elapsed()
{
    const std::string head = "StreamTitle='Ramble On~Led Zeppelin~~1969~~243~2026-12-14T18:56:39~2026-12-14T18:57:11~Virgin Radio Classic Rock~", tail = "~3829';StreamUrl='';";
    assert(icy_elapsed_ms(head + "32.20" + tail) == 32200 && icy_elapsed_ms(head + ".63" + tail) == 630);
    assert(icy_elapsed_ms(head + tail) == -1 && icy_elapsed_ms(head + "x" + tail) == -1);
    const std::string heart = "StreamTitle='Starship - Nothing's Gonna Stop Us Now';StreamUrl='';inf='LZEQX';track_info='k4Smc3RhdHVzoUihQNJrKj4hpHR5cGWhVKJpZKYxMTQwODKEpnN0YXR1c6FDoUDSayo/B6R0eXBloVSiaWSmMTcwNTQzhKZzdGF0dXOhQ6FA0msqP9WkdHlwZaFUomlkpjExMjEwMA==';UTC='";
    assert(icy_elapsed_ms(heart + "20261222T091127.897';") == 158897 && icy_elapsed_ms(heart + "20261222T090000.000';") == -1);
    assert(icy_elapsed_ms(heart) == -1 && icy_elapsed_ms("track_info='!';UTC='20261222T091127.897';") == -1);
    assert(icy_elapsed_ms("StreamTitle='Led Zeppelin - Ramble On';") == -1 && icy_elapsed_ms("") == -1);
}

int main()
{
    test_icy_elapsed();
    test_stretch();
    test_ts_audio();
    test_ogg_flac();
    test_format();
    test_playlist();
    test_icy_title();
    test_hls();
    test_id3();
    test_demux();
    test_spectrum();
    test_eq();
    test_pcm16();
    test_alarm();
    puts("audio_logic: OK");
}
