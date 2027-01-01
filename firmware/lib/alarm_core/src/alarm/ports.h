#pragma once

// Порты ядра: всё, через что логика прибора общается с внешним миром.
// Реализации для ESP32 и модема живут в src/hal (этап 2),
// фейки для тестов на ПК — в test/support.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace alarmcore {

// Монотонное время в миллисекундах от включения прибора.
// Знаковое: моменты до включения (восстановленные после перезапуска) отрицательны.
using Millis = int64_t;

constexpr Millis kSecond = 1000;
constexpr Millis kMinute = 60 * kSecond;
constexpr Millis kHour = 60 * kMinute;
constexpr Millis kDay = 24 * kHour;

class Clock {
public:
    virtual ~Clock() = default;
    // Монотонные часы: не прыгают при смене настенного времени.
    virtual Millis monoMs() const = 0;
    // Настенное время UTC (секунды Unix). Пусто, пока сеть не сообщила время.
    virtual std::optional<int64_t> utcSeconds() const = 0;
    // Смещение местного времени от UTC в минутах (из сети).
    virtual int tzOffsetMinutes() const = 0;
};

// Энергонезависимое хранилище «ключ — блок байтов».
class Storage {
public:
    virtual ~Storage() = default;
    virtual bool load(const std::string& key, std::vector<uint8_t>& out) = 0;
    virtual bool save(const std::string& key, const std::vector<uint8_t>& data) = 0;
};

struct IncomingSms {
    std::string sender;  // номер отправителя в том виде, в каком его дала сеть
    std::string text;    // UTF-8
};

enum class CallStatus {
    Idle,      // звонка нет
    Dialing,   // набор номера
    Ringing,   // у абонента звонит
    Answered,  // абонент ответил
    Ended,     // звонок завершён (сброс, занято, нет ответа, ошибка)
};

enum class SmsResult {
    Pending,   // операция продолжается
    Accepted,  // шлюз принял сообщение, доставка не подтверждена
    Failed,    // сообщение точно не принято, можно повторить
    Unknown,   // повтор может создать дубликат
};

// Все методы возвращают управление без ожидания ответа от сети.
class SmsGateway {
public:
    virtual ~SmsGateway() = default;
    virtual bool networkRegistered() = 0;
    // Уровень сигнала 0–100 %, -1 если неизвестен.
    virtual int signalPercent() = 0;
    // Одна операция за раз. При Pending шлюз хранит свою копию данных.
    virtual SmsResult startSms(const std::string& to, const std::string& text) = 0;
    virtual SmsResult pollSms() = 0;
    // Освободить операцию. Поздний ответ не должен попасть в следующую отправку.
    virtual void cancelSms() = 0;
    // Забрать одно входящее SMS, если есть.
    virtual bool receiveSms(IncomingSms& out) = 0;
    virtual bool dial(const std::string& to) = 0;
    virtual CallStatus callStatus() = 0;
    virtual void hangup() = 0;
};

// Сырые уровни входов. Подавление дребезга и подтверждение движения — в ядре.
class Inputs {
public:
    virtual ~Inputs() = default;
    // При потере связи ни уровень, ни непрерывность предыдущего нажатия не известны.
    virtual bool valid() const { return true; }
    // Удержание подтверждает только новое чтение, а не повтор старого снимка.
    virtual bool fresh() const { return true; }
    virtual bool okButtonPressed() = 0;
    virtual bool sosButtonPressed() = 0;
    virtual bool motionDetected() = 0;
};

enum class LedPattern {
    Off,
    Normal,        // норма
    NoNetwork,     // нет сотовой сети
    Unconfigured,  // не настроен (нет администратора)
    PreAlert,      // предтревога
    AlertActive,   // тревога активна: частое яркое мигание
    LowBattery,    // низкий заряд
};

enum class BuzzerPattern {
    Off,
    PreAlert,       // прерывистый сигнал в льготный период
    AlertReminder,  // короткая серия раз в минуту, пока тревогу не подтвердят
};

enum class Beep {
    Click,       // подтверждение нажатия «Я в порядке»
    SosConfirm,  // подтверждение запуска SOS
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
    // Есть ли сетевое питание (5 В от USB-зарядки).
    virtual bool externalPower() = 0;
    // Заряд аккумулятора 0–100 %, -1 если неизвестен.
    virtual int batteryPercent() = 0;
};

// USB-консоль: сюда ядро пишет служебные сообщения.
class Console {
public:
    virtual ~Console() = default;
    virtual void print(const std::string& line) = 0;
};

enum class ResetReason {
    PowerOn,   // включение питания
    Watchdog,  // сторожевой таймер
    Software,  // программный сброс
    Other,     // прочее (просадка питания, сбой)
};

}  // namespace alarmcore
