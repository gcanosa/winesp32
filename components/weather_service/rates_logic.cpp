#include "rates_logic.h"

#include <cstdio>
#include <cstdlib>

#include "cJSON.h"

namespace rates::detail {

bool parse_series(const char *json, const char *symbol, double &last, double &prev)
{
    cJSON *root = cJSON_Parse(json);
    last = prev = 0;
    int days = 0;
    cJSON *day;
    cJSON_ArrayForEach(day, cJSON_GetObjectItemCaseSensitive(root, "rates"))  // dates in ascending order
        if (const cJSON *v = cJSON_GetObjectItemCaseSensitive(day, symbol); cJSON_IsNumber(v) && v->valuedouble > 0) {
            prev = last;
            last = v->valuedouble;
            days++;
        }
    cJSON_Delete(root);
    return days > 0;
}

bool parse_quote(const char *json, double &sell, std::string &date)
{
    cJSON *root = cJSON_Parse(json);
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, "venta");
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(root, "fechaActualizacion");
    if (!cJSON_IsString(d)) d = cJSON_GetObjectItemCaseSensitive(root, "fecha");
    const bool ok = cJSON_IsNumber(v) && v->valuedouble > 0 && cJSON_IsString(d) && std::string(d->valuestring).size() >= 10;
    if (ok) {
        sell = v->valuedouble;
        date.assign(d->valuestring, 10);
    }
    cJSON_Delete(root);
    return ok;
}

std::string shift_date(const std::string &ymd, int days, char sep)
{
    // Days from 1970-01-01 and back (Howard Hinnant's civil calendar algorithms).
    int y = atoi(ymd.c_str()), m = ymd.size() >= 7 ? atoi(ymd.c_str() + 5) : 1, d = ymd.size() >= 10 ? atoi(ymd.c_str() + 8) : 1;
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long z = long(era) * 146097 + doe - 719468 + days;
    z += 719468;
    const long era2 = (z >= 0 ? z : z - 146096) / 146097;
    const long doe2 = z - era2 * 146097, yoe2 = (doe2 - doe2 / 1460 + doe2 / 36524 - doe2 / 146096) / 365;
    const long doy2 = doe2 - (365 * yoe2 + yoe2 / 4 - yoe2 / 100), mp = (5 * doy2 + 2) / 153;
    const long dd = doy2 - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9, yy = yoe2 + era2 * 400 + (mm <= 2);
    char out[48];
    snprintf(out, sizeof out, "%04ld%c%02ld%c%02ld", yy, sep, mm, sep, dd);
    return out;
}

}  // namespace rates::detail
