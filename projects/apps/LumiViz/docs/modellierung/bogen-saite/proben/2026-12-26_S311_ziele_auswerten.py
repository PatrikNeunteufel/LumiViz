"""S311 (36-2): Kennzahlen aus den Tabellen von `2026-12-26_S311_ziele_messung.cpp`.

    python ziele_auswerten.py <praefix der tabellen> > bericht.md

Lautheit = Maximum ueber 0,4 s (BS.1770) wie im Waechter LP3 a. Spanne, groesster und mittlerer Sprung wie KQ34 a / S207:
Paare bis 4 Halbtoene Abstand, `mittlerer` ist der Median. Je Taste zaehlt die hoechste Saite, die sie spielen kann
(erste Lagen); mehrere Aufnahmen derselben Taste, Saite und Staerke gehen als Median ein.
"""
import csv
import math
import sys
from collections import defaultdict

import numpy as np

P = sys.argv[1]
INST = ["violin", "viola", "cello", "bass"]
NAME = {"violin": "Violine", "viola": "Viola", "cello": "Cello", "bass": "Kontrabass"}
LEER = {"violin": {"E": 76, "A": 69, "D": 62, "G": 55}, "viola": {"A": 69, "D": 62, "G": 55, "C": 48},
        "cello": {"A": 57, "D": 50, "G": 43, "C": 36}, "bass": {"G": 43, "D": 38, "A": 33, "E": 28, "C": 24}}
ST = ["pp", "mp", "mf", "ff"]
QUELLEN = ["iowa", "tinysol", "tunote"]


def lies(name):
    aus = []
    for z in csv.DictReader(open(P + name, encoding="utf-8"), delimiter="\t"):
        e = {}
        for k, v in z.items():
            try:
                e[k] = float(v)
            except (TypeError, ValueError):
                e[k] = v
        e["midi"] = int(e["midi"])
        aus.append(e)
    return aus


def med(x):
    x = [v for v in x if isinstance(v, float) and math.isfinite(v)]
    return float(np.median(x)) if x else math.nan


def q(x, p):
    x = [v for v in x if isinstance(v, float) and math.isfinite(v)]
    return float(np.percentile(x, p)) if x else math.nan


def f(v, n=1):
    return "–" if v is None or not math.isfinite(v) else f"{v:.{n}f}".replace(".", ",").replace("-", "−")


def saite_erste_lage(inst, midi):
    return max((s for s, o in LEER[inst].items() if o <= midi), key=lambda s: LEER[inst][s], default=None)


def je_taste(zeilen, feld, alle_saiten=False):
    """{midi: Median}, an der Saite der ersten Lage."""
    g = defaultdict(list)
    for z in zeilen:
        if (alle_saiten or z["saite"] == saite_erste_lage(z["instrument"], z["midi"])) and isinstance(z[feld], float) and math.isfinite(z[feld]):
            g[z["midi"]].append(z[feld])
    return {k: float(np.median(v)) for k, v in sorted(g.items())}


def kenn(l):
    t = sorted(l)
    d = [(abs(l[a] - l[b]), a, b) for i, a in enumerate(t) for b in t[i + 1:] if b - a <= 4]
    if len(t) < 6:
        return None
    m = max(d)
    x = np.array(t) / 12.0
    return max(l.values()) - min(l.values()), m[0], float(np.median([e[0] for e in d])), float(np.polyfit(x, [l[k] for k in t], 1)[0]), len(t), m[1:], t[0], t[-1]


arco, pizz = lies("_arco.tsv"), lies("_pizz.tsv")


def ohne_bruchstuecke(r, name):
    """Iowa: Stuecke mehr als 20 LU unter dem Median ihrer Datei sind Griffgeraeusche oder Stillereste, keine Toene (S311: die
    Werte haeufen sich bei -23 bis -50 und -200 LU, leise echte Toene liegen hoechstens 14 LU unter den Nachbarn)."""
    g = defaultdict(list)
    for z in r:
        g[z["datei"]].append(z["lufs_max"])
    aus = [z for z in r if z["quelle"] != "iowa" or z["lufs_max"] > np.median(g[z["datei"]]) - 20.0]
    print(f"Weggelassen ({name}): {len(r) - len(aus)} Bruchstuecke von {len(r)} Stuecken.\n")
    return aus


arco, pizz = ohne_bruchstuecke(arco, "gestrichen"), ohne_bruchstuecke(pizz, "gezupft")
teil = lambda r, qu, i, s: [z for z in r if z["quelle"] == qu and z["instrument"] == i and z["staerke"] == s]

print("# Kennzahlen 36-2 (S311), geschrieben von `2026-12-26_S311_ziele_auswerten.py`\n")
print("## 1. Zahl der Toene\n\n| Sammlung | Instrument | arco pp / mp / mf / ff | davon ohne Tonhoehe | pizz pp / mf / ff |\n|---|---|---|---|---|")
for qu in QUELLEN:
    for i in INST:
        a = [z for z in arco if z["quelle"] == qu and z["instrument"] == i]
        if a:
            print(f"| {qu} | {NAME[i]} | " + " / ".join(str(len(teil(arco, qu, i, s))) for s in ST) + f" | {sum(1 for z in a if not math.isfinite(z['f0']))} | "
                  + " / ".join(str(len(teil(pizz, qu, i, s))) for s in ("pp", "mf", "ff")) + " |")

print("\n## 2. Lautheit ueber den Umfang (LU)\n\nSpanne / groesster Sprung / mittlerer Sprung, dazu die Gerade in LU je Oktave.\n")
for titel, r in (("gestrichen", arco), ("gezupft", pizz)):
    print(f"\n**{titel}**\n\n| Sammlung | Instrument | Staerke | Tasten | Zahl | Spanne | groesster (zwischen) | mittlerer | je Oktave |\n|---|---|---|---|---|---|---|---|---|")
    for i in INST:
        for qu in QUELLEN:
            for s in ST:
                k = kenn(je_taste(teil(r, qu, i, s), "lufs_max"))
                if k:
                    print(f"| {qu} | {NAME[i]} | {s} | {k[6]}–{k[7]} | {k[4]} | {f(k[0])} | {f(k[1])} ({k[5][0]}/{k[5][1]}) | {f(k[2])} | {f(k[3])} |")

print("\n## 3. Dynamik: Unterschied je Taste (LU, Median [10. bis 90. Perzentil])\n\n| Sammlung | Instrument | Technik | pp nach mf | mf nach ff | pp nach ff | Tasten |\n|---|---|---|---|---|---|---|")
for titel, r in (("arco", arco), ("pizz", pizz)):
    for i in INST:
        for qu in QUELLEN:
            l = {s: {} for s in ST}
            for s in ST:
                g = defaultdict(list)
                for z in teil(r, qu, i, s):
                    g[(z["saite"], z["midi"])].append(z["lufs_max"])
                l[s] = {k: med(v) for k, v in g.items()}
            if not l["ff"]:
                continue
            z = []
            for a, b in (("pp", "mf"), ("mf", "ff"), ("pp", "ff")):
                d = [l[b][k] - l[a][k] for k in l[a] if k in l[b]]
                z.append(f"{f(med(d))} [{f(q(d, 10))} … {f(q(d, 90))}]")
            print(f"| {qu} | {NAME[i]} | {titel} | " + " | ".join(z) + f" | {len(set(l['pp']) & set(l['ff']))} |")

print("\n## 4. Klangfarbe je Staerke (Median ueber die Tasten)\n\nPegel der Teiltoene gegen ihre Summe in dB; Schwerpunkt als Vielfaches des Grundtons; Steigung in dB je Oktave bis 5 kHz.\n")
for i in INST:
    grenzen = [LEER[i][s] for s in LEER[i]]
    print(f"\n**{NAME[i]}**\n\n| Sammlung | Lage | Staerke | H1 | H2 | H3 | H4 | H5 | H6 | H8 | H10 | H15 | H20 | Schwerpunkt / f0 | Steigung |\n|" + "---|" * 15)
    for qu in QUELLEN:
        a = [z for z in arco if z["quelle"] == qu and z["instrument"] == i and math.isfinite(z["f0"])]
        if not a:
            continue
        for sname, leer in sorted(LEER[i].items(), key=lambda x: x[1]):
            for s in ST:
                x = [z for z in a if z["staerke"] == s and z["saite"] == sname]
                if len(x) >= 4:
                    print(f"| {qu} | {sname} | {s} | " + " | ".join(f(med([z[f'h{k}'] for z in x])) for k in (1, 2, 3, 4, 5, 6, 8, 10, 15, 20))
                          + f" | {f(med([z['schwerpunkt_hz'] / z['f0'] for z in x]))} | {f(med([z['steigung_db_okt'] for z in x]))} |")

print("\n## 5. Heller mit der Staerke: Unterschied ff gegen pp je Taste (dB, Median)\n\n| Sammlung | Instrument | H1 | H2 | H3 | H5 | H10 | Schwerpunkt ff : pp | Steigung ff − pp |\n|---|---|---|---|---|---|---|---|---|")
for i in INST:
    for qu in QUELLEN:
        g = {s: defaultdict(list) for s in ("pp", "ff")}
        for z in arco:
            if z["quelle"] == qu and z["instrument"] == i and z["staerke"] in g and math.isfinite(z["f0"]):
                g[z["staerke"]][(z["saite"], z["midi"])].append(z)
        ks = [k for k in g["pp"] if k in g["ff"]]
        if ks:
            d = lambda feld: med([med([z[feld] for z in g["ff"][k]]) - med([z[feld] for z in g["pp"][k]]) for k in ks])
            v = med([med([z["schwerpunkt_hz"] for z in g["ff"][k]]) / med([z["schwerpunkt_hz"] for z in g["pp"][k]]) for k in ks])
            print(f"| {qu} | {NAME[i]} | " + " | ".join(f(d(f"h{k}")) for k in (1, 2, 3, 5, 10)) + f" | {f(v, 2)} | {f(d('steigung_db_okt'))} |")

print("\n## 6. Ansatz (ms, Median [10. bis 90. Perzentil]) — Einsatz bis 3 dB unter den gehaltenen Pegel, und bis die Tonhoehe steht\n\n| Sammlung | Instrument | Staerke | bis 3 dB | Tonhoehe steht | in Perioden | Zahl |\n|---|---|---|---|---|---|---|")
for i in INST:
    for qu in QUELLEN:
        for s in ST:
            x = [z for z in teil(arco, qu, i, s) if isinstance(z["ansatz_3db_s"], float) and math.isfinite(z["ansatz_3db_s"]) and z["ansatz_schwelle_db"] < -25]
            if len(x) >= 5:
                a, b, c = [1000 * z["ansatz_3db_s"] for z in x], [1000 * z["ansatz_ton_s"] for z in x], [z["ansatz_ton_s"] * z["f0"] for z in x]
                print(f"| {qu} | {NAME[i]} | {s} | {f(med(a), 0)} [{f(q(a, 10), 0)} … {f(q(a, 90), 0)}] | {f(med(b), 0)} [{f(q(b, 10), 0)} … {f(q(b, 90), 0)}] | {f(med(c), 0)} | {len(x)} |")

print("\n## 7. Schwankung, Vibrato, Geraeusch im gehaltenen Ton (Median)\n\nTonhoehe in Cent und Pegel in dB je Band der Schwankung (0–2 / 2–8 / 8–20 Hz); Geraeusch zwischen den Teiltoenen gegen den Ton in dB (0,1–2 / 2–8 / 8–16 kHz).\n")
print("| Sammlung | Instrument | Staerke | Cent gesamt | Cent je Band | dB gesamt | dB je Band | Vibrato Hz / Cent | Geraeusch je Band |\n|---|---|---|---|---|---|---|---|---|")
for i in INST:
    for qu in QUELLEN:
        for s in ST:
            x = [z for z in teil(arco, qu, i, s) if math.isfinite(z["f0"]) and z["fenster_s"] >= 0.8]
            if len(x) >= 5:
                m = lambda k, n=1: f(med([z[k] for z in x]), n)
                v = [z for z in x if z["vib_cent"] >= 5]
                vib = f"{f(med([z['vib_hz'] for z in v]))} / {f(med([z['vib_cent'] for z in v]), 0)} an {len(v)} von {len(x)}"
                print(f"| {qu} | {NAME[i]} | {s} | {m('sd_cent')} | {m('c_0_2')} / {m('c_2_8')} / {m('c_8_20')} | {m('sd_db')} | {m('d_0_2')} / {m('d_2_8')} / {m('d_8_20')} | {vib} | "
                      f"{m('geraeusch_01_2', 0)} / {m('geraeusch_2_8', 0)} / {m('geraeusch_8_16', 0)} |")

print("\n## 8. Pizzicato: Abklingen je Saite (Iowa, T60 in s, Median [10. bis 90. Perzentil] ueber Tasten und Staerken)\n\n| Instrument | Saite | leere Saite bis +4 | +5 bis +12 | ueber +12 | H1 (alle) | H2 | H3 | H5 | B an der leeren Saite bis +2 (10⁻⁶) |\n|" + "---|" * 10)
for i in INST:
    for sname, leer in sorted(LEER[i].items(), key=lambda x: x[1]):
        x = [z for z in pizz if z["instrument"] == i and z["saite"] == sname]
        if len(x) < 5:
            continue
        w = lambda a, b: (lambda v: f"{f(med(v), 2)} [{f(q(v, 10), 2)} … {f(q(v, 90), 2)}]")([z["t60_breit"] for z in x if a <= z["midi"] - leer <= b])
        b = [z["b"] / 2 ** ((z["midi"] - leer) / 6) for z in x if 0 <= z["midi"] - leer <= 2 and math.isfinite(z["b"]) and z["b_fehler"] < 0.3 * abs(z["b"]) and 0 < z["b"] < 2000]
        print(f"| {NAME[i]} | {sname} | {w(0, 4)} | {w(5, 12)} | {w(13, 40)} | " + " | ".join(f(med([z[f't_frueh{k}'] for z in x]), 2) for k in (1, 2, 3, 5)) + f" | {f(med(b), 0)} ({len(b)}) |")

print("\n## 9. Arco gegen Pizzicato (Iowa, LU, Median je Taste, Saite, Staerke)\n\n| Instrument | pp | mf | ff |\n|---|---|---|---|")
for i in INST:
    z9 = []
    for s in ("pp", "mf", "ff"):
        a, b = defaultdict(list), defaultdict(list)
        for z in teil(arco, "iowa", i, s):
            a[(z["saite"], z["midi"])].append(z["lufs_max"])
        for z in teil(pizz, "iowa", i, s):
            b[(z["saite"], z["midi"])].append(z["lufs_max"])
        d = [med(b[k]) - med(a[k]) for k in a if k in b]
        z9.append(f"{f(med(d))} ({len(d)})")
    print(f"| {NAME[i]} | " + " | ".join(z9) + " |")

print("\n## 10. Dieselbe Taste auf verschiedenen Saiten (arco, Unterschied hoechste gegen tiefste Lautheit in LU, Median [90. Perzentil])\n\n| Sammlung | Instrument | Unterschied | Tasten x Staerken |\n|---|---|---|---|")
for i in INST:
    for qu in QUELLEN:
        g = defaultdict(lambda: defaultdict(list))
        for z in arco:
            if z["quelle"] == qu and z["instrument"] == i:
                g[(z["staerke"], z["midi"])][z["saite"]].append(z["lufs_max"])
        d = [max(m) - min(m) for v in g.values() if len(v) >= 2 for m in [[med(x) for x in v.values()]]]
        if d:
            print(f"| {qu} | {NAME[i]} | {f(med(d))} [{f(q(d, 90))}] | {len(d)} |")

print("\n## 11. Iowa: Aussteuerung der Dateien\n\nSchritt der Lautheit zwischen benachbarten Halbtoenen derselben Saite und Staerke: innerhalb einer Datei gegen ueber eine Dateigrenze (Betrag, LU, Median [90. Perzentil]).\n\n| Instrument | Technik | in der Datei | ueber die Grenze |\n|---|---|---|---|")
for i in INST:
    for titel, r in (("arco", arco), ("pizz", pizz)):
        g = defaultdict(list)
        for z in r:
            if z["quelle"] == "iowa" and z["instrument"] == i:
                g[(z["staerke"], z["saite"], z["midi"])].append(z)
        innen, grenze = [], []
        for (s, sa, m), v in g.items():
            for y in g.get((s, sa, m + 1), []):
                for z in v:
                    (innen if y["datei"] == z["datei"] else grenze).append(abs(y["lufs_max"] - z["lufs_max"]))
        print(f"| {NAME[i]} | {titel} | {f(med(innen))} [{f(q(innen, 90))}] ({len(innen)}) | {f(med(grenze))} [{f(q(grenze, 90))}] ({len(grenze)}) |")

print("\n## 12. Wie weit liegen zwei echte Instrumente auseinander\n\nJe Saite und Staerke (pp, mf, ff) der Median ueber die gemeinsamen Tasten, Betrag des Unterschieds zweier Sammlungen; darunter je Taste. Median [90. Perzentil], dB.\n")
print("| Vergleich | H1 | H2 | H3 | H4 | H5 | H6 | H8 | H10 | Schwerpunkt (Verhaeltnis) | Steigung |\n|" + "---|" * 11)
for i in INST:
    paare = [("iowa", "tinysol")] + ([("iowa", "tunote"), ("tinysol", "tunote")] if i == "violin" else [])
    for a, b in paare:
        g = defaultdict(list)
        for z in arco:
            if z["instrument"] == i and z["quelle"] in (a, b) and math.isfinite(z["f0"]):
                g[(z["quelle"], z["staerke"], z["saite"], z["midi"])].append(z)
        je, sa = defaultdict(list), defaultdict(lambda: defaultdict(list))
        for (qu, s, st, m), v in g.items():
            if qu == a and (b, s, st, m) in g:
                w = g[(b, s, st, m)]
                for k in ["h%d" % n for n in (1, 2, 3, 4, 5, 6, 8, 10)] + ["steigung_db_okt"]:
                    d = med([z[k] for z in v]) - med([z[k] for z in w])
                    je[k].append(abs(d)), sa[(s, st)][k].append(d)
                d = math.log2(med([z["schwerpunkt_hz"] for z in v]) / med([z["schwerpunkt_hz"] for z in w]))
                je["sp"].append(abs(d)), sa[(s, st)]["sp"].append(d)
        for titel, hol in (("je Saite", lambda k: [abs(med(x[k])) for x in sa.values() if len(x[k]) >= 4]), ("je Taste", lambda k: je[k])):
            z = [f"{f(med(hol(k)))} [{f(q(hol(k), 90))}]" for k in ["h%d" % n for n in (1, 2, 3, 4, 5, 6, 8, 10)]]
            z.append(f"{f(2 ** med(hol('sp')), 2)} [{f(2 ** q(hol('sp'), 90), 2)}]")
            z.append(f"{f(med(hol('steigung_db_okt')))} [{f(q(hol('steigung_db_okt'), 90))}]")
            print(f"| {NAME[i]} {a} / {b}, {titel} | " + " | ".join(z) + " |")

print("\n## 13. Wie viele echte Reihen halten eine Schwelle der Lautheit\n\nReihe = Sammlung x Instrument x Staerke, Technik getrennt.\n\n| Schwelle Spanne / groesster / mittlerer | arco ohne Kontrabass | arco Kontrabass | pizz |\n|---|---|---|---|")
for sp, gr, mi in ((15, 12, 3), (15, 12, 4), (18, 12, 4), (18, 15, 4), (20, 15, 4), (22, 12, 4), (22, 17, 4), (24, 20, 4)):
    z13 = []
    for r, wahl in ((arco, INST[:3]), (arco, INST[3:]), (pizz, INST)):
        ks = [k for i in wahl for qu in QUELLEN for s in ST for k in [kenn(je_taste(teil(r, qu, i, s), "lufs_max"))] if k]
        z13.append(f"{sum(k[0] <= sp and k[1] <= gr and k[2] <= mi for k in ks)} von {len(ks)}")
    print(f"| {sp} / {gr} / {mi} | " + " | ".join(z13) + " |")
