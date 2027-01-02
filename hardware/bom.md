# Prototype components

The LILYGO T-A7670E-S3-Standard Rev. 1.0 combines an ESP32-S3 and an A7670E cellular modem. The [PCF8574 bench](https://github.com/lapits/alarm/blob/pc-simulator/hardware/pcf8574.md) runs from ESP-USB with a simulated phone. It needs no SIM, external breadboard supply or battery.

## Solderless test circuit

| Component | Electrical and mechanical requirements |
| --- | --- |
| Controller and USB cable | LILYGO T-A7670E-S3-Standard, data-capable cable for ESP-USB. Use CN4 for 3.3 V, ground and I²C. |
| Breadboard | 400 tie points, 30 rows A–J with side rails. Check for split rails. |
| CN4 cable | 4-pin Qwiic / JST-SH, 1.0 mm pitch, to four separate 2.54 mm male pins. Female ends take four additional male-to-male jumpers. |
| I²C expander | One PCF8574 or PCF8574T 3.3 V module with installed headers for I²C and P0–P7. Verify the chip marking. The A variants use a different address. An LCD1602 backpack wired to a display has a different layout. |
| Buttons | Two normally open momentary switches, 6 × 6 × 5 mm, two leads at 5.08 mm pitch. For a different pitch use two female-to-male leads per switch. |
| Indicators | One green and one red 3 mm LED. Each needs a separate 1 kΩ series resistor. |
| Resistors | ¼ W through-hole resistors, two 1 kΩ and two 10 kΩ, plus one 10 kΩ for the optional buzzer. Check values out of circuit. |
| Motion sensor | PIR-SB312 module with lens and three fitted pins. Verify 3.3 V operation and an active-high output. |
| Optional buzzer | MH-FMD or equivalent active-low, 3.3 V active module with a transistor and an I/O input. Omit the entire P5 circuit if unused. |
| Jumper wires | Male-to-male for breadboard links and female-to-male for module headers. |
| Test equipment | A multimeter with continuity and DC voltage ranges. The bench uses a UNI-T UT33D+. |

## Design limits

A single PCF8574 handles both switches, the PIR, both LEDs and the optional buzzer. P6 and P7 are unused. The older MCP23008 and MCP23017 circuits use different output polarities and pin assignments.

The home unit still needs a separate evaluation of its enclosure, accessible controls, battery protection and charging, power-loss detection, audible signal, cellular coverage and operating time on backup power. These functions are outside the solderless test circuit.
