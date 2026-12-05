"""Modell mit Koerper: Abfall je Teilton (frueh 0…-12 dB, spaet -18…-33 dB des Energieabfalls) aus den zwei Polarisationen."""
import importlib.util, json, math, os, pathlib, sys
import numpy as np
HIER = pathlib.Path(__file__).parent
sys.path.insert(0, str(HIER))
from edc import saite
from fit import X as GEMESSEN
os.chdir(pathlib.Path(__file__).resolve().parents[8])
P = pathlib.Path.cwd() / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
sys.argv = sys.argv[:1]
spec = importlib.util.spec_from_file_location("durchgriff", P / "2026-11-30_S227_durchgriff_punkte.py")
dg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dg)
ps, bz = dg.ps, dg.bz
kp = ps.lade_koerper("concert_harp")
roh = json.loads((ps.KOERPER / "concert_harp.lvinstbody").read_text(encoding="utf-8"))
tan = ps.richtung_von(kp)
n0 = len(roh["modes"])


def Ymatrix(p, f):
    ws = np.array([2 * math.pi * f])
    wn = 2 * math.pi * kp["f"][:n0]
    N = 1j * ws / (wn ** 2 - ws ** 2 + 1j * kp["eta"][:n0] * wn * ws)
    e = np.stack([kp["steg"][:n0, p], kp["steg"][:n0, p] * tan[:n0]], 1)
    Y = np.einsum("n,ni,nj->ij", N, e, e)
    m = bz.daempfer(roh["statistical"], p)[1]
    Y[0, 0] += (dg.uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), None) @ m.astype(complex))[0]
    Y[1, 1] += Y[0, 0] * 0
    return Y


def punkte():
    aus = []
    for taste in range(25, 44):
        a = ps.harfe_taste(taste)
        if a is None or taste not in kp["tasten"]:
            continue
        sa, L, xp, *_ = a
        if "etaA" not in sa:
            continue
        p = kp["tasten"].index(taste)
        f1 = 440 * 2 ** ((taste - 69) / 12)
        z = math.sqrt(sa["T"] * sa["m"])
        for n in range(1, 70):
            f = n * f1 * math.sqrt(1 + math.pi ** 2 * sa["EI"] / (sa["T"] * L * L) * n * n)
            if f > 2600:
                break
            Y = Ymatrix(p, f)
            R = np.linalg.solve(np.eye(2) + Y * z, np.eye(2) - Y * z)
            ev, V = np.linalg.eig(R)
            g = np.linalg.solve(V, np.array([math.cos(math.radians(25)), math.sin(math.radians(25))]))
            amp = np.abs(V[0] * g)          # senkrechter Anteil je Eigenpolarisation
            db = -np.log(np.abs(ev)) * f1
            fv = -np.angle(ev) / (2 * math.pi) * f1
            aus.append((f1, f, db, amp, fv))
    return aus


def raten(al, amp, df):
    """Energieabfall zweier Komponenten (Schwebung gemittelt)."""
    c = amp ** 2 / (2 * al)
    t = np.linspace(0, 60, 6001)
    E = (c[None] * np.exp(-2 * al[None] * (t[:, None]))).sum(1)
    D = 10 * np.log10(E / E[0])
    def s(o, u):
        i = np.where((D <= o) & (D >= u))[0]
        return -np.polyfit(t[i], D[i], 1)[0] / 8.685889638 if len(i) > 4 else np.nan
    return s(0, -12), s(-18, -33)


if __name__ == "__main__":
    PK = punkte()
    print(len(PK), "Teiltoene im Modell")
    KAND = {"heute (5e-5; 1,1; 2e-2)": (5e-5, 1.1, 0, 2e-2), "A Stokes; 5e-5; 2e-2": (5e-5, 0, 1, 2e-2), "B Stokes; 5e-5; 1e-2": (5e-5, 0, 1, 1e-2),
            "C Stokes; 2e-4; 1e-2": (2e-4, 0, 1, 1e-2), "D Stokes; 2e-4; 7e-3": (2e-4, 0, 1, 7e-3), "E Stokes; 1e-4; 7e-3": (1e-4, 0, 1, 7e-3),
            "F Stokes; 2,8e-4; 4,2e-3": (2.8e-4, 0, 1, 4.2e-3), "G Stokes+Zuschlag; 5e-5; 1e-2": "z", "nur Koerper (Saite 0)": (1e-9, 0, 0, 0)}
    B = [(30, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 2600)]
    r = np.array([q[4] for q in GEMESSEN]); fm = np.array([q[5] for q in GEMESSEN])
    med = lambda f, v, q=50: [np.nanpercentile(v[(f >= a) & (f < b)], q) for a, b in B]
    zeile = lambda v: "  ".join(f"{x:5.2f}" for x in v)
    print("Band                              " + "  ".join(f"{a}-{b}" for a, b in B) + "   (kleinerer Wert aus frueh und spaet, 1/s)")
    for q in (25, 50, 75):
        print(f"gemessen {q:2d} %                     " + zeile(med(fm, r, q)))
    ziel = np.array(med(fm, r))
    f = np.array([x[1] for x in PK])
    for name, p in KAND.items():
        v = []
        for f1, fr, db, amp, fv in PK:
            w, x, st, d = saite(f1, fr)
            e = (5e-5, 0, d + 0.2, 1e-2) if p == "z" else p
            a = 0.5 * w * ((e[0] + e[1] / w) * (1 - x) + e[2] * st + e[3] * x)
            v.append(np.nanmin(raten(np.maximum(db + a, 1e-3), amp, fv)))
        v = np.array(v)
        m = np.array(med(f, v))
        print(f"{name:32s}  " + zeile(m) + f"   rms lg-Verhaeltnis {np.sqrt(np.mean(np.log2(m / ziel) ** 2)):.2f} Oktaven | 25 %: " + zeile(med(f, v, 25)))
