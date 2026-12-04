#pragma once
// Exchange rates for the Ticker clock face: EUR -> USD (Frankfurter, ECB reference rates) and USD -> ARS, the
// official and the "blue" dollar (dolarapi.com, previous day from argentinadatos.com). No keys. Fetched every
// app::RATES_REFRESH_MIN as a net job, and only while the Ticker skin is in use.

#include <cstdint>
#include <string>
#include <vector>

namespace rates {

struct Rate {
    const char *label;         // English UI key: "EUR/USD", "OFFICIAL", "BLUE"
    const char *from, *to;     // flag country codes: "EU", "US", "AR"
    int decimals;
    bool valid = false;
    double value = 0, prev = 0;  // prev: the previous business day's, 0 when unknown
};

void init();
uint32_t revision();      // bumps whenever rates() changes
std::vector<Rate> rates();

}  // namespace rates
