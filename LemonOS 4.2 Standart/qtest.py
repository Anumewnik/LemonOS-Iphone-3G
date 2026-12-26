#!/usr/bin/env python3
"""LemonOS QEMU test harness: serial console, monitor, screenshots."""
import os
import socket
import subprocess
import sys
import time
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
KERNEL = os.path.join(ROOT, "lemonos", "kernel.elf")
SHOTS = os.path.join(ROOT, "screenshots")
SERIAL_PORT = 4601
MON_SOCK = "/tmp/los-mon.sock"
MON_PPM = "/tmp/los-shot.ppm"


def ppm_to_png(ppm_path, png_path):
    data = open(ppm_path, "rb").read()
    # parse P6 header
    idx = 0
    tokens = []
    while len(tokens) < 4:
        # skip whitespace and comments
        while data[idx:idx + 1].isspace():
            idx += 1
        if data[idx:idx + 1] == b'#':
            while data[idx:idx + 1] != b'\n':
                idx += 1
            continue
        start = idx
        while not data[idx:idx + 1].isspace():
            idx += 1
        tokens.append(data[start:idx])
    assert tokens[0] == b'P6'
    w, h, maxv = int(tokens[1]), int(tokens[2]), int(tokens[3])
    idx += 1  # single whitespace after maxval
    pixels = data[idx:idx + w * h * 3]

    raw = bytearray()
    for y in range(h):
        raw.append(0)  # filter type 0
        raw += pixels[y * w * 3:(y + 1) * w * 3]

    def chunk(tag, payload):
        c = struct.pack(">I", len(payload)) + tag + payload
        return c + struct.pack(">I", zlib.crc32(tag + payload) & 0xffffffff)

    out = b'\x89PNG\r\n\x1a\n'
    out += chunk(b'IHDR', struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    out += chunk(b'IDAT', zlib.compress(bytes(raw), 6))
    out += chunk(b'IEND', b'')
    open(png_path, "wb").write(out)


class Qemu:
    def __init__(self):
        for p in (MON_SOCK,):
            if os.path.exists(p):
                os.unlink(p)
        self.proc = subprocess.Popen([
            "qemu-system-arm", "-M", "versatilepb", "-cpu", "arm1176", "-m", "128",
            "-kernel", KERNEL, "-display", "none",
            "-serial", "tcp:127.0.0.1:%d,server,nowait" % SERIAL_PORT,
            "-monitor", "unix:%s,server,nowait" % MON_SOCK,
            "-no-reboot",
        ], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)

        # connect serial
        self.ser = None
        for _ in range(100):
            try:
                self.ser = socket.create_connection(("127.0.0.1", SERIAL_PORT), timeout=1)
                break
            except OSError:
                time.sleep(0.1)
        if not self.ser:
            raise RuntimeError("no serial connection")
        self.ser.setblocking(False)

        # connect monitor
        self.mon = None
        for _ in range(100):
            try:
                self.mon = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.mon.connect(MON_SOCK)
                break
            except OSError:
                time.sleep(0.1)
        if not self.mon:
            raise RuntimeError("no monitor connection")
        self.mon.setblocking(False)
        self.buf = b""
        time.sleep(0.3)
        self.drain()

    def drain(self, wait=0.2):
        time.sleep(wait)
        try:
            while True:
                d = self.ser.recv(65536)
                if not d:
                    break
                self.buf += d
        except BlockingIOError:
            pass
        return self.buf

    def send(self, text, delay=0.15):
        if isinstance(text, str):
            text = text.encode()
        self.ser.sendall(text)
        time.sleep(delay)

    def expect(self, needle, timeout=15):
        needle = needle.encode() if isinstance(needle, str) else needle
        end = time.time() + timeout
        while time.time() < end:
            if needle in self.buf:
                return True
            self.drain(0.1)
        return False

    def mon_cmd(self, cmd, wait=0.3):
        self.mon.sendall((cmd + "\n").encode())
        time.sleep(wait)
        try:
            while True:
                d = self.mon.recv(65536)
                if not d:
                    break
        except BlockingIOError:
            pass

    def screenshot(self, name):
        os.makedirs(SHOTS, exist_ok=True)
        if os.path.exists(MON_PPM):
            os.unlink(MON_PPM)
        self.mon_cmd("screendump %s" % MON_PPM, wait=0.6)
        for _ in range(30):
            if os.path.exists(MON_PPM) and os.path.getsize(MON_PPM) > 1000:
                break
            time.sleep(0.2)
        png = os.path.join(SHOTS, name + ".png")
        ppm_to_png(MON_PPM, png)
        print("screenshot:", png)
        return png

    def close(self):
        try:
            self.proc.terminate()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=3)
        except Exception:
            self.proc.kill()


if __name__ == "__main__":
    q = Qemu()
    ok = q.expect("> ")
    print("boot:", ok)
    print(q.buf.decode(errors="replace")[-1500:])
    q.close()
