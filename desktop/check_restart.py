"""Check timer recovery after a USB reset on the ESP32-S3 without a SIM or HTTP."""
import argparse
import time

from backend import Decoder, serial, list_ports


def snapshot(port, command="snapshot"):
    port.write((command + "\n").encode("ascii"))
    decoder = Decoder()
    end = time.monotonic() + 3
    while time.monotonic() < end:
        for event in decoder.feed(port.read(2048)):
            if event["event"] == "error":
                raise RuntimeError("USB error")
            if event["event"] == "snapshot":
                assert event["mode"] == "usb-bench" and event["protocol"] == 1
                assert not event["state_write_failed"] and event["forward_id"] == ""
                return event
    raise RuntimeError("No USB response")


def sync(port):
    return snapshot(port, f"clock {time.time_ns() // 1_000_000}\nsnapshot")


def check(name):
    if not any((p.device, p.vid, p.pid) == (name, 0x303A, 0x1001) for p in list_ports.comports()):
        raise RuntimeError("ESP32-S3 USB Serial/JTAG interface not found")
    port = serial.Serial(None, 115200, timeout=0.1, write_timeout=1)
    port.port = name
    port.dtr = port.rts = False
    port.open()
    try:
        port.reset_input_buffer()
        initial = snapshot(port)
        if "pcf8574" in initial:
            raise RuntimeError("Testing restarts with time jumps requires the s3-bench firmware.")
        assert initial["state"] == 1 and not initial["presence"] and initial["timeout_hours"] == 24
        assert not initial["busy"]
        sync(port)
        port.write(b"ok\n")
        time.sleep(0.4)
        port.write(b"wait 10h\n")
        limit = time.monotonic() + 20
        while time.monotonic() < limit:
            before = snapshot(port)
            if not before["busy"]:
                break
        assert not before["busy"] and before["accelerated"] and before["state"] == 1
        assert 35999000 <= before["since_activity_ms"] < 36030000
        start = time.monotonic()
        print("Before reset, remaining_ms", before["remaining_ms"], flush=True)
        port.rts = True
        port.dtr = False  # usbser.sys applies RTS after DTR is set again
        time.sleep(0.2)
        port.rts = False
        port.dtr = False
        time.sleep(4)
        port.reset_input_buffer()
        raw = snapshot(port)
        print("NVS only, remaining_ms", raw["remaining_ms"], "uptime_ms", raw["now_ms"], flush=True)
        assert raw["now_ms"] < 10000 and raw["clock_synced"] is False
        assert raw["accelerated"] and raw["state"] == 1 and not raw["can_arm"]
        assert abs(raw["remaining_ms"] - before["remaining_ms"]) < 10000
        after = sync(port)
        elapsed = round((time.monotonic() - start) * 1000)
        difference = before["remaining_ms"] - after["remaining_ms"]
        print("Clock synced, remaining_ms", after["remaining_ms"], "elapsed_ms", elapsed,
              "countdown_delta_ms", difference, flush=True)
        assert after["clock_synced"] and abs(difference - elapsed) < 1000
        assert after["contacts"] == initial["contacts"]
        port.write(b"ok\n")
        time.sleep(0.5)
        end = snapshot(port)
        assert end["state"] == 1 and not end["accelerated"] and end["remaining_ms"] > 86398000
        print("PASS timer recovery, original contacts and normal monitoring", flush=True)
    finally:
        port.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    check(parser.parse_args().port)
