#!/usr/bin/env python3
"""Draw the README's pictures of the sign, using the emulator.

Run from the Matrix folder: sh sim/run.sh --build-only && python3 tools/screenshots.py
"""
import pathlib
import struct
import subprocess
import threading
import time
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
WIDTH, HEIGHT = 107, 8
CELL, GAP = 8, 14  # image pixels for each LED, and between views of the sign


class Sign:
    def __init__(self):
        self.process = subprocess.Popen([ROOT / "sim/build/sign"], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, text=True)
        self.frame = None
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        for line in self.process.stdout:
            if line.startswith("F "):
                self.frame = line.split()[1:]

    def send(self, *commands):
        for command in commands:
            self.process.stdin.write(command + "\n")
        self.process.stdin.flush()

    def after(self, seconds):
        time.sleep(seconds)
        return self.frame


def colour(hex_colour, brightness):
    """An LED's colour as it looks on a screen, which is not linear as LEDs are."""
    rgb = bytes(round(255 * (int(hex_colour[i:i + 2], 16) * brightness / 65025) ** (1 / 2.2))
                for i in (0, 2, 4))
    return rgb if any(rgb) else b"\x12\x12\x12"


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def save(path, frames):
    width = WIDTH * CELL
    height = len(frames) * (HEIGHT * CELL + GAP) - GAP
    image = [bytearray(b"\x30" * (width * 3)) for _ in range(height)]
    for n, (brightness, pixels) in enumerate(frames):
        top = n * (HEIGHT * CELL + GAP)
        for row in range(HEIGHT):
            for column in range(WIDTH):
                at = (row * WIDTH + column) * 6
                led = colour(pixels[at:at + 6], int(brightness))
                left = (WIDTH - 1 - column) * CELL  # the sign counts from the right
                for y in range(CELL):
                    lit = 0 < y < CELL - 1
                    dots = b"\0\0\0" + (led if lit else b"\0\0\0") * (CELL - 2) + b"\0\0\0"
                    image[top + row * CELL + y][left * 3:(left + CELL) * 3] = dots
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    data = zlib.compress(b"".join(b"\0" + bytes(row) for row in image), 9)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", data)
                     + chunk(b"IEND", b""))
    print("Wrote", path.relative_to(ROOT))


def main():
    folder = ROOT / "images"
    folder.mkdir(exist_ok=True)
    sign = Sign()
    try:
        sign.after(0.5)
        sign.send("B120", "S2")  # Santa, as they fly across
        save(folder / "santa.png", [sign.after(wait) for wait in (1.8, 1.6, 1.15, 1.2)])

        views = []
        for commands, wait in ((("Y0", "S0"), 1.5),
                               (("Y1", "S0"), 1.5),
                               (("G20 sleeps to Xmas", "S1"), 1.5),
                               (("GFijne Sinterklaas", "S1"), 1.5),
                               (("THappy Holidays! Joy, quiz & pigs {123}",), 2.5)):
            sign.send("B76", *commands)
            views.append(sign.after(wait))
        save(folder / "fonts.png", views)
    finally:
        sign.process.terminate()


if __name__ == "__main__":
    main()
