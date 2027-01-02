#include "bench.h"
#include <algorithm>
#include <cctype>

namespace alarmbench {
std::string jsonQuote(const std::string& text) {
    std::string out = "\"";
    const char* hex = "0123456789abcdef";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += static_cast<char>(c);
    }
    return out + "\"";
}
namespace {
bool decimal(const std::string& text, size_t maxDigits) {
    return !text.empty() && text.size() <= maxDigits && text.find_first_not_of("0123456789") == std::string::npos;
}

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}
void split(const std::string& text, std::string& head, std::string& rest) {
    auto pos = text.find_first_of(" \t");
    head = text.substr(0, pos);
    rest = pos == std::string::npos ? "" : trim(text.substr(pos));
}
bool duration(const std::string& text, Millis& result) {
    if (text.size() < 2 || text.size() > 7) return false;
    Millis n = 0;
    for (size_t i = 0; i + 1 < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        n = n * 10 + text[i] - '0';
    }
    Millis unit = 0;
    switch (text.back()) {
        case 's': unit = kSecond; break;
        case 'm': unit = kMinute; break;
        case 'h': unit = kHour; break;
        case 'd': unit = kDay; break;
        default: return false;
    }
    result = n * unit;
    return result > 0 && result <= 7 * kDay;
}
const char* stateName(DeviceState state) {
    switch (state) {
        case DeviceState::Unconfigured: return "unconfigured";
        case DeviceState::Monitoring: return "monitoring";
        case DeviceState::PreAlert: return "reminder";
        case DeviceState::Paused: return "paused";
        case DeviceState::AlertInactivity: return "ALERT: inactivity";
        case DeviceState::AlertSos: return "ALERT: SOS";
    }
    return "?";
}
}

SmsResult UsbGateway::startSms(const std::string& to, const std::string& text) {
    if (!online_) return SmsResult::Failed;
    if (gui) out_.print("@ALARM {\"event\":\"sms\",\"to\":" + jsonQuote(to) +
        ",\"text\":" + jsonQuote(text) + ",\"accelerated\":" + (timer.accelerated ? "true" : "false") +
        ",\"forward_id\":" + jsonQuote(forwardId) + "}");
    out_.print("[SIMULATED SMS -> " + to + "]\n" + text);
    return SmsResult::Accepted; // accepted by the simulator, never sent to a carrier
}
bool UsbGateway::receiveSms(IncomingSms& out) {
    if (!online_ || inbox_.empty()) return false;
    out = inbox_.front();
    inbox_.pop_front();
    return true;
}
bool UsbGateway::inject(const std::string& sender, const std::string& text) {
    if (sender.empty() || sender.size() > 32 || text.empty() || text.size() > Bench::kMaxLine || inbox_.size() >= 8)
        return false;
    inbox_.push_back({sender, text});
    return true;
}
bool UsbGateway::dial(const std::string& to) {
    if (!online_) return false;
    call_ = CallStatus::Ringing;
    if (gui) out_.print("@ALARM {\"event\":\"call\",\"to\":" + jsonQuote(to) + "}");
    out_.print("[SIMULATED CALL -> " + to + "] ringing. Type answer to pick up.");
    return true;
}
void UsbGateway::hangup() {
    if (call_ != CallStatus::Idle) out_.print("[SIMULATED CALL] ended");
    call_ = CallStatus::Idle;
}
void UsbGateway::setOnline(bool online) {
    online_ = online;
    if (!online_ && call_ != CallStatus::Idle) call_ = CallStatus::Ended;
}
bool UsbGateway::answer() {
    if (call_ != CallStatus::Ringing) return false;
    call_ = CallStatus::Answered;
    return true;
}
void LogIndicator::setLed(LedPattern pattern) {
    if (pattern == led_) return;
    led_ = pattern;
    const char* name = "off";
    switch (pattern) {
        case LedPattern::Normal: name = "normal"; break;
        case LedPattern::NoNetwork: name = "no network (simulated)"; break;
        case LedPattern::Unconfigured: name = "unconfigured"; break;
        case LedPattern::PreAlert: name = "reminder"; break;
        case LedPattern::AlertActive: name = "alert"; break;
        case LedPattern::LowBattery: name = "low battery"; break;
        case LedPattern::Off: break;
    }
    out_.print(std::string(panel_ ? "[LED] " : "[SIMULATED LED] ") + name);
}
void LogIndicator::setBuzzer(BuzzerPattern pattern) {
    if (pattern == buzzer_) return;
    buzzer_ = pattern;
    out_.print(std::string(panel_ ? "[BUZZER] " : "[SIMULATED BUZZER] ") +
        (pattern == BuzzerPattern::Off ? "off" :
         pattern == BuzzerPattern::PreAlert ? "reminder" : "alert reminder"));
}
void LogIndicator::beep(Beep kind) {
    if (panel_) {
        panel_->beep(kind);
        out_.print(kind == Beep::Click ? "[PCF8574] OK registered" : "[PCF8574] SOS registered");
        return;
    }
    out_.print(kind == Beep::Click ? "[SIMULATED BUTTON] OK registered" : "[SIMULATED BUTTON] SOS registered");
}
Bench::Bench(Storage& storage, Console& output, Pcf8574* panel)
    : out_(output), gateway_(output), inputs_(clock_), panel_(panel), indicator_(output, panel),
      device_({clock_, storage, gateway_, panel ? static_cast<Inputs&>(*panel) : inputs_,
               indicator_, power_, output, &gateway_.timer}) {}
void Bench::begin(ResetReason reason) {
    if (panel_) {
        out_.print("ALARM USB BENCH v1 - PCF8574, no SIM. Fast-forward and forwarding disabled.\n"
                   "Type help for commands or snapshot for I/O status.");
        panel_->poll(now());
    } else out_.print("ALARM USB BENCH v1 - no SIM. SMS and calls are simulated in the console.\n"
               "Time runs normally. Use wait to speed it up. Buttons, LEDs and buzzer are simulated. Wi-Fi is offline.\n"
               "Type help for commands or state for status.");
    device_.begin(reason);
    state_ = device_.state();
    out_.print(std::string("[STATE] ") + stateName(state_));
}
void Bench::report() {
    if (device_.state() == state_) return;
    state_ = device_.state();
    out_.print(std::string("[STATE] ") + stateName(state_));
}
void Bench::tick(Millis elapsedMs) {
    if (elapsedMs > 0) {
        realMs_ += elapsedMs;
        if (gateway_.timer.hostUtcMs) *gateway_.timer.hostUtcMs += elapsedMs;
    }
    advance(elapsedMs);
    if (realMs_ >= nextCheckpoint_) {
        device_.checkpoint();
        nextCheckpoint_ = realMs_ + Device::kPersistInterval;
    }
}
void Bench::advance(Millis elapsedMs) {
    clock_.advance(elapsedMs);
    if (panel_) panel_->poll(now());
    if (presence_ && now() >= nextMotion_) {
        inputs_.motionUntil = now() + 2000;
        nextMotion_ = now() + 6000;
    }
    device_.tick();
    if (panel_) panel_->render(indicator_.led(), indicator_.buzzer());
    report();
}
void Bench::accept(char byte) {
    if (byte == '\r' || byte == '\n') {
        if (overflow_) out_.print("[ERROR] Line exceeds 512 bytes. The entire command was discarded.");
        else if (!line_.empty()) command(line_);
        line_.clear();
        overflow_ = false;
    } else if (byte == '\b' || byte == 127) {
        if (!overflow_ && !line_.empty()) line_.pop_back();
    } else if (!overflow_) {
        if (line_.size() == kMaxLine) { line_.clear(); overflow_ = true; }
        else line_ += byte;
    }
}
bool Bench::canArm() {
    return !panel_ && gateway_.gui && !busy() && !gateway_.timer.accelerated && gateway_.networkRegistered() &&
        gateway_.inboxEmpty() && !device_.hasQueuedSms() && device_.state() == DeviceState::Monitoring;
}
void Bench::command(const std::string& input) {
    if (input.size() > kMaxLine) { out_.print("[ERROR] Line exceeds 512 bytes."); return; }
    const auto line = trim(input);
    if (line.empty() || line[0] == '#') return;
    std::string head, rest;
    split(line, head, rest);
    for (char& c : head) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (head == "gui" && rest == "on") {
        gateway_.forwardId.clear();
        gateway_.gui = true;
        snapshot();
    } else if (head == "forward") {
        gateway_.forwardId.clear();
        if (rest != "off") {
            if (panel_) out_.print("[ERROR] Forwarding is disabled on the PCF8574 bench.");
            else if (decimal(rest, 20) && canArm()) gateway_.forwardId = rest;
            else out_.print("[ERROR] Forwarding blocked. Check the network and queue, then press OK to check in.");
        }
        snapshot();
    } else if (head == "clock") {
        if (rest.size() == 13 && decimal(rest, 13) && rest >= "1577836800000" && rest < "3155760000000") {
            Millis stamp = 0;
            for (char c : rest) stamp = 10 * stamp + (c - '0');
            device_.syncTimer(stamp);
        } else out_.print("[ERROR] clock expects UTC milliseconds since the Unix epoch.");
    } else if (head == "snapshot") {
        snapshot();
    } else if (head == "button" && rest == "sos up") {
        inputs_.sosUntil = 0;
    } else if (panel_ && head == "presence" && rest == "off") {
        return; // End the previous USB client session.
    } else if (panel_ && (head == "ok" || head == "sos" || head == "motion" ||
                         head == "button" || head == "presence" || head == "wait")) {
        out_.print("[ERROR] Physical PCF8574 inputs are active. Use s3-bench for simulation and fast-forward.");
        return;
    } else if (panel_ && (head == "help" || head == "?")) {
        out_.print("PCF8574: state; snapshot; con ADD +70000000001 ADMIN Test; con MOTION ON|OFF;\n"
                   "sms +70000000001 OK; net on|off; answer. All messages stay local.");
    } else if (head == "help" || head == "?") {
        out_.print("help; state; ok; sos; motion; wait 24h (s/m/h/d, up to 7d); stop;\n"
                   "sms <number> <text>; net on|off; answer; con <device command>.\n"
                   "First run: con ADD +70000000001 ADMIN Test\n"
                   "Then: con TEST; sos; sms +70000000001 OK\n"
                   "Use fictional numbers. The bench sends no real SMS.");
    } else if (head == "state") {
        out_.print("[USB BENCH, NO SIM] Bench time: " + std::to_string(now() / kSecond) + " s\n" + device_.consoleCommand("STATUS"));
    } else if (head == "stop") {
        if (busy()) device_.checkpoint();
        remaining_ = 0;
        out_.print("[TIME] Fast-forward stopped. Time continues at normal speed.");
    } else if (busy()) {
        out_.print("[BUSY] Fast-forward in progress. Wait for [TIME] Done or type stop.");
    } else if (head == "con" && !rest.empty()) {
        const auto reply = device_.consoleCommand(rest);
        out_.print("[CONSOLE] " + reply);
        if (gateway_.gui) out_.print("@ALARM {\"event\":\"reply\",\"text\":" + jsonQuote(reply) + "}");
    } else if (head == "sms") {
        std::string sender, text;
        split(rest, sender, text);
        out_.print(gateway_.inject(sender, text) ? "[SIMULATED INCOMING SMS] accepted" : "[ERROR] Use sms <number> <text>. The queue holds up to 8 messages.");
    } else if (head == "ok" && rest.empty()) {
        inputs_.okUntil = now() + 150;
    } else if (head == "sos" && rest.empty()) {
        inputs_.sosUntil = now() + 3500;
        out_.print("[SIMULATED BUTTON] holding SOS for 3.5 s");
    } else if (head == "button" && rest == "sos down") {
        inputs_.sosUntil = now() + 5000; // limit the hold in case USB disconnects
    } else if (head == "presence" && (rest == "on" || rest == "off")) {
        presence_ = rest == "on";
        nextMotion_ = now();
        if (!presence_) inputs_.motionUntil = 0;
        out_.print("[MOTION] " + rest);
    } else if (head == "motion" && rest.empty()) {
        inputs_.motionUntil = now() + 2000;
    } else if (head == "wait") {
        Millis ms = 0;
        if (!duration(rest, ms)) out_.print("[ERROR] Use wait 30s / 10m / 24h / 7d. Range: 1s to 7d.");
        else if (inputs_.okButtonPressed() || inputs_.sosButtonPressed() || inputs_.motionDetected())
            out_.print("[BUSY] Wait for the virtual button or sensor to be released.");
        else {
            gateway_.forwardId.clear();
            gateway_.timer.accelerated = true;
            remaining_ = ms;
            out_.print("[TIME] Advancing by " + rest);
        }
    } else if (head == "net" && (rest == "on" || rest == "off")) {
        if (rest == "off") gateway_.forwardId.clear();
        gateway_.setOnline(rest == "on");
        out_.print("[SIMULATED NETWORK] " + rest);
    } else if (head == "answer" && rest.empty()) {
        out_.print(gateway_.answer() ? "[SIMULATED CALL] answered" : "[ERROR] No call in progress.");
    } else out_.print("[ERROR] Unknown command or invalid arguments. Type help for commands.");
    device_.tick();
    report();
}
void Bench::pump() {
    if (!busy()) return;
    for (int i = 0; i < 100 && remaining_ > 0; ++i) {
        const auto step = std::min<Millis>(kSecond, remaining_);
        remaining_ -= step;
        advance(step);
    }
    if (!busy()) {
        device_.checkpoint();
        out_.print("[TIME] Done");
    }
}

void Bench::snapshot() {
    const auto s = device_.snapshot();
    const auto& settings = device_.settings();
    std::string contacts = "[";
    for (const auto& c : settings.contacts) {
        if (contacts.size() > 1) contacts += ',';
        contacts += "{\"phone\":" + jsonQuote(c.phone) + ",\"name\":" + jsonQuote(c.name) +
            ",\"admin\":" + (c.admin ? "true" : "false") + "}";
    }
    contacts += ']';
    std::string io;
    if (panel_) {
        io = ",\"pcf8574\":{\"address\":" + std::to_string(panel_->address()) +
             ",\"online\":" + (panel_->valid() ? "true" : "false") +
             ",\"pir_ready\":" + (panel_->pirReady() ? "true" : "false") +
             ",\"ok_count\":" + std::to_string(panel_->okCount()) +
             ",\"sos_count\":" + std::to_string(panel_->sosCount()) +
             ",\"pir_count\":" + std::to_string(panel_->pirCount()) +
             ",\"port\":" + (panel_->valid() ? std::to_string(panel_->sample()) : "null") + "}";
    }
    out_.print("@ALARM {\"event\":\"snapshot\",\"protocol\":1,\"mode\":\"usb-bench\",\"state\":" +
        std::to_string(static_cast<int>(device_.state())) + ",\"now_ms\":" + std::to_string(now()) +
        ",\"since_activity_ms\":" + std::to_string(s.sinceActivity) +
        ",\"remaining_ms\":" + std::to_string(s.untilPreAlert.value_or(
            device_.state() == DeviceState::PreAlert ? device_.preAlertRemaining() : s.pauseRemaining)) +
        ",\"acked\":" + (device_.alerts().acked() ? "true" : "false") +
        ",\"state_write_failed\":" + (s.stateWriteFailed ? "true" : "false") +
        ",\"clock_synced\":" + (gateway_.timer.hostUtcMs ? "true" : "false") +
        ",\"can_arm\":" + (canArm() ? "true" : "false") +
        ",\"accelerated\":" + (gateway_.timer.accelerated ? "true" : "false") +
        ",\"forward_id\":" + jsonQuote(gateway_.forwardId) +
        ",\"network\":" + (gateway_.networkRegistered() ? "true" : "false") +
        ",\"busy\":" + (busy() ? "true" : "false") +
        ",\"presence\":" + (presence_ ? "true" : "false") +
        ",\"motion_enabled\":" + (settings.motionSensor ? "true" : "false") +
        ",\"calling\":" + (device_.alerts().calling() ? "true" : "false") +
        ",\"led\":" + std::to_string(static_cast<int>(indicator_.led())) +
        ",\"buzzer\":" + std::to_string(static_cast<int>(indicator_.buzzer())) +
        ",\"timeout_hours\":" + std::to_string(settings.timeoutHours) +
        ",\"grace_minutes\":" + std::to_string(settings.graceMinutes) + io + ",\"contacts\":" + contacts + "}");
}
} // namespace alarmbench
