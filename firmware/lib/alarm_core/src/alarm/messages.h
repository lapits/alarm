#pragma once

// Все тексты, которые прибор отправляет по SMS или пишет в консоль.
// Собраны в одном месте, чтобы их было легко поправить.

#include <cstdint>
#include <optional>
#include <string>

#include "alarm/ports.h"
#include "alarm/settings.h"
#include "alarm/types.h"

namespace alarmcore::msg {

struct PowerInfo {
    bool external = true;
    int battery = -1;  // -1 — неизвестен
};

struct StatusInfo {
    std::string deviceName;
    DeviceState state = DeviceState::Monitoring;
    bool alertAcked = false;
    bool stateWriteFailed = false;
    std::optional<int64_t> pauseUntilUtc;
    Millis pauseRemaining = 0;
    std::optional<int64_t> lastActivityUtc;
    Millis sinceActivity = 0;
    std::optional<Millis> untilPreAlert;
    PowerInfo power;
    int signal = -1;
    bool motionSensor = false;
    int tz = 0;
};

struct AlertInfo {
    AlertType type = AlertType::Inactivity;
    std::string deviceName;
    std::optional<int64_t> lastActivityUtc;
    Millis sinceActivity = 0;
    PowerInfo power;
    int tz = 0;
};

// --- Справка и статус ---
std::string help();
std::string status(const StatusInfo& s);
std::string contactList(const Settings& s);

// --- Тревоги ---
std::string alert(const AlertInfo& a);
std::string alertClear(const std::string& deviceName, std::optional<int64_t> activityUtc, int tz);
std::string ackReply();
std::string ackNotify(const std::string& deviceName, const std::string& byName);
std::string alreadyAcked(const std::string& byName);
std::string noActiveAlert();

// --- Тест, пауза ---
std::string testMessage(const std::string& deviceName);
std::string testSent(size_t contacts);
std::string pauseSet(std::optional<int64_t> untilUtc, Millis duration, int tz);
std::string resumed(Millis untilPreAlert);
std::string notPaused();

// --- Ответы на изменение настроек ---
std::string timeoutSet(int hours);
std::string graceSet(int minutes);
std::string motionSet(bool on);
std::string contactSaved(const Contact& c, bool added);
std::string contactDeleted(const Contact& c);
std::string callSet(bool on);
std::string soundSet(bool on);
std::string heartbeatSet(int days);
std::string nameSet(const std::string& name);
std::string settingsWriteFailed();
std::string stateWriteWarning();

// --- Ошибки команд (все содержат подсказку HELP) ---
std::string unknownCommand();
std::string adminOnly();
std::string badTimeout();
std::string badGrace();
std::string badOnOff();
std::string badHeartbeat();
std::string badName();
std::string badPhone();
std::string badPause();
std::string contactLimit();
std::string contactNotFound();
std::string lastAdmin();
std::string needAdminFirst();

// --- Здоровье прибора ---
std::string boot(const std::string& deviceName, ResetReason reason, const StatusInfo& s);
std::string powerLost(const std::string& deviceName, int battery);
std::string powerRestored(const std::string& deviceName, int battery);
std::string batteryLow(const std::string& deviceName, int battery);
std::string batteryCritical(const std::string& deviceName, int battery);
std::string heartbeat(const std::string& deviceName, const StatusInfo& s);

// --- Консоль ---
std::string consoleUnconfigured();
std::string consoleIgnoredSms(const std::string& sender);

}  // namespace alarmcore::msg
