"""Device and phone windows for the USB bench. Run start.cmd in this folder."""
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
STATES = ("Setup required", "Monitoring", "Are you OK?", "Monitoring paused", "No activity", "Help needed — SOS")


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
        root.title("Device — Alarm")
        root.configure(bg=BG)
        root.geometry("470x880+80+40")
        root.minsize(450, 860)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.build_device()
        self.build_phone()
        self.root.after(70, self.poll)
        self.add_message("Bench ready", "Connect the board to see its messages here. Send OK to acknowledge an alert.", "system")
        self.log_sms("app_started forwarding=0")

    def build_device(self):
        top = tk.Frame(self.root, bg=BG, padx=20, pady=10)
        top.pack(fill="x")
        label(top, "ALARM / Device prototype", font=("Segoe UI", -15, "bold")).pack(anchor="w")
        row = tk.Frame(top, bg=BG)
        row.pack(fill="x", pady=(10, 0))
        self.ports = ttk.Combobox(row, textvariable=self.port, values=self.link.ports(), width=9, state="readonly", font=FONT)
        self.ports.pack(side="left")
        button(row, "Phone", lambda: self.phone.deiconify(), color="#506a60", pady=5, padx=8).pack(side="left", padx=8)
        self.connect_button = button(row, "Connect", self.toggle_connection, pady=5)
        self.connect_button.pack(side="right")
        self.connection_label = label(top, "USB disconnected", font=SMALL)
        self.connection_label.pack(anchor="w", pady=(6, 0))

        body = tk.Frame(self.root, bg=PAPER, padx=24, pady=12, highlightbackground="#d2dcd5", highlightthickness=1)
        body.pack(fill="both", expand=True, padx=20, pady=(0, 12))
        display = tk.Frame(body, bg="#183d32", padx=18, pady=17)
        display.pack(fill="x")
        self.state_label = tk.Label(display, text="Waiting for the board", bg="#183d32", fg="#f1f9f4", font=("Segoe UI", -21, "bold"))
        self.state_label.pack(anchor="w")
        self.timer_title = tk.Label(display, text="Time until reminder", bg="#183d32", fg="#b1cec0", font=SMALL)
        self.timer_title.pack(anchor="w", pady=(12, 0))
        self.timer = tk.Label(display, text="— — : — —", bg="#183d32", fg="white", font=("Consolas", -38))
        self.timer.pack(anchor="w")
        self.activity = tk.Label(display, text="Data from the ESP32-S3", bg="#183d32", fg="#b1cec0", font=SMALL)
        self.activity.pack(anchor="w")

        self.physical = tk.Frame(body, bg=PAPER)
        self.virtual = tk.Frame(body, bg=PAPER)
        self.virtual.pack(fill="x")
        self.build_panel()
        body = self.virtual
        self.ok_button = button(body, "I’M OK", lambda: self.send("ok"), font=("Segoe UI", -20, "bold"), pady=19)
        self.ok_button.pack(fill="x", pady=(20, 10))
        self.sos_button = button(body, "SOS  ·  Hold for 2 seconds", color=RED, pady=14)
        self.sos_button.pack(fill="x")
        self.sos_button.bind("<ButtonPress-1>", lambda e: self.send("button sos down"))
        self.sos_button.bind("<ButtonRelease-1>", lambda e: self.release_sos())
        self.sos_button.bind("<Leave>", lambda e: self.release_sos())
        label(body, "A short tap on SOS will not raise an alert.", font=SMALL).pack(pady=(6, 12))

        label(body, "Motion in the room", font=("Segoe UI", -15, "bold")).pack(anchor="w")
        for text, value in (("Someone is moving", True), ("Empty room", False)):
            tk.Radiobutton(body, text=text, variable=self.presence, value=value, command=self.change_presence,
                bg=PAPER, fg=INK, activebackground=PAPER, selectcolor=PAPER, font=FONT, anchor="w").pack(fill="x", pady=2)
        label(body, "During motion, the sensor pulses every 6 seconds.", font=SMALL).pack(anchor="w", pady=(3, 13))
        row = tk.Frame(body, bg=PAPER)
        row.pack(fill="x")
        tk.Checkbutton(row, text="Network on", variable=self.network, command=self.change_network,
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(side="left")
        tk.Checkbutton(row, text="PC sound", variable=self.sound, bg=PAPER, fg=INK,
            selectcolor=PAPER, font=FONT).pack(side="right")
        label(body, "Advance test time", font=("Segoe UI", -15, "bold")).pack(anchor="w", pady=(14, 8))
        controls = tk.Frame(body, bg=PAPER)
        controls.pack(fill="x")
        for text, value in (("+ 1 hour", "1h"), ("+ 24 hours", "24h"), ("+ 15 min", "15m")):
            button(controls, text, lambda v=value: self.warp(v), color="#506a60", padx=8, pady=7).pack(side="left", expand=True, fill="x", padx=2)
        self.warp_status = label(body, "Advancing time turns off paid forwarding.", font=SMALL)
        self.warp_status.pack(anchor="w", pady=(6, 0))
        self.notice = label(self.root, "Virtual inputs. The board makes alert decisions.", font=SMALL, wraplength=430)
        self.notice.pack(fill="x", padx=20, pady=(0, 12))

    def build_panel(self):
        frame = self.physical
        self.panel_status = label(frame, font=("Segoe UI", -17, "bold"))
        self.panel_status.pack(anchor="w", pady=(18, 6))
        self.pins = label(frame, justify="left", anchor="w", wraplength=340)
        self.pins.pack(fill="x")
        self.counts = label(frame, font=SMALL)
        self.counts.pack(anchor="w", pady=6)
        label(frame, "Release both buttons after connecting. Hold SOS for 2 seconds to raise an alert.",
              font=SMALL, wraplength=330, justify="left").pack(anchor="w")
        self.motion_switch = tk.Checkbutton(frame, text="Monitor motion", variable=self.motion_enabled,
            command=lambda: self.send("con MOTION " + ("ON" if self.motion_enabled.get() else "OFF")),
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT)
        self.motion_switch.pack(anchor="w", pady=(12, 0))
        label(frame, "Check P2 before enabling. Two pulses within 2 minutes confirm activity.",
              font=SMALL, wraplength=330, justify="left").pack(anchor="w")
        tk.Checkbutton(frame, text="Simulated phone connected", variable=self.network,
            command=self.change_network, bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(anchor="w", pady=(10, 0))
        tk.Checkbutton(frame, text="PC sound", variable=self.sound, bg=PAPER, fg=INK,
            selectcolor=PAPER, font=FONT).pack(anchor="w")

    def update_panel(self, event):
        panel = event.get("pcf8574")
        if panel is None:
            if self.physical.winfo_manager():
                self.physical.pack_forget()
                self.virtual.pack(fill="x")
                self.sms_button.configure(state="normal")
            if self.setup_needed:
                self.notice.configure(text="Virtual inputs. The board makes alert decisions.", fg=MUTED)
            return
        if self.virtual.winfo_manager():
            self.virtual.pack_forget()
            self.physical.pack(fill="x")
            self.sms_button.configure(state="disabled")
            self.notice.configure(text="Physical inputs. Messages stay on this PC.", fg=MUTED)
        self.motion_enabled.set(event.get("motion_enabled", False))
        self.motion_switch.configure(state="normal" if panel["pir_ready"] or self.motion_enabled.get() else "disabled")
        address = f'PCF8574  ·  0x{panel["address"]:02X}'
        self.counts.configure(text=f'Since startup   OK  {panel["ok_count"]}     SOS  {panel["sos_count"]}     PIR pulses  {panel["pir_count"]}')
        if not panel["online"]:
            self.panel_status.configure(text=address + "  ·  offline", fg=RED)
            self.pins.configure(text="Buttons and sensor unavailable. Disconnect power before checking the wiring and address.", fg=RED)
            return
        self.panel_status.configure(text=address + "  ·  online", fg=GREEN)
        port = panel["port"]
        ok = "released" if port & 1 else "pressed"
        sos = "released" if port & 2 else "pressed"
        if panel["pir_ready"]:
            pir = "motion" if port & 4 else "idle"
        else:
            pir = f"P2 = {int(bool(port & 4))} · 30 s warmup, then wait for low"
        active = [name for bit, name in ((8, "green"), (16, "red"), (32, "buzzer")) if not port & bit]
        self.pins.configure(text=f"OK {ok}   ·   SOS {sos}\nPIR · {pir}\nOutputs · {', '.join(active) or 'off'}", fg=INK)

    def build_phone(self):
        self.phone = tk.Toplevel(self.root)
        if self.hidden:
            self.phone.withdraw()
        self.phone.title("Phone — Alarm")
        self.phone.configure(bg="#f4f7f5")
        self.phone.geometry("470x810+580+70")
        self.phone.minsize(440, 700)
        self.phone.protocol("WM_DELETE_WINDOW", self.phone.withdraw)
        self.root.bind("<F2>", lambda e: self.phone.deiconify())
        head = tk.Frame(self.phone, bg="#183d32", padx=20, pady=18)
        head.pack(fill="x")
        tk.Label(head, text="Messages", fg="white", bg="#183d32", font=("Segoe UI", -25, "bold")).pack(anchor="w")
        tk.Label(head, text="Alarm button", fg="#c0d8ca", bg="#183d32", font=FONT).pack(anchor="w", pady=(4, 0))
        bar = tk.Frame(self.phone, bg="#e6eee8", padx=14, pady=8)
        bar.pack(fill="x")
        self.mode_label = label(bar, "Local messages · free", font=SMALL)
        self.mode_label.pack(side="left")
        self.sms_button = button(bar, "SMS.ru…", self.sms_settings, color="#506a60", pady=5, padx=8)
        self.sms_button.pack(side="right")
        contact_row = tk.Frame(self.phone, bg="#f4f7f5", padx=14, pady=8)
        contact_row.pack(fill="x")
        label(contact_row, "Reply as", font=SMALL).pack(side="left", padx=(0, 8))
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
        for text, cmd in (("Acknowledge (OK)", "OK"), ("Status", "STATUS"), ("Test", "TEST")):
            button(shortcuts, text, lambda c=cmd: self.send_sms(c), color="#506a60", padx=8, pady=6).pack(side="left", padx=(0, 5))
        line = tk.Frame(foot, bg="#f4f7f5")
        line.pack(fill="x")
        self.sms_text = tk.Entry(line, font=FONT, relief="solid", bd=1)
        self.sms_text.pack(side="left", fill="x", expand=True, ipady=9)
        self.sms_text.bind("<Return>", lambda e: self.send_sms())
        button(line, "Send", self.send_sms, pady=8).pack(side="right", padx=(8, 0))
        label(foot, "Replies from this window go to the board over USB.", font=SMALL).pack(anchor="w", pady=(8, 0))
        button(foot, "Answer simulated call", lambda: self.send("answer"), color="#506a60", pady=5).pack(fill="x", pady=(8, 0))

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
            self.connection_label.configure(text="Checking the board…")
            self.connect_button.configure(text="Cancel")
        except ValueError as exc:
            self.notice.configure(text=str(exc), fg=RED)

    def change_presence(self):
        if self.presence.get():
            self.send("con MOTION ON")
        self.send("presence " + ("on" if self.presence.get() else "off"))

    def change_network(self):
        if not self.network.get():
            self.disable_paid("Network off. Queued messages will stay on the bench.")
        self.send("net " + ("on" if self.network.get() else "off"))

    def warp(self, amount):
        self.disable_paid("Time jump requested. Live SMS is off.")
        self.send("wait " + amount)

    def disable_paid(self, reason):
        if self.forward_id and self.link.ready:
            self.send("forward off")
        self.forward_id = ""
        if self.paid.get():
            self.paid.set(False)
            self.log_sms("forwarding_disabled")
            self.add_message("SMS.ru", reason, "system")
        self.mode_label.configure(text="Local messages · free")

    def arm_forwarding(self):
        if "pcf8574" in self.snapshot:
            raise ValueError("The PCF8574 build supports only the simulated phone.")
        if "can_arm" not in self.snapshot:
            raise ValueError("Update the USB firmware to use paid forwarding.")
        if self.snapshot.get("accelerated"):
            raise ValueError("After advancing time, press I’M OK on the device.")
        if not self.link.ready or self.snapshot.get("can_arm") is not True:
            raise ValueError("Enable the network and wait for monitoring to resume with an empty queue.")
        # The session ID distinguishes new events from messages already queued on the PC.
        self.forward_id = str(time.monotonic_ns())
        self.paid.set(False)
        if not self.send("forward " + self.forward_id):
            self.forward_id = ""
            raise ValueError("The board did not accept the request to enable forwarding.")
        self.mode_label.configure(text="Waiting for board confirmation…")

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
            self.add_message(f"You · {phone}", text, "tx")
            self.sms_text.delete(0, "end")

    def update_snapshot(self, event):
        self.snapshot = event
        state = event.get("state", 0)
        if not isinstance(state, int) or state not in range(6):
            return
        self.state_label.configure(text=STATES[state], fg="#ffc3b5" if state >= 4 else "#f1f9f4")
        self.timer.configure(text=duration(event.get("remaining_ms", 0)) if state in (1, 2, 3) else "— — : — —")
        self.timer_title.configure(text="Time until alert" if state == 2 else "Time until monitoring resumes" if state == 3 else "Time until reminder")
        if event.get("state_write_failed"):
            self.activity.configure(text="State not saved. Retrying. Keep power connected.", fg="#ffc3b5")
        else:
            self.activity.configure(text="Time since last activity " + duration(event.get("since_activity_ms", 0)), fg="#b1cec0")
        self.presence.set(event.get("presence", False))
        self.network.set(event.get("network", True))
        self.update_panel(event)
        warp_status = "Advancing time turns off paid forwarding."
        if event.get("busy"):
            warp_status = "Advancing time…"
        elif event.get("accelerated"):
            warp_status = "Press I’M OK before enabling forwarding."
        self.warp_status.configure(text=warp_status)
        if "pcf8574" in event:
            if self.forward_id or self.paid.get():
                self.disable_paid("The PCF8574 build supports only the simulated phone.")
        elif event.get("busy") or event.get("accelerated") or not event.get("network", True):
            self.disable_paid("Time advanced or network offline. Live SMS is off.")
        elif self.forward_id and self.link.ready and event.get("forward_id") == self.forward_id:
            self.paid.set(True)
            self.mode_label.configure(text="SMS.ru → " + self.phone_number.get())
        elif self.paid.get():
            self.disable_paid("The board turned off forwarding.")
        contacts = event.get("contacts", [])
        phones = [c["phone"] for c in contacts]
        self.contacts.configure(values=phones)
        if self.setup_needed and phones and self.contact.get() not in phones:
            self.contact.set(next((c["phone"] for c in contacts if c.get("admin")), phones[0]))
        if self.setup_needed:
            self.setup_needed = False
            if not contacts:
                self.send("con ADD +70000000001 ADMIN Test")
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
                    self.connect_button.configure(text="Disconnect")
                    self.connection_label.configure(text=f"Board connected · {e['port']}", fg=GREEN)
                    self.notice.configure(text="Detecting board inputs…", fg=MUTED)
                elif kind == "disconnected":
                    self.log_sms("board_disconnected")
                    self.connecting = False
                    self.disable_paid("USB disconnected. Live SMS is off.")
                    self.connect_button.configure(text="Connect")
                    self.connection_label.configure(text="USB disconnected", fg=RED)
                    self.state_label.configure(text="Board disconnected")
                    self.activity.configure(text="No data", fg="#b1cec0")
                    self.timer.configure(text="— — : — —")
                    self.snapshot = {}
                    self.setup_needed = False
                    self.update_panel({})
                    self.notice.configure(text="Connect the board to resume testing.", fg=MUTED)
                    self.ports.configure(values=self.link.ports())
                elif kind == "snapshot":
                    self.update_snapshot(e)
                elif kind == "sms":
                    self.add_message("Device → " + e["to"], e["text"])
                    self.log_sms(f"board_sms forwarding={int(self.paid.get())} accelerated={int(bool(e.get('accelerated')))}")
                    if (self.link.ready and self.paid.get() and self.forward_id
                            and e.get("forward_id") == self.forward_id and e.get("accelerated") is False):
                        self.cloud_send(e["text"])
                elif kind == "call":
                    self.add_message("Simulated call", "The device is calling " + e["to"], "system")
                elif kind == "reply":
                    self.notice.configure(text=e["text"], fg=MUTED)
                elif kind == "error":
                    if self.forward_id:
                        self.disable_paid("USB error. Paid forwarding is off.")
                    self.notice.configure(text=e["text"], fg=RED)
                    self.add_message("Bench", e["text"], "system")
                elif kind == "cloud_done":
                    self.cloud_busy = False
                    self.add_message("SMS.ru", e["text"], "system")
        self.root.after(70, self.poll)

    def sms_settings(self):
        if self.api_dialog and self.api_dialog.winfo_exists():
            self.api_dialog.lift()
            return
        win = self.api_dialog = tk.Toplevel(self.root)
        win.title("SMS.ru settings")
        win.configure(bg=PAPER)
        win.geometry("485x470")
        win.transient(self.phone)
        box = tk.Frame(win, bg=PAPER, padx=24, pady=20)
        box.pack(fill="both", expand=True)
        label(box, "Send real texts to your phone", font=("Segoe UI", -20, "bold")).pack(anchor="w", pady=(0, 12))
        label(box, "Recipient number").pack(anchor="w")
        phone = tk.Entry(box, textvariable=self.phone_number, font=FONT)
        phone.pack(fill="x", ipady=6, pady=(4, 12))
        label(box, "SMS.ru API key (api_id)").pack(anchor="w")
        key = tk.Entry(box, show="●", font=FONT)
        key.insert(0, self.cloud_key)
        key.pack(fill="x", ipady=6, pady=(4, 6))
        label(box, "The key stays in memory until you close the app.", font=SMALL).pack(anchor="w")
        enabled = tk.BooleanVar(value=self.paid.get())
        tk.Checkbutton(box, text="Enable paid forwarding to my number", variable=enabled,
            bg=PAPER, fg=INK, selectcolor=PAPER, font=FONT).pack(anchor="w", pady=(16, 8))
        label(box, "One SMS per minute, up to 10 per session.\nTime jumps, network loss and USB loss stop forwarding.\nThis bench cannot receive replies through SMS.ru.",
            justify="left", font=SMALL).pack(anchor="w")

        def apply(test=False):
            try:
                client = SmsRu(key.get(), self.phone_number.get())
                if enabled.get() and not self.link.ready:
                    raise ValueError("Connect the board first.")
                if enabled.get() and self.snapshot.get("busy"):
                    raise ValueError("Wait for the time jump to finish.")
                self.cloud_key = key.get().strip()
                self.phone_number.set("+" + client.phone)
                CONFIG.parent.mkdir(parents=True, exist_ok=True)
                CONFIG.write_text(json.dumps({"phone": self.phone_number.get(), "port": self.port.get()}), encoding="utf-8")
                if test:
                    self.cloud_send("Alarm button prototype test", test=True)
                    return
                if enabled.get():
                    self.arm_forwarding()
                else:
                    self.disable_paid("Paid forwarding is off.")
                self.log_sms(f"settings_saved forwarding={int(enabled.get())}")
                win.destroy()
            except (ValueError, OSError) as exc:
                messagebox.showerror("SMS.ru settings", str(exc), parent=win)
        button(box, "Test API without sending an SMS", lambda: apply(True), color="#506a60", pady=7).pack(fill="x", pady=(14, 8))
        button(box, "Save settings", apply).pack(fill="x")

    def cloud_send(self, text, test=False):
        if "pcf8574" in self.snapshot:
            return
        mode = "test" if test else "live"
        try:
            if self.cloud_busy:
                raise ValueError("The previous SMS.ru request is still in progress. The new message was not sent.")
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
                msg = "The API accepted the test. No SMS was sent or charged." if test else (
                    "SMS.ru accepted the message. ID " + result["id"] + ". Delivery to the phone is unconfirmed.")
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
