#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Boots the image in QEMU and uses it like a person would.

Unlocks with a swipe, opens Terminal, types a command on the on-screen keyboard,
powers off from that command, boots again and checks the typed command's file
survived. Screenshots go to the output directory.

usage: qemu_smoke.py [output dir]   (after fetch_kernel.sh and build_image.sh)
"""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 393.0, 852.0
PANEL = (400, 852)  # what run_qemu_arm64.sh asks virtio-gpu for


class Phone:
    def __init__(self, out, extra=()):
        self.dir = tempfile.mkdtemp(prefix="bsios-qemu-")
        self.log_path = os.path.join(out, "serial.log")
        self.log = open(self.log_path, "ab")
        qmp = os.path.join(self.dir, "qmp")
        cmd = [os.path.join(ROOT, "scripts/run_qemu_arm64.sh"), "-display", "none", "-no-reboot", "-qmp", f"unix:{qmp},server=on,wait=off", *extra]
        self.start = os.path.getsize(self.log_path)
        self.proc = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)
        for _ in range(100):
            try:
                self.sock = socket.socket(socket.AF_UNIX)
                self.sock.connect(qmp)
                break
            except OSError:
                if self.proc.poll() is not None:
                    sys.exit("QEMU did not start:\n" + self.serial())
                time.sleep(0.2)
        self.rx = self.sock.makefile("r")
        self.rx.readline()
        self.qmp("qmp_capabilities")

    def qmp(self, command, **args):
        self.sock.sendall(json.dumps({"execute": command, "arguments": args}).encode() + b"\n")
        while True:
            reply = json.loads(self.rx.readline())
            if "return" in reply:
                return reply["return"]
            if "error" in reply:
                raise RuntimeError(reply["error"])

    def serial(self):
        with open(self.log_path, "rb") as f:
            f.seek(self.start)
            return f.read().decode(errors="replace").replace("\r", "")

    def wait_serial(self, pattern, timeout):
        end = time.time() + timeout
        while time.time() < end:
            if re.search(pattern, self.serial()):
                return
            if self.proc.poll() is not None:
                break
            time.sleep(0.5)
        sys.exit(f"Never saw {pattern!r} on the serial console:\n" + self.serial()[-3000:])

    def send(self, x=None, y=None, button=None):
        events = []
        if x is not None:
            scale = min(PANEL[0] / W, PANEL[1] / H)
            ox, oy = (PANEL[0] - W * scale) / 2, (PANEL[1] - H * scale) / 2
            for axis, v in (("x", (x * scale + ox) / PANEL[0]), ("y", (y * scale + oy) / PANEL[1])):
                events.append({"type": "abs", "data": {"axis": axis, "value": int(v * 32767)}})
        if button is not None:
            events.append({"type": "btn", "data": {"down": button, "button": "left"}})
        self.qmp("input-send-event", events=events)

    def tap(self, x, y):
        self.send(x, y)
        self.send(x, y, True)
        time.sleep(0.12)
        self.send(x, y, False)
        time.sleep(0.25)

    def swipe(self, x0, y0, x1, y1, steps=12):
        self.send(x0, y0)
        self.send(x0, y0, True)
        for i in range(1, steps + 1):
            time.sleep(0.03)
            self.send(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps)
        time.sleep(0.05)
        self.send(x1, y1, False)
        time.sleep(1.0)

    def screenshot(self, path):
        time.sleep(1.0)
        self.qmp("screendump", filename=path, format="png")
        time.sleep(0.3)

    def type_osk(self, text):
        """Presses on-screen keyboard keys (layout from on_screen_keyboard.cpp)."""
        top, row_h, gap = 852 - 28 - 216, (216 - 5) / 4, 5
        rows = [("qwertyuiop", 4, 389), ("asdfghjkl", 22, 371), ("zxcvbnm", 59, 334)]
        for ch in text:
            if ch == " ":
                self.tap(210, top + gap + row_h * 3.5)
                continue
            if ch == "\n":
                self.tap(346, top + gap + row_h * 3.5)
                continue
            for r, (keys, x0, x1) in enumerate(rows):
                if ch in keys:
                    w = (x1 - x0 + gap) / len(keys)
                    self.tap(x0 + w * (keys.index(ch) + 0.45), top + gap + row_h * (r + 0.45))

    def type_keyboard(self, text):
        names = {" ": "spc", "\n": "ret", ".": "dot", "-": "minus", "/": "slash"}
        for ch in text:
            self.qmp("send-key", keys=[{"type": "qcode", "data": names.get(ch, ch)}])
            time.sleep(0.15)

    def power_off(self, timeout=60):
        self.type_osk("poweroff")
        try:
            self.type_osk("\n")
        except (OSError, ValueError):
            pass  # it can be gone before the finger lifts
        try:
            self.proc.wait(timeout)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            sys.exit("The device did not power off:\n" + self.serial()[-2000:])

    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()


def open_terminal(phone):
    phone.wait_serial(r"SpringBoard ready", 240)
    time.sleep(3)
    phone.swipe(196, 700, 196, 300)
    phone.tap(152, 103)
    time.sleep(1)


def main():
    out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "dist/qemu"))
    os.makedirs(out, exist_ok=True)
    data = os.path.join(ROOT, "dist/data.img")
    if os.path.exists(data):
        os.replace(data, data + ".saved")  # never touch a disk the user is using
    phone = None
    try:
        phone = Phone(out)
        phone.wait_serial(r"SpringBoard ready", 240)
        time.sleep(3)
        phone.screenshot(f"{out}/1-lock.png")
        phone.swipe(196, 700, 196, 300)
        phone.screenshot(f"{out}/2-home.png")
        phone.tap(152, 103)
        time.sleep(1)
        phone.tap(100, 797)  # command field
        time.sleep(1)
        phone.type_osk("mkdir keepsake\n")
        phone.type_osk("ls\n")
        time.sleep(1)
        phone.type_keyboard("net\n")  # DHCP through BriansSoftwareNet
        phone.wait_serial(r"DHCP bound IP: 10\.0\.2\.15", 30)
        time.sleep(2)
        phone.screenshot(f"{out}/3-terminal.png")
        phone.power_off()
        assert "App data on /dev/vda" in phone.serial(), "data disk was not mounted"
        assert "Kernel panic" not in phone.serial()

        phone = Phone(out)
        open_terminal(phone)
        phone.tap(100, 797)
        time.sleep(1)
        phone.type_osk("ls\n")
        phone.screenshot(f"{out}/4-after-reboot.png")
        phone.power_off()

        found = subprocess.run(["debugfs", "-R", "ls -p /sandbox_root/com.brianssoftware.terminal/Documents", data], capture_output=True, text=True)
        assert "keepsake" in found.stdout, "the typed command left nothing on the data disk: " + found.stdout + found.stderr
    finally:
        if phone:
            phone.close()
        if os.path.exists(data + ".saved"):
            os.replace(data + ".saved", data)
    print("QEMU smoke test passed: boot, touch, both keyboards, DHCP, power-off and persistence.")


if __name__ == "__main__":
    main()
