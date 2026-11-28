"""Writes docs/sample-tape.gif: an original amber 'sunset drive' loop at the
recommended 536x268, to test the cassette picture."""
import math, sys
from PIL import Image, ImageDraw

W, H, N = 536, 268, 24
out = sys.argv[1] if len(sys.argv) > 1 else "docs/sample-tape.gif"
frames = []
horizon = int(H * 0.56)
for f in range(N):
    im = Image.new("RGB", (W, H), (18, 8, 4))
    d = ImageDraw.Draw(im)
    for y in range(horizon):            # sky gradient
        t = y / horizon
        d.line([(0, y), (W, y)], fill=(int(40 + 120 * t), int(14 + 50 * t), int(10 + 10 * t)))
    cx, cy, r = W // 2, horizon - 6, int(H * 0.27)  # striped sun
    for y in range(cy - r, cy + 1):
        half = int(math.sqrt(max(0, r * r - (y - cy) ** 2)))
        band = (y - (cy - r)) / r
        if band > 0.45 and int((y + f) / 3) % 3 == 0:
            continue
        d.line([(cx - half, y), (cx + half, y)], fill=(255, int(200 - 90 * band), int(80 - 50 * band)))
    d.rectangle([0, horizon, W, H], fill=(14, 6, 3))
    for i in range(-12, 13):            # perspective grid
        d.line([(cx + i * 8, horizon), (cx + i * 70, H)], fill=(255, 140, 40))
    for k in range(9):
        z = (k + f / N * 1.0) / 9
        y = horizon + int((H - horizon) * z * z)
        d.line([(0, y), (W, y)], fill=(255, 150, 50))
    frames.append(im.quantize(64))
frames[0].save(out, save_all=True, append_images=frames[1:], loop=0, duration=50, optimize=False)
print(out)
