// Точка входа прошивки для ESP32.
// На этапе 1 здесь только заглушка: логика прибора живёт в lib/alarm_core
// и проверяется тестами на ПК. Драйверы (HAL) и сборка Device появятся на этапе 2.

#include <Arduino.h>

#include "alarm/ports.h"

void setup() {
    Serial.begin(115200);
    Serial.println("Тревожная кнопка: каркас прошивки (этап 1). Драйверы будут на этапе 2.");
}

void loop() { delay(1000); }
