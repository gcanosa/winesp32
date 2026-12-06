// Host check for media_dir's pure logic. Run all host tests with tools/host_tests.sh.
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cstdio>

#include "media_logic.h"
#include "xml.h"

using namespace media;
using namespace media::detail;

void test_json()
{
    const std::vector<Station> st = {{"Groove \"Salad\"", "http://a/1", "Downtempo", "US", true}, {"B", "http://b", "", "", false, true}};  // the trial flag round-trips
    assert(stations_from_json(stations_to_json(st).c_str()) == st);
    const auto odd = [](int i) { return i % 2 == 1; };
    assert(next_working(0, 5, odd) == 2 && next_working(4, 5, odd) == 0 && next_working(3, 5, odd) == 4 && next_working(2, 3, odd) == 0);
    assert(next_working(0, 1, odd) == -1 && next_working(1, 2, odd) == 0 && next_working(0, 2, odd) == -1);
    assert(stations_from_json("[{\"url\":\"http://x\"},{\"name\":\"no url\"}]").size() == 1);
    assert(stations_from_json("garbage").empty() && stations_from_json(nullptr).empty());
    const std::vector<Podcast> pods = {{"Show", "Me", "https://f/rss", "https://i.jpg"}};
    assert(podcasts_from_json(podcasts_to_json(pods).c_str()) == pods);
    ResumeDb db;
    db.positions["https://e/1.mp3"] = 123456;
    db.history.push_back({"Ep 1", "https://e/1.mp3", "Show", 1790000000});
    assert(resume_from_json(resume_to_json(db).c_str()) == db);
}

void test_m3u()
{
    const std::vector<Station> st = {{"One", "http://one/s", "Jazz", "", false}, {"Two", "https://two/s.m3u8", "", "", false}};
    const std::vector<Station> back = from_m3u(to_m3u(st));
    assert(back.size() == 2 && back[0].name == "One" && back[0].genre == "Jazz" && back[1].url == "https://two/s.m3u8");
    const auto plain = from_m3u("http://bare/stream\r\n#comment\r\n#EXTINF:-1 tvg-logo=\"a,b\",Name, with comma\r\nhttp://n\r\n");
    assert(plain.size() == 2 && plain[0].name == "http://bare/stream" && plain[1].name == "with comma");
}

void test_rss()
{
    assert(parse_duration("1:02:03") == 3723 && parse_duration("62:03") == 3723 && parse_duration("3723") == 3723);
    assert(parse_duration("") == 0 && parse_duration("abc") == 0);
    assert(short_date("Tue, 03 Nov 2026 10:00:00 GMT") == "3 Nov 2026" && date_key("Tue, 03 Nov 2026 10:00:00 +0000") == 20261103);
    assert(date_key("3 Nov 2026") == 20261103 && date_key("") == 0);
    assert(xml::unescape(" <![CDATA[A & B]]> ") == "A & B" && xml::unescape("Rock &amp; Roll &#8211; &#x41;") == "Rock & Roll \xE2\x80\x93 A");
    assert(xml::unescape("AT&T") == "AT&T");

    const char *xml = R"(<?xml version="1.0"?><rss xmlns:itunes="x"><channel>
      <title>My &amp; Show</title><itunes:author>Host</itunes:author><itunes:title>ignored</itunes:title>
      <image><title>img title</title></image>
      <item><title>Old</title><pubDate>Mon, 02 Nov 2026 08:00:00 GMT</pubDate>
        <enclosure url="https://cdn/old.mp3?a=1&amp;b=2" length="1" type="audio/mpeg"/><itunes:duration>45:00</itunes:duration></item>
      <item><title><![CDATA[New <b>one</b>]]></title><pubDate>Tue, 03 Nov 2026 08:00:00 GMT</pubDate>
        <guid isPermaLink="false">g-2</guid><enclosure type="audio/mpeg" url='https://cdn/new.mp3'/></item>
      <item><title>No audio</title></item>
    </channel></rss>)";
    Feed f;
    assert(parse_rss(xml, f, 50));
    assert(f.title == "My & Show" && f.author == "Host" && f.episodes.size() == 2);
    assert(f.episodes[0].title == "New <b>one</b>" && f.episodes[0].guid == "g-2" && f.episodes[0].date == "3 Nov 2026");
    assert(f.episodes[1].url == "https://cdn/old.mp3?a=1&b=2" && f.episodes[1].duration_s == 2700);
    assert(parse_rss(xml, f, 1) && f.episodes.size() == 1 && f.episodes[0].title == "New <b>one</b>");
    assert(!parse_rss("<html>nope</html>", f, 50));
}

void test_search()
{
    auto it = parse_search(Directory::ITunes, R"({"resultCount":2,"results":[
        {"collectionName":"A","artistName":"B","feedUrl":"https://f/a","artworkUrl100":"https://i"},{"collectionName":"no feed"}]})");
    assert(it.size() == 1 && it[0].title == "A" && it[0].feed_url == "https://f/a");
    assert(parse_search(Directory::PodcastIndex, R"({"feeds":[{"title":"P","author":"Q","url":"https://p"}]})")[0].feed_url == "https://p");
    assert(parse_search(Directory::Fyyd, R"({"data":[{"title":"F","xmlURL":"https://fy"}]})")[0].title == "F");
    assert(search_url(Directory::ITunes, "the daily").find("term=the%20daily") != std::string::npos);

    const auto radio = parse_radio_search(R"([
        {"name":" Jazz FM \n","url":"http://a/pls","url_resolved":"http://a/stream","tags":"jazz,smooth jazz","countrycode":"US","codec":"MP3","hls":0},
        {"name":"Same","url_resolved":"http://a/stream","codec":"MP3","hls":0},
        {"name":"Lossless","url_resolved":"http://b","codec":"FLAC","hls":0},
        {"name":"Live HLS","url_resolved":"https://c/x.m3u8","codec":"UNKNOWN","hls":1,"tags":""},
        {"name":"","url":"http://d","codec":"AAC+","hls":0}])");
    assert(radio.size() == 3);
    assert(radio[0].name == "Jazz FM" && radio[0].url == "http://a/stream" && radio[0].genre == "Jazz" && radio[0].country == "US");
    assert(radio[1].name == "Live HLS" && radio[1].genre.empty());
    assert(radio[2].url == "http://d" && radio[2].name == "http://d");
    assert(parse_radio_search("{}").empty());
    assert(radio_search_url({"rock & roll", "", "", StationOrder::Popular}).find("&name=rock%20%26%20roll") != std::string::npos);
    const std::string browse = radio_search_url({"", "hip hop", "BR", StationOrder::Trending});
    assert(browse.find("order=clicktrend") != std::string::npos && browse.find("&tag=hip%20hop") != std::string::npos);
    assert(browse.find("&countrycode=BR") != std::string::npos && browse.find("&name=") == std::string::npos);
    assert(radio_search_url({}).find("order=clickcount") != std::string::npos);

    const auto countries = parse_countries(R"([{"name":"Germany","iso_3166_1":"DE","stationcount":6618},
        {"name":"The United States Of America","iso_3166_1":"US","stationcount":12033},
        {"name":"Nowhere","iso_3166_1":"","stationcount":3}, {"name":"Empty","iso_3166_1":"XX","stationcount":0}])");
    assert(countries.size() == 2 && countries[0].code == "US" && countries[0].name == "United States Of America");
    assert(countries[1].name == "Germany" && countries[1].stations == 6618);
}

static void test_music()
{
    assert(is_music_file("a.mp3") && is_music_file("B.FLAC") && is_music_file("x.y.Opus") && is_music_file("t.m4a"));
    assert(!is_music_file("cover.jpg") && !is_music_file("mp3") && !is_music_file("notes.txt") && !is_music_file("a.mp3.bak"));
    assert(track_title("01 - Song.mp3") == "01 - Song" && track_title("v1.2 Mix.flac") == "v1.2 Mix" && track_title(".hidden") == ".hidden");
    std::vector<DirEntry> e = {{"10 Ten.mp3", false}, {"b", true}, {"2 two.mp3", false}, {"A", true},
                               {"02 Two again.mp3", false}, {"apple.mp3", false}, {"Zed.mp3", false}, {"1.mp3", false}};
    sort_folder(e);
    const std::vector<DirEntry> want = {{"A", true}, {"b", true}, {"1.mp3", false}, {"02 Two again.mp3", false},
                                        {"2 two.mp3", false}, {"10 Ten.mp3", false}, {"apple.mp3", false}, {"Zed.mp3", false}};
    assert(e == want);

    // macOS file names arrive decomposed: o + U+0301 -> o-acute; other text untouched.
    assert(compose_accents("Cancio\xCC\x81n") == "Canci\xC3\xB3n");
    assert(compose_accents("Sen\xCC\x83" "al, Mu\xCC\x88" "ller, Franc\xCC\xA7" "ois") == "Se\xC3\xB1" "al, M\xC3\xBC" "ller, Fran\xC3\xA7" "ois");
    assert(compose_accents("x\xCC\x81 \xC3\xB3 plain") == "x\xCC\x81 \xC3\xB3 plain");  // no x-acute: as it was
    assert(compose_accents("a\xCC") == "a\xCC" && compose_accents("") == "");                // cut short
    assert(track_title("02 - Cancio\xCC\x81n de prueba.mp3") == "02 - Canci\xC3\xB3n de prueba");

    assert(track_title("Rock/01 - Song.mp3") == "01 - Song" && track_title("a/b.c/d.flac") == "d");
    assert(queue_path("/sdcard", "/sdcard", "a.mp3") == "a.mp3" && queue_path("/sdcard", "/sdcard/M/Rock", "b.mp3") == "M/Rock/b.mp3");
    assert(queue_path("/sdcard", "/other", "a.mp3").empty() && queue_path("/sdcard", "/sdcardx", "a.mp3").empty() &&
           queue_path("/sdcard", "/sdcard", "x/a.mp3").empty() && queue_path("/sdcard", "/sdcard", "").empty());
    const std::vector<std::string> q = {"a.mp3", "M/Rock/b.flac", "C\xC3\xA1ncion.m4a"};
    assert(queue_from_text(queue_to_text(q)) == q);
    assert((queue_from_text("a.mp3\r\n\n/abs.mp3\n../x.mp3\nnotes.txt\nok.ogg  \n") == std::vector<std::string>{"a.mp3", "ok.ogg"}));
    using settings::PlayMode;
    assert(track_after_end(PlayMode::Once, 0, 3) == 1 && track_after_end(PlayMode::Once, 2, 3) == -1);
    assert(track_after_end(PlayMode::Folder, 2, 3) == 0 && track_after_end(PlayMode::Folder, 1, 3) == 2);
    assert(track_after_end(PlayMode::Track, 2, 3) == 2 && track_after_end(PlayMode::Once, 0, 0) == -1);
    std::vector<bool> played(4, false);  // a round plays every track once; the next never starts with the one that just ended
    int cur = -1;
    for (int round = 0; round < 3; round++) {
        std::vector<int> seen;
        for (int i = 0; i < 4; i++) {
            const int n = shuffle_pick(played, cur, uint32_t(round * 7 + i * 3 + 1), true);
            assert(n >= 0 && n < 4 && n != cur);
            seen.push_back(cur = n);
        }
        if (round == 0) {
            std::sort(seen.begin(), seen.end());
            assert((seen == std::vector<int>{0, 1, 2, 3}));
        }
    }
    std::vector<bool> one(1, false), none;
    assert(shuffle_pick(one, 0, 5, true) == 0 && shuffle_pick(one, 0, 9, true) == 0 && shuffle_pick(none, 0, 1, true) == -1);
    std::vector<bool> once(3, false);  // no wrap: three picks play everything, then it stops
    int at = -1, got = 0;
    while ((at = shuffle_pick(once, at, uint32_t(got * 5 + 2), false)) >= 0) got++;
    assert(got == 3);
    assert(music_upload_path("/sdcard", "", "a.mp3") == "/sdcard/a.mp3");
    assert(music_upload_path("/sdcard", "Music/Rock", "B.flac") == "/sdcard/Music/Rock/B.flac");
    for (const char *folder : {"..", "a/../b", "/abs", "a//b", "winesp", "c:x", "a\\b"})
        assert(music_upload_path("/sdcard", folder, "a.mp3").empty());
    for (const char *name : {"notes.txt", "../a.mp3", "x/a.mp3", ".", ""}) assert(music_upload_path("/sdcard", "M", name).empty());
    assert(music_upload_path("/sdcard", "Music/winesp", "a.mp3") == "/sdcard/Music/winesp/a.mp3");  // only the top one is ours
}

int main()
{
    test_music();
    test_json();
    test_m3u();
    test_rss();
    test_search();
    puts("media_logic: OK");
}
