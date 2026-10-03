#include "alarm/messages.h"

#include "alarm/format.h"

namespace alarmcore::msg {

namespace {

const char* const kHelpHint = " Справка: HELP";

// Оставшееся время округляем вверх до минуты: «осталось 3 ч 59 мин 58 с» — это «4 ч».
Millis ceilMinute(Millis ms) { return ms <= 0 ? 0 : (ms + kMinute - 1) / kMinute * kMinute; }

std::string power(const PowerInfo& p) {
    std::string out = p.external ? "сеть" : "аккумулятор";
    if (p.battery >= 0) out += p.external ? ", аккум. " + std::to_string(p.battery) + "%" : " " + std::to_string(p.battery) + "%";
    return out;
}

std::string modeName(ActivityMode m) {
    switch (m) {
        case ActivityMode::Button:
            return "кнопка";
        case ActivityMode::Pir:
            return "датчик движения";
        case ActivityMode::Both:
            return "кнопка и датчик движения";
    }
    return "";
}

std::string stateName(const StatusInfo& s) {
    switch (s.state) {
        case DeviceState::Unconfigured:
            return "не настроен";
        case DeviceState::Monitoring:
            return "наблюдение";
        case DeviceState::PreAlert:
            return "предтревога";
        case DeviceState::Paused:
            if (s.pauseUntilUtc) return "пауза до " + fmt::dateTime(*s.pauseUntilUtc, s.tz);
            return "пауза ещё " + fmt::duration(ceilMinute(s.pauseRemaining));
        case DeviceState::AlertInactivity:
            return s.alertAcked ? "тревога (принята)" : "ТРЕВОГА, не подтверждена";
        case DeviceState::AlertSos:
            return "SOS, не подтверждён";
    }
    return "";
}

std::string lastActivity(std::optional<int64_t> utc, Millis since, int tz) {
    std::string out = "Активность: ";
    if (utc) out += fmt::dateTime(*utc, tz) + ", ";
    out += fmt::duration(since) + " назад.";
    return out;
}

std::string onOff(bool on) { return on ? "включён" : "выключен"; }

std::string contactLine(const Contact& c) {
    std::string out = c.name.empty() ? c.phone : c.name + " " + c.phone;
    if (c.admin) out += ", админ";
    return out;
}

}  // namespace

// --- Справка и статус ---

std::string help() {
    return "Команды: STATUS, OK, TEST, LIST, PAUSE 12h/3d, RESUME. Админ: TIMEOUT ч, GRACE мин, "
           "MODE BUTTON/PIR/BOTH, ADD номер [ADMIN] [имя], DEL номер, CALL ON/OFF, SOUND ON/OFF, "
           "HEARTBEAT дни/OFF, NAME имя";
}

std::string status(const StatusInfo& s) {
    std::string out = s.deviceName + ": " + stateName(s) + ". ";
    if (s.state != DeviceState::Unconfigured) out += lastActivity(s.lastActivityUtc, s.sinceActivity, s.tz) + " ";
    if (s.untilPreAlert) out += "До предтревоги: " + fmt::duration(ceilMinute(*s.untilPreAlert)) + ". ";
    out += "Питание: " + power(s.power) + ". ";
    out += "Сигнал: " + (s.signal >= 0 ? std::to_string(s.signal) + "%" : std::string("нет данных")) + ". ";
    out += "Режим: " + modeName(s.mode) + ".";
    return out;
}

std::string contactList(const Settings& s) {
    std::string out = "Контакты (" + std::to_string(s.contacts.size()) + "/" + std::to_string(Settings::kMaxContacts) + "):";
    for (size_t i = 0; i < s.contacts.size(); ++i) out += "\n" + std::to_string(i + 1) + ". " + contactLine(s.contacts[i]);
    return out;
}

// --- Тревоги ---

std::string alert(const AlertInfo& a) {
    std::string out;
    if (a.type == AlertType::Sos) {
        out = "SOS! " + a.deviceName + ": нажата кнопка SOS. ";
        out += lastActivity(a.lastActivityUtc, a.sinceActivity, a.tz) + " ";
    } else {
        out = "ТРЕВОГА! " + a.deviceName + ": нет активности " + fmt::duration(a.sinceActivity);
        if (a.lastActivityUtc) out += " (последняя " + fmt::dateTime(*a.lastActivityUtc, a.tz) + ")";
        out += ". ";
    }
    out += "Питание: " + power(a.power) + ". Ответьте OK, чтобы подтвердить.";
    return out;
}

std::string alertClear(const std::string& deviceName, std::optional<int64_t> activityUtc, int tz) {
    if (activityUtc) return "Отбой: активность в " + fmt::clock(*activityUtc, tz) + " (" + deviceName + "). Всё в порядке.";
    return "Отбой: снова есть активность (" + deviceName + "). Всё в порядке.";
}

std::string ackReply() { return "Тревога принята. Остальные контакты уведомлены."; }

std::string ackNotify(const std::string& deviceName, const std::string& byName) {
    return deviceName + ": тревога принята контактом " + byName + ".";
}

std::string alreadyAcked(const std::string& byName) { return "Тревога уже принята контактом " + byName + "."; }

std::string noActiveAlert() { return "Активной тревоги нет."; }

// --- Тест, пауза ---

std::string testMessage(const std::string& deviceName) {
    return "ТЕСТ. " + deviceName + ": прибор на связи. Это проверочное сообщение, отвечать не нужно.";
}

std::string testSent(size_t contacts) { return "Тест отправлен всем контактам: " + std::to_string(contacts) + "."; }

std::string pauseSet(std::optional<int64_t> untilUtc, Millis duration, int tz) {
    std::string out = untilUtc ? "Пауза до " + fmt::dateTime(*untilUtc, tz) : "Пауза на " + fmt::duration(ceilMinute(duration));
    return out + ". Снять раньше: RESUME или кнопка «Я в порядке».";
}

std::string resumed(Millis untilPreAlert) {
    return "Наблюдение возобновлено. До предтревоги: " + fmt::duration(ceilMinute(untilPreAlert)) + ".";
}

std::string notPaused() { return "Пауза не была включена, наблюдение идёт."; }

// --- Ответы на изменение настроек ---

std::string timeoutSet(int hours) { return "Порог: " + std::to_string(hours) + " ч"; }
std::string graceSet(int minutes) { return "Предтревога: " + std::to_string(minutes) + " мин"; }
std::string modeSet(ActivityMode mode) { return "Режим: " + modeName(mode); }

std::string contactSaved(const Contact& c, bool added) {
    return std::string(added ? "Контакт добавлен: " : "Контакт обновлён: ") + contactLine(c);
}

std::string contactDeleted(const Contact& c) { return "Контакт удалён: " + contactLine(c); }
std::string callSet(bool on) { return "Дозвон: " + onOff(on); }
std::string soundSet(bool on) { return "Звук после тревоги: " + onOff(on); }

std::string heartbeatSet(int days) {
    if (days == 0) return "Контрольное сообщение: выключено";
    return "Контрольное сообщение: раз в " + std::to_string(days) + " сут";
}

std::string nameSet(const std::string& name) { return "Имя прибора: " + name; }

// --- Ошибки команд ---

std::string unknownCommand() { return std::string("Команда не распознана.") + kHelpHint; }
std::string adminOnly() { return std::string("Эта команда доступна только администратору.") + kHelpHint; }

std::string badTimeout() {
    return "Порог должен быть от " + std::to_string(Settings::kMinTimeoutHours) + " до " +
           std::to_string(Settings::kMaxTimeoutHours) + " ч." + kHelpHint;
}

std::string badGrace() {
    return "Предтревога должна быть от " + std::to_string(Settings::kMinGraceMinutes) + " до " +
           std::to_string(Settings::kMaxGraceMinutes) + " мин." + kHelpHint;
}

std::string badMode() { return std::string("Режим: BUTTON, PIR или BOTH.") + kHelpHint; }
std::string badOnOff() { return std::string("Укажите ON или OFF.") + kHelpHint; }

std::string badHeartbeat() {
    return "Контрольное сообщение: от " + std::to_string(Settings::kMinHeartbeatDays) + " до " +
           std::to_string(Settings::kMaxHeartbeatDays) + " сут или OFF." + kHelpHint;
}

std::string badName() {
    return "Имя: до " + std::to_string(Settings::kMaxNameChars) + " символов, только буквы, цифры и пробелы." + kHelpHint;
}

std::string badPhone() { return std::string("Неверный номер. Пример: +79001234567 или 89001234567.") + kHelpHint; }

std::string badPause() { return std::string("Пауза: от 1 ч до 30 сут, например PAUSE 12h или PAUSE 3d.") + kHelpHint; }

std::string contactLimit() {
    return "Достигнут предел: " + std::to_string(Settings::kMaxContacts) + " контактов. Удалите лишний командой DEL." +
           kHelpHint;
}

std::string contactNotFound() { return std::string("Номер не найден в списке контактов.") + kHelpHint; }

std::string lastAdmin() {
    return std::string("Нужен хотя бы один администратор: последнего нельзя удалить или разжаловать.") + kHelpHint;
}

std::string needAdminFirst() { return std::string("Сначала добавьте администратора: ADD номер ADMIN.") + kHelpHint; }

// --- Здоровье прибора ---

std::string boot(const std::string& deviceName, ResetReason reason, const StatusInfo& s) {
    std::string out;
    switch (reason) {
        case ResetReason::PowerOn:
            out = deviceName + ": прибор включён.";
            break;
        case ResetReason::Watchdog:
            out = deviceName + ": прибор перезапущен (watchdog).";
            break;
        case ResetReason::Software:
            out = deviceName + ": прибор перезапущен (программный сброс).";
            break;
        case ResetReason::Other:
            out = deviceName + ": прибор перезапущен (сбой питания или прошивки).";
            break;
    }
    return out + " Состояние: " + stateName(s) + ". Питание: " + power(s.power) + ".";
}

std::string powerLost(const std::string& deviceName, int battery) {
    std::string out = deviceName + ": нет сетевого питания, работаю от аккумулятора";
    if (battery >= 0) out += " (" + std::to_string(battery) + "%)";
    return out + ".";
}

std::string powerRestored(const std::string& deviceName, int battery) {
    std::string out = deviceName + ": питание восстановлено";
    if (battery >= 0) out += ", аккумулятор " + std::to_string(battery) + "%";
    return out + ".";
}

std::string batteryLow(const std::string& deviceName, int battery) {
    return deviceName + ": низкий заряд аккумулятора, " + std::to_string(battery) + "%. Подключите питание.";
}

std::string batteryCritical(const std::string& deviceName, int battery) {
    return deviceName + ": аккумулятор разряжен (" + std::to_string(battery) + "%), прибор скоро отключится.";
}

std::string heartbeat(const std::string& deviceName, const StatusInfo& s) {
    std::string out = deviceName + ": прибор работает. Состояние: " + stateName(s) + ". Питание: " + power(s.power) + ".";
    if (s.signal >= 0) out += " Сигнал: " + std::to_string(s.signal) + "%.";
    return out;
}

// --- Консоль ---

std::string consoleUnconfigured() {
    return "Прибор не настроен: нет администратора. Добавьте его командой ADD номер ADMIN [имя], например ADD +79001234567 ADMIN Саша";
}

std::string consoleIgnoredSms(const std::string& sender) {
    return "SMS с номера " + sender + " проигнорировано: номера нет в списке контактов";
}

}  // namespace alarmcore::msg
