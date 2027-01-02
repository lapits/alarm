#pragma once

#include <deque>
#include "alarm/device.h"
#include "pcf8574.h"

// The same bench runs in native tests without Arduino, modem or networking libraries.
namespace alarmbench {
using namespace alarmcore;
std::string jsonQuote(const std::string& text);

class BenchClock final : public Clock {
public:
    Millis monoMs() const override { return now_; }
    std::optional<int64_t> utcSeconds() const override { return std::nullopt; }
    int tzOffsetMinutes() const override { return 0; }
    void advance(Millis ms) { if (ms > 0) now_ += ms; }
private:
    Millis now_ = 0;
};

class UsbGateway final : public SmsGateway {
public:
    explicit UsbGateway(Console& output) : out_(output) {}
    bool networkRegistered() override { return online_; }
    int signalPercent() override { return -1; }  // no physical signal measurement
    SmsResult startSms(const std::string& to, const std::string& text) override;
    SmsResult pollSms() override { return SmsResult::Unknown; }  // USB always completes immediately
    void cancelSms() override {}
    bool receiveSms(IncomingSms& out) override;
    bool dial(const std::string& to) override;
    CallStatus callStatus() override { return call_; }
    void hangup() override;
    bool inject(const std::string& sender, const std::string& text);
    void setOnline(bool online);
    bool answer();
    bool gui = false;
    bool inboxEmpty() const { return inbox_.empty(); }
    std::string forwardId;
    Device::TimerSource timer;
private:
    Console& out_;
    std::deque<IncomingSms> inbox_;
    bool online_ = true;
    CallStatus call_ = CallStatus::Idle;
};

class BenchInputs final : public Inputs {
public:
    explicit BenchInputs(const Clock& clock) : clock_(clock) {}
    bool okButtonPressed() override { return clock_.monoMs() < okUntil; }
    bool sosButtonPressed() override { return clock_.monoMs() < sosUntil; }
    bool motionDetected() override { return clock_.monoMs() < motionUntil; }
    Millis okUntil = 0, sosUntil = 0, motionUntil = 0;
private:
    const Clock& clock_;
};

class LogIndicator final : public Indicator {
public:
    LogIndicator(Console& out, Pcf8574* panel) : out_(out), panel_(panel) {}
    void setLed(LedPattern pattern) override;
    void setBuzzer(BuzzerPattern pattern) override;
    void beep(Beep kind) override;
    LedPattern led() const { return led_; }
    BuzzerPattern buzzer() const { return buzzer_; }
private:
    Console& out_;
    Pcf8574* panel_;
    LedPattern led_ = LedPattern::Off;
    BuzzerPattern buzzer_ = BuzzerPattern::Off;
};

class UsbPower final : public PowerMonitor {
public:
    bool externalPower() override { return true; } // bench assumption, not a measurement
    int batteryPercent() override { return -1; }
};

class Bench {
public:
    static constexpr size_t kMaxLine = 512;
    Bench(Storage& storage, Console& output, Pcf8574* panel = nullptr);
    void begin(ResetReason reason = ResetReason::PowerOn);
    void tick(Millis elapsedMs);
    void accept(char byte); // Accept CR, LF and CRLF. Discard overlong lines in full.
    void command(const std::string& line);
    // Advance time in small steps on each loop() to service USB and the watchdog.
    void pump();
    void snapshot();
    bool busy() const { return remaining_ > 0; }
    const Device& device() const { return device_; }
    Millis now() const { return clock_.monoMs(); }
private:
    Console& out_;
    BenchClock clock_;
    UsbGateway gateway_;
    BenchInputs inputs_;
    Pcf8574* panel_;
    LogIndicator indicator_;
    UsbPower power_;
    Device device_;
    Millis remaining_ = 0;
    std::string line_;
    bool overflow_ = false;
    DeviceState state_ = DeviceState::Unconfigured;
    bool presence_ = false;
    Millis nextMotion_ = 0;
    Millis realMs_ = 0;
    Millis nextCheckpoint_ = Device::kPersistInterval;
    bool canArm();
    void advance(Millis elapsedMs);
    void report();
};
} // namespace alarmbench
