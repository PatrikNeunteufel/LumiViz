import json, math, pathlib, sys
import numpy as np
from scipy.optimize import minimize
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from edc import saite, verlust, BELL
alle = [tuple(z) for z in json.load(open(pathlib.Path(__file__).parent / "edc.json"))]


def bell_B(f0):
    hz, ke, ge, L = min(BELL, key=lambda z: abs(math.log(z[0] / f0)))
    w, x, *_ = saite(f0, f0)
    return x


# Dateien mit verfolgter Teiltonleiter: Lage gegen n f1 sqrt(1+B n^2) mit B zwischen 0,6 und 1,7 des Modells
from collections import defaultdict
je = defaultdict(list)
for z in alle:
    je[z[1]].append(z)
gut, raus = [], []
for name, Z in je.items():
    n = np.array([z[3] for z in Z], float); f = np.array([z[4] for z in Z])
    (k1, k0), *_ = np.linalg.lstsq(np.stack([n ** 2, np.ones_like(n)], 1), (f / n) ** 2, rcond=None)
    B, f1 = k1 / k0, math.sqrt(k0)
    q = B / bell_B(Z[0][2])
    cent = 1200 * math.log2(f1 / Z[0][2])
    (gut if 0.6 < q < 1.7 and abs(cent) < 60 else raus).append(name)
print("ausgelassen (Teiltonleiter nicht sicher verfolgt):", raus)
print("benutzt:", len(gut))
D = [z for z in alle if z[1] in gut]
X = []
for z in D:
    fr, sp_ = z[5], z[6]
    r = np.nanmin([fr, sp_]) if np.isfinite(fr) or np.isfinite(sp_) else np.nan
    if np.isfinite(r) and r > 0.01:
        w, x, st, d = saite(z[2], z[4])
        X.append((0.5 * w * (1 - x), 0.5 * (1 - x), 0.5 * w * st, 0.5 * w * x, r, z[4], z[0], d))
A = np.array([q[:4] for q in X]); r = np.array([q[4] for q in X]); f = np.array([q[5] for q in X]); wo = np.array([q[6] for q in X])
print(len(r), "Teiltoene (je der kleinere Wert aus frueh und spaet)")
KAND = {"heute (1,1 / 5e-5 / 2e-2)": (5e-5, 1.1, 0, 2e-2), "Stokes, 5e-5, 2e-2": (5e-5, 0, 1, 2e-2), "Stokes, 5e-5, 1,5e-2": (5e-5, 0, 1, 1.5e-2),
        "Stokes mit Zuschlag d+0,2": None, "Stokes, 2e-4, 2e-2": (2e-4, 0, 1, 2e-2), "Stokes, 2e-4, 1,5e-2": (2e-4, 0, 1, 1.5e-2)}


def qfit(mask, tau, fest=None):
    """log-Quantilregression: (etaF, etaA, s, etaB) >= 0; fest = {index: wert}"""
    fest = fest or {}
    frei = [i for i in range(4) if i not in fest]
    def par(p):
        v = np.zeros(4)
        for i, q in zip(frei, p): v[i] = math.exp(q)
        for i, q in fest.items(): v[i] = q
        return v
    def ziel(p):
        u = np.log(r[mask]) - np.log(A[mask] @ par(p) + 1e-9)
        return float(np.mean(np.where(u > 0, tau * u, (tau - 1) * u)))
    best = None
    start0 = {0: 2e-4, 1: 0.2, 2: 1.0, 3: 1.5e-2}
    for s in range(6):
        rng = np.random.default_rng(s)
        p0 = [math.log(start0[i]) + (rng.normal() if s else 0) for i in frei]
        o = minimize(ziel, p0, method="Nelder-Mead", options={"maxiter": 6000, "xatol": 1e-5, "fatol": 1e-9})
        if best is None or o.fun < best.fun: best = o
    return par(best.x), best.fun


for name, mask in (("VCSL", wo == "VCSL"), ("TU", wo == "TU"), ("beide", wo != "")):
    print(f"\n{name}: {mask.sum()} Teiltoene")
    for tau in (0.25, 0.5):
        for text, fest in (("Stokes 1, frei eta_F, eta_B", {1: 0.0, 2: 1.0}), ("ohne Stokes, frei eta_F, eta_A, eta_B", {2: 0.0})):
            v, k = qfit(mask, tau, fest)
            print(f"   Quantil {tau}: {text}: eta_F {v[0]:.2e}, eta_A {v[1]:.2f}, s {v[2]:.0f}, eta_B {v[3]:.2e} (Verlust {k:.4f})")
print("\nAnteil der Teiltoene, an denen der Verlust der Saite allein ueber der Messung liegt, und Median gemessen/Saite je Band")
baender = [(30, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 3000)]
print("   " + " | ".join(f"{a}-{b}" for a, b in baender))
for name, p in KAND.items():
    if p is None:
        m = A[:, 0] * 5e-5 + A[:, 2] * np.array([q[7] + 0.2 for q in X]) + A[:, 3] * 2e-2
    else:
        m = A @ np.array(p)
    z = []
    for a, b in baender:
        i = (f >= a) & (f < b)
        z.append(f"{100 * np.mean(m[i] > r[i]):3.0f} % {np.median(r[i] / m[i]):4.2f}" if i.sum() else "-")
    print(f"   {name:28s} " + " | ".join(z) + f"  | alle {100 * np.mean(m > r):.0f} %")
# Le Carrou
for s, f0, fr, mess in (("38", 61.7, 123.1, 0.21), ("42", 41.2, 123.35, 0.11)):
    w, x, st, d = saite(f0, fr)
    print(f"Le Carrou Saite {s}: gemessen {mess}; " + ", ".join(f"{n}: {0.5 * w * ((p[0] + p[1] / w) * (1 - x) + p[2] * st + p[3] * x):.3f}" for n, p in KAND.items() if p))
