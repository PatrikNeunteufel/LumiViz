import os
for k in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ[k] = "1"
import sys, pickle, time, importlib.util, io, contextlib
import numpy as np
from multiprocessing import Pool
S = os.path.dirname(os.path.abspath(__file__))
def lade(n):
    sp = importlib.util.spec_from_file_location(n, os.path.join(S, n + ".py")); m = importlib.util.module_from_spec(sp)
    with contextlib.redirect_stdout(io.StringIO()): sp.loader.exec_module(m)
    return m
sv = lade("survey")
src = open(os.path.join(S, "gegen.py"), encoding="utf-8").read().split("wahl = {")[0].replace('__file__', repr(os.path.join(S, "gegen.py"))).replace('sys.argv=["x"]', '')
gg = {}; exec(src, gg)
def start_log(f1, fs, lg, n):
    """reelle Pole / Nullstellen logarithmisch verschraenkt"""
    fp = np.geomspace(max(f1 * 0.7, 20), 20000, n); fn = fp * (fp[1] / fp[0]) ** 0.4
    p, q = np.exp(-2*np.pi*fp/fs), np.exp(-2*np.pi*np.minimum(fn, 40000)/fs)
    a, b = np.poly(p), np.poly(q)
    return b * (a.sum() / b.sum()) * np.exp(lg[0]), a
def fit(f, lg, sg, rest, b, a, fs, it=200):
    w = np.where(sg <= 150, 1.0, rest)
    try: v, s = gg["entwurf"](f, lg, w, b, a, fs, it)
    except Exception: return None
    return v, s.cost
def ba(v):
    g0, B, A = v; b, a = np.array([1.0]), np.array([1.0])
    for c in B: b = np.convolve(b, [1, *c])
    for c in A: a = np.convolve(a, [1, *c])
    return b * np.exp(g0), a
def kenn(b, a, f, lg, sg, fs):
    z = sg <= 100
    if not z.any(): z[0] = True
    e = 100 * (np.log(np.abs(sv.antwort(b, a, f, fs))) / lg - 1)
    return e[0], np.abs(e[z]).max(), np.sqrt(np.mean(e[z]**2)), (np.abs(e[~z]).max() if (~z).any() else 0.0), np.abs(np.roots(a)).max(), np.abs(sv.antwort(b, a, np.linspace(0, fs/2, 40001), fs)).max()
def arbeit(auf):
    n, l, rest = auf
    neu = []; aus = []
    for i, (sa, L, b, a, fs, u) in enumerate(l):
        f, lg, sg = sv.teile(sa, L)
        c = [fit(f, lg, sg, rest, b, a, fs)]
        N = len(a) - 1
        c.append(fit(f, lg, sg, rest, *start_log(f[0], fs, lg, N), fs))
        if neu: c.append(fit(f, lg, sg, rest, *neu[-1], fs))
        kost = [(x[1] if x else np.inf) for x in c]
        j = int(np.argmin(kost))
        if len(c) == 3 and kost[2] <= 1.5 * kost[j] + 1e-5: j = 2
        neu.append(ba(c[j][0])); aus.append((u, j, kenn(b, a, f, lg, sg, fs), kenn(*neu[-1], f, lg, sg, fs)))
    zw = []
    for i in range(len(l) - 1):
        sa, L0, b0, a0, fs, u0 = l[i]; M = L0 * 2 ** (u0 / 12); u1 = l[i+1][5]
        for t in (0.25, 0.5, 0.75):
            f, lg, sg = sv.teile(sa, M * 2 ** (-(u0 + t * (u1 - u0)) / 12))
            al = [(1-t) * x + t * y for x, y in ((b0, l[i+1][2]), (a0, l[i+1][3]))] if len(b0) == len(l[i+1][2]) else None
            ne = [(1-t) * x + t * y for x, y in zip(neu[i], neu[i+1])] if len(neu[i][0]) == len(neu[i+1][0]) else None
            zw.append((u0 + t * (u1 - u0), kenn(*al, f, lg, sg, fs) if al else None, kenn(*ne, f, lg, sg, fs) if ne else None))
    return n, rest, aus, zw, neu
if __name__ == "__main__":
    G = {}
    for n, sa, L, b, a, fs, u in sv.eintraege(): G.setdefault(n, []).append((sa, L, b, a, fs, u))
    auf = [(n, sorted(l, key=lambda t: t[5]), r) for n, l in G.items() for r in (1.0, 0.1)]
    auf.sort(key=lambda t: -len(t[1])); t0 = time.time()
    with Pool(6) as p: erg = p.map(arbeit, auf, chunksize=1)
    pickle.dump(erg, open(os.path.join(S, "tafelneu.pkl"), "wb"))
    print(f"{time.time()-t0:.0f} s")
    for r in (1.0, 0.1):
        print()
        print(f"uebrige Teiltoene mit {r}: je Saite bzw. Taste: groesster |Fehler| T1 / zaehlend / uebrige heute -> neu; Zwischenstellen zaehlend heute -> neu, groesster Pol, |H|")
        for n in G:
            e = next(x for x in erg if x[0] == n and x[1] == r)
            al, ne = np.array([x[2] for x in e[2]]), np.array([x[3] for x in e[2]])
            zt = ""
            if e[3]:
                za = np.array([x[1] for x in e[3] if x[1]]); zn = np.array([x[2] for x in e[3] if x[2]])
                zt = f" | zwischen {za[:,1].max():5.1f} -> {zn[:,1].max():5.1f}  T1 {np.abs(za[:,0]).max():5.1f} -> {np.abs(zn[:,0]).max():5.1f}  |H| {zn[:,5].max():.6f}  Pol {zn[:,4].max():.5f}"
            if e[3] or ne[:,1].max() > 1 or al[:,1].max() > 5:
                print(f"{n:12} T1 {np.abs(al[:,0]).max():5.1f} -> {np.abs(ne[:,0]).max():5.2f}  zaehlend {al[:,1].max():5.1f} -> {ne[:,1].max():5.2f}  uebrige {al[:,3].max():5.1f} -> {ne[:,3].max():5.1f}  Pol {al[:,4].max():.4f} -> {ne[:,4].max():.5f} |H| {ne[:,5].max():.6f}{zt}")
        for art in ("harfe", "cembalo"):
            al = np.concatenate([[x[2] for x in e[2]] for e in erg if e[0].startswith(art) and e[1] == r]); ne = np.concatenate([[x[3] for x in e[2]] for e in erg if e[0].startswith(art) and e[1] == r])
            print(f"{art}: groesster zaehlend {al[:,1].max():.1f} -> {ne[:,1].max():.2f}; Median {np.median(al[:,1]):.2f} -> {np.median(ne[:,1]):.3f}; ueber 1 %: {(al[:,1]>1).sum()} -> {(ne[:,1]>1).sum()} von {len(al)}")
