#pragma once

// Format times and durations for messages.

#include <cstdint>
#include <string>

#include "alarm/ports.h"

namespace alarmcore::fmt {

// Examples: 2 d 3 h, 5 h 12 min, 40 min, less than a minute.
std::string duration(Millis ms);

// Local date and time (DD.MM HH:MM).
std::string dateTime(int64_t utc, int tzMinutes);

// Local time (HH:MM).
std::string clock(int64_t utc, int tzMinutes);

// Local day number since 1970-01-01 and seconds since local midnight.
int64_t localDay(int64_t utc, int tzMinutes);
int64_t localSecondOfDay(int64_t utc, int tzMinutes);

}  // namespace alarmcore::fmt
