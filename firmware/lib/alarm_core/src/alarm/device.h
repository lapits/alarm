#pragma once

// Прибор целиком: связывает настройки, команды, наблюдение, тревоги и здоровье.
// Не блокируется: HAL вызывает tick() в основном цикле как можно чаще.

#include <string>

#include "alarm/commands.h"
#include "alarm/outbox.h"
#include "alarm/ports.h"
#include "alarm/settings.h"
#include "alarm/types.h"

namespace alarmcore {

class Device : private CommandHost {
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

    explicit Device(const Ports& ports);

    // Загрузить настройки и состояние, сообщить о включении.
    void begin(ResetReason reason);

    // Один шаг основного цикла.
    void tick();

    // Строка из USB-консоли; возвращает ответ.
    std::string consoleCommand(const std::string& line);

    const Settings& settings() const { return settings_; }
    DeviceState state() const;

private:
    // CommandHost
    std::string statusReply() override;
    std::string acknowledge(const CommandSource& src) override;
    std::string sendTest() override;
    std::string pause(Millis duration) override;
    std::string resume() override;
    void settingsChanged() override;

    void handleIncomingSms();
    void updateIndicator();
    void sendToAll(const std::string& text, MsgKind kind);
    void sendToAdmins(const std::string& text, MsgKind kind);

    Ports p_;
    Settings settings_;
    CommandProcessor commands_;
    Outbox outbox_;
};

}  // namespace alarmcore
