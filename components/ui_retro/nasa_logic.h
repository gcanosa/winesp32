#pragma once
// NASA screensaver: the Image of the Day feed and the shuffle order. No ESP-IDF headers: host-tested.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nasa {

struct Photo {
    std::string title, url;  // url: the full-size JPEG (resize with sized_url)
};

// Items with a JPEG enclosure, in feed order (newest first).
std::vector<Photo> parse_feed(std::string_view rss, size_t max_items, size_t max_title);
// The image server's resize-and-crop to exactly w x h (a few tens of KB instead of megabytes).
std::string sized_url(const std::string &url, int w, int h);
// Random order without repeats: an index whose photo isn't in `shown` (URL hashes, kept between screensaver runs),
// recorded there. Once all have been shown it starts over, never with the photo just shown. -1 if photos is empty.
int pick(const std::vector<Photo> &photos, std::vector<uint32_t> &shown, uint32_t random);

}  // namespace nasa
