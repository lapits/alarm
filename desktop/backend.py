"""USB and SMS.ru transport. The ESP32-S3 handles all alert decisions."""
import json
from pathlib import Path
import queue
import re
import sys
import threading
import time
import urllib.parse
import urllib.request

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".tools" / "esptool"))
import serial
from serial.tools import list_ports

PREFIX = "@ALARM "
CONSOLE_ERRORS = ("[ERROR", "[BUSY]", "[I2C ERROR]", "[NVS ERROR]")
# Wire markers from protocol 1 boards flashed before the English console update.
# The error marker also starts the longer NVS error tag.
LEGACY_ERROR = b"[\xd0\x9e\xd0\xa8\xd0\x98\xd0\x91\xd0\x9a\xd0\x90"
LEGACY_BUSY = b"[\xd0\x97\xd0\x90\xd0\x9d\xd0\xaf\xd0\xa2]"


def valid_panel(panel):
    return (isinstance(panel, dict) and type(panel.get("address")) is int
            and 0 <= panel["address"] <= 127
            and type(panel.get("online")) is bool and type(panel.get("pir_ready")) is bool
            and all(type(panel.get(k)) is int and panel[k] >= 0
                    for k in ("ok_count", "sos_count", "pir_count"))
            and "port" in panel
            and ((type(panel["port"]) is int and 0 <= panel["port"] <= 255)
                 if panel["online"] else panel["port"] is None))


def valid_event(event):
    if not isinstance(event, dict):
        return False
    kind = event.get("event")
    if kind == "snapshot":
        contacts = event.get("contacts")
        return (type(event.get("state")) is int and event["state"] in range(6)
                and ("pcf8574" not in event or valid_panel(event["pcf8574"]))
                and all(type(event.get(k)) is int and event[k] >= 0
                        for k in ("now_ms", "remaining_ms", "since_activity_ms"))
                and isinstance(contacts, list) and len(contacts) <= 5
                and all(isinstance(c, dict) and isinstance(c.get("phone"), str) for c in contacts))
    if kind in ("sms", "call") and not isinstance(event.get("to"), str):
        return False
    return kind == "call" or (kind in ("sms", "reply") and isinstance(event.get("text"), str))


def phone_number(value):
    value = re.sub(r"[ ()-]", "", value.strip())
    if len(value) == 11 and value.startswith("8"):
        value = "7" + value[1:]
    if not re.fullmatch(r"\+?[1-9][0-9]{7,14}", value):
        raise ValueError("Enter one international phone number, such as +79991234567.")
    return "+" + value.lstrip("+")


class Decoder:
    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data):
        self.buffer.extend(data)
        events = []
        while b"\n" in self.buffer:
            raw, _, self.buffer = self.buffer.partition(b"\n")
            line = raw.decode("utf-8", errors="replace").rstrip("\r")
            if not line:
                continue
            if line.startswith(PREFIX):
                try:
                    event = json.loads(line[len(PREFIX):])
                    if not valid_event(event):
                        raise ValueError()
                    events.append(event)
                except (ValueError, RecursionError):
                    events.append({"event": "error", "text": "Invalid board response."})
            elif line.startswith(CONSOLE_ERRORS) or raw.startswith((LEGACY_ERROR, LEGACY_BUSY)):
                events.append({"event": "error", "text": line})
        if len(self.buffer) > 32768:
            self.buffer.clear()
            events.append({"event": "error", "text": "Discarded an oversized USB response."})
        return events


class BoardLink:
    def __init__(self):
        self.events = queue.Queue(maxsize=1024)
        self.commands = queue.Queue(maxsize=64)
        self.stop = threading.Event()
        self.thread = None
        self.ready = False

    @staticmethod
    def ports():
        items = list(list_ports.comports())
        items.sort(key=lambda p: (p.vid != 0x303A, p.device))
        return [p.device for p in items]

    def emit(self, event):
        try:
            self.events.put_nowait(event)
        except queue.Full:
            # Disable forwarding before discarding the last known snapshot.
            self.close()
            while True:
                try:
                    self.events.get_nowait()
                except queue.Empty:
                    break
            self.events.put_nowait({"event": "error", "text": "USB queue full. Reconnect the board."})
            if event["event"] == "disconnected":
                self.events.put_nowait(event)

    def connect(self, port):
        if self.thread and self.thread.is_alive():
            raise ValueError("The connection is already open or closing.")
        self.stop.clear()
        self.ready = False
        self.events = queue.Queue(maxsize=1024)
        self.commands = queue.Queue(maxsize=64)
        self.thread = threading.Thread(target=self._run, args=(port,), daemon=True)
        self.thread.start()

    def close(self):
        self.ready = False
        self.stop.set()

    def send(self, command):
        if not self.ready:
            raise ValueError("Board disconnected. Plug in ESP-USB and select Connect.")
        if any(c in command for c in "\r\n\0") or len(command.encode("utf-8")) > 512:
            raise ValueError("Commands must fit on one line of at most 512 bytes.")
        try:
            self.commands.put_nowait(command)
        except queue.Full:
            raise ValueError("Command queue full. Wait for the board to reply.") from None

    def _run(self, name):
        port = serial.Serial(port=None, baudrate=115200, timeout=0.05, write_timeout=1)
        port.dtr = False
        port.rts = False
        port.port = name
        decoder = Decoder()
        try:
            port.open()
            port.reset_input_buffer()
            port.write(b"\ngui on\n")
            started = last_snapshot = time.monotonic()
            next_poll = started + 1
            last_ms = None
            while not self.stop.is_set():
                for event in decoder.feed(port.read(4096)):
                    if self.stop.is_set():
                        break
                    if event["event"] == "snapshot":
                        if event.get("mode") != "usb-bench" or event.get("protocol") != 1:
                            raise ValueError("The board uses an incompatible USB bench protocol.")
                        last_snapshot = time.monotonic()
                        if last_ms is not None and event["now_ms"] < last_ms:
                            raise ValueError("The board restarted. Reconnect it.")
                        last_ms = event["now_ms"]
                        if event.get("clock_synced") is False:
                            port.write(f"clock {time.time_ns() // 1_000_000}\n".encode("ascii"))
                        if not self.ready:
                            self.ready = True
                            self.emit({"event": "connected", "port": name})
                    if self.ready or event["event"] == "error":
                        self.emit(event)
                now = time.monotonic()
                if not self.ready and now - started > 5:
                    raise ValueError("No GUI protocol response. Check the s3-bench or s3-pcf8574 firmware.")
                if self.ready and now - last_snapshot > 6:
                    raise ValueError("The board stopped responding. Reconnect USB.")
                if not self.ready and now >= next_poll:
                    port.write(b"\ngui on\n")
                    next_poll = now + 1
                if self.ready:
                    for _ in range(8):
                        try:
                            command = self.commands.get_nowait()
                        except queue.Empty:
                            break
                        port.write((command + "\n").encode("utf-8"))
                    if now >= next_poll:
                        port.write(b"snapshot\n")
                        next_poll = now + 0.7
        except (OSError, serial.SerialException, ValueError) as exc:
            if not self.stop.is_set():
                self.emit({"event": "error", "text": str(exc)})
        finally:
            if port.is_open:
                # Release the virtual button and stop motion pulses when the app closes.
                try:
                    port.write(b"\nbutton sos up\npresence off\nforward off\n")
                except (OSError, serial.SerialException):
                    pass
                try:
                    port.close()
                except (OSError, serial.SerialException):
                    pass
            self.ready = False
            self.emit({"event": "disconnected"})


class SmsRuError(ValueError):
    def __init__(self, message, diagnostic):
        super().__init__(message)
        self.diagnostic = diagnostic


class SmsRu:
    """Status 100 confirms server acceptance. Delivery remains unverified."""
    def __init__(self, api_key, phone, opener=urllib.request.urlopen):
        if not api_key.strip():
            raise ValueError("Enter your SMS.ru API key.")
        self.api_key = api_key.strip()
        self.phone = phone_number(phone).lstrip("+")
        self.opener = opener

    def send(self, text, test=False):
        payload = {"api_id": self.api_key, "to": self.phone, "msg": text, "json": "1"}
        if test:
            payload["test"] = "1"
        req = urllib.request.Request("https://sms.ru/sms/send",
            data=urllib.parse.urlencode(payload).encode("utf-8"), method="POST")
        try:
            with self.opener(req, timeout=12) as response:
                data = json.loads(response.read(65536))
        except Exception:
            # The server may have accepted the SMS before the connection failed. Never retry.
            raise SmsRuError("No response from SMS.ru. Outcome unknown. No automatic retry.",
                             "provider_response_unavailable") from None
        if not isinstance(data, dict):
            raise SmsRuError("Invalid response from SMS.ru. Outcome unknown.", "provider_response_invalid")
        item = data.get("sms", {}).get(self.phone, {}) if isinstance(data.get("sms"), dict) else {}
        if not isinstance(item, dict):
            raise SmsRuError("Invalid response from SMS.ru. Outcome unknown.", "provider_response_invalid")
        if data.get("status") != "OK" or item.get("status") != "OK" or item.get("status_code") != 100:
            code = item.get("status_code", data.get("status_code", "?"))
            if isinstance(code, str) and len(code) == 3 and code.isascii() and code.isdigit():
                code = int(code)
            if type(code) is not int or not 100 <= code <= 999:
                code = "unknown"
            raise SmsRuError(f"SMS.ru rejected the request with code {code}. Check your API key, balance and sender settings.",
                             f"provider_rejected code={code}")
        return {"id": str(item.get("sms_id", "")), "test": test}


class SendBudget:
    def __init__(self, clock=time.monotonic):
        self.clock = clock
        self.count = 0
        self.last = None

    def reserve(self):
        now = self.clock()
        if self.count >= 10:
            raise ValueError("Limit reached. You can send up to 10 real texts per session.")
        if self.last is not None and now - self.last < 60:
            raise ValueError("Wait at least one minute between real texts.")
        self.count += 1
        self.last = now
