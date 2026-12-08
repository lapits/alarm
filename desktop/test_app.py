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

    def test_disconnect_clears_stale_state_and_paid_mode(self):
        self.app.snapshot = {"state": 1}
        self.app.paid.set(True)
        self.app.link.events.put({"event": "disconnected"})
        self.app.poll()
        self.assertEqual(self.app.snapshot, {})
        self.assertFalse(self.app.paid.get())
        self.assertEqual(self.app.state_label.cget("text"), "Нет связи с платой")


if __name__ == "__main__":
    unittest.main()
