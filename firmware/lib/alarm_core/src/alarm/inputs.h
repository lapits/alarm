#pragma once

// Обработка входов: подавление дребезга кнопок, удержание SOS, подтверждение движения.
// Все классы работают по опросу: update() вызывается на каждом tick().

#include "alarm/ports.h"

namespace alarmcore {

// Состояние меняется, только если сырой уровень продержался stableMs.
class Debouncer {
public:
    explicit Debouncer(Millis stableMs) : stableMs_(stableMs) {}

    // true — устоявшееся состояние только что изменилось.
    bool update(bool raw, Millis now) {
        if (raw != lastRaw_) {
            lastRaw_ = raw;
            rawSince_ = now;
        }
        if (raw != stable_ && now - rawSince_ >= stableMs_) {
            stable_ = raw;
            return true;
        }
        return false;
    }

    bool pressed() const { return stable_; }
    Millis rawSince() const { return rawSince_; }

private:
    Millis stableMs_;
    bool lastRaw_ = false;
    bool stable_ = false;
    Millis rawSince_ = 0;
};

// Кнопка «Я в порядке»: событие в момент нажатия (после подавления дребезга).
class OkButton {
public:
    static constexpr Millis kDebounce = 30;

    bool update(bool raw, Millis now) { return deb_.update(raw, now) && deb_.pressed(); }

private:
    Debouncer deb_{kDebounce};
};

// Кнопка SOS: событие один раз, когда кнопку продержали нажатой не меньше kHold.
class SosButton {
public:
    static constexpr Millis kDebounce = 30;
    static constexpr Millis kHold = 2 * kSecond;

    bool update(bool raw, Millis now) {
        if (deb_.update(raw, now)) {
            if (deb_.pressed()) {
                // Отсчёт удержания — с момента реального нажатия, до подавления дребезга.
                pressedAt_ = deb_.rawSince();
                fired_ = false;
            }
        }
        // Не досчитывать 30 мс дребезга отпускания как удержание.
        if (raw && deb_.pressed() && !fired_ && now - pressedAt_ >= kHold) {
            fired_ = true;
            return true;
        }
        return false;
    }

private:
    Debouncer deb_{kDebounce};
    Millis pressedAt_ = 0;
    bool fired_ = false;
};

// Датчик движения: активность засчитывается, если между двумя срабатываниями
// (фронтами сигнала) прошло не больше окна подтверждения.
class MotionDetector {
public:
    static constexpr Millis kDebounce = 50;
    static constexpr Millis kWindow = 2 * kMinute;

    // true — движение подтверждено в этот момент.
    bool update(bool raw, Millis now) {
        if (!deb_.update(raw, now) || !deb_.pressed()) return false;  // интересует только фронт
        bool confirmed = hasTrigger_ && now - lastTrigger_ <= kWindow;
        hasTrigger_ = true;
        lastTrigger_ = now;
        return confirmed;
    }

    void reset() { hasTrigger_ = false; }

private:
    Debouncer deb_{kDebounce};
    bool hasTrigger_ = false;
    Millis lastTrigger_ = 0;
};

}  // namespace alarmcore
