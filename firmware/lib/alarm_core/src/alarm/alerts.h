#pragma once

// Alert delivery, retry backoff, acknowledgment, all-clear messages and calls.

#include <string>

#include "alarm/calls.h"
#include "alarm/commands.h"
#include "alarm/messages.h"
#include "alarm/outbox.h"
#include "alarm/ports.h"
#include "alarm/settings.h"
#include "alarm/state.h"
#include "alarm/types.h"

namespace alarmcore {

// Device information needed when sending an alert.
class AlertContext {
public:
    virtual ~AlertContext() = default;
    virtual msg::AlertInfo alertInfo(AlertType type) const = 0;
};

class Alerts {
public:
    Alerts(const Settings& settings, Outbox& outbox, SmsGateway& gateway, const AlertContext& ctx);

    // Delay before another round after the given number of rounds has been sent.
    // 1 min, 10 min, 1 h, 3 h, 6 h, then every 12 h.
    static Millis intervalAfter(int rounds);

    // Raise an alert. SOS overrides inactivity. Repeating the same alert has no effect.
    void raise(AlertType type, Millis now);

    // Activity clears the inactivity alert and sends an all-clear message.
    void onActivity(const std::string& clearText);

    // Handle OK from a contact or the console. Return the reply to the sender.
    std::string acknowledge(const CommandSource& src);

    void tick(Millis now);

    // Restore after a restart and resend any unacknowledged alert.
    void restore(const PersistedState& s, Millis now);
    void fillState(PersistedState& s) const;

    // State changed since the previous call and needs saving.
    bool consumeChanged() {
        bool c = changed_;
        changed_ = false;
        return c;
    }

    bool active() const { return active_; }
    AlertType type() const { return type_; }
    bool acked() const { return acked_; }
    int rounds() const { return rounds_; }
    bool calling() const { return calls_.active(); }

private:
    void sendRound(Millis now);

    const Settings& settings_;
    Outbox& outbox_;
    SmsGateway& gateway_;
    const AlertContext& ctx_;
    CallSequencer calls_;

    bool active_ = false;
    AlertType type_ = AlertType::Inactivity;
    bool acked_ = false;
    std::string ackedBy_;
    int rounds_ = 0;
    Millis nextRound_ = 0;
    bool callPending_ = false;
    bool changed_ = false;
};

}  // namespace alarmcore
