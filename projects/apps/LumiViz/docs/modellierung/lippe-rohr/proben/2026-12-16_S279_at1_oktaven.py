"""S279: Geraeusch gegen den Ton je Oktave — Aufnahmen (nur Oktaven mindestens 6 dB ueber dem Boden) und Modell (f_eps)."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
OKT = ["125", "250", "500", "1k", "2k", "4k", "8k"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


aufn = []
for f in S.glob("at1_*.tsv"):
    if f.name != "at1_probe.tsv":
        aufn += lies(f)
modell = {f.stem: lies(f) for f in sorted((S / "mess_fein").glob("f_eps*.tsv"))}


def med(zs, o, pruefe):
    w = []
    for z in zs:
        n, ub = float(z[f"okt_n_{o}"]), float(z[f"okt_ub_{o}"])
        if pruefe and not math.isnan(ub) and ub < 6.0:
            continue
        w.append(n)
    return f"{np.median(w):6.1f} ({len(w):2d})" if w else "     —     "


for inst in ("trumpet", "trombone"):
    print(f"\n## {inst} — Geraeusch je Oktave gegen den ganzen Ton (dB; in Klammern Zahl der Toene ueber dem Boden)\n")
    print("| Quelle | St. | " + " | ".join(OKT) + " |")
    print("|" + "---|" * (2 + len(OKT)))
    for q in ("tu", "iowa"):
        for st in ("pp", "mf", "ff"):
            zs = [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st]
            if zs:
                print(f"| {q} | {st} | " + " | ".join(med(zs, o, True) for o in OKT) + " |")
    for name, zs in modell.items():
        for st in ("pp", "mf", "ff"):
            z2 = [z for z in zs if z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st]
            print(f"| {name} | {st} | " + " | ".join(med(z2, o, False) for o in OKT) + " |")
