"""Draws the app's icons for Android, iOS and the web from the scoreboard's mark (site/favicon.svg).
Run: python3 app/tool/make_icons.py     Needs Pillow. The files go to app/tool/icons."""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
BG, INK = (10, 10, 9, 255), (242, 241, 236, 255)


def mark(size, scale=1.0, ground=True):
    """The mark in the middle; scale 1 fills it as the favicon does, whose drawing is 64 units wide."""
    k = 4                                             # drawn large, then made small, for clean edges
    n = size * k
    im = Image.new("RGBA", (n, n), BG if ground else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    u = n / 64 * scale
    at = lambda x, y: (n / 2 + (x - 32) * u, n / 2 + (y - 32) * u)
    box = lambda x, y, w, h: d.rectangle(at(x, y) + tuple(v - 1 for v in at(x + w, y + h)), fill=INK)
    for x, y, w, h in ((5.5, 15.5, 53, 3), (5.5, 45.5, 53, 3), (5.5, 15.5, 3, 33), (55.5, 15.5, 3, 33),
                       (16, 25, 9, 14), (39, 25, 9, 14), (30, 30, 4, 4)):
        box(x, y, w, h)
    return im.resize((size, size), Image.LANCZOS)


def save(im, *path, rgb=False):
    p = os.path.join(HERE, "icons", *path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    (im.convert("RGB") if rgb else im).save(p, optimize=True)


for name, px in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
    save(mark(px, 0.9), "android", "mipmap-" + name, "ic_launcher.png")
    # the system cuts its own shape out of the middle two thirds of this one
    save(mark(px * 108 // 48, 0.6, ground=False), "android", "mipmap-" + name, "ic_launcher_foreground.png")
for sub, text in (("mipmap-anydpi-v26/ic_launcher.xml",
                   '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
                   '    <background android:drawable="@color/ic_launcher_background"/>\n    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>\n'
                   '    <monochrome android:drawable="@mipmap/ic_launcher_foreground"/>\n</adaptive-icon>\n'),
                  ("values/ic_launcher_background.xml",
                   '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="ic_launcher_background">#0A0A09</color>\n</resources>\n')):
    p = os.path.join(HERE, "icons", "android", *sub.split("/"))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "w", newline="\n").write(text)
for pt, scales in ((20, (1, 2, 3)), (29, (1, 2, 3)), (40, (1, 2, 3)), (60, (2, 3)), (76, (1, 2)), (83.5, (2,)), (1024, (1,))):
    for s in scales:
        save(mark(int(pt * s), 0.9), "ios", f"Icon-App-{pt:g}x{pt:g}@{s}x.png", rgb=True)   # the App Store takes no transparency
save(mark(32), "web", "favicon.png")
for px in (192, 512):
    save(mark(px, 0.9), "web", "icons", f"Icon-{px}.png")
    save(mark(px, 0.68), "web", "icons", f"Icon-maskable-{px}.png")
print("icons written")
