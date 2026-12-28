#!/usr/bin/env python3
"""Puts site/index.html together from site/src/index.html.

It runs the firmware tests, builds the rules core as WebAssembly, reads the sports table out of
it, turns the CAD drawings (hardware/case/drawings.json) into hairline SVG and writes the page.
The result is committed, so GitHub Pages serves site/ as it is.

Needs: g++, clang with wasm-ld, node, Python with Pillow.     Run: python3 tools/build_site.py
"""
import argparse, html, json, math, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SITE = os.path.join(ROOT, "site")
sys.path.insert(0, os.path.join(ROOT, "firmware", "tools"))

MARK = ('<svg class="sb-mark" viewBox="0 0 54 32" aria-hidden="true"><rect x="1.5" y="1.5" width="51" height="29" fill="none" stroke="currentColor" stroke-width="3"/>'
        '<rect x="11" y="9" width="9" height="14" fill="currentColor"/><rect x="34" y="9" width="9" height="14" fill="currentColor"/>'
        '<rect x="25" y="14" width="4" height="4" fill="currentColor"/></svg>')


def run(cmd, **kw):
    return subprocess.run(cmd, cwd=ROOT, check=True, capture_output=True, text=True, **kw).stdout


def path(polys, fx, fy):
    return "".join("M" + "L".join("%.1f %.1f" % (fx(x), fy(y)) for x, y in pl) for pl in polys)


def group(view, names):
    return [pl for n in names for pl in view.get(n, [])]


def pct(v):
    return "%.3f%%" % (100 * v)


MAIN = ("body", "cover", "cap_left", "cap_right", "bar")


def hero(D):
    top, front = D["views"]["top"], D["views"]["front"]
    depth = D["size"]["d"]
    fparts = ("body", "cap_left", "cap_right", "bar")
    zmax = max(p[1] for pl in group(front, fparts) for p in pl)
    X0, VBW, TOP_Y = -150.0, 300.0, 22.0
    FRONT_Y = TOP_Y + depth + 16
    VBH = FRONT_Y + zmax + 6
    b = D["buttons"]
    cy = TOP_Y + depth - b["y"]
    svg = ['<svg class="rd-draw" viewBox="%g 0 %g %.1f" role="group" aria-label="Line drawing of the scoreboard: the top with a round button at each end and a long bar between them, and the front with its display.">' % (X0, VBW, VBH)]
    svg.append('<path d="%s"/>' % path(group(top, MAIN), lambda x: x, lambda y: TOP_Y + depth - y))
    svg.append('<path d="%s"/>' % path(group(front, fparts), lambda x: x, lambda z: FRONT_Y + zmax - z))
    hit = 'class="hit" data-btn="%d" tabindex="0" role="button" aria-label="%s"'
    svg.append('<circle %s cx="%g" cy="%.1f" r="%g"/>' % (hit % (0, "Left button"), -b["round_x"], cy, b["round_r"]))
    svg.append('<rect %s x="%g" y="%.1f" width="%g" height="%g" rx="%g"/>' % (hit % (1, "Bar"), -b["bar_l"] / 2, cy - b["bar_w"] / 2, b["bar_l"], b["bar_w"], b["bar_w"] / 2))
    svg.append('<circle %s cx="%g" cy="%.1f" r="%g"/>' % (hit % (2, "Right button"), b["round_x"], cy, b["round_r"]))
    svg.append("</svg>")
    tags = "".join('<span class="tag rd-label" style="left:%s;top:%s" aria-hidden="true">%s</span>' % (pct((x - X0) / VBW), pct((TOP_Y - 5) / VBH), t)
                   for x, t in ((-b["round_x"], "Left"), (0, "Bar"), (b["round_x"], "Right")))
    w = D["window"]
    led = "left:%s;top:%s;width:%s;height:%s" % (pct((w["x0"] - X0) / VBW), pct((FRONT_Y + zmax - w["z1"]) / VBH),
                                                   pct((w["x1"] - w["x0"]) / VBW), pct((w["z1"] - w["z0"]) / VBH))
    return "".join(svg) + tags, led


def back(D, name, label):
    v = D["views"][name]
    zmax = max(p[1] for pl in group(v, MAIN) for p in pl)
    fy = lambda z: 5 + zmax - z
    return ('<svg class="rd-plate__fig rd-draw" viewBox="-140 0 280 %.1f" role="img" aria-label="%s"><path d="%s"/><path class="is-2" d="%s"/></svg>'
            % (zmax + 10, label, path(group(v, MAIN), lambda x: x, fy), path(group(v, ("socket",)), lambda x: x, fy)))


def exploded(D):
    v = D["views"]["exploded"]
    n, xd = D["iso"]["n"], D["iso"]["x"]
    yd = (n[1] * xd[2] - n[2] * xd[1], n[2] * xd[0] - n[0] * xd[2], n[0] * xd[1] - n[1] * xd[0])
    proj = lambda p: (sum(a * b for a, b in zip(p, xd)), sum(a * b for a, b in zip(p, yd)))
    # the software layer: one picture of the display, floating in front
    raw = open(os.path.join(SITE, "src", "demo-frame.rgb"), "rb").read()
    P = D["panel"]; ys = -175.0      # far enough forward that it clears the body on paper
    lit = []
    for j in range(32):
        for i in range(64):
            if any(raw[(j * 64 + i) * 3:(j * 64 + i) * 3 + 3]):
                cx, cz, r = P["x0"] + 4 * i + 2, P["z1"] - 4 * j - 2, 1.45
                lit.append([proj((cx + a, ys, cz + b)) for a, b in ((-r, -r), (r, -r), (r, r), (-r, r))])
    frame = [proj(c) for c in ((P["x0"], ys, P["z0"]), (P["x1"], ys, P["z0"]), (P["x1"], ys, P["z1"]), (P["x0"], ys, P["z1"]))]
    main, second = group(v, MAIN), group(v, ("panel", "pcb"))
    pts = [p for pl in main + second + lit + [frame] for p in pl]
    x0, x1 = min(p[0] for p in pts) - 44, max(p[0] for p in pts) + 44
    y0, y1 = min(p[1] for p in pts) - 10, max(p[1] for p in pts) + 10
    fx, fy = (lambda x: x - x0), (lambda y: y1 - y)
    VW, VH = x1 - x0, y1 - y0
    s = ['<svg class="rd-draw" viewBox="0 0 %.1f %.1f" role="img" aria-label="Exploded drawing: the display picture, the body with its three buttons, the LED panel, the button board and the back plate.">' % (VW, VH)]
    s.append('<path d="%s"/>' % path(main, fx, fy))
    s.append('<path class="is-2" d="%s"/>' % path(second, fx, fy))
    s.append('<path class="is-dash" d="%sZ"/>' % path([frame], fx, fy))
    s.append('<path class="is-lit" d="%s"/>' % "".join(path([q], fx, fy) + "Z" for q in lit))
    W2, Dp, H = D["size"]["w"] / 2, D["size"]["d"], D["size"]["h"]
    labels = [  # text, point on the object, where the text goes (paper mm from that point), side the text sits on
        ("Software", (P["x0"], ys, P["z1"] - 40), (-30, 0), "r"),
        ("Body", (-W2, 0, H - 30), (-30, 8), "r"),
        ("Buttons", (-104 - 15, 23, H + 34), (-34, 10), "r"),
        ("Button board", (-121.5, 93, H - 6 + 34), (-30, 16), "r"),
        ("LED panel", (128, 84, 40), (40, -16), "l"),
        ("Back plate", (W2, 150 + Dp, 60), (30, -10), "l"),
    ]
    # each label: a leader from the object to an elbow, then a short shelf the words sit on
    SHELF = 40.0
    ends = []
    for text, p3, (dx, dy), side in labels:
        ax, ay = proj(p3); bx, by = ax + dx, ay + dy
        ends.append((text, side, (ax, ay), (bx, by), (bx + (SHELF if side == "l" else -SHELF), by)))
    x0 = min([x0 + 44] + [e[4][0] for e in ends]) - 4; x1 = max([x1 - 44] + [e[4][0] for e in ends]) + 4
    VW = x1 - x0
    fx = lambda x: x - x0
    s[0] = '<svg class="rd-draw" viewBox="0 0 %.1f %.1f" role="img" aria-label="Exploded drawing: the display picture, the body with its three buttons, the LED panel, the button board and the back plate.">' % (VW, VH)
    s[1:] = ['<path d="%s"/>' % path(main, fx, fy), '<path class="is-2" d="%s"/>' % path(second, fx, fy),
             '<path class="is-dash" d="%sZ"/>' % path([frame], fx, fy),
             '<path class="is-lit" d="%s"/>' % "".join(path([q], fx, fy) + "Z" for q in lit)]
    lead, tags = [], []
    for text, side, a, b, e in ends:
        lead.append("M%.1f %.1f L%.1f %.1f L%.1f %.1f" % (fx(a[0]), fy(a[1]), fx(b[0]), fy(b[1]), fx(e[0]), fy(e[1])))
        tags.append('<span class="tag rd-label" data-a="%s" style="left:%s;top:%s">%s</span>' % (side, pct(fx(e[0]) / VW), pct(fy(e[1]) / VH), text))
    s.append('<path class="is-2" d="%s"/>' % "".join(lead))
    s.append("</svg>")
    return "".join(s), "".join(tags)


def sports_rows(sports):
    out, last, n = [], None, 0
    for i, sp in enumerate(sports):
        if sp["group"] != last:
            if last is not None: out.append("      </div>")
            last = sp["group"]; n = sum(1 for q in sports if q["group"] == last)
            out.append('      <span class="rd-section-label">%s &middot; %02d</span>\n      <div role="group" aria-label="%s">' % (html.escape(last), n, html.escape(last)))
        out.append('        <button type="button" class="rd-index-row sport" data-sport="%d"><span class="rd-index-row__num">%02d</span>'
                   '<span class="rd-index-row__main"><span class="rd-index-row__title">%s</span><span class="sport__note">%s</span></span>'
                   '<span class="rd-status rd-status--ok sport__state">Playing</span></button>' % (i, i + 1, html.escape(sp["name"]), html.escape(sp["note"])))
    out.append("      </div>")
    return "\n".join(out)


def og(path_out):
    from PIL import Image
    import frames
    im = frames.led(os.path.join(SITE, "src", "demo-frame.rgb"), 16)
    card = Image.new("RGB", (1200, 630), (10, 10, 9))
    card.paste(im, ((1200 - im.width) // 2, (630 - im.height) // 2))
    card.save(path_out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--site-url", default="https://juano2310.github.io/scoreboard/")
    ap.add_argument("--repo", default="https://github.com/juano2310/scoreboard")
    a = ap.parse_args()
    tests = run(["sh", "firmware/test/run.sh"]).strip().splitlines()[-1]
    m = re.match(r"(\d+) sports, (\d+) checks, 0 failed", tests)
    if not m: sys.exit("the firmware tests did not pass: " + tests)
    print(tests)
    print(run(["sh", "firmware/tools/build_wasm.sh"]).strip())
    sports = json.loads(run(["node", "tools/sports.mjs", "site/assets/scoreboard.wasm"]))
    assert len(sports) == int(m.group(1))
    D = json.load(open(os.path.join(ROOT, "hardware", "case", "drawings.json")))
    hero_svg, hero_led = hero(D)
    ex_svg, ex_tags = exploded(D)
    page = open(os.path.join(SITE, "src", "index.html"), encoding="utf-8").read()
    fill = {
        "%COUNT%": str(len(sports)), "%CHECKS%": m.group(2), "%VERSION%": open(os.path.join(ROOT, "VERSION")).read().strip(),
        "%SITE_URL%": a.site_url, "%REPO%": a.repo, "%MARK%": MARK,
        "%HERO_SVG%": hero_svg, "%HERO_LED%": hero_led, "%SPORTS%": sports_rows(sports),
        "%EXPLODED_SVG%": ex_svg, "%EXPLODED_TAGS%": ex_tags,
        "%BACK_SVG%": back(D, "back", "Line drawing of the back: grille, four keyholes, eight screws, and the cable groove running down to the bottom edge."),
        "%BACK_UP_SVG%": back(D, "back_up", "Line drawing of the back with the plate turned: the cable groove runs up to the top edge."),
    }
    for k, val in fill.items(): page = page.replace(k, val)
    left = re.findall(r"%[A-Z_]+%", page)
    if left: sys.exit("not filled in: " + ", ".join(sorted(set(left))))
    open(os.path.join(SITE, "index.html"), "w", encoding="utf-8").write(page)
    og(os.path.join(SITE, "img", "og.png"))
    print("wrote site/index.html (%d KB), %d sports" % (len(page) // 1024, len(sports)))


if __name__ == "__main__":
    main()
