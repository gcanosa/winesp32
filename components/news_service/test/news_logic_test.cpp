// Host check for news_service's pure logic and the shared xml helpers. Run all host tests with tools/host_tests.sh.
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "news_logic.h"
#include "xml.h"

using namespace news;
using namespace news::detail;

namespace {

const char *RSS = R"(<?xml version="1.0"?>
<rss version="2.0" xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:atom="http://www.w3.org/2005/Atom">
<channel><title>Caf&#233; News</title><atom:link href="https://x.test/rss" rel="self"/>
<image><title>logo</title></image>
<item><title><![CDATA[Older: Spain&#8217;s caf&eacute;s]]></title><link>https://x.test/a?utm_source=rss&amp;id=1</link>
  <guid isPermaLink="false">a-1</guid><pubDate>Tue, 10 Nov 2026 08:00:00 +0100</pubDate>
  <description>&lt;p&gt;First &amp;amp; &lt;b&gt;bold&lt;/b&gt;&amp;nbsp;line&lt;/p&gt;</description></item>
<item><title>Newest</title><link>https://x.test/b</link><dc:date>2026-11-12T10:00:00Z</dc:date></item>
<items>not an item</items>
<item><title>Middle</title><guid>https://x.test/c</guid><pubDate>Wed, 11 Nov 2026 10:00 GMT</pubDate><description>Middle</description></item>
<item><title>Cut off by the download cap</title><link>https://x.test/d</link>)";

const char *ATOM = R"(<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom"><title type="text">Atom Blog</title><link href="https://blog.test/" rel="alternate"/>
<entry><title type="html">A &amp;lt;b&amp;gt;post&amp;lt;/b&amp;gt;</title><link rel="replies" href="https://blog.test/1#comments"/>
  <link href="https://blog.test/1"/><id>tag:blog.test,2026:1</id><updated>2026-11-12T09:30:00+02:00</updated>
  <summary type="html">&lt;div&gt;Hello   world&lt;/div&gt;</summary></entry>
<entry><title>No date</title><link rel="alternate" href="https://blog.test/2"/><id>tag:blog.test,2026:2</id></entry>
</feed>)";

const char *RDF = R"(<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#" xmlns="http://purl.org/rss/1.0/">
<channel rdf:about="https://r.test/"><title>RDF</title></channel>
<item rdf:about="https://r.test/x"><title>RDF item</title><dc:date>2026-11-01</dc:date></item></rdf:RDF>)";

Item item(const char *feed, const char *title, const char *link, int64_t time, const char *guid = "")
{
    return Item{title, link, "", guid, feed, feed, time, false};
}

}  // namespace

int main()
{
    // xml helpers
    assert(xml::unescape("caf&eacute; &ldquo;x&rdquo; &hellip; &euro;5 &unknown; a&nbsp;b") ==
           "caf\xC3\xA9 \xE2\x80\x9Cx\xE2\x80\x9D \xE2\x80\xA6 \xE2\x82\xAC" "5 &unknown; a b");
    assert(xml::to_text("&lt;p&gt;a &lt; b&lt;br/&gt;c&lt;/p&gt;", 100) == "a < b c");
    assert(xml::to_text("caf\xC3\xA9 caf\xC3\xA9", 7) == "caf\xE2\x80\xA6" && xml::to_text("caf\xC3\xA9 caf\xC3\xA9", 8) == "caf\xC3\xA9\xE2\x80\xA6");  // never splits the 2-byte e-acute
    assert(xml::find_tag("<items><item>", "item") == 7);
    assert(xml::to_text("x <b and more", 50) == "x <b and more");  // a lone < is text, not a tag eating the rest

    // dates
    assert(parse_date("Thu, 12 Nov 2026 10:00:00 GMT") == 1794477600);
    assert(parse_date("12 Nov 2026 11:00:00 +0100") == 1794477600 && parse_date("Thu, 12 Nov 2026 05:00:00 EST") == 1794477600);
    assert(parse_date("2026-11-12T10:00:00Z") == 1794477600 && parse_date("2026-11-12T12:00:00.5+02:00") == 1794477600);
    assert(parse_date("12 Nov 26 10:00 GMT") == 1794477600 && parse_date("2026-11-12") == 1794441600);
    assert(parse_date("") == 0 && parse_date("yesterday") == 0 && parse_date("2026-13-40") == 0);

    // links
    assert(normalize_link("HTTP://WWW.X.test:8080/a/?b=2&utm_medium=x&a=1&fbclid=z#top") == "https://www.x.test/a?a=1&b=2");
    assert(normalize_link("https://x.test") == "https://x.test/" && normalize_link("mailto:a@b") == "" && normalize_link("") == "");

    // RSS 2.0: titles and HTML summaries cleaned, newest first, cut-off item dropped, <items> ignored
    Parsed p;
    assert(parse_feed(RSS, p, 10) && p.title == "Caf\xC3\xA9 News" && p.items.size() == 3);
    assert(p.items[0].title == "Newest" && p.items[1].title == "Middle" && p.items[1].link == "https://x.test/c" && p.items[1].summary.empty());
    assert(p.items[2].title == "Older: Spain\xE2\x80\x99s caf\xC3\xA9s" && p.items[2].summary == "First & bold line");
    assert(p.items[2].time == parse_date("2026-11-10T07:00:00Z"));
    assert(parse_feed(RSS, p, 2) && p.items.size() == 2 && p.items[1].title == "Middle");

    // Atom: alternate link, html title, undated entry kept with time 0
    assert(parse_feed(ATOM, p, 10) && p.title == "Atom Blog" && p.items.size() == 2);
    assert(p.items[0].title == "A post" && p.items[0].link == "https://blog.test/1" && p.items[0].summary == "Hello world");
    assert(p.items[0].time == parse_date("2026-11-12T07:30:00Z") && p.items[1].time == 0 && p.items[1].link == "https://blog.test/2");

    assert(parse_feed(RDF, p, 10) && p.title == "RDF" && p.items.size() == 1 && p.items[0].link == "https://r.test/x");
    assert(!parse_feed("<!DOCTYPE html><html><body>Not found</body></html>", p, 10));

    // merge: dedupe across feeds by link and within a feed by guid/title, sort by date, NEW only for known feeds
    const int64_t now = 2000000000;
    std::vector<Item> prev = {item("A", "Old story", "https://a.test/1", now - 7200)};
    prev[0].fresh = true;
    std::vector<Item> fetched = {
        item("A", "Old story (updated title)", "https://a.test/1?utm_source=x", now - 7200),  // same link -> same story
        item("A", "Brand new", "https://a.test/2", now - 3600),
        item("B", "Same story, other feed", "https://A.test/2", now - 3500),  // same link as above -> dropped
        item("B", "Undated", "https://b.test/u", 0),
        item("B", "From the future", "https://b.test/f", now + 3600),
    };
    std::vector<Item> next = merge(prev, fetched, {"A"}, now, 10);
    assert(next.size() == 4);
    // both end up at `now` (first seen / capped); ties keep feed order. B is new: no NEW marks
    assert(next[0].title == "Undated" && next[0].time == now && !next[0].fresh);
    assert(next[1].title == "From the future" && next[1].time == now && !next[1].fresh);
    assert(next[2].title == "Brand new" && next[2].fresh);  // A was known: NEW
    assert(next[3].title == "Old story (updated title)" && next[3].fresh && next[3].time == now - 7200);
    // NEW lapses a day after publication, whether it was opened or not
    std::vector<Item> stale = {item("A", "Day old", "https://a.test/d", now - 90000)};
    stale[0].fresh = true;
    assert(!merge(stale, {item("A", "Another day old", "https://a.test/e", now - 86500)}, {"A"}, now, 10)[0].fresh);
    assert(!merge(stale, {}, {"A"}, now, 10)[0].fresh);

    // next cycle: undated item keeps its first-seen time, a failed feed's items stay, max_items cuts the oldest
    std::vector<Item> again = merge(next, {item("B", "Undated", "https://b.test/u", 0)}, {"A", "B"}, now + 600, 3);
    assert(again.size() == 3 && again[0].title == "Undated" && again[0].time == now && again[2].title == "Brand new");

    // guid and title keys are per feed: the same guid in another feed is another story
    assert(merge({}, {item("A", "x", "", 1, "g1"), item("B", "y", "", 2, "g1"), item("A", "X", "", 3)}, {}, now, 10).size() == 2);

    // cache round trip
    std::set<std::string> known = {"A", "B"}, k2;
    std::vector<Item> back;
    from_json(to_json(next, known).c_str(), back, k2);
    assert(back == next && k2 == known);
    from_json("not json", back, k2);
    assert(back.empty() && k2.empty());

    assert(age(now - 30, now) == "now" && age(now - 300, now) == "5m" && age(now - 7200, now) == "2h" && age(now - 3 * 86400, now) == "3d");
    assert(age(1794477600, 1794477600 + 30 * 86400) == "12 Nov");

    std::puts("news_logic: OK");
}
