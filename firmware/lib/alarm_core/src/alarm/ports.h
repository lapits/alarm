#pragma once

// Interfaces between the device core and its environment.
// ESP32 and modem adapters belong in src/hal (stage 2).
// Native test doubles live in test/support.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace alarmcore {

// Monotonic milliseconds since power-on.
// Signed so restored timestamps can refer to events before startup.
using Millis = int64_t;

constexpr Millis kSecond = 1000;
constexpr Millis kMinute = 60 * kSecond;
constexpr Millis kHour = 60 * kMinute;
constexpr Millis kDay = 24 * kHour;

class Clock {
public:
    virtual ~Clock() = default;
    // Monotonic clock, independent of wall time adjustments.
    virtual Millis monoMs() const = 0;
    // UTC wall time in Unix seconds. Unavailable until the network supplies the time.
    virtual std::optional<int64_t> utcSeconds() const = 0;
    // Local UTC offset in minutes from the network.
    virtual int tzOffsetMinutes() const = 0;
};

// Nonvolatile key-value storage for byte arrays.
class Storage {
public:
    virtual ~Storage() = default;
    virtual bool load(const std::string& key, std::vector<uint8_t>& out) = 0;
    virtual bool save(const std::string& key, const std::vector<uint8_t>& data) = 0;
};

struct IncomingSms {
    std::string sender;  // sender number as supplied by the network
    std::string text;    // UTF-8
};

enum class CallStatus {
    Idle,      // no call
    Dialing,   // dialing
    Ringing,   // ringing at the recipient
    Answered,  // answered
    Ended,     // call ended (hang-up, busy, no answer or error)
};

enum class SmsResult {
    Pending,   // operation in progress
    Accepted,  // gateway accepted the message, delivery unconfirmed
    Failed,    // definitely rejected, safe to retry
    Unknown,   // retrying may create a duplicate
};

// All methods return without waiting for the network.
class SmsGateway {
public:
    virtual ~SmsGateway() = default;
    virtual bool networkRegistered() = 0;
    // Signal strength from 0 to 100 percent, or -1 if unknown.
    virtual int signalPercent() = 0;
    // One operation at a time. While pending, the gateway keeps its own copy of the data.
    virtual SmsResult startSms(const std::string& to, const std::string& text) = 0;
    virtual SmsResult pollSms() = 0;
    // Release the operation. A late response must never be assigned to the next send.
    virtual void cancelSms() = 0;
    // Read one incoming SMS if available.
    virtual bool receiveSms(IncomingSms& out) = 0;
    virtual bool dial(const std::string& to) = 0;
    virtual CallStatus callStatus() = 0;
    virtual void hangup() = 0;
};

// Raw input levels. The core debounces buttons and confirms motion.
class Inputs {
public:
    virtual ~Inputs() = default;
    // On disconnect, both the level and continuity of a previous press become unknown.
    virtual bool valid() const { return true; }
    // Only a fresh reading can confirm a hold. Reusing a previous sample cannot.
    virtual bool fresh() const { return true; }
    virtual bool okButtonPressed() = 0;
    virtual bool sosButtonPressed() = 0;
    virtual bool motionDetected() = 0;
};

enum class LedPattern {
    Off,
    Normal,        // normal
    NoNetwork,     // no cellular service
    Unconfigured,  // unconfigured (no administrator)
    PreAlert,      // reminder
    AlertActive,   // active alert with rapid bright flashes
    LowBattery,    // low battery
};

enum class BuzzerPattern {
    Off,
    PreAlert,       // intermittent tone during the grace period
    AlertReminder,  // short burst once a minute until acknowledgment
};

enum class Beep {
    Click,       // check-in confirmation
    SosConfirm,  // SOS activation confirmation
};

class Indicator {
public:
    virtual ~Indicator() = default;
    virtual void setLed(LedPattern pattern) = 0;
    virtual void setBuzzer(BuzzerPattern pattern) = 0;
    virtual void beep(Beep kind) = 0;
};

class PowerMonitor {
public:
    virtual ~PowerMonitor() = default;
    // External power available (5 V USB charger).
    virtual bool externalPower() = 0;
    // Battery charge from 0 to 100 percent, or -1 if unknown.
    virtual int batteryPercent() = 0;
};

// USB console for core diagnostics.
class Console {
public:
    virtual ~Console() = default;
    virtual void print(const std::string& line) = 0;
};

enum class ResetReason {
    PowerOn,   // power-on
    Watchdog,  // watchdog
    Software,  // software reset
    Other,     // other cause (brownout or fault)
};

}  // namespace alarmcore
