#pragma once

// Select LED and buzzer patterns for the current state.

#include "alarm/ports.h"
#include "alarm/types.h"

namespace alarmcore {

// Priority: alert > reminder > unconfigured > no network > low battery > normal.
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

// Pulse during reminders. After sending an alert, sound only if enabled and unacknowledged.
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
