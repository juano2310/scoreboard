"""Turns the raw 64 x 32 pictures from the tests into LED-style PNGs.
Run: python3 firmware/tools/frames.py <dir with .rgb files> <output dir> [scale]"""
import glob, os, sys
from PIL import Image, ImageDraw

def led(rgb_path, scale=12):
    raw = open(rgb_path, "rb").read()
    im = Image.new("RGB", (64 * scale, 32 * scale), (10, 10, 9))
    d = ImageDraw.Draw(im)
    r = scale * 0.36
    for y in range(32):
        for x in range(64):
            c = tuple(raw[(y * 64 + x) * 3:(y * 64 + x) * 3 + 3])
            cx, cy = x * scale + scale / 2, y * scale + scale / 2
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=c if any(c) else (24, 24, 22))
    return im

if __name__ == "__main__":
    src, out = sys.argv[1], sys.argv[2]
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 12
    os.makedirs(out, exist_ok=True)
    for p in sorted(glob.glob(os.path.join(src, "*.rgb"))):
        led(p, scale).save(os.path.join(out, os.path.basename(p)[:-4] + ".png"))
        print("wrote", os.path.basename(p)[:-4] + ".png")
