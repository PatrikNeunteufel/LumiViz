"""S317, 36-5: Abstrahlung bei Rau u. a. 2023 (ein Mikrofon nahe am Instrument, Schalldruck je Stegkraft) gegen den Verlauf nach Iowa ff.

Aufruf: python -X utf8 -B <diese Datei> <rau.npz aus rau_lesen> <iowa_viola.json> <iowa_bass.json> [<iowa_cello.json>]
Beide Verlaeufe gegen ihr Mittel in den Bezugsbaendern des Koerpers. Das Mikrofon steht rund 0,35 m weg: Nahfeld in der Tiefe.
"""
import json
import sys

import numpy as np

d = np.load(sys.argv[1])
REF = {"viola": slice(2, 6), "bass": slice(3, 9), "cello": slice(3, 9)}
files = {"viola": sys.argv[2], "bass": sys.argv[3], **({"cello": sys.argv[4]} if len(sys.argv) > 4 else {})}
for inst, path in files.items():
    j = json.load(open(path))
    e = j["edges"]
    print(f"{inst:28s}" + "".join(f"{x:7d}" for x in e[:-1]))
    iowa = np.array(j["ff"]["band"], float)
    print(f"{'  Iowa ff':28s}" + "".join(f"{x:7.1f}" if np.isfinite(x) else "      -" for x in iowa))
    for key in ([inst] if inst != "cello" else ["cello_f", "cello_g"]):
        f, p, v, coh = (d[f"{key}_{k}"] for k in ("f", "p", "v", "coh"))
        band = [(f >= a) & (f < b) for a, b in zip(e[:-1], e[1:])]
        level = np.array([10 * np.log10(np.mean(np.abs(p[m]) ** 2)) for m in band])
        ref = np.nanmean(level[REF[inst]])
        rel = level - ref
        c = [np.median(coh[m, 2]) for m in band]
        print(f"{'  Rau ' + key:28s}" + "".join(f"{x:7.1f}" if q > 0.5 else "      -" for x, q in zip(rel, c)) + f"   Bezug {ref:.1f} dB re 1 Pa/N")
        diff = rel - iowa
        ok = np.array([q > 0.8 for q in c]) & np.isfinite(diff)
        print(f"{'  Rau minus Iowa':28s}" + "".join(f"{x:7.1f}" if o else "      -" for x, o in zip(diff, ok)) + f"   rms {np.sqrt(np.mean(diff[ok] ** 2)):.1f} dB")
        # Anteil: |p|^2 4 pi r^2 / (rho c) gegen Re Y, wie bei gleichem Druck auf einer Kugel um das Mikrofon
        r = 0.35
        share = [np.sum(np.abs(p[m]) ** 2) * 4 * np.pi * r * r / 413 / np.sum(np.abs(v[m].real)) for m in band]
        print(f"{'  Anteil bei Kugel 0,35 m, %':28s}" + "".join(f"{100 * x:7.1f}" for x in share))
