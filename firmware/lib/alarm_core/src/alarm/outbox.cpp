#include "alarm/outbox.h"

#include <algorithm>

namespace alarmcore {

int Outbox::priorityOf(MsgKind kind) {
    switch (kind) {
        case MsgKind::AlertRound:
        case MsgKind::AlertClear:
        case MsgKind::AlertAck:
            return 2;
        case MsgKind::Reply:
        case MsgKind::Test:
            return 1;
        case MsgKind::Service:
            return 0;
    }
    return 0;
}

void Outbox::push(const std::string& to, const std::string& text, MsgKind kind) {
    Item item;
    item.to = to;
    item.text = text;
    item.kind = kind;
    item.priority = priorityOf(kind);
    item.seq = nextSeq_++;

    if (items_.size() >= kCapacity) {
        // Evict the oldest message at the lowest priority, unless it outranks the new one.
        auto victim = std::min_element(items_.begin(), items_.end(), [](const Item& a, const Item& b) {
            if (a.priority != b.priority) return a.priority < b.priority;
            return a.seq < b.seq;
        });
        if (victim->priority > item.priority) return;  // all queued messages outrank this one
        items_.erase(victim);
    }
    items_.push_back(item);
}

void Outbox::drop(MsgKind kind) {
    items_.erase(std::remove_if(items_.begin(), items_.end(), [kind](const Item& i) { return i.kind == kind; }),
                 items_.end());
}

bool Outbox::hasPending(MsgKind kind) const {
    return std::any_of(items_.begin(), items_.end(), [kind](const Item& i) { return i.kind == kind; });
}

std::optional<SmsResult> Outbox::process(Millis now, SmsGateway& gateway) {
    auto best = items_.end();
    SmsResult result;
    if (inFlight_) {
        best = std::find_if(items_.begin(), items_.end(), [this](const Item& i) { return i.seq == *inFlight_; });
        if (best == items_.end()) {  // all clear, acknowledgment, new round or eviction
            gateway.cancelSms();
            inFlight_.reset();
            return std::nullopt;
        }
        // Release the gateway on completion or timeout even after a network outage.
        result = gateway.pollSms();
        if (result == SmsResult::Pending && now - startedAt_ >= kSendTimeout) {
            gateway.cancelSms();
            result = SmsResult::Unknown;
        }
    } else {
        if (items_.empty() || !gateway.networkRegistered()) return std::nullopt;
        for (auto it = items_.begin(); it != items_.end(); ++it) {
            if (it->notBefore > now) continue;
            if (best == items_.end() || it->priority > best->priority ||
                (it->priority == best->priority && it->seq < best->seq))
                best = it;
        }
        if (best == items_.end()) return std::nullopt;
        result = gateway.startSms(best->to, best->text);
        if (result == SmsResult::Pending) {
            inFlight_ = best->seq;
            startedAt_ = now;
        }
    }
    if (result == SmsResult::Pending) return result;
    inFlight_.reset();
    if (result == SmsResult::Failed && ++best->failures <= kMaxRetries)
        best->notBefore = now + kRetryInterval;
    else
        items_.erase(best);
    return result;
}

}  // namespace alarmcore
