"""S279, AT2: Form des Geraeuschs — Modellfaelle (weiss / feste Mitte / Mitte nach Strahl) gegen die Oktavspektren der
Aufnahmen. Fehler = Effektivwert der Abweichung in dB ueber die Oktaven 250 Hz … 8 kHz (Geraeusch gegen den ganzen Ton).
Bezuege: Iowa pp / mf / ff (ohne Boden) und TU ff (Boden ≥ 40 dB darunter)."""
import csv
import math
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
strahl = lies(S / "modell_at2" / "strahl.tsv")


def profil(zs):
    return np.array([np.median([float(z[f"okt_n_{o}"]) for z in zs]) for o in OKT])


BEZUG = {(q, st) for q, st in [("iowa", "pp"), ("iowa", "mf"), ("iowa", "ff"), ("tu", "ff")]}
ziele = {}
for inst in ("trumpet", "trombone"):
    for q, st in sorted(BEZUG):
        zs = [z for z in aufn if z["quelle"] == q and z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st]
        ziele[(inst, q, st)] = profil(zs)


def modellprofil(fall, inst, st):
    return profil([z for z in faelle[fall] if z["instrument"] == inst and z["fenster"] == "eigen" and z["staerke"] == st])


def fehler(fall_je_staerke, inst, quelle):
    d = []
    for (i, q, st), ziel in ziele.items():
        if i != inst or q != quelle:
            continue
        d.append(modellprofil(fall_je_staerke[st], inst, st) - ziel)
    d = np.concatenate(d)
    return float(np.sqrt(np.mean(d ** 2)))


for inst in ("trumpet", "trombone"):
    print(f"\n## {inst}\n")
    print("U/h im Modell (1/s, Median ueber die Tasten, Fall weiss_0.060): " + ", ".join(
        f"{st} {np.median([float(z['u_durch_h']) for z in strahl if z["fall"] == "weiss_0.060" and z['instrument'] == inst and z['staerke'] == st]):.3g}"
        for st in ("pp", "mf", "ff")) + "; U (m/s): " + ", ".join(f"{st} {np.median([float(z['u']) for z in strahl if z['fall'] == 'weiss_0.060' and z['instrument'] == inst and z['staerke'] == st]):.0f}" for st in ("pp", "mf", "ff")))
    for q in ("iowa", "tu"):
        print(f"\nBezug {q}:")
        for st in ("pp", "mf", "ff"):
            if (inst, q, st) in ziele:
                print(f"  Ziel {st}: " + " ".join(f"{v:6.1f}" for v in ziele[(inst, q, st)]))
        # (c) weiss, ein eps je Instrument
        c = min((f for f in faelle if f.startswith("weiss")), key=lambda f: fehler({s: f for s in ("pp", "mf", "ff")}, inst, q))
        # (a) Strahl, ein Satz je Instrument
        a = min((f for f in faelle if f.startswith("stromu")), key=lambda f: fehler({s: f for s in ("pp", "mf", "ff")}, inst, q))
        # (b) feste Mitte je Staerke frei (Obergrenze der Guete von b)
        # (b) feste Mitte als Kurve ueber der Staerke: Guete und ε gemeinsam, die Mitte je Staerke
        bester = None
        for rest in sorted({f.split("_", 2)[2] for f in faelle if f.startswith("fest")}):
            wahl = {}
            for st in ("pp", "mf", "ff"):
                kand = [f for f in faelle if f.startswith("fest") and f.endswith(rest)]
                if (inst, q, st) in ziele:
                    wahl[st] = min(kand, key=lambda f: float(np.sqrt(np.mean((modellprofil(f, inst, st) - ziele[(inst, q, st)]) ** 2))))
                else:
                    wahl[st] = kand[0]
            e = fehler(wahl, inst, q)
            if bester is None or e < bester[0]:
                bester = (e, wahl)
        b = bester[1]
        # (b') eine feste Mitte fuer alle Staerken
        b1 = min((f for f in faelle if f.startswith("fest")), key=lambda f: fehler({s: f for s in ("pp", "mf", "ff")}, inst, q))
        for name, wahl in (("c weiss", {s: c for s in ("pp", "mf", "ff")}), ("a Mitte nach U", {s: a for s in ("pp", "mf", "ff")}),
                           ("b fest je Staerke", b), ("b' fest, eine Mitte", {s: b1 for s in ("pp", "mf", "ff")})):
            print(f"  {name:20} Fehler {fehler(wahl, inst, q):5.1f} dB  ({', '.join(sorted(set(wahl.values())))})")
            for st in ("pp", "mf", "ff"):
                if (inst, q, st) in ziele:
                    print(f"      {st}: " + " ".join(f"{v:6.1f}" for v in modellprofil(wahl[st], inst, st)))
