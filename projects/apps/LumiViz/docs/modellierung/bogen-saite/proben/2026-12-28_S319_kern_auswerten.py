"""S319 (36-7): der Kern `bowedString` gegen die Zielgroessen aus 36-2 (BO2 a bis BO4 a), mit derselben Messkette wie die Aufnahmen.

    LUMIVIZ_36_7_MEASUREMENT=<ordner>  (Testfall „36-7 bowedString: measurement case“)  schreibt WAV und <ordner>/list.tsv
    ziele_messung <ordner>/list.tsv <ordner>/kern 11                                      (2026-12-26_S311_ziele_messung.cpp)
    python 2026-12-28_S319_kern_auswerten.py <ordner>/kern_arco.tsv > bericht.md

Staerken im Messfall: pp = leiseste, die der Bogen spielt, soft = Stufe -18 dB, mf = -9 dB, ff = 0 dB.
"""
import csv
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
INST = ("violin", "viola", "cello", "bass")
NAME = dict(violin="Violine", viola="Viola", cello="Cello", bass="Kontrabass")
OPEN = dict(violin=dict(G=55, D=62, A=69, E=76), viola=dict(C=48, G=55, D=62, A=69), cello=dict(C=36, G=43, D=50, A=57), bass=dict(E=28, A=33, D=38, G=43))
LIMIT = dict(bass=(22, 12, 4))  # BO2 a: Spanne, groesster, mittlerer Sprung
H = [f"h{k}" for k in range(1, 31)]


def read(path):
    rows = []
    for z in csv.DictReader(open(path, encoding="utf-8"), delimiter="\t"):
        for k, v in z.items():
            try:
                z[k] = float(v)
            except (TypeError, ValueError):
                pass
        z["midi"] = int(z["midi"])
        rows.append(z)
    return rows


def med(x):
    x = [v for v in x if isinstance(v, float) and math.isfinite(v)]
    return float(np.median(x)) if x else math.nan


def f(v, n=1):
    return "–" if not math.isfinite(v) else f"{v:.{n}f}".replace(".", ",").replace("-", "−")


def first_string(inst, midi):
    return max((s for s, o in OPEN[inst].items() if o <= midi), key=lambda s: OPEN[inst][s])


core = read(sys.argv[1])
recorded = [z for z in read(HERE / "2026-12-26_S311_ziele_arco.tsv") if z["staerke"] in ("pp", "mf", "ff")]

print("## Lautheit ueber den Umfang (BO2 a)\n\n| Instrument | Staerke | Spanne | groesster Sprung | mittlerer | Schwelle | haelt | groesster zwischen |\n|---|---|---|---|---|---|---|---|")
for i in INST:
    for st in ("soft", "mf", "ff"):
        at = {z["midi"]: z["lufs_max"] for z in core if z["instrument"] == i and z["staerke"] == st and z["saite"] == first_string(i, z["midi"])}
        if not at:
            continue
        pairs = [(abs(at[a] - at[b]), a, b) for a in at for b in at if 0 < b - a <= 4] or [(math.nan, 0, 0)]
        got = (max(at.values()) - min(at.values()), max(pairs)[0], float(np.median([p[0] for p in pairs])))
        lim = LIMIT.get(i, (18, 15, 4) if st == "soft" else (15, 12, 3))
        ok = all(g <= x for g, x in zip(got, lim))
        print(f"| {NAME[i]} | {st} | {f(got[0])} | {f(got[1])} | {f(got[2])} | {lim[0]} / {lim[1]} / {lim[2]} | {'ja' if ok else '**nein**'} | {max(pairs)[1]} / {max(pairs)[2]} |")

print("\n## Dynamik pp nach ff (BO3-1 a: 14 bis 27 LU, Ziel rund 20) und Klangfarbe von pp nach ff\n")
print("| Instrument | LU Median (10 % – 90 %) | H5 | H10 | Schwerpunkt ff : pp | Aufnahmen: LU, H5, H10, Schwerpunkt je Sammlung |\n|---|---|---|---|---|---|")


def change(rows):
    a = {(z["saite"], z["midi"]): z for z in rows if z["staerke"] == "pp"}
    b = {(z["saite"], z["midi"]): z for z in rows if z["staerke"] == "ff"}
    k = [x for x in a if x in b]
    return [np.array([g(a[x], b[x]) for x in k]) for g in (lambda p, q: q["lufs_max"] - p["lufs_max"], lambda p, q: q["h5"] - p["h5"], lambda p, q: q["h10"] - p["h10"],
                                                          lambda p, q: q["schwerpunkt_hz"] / p["schwerpunkt_hz"])]


for i in INST:
    c = change([z for z in core if z["instrument"] == i])
    if not len(c[0]):
        continue
    ref = []
    for q in ("iowa", "tinysol", "tunote"):
        r = change([z for z in recorded if z["instrument"] == i and z["quelle"] == q])
        if len(r[0]):
            ref.append(" / ".join(f(np.nanmedian(x), 2 if n == 3 else 1) for n, x in enumerate(r)))
    print(f"| {NAME[i]} | {f(np.nanmedian(c[0]))} ({f(np.nanpercentile(c[0], 10))} – {f(np.nanpercentile(c[0], 90))}) | {f(np.nanmedian(c[1]))} | {f(np.nanmedian(c[2]))} | {f(np.nanmedian(c[3]), 2)} | {'; '.join(ref)} |")

print("\n## Teiltoene je Saite und Staerke gegen die Mitte der Sammlungen (BO3 a: H1–H4 3 dB, H5–H10 5 dB, Schwerpunkt Faktor 1,22; einer darf daneben liegen)\n")
print("| Instrument | Staerke | Saite | " + " | ".join(f"H{k}" for k in range(1, 11)) + " | Schwerpunkt | daneben | haelt |\n" + "|---" * 16 + "|")
good = total = 0
sums = {}
for i in INST:
    for st in ("pp", "mf", "ff"):
        for s in OPEN[i]:
            # nur Tasten bis zur Oktave ueber der leeren Saite, wie sie die Aufnahmen tragen
            mine = [z for z in core if z["instrument"] == i and z["staerke"] == st and z["saite"] == s]
            sets = [[z for z in recorded if z["instrument"] == i and z["staerke"] == st and z["saite"] == s and z["quelle"] == q] for q in ("iowa", "tinysol", "tunote")]
            sets = [x for x in sets if len(x) >= 5]
            keys = {z["midi"] for x in sets for z in x}
            mine = [z for z in mine if z["midi"] in keys]
            if not mine or not sets:
                continue
            off = [med([z[h] for z in mine]) - float(np.mean([med([z[h] for z in x]) for x in sets])) for h in H[:10]]
            sp = med([z["schwerpunkt_hz"] for z in mine]) / math.exp(np.mean([math.log(med([z["schwerpunkt_hz"] for z in x])) for x in sets]))
            wrong = sum(abs(o) > (3 if k < 4 else 5) for k, o in enumerate(off)) + (max(sp, 1 / sp) > 1.22)
            good, total = good + (wrong <= 1), total + 1
            sums.setdefault((i, st), []).append(off + [sp])
            print(f"| {NAME[i]} | {st} | {s} | " + " | ".join(f"**{f(o)}**" if abs(o) > (3 if k < 4 else 5) else f(o) for k, o in enumerate(off)) + f" | {f(sp, 2)} | {wrong} | {'ja' if wrong <= 1 else 'nein'} |")
print(f"\n{good} von {total} Gruppen halten BO3 a. Echte Paare: 93 % von 72.")
print("\nMittel je Instrument und Staerke:\n\n| Instrument | Staerke | H1–H4 | H5–H10 | Schwerpunkt |\n|---|---|---|---|---|")
for (i, st), v in sums.items():
    m = np.mean(v, axis=0)
    print(f"| {NAME[i]} | {st} | {f(m[:4].mean())} | {f(m[4:10].mean())} | {f(m[10], 2)} |")

print("\n## Ansatz (BO4 a: die Tonhoehe steht nach 90 ms oder 18 Perioden an 85 % der Toene)\n\n| Instrument | pp | soft | mf | ff | Median mf in ms |\n|---|---|---|---|---|---|")
for i in INST:
    cells, median = [], math.nan
    for st in ("pp", "soft", "mf", "ff"):
        x = [(z["ansatz_ton_s"], 440 * 2 ** ((z["midi"] - 69) / 12)) for z in core if z["instrument"] == i and z["staerke"] == st]
        if not x:
            continue
        ok = [isinstance(t, float) and 0 <= t <= max(0.09, 18 / hz) for t, hz in x]
        cells.append(f"{100 * np.mean(ok):.0f} %")
        if st == "mf":
            median = 1000 * med([t for t, _ in x])
    if cells:
        print(f"| {NAME[i]} | " + " | ".join(cells) + f" | {f(median, 0)} |")

print("\n## Schwankung im gehaltenen Ton (0,8 bis 1,25 mal der Median der Aufnahmen ohne Vibrato)\n\n| Instrument | Staerke | Cent Kern | Cent Aufnahme | Verhaeltnis | dB Kern | dB Aufnahme | Verhaeltnis | Geraeusch Kern | Geraeusch Aufnahme |\n|---|---|---|---|---|---|---|---|---|---|")
for i in INST:
    for st in ("pp", "mf", "ff"):
        c = [z for z in core if z["instrument"] == i and z["staerke"] == st and z["midi"] not in OPEN[i].values()]
        r = [[z for z in recorded if z["instrument"] == i and z["staerke"] == st and z["quelle"] == q] for q in ("iowa", "tunote")]
        r = [x for x in r if x]
        if not c or not r:
            continue
        a = [med([z[k] for z in c]) for k in ("sd_cent", "sd_db")]
        b = [float(np.mean([med([z[k] for z in x]) for x in r])) for k in ("sd_cent", "sd_db")]
        n = ["geraeusch_01_2", "geraeusch_2_8", "geraeusch_8_16"]
        print(f"| {NAME[i]} | {st} | {f(a[0])} | {f(b[0])} | {f(a[0] / b[0], 2)} | {f(a[1])} | {f(b[1])} | {f(a[1] / b[1], 2)} | " + " / ".join(f(med([z[k] for z in c]), 0) for k in n) + " | "
              + " / ".join(f(float(np.mean([med([z[k] for z in x]) for x in r])), 0) for k in n) + " |")
