import io
import json
import unittest
from unittest.mock import patch
import urllib.parse
from backend import Decoder, SmsRu, SendBudget, phone_number, BoardLink


class BackendTests(unittest.TestCase):
    def test_decoder_validates_port_only_when_pcf8574_present(self):
        decoder = Decoder()
        def decode(panel):
            event = dict(event="snapshot", state=1, now_ms=50, remaining_ms=0, since_activity_ms=0,
                         contacts=[], pcf8574=panel)
            return decoder.feed(("@ALARM " + json.dumps(event) + "\n").encode())[0]["event"]
        panel = dict(address=32, online=True, port=243, pir_ready=True, ok_count=1, sos_count=0, pir_count=4)
        self.assertEqual(decode(panel), "snapshot")
        self.assertEqual(decode(dict(panel, online=False, port=None, pir_ready=False)), "snapshot")
        for bad in (None, [], {}, dict(panel, port=256), dict(panel, port=True), dict(panel, port=None),
                    dict(panel, online=False), dict(panel, ok_count=-1), dict(panel, address="bad")):
            self.assertEqual(decode(bad), "error")

    def test_malformed_events_never_reach_the_ui(self):
        decoder = Decoder()
        for payload in ({"event": "snapshot"}, {"event": "sms"}, {"event": "call"},
                        {"event": "sms", "to": "123", "text": 1}):
            packet = ("@ALARM " + json.dumps(payload) + "\n").encode()
            self.assertEqual(decoder.feed(packet)[0]["event"], "error")

    def test_link_drops_commands_and_disarms_on_lost_usb(self):
        link = BoardLink()
        snapshot = {"event": "snapshot", "protocol": 1, "mode": "usb-bench", "state": 1, "contacts": [],
                    "now_ms": 1000, "remaining_ms": 20, "since_activity_ms": 0, "clock_synced": False}
        packet = ("@ALARM " + json.dumps(snapshot) + "\n").encode()
        with patch("backend.serial.Serial") as constructor:
            port = constructor.return_value
            port.read.side_effect = [packet, OSError("USB lost")]
            link._run("TEST")
            self.assertFalse(link.ready)
            self.assertTrue(any(call.args[0].startswith(b"clock ") for call in port.write.call_args_list))
            port.close.assert_called_once()
            self.assertEqual([link.events.get_nowait()["event"] for _ in range(4)],
                             ["connected", "snapshot", "error", "disconnected"])
            with self.assertRaises(ValueError):
                link.send("ok")

    def test_overflow_forces_disconnect_instead_of_silent_loss(self):
        link = BoardLink()
        link.ready = True
        for i in range(1025):
            link.emit({"event": "snapshot"})
        self.assertFalse(link.ready)
        self.assertTrue(link.stop.is_set())
        self.assertEqual(link.events.get_nowait()["event"], "error")

    def test_board_reset_invalidates_link_and_stale_sms(self):
        link = BoardLink()
        data = {"event": "snapshot", "protocol": 1, "mode": "usb-bench", "state": 1,
                "remaining_ms": 1000, "since_activity_ms": 10, "contacts": []}
        frames = [("@ALARM " + json.dumps(dict(data, now_ms=ms)) + "\n").encode() for ms in (12000, 50)]
        stale = b'@ALARM {"event":"sms","text":"old","to":"123"}\n'
        with patch("backend.serial.Serial") as constructor:
            port = constructor.return_value
            port.read.side_effect = [stale, frames[0], frames[1] + stale]
            link._run("TEST")
        self.assertFalse(link.ready)
        events = [link.events.get_nowait() for _ in range(link.events.qsize())]
        self.assertEqual([e["event"] for e in events], ["connected", "snapshot", "error", "disconnected"])
        self.assertIn("restarted", events[2]["text"])

    def test_silent_port_retries_handshake_and_closes(self):
        link = BoardLink()
        with patch("backend.serial.Serial") as constructor, patch("backend.time.monotonic", side_effect=[0, 1, 6]):
            port = constructor.return_value
            port.read.return_value = b""
            link._run("TEST")
        self.assertEqual(sum(b"gui on" in call.args[0] for call in port.write.call_args_list), 2)
        self.assertFalse(link.ready)
        self.assertEqual(link.events.get_nowait()["event"], "error")
        self.assertEqual(link.events.get_nowait()["event"], "disconnected")
        port.close.assert_called_once()

    def test_utf8_fragmentation_and_multiline_sms(self):
        event = {"event": "sms", "to": "+70000000001", "text": 'Alert\nName: "Zoë" ⚠', "accelerated": False}
        data = ("noise\n@ALARM " + json.dumps(event, ensure_ascii=False) + "\r\n").encode()
        decoder = Decoder()
        result = []
        for byte in data:
            result += decoder.feed(bytes([byte]))
        self.assertEqual(result, [event])

    def test_console_errors_on_new_and_legacy_boards(self):
        # Protocol 1 tags from the original firmware in UTF-8.
        legacy_error = bytes.fromhex("5b d09e d0a8 d098 d091 d09a d090")
        legacy_busy = bytes.fromhex("5b d097 d090 d09d d0af d0a2 5d")
        for tag in (b"[ERROR]", b"[BUSY]", b"[I2C ERROR]", b"[NVS ERROR]", legacy_error + b"]",
                    legacy_error + b" NVS]", legacy_error + b" I2C]", legacy_busy):
            with self.subTest(tag=tag):
                line = tag + b" warning"
                events = Decoder().feed(b"[STATE] Monitoring\n" + line + b"\r\n")
                self.assertEqual(events, [{"event": "error", "text": line.decode("utf-8")}])

    def test_bad_json_does_not_break_next_message_and_buffer_is_bounded(self):
        decoder = Decoder()
        events = decoder.feed(b'@ALARM invalid\n@ALARM {"event":"reply","text":"OK"}\n')
        self.assertEqual([x["event"] for x in events], ["error", "reply"])
        self.assertEqual(decoder.feed(b"x" * 32769)[0]["event"], "error")
        self.assertEqual(len(decoder.buffer), 0)

    def test_phone_and_command_injection_validation(self):
        self.assertEqual(phone_number("8 (999) 123-45-67"), "+79991234567")
        for phone in ("79990000000,79991111111", "", "+123", "+79991234567\ncon TEST"):
            with self.assertRaises(ValueError):
                phone_number(phone)
        link = BoardLink()
        link.ready = True
        for command in ("ok\nsos", "sms +70000000001 " + "é" * 260):
            with self.assertRaises(ValueError):
                link.send(command)
        self.assertTrue(link.commands.empty())

    def test_sms_ru_uses_post_test_mode_and_checks_recipient(self):
        seen = []
        def open_request(req, timeout):
            seen.append(urllib.parse.parse_qs(req.data.decode()))
            self.assertEqual(req.full_url, "https://sms.ru/sms/send")
            self.assertEqual(req.method, "POST")
            self.assertNotIn("secret", req.full_url)
            return io.BytesIO(json.dumps({"status": "OK", "sms": {"79991234567": {
                "status": "OK", "status_code": 100, "sms_id": "test-id"}}}).encode())
        result = SmsRu("secret", "+79991234567", open_request).send("Test ✓", test=True)
        self.assertTrue(result["test"])
        self.assertEqual(seen[0]["test"], ["1"])
        self.assertEqual(seen[0]["msg"], ["Test ✓"])

    def test_sms_ru_rejects_per_recipient_failure_even_with_top_level_ok(self):
        def open_request(*args, **kwargs):
            return io.BytesIO(b'{"status":"OK","sms":{"79991234567":{"status":"ERROR","status_code":201}}}')
        with self.assertRaisesRegex(ValueError, "201"):
            SmsRu("secret", "+79991234567", open_request).send("Test ✓")

    def test_timeout_is_not_retried_or_reported_as_delivery(self):
        calls = []
        def fail(*args, **kwargs):
            calls.append(1)
            raise TimeoutError("sensitive detail")
        with self.assertRaisesRegex(ValueError, "Outcome unknown") as error:
            SmsRu("secret", "+79991234567", fail).send("Test ✓")
        self.assertEqual(len(calls), 1)
        self.assertNotIn("secret", str(error.exception))
        self.assertNotIn("sensitive", str(error.exception))

    def test_malformed_recipient_does_not_report_success(self):
        def malformed(*args, **kwargs):
            return io.BytesIO(b'{"status":"OK","sms":{"79991234567":[]}}')
        with self.assertRaisesRegex(ValueError, "Outcome unknown"):
            SmsRu("secret", "+79991234567", malformed).send("Test ✓")

    def test_spending_limit_reserves_attempts_and_uses_real_time(self):
        now = [0]
        budget = SendBudget(lambda: now[0])
        budget.reserve()
        with self.assertRaises(ValueError):
            budget.reserve()
        for i in range(1, 10):
            now[0] = i * 60
            budget.reserve()
        now[0] = 6000
        with self.assertRaises(ValueError):
            budget.reserve()


if __name__ == "__main__":
    unittest.main()
