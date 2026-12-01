import math, pathlib, sys
import numpy as np
HIER = pathlib.Path(__file__).parent
sys.path.insert(0, str(HIER))
import io, contextlib
with contextlib.redirect_stdout(io.StringIO()):
    import modell as M
    from fit import D as GEM
from edc import saite
B = [(30, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 2600)]
PK = M.punkte()
f = np.array([x[1] for x in PK])
gf = np.array([z[4] for z in GEM]); gr = np.array([z[5] for z in GEM]); gs = np.array([z[6] for z in GEM]); gw = np.array([z[0] for z in GEM])


def med(ff, v, q=50):
    o = []
    for a, b in B:
        i = (ff >= a) & (ff < b) & np.isfinite(v)
        o.append(np.percentile(v[i], q) if i.sum() >= 5 else np.nan)
    return np.array(o)


Zf = {w: med(gf[gw == w], gr[gw == w]) for w in ("VCSL", "TU")}
Zs = {w: med(gf[gw == w], gs[gw == w]) for w in ("VCSL", "TU")}
mf = np.exp(np.nanmean(np.log([Zf["VCSL"], Zf["TU"]]), 0)); ms = np.exp(np.nanmean(np.log([Zs["VCSL"], Zs["TU"]]), 0))
S = np.array([saite(x[0], x[1]) for x in PK])  # w, x, st, d


def rechne(eF, eA, s, eB, zus=False):
    w, x, st, d = S.T
    a = 0.5 * w * ((eF + eA / w) * (1 - x) + s * st * (d + 0.2 if zus else 1.0) + eB * x)
    v = np.array([M.raten(np.maximum(db + q, 1e-3), amp, None) for (f1, fr, db, amp, fv), q in zip(PK, a)])
    lc = []
    for f0, fr in ((61.7, 123.1), (41.2, 123.35)):
        w, x, st, d = saite(f0, fr)
        lc.append(0.5 * w * ((eF + eA / w) * (1 - x) + s * st * (d + 0.2 if zus else 1.0) + eB * x))
    return med(f, v[:, 0]), med(f, v[:, 1]), lc


z = lambda v: " ".join(f"{q:5.2f}" for q in v)
print("Band " + " ".join(f"{a}-{b}" for a, b in B))
for w in ("VCSL", "TU"):
    print(f"{w:5s} frueh {z(Zf[w])} | spaet {z(Zs[w])}")
print(f"Ziel  frueh {z(mf)} | spaet {z(ms)}")


def zeig(name, *p, **k):
    a, b, lc = rechne(*p, **k)
    e = np.concatenate([np.log2(a / mf), np.log2(b / ms)])
    r = math.sqrt(np.nanmean(e ** 2))
    print(f"{name:34s} frueh {z(a)} | spaet {z(b)} | {r:.2f} Okt. | Le Carrou 38/42: {lc[0]:.2f} (0,21) {lc[1]:.2f} (0,11)", flush=True)
    return r


zeig("heute 5e-5; 1,1; 2e-2", 5e-5, 1.1, 0, 2e-2)
zeig("Stokes; 5e-5; 2e-2", 5e-5, 0, 1, 2e-2)
zeig("Stokes; 5e-5; 1e-2", 5e-5, 0, 1, 1e-2)
zeig("Stokes+Zuschlag; 5e-5; 1e-2", 5e-5, 0, 1, 1e-2, zus=True)
zeig("nur eta_A 0,2; 5e-5; 1e-2", 5e-5, 0.2, 0, 1e-2)
best = []
for zus in (False, True):
    for eF in (0.0, 5e-5, 1e-4, 1.5e-4, 2e-4, 3e-4):
        for eB in (2e-3, 4e-3, 6e-3, 8e-3, 1.2e-2, 1.6e-2, 2e-2):
            a, b, lc = rechne(eF, 0, 1, eB, zus)
            e = np.concatenate([np.log2(a / mf), np.log2(b / ms)])
            best.append((math.sqrt(np.nanmean(e ** 2)), zus, eF, eB, lc))
best.sort(key=lambda q: q[0])
print("Raster, beste:")
for q in best[:8]:
    print("   ", q[0].__round__(3), "Zuschlag" if q[1] else "Stokes", q[2], q[3], [round(v, 3) for v in q[4]])
ok = [q for q in best if q[4][0] <= 0.22 and q[4][1] <= 0.12]
print("beste mit Le Carrou (<= 0,22 / 0,12):")
for q in ok[:8]:
    print("   ", q[0].__round__(3), "Zuschlag" if q[1] else "Stokes", q[2], q[3], [round(v, 3) for v in q[4]])
q = ok[0]
zeig(f"Raster {q[1:4]}", q[2], 0, 1, q[3], zus=q[1])
q = best[0]
zeig(f"Raster frei {q[1:4]}", q[2], 0, 1, q[3], zus=q[1])
