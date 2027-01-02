#pragma once

// Debounce buttons, time the SOS hold and confirm motion.
// Poll all inputs with update() on each tick().

#include "alarm/ports.h"

namespace alarmcore {

// The raw level must persist for stableMs before the state changes.
class Debouncer {
public:
    explicit Debouncer(Millis stableMs) : stableMs_(stableMs) {}

    // True when the debounced state has just changed.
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

// The check-in button fires on the debounced press.
class OkButton {
public:
    static constexpr Millis kDebounce = 30;

    bool update(bool raw, Millis now) { return deb_.update(raw, now) && deb_.pressed(); }

private:
    Debouncer deb_{kDebounce};
};

// SOS fires once after a continuous hold of at least kHold.
class SosButton {
public:
    static constexpr Millis kDebounce = 30;
    static constexpr Millis kHold = 2 * kSecond;

    bool update(bool raw, Millis now) {
        if (deb_.update(raw, now)) {
            if (deb_.pressed()) {
                // Time the hold from the physical press, before debouncing.
                pressedAt_ = deb_.rawSince();
                fired_ = false;
            }
        }
        // Exclude the 30 ms release debounce interval from the hold time.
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

// Count motion as activity only when two rising edges occur
// within the confirmation window.
class MotionDetector {
public:
    static constexpr Millis kDebounce = 50;
    static constexpr Millis kWindow = 2 * kMinute;

    // True on the update that confirms motion.
    bool update(bool raw, Millis now) {
        if (!deb_.update(raw, now) || !deb_.pressed()) return false;  // use only the rising edge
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
