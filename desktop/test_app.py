"""Проверки собственного UI без показа окон и управления рабочим столом."""
import queue
import tkinter as tk
import unittest
from unittest.mock import patch
from app import App


class FakeLink:
    ready = True
    thread = None

    def __init__(self):
        self.events = queue.Queue()
        self.sent = []

    def send(self, line):
        self.sent.append(line)

    def close(self):
        self.ready = False

    def ports(self):
        return ["TEST"]


class WindowTests(unittest.TestCase):
    def setUp(self):
        self.root = tk.Tk()
        self.root.withdraw()
        self.app = App(self.root, hidden=True)
        self.app.link = FakeLink()
        self.app.root.update_idletasks()

    def tearDown(self):
        self.app.close()

    def test_two_windows_stay_hidden(self):
        self.assertEqual(self.root.state(), "withdrawn")
        self.assertEqual(self.app.phone.state(), "withdrawn")
        self.assertEqual(self.app.phone.title(), "Телефон — Alarm")

    def test_ok_button_and_presence_send_to_board(self):
        self.app.ok_button.invoke()
        self.app.presence.set(True)
        self.app.change_presence()
        self.app.presence.set(False)
        self.app.change_presence()
        self.assertEqual(self.app.link.sent, ["ok", "con MOTION ON", "presence on", "presence off"])

    def test_phone_commands_go_back_to_firmware(self):
        self.app.send_sms("OK")
        self.assertEqual(self.app.link.sent[-1], "sms +70000000001 OK")

    def test_physical_panel_reconnect_and_virtual_controls(self):
        app = self.app
        app.setup_needed = True
        panel = dict(address=32, online=False, port=None, pir_ready=False, ok_count=0, sos_count=0, pir_count=0)
        app.update_snapshot(dict(state=5, pcf8574=panel))
        self.assertEqual(app.link.sent, ["con ADD +70000000001 ADMIN Тест"])
        self.assertIn("нет связи", app.panel_status.cget("text"))
        self.assertIn("SOS", app.state_label.cget("text"))
        self.assertEqual(app.virtual.winfo_manager(), "")
        self.assertEqual(app.physical.winfo_manager(), "pack")
        self.assertEqual(app.sms_button.cget("state"), "disabled")
        app.motion_switch.invoke()
        self.assertEqual(len(app.link.sent), 1)
        panel.update(online=True, port=0xf2, ok_count=3, pir_ready=True)
        app.update_snapshot(dict(state=1, pcf8574=panel))
        self.assertIn("OK нажата", app.pins.cget("text"))
        self.assertIn("зелёный", app.pins.cget("text"))
        self.assertIn("OK  3", app.counts.cget("text"))
        app.motion_switch.invoke()
        self.assertEqual(app.link.sent[-1], "con MOTION ON")
        app.update_snapshot(dict(state=1, pcf8574=panel, motion_enabled=True))
        app.motion_switch.invoke()
        self.assertEqual(app.link.sent[-1], "con MOTION OFF")
        app.setup_needed = True
        app.update_snapshot(dict(state=1, contacts=[{"phone": "+70000000001"}]))
        self.assertEqual(app.link.sent[-2:], ["con MOTION ON", "presence off"])
        self.assertEqual(app.virtual.winfo_manager(), "pack")
        self.assertEqual(app.sms_button.cget("state"), "normal")

    def test_pcf8574_always_disables_forwarding(self):
        app = self.app
        app.paid.set(True)
        app.forward_id = "42"
        panel = dict(address=56, online=True, port=0xff, pir_ready=False, ok_count=0, sos_count=0, pir_count=0)
        app.update_snapshot(dict(state=1, pcf8574=panel, can_arm=True, forward_id="42"))
        self.assertFalse(app.paid.get())
        self.assertEqual(app.forward_id, "")
        self.assertIn("0x38", app.panel_status.cget("text"))
        with self.assertRaises(ValueError):
            app.arm_forwarding()
        with patch("app.SmsRu") as sms:
            app.cloud_send("SOS")
            sms.assert_not_called()

    def test_warp_disarms_real_sms_before_any_command(self):
        self.app.paid.set(True)
        self.app.warp("24h")
        self.assertFalse(self.app.paid.get())
        self.assertEqual(self.app.link.sent[-1], "wait 24h")

    def test_synthetic_sms_is_rendered_but_not_forwarded(self):
        self.app.paid.set(True)
        self.app.link.events.put({"event": "sms", "to": "+70000000001", "text": "Тревога", "accelerated": True})
        with patch.object(self.app, "cloud_send") as send:
            self.app.poll()
            send.assert_not_called()
        self.assertEqual(len(self.app.log_rows), 2)

    def test_sms_is_not_forwarded_by_default(self):
        self.app.link.events.put({"event": "sms", "to": "+70000000001", "text": "Тревога", "accelerated": False})
        with patch.object(self.app, "cloud_send") as send:
            self.app.poll()
            send.assert_not_called()

    def test_only_confirmed_current_session_can_forward(self):
        app = self.app
        clean = {"event": "snapshot", "state": 1, "can_arm": True, "network": True}
        app.update_snapshot(clean)
        app.arm_forwarding()
        identifier = app.forward_id
        self.assertFalse(app.paid.get())
        self.assertEqual(app.link.sent[-1], "forward " + identifier)
        sms = {"event": "sms", "to": "+70000000001", "text": "Тест"}
        with patch.object(app, "cloud_send") as send:
            app.link.events.put(dict(clean, forward_id=identifier))
            for fields in ({}, {"forward_id": identifier}, {"forward_id": "old", "accelerated": False},
                           {"forward_id": identifier, "accelerated": True}, {"accelerated": False}):
                app.link.events.put(dict(sms, **fields))
            app.poll()
            send.assert_not_called()
            app.link.events.put(dict(sms, forward_id=identifier, accelerated=False))
            app.poll()
            send.assert_called_once_with("Тест")
            app.warp("24h")
            app.link.events.put(dict(sms, forward_id=identifier, accelerated=False))
            app.poll()
            send.assert_called_once()

    def test_old_or_busy_firmware_blocks_forwarding(self):
        for state in ({"state": 1}, {"state": 1, "can_arm": False}):
            self.app.update_snapshot(state)
            with self.assertRaises(ValueError):
                self.app.arm_forwarding()

    def test_error_before_confirmation_invalidates_delayed_reply(self):
        app = self.app
        clean = {"event": "snapshot", "state": 1, "can_arm": True}
        app.update_snapshot(clean)
        app.arm_forwarding()
        identifier = app.forward_id
        app.link.events.put({"event": "error", "text": "Пересылка заблокирована"})
        app.link.events.put(dict(clean, forward_id=identifier))
        app.poll()
        self.assertFalse(app.paid.get())
        self.assertFalse(app.forward_id)
        self.assertEqual(app.link.sent[-1], "forward off")

    def test_disconnect_clears_stale_state_and_paid_mode(self):
        self.app.snapshot = {"state": 1}
        self.app.paid.set(True)
        self.app.link.events.put({"event": "disconnected"})
        self.app.poll()
        self.assertEqual(self.app.snapshot, {})
        self.assertFalse(self.app.paid.get())
        self.assertEqual(self.app.state_label.cget("text"), "Нет связи с платой")

    def test_write_failure_is_visible_until_recovery_without_hiding_sos(self):
        self.app.update_snapshot({"state": 5, "state_write_failed": True})
        self.assertIn("SOS", self.app.state_label.cget("text"))
        self.assertIn("Не отключайте питание", self.app.activity.cget("text"))
        self.app.update_snapshot({"state": 5, "state_write_failed": False})
        self.assertIn("Без активности", self.app.activity.cget("text"))


if __name__ == "__main__":
    unittest.main()
