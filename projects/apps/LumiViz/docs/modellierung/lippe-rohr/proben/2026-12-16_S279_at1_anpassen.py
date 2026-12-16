"""S279: Lippe, Blasdruck und Ecke aus dem feinen Gitter an die Aufnahmen anpassen (gleiche Kette, gleich lange Fenster).

Bezug je Instrument (Fenster gleicher Laenge wie das Modell):
  Trompete: Iowa `eigen` (3,5–3,9 s; Modell 3,55 s) je pp / mf / ff, TU `steady` (0,63 s) je pp / ff
  Posaune:  TU `steady` je pp / ff, TU `eigen` nur pp (rund 4 s)
Fehler: Summe ueber Baender (Cent 0–2, 2–8, 8–20 Hz; dB 0–2, 2–8, 8–20 Hz) von ln(Modell / Messung)², Median je Gruppe.
"""
import csv
import math
import sys
from pathlib import Path

import numpy as np

S = Path(sys.argv[1])
CENT = ["cent_0_2", "cent_2_8", "cent_8_20"]
DB = ["db_0_2", "db_2_8", "db_8_20"]
RAUSCH = ["n_gegen_ton_0k1_2k", "n_gegen_ton_2k_8k", "n_gegen_ton_8k_16k"]


def lies(p):
    return list(csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"))


aufn = []
for f in S.glob("at1_*.tsv"):
    if f.name != "at1_probe.tsv":
        aufn += lies(f)
modell = {f.stem: lies(f) for f in sorted((S / "mess_fein").glob("*.tsv"))}

BEZUG = {
    "trumpet": [("iowa", "eigen", "pp"), ("iowa", "eigen", "mf"), ("iowa", "eigen", "ff"), ("tu", "steady", "pp"), ("tu", "steady", "ff")],
    "trombone": [("tu", "steady", "pp"), ("tu", "steady", "ff"), ("tu", "eigen", "pp")],
}


def median(zs, spalte):
    w = [float(z[spalte]) for z in zs if not math.isnan(float(z[spalte]))]
    return float(np.median(w)) if w else float("nan")


def ziel(inst, q, fenster, st):
    zs = [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == fenster and z["staerke"] == st]
    return {sp: median(zs, sp) for sp in CENT + DB + RAUSCH + ["sd_cent", "sd_db_mittel"]}


def wert(satz, inst, fenster, st):
    zs = [z for z in modell[satz] if z["instrument"] == inst and z["fenster"] == fenster and z["staerke"] == st]
    return {sp: median(zs, sp) for sp in CENT + DB + RAUSCH + ["sd_cent", "sd_db_mittel"]}


for inst, bezug in BEZUG.items():
    print(f"\n## {inst}\n")
    print("Ziele:")
    for q, fe, st in bezug:
        z = ziel(inst, q, fe, st)
        print(f"  {q:4} {fe:6} {st}: Cent " + " / ".join(f"{z[s]:.2f}" for s in CENT) + "   dB " + " / ".join(f"{z[s]:.3f}" for s in DB))
    ergebnisse = []
    for satz in modell:
        if not satz.startswith("f_l"):
            continue
        fc, fd = [], []
        je = {}
        for q, fe, st in bezug:
            z, m = ziel(inst, q, fe, st), wert(satz, inst, fe, st)
            ec = sum(math.log(m[s] / z[s]) ** 2 for s in CENT)
            ed = sum(math.log(m[s] / z[s]) ** 2 for s in DB)
            fc.append(ec)
            fd.append(ed)
            je[(q, fe, st)] = (ec, ed)
        ergebnisse.append((sum(fc) + sum(fd), sum(fc), sum(fd), satz, je))
    ergebnisse.sort()
    print("\nBeste Saetze (Fehler gesamt / Cent / dB):")
    for e, c, d, satz, je in ergebnisse[:8]:
        print(f"  {satz:22} {e:6.2f}  {c:6.2f}  {d:6.2f}")
    # je Staerke der beste Satz (zeigt, ob eine Staerke andere Werte will)
    print("\nJe Bezug der beste Satz (Cent-Fehler, dB-Fehler getrennt):")
    for k in bezug:
        bc = min(ergebnisse, key=lambda r: r[4][k][0])
        bd = min(ergebnisse, key=lambda r: r[4][k][1])
        print(f"  {' '.join(k):20} Cent: {bc[3]:22} ({bc[4][k][0]:.2f})   dB: {bd[3]:22} ({bd[4][k][1]:.2f})")
    besten = ergebnisse[0][3]
    print(f"\nBester Satz {besten} gegen die Ziele:")
    for q, fe, st in bezug:
        z, m = ziel(inst, q, fe, st), wert(besten, inst, fe, st)
        print(f"  {q:4} {fe:6} {st}: Cent " + " / ".join(f"{m[s]:.2f}({z[s]:.2f})" for s in CENT)
              + "   dB " + " / ".join(f"{m[s]:.3f}({z[s]:.3f})" for s in DB))

    print("\nGeraeusch gegen den Ton (Modell f_eps je Staerke; Messung TU ff, TU pp, Iowa):")
    for st in ("pp", "mf", "ff"):
        for q in ("tu", "iowa"):
            zs = [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st]
            if zs:
                ub = [median(zs, f"geraeusch_ueber_boden_{b}") for b in ("0k1_2k", "2k_8k", "8k_16k")]
                print(f"  {q:4} {st}: " + " / ".join(f"{median(zs, s):.1f}" for s in RAUSCH)
                      + "   ueber Boden " + " / ".join(f"{u:.1f}" for u in ub))
        for satz in modell:
            if satz.startswith("f_eps"):
                m = wert(satz, inst, "eigen", st)
                print(f"    {satz:10} {st}: " + " / ".join(f"{m[s]:.1f}" for s in RAUSCH))
