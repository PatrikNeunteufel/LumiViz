import contextlib, io, math, pathlib, sys, warnings
warnings.simplefilter("ignore")
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
with contextlib.redirect_stdout(io.StringIO()):
    import raster as R
from edc import saite
KAND = {"heute": (5e-5, 1.1, 0, 2e-2, False), "a WLA 2,5e-5; 1e-2": (2.5e-5, 0, 1, 1e-2, True), "b eta_A 0,2; 2,5e-5; 1,2e-2": (2.5e-5, 0.2, 0, 1.2e-2, False),
        "c frei 0,4; 0; 1,2e-2": (0, 0.4, 0, 1.2e-2, False), "c2 frei WLA 1,5e-4; 8e-3": (1.5e-4, 0, 1, 8e-3, True)}
M = {}
for n, p in KAND.items():
    M[n] = R.rechne(*p[:4], zus=p[4])
namen = sorted({z[1] for z in R.GEM})
rng = np.random.default_rng(5)
E = {n: [] for n in KAND}
for b in range(400):
    wahl = rng.choice(namen, len(namen))
    Z = [z for q in wahl for z in R.GEM if z[1] == q]
    gf = np.array([z[4] for z in Z]); gr = np.array([z[5] for z in Z]); gs = np.array([z[6] for z in Z]); gw = np.array([z[0] for z in Z])
    def ziel(v):
        o = [R.med(gf[gw == w], v[gw == w]) for w in ("VCSL", "TU") if (gw == w).any()]
        return np.exp(np.nanmean(np.log(o), 0))
    mf, ms = ziel(gr), ziel(gs)
    for n, (a, s, lc) in M.items():
        E[n].append(math.sqrt(np.nanmean(np.concatenate([np.log2(a / mf), np.log2(s / ms)]) ** 2)))
for n in KAND:
    e = np.array(E[n])
    print(f"{n:30s} {np.median(e):.2f} Okt. (5-95 % {np.percentile(e, 5):.2f}-{np.percentile(e, 95):.2f}); schlechter als b in {100 * np.mean(e > np.array(E['b eta_A 0,2; 2,5e-5; 1,2e-2'])):.0f} % der Ziehungen; Le Carrou {M[n][2][0]:.3f} / {M[n][2][1]:.3f}")
print("T60 der Saite am Grundton (ohne Koerper), s: 41 / 62 / 87 Hz")
for n, p in KAND.items():
    o = []
    for f0 in (41.2, 61.7, 87.3):
        w, x, st, d = saite(f0, f0)
        o.append(6.908 / (0.5 * w * ((p[0] + p[1] / w) * (1 - x) + p[2] * st * (d + 0.2 if p[4] else 1) + p[3] * x)))
    print(f"   {n:30s} " + " / ".join(f"{q:.0f}" for q in o))
