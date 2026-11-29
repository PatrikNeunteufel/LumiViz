import sys; sys.argv=["x"]
import numpy as np, importlib.util, time
from scipy.optimize import least_squares
spec = importlib.util.spec_from_file_location("sv", __file__.replace("gegen.py", "survey.py")); sv = importlib.util.module_from_spec(spec); spec.loader.exec_module(sv)
def sos_aus(c, rmax):
    """Wurzeln paarweise: je Paar (z1, z2) als z^2 + c1 z + c2"""
    r = np.roots(c); out = []
    komp = [x for x in r if x.imag > 1e-12]; re = sorted([x.real for x in r if abs(x.imag) <= 1e-12])
    for x in komp: out.append((-2 * x.real, abs(x)**2))
    for i in range(0, len(re) - 1, 2): out.append((-(re[i] + re[i+1]), re[i] * re[i+1]))
    return np.array(out)
def param(so):   # Stabilitaetsdreieck: c2 = tanh(q), c1 = (1 + c2) tanh(p)
    c2 = np.clip(so[:, 1], -0.9999999, 0.9999999); t = np.clip(so[:, 0] / (1 + c2), -0.99999999, 0.99999999)
    return np.concatenate([np.arctanh(t), np.arctanh(c2)])
def rueck(p):
    n = len(p) // 2; c2 = np.tanh(p[n:]); return np.stack([(1 + c2) * np.tanh(p[:n]), c2], 1)
def lnB(so, z1):  # ln |prod (1 + c1 z + c2 z^2)|
    return np.log(np.abs(1 + so[:, 0][None] * z1[:, None] + so[:, 1][None] * z1[:, None]**2) + 1e-300).sum(1)
G = np.concatenate([np.linspace(0, 400, 81), np.geomspace(405, 48000, 400)])
def entwurf(f, lg, w, b, a, fs, it=400):
    z = np.exp(-2j*np.pi*f/fs); zg = np.exp(-2j*np.pi*np.minimum(G, fs/2)/fs)
    na, nb = len(a) // 2, len(b) // 2
    x0 = np.concatenate([[np.log(abs(b[0]))], param(sos_aus(b, 1)), param(sos_aus(a, 1))])
    def voll(x):
        return x[0], rueck(x[1:1+2*nb]), rueck(x[1+2*nb:])
    def res(x):
        g0, B, A = voll(x)
        e = (g0 + lnB(B, z) - lnB(A, z)) / lg - 1
        h = g0 + lnB(B, zg) - lnB(A, zg)
        return np.concatenate([w * e, 3e3 * np.maximum(h + 1e-7, 0)])
    s = least_squares(res, x0, method="trf", x_scale="jac", max_nfev=it)
    return voll(s.x), s
def fehler(v, f, lg, fs):
    g0, B, A = v; z = np.exp(-2j*np.pi*f/fs); return 100 * ((g0 + lnB(B, z) - lnB(A, z)) / lg - 1)
def maxH(v, fs):
    g0, B, A = v; zg = np.exp(-2j*np.pi*np.linspace(0, fs/2, 40001)/fs); return np.exp((g0 + lnB(B, zg) - lnB(A, zg)).max())
wahl = {("laute 1.2", 0.0), ("laute 1.2", 6.0), ("laute 1.1", 1.5), ("laute 3.1", 0.0), ("laute 4.1", 1.5), ("gitarre 5.1", 5.0), ("gitarre 5.1", 4.5), ("harfe 25", 0.0), ("harfe 26", 0.0), ("harfe 45", 0.0), ("harfe 48", 0.0), ("harfe 60", 0.0), ("cembalo 29", 0.0), ("cembalo 60", 0.0), ("oud 1.1", 0.0), ("gitarre 1.1", 0.0)}
print("je Stelle: Entwurf: Teilton 1 %, groesster zaehlend %, rms zaehlend, groesster uebrige bis 20 kHz, max|H|")
for n, sa, L, b, a, fs, u in sv.eintraege():
    if (n, u) not in wahl: continue
    f, lg, sg = sv.teile(sa, L); z = sg <= 100
    if not z.any(): z[0] = True
    def zeile(t, e, mh, s=""):
        r = e[~z]
        print(f"   {t:26} T1 {e[0]:+7.2f}  max {np.abs(e[z]).max():6.2f}  rms {np.sqrt(np.mean(e[z]**2)):5.2f}  uebrige {np.abs(r).max() if len(r) else 0:6.1f}  |H| {mh:.6f} {s}", flush=True)
    print(f"{n} Lage {u}: {z.sum()}/{len(f)} zaehlend, Ordnung {len(a)-1}, f1 {f[0]:.1f}")
    e0 = 100 * (np.log(np.abs(sv.antwort(b, a, f, fs))) / lg - 1)
    zeile("heute", e0, np.abs(sv.antwort(b, a, np.linspace(0, fs/2, 40001), fs)).max())
    for t, rest in (("gleich gewichtet, direkt", 1.0), ("uebrige 0,3", 0.3), ("uebrige 0,1", 0.1), ("uebrige 0,03", 0.03)):
        w = np.where(sg <= 150, 1.0, rest); t0 = time.time()
        v, s = entwurf(f, lg, w, b, a, fs)
        zeile(t, fehler(v, f, lg, fs), maxH(v, fs), f"{s.nfev} Schritte {time.time()-t0:.1f} s")
