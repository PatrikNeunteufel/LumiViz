"""S279, AT2: beste Werte je Option gegen beide Quellen zugleich (Iowa pp / mf / ff und TU ff, gleich gewichtet je
Profil), dazu der Fehler gegen jede Quelle allein."""
import csv
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
OKT = ["250", "500", "1k", "2k", "4k", "8k"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


aufn = []
for f in S.glob("at1_*.tsv"):
    if f.name != "at1_probe.tsv":
        aufn += lies(f)
faelle = {f.stem: lies(f) for f in sorted((S / "mess_at2").glob("*.tsv"))}


def profil(zs):
    return np.array([np.median([float(z[f"okt_n_{o}"]) for z in zs]) for o in OKT])


BEZUG = [("iowa", "pp"), ("iowa", "mf"), ("iowa", "ff"), ("tu", "ff")]
cache = {}


def mp(fall, inst, st):
    k = (fall, inst, st)
    if k not in cache:
        cache[k] = profil([z for z in faelle[fall] if z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st])
    return cache[k]


def fehler(fall, inst, bezug):
    d = []
    for q, st in bezug:
        ziel = profil([z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st])
        d.append(mp(fall, inst, st) - ziel)
    return float(np.sqrt(np.mean(np.concatenate(d) ** 2)))


for inst in ("trumpet", "trombone"):
    print(f"\n## {inst}: beste je Option gegen beide Quellen")
    for name, praefix in (("weiss", "weiss"), ("Mitte nach U", "stromu"), ("eine feste Mitte", "fest")):
        best = min((f for f in faelle if f.startswith(praefix)), key=lambda f: fehler(f, inst, BEZUG))
        print(f"  {name:16} {best:24} beide {fehler(best, inst, BEZUG):4.1f}  Iowa {fehler(best, inst, BEZUG[:3]):4.1f}  "
              f"TU ff {fehler(best, inst, BEZUG[3:]):4.1f}")
