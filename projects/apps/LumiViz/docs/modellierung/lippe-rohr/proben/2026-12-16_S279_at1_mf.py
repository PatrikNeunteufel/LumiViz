"""S279, Kipppunkt AT1-1 a: interpoliertes mf (m_<instrument>) gegen den einen Satz, gemessen an Iowa mf.
Trompete: alle sechs Baender (Iowa-Fenster 3,0–3,5 s wie das Modell); Posaune: nur 2–8 und 8–20 Hz (Iowa 1,5 s)."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
ALLE = ["cent_0_2", "cent_2_8", "cent_8_20", "db_0_2", "db_2_8", "db_8_20"]
KURZ = ["cent_2_8", "cent_8_20", "db_2_8", "db_8_20"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


iowa = lies(S / "at1_iowa.tsv")


def med(zs, s):
    return float(np.median([float(z[s]) for z in zs]))


for inst, ein, spalten in (("trumpet", "f_l0.20_p4_e1.0", ALLE), ("trombone", "f_l0.35_p3_e1.5", KURZ)):
    ziel = [z for z in iowa if z["instrument"] == inst and z["staerke"] == "mf" and z["fenster"] == "eigen"]
    print(f"{inst}: Iowa mf " + " / ".join(f"{s} {med(ziel, s):.3f}" for s in spalten))
    for satz in (ein, f"m_{inst}"):
        ms = [z for z in lies(S / "mess_fein" / f"{satz}.tsv") if z["instrument"] == inst and z["staerke"] == "mf" and z["fenster"] == "eigen"]
        e = sum(math.log(med(ms, s) / med(ziel, s)) ** 2 for s in spalten)
        print(f"  {satz:18} Fehler {e:.2f}: " + " / ".join(f"{med(ms, s):.3f}" for s in spalten))
