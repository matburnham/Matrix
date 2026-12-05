#!/usr/bin/env python3
"""Turn fonts/sign.txt into a proportional LEDText font, Display/FontSign.h."""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEIGHT = 8
FIRST, LAST = 32, 126


def read(path):
    glyphs = {}
    for number, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip() or line.startswith("//"):
            continue
        char, rows = line[0], line[1:].split()
        widths = {len(r) for r in rows}
        if len(rows) != HEIGHT or len(widths) != 1 or not 1 <= max(widths) <= 8:
            sys.exit(f"{path.name}:{number}: '{char}' needs {HEIGHT} rows of equal width, 1-8")
        if set("".join(rows)) - set("#."):
            sys.exit(f"{path.name}:{number}: use only # and .")
        if char == "_" and not glyphs:  # the first "_" line is the space
            char = " "
        glyphs[char] = rows
    missing = [chr(c) for c in range(FIRST, LAST + 1) if chr(c) not in glyphs]
    if missing:
        sys.exit("missing: " + " ".join(repr(c) for c in missing))
    return glyphs


def main():
    glyphs = read(ROOT / "fonts" / "sign.txt")
    widest = max(len(g[0]) for g in glyphs.values())
    out = ["// Generated from fonts/sign.txt by tools/makefont.py - do not edit",
           "#pragma once", "",
           "const uint8_t SignFontData[] = {",
           f"  {widest} | FONT_PROPORTIONAL, {HEIGHT}, {FIRST}, {LAST},"]
    for code in range(FIRST, LAST + 1):
        rows = glyphs[chr(code)]
        data = [int(r.replace("#", "1").replace(".", "0").ljust(8, "0"), 2) for r in rows]
        name = "space" if code == 32 else "backslash" if code == 92 else chr(code)
        out.append(f"  {len(rows[0])}, " + ", ".join(f"0x{b:02x}" for b in data) + f", // {name}")
    out.append("};")
    header = ROOT / "Display" / "FontSign.h"
    text = "\n".join(out) + "\n"
    if not header.exists() or header.read_text() != text:  # keep caches valid
        header.write_text(text)


if __name__ == "__main__":
    main()
