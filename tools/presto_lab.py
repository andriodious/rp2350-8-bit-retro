#!/usr/bin/env python3
"""Debug firmware driver. Addresses one explicit USB port or trusted LAN host."""
import argparse
import http.client
import ipaddress
import json
from pathlib import Path
import re
import struct
import time
import zlib

FRAME = 480 * 480 * 2
SIZES = {"shot": FRAME, "preview": 120*120*2}


def save_png(path, raw):
    side = 120 if len(raw)==SIZES["preview"] else 480
    if len(raw) != side*side*2:
        raise ValueError("expected square RGB565 image")
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    pixels = bytearray()
    for i, (v,) in enumerate(struct.iter_unpack("<H", raw)):
        if i % side == 0:
            pixels.append(0)
        r, g, b = v >> 11, (v >> 5) & 63, v & 31
        pixels.extend((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
    header = struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
           chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))
    with Path(path).open("xb") as f:
        f.write(png)


class Lab:
    def __init__(self, *, port=None, host=None, token=None):
        if bool(port) == bool(host):
            raise ValueError("choose one target")
        self.usb = None
        if port:
            import serial
            self.usb = serial.Serial(port, 115200, timeout=0.5, write_timeout=2, exclusive=True)
            time.sleep(.1)
            self.usb.reset_input_buffer()
        else:
            ip = ipaddress.IPv4Address(host)
            if not (ip.is_private and not ip.is_multicast and not ip.is_unspecified):
                raise ValueError("use a private LAN address")
            self.host = str(ip)
            self.token = Path(token).read_text().strip()
            if not re.fullmatch("[a-f0-9]{32}", self.token):
                raise ValueError("invalid token file")

    def close(self):
        if self.usb:
            self.usb.close()

    def _http(self, op):
        conn = http.client.HTTPConnection(self.host, timeout=10)
        try:
            conn.request("POST", "/api/lab", (self.token+" "+op).encode(),
                         {"Content-Type": "text/plain"})
            r = conn.getresponse()
            if r.status != 200:
                raise RuntimeError("lab HTTP %d" % r.status)
            if op in SIZES:
                if r.getheader("Content-Length") != str(SIZES[op]):
                    raise ValueError("unexpected frame size")
                return r.read(SIZES[op])
            return json.loads(r.read(2048))
        finally:
            conn.close()

    def _serial(self, op):
        s = self.usb
        s.write(("!lab " + op + "\n").encode())
        deadline = time.monotonic() + 6
        while time.monotonic() < deadline:
            line = s.readline(4096).strip()
            if line.startswith((b"ERROR", b"ERR", b"LAB ERR")):
                raise RuntimeError("lab request rejected")
            if op in SIZES and line == (b"SHOT 120 120" if op=="preview" else b"SHOT 480 480"):
                frame = bytearray()
                while len(frame) < SIZES[op] and time.monotonic() < deadline:
                    data = s.read(min(16384, SIZES[op]-len(frame)))
                    if not data:
                        break
                    frame.extend(data)
                return frame
            if op not in SIZES and line.startswith(b"LAB "):
                return {"ok": True} if line == b"LAB OK" else json.loads(line[4:])
        raise TimeoutError("no lab response")

    def request(self, op):
        if not re.fullmatch(r"(stats|shot|preview|release|reset|machine (?:a3000|master|beeb|c64|spectrum)|key [0-9]{1,3} [01]|(?:joy|mouse) -?[0-9]{1,5} -?[0-9]{1,5} [0-7])", op):
            raise ValueError("invalid lab command")
        result = self._serial(op) if self.usb else self._http(op)
        if op in SIZES:
            if len(result) != SIZES[op]:
                raise ValueError("short screenshot")
        elif op == "stats":
            if result.get("v") != 1 or "speed" not in result:
                raise ValueError("unexpected protocol")
        elif result.get("ok") is not True:
            raise RuntimeError("command not acknowledged")
        return result

    def transition(self, action):
        before = self.request("stats")
        target = before["machine"] if action == "reset" else action.split(" ",1)[1]
        if action != "reset" and target == before["machine"]:
            return before
        # Never retry a destructive command. Only retry read-only probes.
        self.request(action)
        until = time.monotonic() + 90
        time.sleep(3)
        last = None
        while time.monotonic() < until:
            try:
                if self.usb:
                    # Do not silently switch to another serial device.
                    self.usb.close()
                    self.usb.open()
                    time.sleep(.2)
                    self.usb.reset_input_buffer()
                current = self.request("stats")
                if current["machine"] == target:
                    if action != "reset" or current["us"] < before["us"]:
                        return current
                last = current
            except (OSError, RuntimeError, ValueError, http.client.HTTPException) as exc:
                last = str(exc)
            time.sleep(1)
        raise TimeoutError(f"Could not verify {target} on this address/port, last probe {last}")

    def run(self, actions):
        # A script may use 'wait MS', 'expect MACHINE', 'shot NAME.png'.
        active = False
        try:
            for action in actions:
                cmd, _, arg = action.partition(" ")
                if cmd in ("machine","reset"):
                    if active:
                        self.request("release")
                        active = False
                    print(json.dumps(self.transition(action)), flush=True)
                elif cmd == "wait":
                    time.sleep(int(arg)/1000)
                elif cmd in SIZES:
                    save_png(arg, self.request(cmd))
                elif cmd == "expect":
                    if self.request("stats")["machine"] != arg:
                        raise RuntimeError("wrong machine")
                else:
                    if cmd in ("key", "joy", "mouse"):
                        active = True
                    print(json.dumps(self.request(action)), flush=True)
                    if cmd == "release":
                        active = False
        finally:
            if active:
                self.request("release")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    target = p.add_mutually_exclusive_group(required=True)
    target.add_argument("--port")
    target.add_argument("--host")
    p.add_argument("--token", type=Path)
    p.add_argument("actions", nargs="+")
    a = p.parse_args()
    if a.host and not a.token:
        p.error("web mode needs --token FILE")
    device = Lab(port=a.port, host=a.host, token=a.token)
    try:
        device.run(a.actions)
    finally:
        device.close()
