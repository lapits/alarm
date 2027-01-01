#include "pcf8574.h"

namespace alarmbench {
using namespace alarmcore;

void Pcf8574::fault() {
    // Попытаться погасить выходы. Если шина оборвана, защёлка может остаться включённой.
    if (online_ && latch_ != 0xff) bus_.writeByte(address_, 0xff);
    online_ = false;
    fresh_ = false;
    armed_ = 0;
    sample_ = 0xff;
    nextPoll_ = now_ + kRetry;
    if (!reportedFault_) {
        reportedFault_ = true;
        out_.print("[ОШИБКА I2C] PCF8574: проверьте питание, адрес и проводку. Входы недоступны.");
    }
}

void Pcf8574::poll(Millis now) {
    now_ = now;
    fresh_ = false;
    if (now < nextPoll_) return;
    if (online_ && now - nextPoll_ > 100) {
        // Длинный разрыв нельзя считать непрерывным удержанием SOS.
        fault();
        return;
    }
    if (!online_) {
        // Линии с единицей отпущены. Не переносим в защёлку нули с кнопок.
        latch_ = 0xff;
        if (!bus_.writeByte(address_, latch_)) return fault();
    }
    uint8_t value;
    if (!bus_.readByte(address_, value) || ((value ^ latch_) & ~kInputs) != 0)
        return fault();

    if (!online_) {
        online_ = true;
        reportedFault_ = false;
        pirStart_ = now + kWarmup;
        out_.print("[PCF8574] Связь установлена. Отпустите кнопки. Прогрев PIR 30 с.");
    }
    nextPoll_ = now + kPoll;
    const bool wasMotion = motionDetected();
    sample_ = value;
    fresh_ = true;
    // При старте и после обрыва ждём отпускания каждой кнопки и покоя датчика.
    armed_ |= value & (kOk | kSos);
    if (!pirReady() && now >= pirStart_ && !(value & kPir)) {
        armed_ |= kPir;
        out_.print("[PCF8574] PIR готов.");
    }
    if (motionDetected() && !wasMotion) {
        ++pirCount_;
        motionStart_ = now;
        out_.print("[PCF8574] Импульс PIR.");
    }
}

void Pcf8574::beep(Beep kind) {
    if (kind == Beep::Click) {
        ++okCount_;
        clickStart_ = now_;
    } else {
        ++sosCount_;
        sosStart_ = now_;
    }
}

void Pcf8574::render(LedPattern led, BuzzerPattern sound) {
    if (!online_) return;
    if (led != led_) {
        led_ = led;
        ledStart_ = now_;
    }
    if (sound != sound_) {
        sound_ = sound;
        soundStart_ = now_;
    }

    const Millis phase = now_ - ledStart_;
    const Millis click = now_ - clickStart_;
    uint8_t active = 0;
    switch (led) {
        case LedPattern::Normal:
            if (now_ - motionStart_ >= 120) active = kGreen;
            break;
        case LedPattern::Unconfigured:
            if (phase % 2000 < 150) active = kRed | kGreen;
            break;
        case LedPattern::NoNetwork:
            active = phase % 2000 < 1000 ? kRed : kGreen;
            break;
        case LedPattern::LowBattery:
            if (phase % 2000 < 150) active = kRed;
            break;
        case LedPattern::PreAlert:
            if (phase % 600 < 300) active = kRed;
            break;
        case LedPattern::AlertActive:
            if (phase % 250 < 125) active = kRed;
            break;
        case LedPattern::Off: break;
    }
    if (click < 400 && led != LedPattern::AlertActive && led != LedPattern::PreAlert)
        active = click % 200 < 100 ? 0 : kGreen;

    const Millis sos = now_ - sosStart_;
    const Millis elapsed = now_ - soundStart_;
    const Millis reminder = elapsed % kMinute;
    bool buzz = click < 80 || sos < 160 || (sos >= 260 && sos < 420);
    if (sound == BuzzerPattern::PreAlert) buzz |= elapsed % 3000 < 200;
    if (sound == BuzzerPattern::AlertReminder && elapsed >= kMinute)
        buzz |= reminder < 900 && reminder % 300 < 120;
    if (buzz) active |= kBuzzer;

    // Только P3–P5 могут притягиваться к земле. P0–P2, P6 и P7 остаются входами.
    const auto value = static_cast<uint8_t>(~active);
    if (value == latch_) return;
    if (!bus_.writeByte(address_, value)) return fault();
    latch_ = value;
}
} // namespace alarmbench
