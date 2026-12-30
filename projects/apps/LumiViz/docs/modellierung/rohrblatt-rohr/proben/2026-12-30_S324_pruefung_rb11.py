"""Check of the calculation in report rb11 (tone holes of the clarinet, Debut et al. 2005).

Usage: python 2026-12-30_S324_pruefung_rb11.py <folder of the run rb11 in the Research-Werkbank>

1. rb11 uses Eq. (16) without the exponent -1: h_r = 0.82 r (1 + (0.77 k r)^2) / (1 + 0.77 k r).
   The page image (p. 11) has the inverse of the bracket.
2. rb11 shifts the holes by -12 mm but keeps the 89 mm cylinder in front, although Debut replaces the
   mouthpiece by a cylinder of 77 mm (Tab. 3).
Prints both effects for five of the simplified fingerings.
"""
import pathlib
import re
import sys

import numpy as np

run = pathlib.Path(sys.argv[1])
source = (run / "rohr.py").read_text("utf-8")
WRONG = "hr = 0.82 * b * (1 + (0.77 * k * b) ** 2) / (1 + 0.77 * k * b)"
RIGHT = "hr = 0.82 * b * (1 + 0.77 * k * b) / (1 + (0.77 * k * b) ** 2)"
assert source.count(WRONG) == 1
old, new = {}, {}
exec(source, old)
exec(source.replace(WRONG, RIGHT), new)

script = (run / "teil1_klarinette.py").read_text("utf-8")
table = re.search(r"TAB3 = (\[.*?\)\])", script, re.S).group(1)
HOLES = eval(table)
assert len(HOLES) == 24
BORE = [(0.0, .0074), (.089, .0074), (.1175, .0073), (.11751, .0078), (.1525, .00725), (.4925, .00725), (.526, .00755),
        (.565, .00845), (.5782, .0092), (.598, .0111), (.664, .03)]
SHIFTED = [BORE[0]] + [(x - .012, r) for x, r in BORE[1:]]


def peaks(module, bore, k):
    holes = [(l / 1000 - .012, r / 1000, h / 1000, n <= k) for n, l, r, h in HOLES]
    b = module["Bohrung"](bore, holes)
    f = np.arange(120.0, 400.0)
    f1 = module["moden"](f, b.impedanz(f), 1)[0][0]
    g = np.arange(np.floor(2.7 * f1), 3.3 * f1)
    return f1, module["moden"](g, b.impedanz(g), 1)[0][0] / f1


for k in (0, 3, 5, 11, 19):
    a, b, c = peaks(old, BORE, k), peaks(new, BORE, k), peaks(new, SHIFTED, k)
    print(f"holes 1..{k:2d} open: rb11 {a[0]:6.1f} Hz, f2/f1 {a[1]:.3f} | h_r corrected {1200 * np.log2(b[0] / a[0]):+6.1f} cents, {b[1]:.3f}"
          f" | and bore -12 mm {1200 * np.log2(c[0] / a[0]):+6.1f} cents, {c[1]:.3f}")
