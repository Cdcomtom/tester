"""Vygeneruje vyhlazené fonty (.vlw, formát TFT_eSPI Smooth Font) s češtinou.

    python tools/make_font.py [cesta/k/DejaVuSansCondensed-Bold.ttf]

Výstup: data/font_*.vlw (vkládají se do firmwaru přes board_build.embed_files).
Font DejaVu je pod volnou licencí (Bitstream Vera / public domain), lze ho šířit.
Potřebuje: pip install pillow
"""
import os
import struct
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "data")
TTF_DIR = "/usr/share/fonts/truetype/dejavu"
BOLD = sys.argv[1] if len(sys.argv) > 1 else os.path.join(TTF_DIR, "DejaVuSansCondensed-Bold.ttf")

# název, velikost px
FONTS = [("big", 30), ("med", 19), ("small", 15), ("tiny", 12)]

CHARS = (
    list(range(0x21, 0x7F))
    + list(range(0xA1, 0x100))     # Latin-1 (µ, °, ...)
    + list(range(0x100, 0x180))    # Latin Extended-A (ě š č ř ž ů ...)
    + [0x2013, 0x2022, 0x2026, 0x2190, 0x2191, 0x2192, 0x2193, 0x21BA, 0x21BB, 0x2295]
)


def make(name, size):
    font = ImageFont.truetype(BOLD, size)
    glyphs = []
    for cp in CHARS:
        ch = chr(cp)
        x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
        adv = round(font.getlength(ch))
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if w == 0 or h == 0:
            glyphs.append((cp, 0, 0, adv, 0, 0, b""))
            continue
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
        glyphs.append((cp, h, w, adv, -y0, x0, im.tobytes()))

    ascent = -font.getbbox("d", anchor="ls")[1]
    descent = font.getbbox("p", anchor="ls")[3]
    data = struct.pack(">6i", len(glyphs), 11, size, 0, ascent, descent)
    for cp, h, w, adv, dy, dx, _ in glyphs:
        data += struct.pack(">7i", cp, h, w, adv, dy, dx, 0)
    for g in glyphs:
        data += g[6]
    fname = f"DejaVu-{name}".encode()
    data += bytes([len(fname)]) + fname + b"\0" + bytes([len(fname)]) + fname + b"\0" + b"\x01"
    path = os.path.join(OUT, f"font_{name}.vlw")
    with open(path, "wb") as f:
        f.write(data)
    print(f"{path}: {len(glyphs)} znaků, {len(data) // 1024} KB")


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for f in FONTS:
        make(*f)
