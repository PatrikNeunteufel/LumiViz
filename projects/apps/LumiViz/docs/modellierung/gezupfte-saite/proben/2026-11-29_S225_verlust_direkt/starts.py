"""VF1 a: Starts der gebundenen Anpassung - Kette von Einzelloesungen von der Mitte nach aussen, daraus das Polynom (Grad 3 / 5)."""
import os
os.environ["REST"] = "0.3"
import sys, time, pickle, importlib.util
import numpy as np
from scipy.optimize import least_squares
from multiprocessing import Pool
S = os.path.dirname(os.path.abspath(__file__))
sp = importlib.util.spec_from_file_location("gebunden2", os.path.join(S, "gebunden2.py")); gb = importlib.util.module_from_spec(sp); sp.loader.exec_module(gb)
sv = gb.sv
def paare_sortiert(q):
    q = q.copy()
    for o in (1, 9):
        idx = np.argsort(q[o:o+4]); q[o:o+4], q[o+4:o+8] = q[o:o+4][idx], q[o+4:o+8][idx]
    return q
def arbeit(auf):
    n, l, grad = auf; l = sorted(l, key=lambda t: t[5]); t0 = time.time()
    umax = l[-1][5]; M = l[0][1] * 2 ** (l[0][5] / 12); sa = l[0][0]
    us = np.arange(0, umax + 0.01, 1.0); orte = [gb.Ort(sa, M * 2 ** (-u / 12), u, u / umax) for u in us]
    P = grad + 1; X = np.stack([[o.x ** k for k in range(P)] for o in orte])
    def res(c):
        Q = c.reshape(17, P) @ X.T
        return np.concatenate([gb.res1("sos", Q[:, i], o) for i, o in enumerate(orte)] + [1e-4 * c.reshape(17, P)[:, 1:].ravel()])
    kand = []
    rng = np.random.default_rng(7)
    for m in (0, len(orte) // 2, len(orte) - 1):
        st = gb.starts("sos", orte[m], l[min(2 * m, len(l) - 1)][2], l[min(2 * m, len(l) - 1)][3])
        st += [s + rng.normal(0, 0.3, 17) for s in st[:4]]
        lo = []
        for q in st:
            try: s = least_squares(lambda x: gb.res1("sos", x, orte[m]), q, x_scale="jac", max_nfev=250)
            except Exception: continue
            lo.append((s.cost, s.x))
        lo.sort(key=lambda t: t[0])
        for co, q in lo[:4]:
            kette = {m: q}
            for r in (range(m + 1, len(orte)), range(m - 1, -1, -1)):
                v = q
                for i in r:
                    s = least_squares(lambda x: np.concatenate([gb.res1("sos", x, orte[i]), 1e-3 * (x - v)]), v, x_scale="jac", max_nfev=40); v = s.x; kette[i] = v
            Q = np.stack([kette[i] for i in range(len(orte))])
            C = np.linalg.lstsq(X, Q, rcond=None)[0].T
            for c0 in (C, np.concatenate([q[:, None], np.zeros((17, grad))], 1)):
                try: s = least_squares(res, c0.ravel(), x_scale="jac", max_nfev=30)
                except Exception: continue
                kand.append((s.cost, s.x, m))
    kand.sort(key=lambda t: t[0])
    best = None
    for co, c, m in kand[:3]:
        s = least_squares(res, c, x_scale="jac", max_nfev=150)
        if best is None or s.cost < best[0]: best = (s.cost, s.x, m)
    C = best[1].reshape(17, P)
    pr = [gb.Ort(sa, M * 2 ** (-u / 12), u, u / umax) for u in np.arange(0, umax + 1e-9, 0.25)]
    k = np.array([gb.kenn("sos", C @ np.array([o.x ** e for e in range(P)]), o) for o in pr])
    return n, grad, k, best[0], best[2], [round(float(np.sqrt(2 * t[0])), 4) for t in kand[:6]], time.time() - t0, C
if __name__ == "__main__":
    G = {}
    for n, sa, L, b, a, fs, u in sv.eintraege(): G.setdefault(n, []).append((sa, L, b, a, fs, u))
    nur = sys.argv[1].split(",") if len(sys.argv) > 1 else [n for n in G if len(G[n]) > 1]
    auf = [(n, G[n], g) for n in nur for g in (3, 5)]; erg = []
    with Pool(6) as p:
        for e in p.imap_unordered(arbeit, auf, chunksize=1):
            erg.append(e); pickle.dump(erg, open(os.path.join(S, "starts.pkl"), "wb"))
            k = e[2]
            print(f"{e[0]:12} Grad {e[1]}: T1 {k[:,0].max():5.2f} zaehlend Buende {k[0::4,1].max():5.2f} alle {k[:,1].max():5.2f} (bei {np.argmax(k[:,1])/4}) uebrige {k[:,3].max():5.1f} |H| {k[:,4].max():.6f} Start {e[4]} Kosten {e[5]} {e[6]:.0f} s", flush=True)
