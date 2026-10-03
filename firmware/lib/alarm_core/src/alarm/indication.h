#pragma once

// Выбор шаблонов светодиода и зуммера по состоянию прибора.

#include "alarm/ports.h"
#include "alarm/types.h"

namespace alarmcore {

// Приоритет: тревога > предтревога > не настроен > нет сети > низкий заряд > норма.
inline LedPattern ledFor(DeviceState state, bool network, bool lowBattery) {
    switch (state) {
        case DeviceState::AlertInactivity:
        case DeviceState::AlertSos:
            return LedPattern::AlertActive;
        case DeviceState::PreAlert:
            return LedPattern::PreAlert;
        case DeviceState::Unconfigured:
            return LedPattern::Unconfigured;
        case DeviceState::Monitoring:
        case DeviceState::Paused:
            break;
    }
    if (!network) return LedPattern::NoNetwork;
    if (lowBattery) return LedPattern::LowBattery;
    return LedPattern::Normal;
}

// Звук: прерывистый в предтревоге; после рассылки — только если включён и тревогу ещё не подтвердили.
inline BuzzerPattern buzzerFor(DeviceState state, bool alertAcked, bool alertSound) {
    switch (state) {
        case DeviceState::PreAlert:
            return BuzzerPattern::PreAlert;
        case DeviceState::AlertInactivity:
        case DeviceState::AlertSos:
            return alertSound && !alertAcked ? BuzzerPattern::AlertReminder : BuzzerPattern::Off;
        case DeviceState::Unconfigured:
        case DeviceState::Monitoring:
        case DeviceState::Paused:
            break;
    }
    return BuzzerPattern::Off;
}

}  // namespace alarmcore
