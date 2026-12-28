"""S317, BO7 a: welches Gesetz fuer den fehlenden Verlust? Alle Fassungen gegen alle gezupften Iowa-Toene.

Aufruf: python -X utf8 -B <diese Datei> <raten.npz> <double_bass.lvinstbody>
Verlust je Umlauf in dB: V = Saite + Koerper + Rest(n) an allen Toenen + Finger(n, f) an gegriffenen.
  heute      nichts dazu
  Mansour    gegriffen eta_F mal 3 (Diss. 2016 S. 42, nach Saw 2010)
  Percival   Finger als Feder 1e5 N/m und Daempfer 30 N s/m (Diss. 2013 S. 90, Violine G, erster Finger)
  Finger     c n^p (Lage)^q an gegriffenen Toenen, angepasst, gemeinsam fuer alle vier Instrumente
  beides     dazu Rest c0 n^p0 an allen Toenen
Anpassung: kleinste Summe |log(Rechnung / Messung)|. Gegenprobe: an drei Instrumenten angepasst, am vierten geprueft.
"""
import importlib.util
import pathlib
import sys

import numpy as np
from scipy.optimize import minimize

HERE = pathlib.Path(__file__).resolve().parent
data = np.load(sys.argv[1])
sys.argv = ["", sys.argv[2]]
spec = importlib.util.spec_from_file_location("lage", HERE / "2026-12-28_S317_abklingen_lage.py")
q = importlib.util.module_from_spec(spec)
spec.loader.exec_module(q)
COUNT = data["rate"].shape[1]
n = np.arange(1, COUNT + 1)
DB = 8.686
INST = list(q.OPEN)

rows = []
for i in INST:
    b = q.body(q.FILES[i])
    for a in np.flatnonzero(data["inst"] == i):
        s = data["string"][a]
        if (i, s) not in q.STRINGS:
            continue
        key = data["key"][a]
        own, f, f1, z = q.string(i, s, key, n)
        y = q.conductance(b, f)
        for k in range(COUNT):
            if np.isfinite(data["rate"][a, k]) and data["level"][a, k] > -35 and data["rate"][a, k] > 0:
                rows.append((INST.index(i), key - q.OPEN[i][s], k + 1, f1, f[k], z, DB * own[k] / f1, DB * 2 * z * y[k], DB * data["rate"][a, k] / data["f1"][a],
                             q.STRINGS[i, s][3], ("pp", "mf", "ff").index(data["dyn"][a])))
R = np.array(rows)
I, pos, N, f1, f, z, own, body, meas, etaF, dyn = R.T
stopped = pos > 0
base = own + body


def percival():
    w = 2 * np.pi * f
    return stopped * DB * 2 * z * (1 / (30 + 1e5 / (1j * w))).real


def finger(p, m=slice(None)):
    return stopped[m] * np.exp(p[0]) * N[m] ** p[1] * 2 ** (pos[m] / 12 * p[2])


def rest(p, m=slice(None)):
    return np.exp(p[0]) * N[m] ** p[1]


def fit(function, start, m):
    cost = lambda p: np.mean(np.abs(np.log((base[m] + function(p, m)) / meas[m])))
    best = min((minimize(cost, np.array(start) + d, method="Nelder-Mead", options=dict(maxiter=4000, xatol=1e-3, fatol=1e-5)) for d in (0, 0.3)), key=lambda r: r.fun)
    return best.x


def score(name, v):
    x = np.log(v / meas)
    line = f"{name:26s}"
    for m in (~stopped, stopped):
        line += f" {np.exp(np.median(x[m])):5.2f} {100 * np.mean(abs(x[m]) < np.log(1.5)):3.0f} % {100 * np.mean(abs(x[m]) < np.log(2)):3.0f} %  |"
    print(line + " " + " ".join(f"{np.exp(np.median(x[I == i])):5.2f}/{100 * np.mean(abs(x[I == i]) < np.log(2)):3.0f} %" for i in range(4)))


both = lambda p, m=slice(None): rest(p[:2], m) + finger(p[2:], m)
if __name__ == "__main__":
    print(f"{len(R)} Teiltoene, davon leer {np.sum(~stopped)}")
    print("Einfluss der Staerke: Messung / (Saite + Koerper), Median, gegriffen, pp / mf / ff: " + " ".join(
        f"{INST[i]} " + "/".join(f"{np.median((meas / base)[(I == i) & stopped & (dyn == d)]):.1f}" for d in range(3)) for i in range(4)))
    print(f"\n{'':26s} {'leer: Mittel, 1,5, 2':>20s}  | {'gegriffen':>19s} | je Instrument Mittel / in 2: " + " ".join(INST))
    every = np.ones(len(R), bool)
    score("heute", base)
    score("Mansour (eta_F mal 3)", base + stopped * DB * np.pi * 2 * etaF * N)
    score("Percival (Feder, Daempfer)", base + percival())
    pf = fit(finger, [-1.7, 0.8, 0.3], every)
    score("Finger", base + finger(pf))
    pb = fit(both, [-2.5, 0.8, -1.9, 0.8, 0.3], every)
    score("beides", base + both(pb))
    print(f"\nFinger: {np.exp(pf[0]):.3f} dB n^{pf[1]:.2f} (f1 / f1 leer)^{pf[2]:.2f}")
    print(f"beides: Rest {np.exp(pb[0]):.3f} dB n^{pb[1]:.2f}; Finger {np.exp(pb[2]):.3f} dB n^{pb[3]:.2f} (f1 / f1 leer)^{pb[4]:.2f}")
    print("\nFassungen zur Wahl, feste Werte wie in der Bogenrechnung (finger_bogen.py); eta_F + d entspricht 8,686 pi d n dB:")
    place = 2 ** (pos / 12)
    for d, q0, r0 in ((0.00366, 0.52, 0.0), (0.00366, 0.52, 0.0022)):
        score(f"  +{d:.5f} Lage^{q0}, +{r0}", base + DB * np.pi * N * (stopped * d * place ** q0 + r0))
    form = lambda p, m=slice(None): stopped[m] * np.exp(p[0]) * N[m] * place[m] ** p[1]
    alone = fit(form, [-1.9, 0.5], every)
    print(f"  Finger allein in dieser Form angepasst: + {np.exp(alone[0]) / DB / np.pi:.5f} Lage^{alone[1]:.2f}")
    score("  Finger allein, angepasst", base + form(alone))
    print("\nFormen des Fingers (Rest frei dazu), Fehler = Mittel |log|; Verhaeltnis Rechnung / Messung gegriffen je Teilton 1 | 2-3 | 4-6 | 7-10 | 11-15 | 16-24")
    forms = {
        "ohne Finger": (lambda p, m: 0 * N[m], []),
        "wie eta_F: c n (Lage)^q": (lambda p, m: np.exp(p[0]) * N[m] * place[m] ** p[1], [-2.3, 0.5]),
        "wie eta_F, ohne Lage": (lambda p, m: np.exp(p[0]) * N[m], [-2.0]),
        "c n^p (Lage)^q": (lambda p, m: np.exp(p[0]) * N[m] ** p[1] * place[m] ** p[2], [-2.3, 1.0, 0.5]),
        "gesaettigt": (lambda p, m: np.exp(p[0]) * N[m] * place[m] ** p[1] / np.sqrt(1 + (N[m] / np.exp(p[2])) ** 2), [-2.3, 0.5, 2.0]),
        "nur Frequenz: c f^p": (lambda p, m: np.exp(p[0]) * (f[m] / 1000) ** p[1], [0.0, 0.8]),
        "Feder und Daempfer": (lambda p, m: DB * 2 * z[m] * (1 / (np.exp(p[0]) + np.exp(p[1]) / (2j * np.pi * f[m]))).real, [3.0, 10.0]),
    }
    for name, (g, start) in forms.items():
        h = lambda p, m=slice(None): rest(p[:2], m) + stopped[m] * g(p[2:], m)
        p = fit(h, [-2.0, 0.4] + start, every)
        x = np.log((base + h(p)) / meas)
        cells = " | ".join(f"{np.exp(np.median(x[stopped & (N >= a) & (N <= b)])):.2f}" for a, b in ((1, 1), (2, 3), (4, 6), (7, 10), (11, 15), (16, 24)) if np.sum(stopped & (N >= a) & (N <= b)) > 20)
        print(f"  {name:26s} Fehler {np.mean(abs(x)):.3f}  {cells}   Rest {np.exp(p[0]):.3f} n^{p[1]:.2f}, Finger " + " ".join(f"{v:.3f}" for v in p[2:]) + (f" (c = {np.exp(p[2]):.3f})" if len(p) > 2 else ""))
    print("\nGegenprobe, an den drei anderen angepasst:")
    for i in range(4):
        p = fit(both, pb, I != i)
        x = np.log((base + both(p)) / meas)[I == i]
        print(f"  {INST[i]:7s} Mittel {np.exp(np.median(x)):.2f}, in 1,5 {100 * np.mean(abs(x) < np.log(1.5)):.0f} %, in 2 {100 * np.mean(abs(x) < np.log(2)):.0f} %   Werte {np.exp(p[0]):.3f} n^{p[1]:.2f}, {np.exp(p[2]):.3f} n^{p[3]:.2f} ()^{p[4]:.2f}")
    print("\nStreuung der Messung selbst (gleiche Saite, Taste, Teilton, andere Staerke):")
    key = (I * 1e6 + pos * 1e4 + np.round(f1) * 20 + N)
    d = []
    for u in np.unique(key):
        v = np.log(meas[key == u])
        d += list(v - np.median(v)) if len(v) > 2 else []
    print(f"  in 1,5 {100 * np.mean(abs(np.array(d)) < np.log(1.5)):.0f} %, in 2 {100 * np.mean(abs(np.array(d)) < np.log(2)):.0f} %")
