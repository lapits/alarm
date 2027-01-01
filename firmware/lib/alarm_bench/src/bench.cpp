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
        case DeviceState::Unconfigured: return "не настроен";
        case DeviceState::Monitoring: return "наблюдение";
        case DeviceState::PreAlert: return "предтревога";
        case DeviceState::Paused: return "пауза";
        case DeviceState::AlertInactivity: return "ТРЕВОГА: нет активности";
        case DeviceState::AlertSos: return "ТРЕВОГА: SOS";
    }
    return "?";
}
}

SmsResult UsbGateway::startSms(const std::string& to, const std::string& text) {
    if (!online_) return SmsResult::Failed;
    if (gui) out_.print("@ALARM {\"event\":\"sms\",\"to\":" + jsonQuote(to) +
        ",\"text\":" + jsonQuote(text) + ",\"accelerated\":" + (timer.accelerated ? "true" : "false") +
        ",\"forward_id\":" + jsonQuote(forwardId) + "}");
    out_.print("[ЭМУЛЯЦИЯ SMS -> " + to + "]\n" + text);
    return SmsResult::Accepted; // сообщение принято эмулятором, оператору связи не передавалось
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
    out_.print("[ЭМУЛЯЦИЯ ЗВОНКА -> " + to + "] гудки; answer — ответить");
    return true;
}
void UsbGateway::hangup() {
    if (call_ != CallStatus::Idle) out_.print("[ЭМУЛЯЦИЯ ЗВОНКА] завершён");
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
    const char* name = "выключен";
    switch (pattern) {
        case LedPattern::Normal: name = "норма"; break;
        case LedPattern::NoNetwork: name = "нет сети (имитация)"; break;
        case LedPattern::Unconfigured: name = "не настроен"; break;
        case LedPattern::PreAlert: name = "предтревога"; break;
        case LedPattern::AlertActive: name = "тревога"; break;
        case LedPattern::LowBattery: name = "низкий заряд"; break;
        case LedPattern::Off: break;
    }
    out_.print(std::string(panel_ ? "[LED] " : "[ЭМУЛЯЦИЯ LED] ") + name);
}
void LogIndicator::setBuzzer(BuzzerPattern pattern) {
    if (pattern == buzzer_) return;
    buzzer_ = pattern;
    out_.print(std::string(panel_ ? "[ЗУММЕР] " : "[ЭМУЛЯЦИЯ ЗУММЕРА] ") +
        (pattern == BuzzerPattern::Off ? "выключен" :
         pattern == BuzzerPattern::PreAlert ? "предтревога" : "напоминание о тревоге"));
}
void LogIndicator::beep(Beep kind) {
    if (panel_) {
        panel_->beep(kind);
        out_.print(kind == Beep::Click ? "[PCF8574] OK засчитано" : "[PCF8574] SOS засчитано");
        return;
    }
    out_.print(kind == Beep::Click ? "[ЭМУЛЯЦИЯ КНОПКИ] OK засчитано" : "[ЭМУЛЯЦИЯ КНОПКИ] SOS засчитано");
}
Bench::Bench(Storage& storage, Console& output, Pcf8574* panel)
    : out_(output), gateway_(output), inputs_(clock_), panel_(panel), indicator_(output, panel),
      device_({clock_, storage, gateway_, panel ? static_cast<Inputs&>(*panel) : inputs_,
               indicator_, power_, output, &gateway_.timer}) {}
void Bench::begin(ResetReason reason) {
    if (panel_) {
        out_.print("ALARM USB BENCH v1 — PCF8574, без SIM. Перемотка и пересылка выключены.\n"
                   "Справка: help. Состояние входов и выходов: snapshot.");
        panel_->poll(now());
    } else out_.print("ALARM USB BENCH v1 — макет без SIM. SMS и звонки только изображаются в консоли.\n"
               "Время идёт; wait ускоряет его. Кнопки, LED и зуммер эмулируются. Wi-Fi не подключён.\n"
               "Справка: help. Состояние: state.");
    device_.begin(reason);
    state_ = device_.state();
    out_.print(std::string("[СОСТОЯНИЕ] ") + stateName(state_));
}
void Bench::report() {
    if (device_.state() == state_) return;
    state_ = device_.state();
    out_.print(std::string("[СОСТОЯНИЕ] ") + stateName(state_));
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
        if (overflow_) out_.print("[ОШИБКА] Строка длиннее 512 байт: команда полностью отброшена.");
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
    if (input.size() > kMaxLine) { out_.print("[ОШИБКА] Строка длиннее 512 байт."); return; }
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
            if (panel_) out_.print("[ОШИБКА] На стенде PCF8574 пересылка выключена.");
            else if (decimal(rest, 20) && canArm()) gateway_.forwardId = rest;
            else out_.print("[ОШИБКА] Пересылка заблокирована. Проверьте сеть, очередь и отметьтесь кнопкой ОК.");
        }
        snapshot();
    } else if (head == "clock") {
        if (rest.size() == 13 && decimal(rest, 13) && rest >= "1577836800000" && rest < "3155760000000") {
            Millis stamp = 0;
            for (char c : rest) stamp = 10 * stamp + (c - '0');
            device_.syncTimer(stamp);
        } else out_.print("[ОШИБКА] clock ожидает время UTC в миллисекундах Unix.");
    } else if (head == "snapshot") {
        snapshot();
    } else if (head == "button" && rest == "sos up") {
        inputs_.sosUntil = 0;
    } else if (panel_ && head == "presence" && rest == "off") {
        return; // Завершение сеанса старого USB-клиента.
    } else if (panel_ && (head == "ok" || head == "sos" || head == "motion" ||
                         head == "button" || head == "presence" || head == "wait")) {
        out_.print("[ОШИБКА] Физические входы PCF8574. Для имитации и перемотки используйте s3-bench.");
        return;
    } else if (panel_ && (head == "help" || head == "?")) {
        out_.print("PCF8574: state; snapshot; con ADD +70000000001 ADMIN Тест; con MOTION ON|OFF;\n"
                   "sms +70000000001 OK; net on|off; answer. Все сообщения локальные.");
    } else if (head == "help" || head == "?") {
        out_.print("help; state; ok; sos; motion; wait 24h (s/m/h/d, до 7d); stop;\n"
                   "sms <номер> <текст>; net on|off; answer; con <команда прибора>.\n"
                   "Первый запуск: con ADD +70000000001 ADMIN Тест\n"
                   "Затем: con TEST; sos; sms +70000000001 OK\n"
                   "Номера условные: никаких настоящих SMS макет не отправляет.");
    } else if (head == "state") {
        out_.print("[USB-МАКЕТ, БЕЗ SIM] Время макета: " + std::to_string(now() / kSecond) + " с\n" + device_.consoleCommand("STATUS"));
    } else if (head == "stop") {
        if (busy()) device_.checkpoint();
        remaining_ = 0;
        out_.print("[ВРЕМЯ] Перемотка остановлена; обычное время продолжает идти.");
    } else if (busy()) {
        out_.print("[ЗАНЯТ] Идёт перемотка. Дождитесь [ВРЕМЯ] Готово или введите stop.");
    } else if (head == "con" && !rest.empty()) {
        const auto reply = device_.consoleCommand(rest);
        out_.print("[КОНСОЛЬ] " + reply);
        if (gateway_.gui) out_.print("@ALARM {\"event\":\"reply\",\"text\":" + jsonQuote(reply) + "}");
    } else if (head == "sms") {
        std::string sender, text;
        split(rest, sender, text);
        out_.print(gateway_.inject(sender, text) ? "[ЭМУЛЯЦИЯ ВХОДЯЩЕЙ SMS] принято" : "[ОШИБКА] Формат sms <номер> <текст>; очередь до 8 сообщений.");
    } else if (head == "ok" && rest.empty()) {
        inputs_.okUntil = now() + 150;
    } else if (head == "sos" && rest.empty()) {
        inputs_.sosUntil = now() + 3500;
        out_.print("[ЭМУЛЯЦИЯ КНОПКИ] удерживаем SOS 3,5 с");
    } else if (head == "button" && rest == "sos down") {
        inputs_.sosUntil = now() + 5000; // ограничение на случай потери USB при удержании
    } else if (head == "presence" && (rest == "on" || rest == "off")) {
        presence_ = rest == "on";
        nextMotion_ = now();
        if (!presence_) inputs_.motionUntil = 0;
        out_.print("[ДВИЖЕНИЕ] " + rest);
    } else if (head == "motion" && rest.empty()) {
        inputs_.motionUntil = now() + 2000;
    } else if (head == "wait") {
        Millis ms = 0;
        if (!duration(rest, ms)) out_.print("[ОШИБКА] wait 30s / 10m / 24h / 7d, от 1s до 7d.");
        else if (inputs_.okButtonPressed() || inputs_.sosButtonPressed() || inputs_.motionDetected())
            out_.print("[ЗАНЯТ] Дождитесь отпускания виртуальной кнопки/датчика.");
        else {
            gateway_.forwardId.clear();
            gateway_.timer.accelerated = true;
            remaining_ = ms;
            out_.print("[ВРЕМЯ] Перемотка на " + rest);
        }
    } else if (head == "net" && (rest == "on" || rest == "off")) {
        if (rest == "off") gateway_.forwardId.clear();
        gateway_.setOnline(rest == "on");
        out_.print("[ЭМУЛЯЦИЯ СЕТИ] " + rest);
    } else if (head == "answer" && rest.empty()) {
        out_.print(gateway_.answer() ? "[ЭМУЛЯЦИЯ ЗВОНКА] ответили" : "[ОШИБКА] Сейчас нет звонка.");
    } else out_.print("[ОШИБКА] Неизвестная команда или аргументы. Справка: help");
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
        out_.print("[ВРЕМЯ] Готово");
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
