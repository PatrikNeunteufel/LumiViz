"""S279: Modell gegen Aufnahmen mit derselben Kette — Median je Satz und Instrument (alle Tasten und Staerken)."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
SPALTEN = ["sd_cent", "cent_0_2", "cent_2_8", "cent_8_20", "sd_db_mittel", "db_0_2", "db_2_8", "db_8_20",
           "n_gegen_ton_0k1_2k", "n_gegen_ton_2k_8k", "n_gegen_ton_8k_16k"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


def med(zs, n):
    w = [float(z[n]) for z in zs if not math.isnan(float(z[n]))]
    return f"{np.median(w):.2f}" if w else "—"


def zeile(name, zs):
    return f"| {name} | {len(zs)} | " + " | ".join(med(zs, n) for n in SPALTEN) + " |"


aufn = []
for f in S.glob("at1_*.tsv"):
    if f.name not in ("at1_probe.tsv",):
        aufn += lies(f)
modell = {f.stem: lies(f) for f in sorted((S / "mess_modell").glob("*.tsv"))}

for inst in ("trumpet", "trombone"):
    for fenster in ("eigen", "steady"):
        print(f"\n### {inst}, Fenster {fenster}\n")
        print("| Satz | n | " + " | ".join(SPALTEN) + " |")
        print("|" + "---|" * (2 + len(SPALTEN)))
        for q in ("iowa", "tu"):
            zs = [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == fenster]
            if zs:
                print(zeile(f"**{q}**", zs))
        for name, zs in modell.items():
            zs = [z for z in zs if z["instrument"] == inst and z["fenster"] == fenster]
            print(zeile(name, zs))
