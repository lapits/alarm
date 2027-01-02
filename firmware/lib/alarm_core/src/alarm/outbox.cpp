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

void Outbox::process(Millis now, SmsGateway& gateway) {
    if (items_.empty() || !gateway.networkRegistered()) return;

    auto best = items_.end();
    for (auto it = items_.begin(); it != items_.end(); ++it) {
        if (it->notBefore > now) continue;
        if (best == items_.end() || it->priority > best->priority ||
            (it->priority == best->priority && it->seq < best->seq))
            best = it;
    }
    if (best == items_.end()) return;

    if (gateway.sendSms(best->to, best->text)) {
        items_.erase(best);
        return;
    }
    ++best->failures;
    if (best->failures > kMaxRetries) {
        items_.erase(best);
        return;
    }
    best->notBefore = now + kRetryInterval;
}

}  // namespace alarmcore
