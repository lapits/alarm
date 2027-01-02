#pragma once

// Inactivity timer, reminder period and pause.
// Report events to Device, which decides whether to send an alert.

#include "alarm/ports.h"

namespace alarmcore {

enum class MonitorPhase {
    Monitoring,  // waiting for activity while the timeout counts down
    PreAlert,    // timeout reached, audible reminder during the grace period
    TimedOut,    // grace period expired, alert active, awaiting activity
    Paused,      // monitoring paused
};

enum class MonitorEvent {
    None,
    PreAlertStarted,
    PreAlertCancelled,
    InactivityTimeout,
    PauseEnded,
};

class ActivityMonitor {
public:
    void setLimits(Millis threshold, Millis grace) {
        threshold_ = threshold;
        grace_ = grace;
    }

    // Start monitoring at now with the full timeout.
    void start(Millis now) {
        phase_ = MonitorPhase::Monitoring;
        reference_ = now;
    }

    // Record confirmed activity. Ignore it during a pause.
    MonitorEvent activity(Millis now) {
        switch (phase_) {
            case MonitorPhase::Paused:
                return MonitorEvent::None;
            case MonitorPhase::PreAlert:
                phase_ = MonitorPhase::Monitoring;
                reference_ = now;
                return MonitorEvent::PreAlertCancelled;
            case MonitorPhase::Monitoring:
            case MonitorPhase::TimedOut:
                phase_ = MonitorPhase::Monitoring;
                reference_ = now;
                return MonitorEvent::None;
        }
        return MonitorEvent::None;
    }

    MonitorEvent tick(Millis now) {
        switch (phase_) {
            case MonitorPhase::Monitoring:
                if (now - reference_ >= threshold_) {
                    phase_ = MonitorPhase::PreAlert;
                    preAlertStart_ = now;
                    return MonitorEvent::PreAlertStarted;
                }
                break;
            case MonitorPhase::PreAlert:
                if (now - preAlertStart_ >= grace_) {
                    phase_ = MonitorPhase::TimedOut;
                    return MonitorEvent::InactivityTimeout;
                }
                break;
            case MonitorPhase::Paused:
                if (now >= pauseEnd_) {
                    phase_ = MonitorPhase::Monitoring;
                    reference_ = now;
                    return MonitorEvent::PauseEnded;
                }
                break;
            case MonitorPhase::TimedOut:
                break;
        }
        return MonitorEvent::None;
    }

    void pause(Millis now, Millis duration) {
        phase_ = MonitorPhase::Paused;
        pauseEnd_ = now + duration;
    }

    // End a pause and restart the full timeout. Return false if monitoring was not paused.
    bool resume(Millis now) {
        if (phase_ != MonitorPhase::Paused) return false;
        phase_ = MonitorPhase::Monitoring;
        reference_ = now;
        return true;
    }

    // Restore the countdown from an earlier point after a restart.
    void restoreReference(Millis at) {
        if (phase_ == MonitorPhase::Monitoring && at < reference_) reference_ = at;
    }

    // Restore an inactivity alert that was active at restart.
    void markTimedOut() { phase_ = MonitorPhase::TimedOut; }

    Millis preAlertStart() const { return preAlertStart_; }
    void restorePreAlert(Millis start) {
        phase_ = MonitorPhase::PreAlert;
        preAlertStart_ = start;
    }

    MonitorPhase phase() const { return phase_; }
    Millis reference() const { return reference_; }
    Millis pauseEnd() const { return pauseEnd_; }

    Millis untilPreAlert(Millis now) const {
        Millis left = threshold_ - (now - reference_);
        return left > 0 ? left : 0;
    }
    Millis untilAlarm(Millis now) const {
        const auto left = preAlertStart_ + grace_ - now;
        return phase_ == MonitorPhase::PreAlert && left > 0 ? left : 0;
    }

private:
    MonitorPhase phase_ = MonitorPhase::Monitoring;
    Millis threshold_ = 24 * kHour;
    Millis grace_ = 15 * kMinute;
    Millis reference_ = 0;
    Millis preAlertStart_ = 0;
    Millis pauseEnd_ = 0;
};

}  // namespace alarmcore
