#pragma once

// Фейковые реализации портов ядра для тестов на ПК.
// Всё управляется из теста: время, уровни входов, сеть, входящие SMS, ответы на звонки.

#include <deque>
#include <map>
#include <string>
#include <vector>

#include "alarm/ports.h"

namespace fakes {

using alarmcore::Millis;
using alarmcore::SmsResult;

class FakeClock : public alarmcore::Clock {
public:
    alarmcore::Millis monoMs() const override { return mono_; }

    std::optional<int64_t> utcSeconds() const override {
        if (!utcKnown_) return std::nullopt;
        return utcAtSet_ + (mono_ - monoAtSet_) / 1000;
    }

    int tzOffsetMinutes() const override { return tz_; }

    void advance(Millis ms) { mono_ += ms; }
    void setMono(Millis ms) { mono_ = ms; }

    // Настенное время идёт вместе с монотонным с момента установки.
    void setUtc(int64_t utc) {
        utcKnown_ = true;
        utcAtSet_ = utc;
        monoAtSet_ = mono_;
    }
    void clearUtc() { utcKnown_ = false; }
    void setTz(int minutes) { tz_ = minutes; }

private:
    Millis mono_ = 0;
    bool utcKnown_ = false;
    int64_t utcAtSet_ = 0;
    Millis monoAtSet_ = 0;
    int tz_ = 0;
};

class FakeStorage : public alarmcore::Storage {
public:
    bool load(const std::string& key, std::vector<uint8_t>& out) override {
        auto it = data.find(key);
        if (it == data.end()) return false;
        out = it->second;
        return true;
    }

    bool save(const std::string& key, const std::vector<uint8_t>& value) override {
        ++attempts[key];
        if (failWrites) return false;
        data[key] = value;
        ++saveCount[key];
        return true;
    }

    std::map<std::string, std::vector<uint8_t>> data;
    std::map<std::string, int> saveCount;
    std::map<std::string, int> attempts;
    bool failWrites = false;
};

struct SentSms {
    std::string to;
    std::string text;
};

class FakeGateway : public alarmcore::SmsGateway {
public:
    bool networkRegistered() override { return network; }
    int signalPercent() override { return signal; }

    SmsResult startSms(const std::string& to, const std::string& text) override {
        ++sendAttempts;
        if (!network || pending) return SmsResult::Failed;
        pending = SentSms{to, text};
        return pollSms();
    }

    SmsResult pollSms() override {
        if (!pending) return SmsResult::Unknown;
        if (holdSend) return SmsResult::Pending;
        bool ok = network;
        if (!sendResults.empty()) {
            ok = ok && sendResults.front();
            sendResults.pop_front();
        }
        if (ok) sent.push_back(*pending);
        pending.reset();
        return ok ? SmsResult::Accepted : SmsResult::Failed;
    }

    void cancelSms() override {
        ++cancellations;
        pending.reset();
    }

    bool receiveSms(alarmcore::IncomingSms& out) override {
        if (inbox.empty()) return false;
        out = inbox.front();
        inbox.pop_front();
        return true;
    }

    bool dial(const std::string& to) override {
        if (!network) return false;
        dialed.push_back(to);
        currentCall = to;
        status = alarmcore::CallStatus::Ringing;
        auto it = answerOn.find(to);
        if (it != answerOn.end() && it->second) status = alarmcore::CallStatus::Answered;
        return true;
    }

    alarmcore::CallStatus callStatus() override { return status; }

    void hangup() override {
        if (status != alarmcore::CallStatus::Idle) ++hangups;
        status = alarmcore::CallStatus::Idle;
        currentCall.clear();
    }

    void receive(const std::string& sender, const std::string& text) { inbox.push_back({sender, text}); }

    // Сообщения, отправленные на конкретный номер.
    std::vector<std::string> sentTo(const std::string& to) const {
        std::vector<std::string> out;
        for (const auto& s : sent)
            if (s.to == to) out.push_back(s.text);
        return out;
    }

    bool network = true;
    int signal = 70;
    std::deque<bool> sendResults;  // сценарий результатов отправки: false — сбой
    int sendAttempts = 0;
    bool holdSend = false;
    std::optional<SentSms> pending;
    int cancellations = 0;
    std::vector<SentSms> sent;
    std::deque<alarmcore::IncomingSms> inbox;

    std::map<std::string, bool> answerOn;  // номер -> ответит ли на звонок
    std::vector<std::string> dialed;
    std::string currentCall;
    alarmcore::CallStatus status = alarmcore::CallStatus::Idle;
    int hangups = 0;
};

class FakeInputs : public alarmcore::Inputs {
public:
    bool okButtonPressed() override { return ok; }
    bool sosButtonPressed() override { return sos; }
    bool motionDetected() override { return motion; }

    bool ok = false;
    bool sos = false;
    bool motion = false;
};

class FakeIndicator : public alarmcore::Indicator {
public:
    void setLed(alarmcore::LedPattern p) override { led = p; }
    void setBuzzer(alarmcore::BuzzerPattern p) override { buzzer = p; }
    void beep(alarmcore::Beep kind) override { beeps.push_back(kind); }

    alarmcore::LedPattern led = alarmcore::LedPattern::Off;
    alarmcore::BuzzerPattern buzzer = alarmcore::BuzzerPattern::Off;
    std::vector<alarmcore::Beep> beeps;
};

class FakePower : public alarmcore::PowerMonitor {
public:
    bool externalPower() override { return external; }
    int batteryPercent() override { return battery; }

    bool external = true;
    int battery = 100;
};

class FakeConsole : public alarmcore::Console {
public:
    void print(const std::string& line) override { lines.push_back(line); }

    bool contains(const std::string& fragment) const {
        for (const auto& l : lines)
            if (l.find(fragment) != std::string::npos) return true;
        return false;
    }

    std::vector<std::string> lines;
};

}  // namespace fakes
