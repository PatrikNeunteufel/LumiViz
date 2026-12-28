"""S317, 36-5: Abstrahlung bei 65 bis 260 Hz aus dem Grundton und den Teiltoenen 2 bis 4 der tiefen Toene.

Aufruf: python -X utf8 -B <diese Datei> <Ordner aus tu_cello_export.m>
Pegel + 20 lg n minus Zahl je Ton (aus der Anpassung mit Ecke), je Halbton gemittelt: der Verlauf der Abstrahlung in Halbtoenen,
dB gegen das Mittel 180 Hz bis 1,4 kHz. Daneben der Koerper aus make_cello.py mit verschiedener Guete der Mode bei 97 Hz.
"""
import importlib.util
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")

import numpy as np

HERE = pathlib.Path(__file__).parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


e = load("e", "2026-12-28_S317_cello_abstrahlung_ecke.py")
s = load("s", "2026-12-28_S317_cello_spruenge.py")
SEMI = np.arange(36, 61)


def curve(seed, q):
    return 10 * np.log10(s.run(seed=seed, q_low=q)[0])


if __name__ == "__main__":
    sets = {"iowa ff": e.a.tsv("iowa")["ff"], "iowa mf": e.a.tsv("iowa")["mf"], "tinysol ff": e.a.tsv("tinysol")["ff"], "tu ff": e.a.tu(pathlib.Path(sys.argv[1]))["ff"]}
    table = {}
    for name, rows in sets.items():
        band = e.fit(rows)[0]
        gains = {}
        for r in rows:
            b = np.digitize(r[1], e.EDGES) - 1
            if r[4] <= 4 and 2 < b < e.NB:                          # Zahl je Ton aus den Teiltoenen ab 180 Hz, n bis 4
                gains.setdefault(r[0], []).append(r[2] - band[b])
            elif 4 < r[4] <= 8 and b < e.NB:
                gains.setdefault(r[0], []).append(r[2] - band[b] + 1.5)
        out = [[] for _ in SEMI]
        for r in rows:
            k = int(round(69 + 12 * np.log2(r[1] / 440))) - 36
            if 0 <= k < len(SEMI) and r[4] <= 4 and len(gains.get(r[0], [])) > 2:
                out[k].append(r[2] - np.mean(gains[r[0]]))
        table[name] = [np.median(o) if o else np.nan for o in out]
    print("Halbton       " + "".join(f"{k:6d}" for k in SEMI))
    print("Hz            " + "".join(f"{440 * 2 ** ((k - 69) / 12):6.0f}" for k in SEMI))
    for name, v in table.items():
        print(f"{name:14s}" + "".join(f"{x:6.1f}" if np.isfinite(x) else "     -" for x in v))
    with ProcessPoolExecutor(8) as pool:
        work = {q: [pool.submit(curve, k, q) for k in range(1, 7)] for q in (None, 45, 30, 20, 12)}
        for q, runs in work.items():
            p2 = np.mean([w.result() for w in runs], axis=0)
            p2 -= np.mean(p2[(s.fine > 180) & (s.fine < 1400)])
            row = []
            for k in SEMI:
                f0 = 440 * 2 ** ((k - 69 + np.linspace(-15, 15, 7) / 100) / 12)
                row.append(10 * np.log10(np.mean(10 ** (np.interp(f0, s.fine, p2) / 10))))
            print(f"Koerper Q {q or 'wie'} ".ljust(14) + "".join(f"{x:6.1f}" for x in row))
