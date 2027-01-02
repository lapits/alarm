# Breadboard measurements with external power disconnected

**December 31, 2026.** Each button changed the resistance between the power rails. Both LEDs lit when tested individually with a multimeter. The breadboard was disconnected from the LILYGO board. This test covered the circuits only. Firmware input handling and message delivery remain separate tests.

The builder reported the readings during assembly. A photograph of the nine jumpers shows the initial wiring, before the components were installed.

## As built

| Component | Breadboard positions |
| --- | --- |
| Check-in button | D10 and D12, 10 kΩ resistor between B6 and B10 |
| SOS button | D18 and D20, 10 kΩ resistor between B14 and B18 |
| Green LED | G7 and G8, 1 kΩ resistor between I8 and I13 |
| Red LED | G16 and G17, 1 kΩ resistor between I17 and I22 |
| Pull-up for the optional buzzer | 10 kΩ resistor between H24 and H28 |

The [layout drawing](pcf8574-map.png) uses column C for the button resistors. The wide switch bodies covered some of those holes. Moving the resistors to column B on the same rows preserved the connections because holes A–E share a contact in each row.

## UNI-T UT33D+ readings

The matching rails on opposite sides had continuity. All rails were checked end to end. With both buttons released, the continuity buzzer stayed silent between positive and negative. The positive rail had continuity to C6, C14, F7, F16 and F24. Separate continuity checks from E12 and E20 to ground were skipped.

| Test | Reading |
| --- | --- |
| Both buttons released, 20 kΩ range | `OL` |
| Upper button pressed, then released | 9.79 kΩ, then `OL` |
| Upper button resistor before installation | 9.78 kΩ |
| Lower button pressed | 9.33 kΩ |
| Lower resistor measured directly across its leads in circuit | Fluctuated, then settled at 9.93 kΩ |
| Sample from the 1 kΩ strip before installation | 0.99 kΩ |
| Individual diode tests | Both the red and green LEDs lit |

The upper switch circuit differed from its resistor by 0.01 kΩ. The 0.60 kΩ difference between the two lower readings remains unexplained. Repeat the rail measurement with stable probe contact. Expect `OL` on this range with both buttons released.

## Next check

The setup was left unpowered with the PIR disconnected. Check that temporary jumpers E10–F13 and E18–F22 are absent before installing the PCF8574. Check E12 and E20 to ground with power disconnected. Never measure resistance or continuity on a powered circuit.

First [verify the polarity and 3.3 V supply on unloaded rails](pcf8574.md#power-and-address). Then check how many events the app records for one physical press. The [standalone button and LED test](../output/pdf/alarm-before-pcf8574.pdf) bypasses the firmware.
