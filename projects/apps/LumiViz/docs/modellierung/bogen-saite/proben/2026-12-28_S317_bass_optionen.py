"""S317, 36-5: die moeglichen Koerper des Kontrabasses gegen Lautheit, Abklingen und Energie.

Aufruf: python -X utf8 -B <diese Datei> <Ordner mit rau.txt, guettler.txt; dorthin auch die Modenlisten des Wolftons>
a: Rau u. a. 2023 (45 Hz bis 6 kHz); a4: dieselben Moden 4 dB staerker (so weit liegen Raus Celli unter Mansour und Maestre);
b: Guettler u. a. 2008 (bis 497 Hz), darueber alles gezogen, mittlerer Leitwert wie 200-497 Hz; c: Cello (Mansour), Frequenzen mal 0,6.
Abstrahlung: I = Iowa ff mit abgetrennter Ecke, R = Schalldruck je Kraft bei Rau (ein nahes Mikrofon).
Abklingen: r = r_Saite + 2 Z0 Re Y f1 gegen Iowa pizz. (Teiltoene 1 bis 10), wie 2026-12-27_S316_zielgroessen.py.
"""
import csv
import os
import pathlib
import re
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
HERE = pathlib.Path(__file__).resolve().parent
BODIES = HERE.parents[6] / "asset" / "loop" / "instrument_bodies"
sys.path.insert(0, str(BODIES))

import make_violin as v  # noqa: E402
from make_guitar import drag  # noqa: E402
import numpy as np  # noqa: E402
from scipy.optimize import nnls  # noqa: E402

FOLDER = pathlib.Path(sys.argv[1])
EDGES = [40, 60, 85, 120, 170, 240, 340, 480, 680, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000]
# erstes Band: keine Teiltoene bei Iowa; 15 dB unter dem naechsten nach Guettler u. a. 2008 Abb. 8 (Saal, 40/50 gegen 63/80 Hz)
IOWA = [-7.2, 7.8, 8.9, 6.0, 4.3, -4.9, 0.7, -2.7, -3.4, 1.5, -0.6, -5.2, -9.1, -8.8, -8.6, -5.9]
RAU = [-10.5, -2.0, 6.8, -3.3, 7.4, 2.4, 2.7, -1.8, -7.4, -2.5, -1.7, -10.4, -13.1, -17.0, -11.5, -11.5]
MONOPOLE = 210.0        # 660 Hz der Violine mal 0,355 / 1,12 m
FINE = np.arange(40.0, 10000.0, 0.5)
KEYS = range(28, 73)
STRINGS = {"E": (28, 323.6, 0.04241014, 0.01193618, 1.87e-4, 0.014, 0.027), "A": (33, 313.8, 0.02308106, 0.00650184, 1.87e-4, 0.024, 0.036),
           "D": (38, 304.0, 0.01254926, 0.00602192, 1.87e-4, 0.025, 0.048), "G": (43, 299.1, 0.00692951, 0.00350724, 1.87e-4, 0.043, 0.064)}


def conductance(f, s, phi, a, b):
    x = np.arange(a, b, 0.5)
    return float((v.terms(2 * np.pi * x, f, s).real @ phi ** 2).mean())


def options():
    def read(name):
        t = np.loadtxt(FOLDER / name)
        return t[:, 0], np.pi * t[:, 0] / t[:, 1], 1 / np.sqrt(t[:, 2])
    r, g = read("rau.txt"), read("guettler.txt")
    text = (BODIES / "make_cello.py").read_text(encoding="utf-8")
    m = np.array([[float(q) for q in t] for t in re.findall(r"\(([\d.]+), ([\d.]+), ([\d.]+)\)", text[text.index("MODES = ["):text.index("# Iowa ff")])])
    c = (0.6 * m[:, 0], np.pi * 0.6 * m[:, 0] / m[:, 1], 1 / np.sqrt(m[:, 2]))
    top = conductance(*r, 4500, 6000)
    return {"a Rau": (*r, 6000.0, top, (1000.0, 6000.0)), "a4 Rau + 4 dB": (r[0], r[1], r[2] * 10 ** 0.1, 6000.0, top * 10 ** 0.4, (1000.0, 6000.0)),
            "b Guettler": (*g, 497.0, conductance(*g, 200, 480), (150.0, 497.0)), "c Cello x 0,6": (*c, 4300.0, 0.6 * conductance(*c, 3000, 4200), (120.0, 900.0))}


def complete(f, s, phi, top, mean, band):
    use = (f > band[0]) & (f < band[1])
    b, cc = nnls(np.stack([f[use], np.ones(use.sum())], axis=1) / f[use][:, None], 2 * s[use] / f[use])[0]
    density = float(np.clip(((f > 0.3 * top) & (f < top)).sum() / (0.7 * top), 1 / 100, 1 / 15))
    st = {"fromHz": top, "toHz": 10000.0, "density": density, "rise": 0.0, "bridgeSpread": [float(np.sqrt(4 * mean / density))], "bridgeAngle": 0.0,
          "parallelFactor": 0.0, "radiation": [1.0, 1.0], "seed": 2, "bandFromHz": band[0], "bandToHz": band[1], "bandModes": 0, "damping": [0.0, float(b), float(cc)]}
    d = drag(st)
    return np.concatenate([f, d[0]]), np.concatenate([s, d[1]]), np.concatenate([phi, np.abs(np.array(d[2])[:, 0])])


def job(args):
    name, seed, course = args
    f, s, phi = complete(*options()[name])
    v.SEED = seed
    bands = list(zip(EDGES[:-1], EDGES[1:]))
    band = np.clip(np.searchsorted(EDGES, f, side="right") - 1, 0, len(bands) - 1)
    target = 10 ** (np.array(IOWA if course == "I" else RAU) / 20) * 1e-3
    p2 = v.radiation(FINE, f, s, phi, bands, target, band, MONOPOLE, 40.0)[1]
    received = v.terms(2 * np.pi * FINE, f, s).real @ phi ** 2
    share = p2 * v.POWER / received
    scale = 1e-3 * np.sqrt(0.97 / share.max())
    mid = (FINE > 170) & (FINE < 1000)
    return *v.loudness_over_range(FINE, p2, KEYS), scale, 100 * float(p2[mid].sum() * v.POWER / received[mid].sum() * (scale / 1e-3) ** 2), float(FINE[share.argmax()])


def decay(body):
    p = []
    for t in csv.DictReader(open(HERE / "2026-12-26_S311_ziele_pizz.tsv", encoding="utf-8"), delimiter="\t"):
        if t["quelle"] != "iowa" or t["instrument"] != "bass" or t["saite"] not in STRINGS:
            continue
        key, T, m, EI, eF, eB, eA = STRINGS[t["saite"]]
        L = 1.06 * 2 ** (-(int(t["midi"]) - key) / 12)
        n = np.arange(1, 11)
        k = n * np.pi / L
        w = np.sqrt((T * k ** 2 + EI * k ** 4) / m)
        r = (T * (eF * w + eA) + EI * eB * k ** 2 * w) / (2 * (T + EI * k ** 2))
        if body is not None:
            r = r + 2 * np.sqrt(T * m) * (v.terms(w, body[0], body[1]).real @ body[2] ** 2) * w[0] / 2 / np.pi
        for i in n:
            try:
                t60, h = float(t[f"t_frueh{i}"]), float(t[f"h{i}"])
            except (KeyError, ValueError):
                continue
            if np.isfinite(t60) and t60 > 0 and h > -35:
                p.append(np.log(r[i - 1] / (6.908 / t60)))
    p = np.array(p)
    return f"{np.exp(p.mean()):.2f}, in 1,5: {100 * np.mean(np.abs(p) < np.log(1.5)):.0f} %, in 2: {100 * np.mean(np.abs(p) < np.log(2)):.0f} % ({len(p)} Werte)"


if __name__ == "__main__":
    opt = options()
    print("Abklingen gegen Iowa pizz. (Rechnung / Messung): starr", decay(None))
    with ProcessPoolExecutor(8) as pool:
        work = {(n, c): [pool.submit(job, (n, k, c)) for k in range(1, 7)] for n in opt for c in "IR" if c == "I" or n == "a Rau"}
        for n, o in opt.items():
            f, s, phi = full = complete(*o)
            print(f"{n}: Abklingen {decay(full)}; Re Y mittel 45-120 / 120-497 / 500-2000 Hz: " + " / ".join(f"{conductance(f, s, phi, a, b):.5f}" for a, b in ((45, 120), (120, 497), (500, 2000))))
            for c in "IR":
                if (n, c) in work:
                    r = np.array([w.result() for w in work[n, c]])
                    print(f"   Abstrahlung {c}: Spanne {r[:, 0].mean():.1f} ({r[:, 0].min():.1f}-{r[:, 0].max():.1f}) | groesster {r[:, 1].mean():.1f} ({r[:, 1].min():.1f}-{r[:, 1].max():.1f}) | "
                          f"mittlerer {r[:, 2].mean():.1f} | Betrag {r[0, 3]:.3f} Pa/N, Anteil 170-1000 Hz {r[0, 4]:.0f} %, engste Stelle {r[0, 5]:.0f} Hz", flush=True)
            np.savetxt(FOLDER / f"wolf_{n.split()[0]}.txt", np.stack([f, np.pi * f / s, 1 / phi ** 2], axis=1))
