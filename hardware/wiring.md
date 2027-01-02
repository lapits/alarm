# Alternative I²C circuits · archived

**Use the [PCF8574 guide](pcf8574.md) for the current firmware.** These earlier designs use different pin assignments and LED polarity. Neither has been validated with its own hardware driver. The `s3-bench` profile simulates controls and cannot test this wiring.

## Shared setup

Disconnect USB and remove the battery before wiring. Put the LILYGO T-A7670E-S3-Standard Rev. 1.0 beside the breadboard on an insulating surface. With the battery holder facing up, + at the top and USB on the right, use the lower black socket marked SCL/SDA. Leave the TX/RX socket CN5 and the Solar, RTC, MIC and SPEK connectors free. See [sheet 2 of the schematic](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/schematic/standard/T-A7670X-S3-Standard_Rev1.0.pdf). R6 and R7 provide 10 kΩ pull-ups to 3.3 V.

Use a 1.0 mm four-pin JST-SH cable with individual 2.54 mm pins. Check pin numbers against the [Qwiic pinout](https://learn.adafruit.com/introducing-adafruit-stemma-qt/technical-specs) and the [board reference](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/en/esp32s3/a7670x-s3-standard/README.MD). Wire colors vary. Leave the two-pin cables and bare header holes unused.

Each [breadboard row](https://learn.sparkfun.com/tutorials/how-to-use-a-breadboard/anatomy-of-a-breadboard) has two independent strips, A–E and F–J. Use continuous rail sections. Check for shorts with power removed. Connect only CN4 to unloaded rails, then apply power via ESP-USB. Check for +3.3 V with the red probe on + and black on −. Disconnect USB. Stop if voltage or polarity is wrong. Never apply 5 V to these circuits.

## MCP23008 · 830-point MB-102

Use an MCP23008-E/P I²C chip in an 18-pin, 7.62 mm wide PDIP. The SPI version and surface-mount packages do not fit this design. Bridge matching rail segments on both sides of rows 1–30. Connect CN4 pin 1 to −, pin 2 to +, pin 3 (SDA, GPIO3) to A11 and pin 4 (SCL, GPIO2) to A10.

Seat the chip across the center gap with its notch toward row 1 and pin 1 at E10. Pins 1–9 run from E10 to E18. Pins 10–18 run from F18 to F10. See [Microchip’s PDIP pin table](https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/DataSheets/MCP23008-and-MCP23008-Data-Sheet-DS20001919.pdf#page=4).

| Function | Wiring |
| --- | --- |
| Supply | G10 → +, A18 → −. Fit a 100 nF ceramic capacitor between J9 and J10. G9 → −. |
| Address 0x20 | Connect A12, A13 and A14 separately to −. |
| Reset | A9 → +. Fit 10 kΩ between C9 and C15. |
| GP0 · Check-in | Button D22/D24. B22 → G18, B24 → −. 10 kΩ between H18 and H26. G26 → +. |
| GP1 · SOS | Button D27/D29. B27 → G17, B29 → −. 10 kΩ between J17 and J25. G25 → +. |
| GP2 · [AM312](https://uelectronics.com/wp-content/uploads/2022/05/AM312.pdf) | VCC → +, GND → −, OUT → G16. Check the module labels. |
| GP3 · Green LED | 1 kΩ between I15 and I23. Long lead F23, short lead F24. G24 → −. |
| GP4 · Red LED | 1 kΩ between I14 and I5. Long lead J5, short lead J4. G4 → −. |
| GP5 · [Active-high Grove buzzer](https://wiki.seeedstudio.com/Grove-Buzzer/) | SIG → G13, VCC → +, GND → −. Insulate NC. Fit 10 kΩ between H13 and H7. G7 → −. |

Use normally open, two-lead switches. For larger switches connect NO and COM at D22/D24 and D27/D29. Leave NC and illumination disconnected. Four-leg switches need a different layout.

A future driver should probe 0x20 at 100 kHz on GPIO3/GPIO2. Other devices may share the bus. Released inputs read high. A two-second SOS hold and two separate motion pulses within two minutes are separate tests. Set GP3–GP5 low before enabling outputs and test each high level individually. Leave pins 7, 8, 16 and 17 externally unconnected. Set GP6 and GP7 to defined levels.

## MCP23017 · breakout module

This alternative uses a 3.3 V breakout such as the [Waveshare module](https://www.waveshare.com/mcp23017-io-expansion-board.htm). Verify its labels before connecting power. Use one rail pair. Place the four cable pins at A3 (GND), A4 (3V3), A8 (SDA) and A9 (SCL). With two three-way terminal blocks use A3–A5 and A8–A10, leaving A5 and A10 unused. Connect E3 to −, E4 to +, E8 to SDA and E9 to SCL. Connect VCC and GND to their rails. Leave INTA and INTB insulated and unconnected.

| Module pin | Wiring |
| --- | --- |
| PA0 · Check-in | PA0 → B22. Button D22/D24. B24 → −. 10 kΩ from A22 to +. |
| PA1 · SOS | PA1 → B27. Button D27/D29. B29 → −. 10 kΩ from A27 to +. |
| PA2 · [PIR-SB312](https://www.senbasensor.com/pir-sensor-module/sb312.html) | OUT → PA2. VCC → +. GND → −. |
| PA3 · Green LED | PA3 → J15. 1 kΩ between I15 and I23. Long lead F23, short lead F24. G24 → −. |
| PA4 · Red LED | PA4 → J14. 1 kΩ between I14 and I5. Long lead J5, short lead J4. G4 → −. |
| PA5 · Active-low buzzer | PA5 → G13. Buzzer I/O → H13. 10 kΩ from J13 to +. VCC → +. GND → −. |

Verify the address selected by A0–A2. Initialize PA3 and PA4 low and **PA5 high** before enabling outputs. A low PA5 sounds this buzzer. PA0 and PA1 read low when pressed. PA2 reads high for motion. Check each line separately.

For either design, test the buttons for continuity only when pressed, check for a separate resistor on each LED and leave external forwarding disabled. A bus error must be reported as a fault. It must never count as a button press or motion.
