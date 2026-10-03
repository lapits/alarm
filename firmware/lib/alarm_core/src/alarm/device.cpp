#include "alarm/device.h"

#include "alarm/indication.h"

namespace alarmcore {

Device::Device(const Ports& ports)
    : p_(ports), commands_(settings_, *this), alerts_(settings_, outbox_, ports.gateway, *this) {}

void Device::begin(ResetReason reason) {
    Millis now = p_.clock.monoMs();
    syncWallClock(now);
    settings_ = loadSettings(p_.storage);
    monitor_.setLimits(settings_.timeoutMs(), settings_.graceMs());
    monitor_.start(now);  // пока время неизвестно — полный порог с момента включения
    monitoringActive_ = settings_.configured();

    saved_ = loadState(p_.storage);
    restorePending_ = saved_.referenceUtc || saved_.activityUtc || saved_.pauseEndUtc;
    health_.setLastHeartbeatDay(saved_.lastHeartbeatDay);
    if (settings_.configured()) {
        alerts_.restore(saved_, now);
        if (alerts_.active() && alerts_.type() == AlertType::Inactivity) monitor_.markTimedOut();
        sendToAdmins(msg::boot(settings_.deviceName, reason, statusInfo()), MsgKind::Service);
    } else {
        p_.console.print(msg::consoleUnconfigured());
    }
    updateIndicator();
}

void Device::tick() {
    Millis now = p_.clock.monoMs();
    syncWallClock(now);
    if (restorePending_) tryRestore(now);

    pollInputs(now);
    handleIncomingSms();

    if (settings_.configured()) handleMonitorEvent(monitor_.tick(now), now);

    alerts_.tick(now);
    if (settings_.configured()) tickHealth(now);
    if (!alerts_.calling()) outbox_.process(now, p_.gateway);  // во время звонка модем занят
    if (alerts_.consumeChanged()) persist(true);

    if (persistDirty_ && now - lastPersist_ >= kPersistInterval) writeState(now);
    updateIndicator();
}

std::string Device::consoleCommand(const std::string& line) {
    std::string reply = commands_.handleConsole(line);
    updateIndicator();
    return reply;
}

DeviceState Device::state() const {
    if (!settings_.configured()) return DeviceState::Unconfigured;
    if (alerts_.active())
        return alerts_.type() == AlertType::Sos ? DeviceState::AlertSos : DeviceState::AlertInactivity;
    switch (monitor_.phase()) {
        case MonitorPhase::Paused:
            return DeviceState::Paused;
        case MonitorPhase::PreAlert:
            return DeviceState::PreAlert;
        case MonitorPhase::Monitoring:
        case MonitorPhase::TimedOut:
            break;
    }
    return DeviceState::Monitoring;
}

// --- Входы и наблюдение ---

void Device::pollInputs(Millis now) {
    if (okButton_.update(p_.inputs.okButtonPressed(), now)) onOkPress(now);
    if (sosButton_.update(p_.inputs.sosButtonPressed(), now)) onSos(now);
    if (motion_.update(p_.inputs.motionDetected(), now)) onMotion(now);
}

void Device::onSos(Millis now) {
    p_.indicator.beep(Beep::SosConfirm);
    if (!settings_.configured()) return;
    alerts_.raise(AlertType::Sos, now);  // работает и на паузе
}

void Device::onOkPress(Millis now) {
    p_.indicator.beep(Beep::Click);
    if (!settings_.configured()) return;
    touchedSinceBoot_ = true;
    // Нажатие снимает паузу в любом режиме; активностью оно считается, только если кнопка — источник.
    if (monitor_.resume(now)) persist(true);
    if (settings_.mode != ActivityMode::Pir) registerActivity(now);
}

void Device::onMotion(Millis now) {
    if (!settings_.configured() || settings_.mode == ActivityMode::Button) return;
    registerActivity(now);
}

void Device::registerActivity(Millis now) {
    if (monitor_.phase() == MonitorPhase::Paused) return;
    touchedSinceBoot_ = true;
    lastActivity_ = now;
    handleMonitorEvent(monitor_.activity(now), now);
    alerts_.onActivity(msg::alertClear(settings_.deviceName, utcAt(now), p_.clock.tzOffsetMinutes()));
    persist(false);
}

void Device::handleMonitorEvent(MonitorEvent ev, Millis now) {
    switch (ev) {
        case MonitorEvent::PauseEnded:
            persist(true);
            break;
        case MonitorEvent::InactivityTimeout:
            alerts_.raise(AlertType::Inactivity, now);
            break;
        case MonitorEvent::None:
        case MonitorEvent::PreAlertStarted:
        case MonitorEvent::PreAlertCancelled:
            break;
    }
}

void Device::tickHealth(Millis now) {
    const bool external = p_.power.externalPower();
    const int battery = p_.power.batteryPercent();
    const std::string& name = settings_.deviceName;
    for (auto ev : health_.tickPower(now, external, battery)) {
        switch (ev) {
            case HealthMonitor::Event::PowerLost:
                sendToAdmins(msg::powerLost(name, battery), MsgKind::Service);
                break;
            case HealthMonitor::Event::PowerRestored:
                sendToAdmins(msg::powerRestored(name, battery), MsgKind::Service);
                break;
            case HealthMonitor::Event::BatteryLow:
                sendToAdmins(msg::batteryLow(name, battery), MsgKind::Service);
                break;
            case HealthMonitor::Event::BatteryCritical:
                sendToAdmins(msg::batteryCritical(name, battery), MsgKind::Service);
                break;
        }
    }
    if (auto utc = utcAt(now)) {
        if (health_.heartbeatDue(*utc, p_.clock.tzOffsetMinutes(), settings_.heartbeatDays))
            sendToAdmins(msg::heartbeat(name, statusInfo()), MsgKind::Service);
    }
    if (health_.consumeChanged()) persist(true);
}

msg::AlertInfo Device::alertInfo(AlertType type) const {
    Millis now = p_.clock.monoMs();
    msg::AlertInfo a;
    a.type = type;
    a.deviceName = settings_.deviceName;
    a.tz = p_.clock.tzOffsetMinutes();
    Millis last = lastActivity_.value_or(monitor_.reference());
    a.sinceActivity = now - last;
    if (lastActivity_) a.lastActivityUtc = utcAt(*lastActivity_);
    a.power.external = p_.power.externalPower();
    a.power.battery = p_.power.batteryPercent();
    return a;
}

// --- Сохранение и восстановление ---

void Device::syncWallClock(Millis now) {
    auto utc = p_.clock.utcSeconds();
    if (!utc) return;
    Millis candidate = *utc * 1000 - now;
    // Секундная точность часов сети даёт дрожание до секунды — его не считаем сдвигом.
    if (!wallOffset_ || candidate - *wallOffset_ > 2 * kSecond || *wallOffset_ - candidate > 2 * kSecond)
        wallOffset_ = candidate;
}

std::optional<int64_t> Device::utcAt(Millis mono) const {
    if (!wallOffset_) return std::nullopt;
    Millis wall = mono + *wallOffset_;
    return wall >= 0 ? wall / 1000 : -((-wall + 999) / 1000);
}

Millis Device::monoAt(int64_t utc) const { return utc * 1000 - wallOffset_.value_or(0); }

void Device::tryRestore(Millis now) {
    if (!wallOffset_) return;  // ждём, пока сеть сообщит время
    restorePending_ = false;
    if (touchedSinceBoot_ || !settings_.configured()) return;  // свежие данные важнее сохранённых

    if (saved_.activityUtc) lastActivity_ = monoAt(*saved_.activityUtc);

    if (saved_.pauseEndUtc && monoAt(*saved_.pauseEndUtc) > now) {
        monitor_.pause(now, monoAt(*saved_.pauseEndUtc) - now);
        return;
    }
    std::optional<int64_t> ref = saved_.referenceUtc;
    // Пауза закончилась, пока прибор был выключен: отсчёт от её конца.
    if (saved_.pauseEndUtc && (!ref || *saved_.pauseEndUtc > *ref)) ref = saved_.pauseEndUtc;
    if (ref) monitor_.restoreReference(monoAt(*ref));
}

void Device::persist(bool force) {
    Millis now = p_.clock.monoMs();
    if (!force && everPersisted_ && now - lastPersist_ < kPersistInterval) {
        persistDirty_ = true;
        return;
    }
    writeState(now);
}

void Device::writeState(Millis now) {
    PersistedState s = saved_;
    if (wallOffset_) {
        // Без настенного времени моменты не пересчитать — остаются прежние (более ранние) значения.
        s.referenceUtc = utcAt(monitor_.reference());
        if (lastActivity_) s.activityUtc = utcAt(*lastActivity_);
        s.pauseEndUtc = monitor_.phase() == MonitorPhase::Paused ? utcAt(monitor_.pauseEnd()) : std::nullopt;
    }
    alerts_.fillState(s);
    s.lastHeartbeatDay = health_.lastHeartbeatDay();
    saveState(p_.storage, s);
    saved_ = s;
    everPersisted_ = true;
    persistDirty_ = false;
    lastPersist_ = now;
}

// --- SMS и индикация ---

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
    DeviceState st = state();
    bool low = HealthMonitor::lowBattery(p_.power.externalPower(), p_.power.batteryPercent());
    p_.indicator.setLed(ledFor(st, p_.gateway.networkRegistered(), low));
    p_.indicator.setBuzzer(buzzerFor(st, alerts_.acked(), settings_.alertSound));
}

msg::StatusInfo Device::statusInfo() const {
    Millis now = p_.clock.monoMs();
    msg::StatusInfo s;
    s.deviceName = settings_.deviceName;
    s.state = state();
    s.alertAcked = alerts_.acked();
    s.tz = p_.clock.tzOffsetMinutes();
    Millis last = lastActivity_.value_or(monitor_.reference());
    s.sinceActivity = now - last;
    if (lastActivity_) s.lastActivityUtc = utcAt(*lastActivity_);
    if (s.state == DeviceState::Monitoring && monitor_.phase() == MonitorPhase::Monitoring)
        s.untilPreAlert = monitor_.untilPreAlert(now);
    if (s.state == DeviceState::Paused) {
        s.pauseRemaining = monitor_.pauseEnd() - now;
        s.pauseUntilUtc = utcAt(monitor_.pauseEnd());
    }
    s.power.external = p_.power.externalPower();
    s.power.battery = p_.power.batteryPercent();
    s.signal = p_.gateway.signalPercent();
    s.mode = settings_.mode;
    return s;
}

void Device::sendToAll(const std::string& text, MsgKind kind) {
    for (const auto& c : settings_.contacts) outbox_.push(c.phone, text, kind);
}

void Device::sendToAdmins(const std::string& text, MsgKind kind) {
    for (const auto& c : settings_.contacts)
        if (c.admin) outbox_.push(c.phone, text, kind);
}

// --- CommandHost ---

std::string Device::statusReply() { return msg::status(statusInfo()); }

std::string Device::acknowledge(const CommandSource& src) {
    std::string reply = alerts_.acknowledge(src);
    // SOS снят подтверждением: прибор возвращается к наблюдению с полного порога,
    // даже если до SOS успел истечь льготный период (иначе новых тревог неактивности не будет).
    if (!alerts_.active() && monitor_.phase() == MonitorPhase::TimedOut) {
        monitor_.start(p_.clock.monoMs());
        persist(true);
    }
    return reply;
}

std::string Device::sendTest() {
    sendToAll(msg::testMessage(settings_.deviceName), MsgKind::Test);
    return msg::testSent(settings_.contacts.size());
}

std::string Device::pause(Millis duration) {
    Millis now = p_.clock.monoMs();
    touchedSinceBoot_ = true;
    monitor_.pause(now, duration);
    persist(true);
    return msg::pauseSet(utcAt(now + duration), duration, p_.clock.tzOffsetMinutes());
}

std::string Device::resume() {
    Millis now = p_.clock.monoMs();
    if (!monitor_.resume(now)) return msg::notPaused();
    touchedSinceBoot_ = true;
    persist(true);
    return msg::resumed(monitor_.untilPreAlert(now));
}

void Device::settingsChanged() {
    saveSettings(p_.storage, settings_);
    monitor_.setLimits(settings_.timeoutMs(), settings_.graceMs());
    // Первый администратор добавлен: наблюдение начинается с полного порога.
    if (settings_.configured() && !monitoringActive_) {
        Millis now = p_.clock.monoMs();
        monitoringActive_ = true;
        monitor_.start(now);
        touchedSinceBoot_ = true;
        persist(true);
    }
}

}  // namespace alarmcore
