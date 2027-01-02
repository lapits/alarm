# USB stability and timer recovery on ESP32-S3

**19 December 2026.** The LILYGO T-A7670E-S3-Standard ran for 30 continuous minutes on COM8 without a reset, disconnect or unexpected alert. The PC received 2,416 snapshots. The device countdown advanced by exactly the same number of milliseconds as the board uptime between every pair of snapshots.

## Continuous run

The [monitor](../desktop/soak_board.py) used the same serial connection code as the Windows app. It polled the physical board in normal monitoring mode with no time jumps, simulated movement, button presses or incoming messages. It checked the timer against PC monotonic time and wrote a local log with no contact data.

| Measurement | Result |
| --- | ---: |
| UTC start | 09:45:20.220 |
| UTC finish | 10:15:20.944 |
| Elapsed time on PC | 1,800.7246 s |
| Elapsed time on ESP32-S3 | 1,800.772 s |
| Difference at finish | 47.4 ms |
| Time left at start | 86,391,886 ms |
| Time left at finish | 84,591,114 ms |
| Median interval between snapshots on PC | 0.746 s |
| Longest interval on PC | 1.5034 s |
| Longest interval by board uptime | 1.039 s |
| Largest difference between elapsed times at receipt | 0.751 s |

Windows sometimes delivered consecutive snapshots together. There were 28 intervals above 1.3 seconds on the PC. No interval exceeded the six-second disconnect threshold. The board stayed in monitoring mode and reported no storage errors. COM8 closed at the end of the run.

Local log: `desktop/.local/soak-20261219-124520.jsonl`. SHA-256 `d661aaf0c3265b912110f6bb80c1ded92cb22d1b4db44c87963a3856751b117c`.

## Restart checks

Both checks used the ESP32-S3 USB reset line. The first ran separately before continuous monitoring. The second checked the periodic NVS checkpoint after monitoring ended. The table shows milliseconds remaining until the reminder.

| Check | Before reset | NVS only | After PC time sync | Real elapsed | Countdown advanced |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Ten virtual hours](../desktop/check_restart.py) | 50,399,199 | 50,395,394 | 50,394,780 | 4,421 | 4,419 |
| After the real run | 84,564,452 | 84,600,250 | 84,560,086 | 4,420 | 4,366 |

The second reset recovered the latest checkpoint, initially showing 35.798 seconds more time than before reset. Supplying PC time corrected the difference. Saved contacts survived both resets. The final state was normal monitoring, simulated network online, no movement, forwarding off and COM8 closed. [Recovery limits](../docs/usb-bench.md#timer-recovery-without-a-sim) apply without a PC clock reference.

## USB and forwarding

The [hidden Windows test](../desktop/check_board.py) completed 31 checks, including five disconnect and reconnect cycles. It exercised SOS, acknowledgment, movement, missed check-ins, queued messages and forwarding with the HTTP sender replaced by a test double. The simulated network went offline, the timer advanced through both thresholds and an attempt to re-enable forwarding was rejected. The delayed alert appeared locally when the simulated network returned. The test recorded zero HTTP attempts.

The firmware and simulator built successfully. All 157 native tests and 26 desktop tests passed. The desktop suite also checked old session IDs, missing forwarding metadata, a malformed USB response, a silent port, a controller reset, queue overflow and the continuous monitor's failure conditions.

## Installation record

The pre-update image matched the previous bench application and partition table. The first independent flash comparison following a reboot found changes in 105 bytes of NVS. Reading that partition again and verifying the reconstructed 16 MiB image in one bootloader session confirmed a match across the entire flash. A local copy is excluded from Git. Only the application at `0x10000` was updated. Esptool verified the write.

- Verified backup SHA-256 `7a31a8e742fb2d8f43214a815c34ac0a2aa4e0abf9dcd6cea96c90a5350a6129`.
- Installed firmware SHA-256 `36513c12c82eddb4843541c48e2515da78a99db6123f7d3b53c94d4fec458bea`.

[Reproduction commands](../desktop/README.md#hardware-checks) use the USB bench only. The tests did not involve cellular traffic, live SMS.ru requests, physical cable removal, complete power loss or a full day of continuous monitoring.
