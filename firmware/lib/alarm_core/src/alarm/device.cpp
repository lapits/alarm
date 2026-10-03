#include "alarm/device.h"

#include "alarm/messages.h"

namespace alarmcore {

Device::Device(const Ports& ports) : p_(ports), commands_(settings_, *this) {}

void Device::begin(ResetReason /*reason*/) {
    settings_ = loadSettings(p_.storage);
    if (!settings_.configured()) p_.console.print(msg::consoleUnconfigured());
    updateIndicator();
}

void Device::tick() {
    Millis now = p_.clock.monoMs();
    handleIncomingSms();
    outbox_.process(now, p_.gateway);
    updateIndicator();
}

std::string Device::consoleCommand(const std::string& line) {
    std::string reply = commands_.handleConsole(line);
    updateIndicator();
    return reply;
}

DeviceState Device::state() const {
    if (!settings_.configured()) return DeviceState::Unconfigured;
    return DeviceState::Monitoring;
}

void Device::handleIncomingSms() {
    IncomingSms in;
    while (p_.gateway.receiveSms(in)) {
        auto reply = commands_.handleSms(in.sender, in.text);
        if (!reply) {
            p_.console.print(msg::consoleIgnoredSms(in.sender));
            continue;
        }
        outbox_.push(in.sender, *reply, MsgKind::Reply);
    }
}

void Device::updateIndicator() {
    if (!settings_.configured()) {
        p_.indicator.setLed(LedPattern::Unconfigured);
    } else if (!p_.gateway.networkRegistered()) {
        p_.indicator.setLed(LedPattern::NoNetwork);
    } else {
        p_.indicator.setLed(LedPattern::Normal);
    }
}

void Device::sendToAll(const std::string& text, MsgKind kind) {
    for (const auto& c : settings_.contacts) outbox_.push(c.phone, text, kind);
}

void Device::sendToAdmins(const std::string& text, MsgKind kind) {
    for (const auto& c : settings_.contacts)
        if (c.admin) outbox_.push(c.phone, text, kind);
}

// --- CommandHost ---

std::string Device::statusReply() {
    msg::StatusInfo s;
    s.deviceName = settings_.deviceName;
    s.state = state();
    s.power.external = p_.power.externalPower();
    s.power.battery = p_.power.batteryPercent();
    s.signal = p_.gateway.signalPercent();
    s.mode = settings_.mode;
    s.tz = p_.clock.tzOffsetMinutes();
    return msg::status(s);
}

std::string Device::acknowledge(const CommandSource& /*src*/) { return msg::noActiveAlert(); }

std::string Device::sendTest() {
    sendToAll(msg::testMessage(settings_.deviceName), MsgKind::Test);
    return msg::testSent(settings_.contacts.size());
}

std::string Device::pause(Millis duration) { return msg::pauseSet(std::nullopt, duration, p_.clock.tzOffsetMinutes()); }

std::string Device::resume() { return msg::notPaused(); }

void Device::settingsChanged() { saveSettings(p_.storage, settings_); }

}  // namespace alarmcore
