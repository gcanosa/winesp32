#pragma once
// UI text in the user's language (settings.language). The English text is the key: tr("Open") gives the
// translation, or the text itself when there is none (English, or names and titles from the network). Leading and
// trailing spaces and LVGL symbols are kept around the translated middle, so tr(LV_SYMBOL_LEFT " Back") works.
// No LVGL here, so it is host-tested (test/i18n_test.cpp).

#include <string>
#include <string_view>

namespace ui {

void set_language(std::string_view code);  // one of app::LANGUAGES; anything else selects English
int language();                            // index into app::LANGUAGES
std::string tr(std::string_view text);
std::string trf(const char *format, ...);  // tr(format), then printf
const char *country_name(std::string_view code);  // in the current language; nullptr if unknown
std::string upper(std::string_view utf8);         // ASCII and Latin-1 letters: "Zürich" -> "ZÜRICH"

}  // namespace ui
