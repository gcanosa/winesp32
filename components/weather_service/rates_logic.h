#pragma once
// Pure parsing for rates.cpp (cJSON only), host-tested in test/rates_logic_test.cpp.

#include <string>

namespace rates::detail {

// Frankfurter time series {"rates": {"2026-12-02": {"USD": 1.0856}, "2026-12-03": {"USD": 1.0827}}}: the last two
// days' rates for `symbol` (prev = 0 if there is only one day).
bool parse_series(const char *json, const char *symbol, double &last, double &prev);
// dolarapi.com {"venta": 1665, "fechaActualizacion": "2026-12-03T20:57:00.000Z"} or argentinadatos.com
// {"venta": 1665, "fecha": "2026-12-03"}: the selling rate and its date as "YYYY-MM-DD".
bool parse_quote(const char *json, double &sell, std::string &date);
// "2026-12-01" shifted by `days`, written with `sep`: shift_date("2026-12-01", -2, '/') == "2026/11/29".
std::string shift_date(const std::string &ymd, int days, char sep = '-');

}  // namespace rates::detail
