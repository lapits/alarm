#include "alarm/alerts.h"

namespace alarmcore {

Alerts::Alerts(const Settings& settings, Outbox& outbox, SmsGateway& gateway, const AlertContext& ctx)
    : settings_(settings), outbox_(outbox), gateway_(gateway), ctx_(ctx) {}

Millis Alerts::intervalAfter(int rounds) {
    switch (rounds) {
        case 0:
            return 0;
        case 1:
            return kMinute;
        case 2:
            return 10 * kMinute;
        case 3:
            return kHour;
        case 4:
            return 3 * kHour;
        case 5:
            return 6 * kHour;
        default:
            return 12 * kHour;
    }
}

void Alerts::raise(AlertType type, Millis now) {
    if (active_ && (type_ == type || type_ == AlertType::Sos)) return;
    active_ = true;
    type_ = type;
    acked_ = false;
    ackedBy_.clear();
    rounds_ = 0;
    calls_.stop(gateway_);
    sendRound(now);
}

void Alerts::sendRound(Millis now) {
    // Discard pending messages from the previous round. This round has fresher data.
    outbox_.drop(MsgKind::AlertRound);
    std::string text = msg::alert(ctx_.alertInfo(type_));
    for (const auto& c : settings_.contacts) outbox_.push(c.phone, text, MsgKind::AlertRound);
    ++rounds_;
    nextRound_ = now + intervalAfter(rounds_);
    if (settings_.callOnAlert) callPending_ = true;
    changed_ = true;
}

void Alerts::onActivity(const std::string& clearText) {
    if (!active_ || type_ != AlertType::Inactivity) return;
    outbox_.drop(MsgKind::AlertRound);
    calls_.stop(gateway_);
    callPending_ = false;
    for (const auto& c : settings_.contacts) outbox_.push(c.phone, clearText, MsgKind::AlertClear);
    active_ = false;
    acked_ = false;
    changed_ = true;
}

std::string Alerts::acknowledge(const CommandSource& src) {
    if (!active_) return msg::noActiveAlert();
    std::string by = src.console ? std::string("console") : settings_.displayName(src.contact);
    if (acked_) return msg::alreadyAcked(ackedBy_);

    acked_ = true;
    ackedBy_ = by;
    outbox_.drop(MsgKind::AlertRound);
    calls_.stop(gateway_);
    callPending_ = false;
    std::string note = msg::ackNotify(settings_.deviceName, by);
    for (size_t i = 0; i < settings_.contacts.size(); ++i)
        if (src.console || static_cast<int>(i) != src.contact)
            outbox_.push(settings_.contacts[i].phone, note, MsgKind::AlertAck);
    // Acknowledgment clears SOS. An inactivity alert stays active until activity resumes.
    if (type_ == AlertType::Sos) active_ = false;
    changed_ = true;
    return msg::ackReply();
}

void Alerts::tick(Millis now) {
    if (active_ && !acked_ && now >= nextRound_) sendRound(now);

    // Start calling once this round's messages have been sent. The modem cannot do both at once.
    if (callPending_ && !calls_.active() && !outbox_.sending() &&
        !outbox_.hasPending(MsgKind::AlertRound) && gateway_.networkRegistered()) {
        std::vector<std::string> phones;
        for (const auto& c : settings_.contacts) phones.push_back(c.phone);
        calls_.start(phones);
        callPending_ = false;
    }
    calls_.tick(now, gateway_);
}

void Alerts::restore(const PersistedState& s, Millis now) {
    if (!s.alertActive) return;
    active_ = true;
    type_ = s.alertType;
    acked_ = s.alertAcked;
    ackedBy_ = s.alertAckedBy;
    rounds_ = s.alertRound;
    // Resend an unacknowledged alert on the next tick(). A restart cleared the RAM queue.
    nextRound_ = now;
}

void Alerts::fillState(PersistedState& s) const {
    s.alertActive = active_;
    s.alertType = type_;
    s.alertAcked = acked_;
    s.alertRound = static_cast<uint16_t>(rounds_ > 0xFFFF ? 0xFFFF : rounds_);
    s.alertAckedBy = ackedBy_;
}

}  // namespace alarmcore
