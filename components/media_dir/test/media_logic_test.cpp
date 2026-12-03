// Host check for media_dir's pure logic. Run from the repo root (after one `idf.py build` fetched cJSON):
//   cc -c managed_components/espressif__cjson/cJSON/cJSON.c -o /tmp/cJSON.o && \
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/media_dir -Icomponents/media_dir/include \
//       -Imanaged_components/espressif__cjson/cJSON components/media_dir/test/media_logic_test.cpp \
//       components/media_dir/media_logic.cpp /tmp/cJSON.o -o /tmp/media_logic_test && /tmp/media_logic_test
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "media_logic.h"

using namespace media;
using namespace media::detail;

void test_json()
{
    const std::vector<Station> st = {{"Groove \"Salad\"", "http://a/1", "Downtempo", "US", true}, {"B", "http://b", "", "", false}};
    assert(stations_from_json(stations_to_json(st).c_str()) == st);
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
    assert(xml_unescape(" <![CDATA[A & B]]> ") == "A & B" && xml_unescape("Rock &amp; Roll &#8211; &#x41;") == "Rock & Roll \xE2\x80\x93 A");
    assert(xml_unescape("AT&T") == "AT&T");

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
}

int main()
{
    test_json();
    test_m3u();
    test_rss();
    test_search();
    puts("media_logic: OK");
}
