#pragma once
// Small text helpers for feeds (podcast RSS, news RSS/Atom). Not a full XML parser: they find elements by name in
// the raw text, which is enough for feeds and tolerant of the broken ones. Pure C++, host-tested.

#include <string>
#include <string_view>

namespace xml {

std::string_view trim(std::string_view s);
bool iequals_prefix(std::string_view s, std::string_view prefix);
void append_utf8(std::string &out, unsigned long cp);
int month_number(std::string_view m);  // "Nov" / "november" -> 11, 0 if not a month

// Position of the next <tag ...> at or after `from` whose name is exactly `tag`, or npos.
size_t find_tag(std::string_view s, std::string_view tag, size_t from = 0);
// Text of the first <tag ...>...</tag> in s ("" if absent or self-closing). Raw: may hold CDATA and entities.
std::string_view tag_text(std::string_view s, std::string_view tag);
// Value of attribute `name` in the first <tag ...> element of s.
std::string_view tag_attr(std::string_view s, std::string_view tag, std::string_view name);
// Value of attribute `name` inside one element's text, e.g. attr("<link rel='alternate' href='x'/>", "href").
std::string_view attr(std::string_view element, std::string_view name);

// CDATA, the XML entities, numeric references and the common HTML named ones (&eacute; &rsquo; &hellip; ...).
// &nbsp; becomes a plain space; unknown entities are left as they are.
std::string unescape(std::string_view s);
// Display text from a feed field that may hold HTML: unescape, drop tags, unescape again (HTML inside escaped
// XML), collapse whitespace, then cut to max_bytes on a UTF-8 boundary with an ellipsis.
std::string to_text(std::string_view raw, size_t max_bytes);

}  // namespace xml
