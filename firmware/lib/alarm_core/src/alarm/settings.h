#pragma once

// Настройки прибора и список контактов. Хранятся в энергонезависимой памяти.

#include <cstdint>
#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

enum class ActivityMode : uint8_t {
    Button = 0,  // только кнопка «Я в порядке»
    Pir = 1,     // только датчик движения
    Both = 2,    // оба источника
};

struct Contact {
    std::string phone;  // E.164
    std::string name;   // может быть пустым
    bool admin = false;
};

struct Settings {
    static constexpr int kMinTimeoutHours = 1;
    static constexpr int kMaxTimeoutHours = 7 * 24;
    static constexpr int kMinGraceMinutes = 1;
    static constexpr int kMaxGraceMinutes = 120;
    static constexpr int kMinHeartbeatDays = 1;
    static constexpr int kMaxHeartbeatDays = 30;
    static constexpr size_t kMaxContacts = 5;
    static constexpr size_t kMaxNameChars = 20;

    int timeoutHours = 24;
    int graceMinutes = 15;
    ActivityMode mode = ActivityMode::Button;
    bool callOnAlert = false;
    bool alertSound = false;
    int heartbeatDays = 7;  // 0 — heartbeat выключен
    std::string deviceName = "Тревожная кнопка";
    std::vector<Contact> contacts;

    Millis timeoutMs() const { return timeoutHours * kHour; }
    Millis graceMs() const { return graceMinutes * kMinute; }

    int adminCount() const;
    bool configured() const { return adminCount() > 0; }

    // Индекс контакта, с которым совпадает номер отправителя, или -1.
    int findContact(const std::string& sender) const;

    // Как называть контакт в сообщениях: имя, а если его нет — номер.
    std::string displayName(int index) const;

    // Все значения в допустимых диапазонах.
    bool valid() const;
};

constexpr uint8_t kSettingsVersion = 1;
constexpr const char* kSettingsKey = "cfg";

std::vector<uint8_t> serializeSettings(const Settings& s);

// false — данные битые, другой версии схемы или вне диапазонов; out не меняется.
bool deserializeSettings(const std::vector<uint8_t>& data, Settings& out);

// При отсутствии или порче данных возвращает значения по умолчанию
// (без контактов, то есть прибор «не настроен»).
Settings loadSettings(Storage& storage);
bool saveSettings(Storage& storage, const Settings& s);

}  // namespace alarmcore
