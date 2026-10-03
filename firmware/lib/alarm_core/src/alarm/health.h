#pragma once

// Здоровье прибора: контроль питания и аккумулятора, расписание heartbeat.

#include <cstdint>
#include <optional>
#include <vector>

#include "alarm/format.h"
#include "alarm/ports.h"

namespace alarmcore {

class HealthMonitor {
public:
    static constexpr Millis kPowerLossDelay = 2 * kMinute;  // кратковременные провалы не считаем
    static constexpr int kLowBattery = 20;
    static constexpr int kCriticalBattery = 5;
    static constexpr int64_t kHeartbeatSecondOfDay = 12 * 3600;  // 12:00 по местному времени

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
        // О заряде предупреждаем, только когда пропадание питания подтверждено.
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

    // Пора ли отправить heartbeat. Первый раз — только запоминает текущие сутки.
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
