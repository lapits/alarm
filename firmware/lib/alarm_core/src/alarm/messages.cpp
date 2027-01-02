#include "alarm/messages.h"

#include "alarm/format.h"

namespace alarmcore::msg {

namespace {

const char* const kHelpHint = " Help: HELP";

// Round up to a full minute. A remaining time of 3 h 59 min 58 s displays as 4 h.
Millis ceilMinute(Millis ms) { return ms <= 0 ? 0 : (ms + kMinute - 1) / kMinute * kMinute; }

std::string power(const PowerInfo& p) {
    std::string out = p.external ? "mains" : "battery";
    if (p.battery >= 0) out += p.external ? ", battery " + std::to_string(p.battery) + "%" : " " + std::to_string(p.battery) + "%";
    return out;
}

std::string stateName(const StatusInfo& s) {
    switch (s.state) {
        case DeviceState::Unconfigured:
            return "unconfigured";
        case DeviceState::Monitoring:
            return "monitoring";
        case DeviceState::PreAlert:
            return "reminder";
        case DeviceState::Paused:
            if (s.pauseUntilUtc) return "paused until " + fmt::dateTime(*s.pauseUntilUtc, s.tz);
            return "paused for another " + fmt::duration(ceilMinute(s.pauseRemaining));
        case DeviceState::AlertInactivity:
            return s.alertAcked ? "alert (acknowledged)" : "ALERT, unacknowledged";
        case DeviceState::AlertSos:
            return "SOS, unacknowledged";
    }
    return "";
}

std::string lastActivity(std::optional<int64_t> utc, Millis since, int tz) {
    std::string out = "Last activity: ";
    if (utc) out += fmt::dateTime(*utc, tz) + ", ";
    out += fmt::duration(since) + " ago.";
    return out;
}

std::string onOff(bool on) { return on ? "on" : "off"; }

std::string contactLine(const Contact& c) {
    std::string out = c.name.empty() ? c.phone : c.name + " " + c.phone;
    if (c.admin) out += ", admin";
    return out;
}

}  // namespace

// --- Help and status ---

std::string help() {
    return "Commands: STATUS, OK, TEST, LIST, PAUSE 12h/3d, RESUME. Admin: TIMEOUT h, GRACE min, "
           "MOTION ON/OFF, ADD number [ADMIN] [name], DEL number, CALL ON/OFF, SOUND ON/OFF, "
           "HEARTBEAT days/OFF, NAME name";
}

std::string settingsWriteFailed() {
    return "Could not save settings. Settings unchanged. Retry the command.";
}

std::string stateWriteWarning() {
    return "State not saved. Retrying. Keep power connected.";
}

std::string status(const StatusInfo& s) {
    std::string out = s.deviceName + ": " + stateName(s) + ". ";
    if (s.state != DeviceState::Unconfigured) out += lastActivity(s.lastActivityUtc, s.sinceActivity, s.tz) + " ";
    if (s.untilPreAlert) out += "Reminder in: " + fmt::duration(ceilMinute(*s.untilPreAlert)) + ". ";
    out += "Power: " + power(s.power) + ". ";
    out += "Signal: " + (s.signal >= 0 ? std::to_string(s.signal) + "%" : std::string("unknown")) + ". ";
    out += std::string("Motion: ") + (s.motionSensor ? "on." : "off.");
    if (s.stateWriteFailed) out += " " + stateWriteWarning();
    return out;
}

std::string contactList(const Settings& s) {
    std::string out = "Contacts (" + std::to_string(s.contacts.size()) + "/" + std::to_string(Settings::kMaxContacts) + "):";
    for (size_t i = 0; i < s.contacts.size(); ++i) out += "\n" + std::to_string(i + 1) + ". " + contactLine(s.contacts[i]);
    return out;
}

// --- Alerts ---

std::string alert(const AlertInfo& a) {
    std::string out;
    if (a.type == AlertType::Sos) {
        out = "SOS! " + a.deviceName + ": SOS button pressed. ";
        out += lastActivity(a.lastActivityUtc, a.sinceActivity, a.tz) + " ";
    } else {
        out = "ALERT! " + a.deviceName + ": no activity for " + fmt::duration(a.sinceActivity);
        if (a.lastActivityUtc) out += " (last at " + fmt::dateTime(*a.lastActivityUtc, a.tz) + ")";
        out += ". ";
    }
    out += "Power: " + power(a.power) + ". Reply OK to acknowledge.";
    return out;
}

std::string alertClear(const std::string& deviceName, std::optional<int64_t> activityUtc, int tz) {
    if (activityUtc) return "All clear: activity at " + fmt::clock(*activityUtc, tz) + " (" + deviceName + ").";
    return "All clear: activity resumed (" + deviceName + ").";
}

std::string ackReply() { return "Alert acknowledged. Other contacts notified."; }

std::string ackNotify(const std::string& deviceName, const std::string& byName) {
    return deviceName + ": alert acknowledged by " + byName + ".";
}

std::string alreadyAcked(const std::string& byName) { return "Alert already acknowledged by " + byName + "."; }

std::string noActiveAlert() { return "No active alert."; }

// --- Tests and pauses ---

std::string testMessage(const std::string& deviceName) {
    return "TEST. " + deviceName + ": device online. This is a test. No reply needed.";
}

std::string testSent(size_t contacts) { return "Test sent to all contacts. Total: " + std::to_string(contacts) + "."; }

std::string pauseSet(std::optional<int64_t> untilUtc, Millis duration, int tz) {
    std::string out = untilUtc ? "Paused until " + fmt::dateTime(*untilUtc, tz) : "Paused for " + fmt::duration(ceilMinute(duration));
    return out + ". To end early, send RESUME or press the check-in button.";
}

std::string resumed(Millis untilPreAlert) {
    return "Monitoring resumed. Reminder in: " + fmt::duration(ceilMinute(untilPreAlert)) + ".";
}

std::string notPaused() { return "Monitoring is already active."; }

// --- Settings confirmations ---

std::string timeoutSet(int hours) { return "Timeout: " + std::to_string(hours) + " h"; }
std::string graceSet(int minutes) { return "Grace period: " + std::to_string(minutes) + " min"; }
std::string motionSet(bool on) { return "Motion: " + onOff(on) + ". The check-in button always counts."; }

std::string contactSaved(const Contact& c, bool added) {
    return std::string(added ? "Contact added: " : "Contact updated: ") + contactLine(c);
}

std::string contactDeleted(const Contact& c) { return "Contact deleted: " + contactLine(c); }
std::string callSet(bool on) { return "Calls: " + onOff(on); }
std::string soundSet(bool on) { return "Sound after alert: " + onOff(on); }

std::string heartbeatSet(int days) {
    if (days == 0) return "Heartbeat: off";
    return "Heartbeat: every " + std::to_string(days) + " d";
}

std::string nameSet(const std::string& name) { return "Device name: " + name; }

// --- Command errors ---

std::string unknownCommand() { return std::string("Unknown command.") + kHelpHint; }
std::string adminOnly() { return std::string("Only an administrator can use this command.") + kHelpHint; }

std::string badTimeout() {
    return "Timeout must be in the range " + std::to_string(Settings::kMinTimeoutHours) + " to " +
           std::to_string(Settings::kMaxTimeoutHours) + " h." + kHelpHint;
}

std::string badGrace() {
    return "Grace period must be in the range " + std::to_string(Settings::kMinGraceMinutes) + " to " +
           std::to_string(Settings::kMaxGraceMinutes) + " min." + kHelpHint;
}

std::string badOnOff() { return std::string("Specify ON or OFF.") + kHelpHint; }

std::string badHeartbeat() {
    return "Heartbeat: use " + std::to_string(Settings::kMinHeartbeatDays) + " to " +
           std::to_string(Settings::kMaxHeartbeatDays) + " d or OFF." + kHelpHint;
}

std::string badName() {
    return "Name: up to " + std::to_string(Settings::kMaxNameChars) + " characters. Use letters, digits and spaces only." + kHelpHint;
}

std::string badPhone() { return std::string("Invalid number. Try +79001234567 or 89001234567.") + kHelpHint; }

std::string badPause() { return std::string("Pause for 1 hour to 30 days. Try PAUSE 12h or PAUSE 3d.") + kHelpHint; }

std::string contactLimit() {
    return "Contact limit: " + std::to_string(Settings::kMaxContacts) + " contacts. Remove one with DEL." +
           kHelpHint;
}

std::string contactNotFound() { return std::string("Number missing from contact list.") + kHelpHint; }

std::string lastAdmin() {
    return std::string("At least one administrator is required. You cannot remove or demote the last one.") + kHelpHint;
}

std::string needAdminFirst() { return std::string("Add an administrator first with ADD number ADMIN.") + kHelpHint; }

// --- Device health ---

std::string boot(const std::string& deviceName, ResetReason reason, const StatusInfo& s) {
    std::string out;
    switch (reason) {
        case ResetReason::PowerOn:
            out = deviceName + ": device powered on.";
            break;
        case ResetReason::Watchdog:
            out = deviceName + ": device restarted (watchdog).";
            break;
        case ResetReason::Software:
            out = deviceName + ": device restarted (software reset).";
            break;
        case ResetReason::Other:
            out = deviceName + ": device restarted (power or firmware fault).";
            break;
    }
    return out + " State: " + stateName(s) + ". Power: " + power(s.power) + ".";
}

std::string powerLost(const std::string& deviceName, int battery) {
    std::string out = deviceName + ": mains power lost, running on battery";
    if (battery >= 0) out += " (" + std::to_string(battery) + "%)";
    return out + ".";
}

std::string powerRestored(const std::string& deviceName, int battery) {
    std::string out = deviceName + ": power restored";
    if (battery >= 0) out += ", battery " + std::to_string(battery) + "%";
    return out + ".";
}

std::string batteryLow(const std::string& deviceName, int battery) {
    return deviceName + ": low battery, " + std::to_string(battery) + "%. Connect power.";
}

std::string batteryCritical(const std::string& deviceName, int battery) {
    return deviceName + ": battery depleted (" + std::to_string(battery) + "%). Shutdown imminent.";
}

std::string heartbeat(const std::string& deviceName, const StatusInfo& s) {
    std::string out = deviceName + ": device running. State: " + stateName(s) + ". Power: " + power(s.power) + ".";
    if (s.signal >= 0) out += " Signal: " + std::to_string(s.signal) + "%.";
    return out;
}

// --- Console ---

std::string consoleUnconfigured() {
    return "Device unconfigured. Add the first administrator with ADD number ADMIN [name], e.g. ADD +79001234567 ADMIN Alex";
}

std::string consoleIgnoredSms(const std::string& sender) {
    return "SMS from " + sender + " ignored. Sender is not a contact.";
}

}  // namespace alarmcore::msg
