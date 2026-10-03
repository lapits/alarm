#pragma once

// Политика тревоги: рассылка, повторы с растущими паузами, подтверждение, отбой, дозвон.

#include <string>

#include "alarm/calls.h"
#include "alarm/commands.h"
#include "alarm/messages.h"
#include "alarm/outbox.h"
#include "alarm/ports.h"
#include "alarm/settings.h"
#include "alarm/state.h"
#include "alarm/types.h"

namespace alarmcore {

// Что политике тревоги нужно знать о приборе в момент рассылки.
class AlertContext {
public:
    virtual ~AlertContext() = default;
    virtual msg::AlertInfo alertInfo(AlertType type) const = 0;
};

class Alerts {
public:
    Alerts(const Settings& settings, Outbox& outbox, SmsGateway& gateway, const AlertContext& ctx);

    // Пауза перед следующей рассылкой, когда уже отправлено rounds рассылок:
    // 1 мин, 10 мин, 1 ч, 3 ч, 6 ч, далее каждые 12 ч.
    static Millis intervalAfter(int rounds);

    // Поднять тревогу. SOS перекрывает тревогу неактивности; повторный подъём того же типа ничего не делает.
    void raise(AlertType type, Millis now);

    // Засчитана активность: тревога неактивности снимается с рассылкой отбоя.
    void onActivity(const std::string& clearText);

    // Ответ OK от контакта или из консоли. Возвращает текст ответа отправителю.
    std::string acknowledge(const CommandSource& src);

    void tick(Millis now);

    // Восстановление после перезапуска: неподтверждённая тревога будет разослана заново.
    void restore(const PersistedState& s, Millis now);
    void fillState(PersistedState& s) const;

    // Состояние изменилось с прошлого вызова (нужно сохранить).
    bool consumeChanged() {
        bool c = changed_;
        changed_ = false;
        return c;
    }

    bool active() const { return active_; }
    AlertType type() const { return type_; }
    bool acked() const { return acked_; }
    int rounds() const { return rounds_; }
    bool calling() const { return calls_.active(); }

private:
    void sendRound(Millis now);

    const Settings& settings_;
    Outbox& outbox_;
    SmsGateway& gateway_;
    const AlertContext& ctx_;
    CallSequencer calls_;

    bool active_ = false;
    AlertType type_ = AlertType::Inactivity;
    bool acked_ = false;
    std::string ackedBy_;
    int rounds_ = 0;
    Millis nextRound_ = 0;
    bool callPending_ = false;
    bool changed_ = false;
};

}  // namespace alarmcore
