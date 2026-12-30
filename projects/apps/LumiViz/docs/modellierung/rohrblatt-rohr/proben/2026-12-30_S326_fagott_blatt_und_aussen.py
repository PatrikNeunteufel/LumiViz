"""37-7c (S326): partials inside the bassoon reed and at 1.5 m after Grothe 2014 Fig. 5.17, against the core.

    pdftocairo -svg -f 123 -l 123 Grothe_2014_BassoonAcoustics_Diss_TUDresden.pdf page.svg
    python 2026-12-30_S326_fagott_blatt_und_aussen.py page.svg [model.tsv]

The circles are vector data: the centre gives note and partial, the grey the level (0 dB black, -24 dB white; weaker partials are not
drawn). Artificial mouth, moderate dynamic, one bassoon of today, microphone in a reflecting room.
model.tsv: key, H1-H10 in the reed, H1-H10 outside [dB], at mf.
Prints per note both spectra against the strongest partial and what the way out does: (outside - reed) against its mean over the
partials that both have; then the median difference model - Grothe per partial and register.
"""
import re
import sys

import numpy as np

SVG = open(sys.argv[1], encoding="utf-8").read()
N = "C C# D D# E F F# G G# A A# B".split()
circles = []
for m in re.finditer(r'<path [^>]*fill="rgb\(([\d.]+)%[^"]*"[^>]*stroke-width="5"[^>]*transform="matrix\(([^)]*)\)"', SVG):
    t = [float(x) for x in m.group(2).split(",")]
    circles.append((t[4], t[5], -24 * float(m.group(1)) / 100))
xs = sorted({round(c[0], 0) for c in circles})
c = np.array(circles)
middle = 0.5 * (c[:, 0].min() + c[:, 0].max())
plots = []
for side in (c[c[:, 0] < middle], c[c[:, 0] >= middle]):
    x0, x1 = side[:, 0].min(), side[:, 0].max()
    y0, y1 = side[:, 1].min(), side[:, 1].max()
    d = np.full((41, 10), np.nan)
    for x, y, level in side:
        d[int(round((y - y0) / (y1 - y0) * 40)), int(round((x - x0) / (x1 - x0) * 9))] = level
    plots.append(d)
reed, outside = plots
print(len(circles), "circles; Bb1 to D5")


def line(v):
    return " ".join("   ." if np.isnan(x) else f"{x:4.0f}" for x in v)


model = {}
if len(sys.argv) > 2:
    for l in open(sys.argv[2]):
        v = [float(x) for x in l.split()]
        a, b = np.array(v[1:11]), np.array(v[11:21])
        model[int(v[0])] = (a - a.max(), b - b.max())
print("note: reed | outside | outside - reed, each H1-H10" + ("; second line the model" if model else ""))
sums = {}
for i in range(41):
    k = 34 + i
    r, o = reed[i], outside[i]
    way = o - r
    print(f"{N[k % 12]}{k // 12 - 1:<3d}", line(r), "|", line(o), "|", line(way - np.nanmean(way)))
    if k in model:
        a, b = model[k]
        w = np.where(np.isnan(way), np.nan, b - a)
        print("     ", line(a), "|", line(b), "|", line(w - np.nanmean(w)))
        g = 1 if k < 54 else 2
        # silent circles stand for at most -24 dB
        sums.setdefault(g, []).append((np.maximum(a, -24) - np.nan_to_num(r, nan=-24), np.maximum(b, -24) - np.nan_to_num(o, nan=-24), w - np.nanmean(w) - way + np.nanmean(way)))
for g, v in sums.items():
    print("register", g, "median model - Grothe: reed", line(np.nanmedian([x[0] for x in v], axis=0)), "| outside", line(np.nanmedian([x[1] for x in v], axis=0)), "| way",
          line(np.nanmedian([x[2] for x in v], axis=0)))
