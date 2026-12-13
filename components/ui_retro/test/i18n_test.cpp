// Host check for the translations and the country table (run by tools/host_tests.sh).
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

#include "countries.h"
#include "i18n.h"

// The printf conversions of a format, in order ("%.1f %c" -> "fc"), to check a translation takes the same arguments.
static std::string specs(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '%') continue;
        i++;
        while (i < s.size() && strchr("0123456789.+- #l", s[i])) i++;
        if (i < s.size()) out += s[i];
    }
    return out;
}

int main()
{
    using namespace ui;
    assert(tr("Open") == "Open" && language() == 0);
    set_language("es");
    assert(language() == 1);
    assert(tr("Open") == "Abrir");
    assert(tr("\xEF\x80\x8D" " Back") == "\xEF\x80\x8D" " Volver");          // leading LVGL symbol kept
    assert(tr("  GENRES") == "  G\xC3\x89NEROS");                              // leading spaces kept
    assert(tr("Refresh \xEF\x80\xA1") == "Actualizar \xEF\x80\xA1");           // trailing symbol kept
    assert(tr("Station from the internet") == "Station from the internet");   // no entry: unchanged
    assert(tr("") == "" && tr("   ") == "   ");
    for (const char *nav : {"PL", "EQ", "POD", "WTH", "NEWS", "CFG", "PLAYER"}) assert(tr(nav) == nav);  // fixed widths
    assert(trf("%d results", 12) == "12 resultados");
    assert(trf("Connected to %s, IP %s", "home", "10.0.0.2") == "Conectado a home, IP 10.0.0.2");

    // Every format translation takes the same arguments as its key.
    for (int lang = 0; lang < int(std::size(app::LANGUAGES)); lang++) {
        set_language(app::LANGUAGES[lang].code);
        for (const char *f : {"FEELS LIKE %.1f %c", "Loading %s...", "Searching \"%s\"...", "CITY %d", "%s TESTING", "%s VALID",
                              "Not added: %s", "Could not load feed: %s", "%d results", "%d episodes", "NEWS // %s",
                              "%d dBm  secured", "%d dBm  open", "Password for %s", "Password for %s (empty if open)",
                              "Connected to %s, IP %s", "Could not connect to %s: %s", "Connecting to %s...", "Goes back by itself in %d s"})
            assert(specs(tr(f)) == specs(f));
    }
    set_language("xx");
    assert(language() == 0 && tr("Open") == "Open");

    assert(upper("Z\xC3\xBCrich caf\xC3\xA9 \xC3\xB7") == "Z\xC3\x9CRICH CAF\xC3\x89 \xC3\xB7");

    // Countries: sorted, unique, every flag decodes to whole rows.
    for (size_t i = 1; i < COUNTRY_COUNT; i++) assert(strcmp(COUNTRIES[i - 1].code, COUNTRIES[i].code) < 0);
    assert(country("jp") && !strcmp(country("JP")->names[0], "Japan") && !country("XX") && !country("JPN"));
    set_language("es");
    assert(!strcmp(country_name("es"), "Espa\xC3\xB1" "a"));
    for (size_t i = 0; i < COUNTRY_COUNT; i++) {
        int cells = 0;
        flag_runs(COUNTRIES[i], [&](int x, int y, int len, uint32_t) {
            assert(x >= 0 && x + len <= COUNTRIES[i].flag_w && y < FLAG_H);
            cells += len;
        });
        assert(cells > 0);
    }
    puts("i18n ok");
}
