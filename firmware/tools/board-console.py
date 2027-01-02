"""USB bench console. The esptool installation in .tools already includes pyserial."""
import argparse
from pathlib import Path
import sys
import threading

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / ".tools" / "esptool"))
import serial


def main():
    parser = argparse.ArgumentParser(description="SIM-free alarm button console")
    parser.add_argument("--port", default="COM8")
    args = parser.parse_args()
    stop = threading.Event()
    with serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=2) as port:
        port.dtr = False
        port.rts = False
        port.port = args.port
        port.open()

        def read():
            pending = bytearray()
            try:
                while not stop.is_set():
                    data = port.read(1024)
                    if not data:
                        continue
                    pending.extend(data)
                    while b"\n" in pending:
                        line, _, pending = pending.partition(b"\n")
                        print(line.decode("utf-8", errors="replace").rstrip("\r"), flush=True)
                    if len(pending) > 8192:
                        print(pending.decode("utf-8", errors="replace"), flush=True)
                        pending.clear()
            except (serial.SerialException, OSError) as exc:
                if not stop.is_set():
                    print(f"USB disconnected: {exc}", flush=True)
                    stop.set()

        reader = threading.Thread(target=read, daemon=True)
        reader.start()
        print("USB bench. Type help for commands, state for status or quit to exit.")
        port.write(b"help\nstate\n")
        try:
            while not stop.is_set():
                command = input()
                if command.strip().lower() in ("quit", "exit"):
                    break
                payload = command.encode("utf-8")
                if len(payload) > 512:
                    print("Command exceeds 512 bytes. Shorten it and try again.")
                    continue
                port.write(payload + b"\n")
        except (EOFError, KeyboardInterrupt):
            pass
        finally:
            stop.set()
            reader.join(timeout=1)


if __name__ == "__main__":
    try:
        main()
    except serial.SerialException as exc:
        raise SystemExit(f"Could not open USB port: {exc}. Close other serial monitors and check the cable.")
