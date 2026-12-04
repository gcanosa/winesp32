// Host check for the exchange-rate parsers (run by tools/host_tests.sh).
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "rates_logic.h"

using namespace rates::detail;

int main()
{
    double last, prev, sell;
    std::string date;
    assert(parse_series(R"({"amount":1.0,"base":"EUR","rates":{"2026-12-01":{"USD":1.0907},"2026-12-02":{"USD":1.0856},
        "2026-12-03":{"USD":1.0827}}})", "USD", last, prev));
    assert(last == 1.0827 && prev == 1.0856);
    assert(parse_series(R"({"rates":{"2026-12-03":{"USD":1.08}}})", "USD", last, prev) && last == 1.08 && prev == 0);
    assert(!parse_series(R"({"rates":{}})", "USD", last, prev) && !parse_series("oops", "USD", last, prev));

    assert(parse_quote(R"({"casa":"blue","compra":1645,"venta":1665,"fechaActualizacion":"2026-12-03T20:57:00.000Z"})", sell, date));
    assert(sell == 1665 && date == "2026-12-03");
    assert(parse_quote(R"({"casa":"oficial","compra":1595,"venta":1645,"fecha":"2026-11-28"})", sell, date) && date == "2026-11-28");
    assert(!parse_quote(R"({"error":"not found"})", sell, date));

    assert(shift_date("2026-12-01", -2, '/') == "2026/11/29");
    assert(shift_date("2026-03-01", -1) == "2026-02-28" && shift_date("2028-03-01", -1) == "2028-02-29");
    assert(shift_date("2027-01-01", -1) == "2026-12-31" && shift_date("2026-12-31", 1) == "2027-01-01");
    puts("rates_logic: OK");
}
