"""S317, BO7 a: der Verlust durch den Finger, ohne Modell des Koerpers.

Aufruf: python -X utf8 -B <diese Datei> <raten.npz aus abklingen_messen> [<double_bass.lvinstbody>]
A. Gleiche Tonhoehe, einmal leer (Saite 2) und einmal gegriffen auf der tieferen Saite 1: der Koerper hat bei denselben Frequenzen denselben
   Leitwert Y, der Verlust je Umlauf ist r / f1 = r_Saite / f1 + 2 Z0 Y (+ Finger). Also
   Finger = (V1 - S1) - (Z1 / Z2) (V2 - S2), in dB je Umlauf (8,686 r / f1).
B. Leere Saiten: Messung gegen Saite + Koerper (gebaut); Gegriffene je Lage: Messung minus Saite minus Koerper.
Unsicherheit: Bootstrap ueber die Toene (90 %).
"""
import importlib.util
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("lage", HERE / "2026-12-28_S317_abklingen_lage.py")
bass = sys.argv[2] if len(sys.argv) > 2 else None
data = np.load(sys.argv[1])
sys.argv = [""] + ([bass] if bass else [])
q = importlib.util.module_from_spec(spec)
spec.loader.exec_module(q)
n = np.arange(1, 11)
rng = np.random.default_rng(1)
GROUPS = ((1, 1), (2, 2), (3, 4), (5, 7), (8, 10))


def interval(x):
    x = np.asarray(x)
    if len(x) < 4:
        return f"{'-':>21s}"
    b = np.median(x[rng.integers(0, len(x), (2000, len(x)))], axis=1)
    return f"{np.median(x):6.3f} [{np.percentile(b, 5):6.3f} {np.percentile(b, 95):6.3f}]"


loss = np.where(data["level"] > -35, data["rate"], np.nan) / data["f1"][:, None] * 8.686      # dB je Umlauf
inst, strings, keys, dyn = data["inst"], data["string"], data["key"], data["dyn"]
if __name__ == "__main__":
    print("A. Finger in dB je Umlauf aus gleicher Tonhoehe (Median [90 %], Zahl); Teiltoene " + " | ".join(f"{a}-{b}" for a, b in GROUPS))
    everything = {g: [] for g in GROUPS}
    for i in q.OPEN:
        found = {g: [] for g in GROUPS}
        s = list(q.OPEN[i])
        for low, high in zip(s[:-1], s[1:]):
            key = q.OPEN[i][high]
            o1, _, f1, z1 = q.string(i, low, key, n)
            o2, _, f2, z2 = q.string(i, high, key, n)
            for a in np.flatnonzero((inst == i) & (strings == low) & (keys == key)):
                for b in np.flatnonzero((inst == i) & (strings == high) & (keys == key) & (dyn == dyn[a])):
                    f = loss[a] - 8.686 * o1 / f1 - z1 / z2 * (loss[b] - 8.686 * o2 / f2)
                    for g in GROUPS:
                        x = f[g[0] - 1:g[1]]
                        found[g] += list(x[np.isfinite(x)])
        for g in GROUPS:
            everything[g] += found[g]
        print(f"  {i:7s}" + " | ".join(f"{interval(found[g])} {len(found[g]):3d}" for g in GROUPS))
    print(f"  {'alle':7s}" + " | ".join(f"{interval(everything[g])} {len(everything[g]):3d}" for g in GROUPS))
    print("  Mansour 2016 (eta_F mal 3) am Cello D: " + " | ".join(f"{8.686 * np.pi * 2 * 23e-5 * np.mean(g):.3f}" for g in GROUPS))

    print("\nB. Messung, Saite, Koerper und Rest in dB je Umlauf (Mediane)")
    for i, path in q.FILES.items():
        if path is None:
            continue
        b = q.body(path)
        rows = []
        for a in np.flatnonzero(inst == i):
            if (i, strings[a]) not in q.STRINGS:
                continue
            own, f, f1, z = q.string(i, strings[a], keys[a], n)
            y = 8.686 * 2 * z * q.conductance(b, f)
            for k in range(10):
                if np.isfinite(loss[a, k]):
                    rows.append((keys[a] - q.OPEN[i][strings[a]], k + 1, loss[a, k], 8.686 * own[k] / f1, y[k]))
        r = np.array(rows)
        for lo, hi in ((0, 0), (1, 4), (5, 9), (10, 15), (16, 24)):
            line = f"  {i:7s}{lo:3d}-{hi:2d}"
            for g in GROUPS:
                m = r[(r[:, 0] >= lo) & (r[:, 0] <= hi) & (r[:, 1] >= g[0]) & (r[:, 1] <= g[1])]
                line += f" | {np.median(m[:, 2]):.3f} {np.median(m[:, 3]):.3f} {np.median(m[:, 4]):.3f} -> {np.median(m[:, 2]) - np.median(m[:, 3]) - np.median(m[:, 4]):6.3f} ({len(m):3d})" if len(m) > 3 else f" | {'-':>33s}"
            print(line)
