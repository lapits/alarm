"""Интеграционный прогон с реальной платой и скрытыми окнами. Без HTTP-запросов."""
import argparse
import json
from pathlib import Path
import time
import tkinter as tk
from app import App

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--port")
args = parser.parse_args()
root = tk.Tk()
root.withdraw()
app = App(root, hidden=True)
if args.port:
    app.port.set(args.port)
failures = []
checks = []


def wait_for(predicate, name, timeout=10):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        root.update()
        if predicate():
            checks.append(name)
            print("PASS", name, flush=True)
            return
        time.sleep(0.02)
    raise AssertionError(name)


def run_for(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        root.update()
        time.sleep(0.02)


try:
    assert root.state() == app.phone.state() == "withdrawn"
    # Запретить любой реальный сетевой вызов даже при ошибке настроек.
    app.cloud_send = lambda *a, **k: failures.append("Unexpected HTTP attempt")
    app.toggle_connection()
    wait_for(lambda: bool(app.snapshot), "USB firmware detected")
    if "pcf8574" in app.snapshot:
        raise RuntimeError("Для проверки виртуальных кнопок и перемотки нужна прошивка s3-bench.")
    wait_for(lambda: bool(app.snapshot.get("contacts")), "USB handshake and contacts")
    wait_for(lambda: app.snapshot.get("clock_synced") is True, "Host time received")
    assert app.snapshot["timeout_hours"] == 24 and app.snapshot["grace_minutes"] == 15
    app.send_sms("OK")
    run_for(0.6)
    app.ok_button.invoke()
    wait_for(lambda: app.snapshot.get("state") == 1, "OK button reaches board")
    # Те же обработчики, что вызываются мышью; окна остаются скрытыми.
    app.send("button sos down")
    run_for(0.4)
    app.release_sos()
    run_for(1)
    assert app.snapshot.get("state") == 1
    checks.append("Short SOS ignored")
    before = len(app.log_rows)
    app.send("button sos down")
    wait_for(lambda: app.snapshot.get("state") == 5, "Held SOS raises alarm")
    app.release_sos()
    wait_for(lambda: len(app.log_rows) > before, "SMS appears in phone window")
    app.send_sms("OK")
    wait_for(lambda: app.snapshot.get("state") == 1, "Phone reply acknowledges SOS")
    app.presence.set(True)
    app.change_presence()
    run_for(8)
    assert app.snapshot.get("presence") is True
    assert app.snapshot["since_activity_ms"] < 5000
    checks.append("Presence produces confirmed motion")
    app.presence.set(False)
    app.change_presence()
    run_for(2.5)
    app.warp("24h")
    wait_for(lambda: app.snapshot.get("state") == 2 and not app.snapshot.get("busy"), "Absence causes prealert", 25)
    app.warp("15m")
    wait_for(lambda: app.snapshot.get("state") == 4, "Inactivity alarm reaches UI")
    app.ok_button.invoke()
    wait_for(lambda: app.snapshot.get("state") == 1, "OK clears inactivity alarm")
    app.network.set(False)
    app.change_network()
    wait_for(lambda: app.snapshot.get("network") is False, "Network off")
    before = len(app.log_rows)
    app.send_sms("TEST")
    run_for(1)
    # Только одно исходящее локальное сообщение пользователя, ответа платы ещё нет.
    assert len(app.log_rows) == before + 1
    app.network.set(True)
    app.change_network()
    wait_for(lambda: len(app.log_rows) > before + 1, "Queued messages arrive after network returns")
    wait_for(lambda: app.snapshot.get("can_arm"), "Queue drained")
    app.arm_forwarding()
    wait_for(lambda: app.paid.get(), "Mock forwarding armed with board confirmation")
    app.network.set(False)
    app.change_network()
    wait_for(lambda: not app.snapshot["network"] and not app.paid.get(), "Network loss disarms forwarding")
    app.warp("24h")
    wait_for(lambda: app.snapshot.get("state") == 2 and not app.snapshot["busy"], "Offline prealert", 25)
    app.warp("15m")
    wait_for(lambda: app.snapshot.get("state") == 4 and not app.snapshot["busy"], "Offline alert")
    assert app.snapshot["accelerated"] and not app.snapshot["can_arm"]
    app.send("forward 123")
    before = len(app.log_rows)
    app.network.set(True)
    app.change_network()
    wait_for(lambda: app.snapshot["network"] and len(app.log_rows) > before, "Delayed alert stays local")
    assert app.snapshot["forward_id"] == "" and not app.paid.get() and not failures
    app.ok_button.invoke()
    wait_for(lambda: app.snapshot.get("can_arm"), "Check-in resets simulation guard")
    app.toggle_connection()
    wait_for(lambda: not app.snapshot and not app.link.ready, "Disconnect clears UI")
    for i in range(5):
        app.link.thread.join(3)
        assert not app.link.thread.is_alive()
        app.toggle_connection()
        wait_for(lambda: app.snapshot.get("clock_synced") and app.snapshot.get("can_arm"),
                 f"Reconnect {i+1} and fresh snapshot")
        assert not app.paid.get() and not app.snapshot["forward_id"]
        app.toggle_connection()
        wait_for(lambda: not app.snapshot and not app.link.ready, f"Disconnect {i+1}")
    assert not failures
    assert root.state() == app.phone.state() == "withdrawn"
    print("PASS all hidden UI/board checks; no HTTP requests", flush=True)
except Exception as exc:
    failures.append(type(exc).__name__)
    raise
finally:
    app.close()
    out = Path(__file__).parent / ".local" / "board-check.json"
    out.parent.mkdir(exist_ok=True)
    out.write_text(json.dumps({"passed": checks, "failures": failures}, ensure_ascii=False, indent=2), encoding="utf-8")
