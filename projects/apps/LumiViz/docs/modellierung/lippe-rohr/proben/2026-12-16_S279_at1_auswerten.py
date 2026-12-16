"""S279: at1_*.tsv zusammenfassen — Median (Quartile) je Quelle, Instrument, Staerke, Fenster und Lage."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
zeilen = []
for f in sorted(S.glob("at1_*.tsv")):
    if f.name == "at1_probe.tsv":
        continue
    zeilen += list(csv.DictReader(open(f, encoding="utf-8"), delimiter="\t"))

GROESSEN = ["sd_cent", "cent_0_2", "cent_2_8", "cent_8_20", "sd_db_mittel", "sd_db_kanal", "db_0_2", "db_2_8", "db_8_20",
            "hn_0k1_2k", "hn_2k_8k", "hn_8k_16k", "geraeusch_ueber_boden_0k1_2k", "geraeusch_ueber_boden_2k_8k",
            "geraeusch_ueber_boden_8k_16k", "ton_ueber_boden_db", "dauer_s"]


def lage(inst, midi):
    if inst == "trumpet":
        return "tief" if midi < 64 else ("mittel" if midi < 76 else "hoch")
    return "tief" if midi < 52 else ("mittel" if midi < 64 else "hoch")


def fmt(w):
    w = [x for x in w if not math.isnan(x)]
    if not w:
        return "—"
    q1, m, q3 = np.percentile(w, [25, 50, 75])
    return f"{m:.2f} ({q1:.2f}–{q3:.2f})"


gruppen = {}
for z in zeilen:
    k = (z["quelle"], z["instrument"], z["staerke"], z["fenster"], lage(z["instrument"], int(z["midi"])))
    gruppen.setdefault(k, []).append(z)
    k2 = (z["quelle"], z["instrument"], z["staerke"], z["fenster"], "alle")
    gruppen.setdefault(k2, []).append(z)

GROESSEN = GROESSEN[:9] + ["n_gegen_ton_0k1_2k", "n_gegen_ton_2k_8k", "n_gegen_ton_8k_16k"] + GROESSEN[12:]
# Geraeusch nur, wo es mindestens 6 dB ueber dem Boden liegt (sonst misst es den Boden); ohne Boden (digitale Stille) bleibt es
for z in zeilen:
    for b in ("0k1_2k", "2k_8k", "8k_16k"):
        ub = float(z[f"geraeusch_ueber_boden_{b}"])
        z[f"n_gueltig_{b}"] = z[f"n_gegen_ton_{b}"] if (math.isnan(ub) or ub >= 6.0) else "nan"
GROESSEN += ["n_gueltig_0k1_2k", "n_gueltig_2k_8k", "n_gueltig_8k_16k"]

ordnung = {"pp": 0, "mf": 1, "ff": 2, "tief": 0, "mittel": 1, "hoch": 2, "alle": 3}
for groesse_satz in (GROESSEN[:9], GROESSEN[9:]):
    print("| Quelle | Instr. | St. | Fenster | Lage | n | " + " | ".join(groesse_satz) + " |")
    print("|" + "---|" * (6 + len(groesse_satz)))
    for k in sorted(gruppen, key=lambda k: (k[0], k[1], ordnung[k[2]], k[3], ordnung[k[4]])):
        g = gruppen[k]
        werte = [fmt([float(z[n]) for z in g]) for n in groesse_satz]
        print(f"| {' | '.join(k)} | {len(g)} | " + " | ".join(werte) + " |")
    print()
