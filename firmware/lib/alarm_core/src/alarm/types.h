#pragma once

// Enums shared across modules.

#include <cstdint>

namespace alarmcore {

enum class AlertType : uint8_t {
    Inactivity = 0,  // extended inactivity
    Sos = 1,         // SOS button pressed
};

// Device state shown in STATUS and notifications.
enum class DeviceState : uint8_t {
    Unconfigured,     // no administrator
    Monitoring,       // monitoring
    PreAlert,         // reminder
    Paused,           // paused
    AlertInactivity,  // inactivity alert
    AlertSos,         // SOS alert
};

}  // namespace alarmcore
