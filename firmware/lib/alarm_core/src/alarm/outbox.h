#pragma once

// Очередь исходящих SMS с приоритетами и повторными попытками.

#include <cstdint>
#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

enum class MsgKind : uint8_t {
    AlertRound,  // рассылка тревоги
    AlertClear,  // отбой
    AlertAck,    // «тревога принята» и уведомления об этом
    Reply,       // ответ на команду
    Test,        // тестовое сообщение
    Service,     // включение, питание, heartbeat
};

class Outbox {
public:
    static constexpr size_t kCapacity = 24;
    static constexpr int kMaxRetries = 3;  // после первой неудачи — ещё до 3 попыток
    static constexpr Millis kRetryInterval = kMinute;

    void push(const std::string& to, const std::string& text, MsgKind kind);

    // Убрать ещё не отправленные сообщения этого вида (например, устаревший раунд тревоги).
    void drop(MsgKind kind);
    bool hasPending(MsgKind kind) const;
    size_t size() const { return items_.size(); }

    // Отправить одно сообщение, если есть сеть и подошло время. Вызывается из tick().
    void process(Millis now, SmsGateway& gateway);

private:
    struct Item {
        std::string to;
        std::string text;
        MsgKind kind;
        int priority;
        int failures = 0;
        Millis notBefore = 0;
        uint32_t seq = 0;
    };

    static int priorityOf(MsgKind kind);

    std::vector<Item> items_;
    uint32_t nextSeq_ = 0;
};

}  // namespace alarmcore
