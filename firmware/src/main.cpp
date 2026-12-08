#include <Arduino.h>
#ifdef ALARM_USB_BENCH
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "bench.h"

namespace {
class UsbConsole final : public alarmcore::Console {
public:
    void print(const std::string& line) override { Serial.println(line.c_str()); }
} output;

class NvsStorage final : public alarmcore::Storage {
public:
    bool begin() { return ready_ = prefs_.begin("alarm-bench", false); }
    bool load(const std::string& key, std::vector<uint8_t>& out) override {
        if (!ready_) return false;
        const size_t size = prefs_.getBytesLength(key.c_str());
        if (!size || size > 4096) return false;
        out.resize(size);
        return prefs_.getBytes(key.c_str(), out.data(), size) == size;
    }
    bool save(const std::string& key, const std::vector<uint8_t>& bytes) override {
        const bool ok = ready_ && prefs_.putBytes(key.c_str(), bytes.data(), bytes.size()) == bytes.size();
        if (!ok) output.print("[ОШИБКА NVS] Настройки/состояние не сохранены.");
        return ok;
    }
private:
    Preferences prefs_;
    bool ready_ = false;
} storage;

alarmbench::Bench bench(storage, output);
int64_t lastMs = 0;
bool started = false;
}
void setup() {
    Serial.begin(115200);
    Serial.setTxTimeoutMs(10);
    const auto waitStart = millis();
    while (!Serial && millis() - waitStart < 1500) delay(10);
    if (!storage.begin()) {
        output.print("[ОШИБКА NVS] Макет не запущен: хранилище недоступно.");
        return;
    }
    alarmcore::ResetReason reason = alarmcore::ResetReason::Other;
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: reason = alarmcore::ResetReason::PowerOn; break;
        case ESP_RST_SW: reason = alarmcore::ResetReason::Software; break;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: reason = alarmcore::ResetReason::Watchdog; break;
        default: break;
    }
    bench.begin(reason);
    lastMs = esp_timer_get_time() / 1000;
    started = true;
}
void loop() {
    if (!started) { delay(100); return; }
    const int64_t nowMs = esp_timer_get_time() / 1000;
    bench.tick(nowMs - lastMs);
    lastMs = nowMs;
    // Ограничиваем вход за один проход: большой поток USB не останавливает таймеры.
    for (int i = 0; i < 64 && Serial.available(); ++i) bench.accept(static_cast<char>(Serial.read()));
    bench.pump();
    delay(1);
}
#else
// Прежний профиль ESP32-WROVER пока остаётся заглушкой.
void setup() {
    Serial.begin(115200);
    Serial.println("Тревожная кнопка: каркас прошивки (этап 1). Драйверы будут на этапе 2.");
}
void loop() { delay(1000); }
#endif
