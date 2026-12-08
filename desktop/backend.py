"""USB и SMS.ru. Никаких правил тревоги: они выполняются на ESP32-S3."""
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


def phone_number(value):
    value = re.sub(r"[ ()-]", "", value.strip())
    if len(value) == 11 and value.startswith("8"):
        value = "7" + value[1:]
    if not re.fullmatch(r"\+?[1-9][0-9]{7,14}", value):
        raise ValueError("Укажите один номер в международном формате, например +79991234567.")
    return "+" + value.lstrip("+")


class Decoder:
    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data):
        self.buffer.extend(data)
        events = []
        while b"\n" in self.buffer:
            line, _, self.buffer = self.buffer.partition(b"\n")
            line = line.decode("utf-8", errors="replace").rstrip("\r")
            if not line:
                continue
            if line.startswith(PREFIX):
                try:
                    event = json.loads(line[len(PREFIX):])
                    if isinstance(event, dict) and event.get("event") in ("snapshot", "sms", "call", "reply"):
                        events.append(event)
                except ValueError:
                    events.append({"event": "error", "text": "Повреждён ответ платы."})
            elif line.startswith("[ОШИБКА") or line.startswith("[ЗАНЯТ]"):
                events.append({"event": "error", "text": line})
        if len(self.buffer) > 32768:
            self.buffer.clear()
            events.append({"event": "error", "text": "Слишком длинный ответ USB отброшен."})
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
            pass

    def connect(self, port):
        if self.thread and self.thread.is_alive():
            raise ValueError("Соединение уже открыто или закрывается.")
        self.stop.clear()
        self.ready = False
        self.commands = queue.Queue(maxsize=64)
        self.thread = threading.Thread(target=self._run, args=(port,), daemon=True)
        self.thread.start()

    def close(self):
        self.ready = False
        self.stop.set()

    def send(self, command):
        if not self.ready:
            raise ValueError("Плата не подключена. Подключите ESP-USB и нажмите «Подключить».")
        if any(c in command for c in "\r\n\0") or len(command.encode("utf-8")) > 512:
            raise ValueError("Команда должна быть одной строкой, не длиннее 512 байт.")
        try:
            self.commands.put_nowait(command)
        except queue.Full:
            raise ValueError("Очередь команд заполнена. Подождите ответ платы.") from None

    def _run(self, name):
        port = serial.Serial(port=None, baudrate=115200, timeout=0.05, write_timeout=1)
        port.dtr = False
        port.rts = False
        port.port = name
        decoder = Decoder()
        try:
            port.open()
            port.reset_input_buffer()
            port.write(b"gui on\n")
            started = last_snapshot = time.monotonic()
            next_poll = started + 1
            while not self.stop.is_set():
                for event in decoder.feed(port.read(4096)):
                    if event["event"] == "snapshot":
                        if event.get("mode") != "usb-bench" or event.get("protocol") != 1:
                            raise ValueError("На плате несовместимая версия USB-макета.")
                        last_snapshot = time.monotonic()
                        if not self.ready:
                            self.ready = True
                            self.emit({"event": "connected", "port": name})
                    self.emit(event)
                now = time.monotonic()
                if not self.ready and now - started > 5:
                    raise ValueError("Плата не отвечает протоколом GUI. Нужна обновлённая прошивка s3-bench.")
                if self.ready and now - last_snapshot > 6:
                    raise ValueError("Плата перестала отвечать. Переподключите USB.")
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
                # Отпустить виртуальную кнопку и остановить движение при закрытии интерфейса.
                try:
                    port.write(b"button sos up\npresence off\n")
                except (OSError, serial.SerialException):
                    pass
                port.close()
            self.ready = False
            self.emit({"event": "disconnected"})


class SmsRuError(ValueError):
    def __init__(self, message, diagnostic):
        super().__init__(message)
        self.diagnostic = diagnostic


class SmsRu:
    """Результат 100 означает принятие сервером, а не доставку абоненту."""
    def __init__(self, api_key, phone, opener=urllib.request.urlopen):
        if not api_key.strip():
            raise ValueError("Введите API-ключ SMS.ru.")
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
            # Не повторять: сервер мог принять SMS до разрыва соединения.
            raise SmsRuError("Ответ SMS.ru не получен. Исход неизвестен; автоматического повтора нет.",
                             "provider_response_unavailable") from None
        if not isinstance(data, dict):
            raise SmsRuError("Некорректный ответ SMS.ru; исход неизвестен.", "provider_response_invalid")
        item = data.get("sms", {}).get(self.phone, {}) if isinstance(data.get("sms"), dict) else {}
        if not isinstance(item, dict):
            raise SmsRuError("Некорректный ответ SMS.ru; исход неизвестен.", "provider_response_invalid")
        if data.get("status") != "OK" or item.get("status") != "OK" or item.get("status_code") != 100:
            code = item.get("status_code", data.get("status_code", "?"))
            if isinstance(code, str) and len(code) == 3 and code.isascii() and code.isdigit():
                code = int(code)
            if type(code) is not int or not 100 <= code <= 999:
                code = "unknown"
            raise SmsRuError(f"SMS.ru отклонил запрос, код {code}. Проверьте ключ, баланс и отправителя в кабинете.",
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
            raise ValueError("Достигнут лимит макета: 10 реальных отправок за запуск.")
        if self.last is not None and now - self.last < 60:
            raise ValueError("Ограничение макета: не чаще одной реальной SMS в минуту.")
        self.count += 1
        self.last = now
