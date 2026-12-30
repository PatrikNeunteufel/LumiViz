"""Grothe 2014 Fig. 2.14: measured (grey) and calculated (black) curve per panel from the vector data.

Usage: python 2026-12-30_S325_grothe_abb2_14.py <page 43 as svg> (pdftocairo -svg -f 43 -l 43 Grothe_….pdf g43.svg); prints Hz / MPa·s/m³ / Q
"""
import re
import sys
import numpy as np

T = sys.argv[1]
text = open(T, encoding="utf-8").read()
grey, black, frames = [], [], []
for m in re.finditer(r"<path[^>]*?/>", text, re.S):
    tag = m.group(0)
    s = re.search(r'stroke="([^"]*)"', tag)
    if not s:
        continue
    d = re.search(r'\bd="([^"]*)"', tag).group(1)
    n = np.array(re.findall(r"[-\d.]+", re.sub(r"[A-Za-z]", " ", d)), float)
    if len(n) < 4 or len(n) % 2:
        continue
    p = n.reshape(-1, 2)
    t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
    if t:
        a, b, c, dd, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
        p = np.stack([a * p[:, 0] + c * p[:, 1] + e, b * p[:, 0] + dd * p[:, 1] + f], 1)
    if "80.099487%" in s[1]:
        grey.append(p)
    elif len(p) > 40:
        black.append(p)
    elif np.ptp(p[:, 0]) > 80 and np.ptp(p[:, 1]) > 30:
        frames.append((p.min(0), p.max(0)))
uniq = []
for a, b in frames:
    if not any(np.allclose(a, c, atol=1) and np.allclose(b, d, atol=1) for c, d in uniq):
        uniq.append((a, b))
uniq.sort(key=lambda q: (round(q[0][0] / 100), q[0][1]))


def collect(paths, a, b):
    q = [p for p in paths if p[:, 0].min() >= a[0] - 1 and p[:, 0].max() <= b[0] + 1 and p[:, 1].min() >= a[1] - 1 and p[:, 1].max() <= b[1] + 1]
    if not q:
        return None
    q = np.concatenate(q)
    return q[np.argsort(q[:, 0], kind="stable")]


def peaks(c, a, b, lo, hi, f0=20.0, count=9):
    f = f0 + (c[:, 0] - a[0]) / (b[0] - a[0]) * (2500 - f0)
    z = 10 ** (hi - (c[:, 1] - a[1]) / (b[1] - a[1]) * (hi - lo))
    out, last = [], 0
    for k in range(len(f)):
        near = np.abs(f - f[k]) < 12
        if z[k] == z[near].max() and z[near][0] < z[k] * .97 and z[near][-1] < z[k] * .97 and f[k] - last > 12:
            last = f[k]
            g = z[k] / 2 ** .5
            i = j = k
            while i > 0 and z[i] > g:
                i -= 1
            while j < len(z) - 1 and z[j] > g:
                j += 1
            out.append("%.0f/%.0f/Q%.1f" % (f[k], z[k] / 1e6, f[k] / max(1e-9, f[j] - f[i])))
    return out[:count]


if __name__ == "__main__":
    for a, b in uniq:
        g, k = collect(grey, a, b), collect(black, a, b)
        print(np.round(a, 1), np.round(b, 1), None if g is None else len(g), None if k is None else len(k))
        if g is not None:
            # the axis runs from 1e6 to 10^8.5 (the tick 10^8 at 4/5 of the height)
            print("  measured  ", *peaks(g, a, b, 6, 8.5))
            print("  calculated", *(peaks(k, a, b, 6, 8.5) if k is not None else []))
