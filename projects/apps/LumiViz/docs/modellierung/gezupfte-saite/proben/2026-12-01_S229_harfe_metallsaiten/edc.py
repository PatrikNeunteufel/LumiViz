"""HM1: Energieabfall je Teilton (Schroeder, Rauschen abgezogen) an VCSL und TU; gegen den Verlust der Saite im Modell."""
import math, pathlib, sys
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from abkl import teiltonlagen
from esprit import band
import importlib.util
from scipy.io import loadmat
P = pathlib.Path(__file__).resolve().parent.parent
sp = importlib.util.spec_from_file_location("dyn", P / "2026-11-27_S224_harfe_dynamik.py")
dyn = importlib.util.module_from_spec(sp)
sp.loader.exec_module(dyn)
HIER = pathlib.Path(__file__).parent


def edc(z_liste, r, rausch_liste, von=0.12):
    """frueh (0 … -12 dB), spaet (-18 … -35 dB) in 1/s; NaN, wenn der Abstand zum Rauschen nicht reicht."""
    a = int(von * r)
    p = sum(np.abs(z[a:]) ** 2 - n for z, n in zip(z_liste, rausch_liste))
    n_sum = sum(rausch_liste)
    g = np.convolve(p + n_sum, np.ones(max(1, int(0.25 * r))) / max(1, int(0.25 * r)), mode="same")
    unten = np.where(g < 4 * n_sum)[0]          # 6 dB ueber dem Rauschen endet die Auswertung
    unten = unten[unten > int(0.3 * r)]
    ende = int(unten[0]) if len(unten) else len(p)
    ende = min(ende, len(p) - int(0.1 * r))
    if ende < int(0.5 * r):
        return np.nan, np.nan
    E = np.cumsum(p[:ende][::-1])[::-1]
    # Rest hinter dem Ende: mit der Rate am Ende ergaenzt (zweimal)
    t = np.arange(ende) / r
    rest = 0.0
    for _ in range(3):
        D = 10 * np.log10(np.maximum(E + rest, 1e-30) / (E[0] + rest))
        b = slice(int(0.6 * ende), int(0.95 * ende))
        s = -np.polyfit(t[b], D[b], 1)[0] / 4.342944819
        pe = float(np.mean(p[int(0.9 * ende):ende]))
        rest = max(pe, 0.0) / max(s, 0.02) * r if s > 0 else 0.0
    D = 10 * np.log10(np.maximum(E + rest, 1e-30) / (E[0] + rest))

    def rate(o, u):
        i = np.where((D <= o) & (D >= u))[0]
        if len(i) < 8 or D[i].min() > u + 2.0:
            return np.nan
        return -np.polyfit(t[i], D[i], 1)[0] / 8.685889638
    return rate(0.0, -12.0), rate(-18.0, -33.0)


def messe(kanaele, fs, f0):
    x = kanaele[0]
    e = int(np.argmax(np.abs(x) > 0.1 * np.max(np.abs(x))))
    kan = [k[e:] for k in kanaele]
    N, F, gut, f1, B = teiltonlagen(kan[0], fs, f0)
    aus = []
    for n, f, g in zip(N, F, gut):
        if not g:
            continue
        br = min(0.25 * f0, 10.0)
        zs, ns = [], []
        for k in kan:
            z, r = band(k, fs, f, br, 4 * br)
            q, _ = band(k[int(0.75 * len(k)):], fs, f + 0.5 * f0, 0.5 * br, 4 * br)
            zs.append(z)
            ns.append(2.0 * float(np.median(np.abs(q) ** 2)) / math.log(2))
        aus.append((n, f) + edc(zs, r, ns))
    return f1, B, aus


BELL = [(92, 0.80, 1.45, 1.150), (82, 0.80, 1.55, 1.180), (77, 0.80, 1.65, 1.222), (69, 0.85, 1.75, 1.257), (61, 0.90, 1.92, 1.299),
        (58, 0.95, 2.05, 1.330), (52, 1.00, 2.15, 1.359), (46, 1.10, 2.30, 1.397), (41, 1.10, 2.45, 1.421), (39, 1.25, 2.60, 1.445), (35, 1.30, 2.75, 1.475)]


def saite(f0, f):
    hz, ke, ge, L = min(BELL, key=lambda z: abs(math.log(z[0] / f0)))
    ke, ge = ke / 1e3, ge / 1e3
    m = 7850 * math.pi * ke ** 2 / 4 + 8900 * math.pi * (ge ** 2 - ke ** 2) / 4
    T = 4 * L * L * hz * hz * m
    EI = 200e9 * math.pi * ke ** 4 / 64
    w = 2 * math.pi * f
    k2 = (-T + math.sqrt(T * T + 4 * EI * m * w * w)) / (2 * EI)
    x = EI * k2 / (T + EI * k2)
    rho = m / (math.pi * ge ** 2 / 4)
    M = ge / 4 * math.sqrt(w / 1.5e-5)
    return w, x, 1.2 / rho * (2 * math.sqrt(2) * M + 1) / M ** 2, ge * 1e3


def verlust(f0, f, etaF, etaA, etaB, stokes=0.0):
    w, x, st, d = saite(f0, f)
    return 0.5 * w * ((etaF + etaA / w) * (1 - x) + stokes * st + etaB * x)


if __name__ == "__main__":
    alle = []
    for p in sorted(dyn.ORDNER.glob("KSHarp_*.wav"), key=lambda q: dyn.midi(q.name.split("_")[1])):
        m = dyn.midi(p.name.split("_")[1])
        if m > 43:
            break
        fs, x = dyn.lies(p)
        f0 = 440 * 2 ** ((m - 69) / 12)
        f1, B, a = messe([x], fs, f0)
        alle += [("VCSL", p.name, f0) + z for z in a]
        print(p.name, f"f1 {f1:.2f} B {B:.2e}")
    for p in sorted(pathlib.Path(sys.argv[1]).glob("*.mat")):  # Ordner der TU-Dateien nach tu.m
        d = loadmat(p)
        m = int(np.ravel(d["m"])[0])
        f0 = 440 * 2 ** ((m - 69) / 12)
        x = d["x"]
        i = np.argsort(-np.max(np.abs(x), axis=0))[:6]
        f1, B, a = messe([x[:, k] for k in i], 44100, f0)
        alle += [("TU", p.name, f0) + z for z in a]
        print(p.name, m, f"f1 {f1:.2f} B {B:.2e}")
    import json
    json.dump(alle, open(HIER / "edc.json", "w"), indent=0, default=float)
    for q in ("VCSL", "TU"):
        print(f"\n{q}: je Band die Raten 1/s (frueh / spaet: Anzahl, 25 %, Median, 75 %), Verlust der Saite heute (Median)")
        for lo, hi in ((40, 100), (100, 160), (160, 250), (250, 400), (400, 630), (630, 1000), (1000, 1600), (1600, 2500)):
            Z = [z for z in alle if z[0] == q and lo <= z[4] < hi]
            fr = np.array([z[5] for z in Z]); sp_ = np.array([z[6] for z in Z])
            fr, sp_ = fr[np.isfinite(fr)], sp_[np.isfinite(sp_)]
            mo = np.median([verlust(z[2], z[4], 5e-5, 1.1, 2e-2) for z in Z]) if Z else np.nan
            fmt = lambda v: f"{len(v):3d}: " + (" ".join(f"{np.percentile(v, c):5.2f}" for c in (25, 50, 75)) if len(v) else "  -")
            print(f"   {lo:5d}-{hi:5d} Hz  frueh {fmt(fr)} | spaet {fmt(sp_)} | Saite heute {mo:5.2f}")
