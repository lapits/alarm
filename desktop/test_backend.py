import io
import json
import unittest
import urllib.parse
from backend import Decoder, SmsRu, SendBudget, phone_number, BoardLink


class BackendTests(unittest.TestCase):
    def test_utf8_fragmentation_and_multiline_sms(self):
        event = {"event": "sms", "to": "+70000000001", "text": 'Тревога\nИмя: "Тест"', "accelerated": False}
        data = ("шум\n@ALARM " + json.dumps(event, ensure_ascii=False) + "\r\n").encode()
        decoder = Decoder()
        result = []
        for byte in data:
            result += decoder.feed(bytes([byte]))
        self.assertEqual(result, [event])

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
        for command in ("ok\nsos", "sms +70000000001 " + "я" * 260):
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
        result = SmsRu("secret", "+79991234567", open_request).send("Тест", test=True)
        self.assertTrue(result["test"])
        self.assertEqual(seen[0]["test"], ["1"])
        self.assertEqual(seen[0]["msg"], ["Тест"])

    def test_sms_ru_rejects_per_recipient_failure_even_with_top_level_ok(self):
        def open_request(*args, **kwargs):
            return io.BytesIO(b'{"status":"OK","sms":{"79991234567":{"status":"ERROR","status_code":201}}}')
        with self.assertRaisesRegex(ValueError, "201"):
            SmsRu("secret", "+79991234567", open_request).send("Тест")

    def test_timeout_is_not_retried_or_reported_as_delivery(self):
        calls = []
        def fail(*args, **kwargs):
            calls.append(1)
            raise TimeoutError("sensitive detail")
        with self.assertRaisesRegex(ValueError, "Исход неизвестен") as error:
            SmsRu("secret", "+79991234567", fail).send("Тест")
        self.assertEqual(len(calls), 1)
        self.assertNotIn("secret", str(error.exception))
        self.assertNotIn("sensitive", str(error.exception))

    def test_malformed_recipient_does_not_report_success(self):
        def malformed(*args, **kwargs):
            return io.BytesIO(b'{"status":"OK","sms":{"79991234567":[]}}')
        with self.assertRaisesRegex(ValueError, "исход неизвестен"):
            SmsRu("secret", "+79991234567", malformed).send("Тест")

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
