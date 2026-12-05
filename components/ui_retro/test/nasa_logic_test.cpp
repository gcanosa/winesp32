#include <cassert>
#include <cstdio>
#include <set>

#include "nasa_logic.h"

int main()
{
    using namespace nasa;
    const char *rss = R"(<rss><channel><title>NASA Image of the Day</title>
<item><title>Artemis &amp; Crew</title><enclosure url="https://www.nasa.gov/a.jpg" length="1" type="image/jpeg" /></item>
<item><title><![CDATA[Video]]></title><enclosure url="https://www.nasa.gov/v.mp4" type="video/mp4" /></item>
<item><title>Plain http</title><enclosure url="http://www.nasa.gov/h.jpg" type="image/jpeg" /></item>
<item><title>Earth</title><enclosure url="https://www.nasa.gov/b.jpg?x=1&amp;y=2" type="image/jpeg" /></item>
<item><title>Third</title><enclosure url="https://www.nasa.gov/c.jpg" type="image/jpeg" /></item>
</channel></rss>)";
    const std::vector<Photo> p = parse_feed(rss, 10, 100);
    assert(p.size() == 3 && p[0].title == "Artemis & Crew" && p[1].url == "https://www.nasa.gov/b.jpg?x=1&y=2");
    assert(parse_feed(rss, 2, 100).size() == 2 && parse_feed("garbage", 10, 100).empty());
    assert(sized_url("https://n/a.jpg", 480, 320) == "https://n/a.jpg?w=480&h=320&crop=1");
    assert(sized_url(p[1].url, 4, 3) == "https://www.nasa.gov/b.jpg?x=1&y=2&w=4&h=3&crop=1");

    // Every photo once per round, whatever the random numbers; a new round never starts with the last one.
    std::vector<uint32_t> shown;
    uint32_t r = 7;
    int last = -1;
    for (int round = 0; round < 50; round++) {
        std::set<int> seen;
        for (int k = 0; k < 3; k++) {
            r = r * 1103515245u + 12345u;
            const int i = pick(p, shown, r >> 8);
            assert(i >= 0 && i < 3 && i != last && seen.insert(i).second);
            last = i;
        }
    }
    // The feed moves on: dropped photos are forgotten, new ones come before the ones already seen.
    std::vector<Photo> next = {p[2], {"New", "https://www.nasa.gov/d.jpg"}};
    shown.clear();
    pick(p, shown, 0), pick(p, shown, 0);  // two of the three seen
    assert(shown.size() == 2);
    std::set<int> got;
    for (int k = 0; k < 2; k++) got.insert(pick(next, shown, uint32_t(k)));
    assert(got.size() == 2);
    const std::vector<Photo> one = {p[0]};
    assert(pick(one, shown, 5) == 0 && pick(one, shown, 9) == 0 && pick({}, shown, 1) == -1);
    std::puts("nasa_logic: OK");
}
