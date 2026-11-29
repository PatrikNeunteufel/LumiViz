import os, importlib.util
import numpy as np
from scipy.optimize import least_squares
P = os.path.dirname(os.path.abspath(__file__)) + "/"
sp = importlib.util.spec_from_file_location("survey", P + "survey.py"); sv = importlib.util.module_from_spec(sp); sp.loader.exec_module(sv)
def lnb(so, z): return np.log(np.abs(1 + so[:, 0] * z[:, None] + so[:, 1] * z[:, None] ** 2)).sum(1)
def H(q, S, z):
    h = lambda p: np.stack([(1 + np.tanh(p[S:])) * np.tanh(p[:S]), np.tanh(p[S:])], 1)
    return q[0] + lnb(h(q[1:1+2*S]), z) - lnb(h(q[1+2*S:]), z)
for art, tasten in (("harfe", (84, 90, 93, 96, 100, 103, 104)), ("cembalo", (78, 84, 89))):
    for t in tasten:
        r = sv.ps.harfe_taste(t) if art == "harfe" else sv.ps.cembalo_taste(t)
        f, lg, sg = sv.teile(r[0], r[1])
        for fs in (48000, 96000):
            zeile = f"{art} {t} K={len(f)} fs {fs}:"
            for S in (1, 2, 4):
                z = np.exp(-2j*np.pi*f/fs); G = np.concatenate([np.linspace(0, 400, 41), np.geomspace(410, fs/2, 120)]); zg = np.exp(-2j*np.pi*G/fs)
                w = np.where(sg <= 150, 1, .3) / np.sqrt(len(f)); best = None
                res = lambda q: np.concatenate([w * (H(q, S, z) / lg - 1), 300 * np.maximum(H(q, S, zg) + 1e-6, 0)])
                for lo, v in ((.7, .4), (.3, .3), (1.5, .5), (3, .4)):
                    fp = np.geomspace(max(f[0]*lo, 15), 21000, 2*S); fn = fp * (fp[1]/fp[0])**v; q = [np.zeros(1)]
                    for x in (fn, fp):
                        rr = np.exp(-2*np.pi*np.minimum(x, .416*fs)/fs); c1, c2 = -(rr[0::2]+rr[1::2]), rr[0::2]*rr[1::2]
                        q += [np.arctanh(np.clip(c1/(1+c2), -1+1e-9, 1-1e-9)), np.arctanh(c2)]
                    q = np.concatenate(q); q[0] = lg[0] - H(q, S, z[:1])[0]
                    s = least_squares(res, q, x_scale="jac", max_nfev=250)
                    if best is None or s.cost < best.cost: best = s
                e = 100 * (H(best.x, S, z) / lg - 1)
                ww = np.linspace(1e-4, np.pi, 20001); zz = np.exp(-1j*ww)
                def ph(p, S_=S): return np.unwrap(np.angle(np.prod(1 + ((1+np.tanh(p[S_:]))*np.tanh(p[:S_]))*zz[:,None] + np.tanh(p[S_:])*zz[:,None]**2, axis=1)))
                phase = -(ph(best.x[1:1+2*S]) - ph(best.x[1+2*S:])); gd = np.gradient(phase, ww); lo_ = ww < 2*np.pi*20000/fs
                zeile += f"  S={S}: max {np.abs(e).max():6.2f} % Gruppenlaufzeit {gd[lo_].min():+7.1f}..{gd[lo_].max():+7.1f}"
            print(zeile, flush=True)
