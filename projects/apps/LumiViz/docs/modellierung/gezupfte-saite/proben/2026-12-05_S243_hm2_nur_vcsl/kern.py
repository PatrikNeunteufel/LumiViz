"""HM1 a: die Toene des Kerns (Messfall LUMIVIZ_HM2_MESSUNG) mit derselben Messkette wie die Aufnahmen (`edc.messe`).

Aufruf: python -X utf8 -B kern.py <ordner mit harfe_<taste>.f32>
Je Band die Mediane frueh und spaet in 1/s, Aufnahmen (VCSL, TU; nur die Dateien aus `fit.py`) gegen den Kern; der Abstand in
Oktaven wie in `raster.py`. Auch die Kern-Toene tragen die mitschwingenden Saiten und die Antwort des Bodens.
"""
import contextlib
import io
import math
import pathlib
import sys
import warnings

import numpy as np

warnings.simplefilter("ignore")
HIER = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HIER))
ordner = pathlib.Path(sys.argv[1])
sys.argv = sys.argv[:1]
with contextlib.redirect_stdout(io.StringIO()):
    from edc import messe
    from fit import D as GEM

B = [(30, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 2600)]
Z = []
for p in sorted(ordner.glob("harfe_*.f32")):
    m = int(p.stem.split("_")[1])
    f0 = 440 * 2 ** ((m - 69) / 12)
    x = np.fromfile(p, dtype="<f4").astype(float)
    f1, b, a = messe([x], 48000, f0)
    Z += [("Kern", p.name, f0) + z for z in a]
    print(f"{p.name}: f1 {f1:.2f} Hz, B {b:.2e}, {len(a)} Teiltoene")


def med(z, spalte):
    f = np.array([q[4] for q in z])
    v = np.array([q[spalte] for q in z])
    o = []
    for lo, hi in B:
        i = (f >= lo) & (f < hi) & np.isfinite(v)
        o.append(float(np.median(v[i])) if i.sum() >= 5 else np.nan)
    return np.array(o)


print("Band " + " ".join(f"{a}-{b}" for a, b in B))
zeile = lambda v: " ".join(f"{q:5.2f}" for q in v)
je = {}
for w in ("VCSL", "TU"):
    z = [q for q in GEM if q[0] == w]
    je[w] = (med(z, 5), med(z, 6))
    print(f"{w:5s} frueh {zeile(je[w][0])} | spaet {zeile(je[w][1])}")
ziel = [np.exp(np.nanmean(np.log([je["VCSL"][i], je["TU"][i]]), 0)) for i in (0, 1)]
k = (med(Z, 5), med(Z, 6))
e = np.concatenate([np.log2(k[0] / ziel[0]), np.log2(k[1] / ziel[1])])
print(f"Kern  frueh {zeile(k[0])} | spaet {zeile(k[1])} | Abstand rms {math.sqrt(np.nanmean(e ** 2)):.2f} Oktaven ueber {np.isfinite(e).sum()} Werte")
