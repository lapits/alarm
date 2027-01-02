#pragma once

// Call contacts in order until someone answers the alert.
// The call is only a prompt. Hang up as soon as the contact answers.

#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

class CallSequencer {
public:
    static constexpr Millis kRingTimeout = 30 * kSecond;
    // After dialing, allow time for the modem status to change before treating idle as a hang-up.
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
