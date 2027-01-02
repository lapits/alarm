#pragma once

// Persistent state includes the countdown, pause, active alert and heartbeat.
// Store UTC wall times because the monotonic clock starts at zero after a restart.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "alarm/ports.h"
#include "alarm/types.h"

namespace alarmcore {

// The virtual bench uses the PC clock only to account for downtime.
struct TimerCheckpoint {
    Millis elapsed = 0;
    std::optional<Millis> inactive;
    std::optional<Millis> pauseLeft;
    std::optional<Millis> preAlertElapsed;
    std::optional<Millis> hostUtcMs;
    bool accelerated = false;
};

struct PersistedState {
    std::optional<int64_t> referenceUtc;  // start of the inactivity countdown
    std::optional<int64_t> activityUtc;   // last confirmed activity
    std::optional<int64_t> pauseEndUtc;   // pause end, if paused

    bool alertActive = false;
    AlertType alertType = AlertType::Inactivity;
    bool alertAcked = false;
    uint16_t alertRound = 0;
    std::string alertAckedBy;

    std::optional<int64_t> lastHeartbeatDay;  // local day of the last heartbeat
    std::optional<TimerCheckpoint> timer;
};

constexpr uint8_t kStateVersion = 2;
constexpr const char* kStateKey = "state";

std::vector<uint8_t> serializeState(const PersistedState& s);
bool deserializeState(const std::vector<uint8_t>& data, PersistedState& out);

PersistedState loadState(Storage& storage);
bool saveState(Storage& storage, const PersistedState& s);

}  // namespace alarmcore
