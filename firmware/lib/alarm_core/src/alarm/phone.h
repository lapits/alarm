#pragma once

// Номера телефонов: приведение к международному формату и сопоставление отправителя.

#include <optional>
#include <string>

namespace alarmcore::phone {

// Приводит ввод к E.164: «+» и 8–15 цифр. Пробелы, дефисы и скобки игнорируются.
// Российский национальный формат 8XXXXXXXXXX превращается в +7XXXXXXXXXX.
// Пусто — номер не распознан.
std::optional<std::string> normalize(const std::string& input);

// Совпадает ли номер отправителя SMS с сохранённым номером контакта (E.164).
// Сравниваются последние 10 цифр (или все, если их меньше), поэтому узнаётся
// и национальный формат отправителя. Буквенные отправители не совпадают ни с кем.
bool senderMatches(const std::string& storedE164, const std::string& sender);

}  // namespace alarmcore::phone
