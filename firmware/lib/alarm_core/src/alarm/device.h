#pragma once

// Прибор целиком: связывает настройки, команды, наблюдение, тревоги и здоровье.
// Не блокируется: HAL вызывает tick() в основном цикле как можно чаще.

#include <optional>
#include <string>

#include "alarm/alerts.h"
#include "alarm/commands.h"
#include "alarm/health.h"
#include "alarm/inputs.h"
#include "alarm/messages.h"
#include "alarm/monitor.h"
#include "alarm/outbox.h"
#include "alarm/ports.h"
#include "alarm/settings.h"
#include "alarm/state.h"
#include "alarm/types.h"

namespace alarmcore {

class Device : private CommandHost, private AlertContext {
public:
    struct TimerSource {
        std::optional<Millis> hostUtcMs;
        bool accelerated = false;
    };

    struct Ports {
        Clock& clock;
        Storage& storage;
        SmsGateway& gateway;
        Inputs& inputs;
        Indicator& indicator;
        PowerMonitor& power;
        Console& console;
        TimerSource* timer = nullptr;
    };

    // Время последней активности пишется в память не чаще этого интервала.
    static constexpr Millis kPersistInterval = 10 * kMinute;

    explicit Device(const Ports& ports);

    // Загрузить настройки и состояние, сообщить о включении.
    void begin(ResetReason reason);

    // Один шаг основного цикла.
    void tick();

    // Строка из USB-консоли; возвращает ответ.
    std::string consoleCommand(const std::string& line);

    const Settings& settings() const { return settings_; }
    DeviceState state() const;
    MonitorPhase monitorPhase() const { return monitor_.phase(); }
    const Alerts& alerts() const { return alerts_; }
    msg::StatusInfo snapshot() const { return statusInfo(); }
    Millis preAlertRemaining() const { return monitor_.untilAlarm(p_.clock.monoMs()); }
    bool hasQueuedSms() const { return outbox_.size() != 0; }
    void checkpoint();
    void syncTimer(Millis hostUtcMs);

private:
    // CommandHost
    std::string statusReply() override;
    std::string acknowledge(const CommandSource& src) override;
    std::string sendTest() override;
    std::string pause(Millis duration) override;
    std::string resume() override;
    bool applySettings(const Settings& next) override;

    // AlertContext
    msg::AlertInfo alertInfo(AlertType type) const override;

    // Входы и наблюдение
    void pollInputs(Millis now);
    void onOkPress(Millis now);
    void onSos(Millis now);
    void registerActivity(Millis now, bool immediate = false);
    void handleMonitorEvent(MonitorEvent ev, Millis now);
    void tickHealth(Millis now);

    // Сохранение и восстановление состояния
    void tryRestore(Millis now);
    void restoreTimer(const TimerCheckpoint& timer, Millis age);
    void persist(bool force);
    void writeState(Millis now);
    std::string stateReply(const std::string& reply) const;
    // Перевод между монотонным и настенным временем через запомненное смещение.
    void syncWallClock(Millis now);
    std::optional<int64_t> utcAt(Millis mono) const;
    Millis monoAt(int64_t utc) const;

    void handleIncomingSms();
    void updateIndicator();
    msg::StatusInfo statusInfo() const;
    void sendToAll(const std::string& text, MsgKind kind);
    void sendToAdmins(const std::string& text, MsgKind kind);

    Ports p_;
    Settings settings_;
    CommandProcessor commands_;
    Outbox outbox_;
    Alerts alerts_;

    OkButton okButton_;
    SosButton sosButton_;
    MotionDetector motion_;
    bool waitForPirLow_ = false;
    ActivityMonitor monitor_;
    HealthMonitor health_;

    std::optional<Millis> lastActivity_;  // последняя засчитанная активность (для сообщений)
    std::optional<Millis> wallOffset_;    // настенное время (мс UTC) минус монотонное

    bool monitoringActive_ = false;  // наблюдение идёт (прибор настроен)

    PersistedState saved_;
    std::optional<TimerCheckpoint> bootTimer_;
    bool restorePending_ = false;
    bool touchedSinceBoot_ = false;  // после включения уже была активность или команда паузы
    std::optional<Millis> nextPersist_;
    Millis retryDelay_ = 0;
    Millis lastPersist_ = -kPersistInterval;
};

}  // namespace alarmcore
