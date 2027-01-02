#pragma once

// Priority queue for outgoing SMS with retries.

#include <cstdint>
#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

enum class MsgKind : uint8_t {
    AlertRound,  // alert broadcast
    AlertClear,  // all clear
    AlertAck,    // acknowledgment and notifications to other contacts
    Reply,       // command reply
    Test,        // test message
    Service,     // startup, power and heartbeat
};

class Outbox {
public:
    static constexpr size_t kCapacity = 24;
    static constexpr int kMaxRetries = 3;  // up to 3 retries after the first failure
    static constexpr Millis kRetryInterval = kMinute;

    void push(const std::string& to, const std::string& text, MsgKind kind);

    // Remove unsent messages of this kind, such as an obsolete alert round.
    void drop(MsgKind kind);
    bool hasPending(MsgKind kind) const;
    size_t size() const { return items_.size(); }

    // Send a message from tick() when service is available and the message is due.
    void process(Millis now, SmsGateway& gateway);

private:
    struct Item {
        std::string to;
        std::string text;
        MsgKind kind;
        int priority;
        int failures = 0;
        Millis notBefore = 0;
        uint32_t seq = 0;
    };

    static int priorityOf(MsgKind kind);

    std::vector<Item> items_;
    uint32_t nextSeq_ = 0;
};

}  // namespace alarmcore
