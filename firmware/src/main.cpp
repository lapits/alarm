// ESP32 firmware entry point.
// Stage 1 uses a stub. The device core lives in lib/alarm_core
// and runs in native tests. Stage 2 adds hardware drivers and Device assembly.

#include <Arduino.h>

#include "alarm/ports.h"

void setup() {
    Serial.begin(115200);
    Serial.println("Alarm button firmware skeleton (stage 1). Drivers follow in stage 2.");
}

void loop() { delay(1000); }
