"""Peaks of the two grey curves of Grothe 2014 Fig. 2.13 from the vector data (svg by pdftocairo)."""
import re
import sys

import numpy as np

text = open(sys.argv[1], encoding="utf-8").read()
grey = {0: [], 1: []}
for m in re.finditer(r"<path[^>]*?/>", text, re.S):
    tag = m.group(0)
    if "80.099487%" not in tag:
        continue
    pts = np.array(re.findall(r"[-\d.]+", re.sub(r"[A-Za-z]", " ", re.search(r'\bd="([^"]*)"', tag).group(1))), float).reshape(-1, 2)
    t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
    if t:
        a, b, c, d, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
        pts = np.stack([a * pts[:, 0] + c * pts[:, 1] + e, b * pts[:, 0] + d * pts[:, 1] + f], 1)
    grey[int(pts[:, 1].mean() > 300)].append(pts)
X0, X1 = 137.8125, 489.2187
for i, (top, bottom) in enumerate(((96.918, 257.4727), (322.0938, 482.6484))):
    p = np.concatenate(grey[i])
    p = p[np.argsort(p[:, 0], kind="stable")]
    f = (p[:, 0] - X0) / (X1 - X0) * 2500
    z = 0.1 + (bottom - p[:, 1]) / (bottom - top) * 10.9  # the axis runs from 0.1 (minimum of the data) to 11
    out = []
    for k in range(len(f)):
        near = np.abs(f - f[k]) < 9
        if z[k] == z[near].max() and z[near][0] < z[k] and z[near][-1] < z[k] and (not out or f[k] - out[-1][0] > 9):
            out.append((f[k], z[k]))
    print("B1" if i == 0 else "F3", len(p), " ".join(f"{a:.1f}/{b:.2f}" for a, b in out))
