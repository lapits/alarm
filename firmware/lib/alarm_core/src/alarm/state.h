#pragma once

// Состояние прибора, которое переживает перезапуск: отсчёт, пауза, активная тревога, heartbeat.
// Моменты времени хранятся как настенное время UTC: монотонные часы после перезапуска начинаются с нуля.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "alarm/ports.h"
#include "alarm/types.h"

namespace alarmcore {

// Для стенда с виртуальным временем. UTC компьютера нужен только для учёта простоя.
struct TimerCheckpoint {
    Millis elapsed = 0;
    std::optional<Millis> inactive;
    std::optional<Millis> pauseLeft;
    std::optional<Millis> preAlertElapsed;
    std::optional<Millis> hostUtcMs;
    bool accelerated = false;
};

struct PersistedState {
    std::optional<int64_t> referenceUtc;  // от чего идёт отсчёт порога
    std::optional<int64_t> activityUtc;   // последняя засчитанная активность
    std::optional<int64_t> pauseEndUtc;   // конец паузы, если прибор на паузе

    bool alertActive = false;
    AlertType alertType = AlertType::Inactivity;
    bool alertAcked = false;
    uint16_t alertRound = 0;
    std::string alertAckedBy;

    std::optional<int64_t> lastHeartbeatDay;  // местные сутки последнего heartbeat
    std::optional<TimerCheckpoint> timer;
};

constexpr uint8_t kStateVersion = 2;
constexpr const char* kStateKey = "state";

std::vector<uint8_t> serializeState(const PersistedState& s);
bool deserializeState(const std::vector<uint8_t>& data, PersistedState& out);

PersistedState loadState(Storage& storage);
bool saveState(Storage& storage, const PersistedState& s);

}  // namespace alarmcore
