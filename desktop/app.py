"""Два окна макета: прибор и телефон. Запуск: start.cmd рядом с этим файлом."""
import json
from pathlib import Path
import queue
import threading
import time
import tkinter as tk
from tkinter import ttk, messagebox

from backend import BoardLink, SmsRu, SmsRuError, SendBudget, phone_number

BG = "#e8eeeb"
PAPER = "#f8faf8"
INK = "#18332c"
MUTED = "#63776f"
GREEN = "#26765a"
RED = "#b84343"
FONT = ("Segoe UI", -15)
SMALL = ("Segoe UI", -12)
CONFIG = Path(__file__).parent / ".local" / "settings.json"
SMS_LOG = CONFIG.with_name("sms-events.log")
STATES = ("Нужна настройка", "Всё спокойно", "Вы в порядке?", "Наблюдение на паузе", "Нет активности", "Нужна помощь — SOS")


def duration(ms):
    seconds = max(0, int(ms // 1000))
    return f"{seconds // 3600:02d}:{seconds // 60 % 60:02d}:{seconds % 60:02d}"


def label(parent, text="", **kw):
    options = dict(bg=parent.cget("bg"), fg=INK, font=FONT)
    options.update(kw)
    return tk.Label(parent, text=text, **options)


def button(parent, text, command=None, color=GREEN, **kw):
    options = dict(bg=color, fg="white", activebackground=color, activeforeground="white",
        relief="flat", bd=0, padx=12, pady=10, font=FONT, cursor="hand2")
    options.update(kw)
    return tk.Button(parent, text=text, command=command, **options)


class App:
    def __init__(self, root, hidden=False):
        self.root = root
        self.hidden = hidden
        if hidden:
            root.withdraw()
        self.link = BoardLink()
        self.snapshot = {}
        self.cloud_budget = SendBudget()
        self.cloud_busy = False
        self.cloud_key = ""
        self.cloud_events = queue.Queue()
        self.closed = False
        self.setup_needed = False
        self.last_beep = 0
        self.last_state = None
        self.log_rows = []
        self.api_dialog = None
        self.connecting = False
        self.settings_data = {}
        try:
            self.settings_data = json.loads(CONFIG.read_text(encoding="utf-8"))
            if not isinstance(self.settings_data, dict):
                self.settings_data = {}
        except (OSError, ValueError):
            pass
        self.port = tk.StringVar(value=self.settings_data.get("port", "COM8"))
        self.phone_number = tk.StringVar(value=self.settings_data.get("phone", ""))
        self.contact = tk.StringVar(value="+70000000001")
        self.presence = tk.BooleanVar(value=False)
        self.motion_enabled = tk.BooleanVar(value=False)
        self.network = tk.BooleanVar(value=True)
        self.sound = tk.BooleanVar(value=False)
        self.paid = tk.BooleanVar(value=False)
        self.forward_id = ""
        root.title("Прибор — Alarm")
        root.configure(bg=BG)
        root.geometry("470x880+80+40")
        root.minsize(450, 860)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.build_device()
        self.build_phone()
        self.root.after(70, self.poll)
        self.add_message("Стенд готов", "Подключите плату. Здесь появятся её сообщения. Для подтверждения тревоги отправьте OK.", "system")
        self.log_sms("app_started forwarding=0")

    def build_device(self):
        top = tk.Frame(self.root, bg=BG, padx=20, pady=14)
        top.pack(fill="x")
        label(top, "ALARM / макет прибора", font=("Segoe UI", -15, "bold")).pack(anchor="w")
        row = tk.Frame(top, bg=BG)
        row.pack(fill="x", pady=(10, 0))
        self.ports = ttk.Combobox(row, textvariable=self.port, values=self.link.ports(), width=9, state="readonly", font=FONT)
        self.ports.pack(side="left")
        button(row, "Телефон", lambda: self.phone.deiconify(), color="#506a60", pady=5, padx=8).pack(side="left", padx=8)
        self.connect_button = button(row, "Подключить", self.toggle_connection, pady=5)
        self.connect_button.pack(side="right")
        self.connection_label = label(top, "USB не подключён", font=SMALL)
        self.connection_label.pack(anchor="w", pady=(6, 0))

        body = tk.Frame(self.root, bg=PAPER, padx=24, pady=20, highlightbackground="#d2dcd5", highlightthickness=1)
        body.pack(fill="both", expand=True, padx=20, pady=(0, 12))
        display = tk.Frame(body, bg="#183d32", padx=18, pady=17)
        display.pack(fill="x")
        self.state_label = tk.Label(display, text="Ожидаем плату", bg="#183d32", fg="#f1f9f4", font=("Segoe UI", -21, "bold"))
        self.state_label.pack(anchor="w")
        self.timer_title = tk.Label(display, text="Время до предтревоги", bg="#183d32", fg="#b1cec0", font=SMALL)
        self.timer_title.pack(anchor="w", pady=(12, 0))
        self.timer = tk.Label(display, text="— — : — —", bg="#183d32", fg="white", font=("Consolas", -38))
        self.timer.pack(anchor="w")
        self.activity = tk.Label(display, text="Данные поступают с ESP32-S3", bg="#183d32", fg="#b1cec0", font=SMALL)
        self.activity.pack(anchor="w")

        self.physical = tk.Frame(body, bg=PAPER)
        self.virtual = tk.Frame(body, bg=PAPER)
        self.virtual.pack(fill="x")
        self.build_panel()
        body = self.virtual
        self.ok_button = button(body, "Я В ПОРЯДКЕ", lambda: self.send("ok"), font=("Segoe UI", -20, "bold"), pady=19)
        self.ok_button.pack(fill="x", pady=(20, 10))
        self.sos_button = button(body, "SOS  ·  удерживайте 2 секунды", color=RED, pady=14)
        self.sos_button.pack(fill="x")
        self.sos_button.bind("<ButtonPress-1>", lambda e: self.send("button sos down"))
        self.sos_button.bind("<ButtonRelease-1>", lambda e: self.release_sos())
        self.sos_button.bind("<Leave>", lambda e: self.release_sos())
        label(body, "Короткое нажатие SOS не вызывает тревогу", font=SMALL).pack(pady=(6, 12))

        label(body, "Движение в комнате", font=("Segoe UI", -15, "bold")).pack(anchor="w")
        for text, value in (("Человек двигается", True), ("Никого нет", False)):
            tk.Radiobutton(body, text=text, variable=self.presence, value=value, command=self.change_presence,
                bg=PAPER, fg=INK, activebackground=PAPER, selectcolor=PAPER, font=FONT, anchor="w").pack(fill="x", pady=2)
        label(body, "При движении датчик даёт импульсы каждые 6 с.", font=SMALL).pack(anchor="w", pady=(3, 13))
        row = tk.Frame(body, bg=PAPER)
        row.pack(fill="x")
        tk.Checkbutton(row, text="Связь есть", variable=self.network, command=self.change_network,
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(side="left")
        tk.Checkbutton(row, text="Звук на ПК", variable=self.sound, bg=PAPER, fg=INK,
            selectcolor=PAPER, font=FONT).pack(side="right")
        label(body, "Ускоренная проверка", font=("Segoe UI", -15, "bold")).pack(anchor="w", pady=(14, 8))
        controls = tk.Frame(body, bg=PAPER)
        controls.pack(fill="x")
        for text, value in (("+ 1 час", "1h"), ("+ 24 часа", "24h"), ("+ 15 мин", "15m")):
            button(controls, text, lambda v=value: self.warp(v), color="#506a60", padx=8, pady=7).pack(side="left", expand=True, fill="x", padx=2)
        self.warp_status = label(body, "При перемотке платная отправка выключается.", font=SMALL)
        self.warp_status.pack(anchor="w", pady=(6, 0))
        self.notice = label(self.root, "Кнопки и датчик виртуальные. Логика — на плате.", font=SMALL, wraplength=430)
        self.notice.pack(fill="x", padx=20, pady=(0, 12))

    def build_panel(self):
        frame = self.physical
        self.panel_status = label(frame, font=("Segoe UI", -17, "bold"))
        self.panel_status.pack(anchor="w", pady=(18, 6))
        self.pins = label(frame, justify="left", anchor="w", wraplength=340)
        self.pins.pack(fill="x")
        self.counts = label(frame, font=SMALL)
        self.counts.pack(anchor="w", pady=6)
        label(frame, "После подключения отпустите обе кнопки. Для SOS держите кнопку 2 с.",
              font=SMALL, wraplength=330, justify="left").pack(anchor="w")
        self.motion_switch = tk.Checkbutton(frame, text="Учитывать движение", variable=self.motion_enabled,
            command=lambda: self.send("con MOTION " + ("ON" if self.motion_enabled.get() else "OFF")),
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT)
        self.motion_switch.pack(anchor="w", pady=(12, 0))
        label(frame, "Включайте после проверки P2. Два импульса за 2 минуты подтвердят активность.",
              font=SMALL, wraplength=330, justify="left").pack(anchor="w")
        tk.Checkbutton(frame, text="Связь с виртуальным телефоном", variable=self.network,
            command=self.change_network, bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(anchor="w", pady=(10, 0))
        tk.Checkbutton(frame, text="Звук на ПК", variable=self.sound, bg=PAPER, fg=INK,
            selectcolor=PAPER, font=FONT).pack(anchor="w")

    def update_panel(self, event):
        panel = event.get("pcf8574")
        if panel is None:
            if self.physical.winfo_manager():
                self.physical.pack_forget()
                self.virtual.pack(fill="x")
                self.sms_button.configure(state="normal")
            if self.setup_needed:
                self.notice.configure(text="Кнопки и датчик виртуальные. Логика — на плате.", fg=MUTED)
            return
        if self.virtual.winfo_manager():
            self.virtual.pack_forget()
            self.physical.pack(fill="x")
            self.sms_button.configure(state="disabled")
            self.notice.configure(text="Физические входы. Сообщения остаются на ПК.", fg=MUTED)
        self.motion_enabled.set(event.get("motion_enabled", False))
        self.motion_switch.configure(state="normal" if panel["pir_ready"] or self.motion_enabled.get() else "disabled")
        address = f'PCF8574  ·  0x{panel["address"]:02X}'
        self.counts.configure(text=f'С запуска   OK  {panel["ok_count"]}     SOS  {panel["sos_count"]}     Импульсы PIR  {panel["pir_count"]}')
        if not panel["online"]:
            self.panel_status.configure(text=address + "  ·  нет связи", fg=RED)
            self.pins.configure(text="Кнопки и датчик недоступны. Снимите питание перед проверкой проводов и адреса.", fg=RED)
            return
        self.panel_status.configure(text=address + "  ·  на связи", fg=GREEN)
        port = panel["port"]
        ok = "отпущена" if port & 1 else "нажата"
        sos = "отпущена" if port & 2 else "нажата"
        if panel["pir_ready"]:
            pir = "движение" if port & 4 else "покой"
        else:
            pir = f"P2 = {int(bool(port & 4))} · прогрев 30 с, затем ждём 0"
        active = [name for bit, name in ((8, "зелёный"), (16, "красный"), (32, "звук")) if not port & bit]
        self.pins.configure(text=f"OK {ok}   ·   SOS {sos}\nPIR · {pir}\nВыходы · {', '.join(active) or 'выключены'}", fg=INK)

    def build_phone(self):
        self.phone = tk.Toplevel(self.root)
        if self.hidden:
            self.phone.withdraw()
        self.phone.title("Телефон — Alarm")
        self.phone.configure(bg="#f4f7f5")
        self.phone.geometry("470x810+580+70")
        self.phone.minsize(440, 700)
        self.phone.protocol("WM_DELETE_WINDOW", self.phone.withdraw)
        self.root.bind("<F2>", lambda e: self.phone.deiconify())
        head = tk.Frame(self.phone, bg="#183d32", padx=20, pady=18)
        head.pack(fill="x")
        tk.Label(head, text="Сообщения", fg="white", bg="#183d32", font=("Segoe UI", -25, "bold")).pack(anchor="w")
        tk.Label(head, text="Тревожная кнопка", fg="#c0d8ca", bg="#183d32", font=FONT).pack(anchor="w", pady=(4, 0))
        bar = tk.Frame(self.phone, bg="#e6eee8", padx=14, pady=8)
        bar.pack(fill="x")
        self.mode_label = label(bar, "Локальный обмен · бесплатно", font=SMALL)
        self.mode_label.pack(side="left")
        self.sms_button = button(bar, "SMS.ru…", self.sms_settings, color="#506a60", pady=5, padx=8)
        self.sms_button.pack(side="right")
        contact_row = tk.Frame(self.phone, bg="#f4f7f5", padx=14, pady=8)
        contact_row.pack(fill="x")
        label(contact_row, "Отвечать от", font=SMALL).pack(side="left", padx=(0, 8))
        self.contacts = ttk.Combobox(contact_row, textvariable=self.contact, values=[self.contact.get()], font=FONT, width=19)
        self.contacts.pack(side="left", fill="x", expand=True)

        chat = tk.Frame(self.phone, bg="#edf2ee")
        chat.pack(fill="both", expand=True)
        self.canvas = tk.Canvas(chat, bg="#edf2ee", bd=0, highlightthickness=0)
        scroll = ttk.Scrollbar(chat, orient="vertical", command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        self.canvas.pack(side="left", fill="both", expand=True)
        self.messages = tk.Frame(self.canvas, bg="#edf2ee")
        self.messages_id = self.canvas.create_window(0, 0, window=self.messages, anchor="nw")
        self.messages.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
        self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self.messages_id, width=e.width))
        self.canvas.bind("<MouseWheel>", lambda e: self.canvas.yview_scroll(-int(e.delta / 120), "units"))

        foot = tk.Frame(self.phone, bg="#f4f7f5", padx=14, pady=12)
        foot.pack(fill="x")
        shortcuts = tk.Frame(foot, bg="#f4f7f5")
        shortcuts.pack(fill="x", pady=(0, 8))
        for text, cmd in (("Подтвердить: OK", "OK"), ("Статус", "STATUS"), ("Тест", "TEST")):
            button(shortcuts, text, lambda c=cmd: self.send_sms(c), color="#506a60", padx=8, pady=6).pack(side="left", padx=(0, 5))
        line = tk.Frame(foot, bg="#f4f7f5")
        line.pack(fill="x")
        self.sms_text = tk.Entry(line, font=FONT, relief="solid", bd=1)
        self.sms_text.pack(side="left", fill="x", expand=True, ipady=9)
        self.sms_text.bind("<Return>", lambda e: self.send_sms())
        button(line, "Отправить", self.send_sms, pady=8).pack(side="right", padx=(8, 0))
        label(foot, "Ответы из этого окна поступают в плату локально.", font=SMALL).pack(anchor="w", pady=(8, 0))
        button(foot, "Ответить на виртуальный звонок", lambda: self.send("answer"), color="#506a60", pady=5).pack(fill="x", pady=(8, 0))

    def add_message(self, title, text, kind="rx"):
        row = tk.Frame(self.messages, bg="#edf2ee", padx=12, pady=6)
        row.pack(fill="x")
        bg = "#d9ebdf" if kind == "tx" else "white" if kind == "rx" else "#e4eae5"
        bubble = tk.Frame(row, bg=bg, padx=12, pady=10)
        bubble.pack(anchor="e" if kind == "tx" else "w")
        tk.Label(bubble, text=f"{title}  ·  {time.strftime('%H:%M')}", bg=bg, fg=MUTED, font=SMALL, anchor="w").pack(anchor="w")
        tk.Label(bubble, text=text, bg=bg, fg=INK, font=FONT, justify="left", wraplength=330).pack(anchor="w", pady=(5, 0))
        self.log_rows.append(row)
        if len(self.log_rows) > 100:
            self.log_rows.pop(0).destroy()
        self.root.after_idle(lambda: self.canvas.yview_moveto(1.0) if not self.closed else None)

    def log_sms(self, event):
        if self.hidden:
            return
        try:
            SMS_LOG.parent.mkdir(parents=True, exist_ok=True)
            with SMS_LOG.open("a", encoding="utf-8") as log:
                log.write(f"{time.strftime('%Y-%m-%dT%H:%M:%S%z')} {event}\n")
        except OSError:
            pass

    def send(self, command):
        try:
            self.link.send(command)
            if command == "button sos down":
                self.log_sms("sos_button_pressed")
            return True
        except ValueError as exc:
            if command == "button sos down":
                self.log_sms("sos_button_not_sent")
            self.notice.configure(text=str(exc), fg=RED)
            return False

    def release_sos(self):
        if self.link.ready:
            self.send("button sos up")

    def toggle_connection(self):
        if self.link.ready or self.connecting:
            self.link.close()
            return
        try:
            self.link.connect(self.port.get())
            self.connecting = True
            self.connection_label.configure(text="Проверяем плату…")
            self.connect_button.configure(text="Отменить")
        except ValueError as exc:
            self.notice.configure(text=str(exc), fg=RED)

    def change_presence(self):
        if self.presence.get():
            self.send("con MOTION ON")
        self.send("presence " + ("on" if self.presence.get() else "off"))

    def change_network(self):
        if not self.network.get():
            self.disable_paid("Сеть отключена. Очередь останется на стенде.")
        self.send("net " + ("on" if self.network.get() else "off"))

    def warp(self, amount):
        self.disable_paid("Перемотка: реальные SMS выключены.")
        self.send("wait " + amount)

    def disable_paid(self, reason):
        if self.forward_id and self.link.ready:
            self.send("forward off")
        self.forward_id = ""
        if self.paid.get():
            self.paid.set(False)
            self.log_sms("forwarding_disabled")
            self.add_message("SMS.ru", reason, "system")
        self.mode_label.configure(text="Локальный обмен · бесплатно")

    def arm_forwarding(self):
        if "pcf8574" in self.snapshot:
            raise ValueError("В сборке PCF8574 доступен только виртуальный телефон.")
        if "can_arm" not in self.snapshot:
            raise ValueError("Для платной пересылки нужна обновлённая USB-прошивка.")
        if self.snapshot.get("accelerated"):
            raise ValueError("После перемотки нажмите «Я в порядке» на приборе.")
        if not self.link.ready or self.snapshot.get("can_arm") is not True:
            raise ValueError("Включите сеть и дождитесь режима наблюдения с пустой очередью.")
        # Номер включения отличает новые события от уже находящихся в очереди ПК.
        self.forward_id = str(time.monotonic_ns())
        self.paid.set(False)
        if not self.send("forward " + self.forward_id):
            self.forward_id = ""
            raise ValueError("Плата не приняла запрос на включение пересылки.")
        self.mode_label.configure(text="Ожидаем подтверждения платы…")

    def send_sms(self, text=None):
        text = self.sms_text.get().strip() if text is None else text
        if not text:
            return
        try:
            phone = phone_number(self.contact.get())
        except ValueError as exc:
            self.notice.configure(text=str(exc), fg=RED)
            return
        if self.send(f"sms {phone} {text}"):
            self.add_message(f"Вы · {phone}", text, "tx")
            self.sms_text.delete(0, "end")

    def update_snapshot(self, event):
        self.snapshot = event
        state = event.get("state", 0)
        if not isinstance(state, int) or state not in range(6):
            return
        self.state_label.configure(text=STATES[state], fg="#ffc3b5" if state >= 4 else "#f1f9f4")
        self.timer.configure(text=duration(event.get("remaining_ms", 0)) if state in (1, 2, 3) else "— — : — —")
        self.timer_title.configure(text="Время до тревоги" if state == 2 else "До конца паузы" if state == 3 else "Время до предтревоги")
        if event.get("state_write_failed"):
            self.activity.configure(text="Сбой записи. Не отключайте питание.", fg="#ffc3b5")
        else:
            self.activity.configure(text="Без активности " + duration(event.get("since_activity_ms", 0)), fg="#b1cec0")
        self.presence.set(event.get("presence", False))
        self.network.set(event.get("network", True))
        self.update_panel(event)
        warp_status = "При перемотке платная отправка выключается."
        if event.get("busy"):
            warp_status = "Идёт перемотка…"
        elif event.get("accelerated"):
            warp_status = "Для пересылки сначала нажмите «Я в порядке»."
        self.warp_status.configure(text=warp_status)
        if "pcf8574" in event:
            if self.forward_id or self.paid.get():
                self.disable_paid("В сборке PCF8574 доступен только виртуальный телефон.")
        elif event.get("busy") or event.get("accelerated") or not event.get("network", True):
            self.disable_paid("Перемотка или отключение сети. Реальные SMS выключены.")
        elif self.forward_id and self.link.ready and event.get("forward_id") == self.forward_id:
            self.paid.set(True)
            self.mode_label.configure(text="SMS.ru → " + self.phone_number.get())
        elif self.paid.get():
            self.disable_paid("Плата отключила пересылку.")
        contacts = event.get("contacts", [])
        phones = [c["phone"] for c in contacts]
        self.contacts.configure(values=phones)
        if self.setup_needed and phones and self.contact.get() not in phones:
            self.contact.set(next((c["phone"] for c in contacts if c.get("admin")), phones[0]))
        if self.setup_needed:
            self.setup_needed = False
            if not contacts:
                self.send("con ADD +70000000001 ADMIN Тест")
            if "pcf8574" not in event:
                self.send("con MOTION ON")
                self.send("presence off")
        if self.sound.get() and event.get("buzzer", 0) and time.monotonic() - self.last_beep > 4:
            self.root.bell()
            self.last_beep = time.monotonic()
        self.last_state = state

    def poll(self):
        if self.closed:
            return
        for source in (self.link.events, self.cloud_events):
            for _ in range(100):
                try:
                    e = source.get_nowait()
                except queue.Empty:
                    break
                kind = e.get("event")
                if kind == "connected":
                    self.log_sms("board_connected")
                    self.connecting = False
                    self.setup_needed = True
                    self.connect_button.configure(text="Отключить")
                    self.connection_label.configure(text=f"Плата подключена · {e['port']}", fg=GREEN)
                    self.notice.configure(text="Определяем тип входов платы…", fg=MUTED)
                elif kind == "disconnected":
                    self.log_sms("board_disconnected")
                    self.connecting = False
                    self.disable_paid("USB отключён: реальные SMS выключены.")
                    self.connect_button.configure(text="Подключить")
                    self.connection_label.configure(text="USB не подключён", fg=RED)
                    self.state_label.configure(text="Нет связи с платой")
                    self.activity.configure(text="Нет данных", fg="#b1cec0")
                    self.timer.configure(text="— — : — —")
                    self.snapshot = {}
                    self.setup_needed = False
                    self.update_panel({})
                    self.notice.configure(text="Подключите плату, чтобы продолжить проверку.", fg=MUTED)
                    self.ports.configure(values=self.link.ports())
                elif kind == "snapshot":
                    self.update_snapshot(e)
                elif kind == "sms":
                    self.add_message("Прибор → " + e["to"], e["text"])
                    self.log_sms(f"board_sms forwarding={int(self.paid.get())} accelerated={int(bool(e.get('accelerated')))}")
                    if (self.link.ready and self.paid.get() and self.forward_id
                            and e.get("forward_id") == self.forward_id and e.get("accelerated") is False):
                        self.cloud_send(e["text"])
                elif kind == "call":
                    self.add_message("Виртуальный звонок", "Прибор звонит контакту " + e["to"], "system")
                elif kind == "reply":
                    self.notice.configure(text=e["text"], fg=MUTED)
                elif kind == "error":
                    if self.forward_id:
                        self.disable_paid("Ошибка USB. Платная отправка выключена.")
                    self.notice.configure(text=e["text"], fg=RED)
                    self.add_message("Стенд", e["text"], "system")
                elif kind == "cloud_done":
                    self.cloud_busy = False
                    self.add_message("SMS.ru", e["text"], "system")
        self.root.after(70, self.poll)

    def sms_settings(self):
        if self.api_dialog and self.api_dialog.winfo_exists():
            self.api_dialog.lift()
            return
        win = self.api_dialog = tk.Toplevel(self.root)
        win.title("Настройки SMS.ru")
        win.configure(bg=PAPER)
        win.geometry("485x470")
        win.transient(self.phone)
        box = tk.Frame(win, bg=PAPER, padx=24, pady=20)
        box.pack(fill="both", expand=True)
        label(box, "Настоящие SMS на ваш телефон", font=("Segoe UI", -20, "bold")).pack(anchor="w", pady=(0, 12))
        label(box, "Номер получателя").pack(anchor="w")
        phone = tk.Entry(box, textvariable=self.phone_number, font=FONT)
        phone.pack(fill="x", ipady=6, pady=(4, 12))
        label(box, "API-ключ SMS.ru (api_id)").pack(anchor="w")
        key = tk.Entry(box, show="●", font=FONT)
        key.insert(0, self.cloud_key)
        key.pack(fill="x", ipady=6, pady=(4, 6))
        label(box, "Ключ хранится только до закрытия приложения.", font=SMALL).pack(anchor="w")
        enabled = tk.BooleanVar(value=self.paid.get())
        tk.Checkbutton(box, text="Включить платную отправку на мой номер", variable=enabled,
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(anchor="w", pady=(16, 8))
        label(box, "Не чаще 1 SMS в минуту, до 10 за запуск.\nПеремотка, потеря сети и USB отключают отправку.\nОтветы с телефона через SMS.ru не принимаются.",
            justify="left", font=SMALL).pack(anchor="w")

        def apply(test=False):
            try:
                client = SmsRu(key.get(), self.phone_number.get())
                if enabled.get() and not self.link.ready:
                    raise ValueError("Сначала подключите плату.")
                if enabled.get() and self.snapshot.get("busy"):
                    raise ValueError("Дождитесь завершения перемотки.")
                self.cloud_key = key.get().strip()
                self.phone_number.set("+" + client.phone)
                CONFIG.parent.mkdir(parents=True, exist_ok=True)
                CONFIG.write_text(json.dumps({"phone": self.phone_number.get(), "port": self.port.get()}), encoding="utf-8")
                if test:
                    self.cloud_send("Проверка макета тревожной кнопки", test=True)
                    return
                if enabled.get():
                    self.arm_forwarding()
                else:
                    self.disable_paid("Платная отправка выключена.")
                self.log_sms(f"settings_saved forwarding={int(enabled.get())}")
                win.destroy()
            except (ValueError, OSError) as exc:
                messagebox.showerror("Настройки SMS.ru", str(exc), parent=win)
        button(box, "Проверить API без отправки SMS", lambda: apply(True), color="#506a60", pady=7).pack(fill="x", pady=(14, 8))
        button(box, "Сохранить настройки", apply).pack(fill="x")

    def cloud_send(self, text, test=False):
        if "pcf8574" in self.snapshot:
            return
        mode = "test" if test else "live"
        try:
            if self.cloud_busy:
                raise ValueError("Предыдущий запрос SMS.ru ещё выполняется. Новое сообщение не отправлено.")
            client = SmsRu(self.cloud_key, self.phone_number.get())
            if not test:
                self.cloud_budget.reserve()
            self.cloud_busy = True
        except ValueError as exc:
            self.log_sms(f"request_blocked mode={mode}")
            self.add_message("SMS.ru", str(exc), "system")
            return

        self.log_sms(f"request_started mode={mode}")

        def worker():
            try:
                result = client.send(text, test=test)
                self.log_sms(f"provider_accepted mode={mode}")
                msg = "API принял тест. SMS не отправлялась, баланс не расходуется." if test else (
                    "Принято сервисом, ID " + result["id"] + ". Доставка на телефон пока не проверена.")
            except SmsRuError as exc:
                self.log_sms(f"{exc.diagnostic} mode={mode}")
                msg = str(exc)
            except ValueError as exc:
                self.log_sms(f"request_outcome_unknown mode={mode}")
                msg = str(exc)
            self.cloud_events.put({"event": "cloud_done", "text": msg})
        threading.Thread(target=worker, daemon=True).start()

    def close(self):
        self.closed = True
        self.paid.set(False)
        self.link.close()
        if self.link.thread:
            self.link.thread.join(timeout=1.5)
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    App(root)
    root.mainloop()
