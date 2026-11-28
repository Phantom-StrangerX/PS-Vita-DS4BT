"""Fits an animated GIF to the cassette (536x268 by default) without stretching:
usage: fit_tape.py in.gif out.gif TOP BOTTOM [W H]. Rows TOP..BOTTOM of the
source are kept whole; any leftover width is filled with a blurred copy."""
import sys
from PIL import Image, ImageFilter, ImageEnhance
src, dst = sys.argv[1], sys.argv[2]
top, bottom = int(sys.argv[3]), int(sys.argv[4])   # rows of the source to keep whole
W, H = (int(sys.argv[5]), int(sys.argv[6])) if len(sys.argv) > 6 else (536, 268)
im = Image.open(src)
frames, durs = [], []
for i in range(im.n_frames):
    im.seek(i)
    f = im.convert("RGB")
    durs.append(im.info.get("duration", 70))
    # background: whole frame scaled to cover, blurred and dimmed
    s = max(W / f.width, H / f.height)
    bg = f.resize((round(f.width * s), round(f.height * s)), Image.LANCZOS)
    bx, by = (bg.width - W) // 2, (bg.height - H) // 2
    bg = bg.crop((bx, by, bx + W, by + H)).filter(ImageFilter.GaussianBlur(6))
    bg = ImageEnhance.Brightness(bg).enhance(0.7)
    # foreground: the kept rows scaled to the full height
    band = f.crop((0, top, f.width, bottom))
    k = H / band.height
    fg = band.resize((round(band.width * k), H), Image.LANCZOS)
    x = (W - fg.width) // 2
    # soft 12 px fade at the sides
    mask = Image.new("L", fg.size, 255)
    for c in range(12):
        a = int(255 * (c + 1) / 13)
        for xx in (c, fg.width - 1 - c):
            mask.paste(a, (xx, 0, xx + 1, H))
    bg.paste(fg, (x, 0), mask)
    frames.append(bg)
pal = [f.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG) for f in frames]
pal[0].save(dst, save_all=True, append_images=pal[1:], loop=0, duration=durs, disposal=1, optimize=False)
