#pragma once

// Наблюдение за активностью: таймер неактивности, предтревога, пауза.
// Тревогу сам не рассылает — сообщает о событиях, а решения принимает Device.

#include "alarm/ports.h"

namespace alarmcore {

enum class MonitorPhase {
    Monitoring,  // ждём активности, идёт отсчёт порога
    PreAlert,    // порог истёк, идёт льготный период со звуком
    TimedOut,    // льготный период истёк, тревога поднята, ждём активности
    Paused,      // пауза наблюдения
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

    // Начать наблюдение с полного порога от момента now.
    void start(Millis now) {
        phase_ = MonitorPhase::Monitoring;
        reference_ = now;
    }

    // Засчитанная активность. На паузе игнорируется.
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

    // Снять паузу: отсчёт полного порога заново. false — паузы не было.
    bool resume(Millis now) {
        if (phase_ != MonitorPhase::Paused) return false;
        phase_ = MonitorPhase::Monitoring;
        reference_ = now;
        return true;
    }

    // Восстановление после перезапуска: отсчёт от более раннего момента.
    void restoreReference(Millis at) {
        if (phase_ == MonitorPhase::Monitoring && at < reference_) reference_ = at;
    }

    // Восстановление после перезапуска посреди тревоги неактивности.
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
