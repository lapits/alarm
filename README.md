# I’m OK

**A home check-in device for people who live alone.** Pressing “I’m OK” or moving past an optional sensor restarts a timer. If a day passes without activity, the device gives a reminder at home. If another 15 minutes pass, it is designed to text someone the resident trusts. Both intervals are adjustable. Holding SOS for two seconds starts an alert immediately.

[See the device concept and support the home pilot](https://lapits.github.io/alarm/)

## What works today

The alert logic runs on an ESP32-S3 board. In the USB bench setup, a computer stands in for the buttons, motion sensor and recipient’s phone. The team tested SOS, acknowledgment, missed check-ins and recovery after a simulated network outage. All 140 automated firmware and bench tests passed in the November 2026 run.

In a separate cellular test on December 8, the modem recognized the SIM and registered on the network. The SMS attempt timed out. Delivery to a real phone is still unconfirmed.

## Explore the project

| If you want to… | Start here |
| --- | --- |
| See what was tested on the board | [Bench test report](https://github.com/lapits/alarm/blob/pc-simulator/hardware/desktop-ui-check.md) |
| Try the two-window desktop app | [Desktop setup and test scenarios](https://github.com/lapits/alarm/blob/pc-simulator/desktop/README.md) |
| Build the firmware or run the simulator | [Firmware guide for the prototype branch](https://github.com/lapits/alarm/blob/pc-simulator/firmware/README.md) |
| Look up a device command | [SMS command reference](docs/sms-commands.md) |
| See which hardware is on the bench | [Hardware overview](hardware/README.md) |

The `main` branch contains the initial firmware core and its tests. The [`pc-simulator` branch](https://github.com/lapits/alarm/tree/pc-simulator) contains the USB bench firmware, desktop app and website source.

## Support the pilot

The next milestones are a text exchange between the device and a real phone, a unit with physical controls and battery backup, and a seven-day home trial. We use coding agents powered by several AI models to write the firmware and desktop app. AI service subscriptions, API credits, test SIMs and SMS airtime would help with this work.

[Discuss a pilot or offer in-kind support](mailto:lapits@gmail.com?subject=Home%20pilot)
