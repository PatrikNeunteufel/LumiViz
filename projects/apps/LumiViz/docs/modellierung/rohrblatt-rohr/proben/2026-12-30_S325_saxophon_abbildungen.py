"""Bore and tone holes of a tenor (Jensch & Grothe 2021, Figs. 3 and 4) and hole places of an alto (Ukshini & Dirckx 2025, Fig. 2).

Usage: python 2026-12-30_S325_saxophon_abbildungen.py <folder with the images>
  the images come from the papers in quellen/rohrblatt-rohr:
  pdfimages -png -f 2 -l 2 Jensch_….pdf jim ; pdfimages -png -f 6 -l 6 Ukshini_…2025….pdf ukim ; pdftocairo -svg -f 3 -l 3 Jensch_….pdf je3.svg

Prints pixel readings turned into mm. One pixel of the tenor drawing is about 1.6 mm along x and 0.6 mm in the radius.
"""
import re
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

F = sys.argv[1] + "/"


def tenor():
    im = np.asarray(Image.open(F + "jim-000.png").convert("L"), float)
    h, w = im.shape
    top = im[: h // 2]
    dark = top < 90
    # the axis: the longest dark (or grey) horizontal line at the bottom of the panel, the frame at the left
    rows = (top < 120).sum(1)
    print("size", w, h, "rows with long lines", [(i, int(n)) for i, n in enumerate(rows) if n > 0.6 * w])
    cols = (top < 120).sum(0)
    print("columns with long lines", [(i, int(n)) for i, n in enumerate(cols) if n > 0.35 * (h // 2)][:10])
    np.save(F + "tenor.npy", im)
    lab, n = ndimage.label(dark)
    for i, s in enumerate(ndimage.find_objects(lab), 1):
        hh, ww = s[0].stop - s[0].start, s[1].stop - s[1].start
        if hh >= 3 and ww >= 3:
            print(f"component x {s[1].start}..{s[1].stop - 1} y {s[0].start}..{s[0].stop - 1} fill {(lab[s] == i).mean():.2f}")


def radii():
    text = open(F + "je3.svg", encoding="utf-8").read()
    pts = []
    for m in re.finditer(r"<path[^>]*?/>", text, re.S):
        if 'stroke="rgb(92.96875%' in m.group(0):
            n = np.array(re.findall(r"[-\d.]+", re.sub(r"[A-Za-z]", " ", re.search(r'\bd="([^"]*)"', m.group(0)).group(1))), float).reshape(-1, 2)
            t = re.search(r'transform="matrix\(([^)]*)\)"', m.group(0))
            if t:
                a, b, c, d, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
                n = np.stack([a * n[:, 0] + c * n[:, 1] + e, b * n[:, 0] + d * n[:, 1] + f], 1)
            pts.append(n)
    for p in pts:
        if len(p) > 5:
            print("radii line", len(p), np.round(p, 2).tolist())
    for m in re.finditer(r"<path[^>]*?/>", text, re.S):
        if 'stroke="rgb(87.304688%' in m.group(0):
            print("grid", re.search(r'\bd="([^"]*)"', m.group(0)).group(1)[:70], (re.search(r'transform="([^"]*)"', m.group(0)) or [0, ""])[1][:70])


def alto():
    im = np.asarray(Image.open(F + "ukim-000.png").convert("RGB"), float)
    h, w, _ = im.shape
    part = im[: int(h * 0.27), : w // 2]
    sat = part.max(2) - part.min(2)
    dark = part.max(2) < 140
    grey = (sat < 30) & (part.max(2) < 215)
    print("alto size", w, h)
    rows = grey.sum(1)
    print("axis rows", [(i, int(n)) for i, n in enumerate(rows) if n > 300])
    lab, n = ndimage.label(ndimage.binary_closing(sat > 40, iterations=2))
    for i, s in enumerate(ndimage.find_objects(lab), 1):
        hh, ww = s[0].stop - s[0].start, s[1].stop - s[1].start
        if hh >= 5 and ww >= 5:
            print(f"disc x {(s[1].start + s[1].stop - 1) / 2:.1f} y {(s[0].start + s[0].stop - 1) / 2:.1f} w {ww} h {hh} fill {(lab[s] == i).mean():.2f}")
    r = max(range(len(rows)), key=lambda k: rows[k])
    ticks = [c for c in range(w // 2) if grey[r - 9 : r - 3, c].sum() >= 5]
    print("axis row", r, "ticks", ticks, "from", np.flatnonzero(grey[r])[[0, -1]])


tenor()
radii()
alto()
