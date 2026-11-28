#!/usr/bin/env python3
"""Dev/QA control for the Tamagotchi board.

Usage (run with ~/.venvs/esp/bin/python):
  devctl.py build                 compile only
  devctl.py flash                 compile + upload
  devctl.py shot out.png          on-device screenshot (rendered with a round mask like the real panel)
  devctl.py tap X Y               simulated tap (screen coords 0..465)
  devctl.py hold X Y MS           simulated long press
  devctl.py drag X1 Y1 X2 Y2 MS   simulated drag (press moving from X1,Y1 to X2,Y2)
  devctl.py cmd "TEXT"            send an app command, print reply lines for ~1.5 s
  devctl.py log [SECONDS]         print serial output

Chain multiple steps: devctl.py tap 233 400 -- wait 0.5 -- shot a.png
Only ONE process may use the board at a time.
"""
import os
import subprocess
import sys
import time

import serial
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT = os.environ.get("TAMA_PORT", "/dev/cu.usbmodem1101")
FQBN = "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc"


def arduino(upload):
    args = ["arduino-cli", "compile", "--fqbn", FQBN, "--libraries", os.path.join(ROOT, "libs"),
            "--build-path", os.path.join(ROOT, "build"),
            # -O2: LVGL software rendering is ~2x faster than with the default -Os
            "--build-property", "compiler.optimization_flags=-O2",
            "--build-property", "compiler.optimization_flags.release=-O2",
            # bigger QSPI pixel batches = fewer polled transactions per flush (Arduino_GFX default 1024)
            "--build-property", "compiler.cpp.extra_flags=-DESP32QSPI_MAX_PIXELS_AT_ONCE=4096"]
    if upload:
        args += ["--upload", "-p", PORT]
    args.append(os.path.join(ROOT, "tamagotchi"))
    r = subprocess.run(args, capture_output=True, text=True)
    out = r.stdout + r.stderr
    keep = [l for l in out.splitlines() if "error" in l.lower() or "warning: unused" not in l and (
        "Sketch uses" in l or "Global variables" in l or "error" in l.lower() or "Hash of data" in l or "Failed" in l)]
    print("\n".join(keep) if r.returncode == 0 else out[-6000:])
    if r.returncode != 0:
        sys.exit(r.returncode)
    if upload:
        time.sleep(3)  # let it boot


def open_port():
    for _ in range(20):
        try:
            s = serial.Serial()
            s.port = PORT
            s.baudrate = 115200
            s.timeout = 2
            # NB: leave DTR/RTS at their defaults -- dropping both on open resets the ESP32-S3
            # (USB-Serial/JTAG) on macOS, which would reboot the app on every devctl call.
            s.open()
            s.reset_input_buffer()
            return s
        except serial.SerialException:
            time.sleep(0.5)
    sys.exit(f"cannot open {PORT}")


def send(s, text):
    s.write((text + "\n").encode())
    s.flush()


def read_reply(s, secs=1.5):
    end = time.time() + secs
    buf = b""
    while time.time() < end:
        n = s.in_waiting
        if n:
            buf += s.read(n)
        else:
            time.sleep(0.01)
    return buf.decode(errors="replace")


def shot(s, path):
    s.reset_input_buffer()
    send(s, "SHOT")
    deadline = time.time() + 10
    header = b""
    while time.time() < deadline:
        line = s.readline()
        if line.startswith(b"SHOT "):
            header = line
            break
    if not header:
        sys.exit("no SHOT header (is the firmware running with devhook?)")
    _, w, h, n = header.split()
    w, h, n = int(w), int(h), int(n)
    data = b""
    while len(data) < n and time.time() < deadline + 10:
        data += s.read(n - len(data))
    if len(data) != n:
        sys.exit(f"short read {len(data)}/{n}")
    s.readline(); s.readline()  # consume "\nEND\n"
    img = Image.new("RGB", (w, h))
    px = []
    for i in range(0, n, 2):
        v = data[i] | (data[i + 1] << 8)
        r, g, b = (v >> 11) & 0x1F, (v >> 5) & 0x3F, v & 0x1F
        px.append(((r * 527 + 23) >> 6, (g * 259 + 33) >> 6, (b * 527 + 23) >> 6))
    img.putdata(px)
    # The panel is round: black out what the user can't see.
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, w - 1, h - 1), fill=255)
    out = Image.new("RGB", (w, h), (0, 0, 0))
    out.paste(img, (0, 0), mask)
    out.save(path)
    print(f"saved {path} ({w}x{h})")


def main(argv):
    if not argv:
        print(__doc__)
        return
    if argv[0] in ("build", "flash"):
        arduino(argv[0] == "flash")
        argv = argv[1:]
        if argv and argv[0] == "--":
            argv = argv[1:]
        if not argv:
            return
    steps, cur = [], []
    for a in argv:
        if a == "--":
            steps.append(cur)
            cur = []
        else:
            cur.append(a)
    steps.append(cur)
    s = open_port()
    for st in steps:
        op = st[0]
        if op == "shot":
            shot(s, st[1])
        elif op == "tap":
            send(s, f"TAP {st[1]} {st[2]}"); print(read_reply(s, 0.4).strip())
        elif op == "drag":
            send(s, f"DRAG {st[1]} {st[2]} {st[3]} {st[4]} {st[5]}"); print(read_reply(s, 0.4).strip())
        elif op == "hold":
            send(s, f"HOLD {st[1]} {st[2]} {st[3]}"); print(read_reply(s, 0.4).strip())
        elif op == "cmd":
            send(s, st[1]); print(read_reply(s, float(st[2]) if len(st) > 2 else 1.5).strip())
        elif op == "wait":
            time.sleep(float(st[1]))
        elif op == "log":
            print(read_reply(s, float(st[1]) if len(st) > 1 else 5))
        else:
            sys.exit(f"unknown step {op}")
    s.close()


if __name__ == "__main__":
    main(sys.argv[1:])
