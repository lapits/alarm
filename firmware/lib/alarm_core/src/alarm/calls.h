#pragma once

// Дозвон при тревоге: по очереди звоним контактам, пока кто-нибудь не ответит.
// Звонок только привлекает внимание: после ответа сразу кладём трубку.

#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

class CallSequencer {
public:
    static constexpr Millis kRingTimeout = 30 * kSecond;
    // Модем может не сразу сменить состояние после набора — «нет звонка» в первые секунды не считаем концом.
    static constexpr Millis kIdleGrace = 2 * kSecond;

    void start(const std::vector<std::string>& phones) {
        phones_ = phones;
        idx_ = 0;
        calling_ = false;
        active_ = !phones_.empty();
    }

    void stop(SmsGateway& gw) {
        if (calling_) gw.hangup();
        calling_ = false;
        active_ = false;
    }

    bool active() const { return active_; }

    void tick(Millis now, SmsGateway& gw) {
        if (!active_) return;
        if (!calling_) {
            if (idx_ >= phones_.size()) {
                active_ = false;
                return;
            }
            if (!gw.networkRegistered()) return;
            if (gw.dial(phones_[idx_])) {
                calling_ = true;
                callStart_ = now;
            } else {
                ++idx_;
            }
            return;
        }
        CallStatus st = gw.callStatus();
        if (st == CallStatus::Answered) {
            gw.hangup();
            calling_ = false;
            active_ = false;
            return;
        }
        bool ended = st == CallStatus::Ended || (st == CallStatus::Idle && now - callStart_ >= kIdleGrace);
        if (ended || now - callStart_ >= kRingTimeout) {
            gw.hangup();
            calling_ = false;
            ++idx_;
        }
    }

private:
    std::vector<std::string> phones_;
    size_t idx_ = 0;
    bool calling_ = false;
    bool active_ = false;
    Millis callStart_ = 0;
};

}  // namespace alarmcore
