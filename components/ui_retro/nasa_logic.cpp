#include "nasa_logic.h"

#include <algorithm>

#include "xml.h"

namespace nasa {
namespace {

uint32_t hash(std::string_view s)  // FNV-1a: 4 bytes per shown photo instead of its URL
{
    uint32_t h = 2166136261u;
    for (const char c : s) h = (h ^ uint8_t(c)) * 16777619u;
    return h;
}

}  // namespace

std::vector<Photo> parse_feed(std::string_view rss, size_t max_items, size_t max_title)
{
    std::vector<Photo> out;
    for (size_t at = xml::find_tag(rss, "item"); at != std::string_view::npos && out.size() < max_items;) {
        const size_t end = rss.find("</item>", at);
        const std::string_view item = rss.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
        const std::string url = xml::unescape(xml::tag_attr(item, "enclosure", "url"));
        if (url.starts_with("https://") && xml::tag_attr(item, "enclosure", "type") == "image/jpeg")
            out.push_back({xml::to_text(xml::tag_text(item, "title"), max_title), url});
        at = end == std::string_view::npos ? end : xml::find_tag(rss, "item", end);
    }
    return out;
}

std::string sized_url(const std::string &url, int w, int h)
{
    return url + (url.find('?') == std::string::npos ? "?" : "&") + "w=" + std::to_string(w) + "&h=" + std::to_string(h) + "&crop=1";
}

int pick(const std::vector<Photo> &photos, std::vector<uint32_t> &shown, uint32_t random)
{
    if (photos.empty()) return -1;
    std::vector<uint32_t> hashes;
    for (const Photo &p : photos) hashes.push_back(hash(p.url));
    // Forget photos the feed dropped, so the count below stays right.
    std::erase_if(shown, [&](uint32_t h) { return std::find(hashes.begin(), hashes.end(), h) == hashes.end(); });
    std::vector<int> left;
    for (int i = 0; i < int(photos.size()); i++)
        if (std::find(shown.begin(), shown.end(), hashes[i]) == shown.end()) left.push_back(i);
    if (left.empty()) {  // all shown: a new round, without the one on screen
        const uint32_t last = shown.empty() ? 0 : shown.back();
        shown.clear();
        for (int i = 0; i < int(photos.size()); i++)
            if (photos.size() == 1 || hashes[i] != last) left.push_back(i);
    }
    const int i = left[random % left.size()];
    shown.push_back(hashes[i]);
    return i;
}

}  // namespace nasa
