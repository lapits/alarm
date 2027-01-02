# I’m OK · Engineering diary

I’m building a home check-in device for people who live alone. The idea is simple. Press one button to start the next check-in period. If a check-in is overdue, the device should first remind the person at home. If there is still no response, it should notify someone they trust.

**This is a bench prototype.** Delivery to a real phone remains unverified. Do not rely on it for emergency assistance.

## What the tests showed

| Date | Question | Observation |
| --- | --- | --- |
| December 31, 2026 | [What changes when I press the button?](../hardware/breadboard-check-2026-12-31.md) | The meter read 9.79 kΩ with the check-in button pressed. Releasing it opened the circuit again. The controller was disconnected. |
| December 25, 2026 | [Can the app tell that the expander is missing?](../hardware/pcf8574-board-check.md) | The app reported the expander offline. All physical input counters stayed at zero. |
| December 19, 2026 | [Will the clock keep counting down over USB?](../hardware/usb-stability-2026-12-19.md) | The PC received 2,416 snapshots over 30 minutes of real time. There were no resets or unexpected alerts. |

## Next experiment

If I press the check-in button and hold it for five seconds, how many presses will the software count? I’ll connect the physical button through the expander and compare the counter on the PC before, during and after the press.

[Wiring guide](../hardware/pcf8574.md) · [Project overview](../README.md) · [Discuss a home trial](https://lapits.github.io/alarm/#support)
