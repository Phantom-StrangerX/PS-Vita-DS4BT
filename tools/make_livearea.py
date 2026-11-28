"""Draws the LiveArea bubble and backgrounds in the app's amber cassette style.

Run: python3 tools/make_livearea.py   (needs Pillow)
LiveArea wants 8-bit palette PNGs: icon0 128x128, bg 840x500, startup 280x158.
"""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent / "app" / "sce_sys"
BODY = (27, 28, 31)
DARK = (14, 14, 16)
AMBER = (255, 176, 62)
GHOST = (44, 26, 12)
SHELL = (46, 41, 37)
LABEL = (230, 217, 188)
STRIPES = [(242, 169, 59), (224, 112, 43), (168, 64, 42)]
INK = (64, 40, 24)
TAPE = (58, 40, 30)
HUB = (222, 214, 200)


def cassette(d, x, y, w, h):
    r = max(4, h // 12)
    d.rounded_rectangle([x, y, x + w, y + h], r, fill=SHELL, outline=DARK, width=max(1, w // 120))
    lx, ly, lw, lh = x + w * 0.07, y + h * 0.08, w * 0.86, h * 0.62
    d.rounded_rectangle([lx, ly, lx + lw, ly + lh], max(2, r // 2), fill=LABEL)
    band = lh * 0.06
    for i, c in enumerate(STRIPES):
        d.rectangle([lx, ly + band * (1 + i), lx + lw, ly + band * (2 + i)], fill=c)
    wx, wy, ww, wh = lx + lw * 0.12, ly + lh * 0.48, lw * 0.76, lh * 0.38
    d.rounded_rectangle([wx, wy, wx + ww, wy + wh], max(2, int(wh // 3)), fill=(16, 13, 12))
    for cx, rad in ((wx + ww * 0.2, wh * 0.46), (wx + ww * 0.8, wh * 0.36)):
        cy = wy + wh / 2
        d.ellipse([cx - rad, cy - rad, cx + rad, cy + rad], fill=TAPE)
        hr = wh * 0.24
        d.ellipse([cx - hr, cy - hr, cx + hr, cy + hr], fill=HUB)
        ir = hr * 0.55
        d.ellipse([cx - ir, cy - ir, cx + ir, cy + ir], fill=(16, 13, 12))
    tx, ty, tw, th = x + w * 0.22, y + h * 0.80, w * 0.56, h * 0.16
    d.polygon([(tx, ty + th), (tx + tw, ty + th), (tx + tw - th, ty), (tx + th, ty)],
              fill=(36, 32, 29))


def brushed(img):
    d = ImageDraw.Draw(img)
    for yy in range(img.height):
        v = (yy * 2654435761) % 7 - 3
        d.line([(0, yy), (img.width, yy)], fill=tuple(c + v for c in BODY))


def vfd_dots(d, x, y, text_rows, pitch):
    for r, row in enumerate(text_rows):
        for c, ch in enumerate(row):
            px, py = x + c * pitch, y + r * pitch
            d.rectangle([px, py, px + pitch - 2, py + pitch - 2], fill=AMBER if ch == "#" else GHOST)


# "DS4" in 5x7 dot-matrix
DS4 = [
    "####   ####  #   #",
    "#   # #      #   #",
    "#   # #      #   #",
    "#   #  ###   #####",
    "#   #     #      #",
    "#   #     #      #",
    "####  ####       #",
]


def save(img, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    img.convert("P", palette=Image.ADAPTIVE, colors=255).save(path, optimize=True)


def icon():
    img = Image.new("RGB", (128, 128), BODY)
    brushed(img)
    d = ImageDraw.Draw(img)
    d.rectangle([10, 12, 117, 44], fill=(18, 10, 5), outline=DARK)
    vfd_dots(d, 19, 17, DS4, 4)
    cassette(d, 12, 54, 104, 62)
    save(img, ROOT / "icon0.png")


def bg():
    img = Image.new("RGB", (840, 500), BODY)
    brushed(img)
    d = ImageDraw.Draw(img)
    for i, c in enumerate(STRIPES):
        d.rectangle([0, 430 + i * 8, 840, 436 + i * 8], fill=c)
    cassette(d, 250, 90, 340, 200)
    save(img, ROOT / "livearea" / "contents" / "bg.png")


def startup():
    img = Image.new("RGB", (280, 158), BODY)
    brushed(img)
    d = ImageDraw.Draw(img)
    d.rectangle([14, 14, 266, 64], fill=(18, 10, 5), outline=DARK)
    vfd_dots(d, 60, 21, DS4, 5)
    cassette(d, 80, 74, 120, 72)
    save(img, ROOT / "livearea" / "contents" / "startup.png")


if __name__ == "__main__":
    icon()
    bg()
    startup()
    print("LiveArea images written to", ROOT)
