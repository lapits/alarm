# I’m OK

**A home check-in prototype for people who live alone.** Pressing “I’m OK” restarts a timer. With the optional sensor enabled, two motion events within two minutes also count as activity. After a day without a check-in, the device is designed to give a reminder at home. After another 15 minutes, it should text a trusted contact. Both intervals are adjustable. Holding SOS for two seconds starts an alert immediately.

[See the device concept and support the home pilot](https://lapits.github.io/alarm/)

## What works today

The ESP32-S3 runs the alert logic. The virtual USB bench simulates buttons, movement and the recipient’s phone. The second firmware profile is designed to read physical buttons and a motion sensor through a PCF8574. Both builds keep the test phone on the computer.

| Check | Evidence and limits |
| --- | --- |
| 19 Dec 2026 · [USB stability](https://github.com/lapits/alarm/blob/pc-simulator/hardware/usb-stability-2026-12-19.md) | 30 minutes in real time, 2,416 snapshots and no unexpected alert or reset. A full day of continuous operation remains to be tested. |
| 25 Dec · [Board startup](https://github.com/lapits/alarm/blob/pc-simulator/hardware/pcf8574-board-check.md) | The physical build started with the expander absent. The app correctly showed it offline. |
| 31 Dec · [Breadboard measurements](https://github.com/lapits/alarm/blob/pc-simulator/hardware/breadboard-check-2026-12-31.md) | Both switches changed the measured resistance and both LEDs lit in diode mode. The controller was disconnected. |
| 1 Jan 2027 · [Test run](https://github.com/lapits/alarm/blob/pc-simulator/docs/verification-2027-01-01.md) | 169 firmware and 29 desktop tests passed. Both ESP32-S3 profiles and the PC simulator built successfully. |

Next we’ll connect the breadboard to the controller and check whether holding the check-in button generates exactly one event.

**Delivery to a real phone is unconfirmed.** In a separate cellular test on December 8, the modem registered on the network, but the SMS attempt timed out. Do not rely on this prototype for emergency response.

The [English build verification](https://github.com/lapits/alarm/blob/pc-simulator/docs/verification-2027-01-02.md) covers both firmware branches and the desktop app.

## Explore the project

| If you want to… | Start here |
| --- | --- |
| See what was tested on the board | [Bench test report](https://github.com/lapits/alarm/blob/pc-simulator/hardware/desktop-ui-check.md) |
| Try the two-window desktop app | [Desktop setup and test scenarios](https://github.com/lapits/alarm/blob/pc-simulator/desktop/README.md) |
| Build the firmware or run the simulator | [Firmware guide for the prototype branch](https://github.com/lapits/alarm/blob/pc-simulator/firmware/README.md) |
| Look up a device command | [SMS command reference](docs/sms-commands.md) |
| See which hardware is on the bench | [Hardware overview](https://github.com/lapits/alarm/blob/pc-simulator/hardware/README.md) |
| Assemble the physical buttons, PIR and LEDs | [PCF8574 wiring guide and map](https://github.com/lapits/alarm/blob/pc-simulator/hardware/pcf8574.md) |
| Follow the build | [I’m OK engineering diary](https://github.com/lapits/alarm/blob/pc-simulator/media/README.md) |

The `main` branch contains the initial firmware core and its tests. The [`pc-simulator` branch](https://github.com/lapits/alarm/tree/pc-simulator) contains the USB bench firmware, desktop app and website source.

## Support the pilot

The next milestones are a text exchange between the device and a real phone, a unit with physical controls and battery backup, and a seven-day home trial. We use coding agents powered by several AI models to write the firmware and desktop app. AI service subscriptions, API credits, test SIMs and SMS airtime would help with this work.

[Discuss a pilot or offer in-kind support](mailto:lapits@gmail.com?subject=Home%20pilot)
