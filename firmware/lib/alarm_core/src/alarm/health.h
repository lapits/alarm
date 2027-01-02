#pragma once

// Power and battery monitoring and heartbeat scheduling.

#include <cstdint>
#include <optional>
#include <vector>

#include "alarm/format.h"
#include "alarm/ports.h"

namespace alarmcore {

class HealthMonitor {
public:
    static constexpr Millis kPowerLossDelay = 2 * kMinute;  // ignore brief dips
    static constexpr int kLowBattery = 20;
    static constexpr int kCriticalBattery = 5;
    static constexpr int64_t kHeartbeatSecondOfDay = 12 * 3600;  // 12:00 local time

    enum class Event { PowerLost, PowerRestored, BatteryLow, BatteryCritical };

    std::vector<Event> tickPower(Millis now, bool external, int battery) {
        std::vector<Event> events;
        if (external) {
            if (lossNotified_) events.push_back(Event::PowerRestored);
            lossSince_.reset();
            lossNotified_ = false;
            lowSent_ = false;
            criticalSent_ = false;
            return events;
        }
        if (!lossSince_) lossSince_ = now;
        if (!lossNotified_ && now - *lossSince_ >= kPowerLossDelay) {
            lossNotified_ = true;
            events.push_back(Event::PowerLost);
        }
        // Send battery warnings only after confirming loss of external power.
        if (lossNotified_ && battery >= 0) {
            if (battery <= kCriticalBattery && !criticalSent_) {
                criticalSent_ = true;
                lowSent_ = true;
                events.push_back(Event::BatteryCritical);
            } else if (battery <= kLowBattery && !lowSent_) {
                lowSent_ = true;
                events.push_back(Event::BatteryLow);
            }
        }
        return events;
    }

    static bool lowBattery(bool external, int battery) { return !external && battery >= 0 && battery <= kLowBattery; }

    // Check whether a heartbeat is due. The first call only records the current day.
    bool heartbeatDue(int64_t utc, int tz, int periodDays) {
        if (periodDays <= 0) return false;
        int64_t today = fmt::localDay(utc, tz);
        if (!lastHeartbeatDay_) {
            lastHeartbeatDay_ = today;
            changed_ = true;
            return false;
        }
        if (today - *lastHeartbeatDay_ >= periodDays && fmt::localSecondOfDay(utc, tz) >= kHeartbeatSecondOfDay) {
            lastHeartbeatDay_ = today;
            changed_ = true;
            return true;
        }
        return false;
    }

    std::optional<int64_t> lastHeartbeatDay() const { return lastHeartbeatDay_; }
    void setLastHeartbeatDay(std::optional<int64_t> day) { lastHeartbeatDay_ = day; }

    bool consumeChanged() {
        bool c = changed_;
        changed_ = false;
        return c;
    }

private:
    std::optional<Millis> lossSince_;
    bool lossNotified_ = false;
    bool lowSent_ = false;
    bool criticalSent_ = false;
    std::optional<int64_t> lastHeartbeatDay_;
    bool changed_ = false;
};

}  // namespace alarmcore
