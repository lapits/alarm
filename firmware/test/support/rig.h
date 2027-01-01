#pragma once

// Тестовый стенд: прибор Device со всеми фейками и помощниками
// для нажатий, перемотки времени и проверки отправленных SMS.

#include <memory>
#include <string>

#include "alarm/device.h"
#include "fakes.h"

namespace fakes {

constexpr const char* kAdminPhone = "+79001234567";
constexpr const char* kUserPhone = "+79007654321";
constexpr const char* kUser2Phone = "+4915112345678";

// 2026-10-02 09:00:00 UTC (12:00 по Москве при смещении +180 мин)
constexpr int64_t kSomeUtc = 1790931600;

struct Rig {
    FakeClock clock;
    FakeStorage storage;
    FakeGateway gw;
    FakeInputs inputs;
    FakeIndicator ind;
    FakePower power;
    FakeConsole console;
    std::unique_ptr<alarmcore::Device> dev;

    Rig() { make(); }

    void make() {
        dev.reset(new alarmcore::Device(alarmcore::Device::Ports{clock, storage, gw, inputs, ind, power, console}));
    }

    void start(alarmcore::ResetReason reason = alarmcore::ResetReason::PowerOn) {
        dev->begin(reason);
        tick();
    }

    // Перезапуск прибора: память сохраняется, монотонные часы начинаются заново.
    void reboot(Millis offline, alarmcore::ResetReason reason = alarmcore::ResetReason::PowerOn) {
        gw.pending.reset();
        auto utc = clock.utcSeconds();
        clock.setMono(0);
        if (utc)
            clock.setUtc(*utc + offline / 1000);
        make();
        start(reason);
    }

    void tick() { dev->tick(); }

    // Шагать по времени с заданным шагом, вызывая tick().
    void runFor(Millis duration, Millis step = alarmcore::kSecond) {
        Millis end = clock.monoMs() + duration;
        while (clock.monoMs() < end) {
            Millis d = end - clock.monoMs();
            clock.advance(d < step ? d : step);
            tick();
        }
    }

    void pressOk(Millis hold = 100) {
        inputs.ok = true;
        runFor(hold, 10);
        inputs.ok = false;
        runFor(100, 10);
    }

    void holdSos(Millis hold) {
        inputs.sos = true;
        runFor(hold, 10);
        inputs.sos = false;
        runFor(100, 10);
    }

    // Один импульс датчика движения (как у AM312: ~2 с высокого уровня).
    void motionPulse() {
        inputs.motion = true;
        runFor(2 * alarmcore::kSecond, 100);
        inputs.motion = false;
        runFor(500, 100);
    }

    std::string console_(const std::string& line) { return dev->consoleCommand(line); }

    // Типичная настройка: администратор «Саша» и обычный контакт.
    void configure() {
        dev->consoleCommand(std::string("ADD ") + kAdminPhone + " ADMIN Саша");
        dev->consoleCommand(std::string("ADD ") + kUserPhone + " Петя");
    }

    // Входящая SMS и отправка ответа.
    void sms(const std::string& from, const std::string& text) {
        gw.receive(from, text);
        runFor(alarmcore::kSecond, 100);
    }

    // Последнее SMS, отправленное на номер (пусто, если не было).
    std::string lastTo(const std::string& to) const {
        auto all = gw.sentTo(to);
        return all.empty() ? std::string() : all.back();
    }

    size_t countTo(const std::string& to, const std::string& fragment) const {
        size_t n = 0;
        for (const auto& t : gw.sentTo(to))
            if (t.find(fragment) != std::string::npos) ++n;
        return n;
    }

    // Даём очереди выслать всё накопившееся (по одному SMS за tick).
    void flush() { runFor(5 * alarmcore::kSecond, 100); }
};

inline bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

}  // namespace fakes
