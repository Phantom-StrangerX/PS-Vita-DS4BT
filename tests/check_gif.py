"""Builds test GIFs with Pillow, decodes them with app/gif.c (via
build/test_gif) and checks every frame against Pillow's decode."""
import os, random, subprocess, sys
from PIL import Image, ImageDraw

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/test_gif"
OUT = sys.argv[2] if len(sys.argv) > 2 else "build/gif"
os.makedirs(OUT, exist_ok=True)
random.seed(7)

def frames_moving(w, h, n):
    out = []
    for i in range(n):
        im = Image.new("RGB", (w, h), (20, 10, 5))
        d = ImageDraw.Draw(im)
        d.ellipse([i * 7 % w, h // 4, i * 7 % w + 40, h // 4 + 40], fill=(255, 176, 62))
        d.rectangle([0, h - 10, i * w // n, h], fill=(200, 60, 40))
        out.append(im)
    return out

def noise(w, h, n):
    return [Image.frombytes("RGB", (w, h), bytes(random.getrandbits(8) for _ in range(w * h * 3)))
            for _ in range(n)]

cases = {
    "moving": dict(frames=frames_moving(456, 160, 12), duration=[40] * 12),
    "noise": dict(frames=noise(97, 61, 3), duration=100),     # 256 colours, code size grows to 12
    "odd": dict(frames=frames_moving(33, 17, 5), duration=70, interlace=True),
    "disposal2": dict(frames=frames_moving(120, 60, 6), duration=50, disposal=2),
    "disposal3": dict(frames=frames_moving(120, 60, 6), duration=50, disposal=3),
    "transparent": dict(frames=[f.convert("P") for f in frames_moving(80, 40, 4)],
                        duration=60, transparency=0, disposal=1),
    "single": dict(frames=[frames_moving(64, 32, 1)[0]], duration=0),
}
failed = 0
for name, c in cases.items():
    path = f"{OUT}/{name}.gif"
    frames = c.pop("frames")
    frames[0].save(path, save_all=True, append_images=frames[1:], loop=0, **c)
    ref = Image.open(path)
    n = getattr(ref, "n_frames", 1)
    total = n * 2   # decode twice to test looping
    raw = f"{OUT}/{name}.raw"
    r = subprocess.run([BIN, path, raw, str(total)], capture_output=True, text=True)
    if r.returncode:
        print(name, "FAIL", r.stdout, r.stderr); failed += 1; continue
    w, h = ref.size
    data = open(raw, "rb").read()
    bad = 0
    for i in range(total):
        ref.seek(i % n)
        want = ref.convert("RGBA").tobytes()
        got = data[i * w * h * 4:(i + 1) * w * h * 4]
        for p in range(0, len(want), 4):
            if got[p + 3] and want[p + 3] and got[p:p + 3] != want[p:p + 3]:
                bad += 1
            elif bool(got[p + 3]) != bool(want[p + 3]) and want[p:p+3] != b"\0\0\0":
                bad += 1
    print(f"{name}: {n} frames {w}x{h} delays {r.stdout.split()[:n]} mismatched pixels {bad}")
    failed += bad > 0
sys.exit(1 if failed else 0)
