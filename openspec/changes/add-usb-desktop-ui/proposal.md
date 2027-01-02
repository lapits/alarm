# Why

The user wants a visual device panel and a phone conversation window to control the physical board over USB. An optional one-way SMS.ru integration should forward live messages to one configured number.

# What Changes

- A Windows application opens a device window with buttons, status and motion controls and a phone window for local messages and replies.
- A machine-readable USB protocol carries snapshots and events. The existing C++ core on the board runs the device logic.
- Simulated presence generates individual PIR pulses. Accelerated time tests remain available.
- SMS.ru forwarding has a separate enable control, recipient number, API key, provider test mode and spending limits for debugging.

# Impact

The change extends `firmware/lib/alarm_bench`, exposes core state and adds `desktop/`. A production modem driver, inbound SMS through the provider and standalone operation without a PC are outside this change.
