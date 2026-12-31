"""37-10 (RO32 a): partials, loudness and onset of the recorded clarinet notes around the change to the third register.

    python 2026-12-31_S326_drittes_register_ziele.py <2026-12-30_S325_ziele_toene.tsv>

Per range of keys and strength: median over the notes, the collections averaged (as in `2026-12-30_S325_ansatz_ziele.py`); columns H1 to H10 in dB
of the whole tone, centroid, loudness (LUFS, held), onset to -3 dB [s].
"""
import sys

import numpy as np

rows, head = [], None
for line in open(sys.argv[1], encoding="utf-8"):
    c = line.rstrip("\n").split("\t")
    if head is None:
        head = c
    else:
        rows.append(dict(zip(head, c)))
for lo, hi in ((78, 82), (83, 84), (83, 86), (83, 87)):
    for st in ("pp", "mf", "ff"):
        g = {}
        for z in rows:
            k = int(z["midi"])
            if z["instrument"] != "clarinet" or z["staerke"] != st or not lo <= k <= hi or float(z["vib_cent"] or 0) > 5:
                continue
            h = np.array([float(z[f"h{n}"]) if z[f"h{n}"] not in ("", "nan") else -120.0 for n in range(1, 31)])
            e = 10 ** (h / 10)
            g.setdefault(z["quelle"], []).append(list(h[:10]) + [(e * np.arange(1, 31)).sum() / e.sum(), float(z["lufs_gehalten"]), float(z["ansatz_3db_s"] or "nan")])
        m = np.mean([np.median(np.array(v), axis=0) for v in g.values()], axis=0)
        print(lo, hi, st, {q: len(v) for q, v in g.items()}, " ".join(f"{x:.2f}" for x in m))
