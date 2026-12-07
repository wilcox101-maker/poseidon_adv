#!/usr/bin/env python3
"""Poseidon data-driven banner: reference template by BRAND.

Reads progress.json and writes a self-contained SVG in the "RF Lab" house style
(briefs/style-baseline.md). Every letter, the trident and the meters are drawn as
square cells, so the SVG needs no fonts and no script, and GitHub's image proxy
renders it the same everywhere.

Usage:
  python3 banner.py --in docs/progress.json --out docs/assets/banner.svg
  python3 banner.py --in docs/progress.json --out docs/assets/banner.svg --check

--check exits 1 when the committed SVG is out of date with the JSON (for CI).
Output is deterministic: the same JSON always gives byte-identical SVG.
Python 3.8+, standard library only.

Honest levels (Brand-Studio AGENTS rule 5): bright segments = bench-verified items,
dim = host-only, dark = planned. The number under each bar and the footer strip
count bench-verified items only. Footer capabilities appear only once "bench".
"""
import argparse
import json
import math
import pathlib
import random
import sys
from xml.sax.saxutils import escape

# ---------------------------------------------------------------- tokens
T = {
    "bezel": "#07090c", "bezel_line": "#26313c",
    "panel": "#0b1016", "panel_in": "#0d131a", "line": "#1d2833", "grid": "#121a22",
    "ticker_bg": "#061626", "ticker_line": "#1b4766", "ticker_dot": "#0a2236", "ticker_text": "#3fd0ff",
    "word_top": "#b4f0ff", "word_mid": "#5fd6ec", "word_bot": "#17a79a", "extrude": "#36424e",
    "strap": "#d4dbe3", "dim_text": "#8b97a4", "amber": "#ffb224",
    "trace": ["#ff9a1f", "#3ddc4a", "#e2453c"],
    "green": "#3ddc4a", "orange": "#ff9a1f", "blue": "#3b8cff", "magenta": "#d54cf0",
    "cyan": "#3fd0ff", "red": "#e2453c", "off": "#1a2129",
}
W, H = 1560, 500

# ---------------------------------------------------------------- 5x7 cell font (original, drawn for BRAND)
F = {
 "A": ".###.|#...#|#...#|#####|#...#|#...#|#...#", "B": "####.|#...#|#...#|####.|#...#|#...#|####.",
 "C": ".###.|#...#|#....|#....|#....|#...#|.###.", "D": "####.|#...#|#...#|#...#|#...#|#...#|####.",
 "E": "#####|#....|#....|####.|#....|#....|#####", "F": "#####|#....|#....|####.|#....|#....|#....",
 "G": ".###.|#...#|#....|#.###|#...#|#...#|.####", "H": "#...#|#...#|#...#|#####|#...#|#...#|#...#",
 "I": ".###.|..#..|..#..|..#..|..#..|..#..|.###.", "J": "..###|...#.|...#.|...#.|...#.|#..#.|.##..",
 "K": "#...#|#..#.|#.#..|##...|#.#..|#..#.|#...#", "L": "#....|#....|#....|#....|#....|#....|#####",
 "M": "#...#|##.##|#.#.#|#.#.#|#...#|#...#|#...#", "N": "#...#|#...#|##..#|#.#.#|#..##|#...#|#...#",
 "O": ".###.|#...#|#...#|#...#|#...#|#...#|.###.", "P": "####.|#...#|#...#|####.|#....|#....|#....",
 "Q": ".###.|#...#|#...#|#...#|#.#.#|#..#.|.##.#", "R": "####.|#...#|#...#|####.|#.#..|#..#.|#...#",
 "S": ".####|#....|#....|.###.|....#|....#|####.", "T": "#####|..#..|..#..|..#..|..#..|..#..|..#..",
 "U": "#...#|#...#|#...#|#...#|#...#|#...#|.###.", "V": "#...#|#...#|#...#|#...#|#...#|.#.#.|..#..",
 "W": "#...#|#...#|#...#|#.#.#|#.#.#|#.#.#|.#.#.", "X": "#...#|#...#|.#.#.|..#..|.#.#.|#...#|#...#",
 "Y": "#...#|#...#|.#.#.|..#..|..#..|..#..|..#..", "Z": "#####|....#|...#.|..#..|.#...|#....|#####",
 "0": ".###.|#...#|#..##|#.#.#|##..#|#...#|.###.", "1": "..#..|.##..|..#..|..#..|..#..|..#..|.###.",
 "2": ".###.|#...#|....#|...#.|..#..|.#...|#####", "3": "#####|...#.|..#..|...#.|....#|#...#|.###.",
 "4": "...#.|..##.|.#.#.|#..#.|#####|...#.|...#.", "5": "#####|#....|####.|....#|....#|#...#|.###.",
 "6": "..##.|.#...|#....|####.|#...#|#...#|.###.", "7": "#####|....#|...#.|..#..|.#...|.#...|.#...",
 "8": ".###.|#...#|#...#|.###.|#...#|#...#|.###.", "9": ".###.|#...#|#...#|.####|....#|...#.|.##..",
 " ": ".....|.....|.....|.....|.....|.....|.....", "-": ".....|.....|.....|.###.|.....|.....|.....",
 ".": ".....|.....|.....|.....|.....|.....|..#..", "/": "....#|....#|...#.|..#..|.#...|#....|#....",
 "&": ".##..|#..#.|#.#..|.#...|#.#.#|#..#.|.##.#", "•": ".....|.....|.##..|.##..|.....|.....|.....",
 "(": "...#.|..#..|.#...|.#...|.#...|..#..|...#.", ")": ".#...|..#..|...#.|...#.|...#.|..#..|.#...",
 "!": "..#..|..#..|..#..|..#..|..#..|.....|..#..", "%": "##..#|##..#|...#.|..#..|.#...|#..##|#..##",
 ":": ".....|..#..|..#..|.....|..#..|..#..|.....", "+": ".....|..#..|..#..|#####|..#..|..#..|.....",
 "=": ".....|.....|#####|.....|#####|.....|.....",
 "?": ".###.|#...#|....#|...#.|..#..|.....|..#..", "_": ".....|.....|.....|.....|.....|.....|#####",
}
GLYPH = {k: [row for row in v.split("|")] for k, v in F.items()}


def cells(s):
    """Yield (col, row) of lit cells for string s, 6 columns per character."""
    for i, ch in enumerate(s.upper()):
        g = GLYPH.get(ch, GLYPH["?"])
        for r, row in enumerate(g):
            for c, v in enumerate(row):
                if v == "#":
                    yield i * 6 + c, r


def tw(s, p):
    return len(s) * 6 * p - p


def halo(inner):
    """Soft glow behind crisp lettering: a blurred copy underneath, the sharp text on top."""
    return '<g filter="url(#gh)" opacity=".7">%s</g>%s' % (inner, inner)


def f(n):
    return ("%.2f" % n).rstrip("0").rstrip(".")


def text_path(s, x, y, p, pw=None, ph=None):
    pw = pw or p
    ph = ph or p
    d = "".join("M%s %sh%sv%sh-%sz" % (f(x + c * pw), f(y + r * ph), f(pw), f(ph), f(pw)) for c, r in cells(s))
    return d


# ---------------------------------------------------------------- 7x9 bold display cells (wordmark)
B = {
 "O": ".#####.|##...##|##...##|##...##|##...##|##...##|##...##|##...##|.#####.",
 "P": "######.|##...##|##...##|##...##|######.|##.....|##.....|##.....|##.....",
 "S": ".######|##.....|##.....|##.....|.#####.|.....##|.....##|.....##|######.",
 "E": "#######|##.....|##.....|##.....|######.|##.....|##.....|##.....|#######",
 "I": "#######|..###..|..###..|..###..|..###..|..###..|..###..|..###..|#######",
 "D": "#####..|##..##.|##...##|##...##|##...##|##...##|##...##|##..##.|#####..",
 "N": "##...##|###..##|###..##|##.#.##|##.#.##|##..###|##..###|##...##|##...##",
 "A": ".#####.|##...##|##...##|##...##|#######|##...##|##...##|##...##|##...##",
 "V": "##...##|##...##|##...##|##...##|##...##|##...##|.##.##.|..###..|...#...",
 "R": "######.|##...##|##...##|##...##|######.|##.##..|##..##.|##...##|##...##",
 "T": "#######|..###..|..###..|..###..|..###..|..###..|..###..|..###..|..###..",
 " ": ".......|.......|.......|.......|.......|.......|.......|.......|.......",
}


def bold_rows(ch):
    if ch in B:
        return B[ch].split("|")
    g = GLYPH.get(ch, GLYPH["?"])  # fallback: widen the 5x7 glyph
    rows = []
    for i, row in enumerate(g):
        wide = "".join("#" if row[c] == "#" or (c > 0 and row[c - 1] == "#") else "." for c in range(5)) + (
            "#" if row[4] == "#" else ".") + "."
        rows.append(wide)
        if i in (1, 5):
            rows.append(wide)
    return rows


def bold_cells(s):
    for i, ch in enumerate(s.upper()):
        for r, row in enumerate(bold_rows(ch)):
            for c, v in enumerate(row):
                if v == "#":
                    yield i * 8 + c, r


def bold_w(s):
    return len(s) * 8 - 1


def bold_path(s, x, y, pw, ph):
    return "".join("M%s %sh%sv%sh-%sz" % (f(x + c * pw), f(y + r * ph), f(pw), f(ph), f(pw)) for c, r in bold_cells(s))


def text(s, x, y, p, fill, anchor="start", extra=""):
    if anchor == "middle":
        x -= tw(s, p) / 2
    elif anchor == "end":
        x -= tw(s, p)
    return '<path d="%s" fill="%s"%s/>' % (text_path(s, x, y, p), fill, extra)


# ---------------------------------------------------------------- trident emblem
TRIDENT_LEFT = [
    "..#......#", ".###....##", "#####..###",
    ".###....##", ".###....##", ".###....##", ".###....##",
    "..###...##", "...###..##", "....######", ".....#####",
] + ["........##"] * 23 + [".......###", "......####", ".......###", "........##"]


def trident_cells():
    out = set()
    for r, row in enumerate(TRIDENT_LEFT):
        full = row + row[:-1][::-1]
        for c, v in enumerate(full):
            if v == "#":
                out.add((c, r))
    return out


def arc_cells(cx, cy, radii):
    out = set()
    for r in radii:
        for k in range(0, 121):
            a = math.radians(56 + k * 0.57)
            x = round(cx + r * math.cos(a))
            y = round(cy - r * math.sin(a))
            out.add((x, y))
    return out


def cells_path(cs, x0, y0, p):
    return "".join("M%s %sh%sv%sh-%sz" % (f(x0 + c * p), f(y0 + r * p), f(p), f(p), f(p)) for c, r in sorted(cs))


# ---------------------------------------------------------------- data
def bar_stats(bar):
    items = bar.get("items") or []
    n = len(items)
    b = sum(1 for i in items if i.get("state") == "bench")
    h = sum(1 for i in items if i.get("state") == "host")
    return n, b, h


def render(data, bold=True, sonar=False):
    o = []
    a = o.append
    a('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" role="img" '
      'aria-labelledby="t d">' % (W, H, W, H))
    title = data.get("title", "POSEIDON ADV")
    a("<title id=\"t\">%s</title>" % escape(title))
    desc = ["%s %s%% bench-verified" % (b.get("label", b["id"]), pct(*bar_stats(b)[:2]) if bar_stats(b)[0] else "n/a")
            for b in data["bars"]]
    a("<desc id=\"d\">%s</desc>" % escape("; ".join(desc)))
    a("<defs>")
    a('<linearGradient id="gw" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="%s"/>'
      '<stop offset=".55" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'
      % (T["word_top"], T["word_mid"], T["word_bot"]))
    a('<linearGradient id="gt" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#a8ecff"/>'
      '<stop offset=".5" stop-color="#4cc4e6"/><stop offset="1" stop-color="#1b6f9a"/></linearGradient>')
    a('<pattern id="pg" width="24" height="24" patternUnits="userSpaceOnUse">'
      '<path d="M24 0H0V24" fill="none" stroke="%s" stroke-width="1"/></pattern>' % T["grid"])
    a('<pattern id="pl" x="0" y="0" width="6" height="6" patternUnits="userSpaceOnUse">'
      '<path d="M6 0H0V6" fill="none" stroke="#071018" stroke-width="1.3" stroke-opacity=".9"/></pattern>')
    a('<pattern id="pl5" x="0" y="0" width="5" height="7" patternUnits="userSpaceOnUse">'
      '<path d="M5 0H0V7" fill="none" stroke="#071018" stroke-width="1.2" stroke-opacity=".9"/></pattern>')
    a('<pattern id="pl3" x="0" y="0" width="3" height="3" patternUnits="userSpaceOnUse">'
      '<path d="M3 0H0V3" fill="none" stroke="#071018" stroke-width=".8" stroke-opacity=".8"/></pattern>')
    a('<pattern id="pd" width="4" height="4" patternUnits="userSpaceOnUse">'
      '<rect x="1" y="1" width="2" height="2" fill="%s"/></pattern>' % T["ticker_dot"])
    a('<filter id="gl" x="-10%" y="-30%" width="120%" height="160%"><feGaussianBlur stdDeviation="2.2" '
      'result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>')
    a('<filter id="gh" x="-10%" y="-40%" width="120%" height="180%"><feGaussianBlur stdDeviation="2.2"/></filter>')
    if sonar:
        a('<linearGradient id="sea" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#07283b"/>'
          '<stop offset=".6" stop-color="#04141e"/><stop offset="1" stop-color="#02090e"/></linearGradient>'
          '<linearGradient id="ray" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#7fe7ff" stop-opacity=".14"/>'
          '<stop offset="1" stop-color="#7fe7ff" stop-opacity="0"/></linearGradient>'
          '<radialGradient id="scope" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#05324a"/>'
          '<stop offset=".8" stop-color="#021a28"/><stop offset="1" stop-color="#010d15"/></radialGradient>'
          '<linearGradient id="sweep" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#36f0d0" stop-opacity="0"/>'
          '<stop offset="1" stop-color="#36f0d0" stop-opacity=".5"/></linearGradient>'
          '<clipPath id="cs"><circle cx="150" cy="250" r="116"/></clipPath>'
          '<clipPath id="cp"><rect x="286" y="96" width="983" height="315"/></clipPath>')
    a("</defs>")
    a("<style>@keyframes sw{to{transform:rotate(360deg)}}.sw{transform-origin:150px 250px;animation:sw 6s linear infinite}"
      "@keyframes bl{0%{opacity:1}70%,100%{opacity:.3}}.bl{animation:bl 6s linear infinite}"
      "@keyframes up{from{transform:translateY(0);opacity:.8}to{transform:translateY(-120px);opacity:0}}"
      ".bu{animation:up 9s linear infinite}")
    a("@keyframes s{0%,100%{opacity:1}50%{opacity:.78}}.lit{animation:s 5s ease-in-out infinite}"
      "@keyframes pu{0%,100%{opacity:.35}40%{opacity:1}}.pulse{animation:pu 3s ease-in-out infinite}"
      ".ping{transform-origin:150px 250px;transform:scale(0);animation:pg 6s cubic-bezier(.2,.6,.3,1) infinite}"
      "@keyframes pg{0%{transform:scale(.08);opacity:1}45%{transform:scale(1);opacity:0}100%{transform:scale(1);opacity:0}}"
      "@media (prefers-reduced-motion:reduce){.lit,.pulse,.sw,.bl,.bu,.ping{animation:none}.ping{opacity:0}}</style>")

    # frame
    a('<rect x="2" y="2" width="%d" height="%d" rx="22" fill="%s" stroke="%s" stroke-width="3"/>'
      % (W - 4, H - 4, T["bezel"], T["bezel_line"]))
    a('<rect x="16" y="16" width="%d" height="%d" rx="12" fill="%s"/>' % (W - 32, H - 32, T["panel"]))
    a('<rect x="16" y="16" width="%d" height="%d" rx="12" fill="url(#pg)"/>' % (W - 32, H - 32))

    # ticker
    a('<g class="dk"><rect x="34" y="30" width="1492" height="50" rx="4" fill="%s" stroke="%s"/>' % (T["ticker_bg"], T["ticker_line"]))
    a('<rect x="35" y="31" width="1490" height="48" fill="url(#pd)"/>')
    ty = 45
    tk = text(data.get("ticker_left", "RF LAB"), 54, ty, 3, T["ticker_text"])
    tk += text(data.get("ticker_centre", "FREE & OPEN SOURCE • MIT"), 780, ty, 3, T["ticker_text"], "middle")
    tk += text("V" + data["version"] if data.get("version") else "", 1506, ty, 3, T["ticker_text"], "end")
    a(halo(tk) + "</g>")

    if sonar:
        sonar_scope(a, data)
    else:
    # emblem: trident + signal arcs, 6 px cells, 3 px LED grid
        p = 6
        tc = trident_cells()
        ac = arc_cells(9, 0, (5, 8, 11))
        ac = {(x, y + 12) for x, y in ac if y < -2}
        tc = {(x, y + 12) for x, y in tc}
        ex, ey = 150 - 19 * p / 2, 100
        a('<path d="%s" fill="#0f3f5c"/>' % cells_path(ac | tc, ex + 3, ey + 4, p))
        a('<path class="pulse" d="%s" fill="#3fb2e8"/>' % cells_path(ac, ex, ey, p))
        a('<path d="%s" fill="url(#gt)"/>' % cells_path(tc, ex, ey, p))
        a('<rect x="%s" y="%s" width="%d" height="%d" fill="url(#pl3)"/>' % (f(ex), ey, 19 * p, 50 * p))


    # centre panel
    a('<rect x="285" y="95" width="985" height="317" rx="4" fill="%s" stroke="%s"/>' % (T["panel_in"], T["line"]))
    a('<rect x="286" y="96" width="983" height="315" fill="url(#pg)" opacity=".7"/>')
    if sonar:
        sea_panel(a, data)
    else:
        rnd = random.Random(data.get("seed", 3))
        for k, col in enumerate(T["trace"]):
            base = 128 + k * 48
            pts = []
            for xx in range(296, 1262, 8):
                amp = 4 + (12 if rnd.random() < 0.08 else 0)
                pts.append("%d,%s" % (xx, f(base + rnd.uniform(-amp, amp))))
            a('<polyline points="%s" fill="none" stroke="%s" stroke-width="1.6" stroke-opacity=".55"/>' % (" ".join(pts), col))


    word = data.get("wordmark", "POSEIDON ADV")
    if bold:
        pw = ph = 10
        ph = 14
        ww = bold_w(word) * pw
        wx = (285 + (985 - ww) / 2) // 10 * 10
        wy = 105
        a('<path d="%s" fill="%s"/>' % (bold_path(word, wx + 6, wy + 6, pw, ph), T["extrude"]))
        a('<path d="%s" fill="url(#gw)"/>' % bold_path(word, wx, wy, pw, ph))
        a('<rect x="%s" y="%s" width="%s" height="%d" fill="url(#pl5)"/>' % (f(wx), wy, f(ww + 6), 9 * ph + 6))
    else:
        pw, ph = 12, 18
        wx = 285 + (985 - tw(word, 1) * pw) / 2
        wy = 108
        a('<path d="%s" fill="%s"/>' % (text_path(word, wx + 6, wy + 6, 1, pw, ph), T["extrude"]))
        a('<path d="%s" fill="url(#gw)"/>' % text_path(word, wx, wy, 1, pw, ph))
        a('<rect x="%s" y="%s" width="%s" height="%d" fill="url(#pl)"/>' % (f(wx), wy, f(tw(word, 1) * pw + 6), 7 * ph + 6))

    a(text(data.get("strapline", "MULTI-NODE ESP32 RF TEST & DEVELOPMENT LAB"), 777, 262, 3, T["strap"], "middle"))
    a(halo(text(data.get("tagline", ""), 777, 298, 3, T["amber"], "middle")))

    # node chips
    chips = [b for b in data["bars"] if b.get("chip")]
    cp = 3
    widths = [tw(b["label"], cp) + 50 for b in chips]
    gap = 18
    cx = 777 - (sum(widths) + gap * (len(chips) - 1)) / 2
    for b, wdt in zip(chips, widths):
        col = T.get(b["color"], b["color"])
        a('<rect x="%s" y="340" width="%s" height="38" rx="3" fill="%s" fill-opacity=".08" stroke="%s" stroke-opacity=".8"/>'
          % (f(cx), f(wdt), col, col))
        a('<rect x="%s" y="355" width="8" height="8" fill="%s"/>' % (f(cx + 13), col))
        a(text(b["label"], cx + 34, 349, cp, col))
        cx += wdt + gap

    # levels panel
    a('<rect x="1290" y="95" width="236" height="317" rx="4" fill="%s" stroke="%s"/>' % (T["panel_in"], T["line"]))
    nseg, sh, sg = 20, 8, 3
    top = 138
    bw = 40
    bars = data["bars"][:4]
    step = 236 / len(bars)
    tot_n = tot_b = 0
    for k, b in enumerate(bars):
        col = T.get(b["color"], b["color"])
        n, bench, host = bar_stats(b)
        tot_n += n
        tot_b += bench
        x = 1290 + step * k + (step - bw) / 2
        mid = x + bw / 2
        a(text(b["id"], mid, 107, 3, col, "middle"))
        lit_b = round(nseg * bench / n) if n else 0
        lit_h = (round(nseg * (bench + host) / n) - lit_b) if n else 0
        lit, dim, off = [], [], []
        for s in range(nseg):
            y = top + (nseg - 1 - s) * (sh + sg)
            r = "M%s %dh%dv%dh-%dz" % (f(x), y, bw, sh, bw)
            (lit if s < lit_b else dim if s < lit_b + lit_h else off).append(r)
        if off:
            a('<path d="%s" fill="%s" fill-opacity=".13"/>' % ("".join(off), col))
        if dim:
            a('<path d="%s" fill="%s" fill-opacity=".38"/>' % ("".join(dim), col))
        if lit:
            a('<path class="lit" d="%s" fill="%s" filter="url(#gl)"/>' % ("".join(lit), col))
        a(text(str(pct(n, bench)) if n else "--", mid, 367, 3, T["strap"], "middle"))
    a(text("BENCH %", 1408, 392, 2.5, T["dim_text"], "middle"))

    # footer
    a('<rect x="34" y="426" width="1492" height="46" rx="4" fill="%s" stroke="%s"/>' % (T["panel_in"], T["line"]))
    a('<rect x="52" y="444" width="10" height="10" fill="%s" filter="url(#gl)"/>' % T["green"])
    caps = [c["text"] for c in data.get("capabilities", []) if c.get("state") == "bench"]
    left = " • ".join(["%d NODE TYPES" % len(chips)] + caps)
    lim = 760 if data.get("sample") else 1030
    while tw(left, 3) > lim and caps:
        caps.pop()
        left = " • ".join(["%d NODE TYPES" % len(chips)] + caps)
    a(text(left, 74, 439, 3, T["dim_text"]))
    if data.get("sample"):
        a(text("SAMPLE DATA", 1110, 439, 3, T["amber"], "end"))
    allp = pct(tot_n, tot_b) if tot_n else 0
    a(text("%d%%" % allp, 1186, 439, 3, T["strap"], "end"))
    ns, sw, sgp = 24, 9, 4
    lit_all = round(ns * allp / 100)
    for s in range(ns):
        x = 1198 + s * (sw + sgp)
        t = s / (ns - 1)
        c = mix("#3ddc4a", "#ffb224", t)
        if s < lit_all:
            a('<rect class="lit" x="%d" y="438" width="%d" height="22" fill="%s"/>' % (x, sw, c))
        else:
            a('<rect x="%d" y="438" width="%d" height="22" fill="%s" fill-opacity=".14"/>' % (x, sw, c))
    a("</svg>")
    return "\n".join(o) + "\n"


def sonar_scope(a, data):
    """Hybrid emblem: a sonar scope with the trident at its heart; one contact per node."""
    cx, cy, R = 150, 250, 116
    a('<g class="dk">')
    a('<circle cx="%d" cy="%d" r="%d" fill="url(#scope)" stroke="#1c5c78" stroke-width="2"/>' % (cx, cy, R + 6))
    a('<g clip-path="url(#cs)">')
    for k in range(1, 4):
        a('<circle cx="%d" cy="%d" r="%s" fill="none" stroke="#1e6f8c" stroke-opacity=".55" stroke-dasharray="2 4"/>'
          % (cx, cy, f(R * k / 3)))
    for ang in range(0, 360, 45):
        a('<line x1="%d" y1="%d" x2="%s" y2="%s" stroke="#1e6f8c" stroke-opacity="%s"/>'
          % (cx, cy, f(cx + R * math.cos(math.radians(ang))), f(cy + R * math.sin(math.radians(ang))),
             ".55" if ang % 90 == 0 else ".22"))
    a('<path class="sw" d="M%d %d L%d %d A%d %d 0 0 0 %s %s Z" fill="url(#sweep)"/>'
      % (cx, cy, cx + R, cy, R, R, f(cx + R * math.cos(math.radians(-50))), f(cy + R * math.sin(math.radians(-50)))))
    p = 3
    tc = trident_cells()
    ex, ey = cx - 19 * p / 2, cy - 38 * p / 2
    a('<path d="%s" fill="#0f3f5c"/>' % cells_path(tc, ex + 2, ey + 2, p))
    a('<path d="%s" fill="url(#gt)"/>' % cells_path(tc, ex, ey, p))
    for k, b in enumerate(data["bars"][:4]):
        col = T.get(b["color"], b["color"])
        n, bench, _ = bar_stats(b)
        ang = math.radians((-135, -45, 45, 135)[k])
        d = R * (0.86 - 0.5 * (bench / n if n else 0))
        bx, by = cx + d * math.cos(ang), cy + d * math.sin(ang)
        delay = ((math.degrees(ang) % 360) / 360.0) * 6
        a('<g class="bl" style="animation-delay:%ss">' % f(delay - 6))
        a('<circle cx="%s" cy="%s" r="9" fill="none" stroke="%s" stroke-opacity=".55"/>' % (f(bx), f(by), col))
        a('<rect x="%s" y="%s" width="8" height="8" fill="%s" filter="url(#gl)"/>' % (f(bx - 4), f(by - 4), col))
        a("</g>")
    # signature motion (owner's pick 2A, 2026-12-04): a sonar ping leaves the trident as each sweep starts
    for k, (op, dl) in enumerate(((".9", 0), (".45", .35))):
        a('<circle class="ping" cx="%d" cy="%d" r="%d" fill="none" stroke="#7fe7ff" stroke-width="3" stroke-opacity="%s" '
          'vector-effect="non-scaling-stroke" style="animation-delay:%ss"/>' % (cx, cy, R, op, f(dl)))
    a("</g></g>")
    a(text("NODE CONTACTS", cx, 382, 2.5, T["dim_text"], "middle"))


def sea_panel(a, data):
    """Hybrid centre panel: deep-sea light shafts, a seabed line and rising bubbles."""
    a('<g clip-path="url(#cp)"><rect x="286" y="96" width="983" height="315" fill="url(#sea)"/>')
    for x0, w0, sk in ((360, 50, 120), (600, 80, 180), (900, 44, 110), (1120, 70, 160)):
        a('<path d="M%d 96h%d l%d 315h-%dz" fill="url(#ray)"/>' % (x0, w0, sk, w0 + 36))
    rnd = random.Random(data.get("seed", 7))
    pts = ["286,412"]
    for xx in range(286, 1272, 30):
        pts.append("%d,%s" % (xx, f(398 + 6 * math.sin(xx / 90.0) + rnd.uniform(-3, 3))))
    pts.append("1270,412")
    a('<polygon points="%s" fill="#02090e"/>' % " ".join(pts))
    for k in range(12):
        bx = 300 + rnd.uniform(0, 950)
        by = 260 + rnd.uniform(0, 130)
        r = rnd.choice((2, 2, 3, 4))
        a('<rect class="bu" x="%s" y="%s" width="%d" height="%d" fill="none" stroke="#7fe7ff" stroke-opacity=".45" '
          'style="animation-delay:-%ss"/>' % (f(bx), f(by), r * 2, r * 2, f(rnd.uniform(0, 9))))
    a("</g>")


# ================================================================ shared bits for the variants
def summary(data):
    bars = data["bars"][:4]
    rows = []
    tn = tb = 0
    for b in bars:
        n, bench, host = bar_stats(b)
        tn += n
        tb += bench
        rows.append((b, T.get(b["color"], b["color"]), n, bench, host))
    caps = [c["text"] for c in data.get("capabilities", []) if c.get("state") == "bench"]
    chips = [b for b in bars if b.get("chip")]
    return rows, (pct(tn, tb) if tn else 0), caps, chips


def head(o, data, extra_defs="", css=""):
    o.append('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" role="img" '
             'aria-labelledby="t d">' % (W, H, W, H))
    o.append('<title id="t">%s</title>' % escape(data.get("title", "POSEIDON ADV")))
    rows, allp, _, _ = summary(data)
    o.append('<desc id="d">%s</desc>' % escape("; ".join(
        "%s %s" % (b.get("label", b["id"]), ("%d%% bench-verified" % pct(n, bb)) if n else "no items yet")
        for b, _, n, bb, _ in rows) + "; overall %d%% bench-verified" % allp))
    o.append("<defs>" + extra_defs +
             '<filter id="gl" x="-20%" y="-40%" width="140%" height="180%"><feGaussianBlur stdDeviation="2.4" '
             'result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>'
             '<filter id="gl2" x="-20%" y="-40%" width="140%" height="180%"><feGaussianBlur stdDeviation="5" '
             'result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>')
    o.append("<style>" + css + "</style>")


def fit_caps(prefix, caps, p, maxw):
    caps = list(caps)
    line = " • ".join([prefix] + caps)
    while tw(line, p) > maxw and caps:
        caps.pop()
        line = " • ".join([prefix] + caps)
    return line


# ================================================================ variant B: ABYSS (deep-sea sonar)
def render_abyss(data):
    o = []
    a = o.append
    rows, allp, caps, chips = summary(data)
    cx, cy, R = 252, 250, 196
    defs = (
        '<linearGradient id="sea" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#06283d"/>'
        '<stop offset=".55" stop-color="#03141f"/><stop offset="1" stop-color="#010609"/></linearGradient>'
        '<linearGradient id="ray" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#7fe7ff" stop-opacity=".16"/>'
        '<stop offset="1" stop-color="#7fe7ff" stop-opacity="0"/></linearGradient>'
        '<radialGradient id="scope" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#05324a"/>'
        '<stop offset=".8" stop-color="#021a28"/><stop offset="1" stop-color="#010d15"/></radialGradient>'
        '<linearGradient id="sweep" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#36f0d0" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#36f0d0" stop-opacity=".55"/></linearGradient>'
        '<linearGradient id="wa" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f2fdff"/>'
        '<stop offset=".5" stop-color="#7fe7ff"/><stop offset="1" stop-color="#1f9fc0"/></linearGradient>'
        '<clipPath id="cs"><circle cx="%d" cy="%d" r="%d"/></clipPath>'
        '<clipPath id="fr"><rect x="2" y="2" width="%d" height="%d" rx="22"/></clipPath>'
        '<pattern id="pw" width="5" height="7" patternUnits="userSpaceOnUse"><path d="M5 0H0V7" fill="none" '
        'stroke="#021019" stroke-width="1.2"/></pattern>' % (cx, cy, R, W - 4, H - 4))
    css = ("@keyframes sw{to{transform:rotate(360deg)}}.sw{transform-origin:%dpx %dpx;animation:sw 6s linear infinite}"
           "@keyframes bl{0%%{opacity:1}70%%,100%%{opacity:.25}}.bl{animation:bl 6s linear infinite}"
           "@keyframes up{from{transform:translateY(0);opacity:.8}to{transform:translateY(-140px);opacity:0}}"
           ".bu{animation:up 9s linear infinite}"
           "@media (prefers-reduced-motion:reduce){.sw,.bl,.bu{animation:none}}" % (cx, cy))
    head(o, data, defs, css)
    a('<g clip-path="url(#fr)"><rect width="%d" height="%d" fill="url(#sea)"/>' % (W, H))
    # light shafts from the surface
    for x0, w0, sk in ((520, 60, 140), (760, 90, 210), (1060, 50, 120), (1300, 80, 190)):
        a('<path d="M%d 0h%d l%d %dh-%dz" fill="url(#ray)"/>' % (x0, w0, sk, H, w0 + 40))
    # seabed contour
    rnd = random.Random(data.get("seed", 7))
    pts = ["0,%d" % H]
    for xx in range(0, W + 1, 40):
        pts.append("%d,%s" % (xx, f(468 + 10 * math.sin(xx / 130.0) + rnd.uniform(-4, 4))))
    pts.append("%d,%d" % (W, H))
    a('<polygon points="%s" fill="#020b11"/>' % " ".join(pts))
    # rising bubbles
    for k in range(14):
        bx = 470 + rnd.uniform(0, 1060)
        by = 300 + rnd.uniform(0, 160)
        r = rnd.choice((2, 2, 3, 4))
        a('<rect class="bu" x="%s" y="%s" width="%d" height="%d" fill="none" stroke="#7fe7ff" stroke-opacity=".5" '
          'style="animation-delay:-%ss"/>' % (f(bx), f(by), r * 2, r * 2, f(rnd.uniform(0, 9))))
    a("</g>")
    a('<rect x="2" y="2" width="%d" height="%d" rx="22" fill="none" stroke="#123447" stroke-width="3"/>' % (W - 4, H - 4))

    # sonar scope
    a('<circle cx="%d" cy="%d" r="%d" fill="url(#scope)" stroke="#1c5c78" stroke-width="2"/>' % (cx, cy, R + 8))
    a('<g clip-path="url(#cs)">')
    for k in range(1, 5):
        a('<circle cx="%d" cy="%d" r="%s" fill="none" stroke="#1e6f8c" stroke-opacity=".55" stroke-dasharray="%s"/>'
          % (cx, cy, f(R * k / 4), "2 4" if k < 4 else "none"))
    for ang in range(0, 360, 30):
        x2 = cx + R * math.cos(math.radians(ang))
        y2 = cy + R * math.sin(math.radians(ang))
        a('<line x1="%d" y1="%d" x2="%s" y2="%s" stroke="#1e6f8c" stroke-opacity="%s"/>'
          % (cx, cy, f(x2), f(y2), ".6" if ang % 90 == 0 else ".25"))
    a('<path class="sw" d="M%d %d L%d %d A%d %d 0 0 0 %s %s Z" fill="url(#sweep)"/>'
      % (cx, cy, cx + R, cy, R, R, f(cx + R * math.cos(math.radians(-50))), f(cy + R * math.sin(math.radians(-50)))))
    # one contact per node: the closer to the centre, the more is bench-verified
    for k, (b, col, n, bench, host) in enumerate(rows):
        ang = math.radians(-120 + k * 80)
        frac = bench / n if n else 0
        d = R * (0.78 - 0.6 * frac)
        bx, by = cx + d * math.cos(ang), cy + d * math.sin(ang)
        delay = ((math.degrees(ang) % 360) / 360.0) * 6
        a('<g class="bl" style="animation-delay:%ss">' % f(delay - 6))
        a('<circle cx="%s" cy="%s" r="13" fill="none" stroke="%s" stroke-opacity=".5"/>' % (f(bx), f(by), col))
        a('<rect x="%s" y="%s" width="10" height="10" fill="%s" filter="url(#gl)"/>' % (f(bx - 5), f(by - 5), col))
        if math.cos(ang) > 0:
            a(text(b["id"], bx - 18, by - 7, 2, col, "end"))
        else:
            a(text(b["id"], bx + 18, by - 7, 2, col))
        a("</g>")
    a("</g>")
    a('<g filter="url(#gl)">' + text("%d%%" % allp, cx, cy - 20, 4, "#e8fbff", "middle") + "</g>")
    a(text("BENCH", cx, cy + 16, 2, "#7fe7ff", "middle"))
    a(text("VERIFIED", cx, cy + 36, 2, "#7fe7ff", "middle"))

    # wordmark
    word = data.get("wordmark", "POSEIDON ADV")
    pw, ph = 9, 12
    ww = bold_w(word) * pw
    wx = (1000 - ww / 2) // 9 * 9
    wy = 42
    a('<path d="%s" fill="#01080d" opacity=".8"/>' % bold_path(word, wx + 5, wy + 7, pw, ph))
    a('<g filter="url(#gl2)"><path d="%s" fill="url(#wa)"/></g>' % bold_path(word, wx, wy, pw, ph))
    a(text(data.get("strapline", ""), 1000, 166, 2.5, "#cfe9f2", "middle"))
    a(text(data.get("tagline", ""), 1000, 196, 2.5, "#ffc547", "middle", ' filter="url(#gl)"'))

    # depth gauges: one row per node
    gx, gw = 700, 640
    for k, (b, col, n, bench, host) in enumerate(rows):
        y = 246 + k * 40
        a(text(b.get("label", b["id"]), gx - 18, y + 3, 2, col, "end"))
        segs = 40
        sw_, sg = gw / segs - 3, 3
        lb = round(segs * bench / n) if n else 0
        lh = (round(segs * (bench + host) / n) - lb) if n else 0
        lit, dim, off = [], [], []
        for s_ in range(segs):
            x = gx + s_ * (sw_ + sg)
            r = "M%s %dh%sv18h-%sz" % (f(x), y, f(sw_), f(sw_))
            (lit if s_ < lb else dim if s_ < lb + lh else off).append(r)
        if off:
            a('<path d="%s" fill="#0b3346" fill-opacity=".7"/>' % "".join(off))
        if dim:
            a('<path d="%s" fill="%s" fill-opacity=".35"/>' % ("".join(dim), col))
        if lit:
            a('<path class="lit" d="%s" fill="%s" filter="url(#gl)"/>' % ("".join(lit), col))
        a(text(("%d%%" % pct(n, bench)) if n else "--", gx + gw + 20, y + 3, 2, "#e8fbff"))
    a(text("BRIGHT = BENCH-VERIFIED   DIM = HOST-CHECKED   DARK = PLANNED", gx, 408, 1.5, "#5f8fa3"))

    # footer
    a(text(fit_caps("%d NODE TYPES" % len(chips), caps, 2, 700), 470, 446, 2, "#9cc3d2"))
    a(text("V%s • %s" % (data.get("version", ""), data.get("licence_short", "MIT • UPSTREAM: EVIL0CTOPUS")),
           1520, 446, 2, "#5fd6ec", "end"))
    if data.get("sample"):
        a(text("SAMPLE DATA", 1520, 24, 2, "#ffc547", "end"))
    a("</svg>")
    return "\n".join(o) + "\n"


# ================================================================ variant C: SCOPE (phosphor oscilloscope)
def render_scope(data):
    o = []
    a = o.append
    rows, allp, caps, chips = summary(data)
    sx, sy, sw, sh = 32, 32, 1196, 436
    defs = (
        '<radialGradient id="crt" cx=".5" cy=".45" r=".75"><stop offset="0" stop-color="#0a2417"/>'
        '<stop offset=".7" stop-color="#05140c"/><stop offset="1" stop-color="#010503"/></radialGradient>'
        '<pattern id="scan" width="4" height="3" patternUnits="userSpaceOnUse"><rect width="4" height="1" '
        'fill="#000" fill-opacity=".35"/></pattern>'
        '<linearGradient id="metal" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2a3036"/>'
        '<stop offset="1" stop-color="#14181c"/></linearGradient>'
        '<linearGradient id="ph" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#e9ffe9"/>'
        '<stop offset=".45" stop-color="#8dff9e"/><stop offset="1" stop-color="#2fd162"/></linearGradient>'
        '<clipPath id="scr"><rect x="%d" y="%d" width="%d" height="%d" rx="26"/></clipPath>'
        '<pattern id="pw" x="0" y="0" width="5" height="6" patternUnits="userSpaceOnUse"><path d="M5 0H0V6" '
        'fill="none" stroke="#03120a" stroke-width="1.3"/></pattern>' % (sx, sy, sw, sh))
    css = ("@keyframes run{to{transform:translateX(var(--l))}}.run{animation:run 4s linear infinite}"
           "@keyframes fl{0%,100%{opacity:1}50%{opacity:.9}}.fl{animation:fl .12s steps(2) infinite}"
           "@media (prefers-reduced-motion:reduce){.run,.fl{animation:none}}")
    head(o, data, defs, css)
    # chassis
    a('<rect x="2" y="2" width="%d" height="%d" rx="22" fill="url(#metal)" stroke="#3a434b" stroke-width="3"/>' % (W - 4, H - 4))
    a('<rect x="%d" y="%d" width="%d" height="%d" rx="30" fill="#000" stroke="#0e1114" stroke-width="8"/>'
      % (sx - 6, sy - 6, sw + 12, sh + 12))
    a('<g clip-path="url(#scr)"><rect x="%d" y="%d" width="%d" height="%d" fill="url(#crt)"/>' % (sx, sy, sw, sh))
    # graticule: 12 x 8 divisions with minor ticks on the centre lines
    gx0, gy0, gw, gh = 62, 196, 1136, 200
    dx, dy = gw / 12.0, gh / 4.0
    for i in range(13):
        a('<line x1="%s" y1="%d" x2="%s" y2="%d" stroke="#2c7a46" stroke-opacity=".35" stroke-dasharray="1 4"/>'
          % (f(gx0 + i * dx), gy0, f(gx0 + i * dx), gy0 + gh))
    for j in range(5):
        a('<line x1="%d" y1="%s" x2="%d" y2="%s" stroke="#2c7a46" stroke-opacity=".35" stroke-dasharray="1 4"/>'
          % (gx0, f(gy0 + j * dy), gx0 + gw, f(gy0 + j * dy)))
    a('<rect x="%d" y="%d" width="%d" height="%d" fill="none" stroke="#2c7a46" stroke-opacity=".6"/>' % (gx0, gy0, gw, gh))
    # one channel per node: amplitude = bench share, faint envelope = bench + host share
    lane = gh / 4.0
    for k, (b, col, n, bench, host) in enumerate(rows):
        base = gy0 + lane * k + lane / 2
        lam = (90, 120, 70, 150)[k % 4]
        amp_b = (lane / 2 - 4) * (bench / n) if n else 0
        amp_h = (lane / 2 - 4) * ((bench + host) / n) if n else 0
        for amp, op, wdt in ((amp_h, ".28", 1.4), (amp_b, "1", 2.2)):
            if n and amp <= 0:
                continue
            pts = []
            x = gx0 - lam
            while x <= gx0 + gw + 2:
                ph_ = (x - gx0) / lam * 2 * math.pi
                yv = base - amp * (math.sin(ph_) + (0.25 * math.sin(3 * ph_) if k % 2 else 0))
                pts.append("%s,%s" % (f(x), f(yv)))
                x += 4
            a('<g clip-path="url(#lane%d)"><polyline class="run" style="--l:%dpx" points="%s" fill="none" stroke="%s" '
              'stroke-width="%s" stroke-opacity="%s" filter="url(#gl)"/></g>'
              % (k, lam, " ".join(pts), col, f(wdt), op))
        if not n:
            a('<line x1="%d" y1="%s" x2="%d" y2="%s" stroke="%s" stroke-opacity=".5" stroke-dasharray="6 6"/>'
              % (gx0, f(base), gx0 + gw, f(base), col))
        a('<clipPath id="lane%d"><rect x="%d" y="%s" width="%d" height="%s"/></clipPath>' % (k, gx0, f(base - lane / 2), gw, f(lane)))
        a('<rect x="%d" y="%s" width="44" height="18" rx="2" fill="%s"/>' % (gx0 + 6, f(base - lane / 2 + 4), col))
        a(text("CH%d" % (k + 1), gx0 + 28, base - lane / 2 + 7, 2, "#04110a", "middle"))
    # wordmark in phosphor
    word = data.get("wordmark", "POSEIDON ADV")
    pw, ph = 10, 12
    ww = bold_w(word) * pw
    wx = (sx + (sw - ww) / 2) // 10 * 10
    wy = 54
    a('<g class="fl" filter="url(#gl2)"><path d="%s" fill="url(#ph)"/></g>' % bold_path(word, wx, wy, pw, ph))
    a('<rect x="%s" y="%d" width="%d" height="%d" fill="url(#pw)"/>' % (f(wx), wy, ww, 9 * ph))
    a(text(data.get("strapline", ""), sx + sw / 2, 168, 2, "#b9f5c4", "middle"))
    a(text(data.get("tagline", ""), sx + sw / 2, 412, 2.5, "#ffc547", "middle", ' filter="url(#gl)"'))
    a(text(fit_caps("%d NODE TYPES" % len(chips), caps, 2, 1000), sx + 30, 442, 2, "#6fd88a"))
    a('<rect x="%d" y="%d" width="%d" height="%d" fill="url(#scan)"/></g>' % (sx, sy, sw, sh))

    # side panel: measurements
    px = 1250
    a(text("MEASURE", px + 140, 40, 2, "#c7d0d8", "middle"))
    a('<line x1="%d" y1="62" x2="%d" y2="62" stroke="#47525c"/>' % (px, px + 280))
    for k, (b, col, n, bench, host) in enumerate(rows):
        y = 76 + k * 52
        a('<rect x="%d" y="%d" width="12" height="12" fill="%s"/>' % (px, y + 1, col))
        a(text("CH%d %s" % (k + 1, b["id"]), px + 20, y, 2, col))
        a(text(("%d%%" % pct(n, bench)) if n else "--", px + 280, y, 2, "#eef3f6", "end"))
        a('<rect x="%d" y="%d" width="280" height="8" rx="2" fill="#0c0f12"/>' % (px, y + 22))
        if n:
            hw = 280 * (bench + host) / n
            bw = 280 * bench / n
            if hw:
                a('<rect x="%d" y="%d" width="%s" height="8" rx="2" fill="%s" fill-opacity=".3"/>' % (px, y + 22, f(hw), col))
            if bw:
                a('<rect class="lit" x="%d" y="%d" width="%s" height="8" rx="2" fill="%s"/>' % (px, y + 22, f(bw), col))
    a('<line x1="%d" y1="290" x2="%d" y2="290" stroke="#47525c"/>' % (px, px + 280))
    a(text("ALL", px, 306, 3, "#c7d0d8"))
    a('<g filter="url(#gl)">' + text("%d%%" % allp, px + 280, 302, 4, "#8dff9e", "end") + "</g>")
    a(text("BENCH-VERIFIED", px + 280, 336, 1.5, "#7d8891", "end"))
    # knobs
    for k in range(3):
        kx, ky = px + 40 + k * 100, 382
        a('<circle cx="%d" cy="%d" r="22" fill="#1b2025" stroke="#4a545d" stroke-width="2"/>' % (kx, ky))
        ang = math.radians(-130 + k * 70)
        a('<line x1="%d" y1="%d" x2="%s" y2="%s" stroke="#d7dee4" stroke-width="3" stroke-linecap="round"/>'
          % (kx, ky, f(kx + 15 * math.sin(ang)), f(ky - 15 * math.cos(ang))))
    a(text("V%s" % data.get("version", ""), px, 432, 2, "#c7d0d8"))
    a(text(data.get("licence_short", "MIT • UPSTREAM: EVIL0CTOPUS"), px, 456, 1.5, "#7d8891"))
    if data.get("sample"):
        a(text("SAMPLE DATA", px + 280, 432, 2, "#ffc547", "end"))
    a("</svg>")
    return "\n".join(o) + "\n"


# ---------------------------------------------------------------- 1C: one adaptive SVG (owner's pick, 2026-12-04)
# "Tide Day": chart-recorder paper, ink-blue wordmark, pale sea. The sonar scope and the ticker stay dark
# instruments (class "dk"). Light mode is plain CSS: attribute selectors override the dark presentation
# attributes under prefers-color-scheme: light, so the SVG stays script-free and the dark look is unchanged.
LIGHT = {
    "#07090c": "#d8d1bf", "#26313c": "#a39a84", "#0b1016": "#f3eee1", "#0d131a": "#faf7ef", "#1d2833": "#cbc2ad",
    "#121a22": "#e5dece", "#071018": "#eef7f8",
    "#b4f0ff": "#127ca3", "#5fd6ec": "#0c5d80", "#17a79a": "#0a3f58", "#36424e": "#a9cbd2",
    "#d4dbe3": "#1f2a33", "#8b97a4": "#56616c", "#ffb224": "#a85f00",
    "#07283b": "#e6f5f7", "#04141e": "#c9e7ec", "#02090e": "#93c6cf", "#7fe7ff": "#2b8fb0",
    "#3ddc4a": "#1d8f2a", "#ff9a1f": "#b85f00", "#3b8cff": "#1d58c4", "#d54cf0": "#8f27ab",
}


def adaptive(svg):
    rules = []
    for dark, light in sorted(LIGHT.items()):
        for attr in ("fill", "stroke", "stop-color"):
            rules.append('[%s="%s"]:not(.dk *){%s:%s}' % (attr, dark, attr, light))
    css = "@media (prefers-color-scheme:light){%s}" % "".join(rules)
    return svg.replace("</style>", css + "</style>", 1)


STYLES = {"lab": lambda d: render(d, True), "tide": lambda d: render(d, True, True), "classic": lambda d: render(d, False),
          "abyss": render_abyss, "scope": render_scope}


def pct(n, b):
    return round(100 * b / n) if n else 0


def mix(c1, c2, t):
    a = [int(c1[i:i + 2], 16) for i in (1, 3, 5)]
    b = [int(c2[i:i + 2], 16) for i in (1, 3, 5)]
    return "#%02x%02x%02x" % tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--in", dest="src", default="docs/progress.json")
    ap.add_argument("--out", default="docs/assets/banner.svg")
    ap.add_argument("--style", choices=sorted(STYLES), default=None,
                    help="look: tide (default, chosen by the owner 2026-12-04), lab, abyss, scope, classic; or set \"style\" in the JSON")
    ap.add_argument("--theme", choices=("auto", "dark"), default=None,
                    help="auto (tide default): dark art that switches to the light 'Tide Day' cut under prefers-color-scheme: light")
    ap.add_argument("--check", action="store_true", help="fail if --out is out of date")
    args = ap.parse_args()
    data = json.loads(pathlib.Path(args.src).read_text(encoding="utf-8"))
    for b in data.get("bars", []):
        for it in b.get("items") or []:
            if it.get("state") not in ("planned", "host", "bench"):
                sys.exit("bad state %r in %s" % (it.get("state"), b.get("id")))
    style = args.style or data.get("style", "tide")
    svg = STYLES[style](data)
    if (args.theme or data.get("theme", "auto" if style == "tide" else "dark")) == "auto":
        svg = adaptive(svg)
    out = pathlib.Path(args.out)
    if args.check:
        if not out.exists() or out.read_text(encoding="utf-8") != svg:
            print("banner: %s is out of date; run banner.py and commit it" % out)
            return 1
        print("banner: up to date")
        return 0
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(svg, encoding="utf-8")
    print("banner: wrote %s (%d bytes)" % (out, len(svg)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
