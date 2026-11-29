"""Verlust Ordnung 8 direkt an ln|H| / ln|E| angepasst; je Saite gebunden (Polynom 3. Grades in der Lage), je Taste einzeln mit mehreren Starts."""
import os
for k in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ[k] = "1"
import sys, pickle, time, importlib.util, io, contextlib
import numpy as np
from scipy.optimize import least_squares
from multiprocessing import Pool
S = os.path.dirname(os.path.abspath(__file__))
sp = importlib.util.spec_from_file_location("survey", os.path.join(S, "survey.py")); sv = importlib.util.module_from_spec(sp); sp.loader.exec_module(sv)
REST = 0.1
GRID = np.concatenate([np.linspace(0, 400, 41), np.geomspace(410, 48000, 120)])
def sos_von(form, q):
    """q: (17,) Parameter einer Stelle -> ln Verstaerkung, Zaehler-SOS, Nenner-SOS (je 4 x 2)"""
    def h(p):
        if form == "reell":   # 8 Werte: ln Frequenz (Einheit kHz) der reellen Wurzeln
            z = np.exp(-2 * np.pi * np.exp(np.clip(p, -8, 6)) * 1000 / 96000)
            return np.stack([-(z[0::2] + z[1::2]), z[0::2] * z[1::2]], 1)
        c2 = np.tanh(p[4:]); return np.stack([(1 + c2) * np.tanh(p[:4]), c2], 1)
    return q[0], h(q[1:9]), h(q[9:17])
def lnb(so, z):
    r = 1 + so[:, 0] * z[:, None] + so[:, 1] * z[:, None] ** 2
    return 0.5 * np.log((r.real ** 2 + r.imag ** 2).prod(1) + 1e-300)
def lnH(form, q, z):
    g, B, A = sos_von(form, q); return g + lnb(B, z) - lnb(A, z)
class Ort:
    def __init__(s, sa, L, u, x):
        s.f, s.lg, s.sg = sv.teile(sa, L); s.u, s.x = u, x
        s.z = np.exp(-2j * np.pi * s.f / 96000); s.zaehlt = s.sg <= 100
        if not s.zaehlt.any(): s.zaehlt[0] = True
        s.w = np.where(s.sg <= 150, 1.0, float(os.environ.get("REST", "0.1"))) / np.sqrt(len(s.f))
ZG = np.exp(-2j * np.pi * GRID / 96000)
def res1(form, q, o):
    return np.concatenate([o.w * (lnH(form, q, o.z) / o.lg - 1), 300 * np.maximum(lnH(form, q, ZG) + 1e-6, 0)])
def starts(form, o, b=None, a=None):
    f1 = o.f[0]; out = []
    for lo, v in ((0.7, 0.4), (0.3, 0.3), (1.5, 0.5), (3.0, 0.4)):
        fp = np.geomspace(max(f1 * lo, 15), 21000, 8); fn = fp * (fp[1] / fp[0]) ** v
        if form == "reell": q = np.concatenate([[0], np.log(fn / 1000), np.log(fp / 1000)])
        else:
            h = []
            for fr in (fn, fp):
                r = np.exp(-2 * np.pi * np.minimum(fr, 40000) / 96000); c1, c2 = -(r[0::2] + r[1::2]), r[0::2] * r[1::2]
                h += [np.arctanh(np.clip(c1 / (1 + c2), -1 + 1e-9, 1 - 1e-9)), np.arctanh(np.clip(c2, -1 + 1e-9, 1 - 1e-9))]
            q = np.concatenate([[0], *h])
        q[0] = o.lg[0] - lnH(form, q, o.z[:1])[0]; out.append(q)
    if form == "sos" and b is not None and len(a) == 9 and len(b) == 9:
        h = []
        for c in (b, a):
            r = np.roots(c); ko = [x for x in r if x.imag > 1e-12]; re = sorted(x.real for x in r if abs(x.imag) <= 1e-12)
            so = [(-2 * x.real, abs(x) ** 2) for x in ko] + [(-(re[i] + re[i + 1]), re[i] * re[i + 1]) for i in range(0, len(re) - 1, 2)]
            so = np.array(so); c2 = np.clip(so[:, 1], -1 + 1e-9, 1 - 1e-9)
            h += [np.arctanh(np.clip(so[:, 0] / (1 + c2), -1 + 1e-9, 1 - 1e-9)), np.arctanh(c2)]
        out.append(np.concatenate([[np.log(abs(b[0]))], *h]))
    return out
def solo(form, o, st, it=250):
    best = None
    for q in st:
        try: s = least_squares(lambda x: res1(form, x, o), q, x_scale="jac", max_nfev=it)
        except Exception: continue
        if best is None or s.cost < best.cost: best = s
    return best
def kenn(form, q, o):
    e = 100 * (lnH(form, q, o.z) / o.lg - 1); z = o.zaehlt
    zz = np.exp(-2j * np.pi * np.linspace(0, 48000, 8001) / 96000)
    return abs(e[0]), np.abs(e[z]).max(), np.sqrt(np.mean(e[z] ** 2)), np.abs(e[~z]).max() if (~z).any() else 0.0, np.exp(lnH(form, q, zz).max())
def saite(auf):
    n, l, form = auf; t0 = time.time(); l = sorted(l, key=lambda t: t[5])
    if len(l) == 1:
        sa, L, b, a, fs, u = l[0]; o = Ort(sa, L, u, 0.0)
        s = solo(form, o, starts(form, o, b, a))
        return n, form, None, [kenn(form, s.x, o)], None, time.time() - t0, s.x
    umax = l[-1][5]; M = l[0][1] * 2 ** (l[0][5] / 12); sa = l[0][0]
    orte = [Ort(sa, M * 2 ** (-u / 12), u, u / umax) for u in np.arange(0, umax + 0.01, 1.0)]
    X = np.stack([[1, o.x, o.x ** 2, o.x ** 3] for o in orte])
    m = len(orte) // 2
    def res(c):
        Q = c.reshape(17, 4) @ X.T
        return np.concatenate([res1(form, Q[:, i], o) for i, o in enumerate(orte)] + [1e-4 * c.reshape(17, 4)[:, 1:].ravel()])
    kand = []
    for q in starts(form, orte[m], l[len(l) // 2][2], l[len(l) // 2][3]):
        s = solo(form, orte[m], [q], 300)
        if s is not None: kand.append((s.cost, s.x))
    kand.sort(key=lambda t: t[0]); q0 = kand[0][1]; best = None
    for co, q in kand[:4]:
        try: s = least_squares(res, np.concatenate([q[:, None], np.zeros((17, 3))], 1).ravel(), x_scale="jac", max_nfev=40)
        except Exception: continue
        if best is None or s.cost < best.cost: best = s
    best = least_squares(res, best.x, x_scale="jac", max_nfev=160)
    C = best.x.reshape(17, 4)
    pr = [Ort(sa, M * 2 ** (-u / 12), u, u / umax) for u in np.arange(0, umax + 1e-9, 0.25)]
    k = [kenn(form, C @ np.array([1, o.x, o.x ** 2, o.x ** 3]), o) for o in pr]
    return n, form, [kenn(form, q0, orte[m])], k[0::4], [x for i, x in enumerate(k) if i % 4], time.time() - t0, C
if __name__ == "__main__":
    G = {}
    for n, sa, L, b, a, fs, u in sv.eintraege(): G.setdefault(n, []).append((sa, L, b, a, fs, u))
    nur = sys.argv[1] if len(sys.argv) > 1 else ""
    auf = [(n, l, fo) for n, l in G.items() for fo in ("sos",) if len(l) > 1]
    auf.sort(key=lambda t: -len(t[1])); t0 = time.time(); erg = []
    with Pool(6) as p:
        for e in p.imap_unordered(saite, auf, chunksize=1):
            erg.append(e); pickle.dump(erg, open(os.path.join(S, "gebunden2_" + os.environ.get("REST", "0.1") + ".pkl"), "wb"))
            if e[2] is not None:
                a, z = np.array(e[3]), np.array(e[4])
                print(f"{e[0]:12} {e[1]:5}: leer einzeln {e[2][0][1]:6.2f} | Buende T1 {a[:,0].max():6.2f} zaehlend {a[:,1].max():6.2f} uebrige {a[:,3].max():6.1f} | Viertel T1 {z[:,0].max():6.2f} zaehlend {z[:,1].max():6.2f} |H| {max(a[:,4].max(), z[:,4].max()):.6f}  {e[5]:.0f} s", flush=True)
    for art in ("harfe", "cembalo"):
        for fo in ("sos", "reell"):
            q = [x for x in erg if x[0].startswith(art) and x[1] == fo]
            if not q: continue
            m = np.array([x[3][0] for x in q])
            print(f"{art} {fo}: T1 {m[:,0].max():.2f} zaehlend groesster {m[:,1].max():.2f} Median {np.median(m[:,1]):.3f} ueber 1 % {(m[:,1]>1).sum()} von {len(q)}  uebrige {m[:,3].max():.1f} |H| {m[:,4].max():.6f}; ueber 1 %: " + ", ".join(f"{x[0].split()[1]}: {x[3][0][1]:.1f}" for x in sorted(q, key=lambda x: -x[3][0][1]) if x[3][0][1] > 1))
    print(f"{time.time() - t0:.0f} s")
