"""S317, 36-5 (BO13 a): Abstrahlung je Band, die runde Ecke der Saite abgetrennt.

Aufruf: python -X utf8 -B <diese Datei> <Ordner aus tu_cello_export.m> [<kurven.json>]

Pegel + 20 lg n = Zahl je Ton + Wert je Band(f) + Ecke(n). Ohne Bedingung waere eine Neigung ueber lg f frei zwischen den drei
Teilen verschiebbar (lg f = lg n + lg f0). Bedingung: bis zum Teilton N0 wirkt die Ecke nicht (Ecke = 0).
Pruefung 1: die Abstrahlung haengt nicht an der Spielstaerke, pp / mf / ff einer Quelle muessen dieselben Baender geben.
Pruefung 2: tiefe und hohe Toene ebenso. Pruefung 3: kuenstliche Daten mit bekannter Antwort. Pruefung 4: N0 = 3 / 4 / 6.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("a", HERE / "2026-12-28_S317_cello_abstrahlung.py")
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
NB, EDGES, REF = a.NB, a.EDGES, a.REF
STEPS = [6, 9, 13, 18, 25, 35, 50, 70, 1000]


def fit(rows, n0=4, minimum=4):
    f = np.array([r[1] for r in rows])
    v = np.array([r[2] for r in rows])
    n = np.array([r[4] for r in rows])
    b = np.digitize(f, EDGES) - 1
    ok = (b >= 0) & (b < NB)
    names = np.array([r[0] for r in rows])[ok]
    v, n, b = v[ok], n[ok], b[ok]
    ids, t = np.unique(names, return_inverse=True)
    cut = [n0] + [s for s in STEPS if s > n0]
    c = np.digitize(n, np.array(cut) + 0.5) - 1          # -1: Ecke 0
    nc = len(cut)
    A = np.zeros((len(v) + 1, len(ids) + NB + nc))
    A[np.arange(len(v)), t] = 1
    A[np.arange(len(v)), len(ids) + b] = 1
    q = c >= 0
    A[np.flatnonzero(q), len(ids) + NB + c[q]] = 1
    A[-1, len(ids) + np.arange(NB)[REF]] = 1              # Mittel der Bezugsbaender = 0
    y = np.append(v, 0.0)
    w = np.ones(len(y))
    for _ in range(12):                                    # Huber, 6 dB
        x = np.linalg.lstsq(A * w[:, None], y * w, rcond=None)[0]
        r = np.abs(y - A @ x)
        w = np.sqrt(np.minimum(1, 6 / np.maximum(r, 1e-9)))
        w[-1] = 1
    band = x[len(ids):len(ids) + NB]
    count = np.array([np.sum(b == i) for i in range(NB)])
    band = np.where(count >= minimum, band, np.nan)
    band = band - np.nanmean(band[REF])
    corner = np.array([x[len(ids) + NB + i] if np.any(c == i) else np.nan for i in range(nc)])
    return band, corner, cut


def bootstrap(rows, times=40):
    rng = np.random.default_rng(317)
    by = {}
    for r in rows:
        by.setdefault(r[0], []).append(r)
    keys = list(by)
    out = []
    for _ in range(times):
        pick = rng.integers(0, len(keys), len(keys))
        out.append(fit([(f"{i}", *r[1:]) for i, k in enumerate(pick) for r in by[keys[k]]])[0])
    return np.nanstd(np.array(out), axis=0)


if __name__ == "__main__":
    sets = {"tu": a.tu(pathlib.Path(sys.argv[1])), "iowa": a.tsv("iowa"), "tinysol": a.tsv("tinysol")}
    head = f"{'Band ab Hz':20s}" + "".join(f"{e:6d}" for e in EDGES[:-1])

    print("Pruefung 3: kuenstlich, Baender und Ecke bekannt, 5 dB Streuung je Teilton, Toene und Teiltoene wie Iowa ff")
    rng = np.random.default_rng(1)
    true = np.array([-15, 0, 3, 2, 0, 0, 0, -1, -2, 0, 1, -5, -8, -12.0])
    true -= true[REF].mean()
    print(head)
    a.line("vorgegeben", true)
    for nc in (8, 25):
        rows = [(r[0], r[1], true[min(max(np.digitize(r[1], EDGES) - 1, 0), NB - 1)] - 10 * np.log10(1 + (r[4] / nc) ** 2) + rng.normal(0, 5) + 0.3 * r[3], r[3], r[4])
                for r in sets["iowa"]["ff"]]
        a.line(f"Ecke bei n = {nc}", fit(rows)[0])

    print("\n" + head)
    curves, errors = {}, {}
    for src, data in sets.items():
        for dyn in ("ff", "mf", "pp"):
            if dyn not in data:
                continue
            rows = data[dyn]
            band, corner, cut = fit(rows)
            key = f"{src} {dyn}"
            curves[key], errors[key] = band, bootstrap(rows)
            a.line(key, band)
            a.line("  Fehler (Ziehung)", errors[key])
            for n0 in (3, 6):
                a.line(f"  N0 = {n0}", fit(rows, n0)[0])
            print("  Ecke dB ab n:      " + "  ".join(f"{k + 1}: {v:.1f}" for k, v in zip(cut, corner) if np.isfinite(v)))
    print("\nUnterschied der Baender, 90 Hz bis 4 kHz (rms, dB)")
    keys = list(curves)
    print(" " * 12 + "".join(f"{k:>12s}" for k in keys))
    for k in keys:
        print(f"{k:12s}" + "".join(f"{np.sqrt(np.nanmean((curves[k] - curves[j])[1:12] ** 2)):12.1f}" for j in keys))
    if len(sys.argv) > 2:
        json.dump({"edges": EDGES.tolist(), "curves": {k: v.tolist() for k, v in curves.items()},
                   "errors": {k: v.tolist() for k, v in errors.items()}}, open(sys.argv[2], "w"), indent=1)
