#include "alarm/format.h"

#include <cstdio>

namespace alarmcore::fmt {

namespace {

int64_t floorDiv(int64_t a, int64_t b) {
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

// Calendar date from days since 1970-01-01 using Howard Hinnant's algorithm.
void civilFromDays(int64_t z, int& month, int& day) {
    z += 719468;
    const int64_t era = floorDiv(z, 146097);
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
}

std::string two(int v) {
    char buf[4];
    std::snprintf(buf, sizeof(buf), "%02d", v);
    return buf;
}

}  // namespace

std::string duration(Millis ms) {
    if (ms < kMinute) return "less than a minute";
    int64_t minutes = ms / kMinute;
    int64_t days = minutes / (24 * 60);
    int64_t hours = (minutes % (24 * 60)) / 60;
    int64_t mins = minutes % 60;
    std::string out;
    if (days > 0) {
        out = std::to_string(days) + " d";
        if (hours > 0) out += " " + std::to_string(hours) + " h";
    } else if (hours > 0) {
        out = std::to_string(hours) + " h";
        if (mins > 0) out += " " + std::to_string(mins) + " min";
    } else {
        out = std::to_string(mins) + " min";
    }
    return out;
}

int64_t localDay(int64_t utc, int tzMinutes) { return floorDiv(utc + tzMinutes * 60, 86400); }

int64_t localSecondOfDay(int64_t utc, int tzMinutes) {
    int64_t local = utc + tzMinutes * 60;
    return local - floorDiv(local, 86400) * 86400;
}

std::string dateTime(int64_t utc, int tzMinutes) {
    int month = 0;
    int day = 0;
    civilFromDays(localDay(utc, tzMinutes), month, day);
    int64_t sod = localSecondOfDay(utc, tzMinutes);
    return two(day) + "." + two(month) + " " + two(static_cast<int>(sod / 3600)) + ":" +
           two(static_cast<int>((sod % 3600) / 60));
}

std::string clock(int64_t utc, int tzMinutes) {
    int64_t sod = localSecondOfDay(utc, tzMinutes);
    return two(static_cast<int>(sod / 3600)) + ":" + two(static_cast<int>((sod % 3600) / 60));
}

}  // namespace alarmcore::fmt
