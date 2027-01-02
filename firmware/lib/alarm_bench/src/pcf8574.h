#pragma once

#include "alarm/ports.h"

namespace alarmbench {

// The PCF8574 has no addressable registers. Each transaction transfers a single byte.
class ByteBus {
public:
    virtual ~ByteBus() = default;
    virtual bool writeByte(uint8_t address, uint8_t value) = 0;
    virtual bool readByte(uint8_t address, uint8_t& value) = 0;
};

class Pcf8574 final : public alarmcore::Inputs {
public:
    using Millis = alarmcore::Millis;
    static constexpr Millis kPoll = 10;
    static constexpr Millis kRetry = 1000;
    static constexpr Millis kWarmup = 30 * alarmcore::kSecond;

    Pcf8574(ByteBus& bus, uint8_t address, alarmcore::Console& out)
        : bus_(bus), address_(address), out_(out) {}

    // All inputs share one snapshot. The clock always runs in real time.
    void poll(Millis now);
    bool valid() const override { return online_; }
    bool fresh() const override { return fresh_; }
    bool okButtonPressed() override { return online_ && (armed_ & kOk) && !(sample_ & kOk); }
    bool sosButtonPressed() override { return online_ && (armed_ & kSos) && !(sample_ & kSos); }
    bool motionDetected() override { return pirReady() && (sample_ & kPir); }
    bool pirReady() const { return online_ && (armed_ & kPir); }
    uint8_t address() const { return address_; }
    uint8_t sample() const { return sample_; }
    uint32_t okCount() const { return okCount_; }
    uint32_t sosCount() const { return sosCount_; }
    uint32_t pirCount() const { return pirCount_; }
    void beep(alarmcore::Beep kind);
    void render(alarmcore::LedPattern led, alarmcore::BuzzerPattern sound);

private:
    static constexpr uint8_t kOk = 1 << 0, kSos = 1 << 1, kPir = 1 << 2;
    static constexpr uint8_t kGreen = 1 << 3, kRed = 1 << 4, kBuzzer = 1 << 5;
    static constexpr uint8_t kInputs = kOk | kSos | kPir;
    void fault();

    ByteBus& bus_;
    const uint8_t address_;
    alarmcore::Console& out_;
    bool online_ = false;
    bool fresh_ = false;
    bool reportedFault_ = false;
    uint32_t okCount_ = 0, sosCount_ = 0, pirCount_ = 0;
    uint8_t sample_ = 0xff, latch_ = 0xff, armed_ = 0;
    Millis now_ = 0, nextPoll_ = 0, pirStart_ = 0;
    Millis ledStart_ = 0, soundStart_ = 0;
    Millis clickStart_ = -1000, sosStart_ = -1000, motionStart_ = -1000;
    alarmcore::LedPattern led_ = alarmcore::LedPattern::Off;
    alarmcore::BuzzerPattern sound_ = alarmcore::BuzzerPattern::Off;
};
} // namespace alarmbench
