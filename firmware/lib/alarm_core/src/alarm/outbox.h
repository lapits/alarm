#pragma once

// Очередь исходящих SMS с приоритетами и повторными попытками.

#include <cstdint>
#include <optional>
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
    static constexpr Millis kSendTimeout = 30 * kSecond;

    void push(const std::string& to, const std::string& text, MsgKind kind);

    // Убрать ещё не отправленные сообщения этого вида (например, устаревший раунд тревоги).
    void drop(MsgKind kind);
    bool hasPending(MsgKind kind) const;
    size_t size() const { return items_.size(); }

    // За один tick запускаем или опрашиваем одну отправку.
    bool sending() const { return inFlight_.has_value(); }
    std::optional<SmsResult> process(Millis now, SmsGateway& gateway);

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
    std::optional<uint32_t> inFlight_;  // seq не зависит от перемещения элементов вектора
    Millis startedAt_ = 0;
    uint32_t nextSeq_ = 0;
};

}  // namespace alarmcore
