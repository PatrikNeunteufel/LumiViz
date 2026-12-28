"""S317, 36-5: die moeglichen Koerper der Viola gegen Lautheit, Abklingen und Energie.

Aufruf: python -X utf8 -B <diese Datei> [<ordner fuer die Modenlisten des Wolftons>]
a: Moden aus Maestre u. a. 2013 (2026-12-28_S317_viola_moden.txt), gemessen in Streichrichtung.
b: Violine Stoppani, alle Frequenzen mal 0,77 (wie die Vorlage aus IC) bzw. mal 0,82 (A0 auf 224 Hz, Coffey 2013).
Ueber 6 kHz bei beiden gezogene Moden. Abstrahlung: Iowa Viola ff, Ecke abgetrennt; Betrag so gross wie ohne Energiegewinn moeglich.
Abklingen: r = r_Saite + 2 Z0 Re Y f1 gegen Percival 2013 Tab. 3.5 (zwei Violen, leere Saiten, Teiltoene 1 bis 5 und 10).
"""
import json
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
HERE = pathlib.Path(__file__).resolve().parent
BODIES = HERE.parents[6] / "asset" / "loop" / "instrument_bodies"
sys.path.insert(0, str(BODIES))

import make_cello as c  # noqa: E402
import make_violin as v  # noqa: E402
import numpy as np  # noqa: E402

EDGES = [125, 190, 300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000]
IOWA = [-21.4, -1.8, 1.6, -0.1, -2.7, 1.3, -0.8, -1.1, -0.3, -5.3, -9.0, -11.5, -13.3, -15.1]
MONOPOLE = 570.0        # 660 Hz der Violine mal 0,355 / 0,41 m
FINE = np.arange(110.0, 10000.0, 1.0)
KEYS = range(48, 97)
# T, m, EI, etaF, etaB, etaA aus bow/Strings.cpp, Mensur 0,37 m
STRINGS = {"C": (48.05, 5.1278e-3, 1.8329e-4, 1.87e-4, 0.016, 0.085), "G": (47.07, 2.2376e-3, 9.9241e-5, 1.87e-4, 0.029, 0.127),
           "D": (49.03, 1.0382e-3, 6.6649e-5, 1.87e-4, 0.045, 0.191), "A": (58.84, 5.5501e-4, 6.3661e-5, 1.87e-4, 0.056, 0.286)}
PERCIVAL = {"A": [(2.9, 3.1, 6.1, 8.3, 7.2, 21.6), (2.3, 2.3, 5.3, 4.7, 5.4, 15.7)], "D": [(1.3, 4.2, 2.9, 4.5, 6.0, 17.5)],
            "G": [(1.4, 1.1, 3.3, 3.2, 3.9, 18.2), (0.9, 0.7, 1.4, 1.7, 3.2, 10.4)], "C": [(0.6, 1.8, 3.4, 4.2, 6.3, 11.5), (0.6, 2.1, 1.3, 3.1, 3.5, 8.1)]}


def options():
    t = np.loadtxt(HERE / "2026-12-28_S317_viola_moden.txt")
    out = {"a Maestre": (t[:, 0], np.pi * t[:, 0] / t[:, 1], 1 / np.sqrt(t[:, 2]), 6000.0, 0.00569)}
    b = json.load(open(BODIES / "violin_stoppani.lvinstbody", encoding="utf-8"))
    m = np.array([(x["f"], x["eta"], x["bridge"][0]) for x in b["modes"] if x["f"] > 100 and x["f"] < 6000])
    for r in (0.77, 0.82):
        f = m[:, 0] * r
        out[f"b Violine x {r}"] = (f, np.pi * f * m[:, 1], m[:, 2], 6000 * r, 0.00458)
    return out


def complete(f, s, phi, top, mean):
    """Ueber `top` bis 10 kHz gezogene Moden, wie make_violin.py / make_cello.py."""
    use = f > 1000
    b, cc = v.nnls(np.stack([f[use], np.ones(use.sum())], axis=1) / f[use][:, None], 2 * s[use] / f[use])[0]
    density = max(((f > 0.5 * top) & (f < top)).sum() / (0.5 * top), 1 / 150)
    st = {"fromHz": top, "toHz": 10000.0, "density": density, "rise": 0.0, "bridgeSpread": [float(np.sqrt(4 * mean / density))], "bridgeAngle": 0.0,
          "parallelFactor": 0.0, "radiation": [1.0, 1.0], "seed": 2, "bandFromHz": 1000.0, "bandToHz": top, "bandModes": 0, "damping": [0.0, float(b), float(cc)]}
    d = v.drag(st)
    return np.concatenate([f, d[0]]), np.concatenate([s, d[1]]), np.concatenate([phi, np.abs(np.array(d[2])[:, 0])])


def job(args):
    name, seed = args
    f, s, phi = complete(*options()[name])
    v.SEED = seed
    bands = list(zip(EDGES[:-1], EDGES[1:]))
    band = np.clip(np.searchsorted(EDGES, f, side="right") - 1, 0, len(bands) - 1)
    course = 10 ** (np.array(IOWA) / 20)
    p2 = v.radiation(FINE, f, s, phi, bands, course * 1e-3, band, MONOPOLE, 125.0)[1]
    received = v.terms(2 * np.pi * FINE, f, s).real @ phi ** 2
    ok = FINE >= 125
    share = (p2 * v.POWER / received)[ok]
    scale = 1e-3 * np.sqrt(0.97 / share.max())
    middle = (FINE > 500) & (FINE < 2000)
    return *v.loudness_over_range(FINE, p2, KEYS), scale, float((p2[middle].sum() * v.POWER / received[middle].sum()) * (scale / 1e-3) ** 2), float(FINE[ok][share.argmax()])


def decay(f, s, phi):
    q = []
    for name, (T, m, EI, eF, eB, eA) in STRINGS.items():
        n = np.array([1, 2, 3, 4, 5, 10])
        k = n * np.pi / 0.37
        w = np.sqrt((T * k ** 2 + EI * k ** 4) / m)
        r = (T * (eF * w + eA) + EI * eB * k ** 2 * w) / (2 * (T + EI * k ** 2))
        G = v.terms(w, f, s).real @ phi ** 2 if f is not None else 0.0
        r = r + 2 * np.sqrt(T * m) * G * w[0] / 2 / np.pi
        q += list(np.log(r / np.median(np.array(PERCIVAL[name]), axis=0)))
    q = np.array(q)
    return f"{np.exp(q.mean()):.2f}, in 1,5: {100 * np.mean(np.abs(q) < np.log(1.5)):.0f} %, in 2: {100 * np.mean(np.abs(q) < np.log(2)):.0f} %"


if __name__ == "__main__":
    opt = options()
    print("Abklingen gegen Percival (Rechnung / Messung): starr", decay(None, None, None))
    with ProcessPoolExecutor(8) as pool:
        work = {n: [pool.submit(job, (n, k)) for k in range(1, 13)] for n in opt}
        for n, (f, s, phi, top, mean) in opt.items():
            r = np.array([w.result() for w in work[n]])
            low = np.flatnonzero((f > 180) & (f < 700))
            big = low[np.argsort(-phi[low] ** 2 / s[low])[:3]]
            print(f"{n}\n   Lautheit: Spanne {r[:, 0].mean():.1f} ({r[:, 0].min():.1f}-{r[:, 0].max():.1f}), Samen 1 {r[0, 0]:.1f} | groesster {r[:, 1].mean():.1f} "
                  f"({r[:, 1].min():.1f}-{r[:, 1].max():.1f}), Samen 1 {r[0, 1]:.1f} | mittlerer {r[:, 2].mean():.1f}\n"
                  f"   Betrag {r[0, 3]:.3f} Pa/N, Anteil 0,5-2 kHz {100 * r[0, 4]:.0f} %, engste Stelle {r[0, 5]:.0f} Hz | Abklingen {decay(f, s, phi)}\n"
                  f"   staerkste Moden unter 700 Hz: " + ", ".join(f"{f[k]:.0f} Hz (Q {np.pi * f[k] / s[k]:.0f}, {phi[k] ** 2 / 2 / s[k]:.3f} s/kg)" for k in sorted(big)))
            if len(sys.argv) > 1:
                np.savetxt(pathlib.Path(sys.argv[1]) / f"{n.split()[0]}{n.split()[-1]}.txt", np.stack([f, np.pi * f / s, 1 / phi ** 2], axis=1))
