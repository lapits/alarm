#pragma once

// Integrates settings, commands, monitoring, alerts and device health.
// Nonblocking. The hardware layer calls tick() as often as possible in its main loop.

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
    struct Ports {
        Clock& clock;
        Storage& storage;
        SmsGateway& gateway;
        Inputs& inputs;
        Indicator& indicator;
        PowerMonitor& power;
        Console& console;
    };

    // Minimum time between writes of the last activity timestamp.
    static constexpr Millis kPersistInterval = 10 * kMinute;

    explicit Device(const Ports& ports);

    // Load settings and state and announce startup.
    void begin(ResetReason reason);

    // Run one step of the main loop.
    void tick();

    // Process a USB console line and return the reply.
    std::string consoleCommand(const std::string& line);

    const Settings& settings() const { return settings_; }
    DeviceState state() const;
    MonitorPhase monitorPhase() const { return monitor_.phase(); }
    const Alerts& alerts() const { return alerts_; }

private:
    // CommandHost
    std::string statusReply() override;
    std::string acknowledge(const CommandSource& src) override;
    std::string sendTest() override;
    std::string pause(Millis duration) override;
    std::string resume() override;
    void settingsChanged() override;

    // AlertContext
    msg::AlertInfo alertInfo(AlertType type) const override;

    // Inputs and monitoring
    void pollInputs(Millis now);
    void onOkPress(Millis now);
    void onSos(Millis now);
    void onMotion(Millis now);
    void registerActivity(Millis now);
    void handleMonitorEvent(MonitorEvent ev, Millis now);
    void tickHealth(Millis now);

    // Saving and restoring state
    void tryRestore(Millis now);
    void persist(bool force);
    void writeState(Millis now);
    // Use the stored offset to convert between monotonic and wall time.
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
    ActivityMonitor monitor_;
    HealthMonitor health_;

    std::optional<Millis> lastActivity_;  // last confirmed activity for messages
    std::optional<Millis> wallOffset_;    // wall time (UTC ms) minus monotonic time

    bool monitoringActive_ = false;  // monitoring active (device configured)

    PersistedState saved_;
    bool restorePending_ = false;
    bool touchedSinceBoot_ = false;  // activity or a pause command since startup
    bool everPersisted_ = false;
    bool persistDirty_ = false;
    Millis lastPersist_ = 0;
};

}  // namespace alarmcore
