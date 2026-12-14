#include "xml.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>

namespace xml {
namespace {

bool name_end(char c) { return c == '>' || c == '/' || std::isspace(uint8_t(c)); }

// HTML named entities -> code point. 0xA0..0xFF in order, then the punctuation feeds actually use.
constexpr const char *LATIN1[96] = {
    "nbsp",   "iexcl",  "cent",   "pound",  "curren", "yen",    "brvbar", "sect",   "uml",    "copy",   "ordf",   "laquo",
    "not",    "shy",    "reg",    "macr",   "deg",    "plusmn", "sup2",   "sup3",   "acute",  "micro",  "para",   "middot",
    "cedil",  "sup1",   "ordm",   "raquo",  "frac14", "frac12", "frac34", "iquest", "Agrave", "Aacute", "Acirc",  "Atilde",
    "Auml",   "Aring",  "AElig",  "Ccedil", "Egrave", "Eacute", "Ecirc",  "Euml",   "Igrave", "Iacute", "Icirc",  "Iuml",
    "ETH",    "Ntilde", "Ograve", "Oacute", "Ocirc",  "Otilde", "Ouml",   "times",  "Oslash", "Ugrave", "Uacute", "Ucirc",
    "Uuml",   "Yacute", "THORN",  "szlig",  "agrave", "aacute", "acirc",  "atilde", "auml",   "aring",  "aelig",  "ccedil",
    "egrave", "eacute", "ecirc",  "euml",   "igrave", "iacute", "icirc",  "iuml",   "eth",    "ntilde", "ograve", "oacute",
    "ocirc",  "otilde", "ouml",   "divide", "oslash", "ugrave", "uacute", "ucirc",  "uuml",   "yacute", "thorn",  "yuml"};
struct Named {
    const char *name;
    unsigned long cp;
};
constexpr Named OTHER[] = {{"amp", '&'},       {"lt", '<'},         {"gt", '>'},         {"quot", '"'},       {"apos", '\''},
                           {"OElig", 0x152},   {"oelig", 0x153},    {"Scaron", 0x160},   {"scaron", 0x161},   {"Yuml", 0x178},
                           {"ndash", 0x2013},  {"mdash", 0x2014},   {"lsquo", 0x2018},   {"rsquo", 0x2019},   {"sbquo", 0x201A},
                           {"ldquo", 0x201C},  {"rdquo", 0x201D},   {"bdquo", 0x201E},   {"dagger", 0x2020},  {"Dagger", 0x2021},
                           {"bull", 0x2022},   {"hellip", 0x2026},  {"permil", 0x2030},  {"lsaquo", 0x2039},  {"rsaquo", 0x203A},
                           {"euro", 0x20AC},   {"trade", 0x2122}};

unsigned long entity(std::string_view name)
{
    if (name.size() > 1 && name[0] == '#') {
        const bool hex = name[1] == 'x' || name[1] == 'X';
        return strtoul(std::string(name.substr(hex ? 2 : 1)).c_str(), nullptr, hex ? 16 : 10);
    }
    for (const Named &n : OTHER)
        if (name == n.name) return n.cp;
    for (int i = 0; i < 96; i++)
        if (name == LATIN1[i]) return 0xA0 + unsigned(i);
    return 0;
}

// Tags become spaces (<br>, </p> keep words apart). A '<' not followed by a tag name ("a < b") is text.
std::string strip_tags(std::string_view html)
{
    std::string out;
    out.reserve(html.size());
    for (size_t i = 0; i < html.size(); i++) {
        const char next = i + 1 < html.size() ? html[i + 1] : 0;
        const size_t end = html[i] == '<' && (std::isalpha(uint8_t(next)) || next == '/' || next == '!' || next == '?') ? html.find('>', i)
                                                                                                                       : std::string_view::npos;
        if (end == std::string_view::npos) {
            out += html[i];
        } else {
            out += ' ';
            i = end;
        }
    }
    return out;
}

}  // namespace

std::string_view trim(std::string_view s)
{
    while (!s.empty() && std::isspace(uint8_t(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(uint8_t(s.back()))) s.remove_suffix(1);
    return s;
}

bool iequals_prefix(std::string_view s, std::string_view prefix)
{
    if (s.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); i++)
        if (std::tolower(uint8_t(s[i])) != std::tolower(uint8_t(prefix[i]))) return false;
    return true;
}

void append_utf8(std::string &out, unsigned long cp)
{
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) cp = '?';  // not a character: would come out as broken UTF-8
    if (cp < 0x80) out += char(cp);
    else if (cp < 0x800) out += char(0xC0 | cp >> 6), out += char(0x80 | (cp & 0x3F));
    else if (cp < 0x10000) out += char(0xE0 | cp >> 12), out += char(0x80 | (cp >> 6 & 0x3F)), out += char(0x80 | (cp & 0x3F));
    else out += char(0xF0 | cp >> 18), out += char(0x80 | (cp >> 12 & 0x3F)), out += char(0x80 | (cp >> 6 & 0x3F)), out += char(0x80 | (cp & 0x3F));
}

int month_number(std::string_view m)
{
    static const char *const names[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    for (int i = 0; i < 12; i++)
        if (iequals_prefix(m, names[i])) return i + 1;
    return 0;
}

size_t find_tag(std::string_view s, std::string_view tag, size_t from)
{
    for (size_t at = from; (at = s.find('<', at)) != std::string_view::npos; at++) {
        if (s.substr(at + 1, tag.size()) != tag) continue;
        if (at + 1 + tag.size() < s.size() && name_end(s[at + 1 + tag.size()])) return at;
    }
    return std::string_view::npos;
}

std::string_view tag_text(std::string_view s, std::string_view tag)
{
    const size_t at = find_tag(s, tag);
    if (at == std::string_view::npos) return {};
    const size_t open_end = s.find('>', at);
    if (open_end == std::string_view::npos || s[open_end - 1] == '/') return {};  // <tag/>
    const std::string close = "</" + std::string(tag) + ">";
    const size_t end = s.find(close, open_end);
    if (end == std::string_view::npos) return {};
    return s.substr(open_end + 1, end - open_end - 1);
}

std::string_view attr(std::string_view el, std::string_view name)
{
    el = el.substr(0, el.find('>'));
    for (size_t p = 0; (p = el.find(name, p)) != std::string_view::npos; p += name.size()) {
        if (p == 0 || !std::isspace(uint8_t(el[p - 1]))) continue;
        size_t q = p + name.size();
        while (q < el.size() && std::isspace(uint8_t(el[q]))) q++;
        if (q >= el.size() || el[q] != '=') continue;
        q++;
        while (q < el.size() && std::isspace(uint8_t(el[q]))) q++;
        if (q >= el.size() || (el[q] != '"' && el[q] != '\'')) continue;
        const size_t end = el.find(el[q], q + 1);
        if (end == std::string_view::npos) return {};
        return el.substr(q + 1, end - q - 1);
    }
    return {};
}

std::string_view tag_attr(std::string_view s, std::string_view tag, std::string_view name)
{
    const size_t at = s.find("<" + std::string(tag));
    return at == std::string_view::npos ? std::string_view{} : attr(s.substr(at), name);
}

std::string unescape(std::string_view s)
{
    s = trim(s);
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 9, "<![CDATA[") == 0) {
            const size_t end = s.find("]]>", i + 9);
            const size_t stop = end == std::string_view::npos ? s.size() : end;
            out.append(s.substr(i + 9, stop - i - 9));
            i = end == std::string_view::npos ? s.size() : end + 3;
        } else if (s[i] == '&') {
            const size_t semi = s.find(';', i);
            const unsigned long cp = semi == std::string_view::npos || semi - i > 10 ? 0 : entity(s.substr(i + 1, semi - i - 1));
            if (!cp) {
                out += s[i++];
                continue;
            }
            if (cp == 0xA0) out += ' ';
            else if (cp != 0xAD) append_utf8(out, cp);  // soft hyphen: drop
            i = semi + 1;
        } else {
            out += s[i++];
        }
    }
    return out;
}

std::string to_text(std::string_view raw, size_t max_bytes)
{
    // Twice: feeds escape their HTML once or twice (&lt;p&gt; or &amp;lt;p&amp;gt;).
    const std::string text = strip_tags(unescape(strip_tags(unescape(raw))));
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (std::isspace(uint8_t(c))) {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else {
            out += c;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > max_bytes) {
        size_t cut = max_bytes > 3 ? max_bytes - 3 : 0;
        while (cut > 0 && (uint8_t(out[cut]) & 0xC0) == 0x80) cut--;  // not inside a UTF-8 sequence
        out.resize(cut);
        while (!out.empty() && out.back() == ' ') out.pop_back();
        out += "\xE2\x80\xA6";
    }
    return out;
}

}  // namespace xml
