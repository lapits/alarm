"""Monitor the USB board continuously with no time jumps, GUI or HTTP."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import queue
import time

from backend import BoardLink


def stream(link):
    while True:
        try:
            event = link.events.get(timeout=7)
        except queue.Empty:
            raise RuntimeError("No response from the board for 7 seconds") from None
        kind = event["event"]
        if kind in ("error", "disconnected"):
            raise RuntimeError(event.get("text", "USB connection lost"))
        if kind in ("sms", "call"):
            raise RuntimeError("Unexpected message or call")
        if kind == "snapshot":
            yield event


def measure(link, duration, log):
    start = previous = first = last = None
    samples = 0
    peak_gap = peak_skew = 0
    report_at = 60
    for data in stream(link):
        now = time.monotonic()
        if data.get("clock_synced") is False and start is None:
            continue
        if "pcf8574" in data and not data["pcf8574"]["online"]:
            raise RuntimeError("Lost connection to the PCF8574")
        if (data.get("clock_synced") is not True or data.get("forward_id") != ""
                or data.get("state_write_failed") is not False or data.get("busy") is not False
                or data.get("accelerated") is not False or data.get("network") is not True
                or data.get("presence") is not False or data["state"] != 1):
            raise RuntimeError("Expected normal monitoring with no time jumps, motion or forwarding")
        if start is None:
            start = previous = now
            first = data
            if data["remaining_ms"] <= duration * 1000:
                raise RuntimeError("The reminder is due before the end of the test")
        elapsed = now - start
        gap = now - previous
        delta = data["now_ms"] - first["now_ms"]
        skew = abs(elapsed - delta / 1000)
        if last is not None and (data["now_ms"] <= last["now_ms"] or gap > 6 or skew > 2):
            raise RuntimeError("The board clock stopped or reset, or the link dropped")
        if first["remaining_ms"] - data["remaining_ms"] != delta or data["since_activity_ms"] - first["since_activity_ms"] != delta:
            raise RuntimeError("The countdown no longer matches the board clock")
        samples += 1
        peak_gap = max(peak_gap, gap)
        peak_skew = max(peak_skew, skew)
        row = dict(utc=datetime.now(timezone.utc).isoformat(), elapsed_s=round(elapsed, 4), samples=samples,
                   now_ms=data["now_ms"], remaining_ms=data["remaining_ms"], since_activity_ms=data["since_activity_ms"],
                   max_gap_s=round(peak_gap, 4), max_skew_s=round(peak_skew, 4))
        log.write(json.dumps(row) + "\n")
        log.flush()
        if samples == 1 or elapsed >= report_at or elapsed >= duration:
            print(json.dumps(row), flush=True)
            report_at = (int(elapsed / 60) + 1) * 60
        if elapsed >= duration and delta >= duration * 1000:
            return
        previous = now
        last = data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--seconds", type=int, default=1800)
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error("Duration must be positive")
    path = Path(__file__).parent / ".local" / time.strftime("soak-%Y%m%d-%H%M%S.jsonl")
    path.parent.mkdir(exist_ok=True)
    print(path.name, flush=True)
    link = BoardLink()
    with path.open("x", encoding="utf-8") as log:
        link.connect(args.port)
        try:
            measure(link, args.seconds, log)
        finally:
            link.close()
            link.thread.join(3)
            if link.thread.is_alive():
                raise RuntimeError("COM port still in use")
    print("PASS continuous USB monitoring, port closed", flush=True)


if __name__ == "__main__":
    main()
