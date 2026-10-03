#pragma once

// Форматирование времени и длительностей для текстов сообщений.

#include <cstdint>
#include <string>

#include "alarm/ports.h"

namespace alarmcore::fmt {

// «2 сут 3 ч», «5 ч 12 мин», «40 мин», «меньше минуты».
std::string duration(Millis ms);

// Местное время «ДД.ММ ЧЧ:ММ».
std::string dateTime(int64_t utc, int tzMinutes);

// Местное время «ЧЧ:ММ».
std::string clock(int64_t utc, int tzMinutes);

// Номер местных суток (дни от 1970-01-01) и секунды от местной полуночи.
int64_t localDay(int64_t utc, int tzMinutes);
int64_t localSecondOfDay(int64_t utc, int tzMinutes);

}  // namespace alarmcore::fmt
