// Host check for media_dir's pure logic. Run all host tests with tools/host_tests.sh.
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cstdio>

#include "lyrics.h"
#include "media_logic.h"
#include "xml.h"

using namespace media;
using namespace media::detail;

void test_json()
{
    std::vector<Station> st = {{"Groove \"Salad\"", "http://a/1", "Downtempo", "US", true}, {"B", "http://b", "", "", false, true}};  // the trial flag round-trips
    st[0].lyrics_ms = -500, st[0].cue_ms = 41000;
    assert(stations_from_json(stations_to_json(st).c_str()) == st);
    const auto odd = [](int i) { return i % 2 == 1; };
    assert(next_working(0, 5, odd) == 2 && next_working(4, 5, odd) == 0 && next_working(3, 5, odd) == 4 && next_working(2, 3, odd) == 0);
    assert(next_working(0, 1, odd) == -1 && next_working(1, 2, odd) == 0 && next_working(0, 2, odd) == -1);
    assert(stations_from_json("[{\"url\":\"http://x\"},{\"name\":\"no url\"}]").size() == 1);
    assert(stations_from_json("garbage").empty() && stations_from_json(nullptr).empty());
    const std::vector<Podcast> pods = {{"Show", "Me", "https://f/rss", "https://i.jpg", 20261104}};  // since: the day it was subscribed
    assert(podcasts_from_json(podcasts_to_json(pods).c_str()) == pods);
    ResumeDb db;
    db.finished = {url_hash("https://e/0.mp3"), 7};
    assert(url_hash("a") != url_hash("b") && resume_from_json(resume_to_json(db).c_str()).finished == db.finished);
    db.positions["https://e/1.mp3"] = 123456;
    db.history.push_back({"Ep 1", "https://e/1.mp3", "Show", 1790000000});
    assert(resume_from_json(resume_to_json(db).c_str()) == db);
}

void test_cover()
{
    const char *json = R"({"results":[{"artistName":"Stranger","artworkUrl100":"https://x.mzstatic.com/a/100x100bb.jpg"},
        {"artistName":"Daft Punk","collectionName":"Discovery","artworkUrl100":"https://x.mzstatic.com/b/100x100bb.jpg"}]})";
    assert(parse_cover(json, "daft punk around the world") == "https://x.mzstatic.com/b/100x100bb.jpg");  // the stranger is skipped
    const char *tricky = R"({"resultCount":2,"results":[{"collectionName":"x } { \" y","genres":["a","b"],"artworkUrl100":"no"},
        {"artistName":"Real Show","artworkUrl100":"https://x.mzstatic.com/c/100x100bb.jpg","feed":{"n":{"m":1}}}]})";
    assert(parse_cover(tricky, "real show") == "https://x.mzstatic.com/c/100x100bb.jpg");  // braces inside a string don't confuse the split
    assert(parse_cover(R"({"results":[{"artistName":"Real Show","artworkUrl100":"u")", "real show").empty());  // cut off mid-object
    assert(parse_cover(json, "Some Jingle").empty() && parse_cover("garbage", "x").empty());
    assert(cover_sized("https://x.mzstatic.com/b/100x100bb.jpg", 320) == "https://x.mzstatic.com/b/320x320bb.jpg");
    assert(cover_sized("https://other.com/cover.jpg", 320) == "https://other.com/cover.jpg");
    // Deezer: the second source for songs; its covers come in any size
    assert(cover_sized("https://cdn-images.dzcdn.net/images/cover/abc/500x500-000000-80-0-0.jpg", 320) ==
           "https://cdn-images.dzcdn.net/images/cover/abc/320x320-000000-80-0-0.jpg");
    assert(deezer_search_url("Daft Punk One More Time") == std::string(app::DEEZER_SEARCH_URL) + "?limit=5&q=Daft%20Punk%20One%20More%20Time");
    const char *dz = R"({"data":[{"id":1,"title":"Other","artist":{"id":9,"name":"Somebody Else"},"album":{"title":"X","cover_big":"https://cdn/x/500x500-1.jpg"}},
        {"id":2,"title":"One More Time","artist":{"id":3,"name":"Daft Punk"},"album":{"title":"Discovery","cover_big":"https://cdn-images.dzcdn.net/i/c/d/500x500-000000-80-0-0.jpg"}}],"total":2})";
    assert(parse_deezer_cover(dz, "daft punk one more time", 320) == "https://cdn-images.dzcdn.net/i/c/d/320x320-000000-80-0-0.jpg");
    assert(parse_deezer_cover(dz, "some jingle", 320).empty() && parse_deezer_cover("{}", "x", 320).empty());
    // station logos: kept short and as plain http(s) URLs
    assert(clean_logo("https://x.org/l.png") == "https://x.org/l.png" && clean_logo("").empty());
    assert(clean_logo("ftp://x.org/l.png").empty() && clean_logo("https://x.org/a b.png").empty() && clean_logo("javascript:alert(1)").empty());
    assert(clean_logo("https://x.org/" + std::string(app::LOGO_URL_MAX, 'a')).empty());
    assert(webp_original_url("https://www.rockfm.fm/files/webp_185_185/uploads/2024/12/10/a.jpeg") == "https://www.rockfm.fm/files/image_185_185/uploads/2024/12/10/a.jpeg");
    assert(webp_original_url("https://x.org/files/webp_a_1/b.jpg").empty() && webp_original_url("https://x.org/l.png").empty());
    assert(favicon_url("https://theranchradio.org/favicon.ico") == std::string(app::FAVICON_URL) + "theranchradio.org&sz=128");
    assert(favicon_url("http://radio.example.es:8000/x?y") == std::string(app::FAVICON_URL) + "radio.example.es&sz=128");
    assert(favicon_url("https://upload.wikimedia.org/a.png").empty() && favicon_url("https://i.ibb.co/a.png").empty() && !favicon_url("https://notimgur.com/a.png").empty());
    assert(webp_original_url("https://upload.wikimedia.org/w/fr/thumb/d/d5/F.svg/1024px-F.svg.png") == "https://upload.wikimedia.org/w/fr/thumb/d/d5/F.svg/250px-F.svg.png");
    assert(webp_original_url("https://upload.wikimedia.org/w/thumb/d/F.svg/F.png").empty());
    assert(favicon_url("").empty() && favicon_url("https://localhost/a.png").empty());
    {
        const std::string big = "https://theranchradio.org/images/Ranch%20website%20logo.png";
        const std::string px = proxy_logo_url(big);
        assert(px == std::string(app::LOGO_PROXY_URL) + "https%3A%2F%2Ftheranchradio.org%2Fimages%2FRanch%2520website%2520logo.png&w=192&h=192&output=png&af&l=9");
        assert(logo_source(px) == big && logo_source(big) == big);
        assert(proxy_logo_url(px).empty() && proxy_logo_url("").empty());
        assert(favicon_url(px) == std::string(app::FAVICON_URL) + "theranchradio.org&sz=128");  // the site's, not wsrv.nl's
    }
    assert(radio_by_url_url("http://a/b?c=d") == std::string(app::RADIO_BROWSER_URL) + "/stations/byurl?url=http%3A%2F%2Fa%2Fb%3Fc%3Dd");
    const char *rb = R"([{"name":"A","favicon":""},{"name":"B","favicon":"x y"},{"name":"C","favicon":"http://i/logo.png"},{"name":"D","favicon":"http://i/other.png"}])";
    assert(parse_radio_logo(rb) == "http://i/logo.png" && parse_radio_logo("[]").empty() && parse_radio_logo("oops").empty());
    const Station rec = parse_radio_record(R"([{"name":" "},{"name":" Jazz FM ","tags":"jazz,x","countrycode":"US"},{"name":"B","favicon":"http://i/b.png"}])");
    assert(rec.name == "Jazz FM" && rec.genre == "Jazz" && rec.country == "US" && rec.logo == "http://i/b.png" && parse_radio_record("[]").name.empty());
    const char *named = R"([{"url":"http://p/l.m3u","url_resolved":"http://s/1","favicon":""},{"url":"http://x","url_resolved":"http://s/2","favicon":"http://i/no.png"},
        {"url":"https://p/l.m3u","url_resolved":"https://s/1","favicon":"http://i/yes.png"}])";
    assert(parse_radio_logo_for(named, "http://s/1") == "http://i/yes.png" && parse_radio_logo_for(named, "http://s/9").empty());
    assert(other_scheme("http://a/b") == "https://a/b" && other_scheme("https://a/b") == "http://a/b" && other_scheme("file:/a").empty());
    {  // the logo travels with the station: radio-browser search -> JSON -> M3U
        auto found = parse_radio_search(R"([{"name":"Q104.3","url_resolved":"http://s/q","codec":"AAC","tags":"rock","countrycode":"US","favicon":"https://i/q.png"},
            {"name":"NoLogo","url_resolved":"http://s/n","codec":"MP3","favicon":"not a url"}])");
        assert(found.size() == 2 && found[0].logo == "https://i/q.png" && found[1].logo.empty());
        for (Station &s : found) s.quality.clear();  // not saved
        assert(stations_from_json(stations_to_json(found).c_str()) == found);
        const auto back = from_m3u(to_m3u(found));
        assert(back.size() == 2 && back[0].logo == "https://i/q.png" && back[1].logo.empty());
    }
    assert(cover_search_url("a b", true).find("entity=podcast&limit=25&term=a%20b") != std::string::npos);
    assert(cover_search_url("a b", false).find("entity=song&limit=5&term=a%20b") != std::string::npos);
    assert(split_title("Artist - Song - Live") == std::make_pair(std::string("Artist"), std::string("Song - Live")));
    assert(split_title("Just a name") == std::make_pair(std::string(), std::string("Just a name")));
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
    assert(unix_time("Tue, 03 Nov 2026 10:00:00 +0100") == 1793696400 && unix_time("Tue, 03 Nov 2026 09:00:00 GMT") == 1793696400);
    assert(unix_time("3 Nov 2026") == 1793664000 && unix_time("Tue, 03 Nov 2026 04:00 -0500") == 1793696400 && unix_time("nope") == 0);
    assert(xml::unescape("a&#x110000;b&#xD800;c") == "a?b?c");  // not characters: no broken UTF-8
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

    // Fed in pieces of any size (a download arrives that way) it gives the same feed.
    for (const size_t piece : {1, 2, 3, 7, 50, 1000}) {
        RssReader reader(50);
        for (size_t at = 0; at < strlen(xml); at += piece) reader.push(std::string_view(xml + at, std::min(piece, strlen(xml) - at)));
        Feed g;
        assert(reader.finish(g) && g.title == "My & Show" && g.author == "Host" && g.episodes.size() == 2);
        assert(g.episodes[0].title == "New <b>one</b>" && g.episodes[1].duration_s == 2700);
    }
    // Only the newest max_episodes stay, whatever order the feed lists them in, with memory bounded as they arrive.
    std::string many = "<rss><channel><title>T</title>";
    for (int i = 1; i <= 100; i++) {
        char item[200];
        snprintf(item, sizeof item, "<item><title>E%d</title><pubDate>%d Nov 2026</pubDate><enclosure url=\"u%d\"/></item>", i, 1 + i % 28, i);
        many += item;
    }
    many += "</channel></rss>";
    RssReader keep(5);
    for (size_t at = 0; at < many.size(); at += 13) keep.push(std::string_view(many).substr(at, 13));
    Feed top;
    assert(keep.finish(top) && top.episodes.size() == 5 && top.episodes[0].date == "28 Nov 2026");
    keep.reset();
    assert(!keep.finish(top));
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

    // One station's streams together, the best first; the others keep their order.
    const char *streams = R"([
        {"name":"Paradise 64k AAC","url":"u64","codec":"AAC","bitrate":64,"homepage":"https://www.p.com/"},
        {"name":"Other","url":"o","codec":"MP3","bitrate":0},
        {"name":"Paradise FLAC","url":"uf","codec":"OGG","bitrate":1441,"homepage":"https://p.com/home"},
        {"name":"Paradise","url":"u192","codec":"MP3","bitrate":192,"homepage":"http://p.com"},
        {"name":"Paradise","url":"copycat","codec":"MP3","bitrate":320,"homepage":"http://p.eu"},
        {"name":"Paradise 320 AAC","url":"u320","codec":"AAC","bitrate":320000,"homepage":"http://p.com"},
        {"name":"Opus","url":"op","codec":"OGG","bitrate":96}])";
    const auto urls = [](const std::vector<Station> &l) { std::string out; for (const Station &s : l) out += s.url + " "; return out; };
    const auto best = parse_radio_search(streams);
    assert(urls(best) == "u320 u192 u64 o copycat " && best[0].quality == "AAC 320" && best[3].quality == "MP3");
    const auto lossless = parse_radio_search(streams, true);
    assert(urls(lossless) == "u320 u192 u64 uf o copycat " && lossless[3].quality == "FLAC");
    const std::vector<Station> mix = {{"beta", "", "", "", false, false, "", "MP3 128"}, {"-- # Alpha", "", "", "", false, false, "", "MP3"},
                                      {"Gamma", "", "", "", false, false, "", "FLAC"}, {"Delta", "", "", "", false, false, "", "AAC+ 320"}};
    assert((sorted_stations(mix, StationSort::Default) == std::vector<int>{0, 1, 2, 3}));
    assert((sorted_stations(mix, StationSort::Bitrate) == std::vector<int>{2, 3, 0, 1}));
    assert((sorted_stations(mix, StationSort::Name) == std::vector<int>{1, 0, 3, 2}));
    assert(station_key("Virgin Radio Rock ’70") == station_key("Virgin Radio Rock '70") && station_key("Rock '70") != station_key("Rock '80"));
    assert(station_key("Soma (128k MP3)") == "soma" && station_key("Radio 24") == "radio24" && station_key("WALM 2 HD") == "walm2");
    assert(radio_search_url({"rock & roll", "", "", StationOrder::Popular, false, false}).find("&name=rock%20%26%20roll") != std::string::npos);
    const std::string browse = radio_search_url({"", "hip hop", "BR", StationOrder::Trending, false, false});
    assert(browse.find("order=clicktrend") != std::string::npos && browse.find("&tag=hip%20hop") != std::string::npos);
    assert(browse.find("&countrycode=BR") != std::string::npos && browse.find("&name=") == std::string::npos);
    assert(radio_search_url({}).find("order=clickcount") != std::string::npos);

    const auto sc = parse_shoutcast_search(R"([{"ID":7,"Name":"Small","Format":"audio/mpeg","Genre":"Jazz","Listeners":3},
        {"ID":100342572,"Name":" Mystery FM ","Format":"audio/mpeg","Genre":"dance, House","Bitrate":128,"Listeners":34308},
        {"ID":9,"Name":"Flac","Format":"audio/flac","Listeners":99999}, {"ID":10,"Name":"AAC+","Format":"audio/aacp","Listeners":5}])");
    assert(sc.size() == 3 && sc[0].name == "Mystery FM" && sc[0].genre == "Dance" && sc[0].country.empty() && sc[0].quality == "MP3 128");
    assert(sc[0].url == std::string(app::SHOUTCAST_TUNEIN_URL) + "100342572" && sc[1].name == "AAC+" && sc[2].name == "Small");
    assert(parse_shoutcast_search("{}").empty());
    assert(shoutcast_request({"mystery fm", "", "", StationOrder::Popular, true, false}) == std::make_pair(std::string(app::SHOUTCAST_DIR_URL) + "/Search/UpdateSearch", std::string("query=mystery%20fm")));
    assert(shoutcast_request({"", "jazz", "", StationOrder::Popular, true, false}).second == "genrename=jazz" && shoutcast_request({}).first.ends_with("/Home/Top"));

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

static void test_playlists()
{
    assert(is_stream_url("http://a/b") && is_stream_url("HTTPS://a") && !is_stream_url("http://") && !is_stream_url("Pop/a.mp3"));
    PlaylistItem s{" https://x.fm/live \n", "Trance\tFM "}, f{"Pop/a.mp3", "ignored"}, bad1{"/abs/a.mp3", ""}, bad2{"../a.mp3", ""},
        bad3{"notes.txt", ""}, bad4{"Pop\\a.mp3", ""}, bad5{"", ""};
    assert(clean_playlist_item(s) && s.url == "https://x.fm/live" && s.name == "Trance FM");
    assert(clean_playlist_item(f) && f.name.empty());
    for (PlaylistItem *b : {&bad1, &bad2, &bad3, &bad4, &bad5}) assert(!clean_playlist_item(*b));
    PlaylistItem unnamed{"http://x/y", ""};
    assert(clean_playlist_item(unnamed) && unnamed.name == "http://x/y");

    // entries as the player holds them: a stream is "url<TAB>name", a file its path
    assert(playlist_entry(s) == "https://x.fm/live\tTrance FM" && playlist_entry(f) == "Pop/a.mp3");
    assert(entry_stream_url(playlist_entry(s)) == "https://x.fm/live" && entry_stream_url("Pop/a.mp3").empty());
    assert(track_title("https://x.fm/live\tTrance FM") == "Trance FM" && track_title("Pop/02 - Song.mp3") == "02 - Song");

    const std::vector<Playlist> lists = {{"English news", {s, unnamed}}, {"Local pop", {f}}, {"Empty", {}}};
    bool valid = false;
    assert(playlists_from_json(playlists_to_json(lists).c_str(), &valid) == lists && valid);
    assert(playlists_from_json("[{\"name\":\"A\",\"items\":[{\"url\":\"x.txt\"},{\"url\":\"a.flac\"}]},{\"items\":[]}]", &valid).size() == 2 && valid);
    const std::vector<Playlist> named = playlists_from_json("[{\"name\":\" \"},{}]");
    assert(named.size() == 2 && named[0].name == "Playlist 1" && named[1].name == "Playlist 2");
    assert(playlists_from_json("{\"stations\":[]}", &valid).empty() && !valid);
    assert(playlists_from_json("not json", &valid).empty() && !valid && playlists_from_json(nullptr).empty());

    std::string many = "[";  // sizes are capped, in lists and in items
    for (int i = 0; i < 30; i++) many += std::string(i ? "," : "") + "{\"name\":\"L\",\"items\":[{\"url\":\"a.mp3\"}]}";
    assert(playlists_from_json((many + "]").c_str()).size() == size_t(app::PLAYLISTS_MAX));
    std::string items = "[{\"items\":[";
    for (int i = 0; i < 150; i++) items += std::string(i ? "," : "") + "{\"url\":\"a" + std::to_string(i) + ".mp3\"}";
    assert(playlists_from_json((items + "]}]").c_str())[0].items.size() == size_t(app::PLAYLIST_ITEMS_MAX));

    // M3U round trip, and lists written by other tools (Windows paths, no titles, absolute paths, plain files)
    const Playlist back = playlist_from_m3u("", playlist_to_m3u(lists[0]));
    assert(back == lists[0]);
    assert(playlist_from_m3u("", playlist_to_m3u(lists[1])) == lists[1]);
    assert(playlist_from_m3u("Mine", playlist_to_m3u(lists[0])).name == "Mine");
    const Playlist other = playlist_from_m3u("W", "#EXTM3U\r\n#EXTINF:123,Some Song\r\nPop\\Some Song.mp3\r\nC:\\abs.mp3\r\n/abs.mp3\r\n#EXTINF:-1,Radio\r\nhttp://r/s\r\n");
    assert((other.items == std::vector<PlaylistItem>{{"Pop/Some Song.mp3", ""}, {"http://r/s", "Radio"}}));
}

static void test_song_log()
{
    std::string log;
    assert(log_song(log, 1000000, "A - One", "FM"));
    assert(!log_song(log, 1000100, "A - One", "FM"));  // the same play
    assert(log_song(log, 1000100, "A\t- \"Two\"", "FM"));
    assert(log_song(log, 1000100, "B - Three", "Other"));  // the same second: still its own name
    std::vector<int64_t> at;
    each_song(log, [&](const HeardSong &s) { at.push_back(s.at); });
    assert((at == std::vector<int64_t>{1000101, 1000100, 1000000}));
    assert(log_keep(log, 1000000, true) && !log_keep(log, 1000000, true) && !log_keep(log, 5, true));
    for (int i = 0; i < app::SONG_LOG_MAX + 5; i++) assert(log_song(log, 2000000 + i, "S - " + std::to_string(i), "FM"));
    int kept = 0, rest = 0;
    each_song(log, [&](const HeardSong &s) { (s.kept ? kept : rest)++; });
    assert(kept == 1 && rest == app::SONG_LOG_MAX);
    log_clear(log);
    assert(log == "1000000\t1\tA - One\tFM\n");
    int n = 0;
    each_song("junk\n\n12\n77\t0\tX - Y", [&](const HeardSong &s) { n++, assert(s.at == 77 && s.song == "X - Y" && s.station.empty()); });
    assert(n == 1);
    assert(csv_cell("=1+\"a\"") == "\"'=1+\"\"a\"\"\"");
}

static void test_lyrics()
{
    using namespace lyrics;
    using namespace lyrics::detail;
    Text t;
    assert(parse_lrc("[ar:Someone]\n[00:05.50] First\r\n[00:10.00][00:20.00]Again\n[00:15]\n[01:02.345]<01:02.50>By <01:03.00>word\nno stamp", t));
    assert(t.synced && t.count() == 5);
    assert(t.lines[0].ms == 5500 && t.line(0) == std::string("First"));
    assert(t.lines[2].ms == 15000 && !*t.line(2) && t.line(3) == std::string("Again") && t.lines[3].ms == 20000);
    assert(t.lines[4].ms == 62345 && t.line(4) == std::string("By word"));
    assert(line_at(t, -100) == -1 && line_at(t, 5499) == -1 && line_at(t, 5500) == 0 && line_at(t, 99999) == 4);
    Text ru, en;
    assert(parse_lrc("[00:00.00]\xD0\xB4\xD0\xB0\n[01:00.00]x", ru) && parse_lrc("[00:00.00]da\n[01:00.00]x", en));
    assert(line_progress(ru, 0, 900) == line_progress(en, 0, 900));  // as long to sing, twice the bytes
    assert(line_progress(t, 0, 5500) == 0 && line_progress(t, 0, 9900) == 1 && line_progress(t, 0, 7000) > 0.3f);
    assert(!parse_lrc("just words", t) && !parse_lrc("", t));
    assert(parse_plain("One\n\nTwo\n\n", t) && t.count() == 3 && !t.synced);

    assert(plain_name("One (Remastered 2011) [Live]") == "One");
    assert(plain_name("One - Radio Edit") == "One" && plain_name("Shakira Feat. Someone") == "Shakira");
    assert(plain_name("(Untitled)") == "(Untitled)");
    using Song = std::pair<std::string, std::string>;
    for (const char *n : {"03 - A B - Song", "03. A B - Song", "01 A B - Song", "12_A B - Song", "A B - Song"}) assert(file_song(n) == Song("A B", "Song"));
    assert(file_song("50 Cent - Song") == Song("50 Cent", "Song") && file_song("311 - Amber") == Song("311", "Amber"));
    assert(file_song("03 Song").first.empty() && file_song("").second.empty());
    assert(get_url("A&B", "C D", 0).ends_with("/get?artist_name=A%26B&track_name=C%20D"));

    const char *list = R"([{"artistName":"Stranger","syncedLyrics":"[00:01.00]no","duration":100},
        {"artistName":"The Band","plainLyrics":"plain","duration":100},
        {"artistName":"The Band","syncedLyrics":"[00:01.00]far","duration":160},
        {"artistName":"The Band","syncedLyrics":"[00:01.00]near","plainLyrics":"x","duration":102}])";
    assert(parse_lrclib(list, "BAND", 100, t) && t.line(0) == std::string("near"));
    assert(parse_lrclib(list, "Band feat. Guest", 0, t) && t.line(0) == std::string("far"));
    assert(!parse_lrclib(list, "Nobody", 0, t) && !parse_lrclib("", "x", 0, t) && !parse_lrclib(nullptr, "x", 0, t));
    const char *versions = R"([{"artistName":"The Band","syncedLyrics":"[00:01.00]live","duration":376},
        {"artistName":"The Band","syncedLyrics":"[00:01.00]usual","duration":262},{"artistName":"The Band","syncedLyrics":"[00:01.00]too","duration":261}])";
    assert(parse_lrclib(versions, "The Band", 0, t) && t.line(0) == std::string("usual"));
    assert(triton_mount("http://29318.live.streamtheworld.com/977_80_SC") == "977_80" && triton_mount("http://x.com/977_80_SC").empty());
    assert(triton_mount("https://playerservices.streamtheworld.com/api/livestream-redirect/ABC_FMAAC.aac?a=/b") == "ABC_FMAAC");
    const char *cues = R"(<l><nowplaying-info><property name="cue_time_duration"><![CDATA[1000]]></property><property name="cue_time_start"><![CDATA[5]]></property><property name="cue_title"><![CDATA[Next]]></property></nowplaying-info>
        <nowplaying-info><property name="cue_time_duration"><![CDATA[260571]]></property><property name="cue_time_start"><![CDATA[1797930401710]]></property><property name="cue_title"><![CDATA[Jessie's Girl]]></property></nowplaying-info></l>)";
    int64_t began = 0;
    uint32_t length = 0;
    assert(parse_triton(cues, "Jessie's Girl (Remastered)", began, length) && began == 1797930401710 && length == 260);
    assert(!parse_triton(cues, "Other", began, length) && !parse_triton("", "Next", began, length));
    assert(parse_lrclib(R"({"artistName":"The Band","plainLyrics":"a\nb","syncedLyrics":null})", "The Band", 0, t) && !t.synced && t.count() == 2);
}

int main()
{
    test_song_log();
    test_lyrics();
    test_music();
    test_playlists();
    test_json();
    test_m3u();
    test_cover();
    test_rss();
    test_search();
    puts("media_logic: OK");
}
