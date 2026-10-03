#pragma once

// Общие перечисления, которые нужны сразу нескольким модулям.

#include <cstdint>

namespace alarmcore {

enum class AlertType : uint8_t {
    Inactivity = 0,  // долго нет активности
    Sos = 1,         // нажата кнопка SOS
};

// Что показывать в STATUS и уведомлениях как «состояние прибора».
enum class DeviceState : uint8_t {
    Unconfigured,     // нет администратора
    Monitoring,       // наблюдение
    PreAlert,         // предтревога
    Paused,           // пауза
    AlertInactivity,  // тревога неактивности
    AlertSos,         // тревога SOS
};

}  // namespace alarmcore
