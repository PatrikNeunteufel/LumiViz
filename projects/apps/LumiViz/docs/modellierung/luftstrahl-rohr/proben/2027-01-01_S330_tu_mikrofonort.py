"""S330 (38-4, FL22 a): what one microphone position does to the register medians of the TU flute, against the mean over all 32, and
at how many positions the real flute would hold FL12 a against its own mean.

    python 2027-01-01_S330_tu_mikrofonort.py <folder written by 2027-01-01_S330_tu_export.m>
"""
import glob
import importlib.util
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))


def load(name, file):
    s = importlib.util.spec_from_file_location(name, os.path.join(HERE, file))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


m = load("m", "2027-01-01_S330_tu_teiltoene.py")


def one(a):
    folder, name, strength, key, s0, s1 = a
    x = np.fromfile(os.path.join(folder, name), dtype=np.float32).reshape(-1, 32).astype(float)
    h = m.held(x) or (s0, s1)
    return strength, key, m.measure(x[h[0]:h[1]], key)[2]


def values(p):
    """h1..h8 and the centroid per column"""
    q = p / p.sum(axis=0)
    return np.vstack([m.db(q[:8]), (q * np.arange(1, 31)[:, None]).sum(axis=0)])


if __name__ == "__main__":
    w = load("w", "2027-01-01_S328_weg_suche.py")
    tones = []
    for f in glob.glob(os.path.join(sys.argv[1], "tones_*.tsv")):
        for c in (line.split() for line in open(f)):
            tones.append((sys.argv[1], c[0], c[1], int(c[2]), int(c[5]), int(c[6])))
    with ProcessPoolExecutor(8) as pool:
        got = list(pool.map(one, tones))
    h4, h8, c0 = w.TOLERANCE["flute"]
    print("register medians, single position minus mean of 32")
    for s in ("pp", "ff"):
        for reg in (1, 2, 3):
            sel = [p for t, k, p in got if t == s and w.register("flute", k) == reg]
            mean = np.median([values(p.mean(axis=1, keepdims=True))[:, 0] for p in sel], axis=0)
            each = np.median([values(p) for p in sel], axis=0)
            d = each - mean[:, None]
            bad = [sum(abs(d[i, j]) > (h4 if i < 4 else h8) for i in range(8)) + (abs(math.log(each[8, j] / mean[8])) > math.log(c0)) for j in range(32)]
            a, b, c, e = *np.percentile(d[1], [10, 90]), *np.percentile(d[2], [10, 90])
            print(f"{s} register {reg} (n{len(sel)}): median position H1..H8 " + " ".join(f"{v:+.1f}" for v in np.median(d[:8], axis=1))
                  + f" | 10..90 % H2 {a:+.1f}..{b:+.1f}, H3 {c:+.1f}..{e:+.1f} | FL12 held at {sum(v <= 1 for v in bad)} of 32")
