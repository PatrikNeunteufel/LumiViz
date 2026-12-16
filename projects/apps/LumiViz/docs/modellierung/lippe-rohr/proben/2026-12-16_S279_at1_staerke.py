"""S279: AT1 an der Posaune — ein Satz fuer alle Staerken gegen je einen Satz fuer pp und ff (TU), dazu die Iowa-Aufnahme
in den Baendern 2–8 und 8–20 Hz (dort haengt der Wert kaum an der Fensterlaenge)."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
CENT = ["cent_0_2", "cent_2_8", "cent_8_20"]
DB = ["db_0_2", "db_2_8", "db_8_20"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


aufn = []
for f in S.glob("at1_*.tsv"):
    if f.name != "at1_probe.tsv":
        aufn += lies(f)
modell = {f.stem: lies(f) for f in sorted((S / "mess_fein").glob("f_l*.tsv"))}


def med(zs, sp):
    w = [float(z[sp]) for z in zs if not math.isnan(float(z[sp]))]
    return float(np.median(w))


def ziel(inst, q, fe, st):
    return [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == fe and z["staerke"] == st]


def fehler(satz, inst, bezug, spalten):
    e = 0.0
    for q, fe, st in bezug:
        zs = ziel(inst, q, fe, st)
        ms = [z for z in modell[satz] if z["instrument"] == inst and z["fenster"] == fe and z["staerke"] == st]
        e += sum(math.log(med(ms, s) / med(zs, s)) ** 2 for s in spalten)
    return e


inst = "trombone"
pp = [("tu", "steady", "pp"), ("tu", "eigen", "pp")]
ff = [("tu", "steady", "ff")]
alle = pp + ff
sp = CENT + DB
ein = min(modell, key=lambda s: fehler(s, inst, alle, sp))
bpp = min(modell, key=lambda s: fehler(s, inst, pp, sp))
bff = min(modell, key=lambda s: fehler(s, inst, ff, sp))
print(f"ein Satz:  {ein:20}  Fehler TU {fehler(ein, inst, alle, sp):.2f}")
print(f"je Staerke: pp {bpp:20} ff {bff:20}  Fehler TU {fehler(bpp, inst, pp, sp) + fehler(bff, inst, ff, sp):.2f}")
# Gegenprobe an Iowa (nur 2–8 und 8–20 Hz, Fenster 1,6 s gegen 3,55 s im Modell)
sp2 = ["cent_2_8", "cent_8_20", "db_2_8", "db_8_20"]
for name, wahl in (("ein Satz", {"pp": ein, "mf": ein, "ff": ein}), ("je Staerke", {"pp": bpp, "mf": bpp, "ff": bff})):
    e = sum(fehler(wahl[st], inst, [("iowa", "eigen", st)], sp2) for st in ("pp", "mf", "ff"))
    print(f"Iowa 2–20 Hz, {name}: Fehler {e:.2f}")
for st in ("pp", "mf", "ff"):
    zs = ziel(inst, "iowa", "eigen", st)
    print(f"  Iowa {st}: " + " / ".join(f"{s} {med(zs, s):.2f}" for s in sp2))
for st, satz in (("pp", bpp), ("ff", bff), ("pp", ein), ("ff", ein)):
    ms = [z for z in modell[satz] if z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st]
    print(f"  Modell {satz} {st}: " + " / ".join(f"{s} {med(ms, s):.2f}" for s in sp2))
