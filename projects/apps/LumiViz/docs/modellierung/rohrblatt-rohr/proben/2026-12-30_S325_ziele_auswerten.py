"""S325 (37-1): characteristic values of the reed instruments from the table of ziele_messung and from the TU Berlin features.

    python 2026-12-30_S325_ziele_auswerten.py <table _arco.tsv> <3_Audio_Features.csv> > report.md

Loudness = maximum over 0.4 s (BS.1770); span, largest and median jump as KQ34 a (pairs up to 4 semitones). TU Berlin: sound power of
the held tone over 32 microphones, not weighted by hearing.
"""
import csv
import math
import re
import sys
from collections import defaultdict

import numpy as np

INST = ["clarinet", "soprano", "alto", "tenor", "oboe", "bassoon"]
NAME = dict(zip(INST, ["Klarinette", "Sopransaxophon", "Altsaxophon", "Tenorsaxophon", "Oboe", "Fagott"]))
SPLIT = {"clarinet": 69, "soprano": 72, "alto": 65, "tenor": 60, "oboe": 74, "bassoon": 54}  # first note of the second register
TOP = {"clarinet": 85, "soprano": 200, "alto": 200, "tenor": 200, "oboe": 84, "bassoon": 65}  # third register from here
TU = {"Clarinet modern": "clarinet", "Alto saxophone modern": "alto", "Tenor saxophone modern": "tenor", "Oboe modern": "oboe",
      "Bassoon modern": "bassoon", "Clarinet historical": "clarinet", "Classic oboe historical": "oboe", "Classic bassoon historical": "bassoon"}
SOURCES = ["iowa", "tinysol", "vcsl"]
DYN = ["pp", "mf", "ff", "vl2", "vl3"]


def fl(v, n=1):
    return "–" if v is None or not math.isfinite(v) else f"{v:.{n}f}".replace(".", ",").replace("-", "−")


def fin(x):
    return [v for v in x if isinstance(v, float) and math.isfinite(v)]


def med(x):
    x = fin(x)
    return float(np.median(x)) if x else math.nan


def pct(x, p):
    x = fin(x)
    return float(np.percentile(x, p)) if x else math.nan


rows = []
for z in csv.DictReader(open(sys.argv[1], encoding="utf-8"), delimiter="\t"):
    e = {}
    for k, v in z.items():
        try:
            e[k] = float(v)
        except (TypeError, ValueError):
            e[k] = v
    e["midi"] = int(e["midi"])
    rows.append(e)
files = defaultdict(list)
for z in rows:
    files[z["datei"]].append(z["lufs_max"])
short = [z for z in rows if z["quelle"] == "iowa" and z["lufs_max"] <= np.median(files[z["datei"]]) - 20]
rows = [z for z in rows if z not in short]


def series(src, inst, dyn, variant=None):
    """Iowa's saxophones without vibrato, unless asked otherwise."""
    pick = variant or ("n" if (src == "iowa" and inst in ("soprano", "alto")) or src == "vcsl" else None)
    return [z for z in rows if z["quelle"] == src and z["instrument"] == inst and z["staerke"] == dyn and (pick is None or z["saite"] == pick)]


def per_key(r, field="lufs_max"):
    g = defaultdict(list)
    for z in r:
        if isinstance(z[field], float) and math.isfinite(z[field]):
            g[z["midi"]].append(z[field])
    return {k: float(np.median(v)) for k, v in sorted(g.items())}


def jumps(l):
    t = sorted(l)
    d = [(abs(l[a] - l[b]), a, b) for i, a in enumerate(t) for b in t[i + 1:] if b - a <= 4]
    if len(t) < 6:
        return None
    return max(l.values()) - min(l.values()), max(d), float(np.median([e[0] for e in d])), float(np.polyfit(np.array(t) / 12, [l[k] for k in t], 1)[0]), t


HALF = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11, "h": 11}
tu, unread = defaultdict(lambda: defaultdict(list)), set()
for r in list(csv.reader(open(sys.argv[2], encoding="utf-8")))[2:]:
    if "_et_" in r[0] and r[1] in TU:
        m = re.fullmatch(r"([a-h])(k?)(\d)", r[5])
        if m:
            tu[(r[1], r[4])][12 * (int(m[3]) + 1) + HALF[m[1]] + (1 if m[2] else 0)].append(float(r[6]))
        else:
            unread.add(r[5])

print("# Kennzahlen 37-1 (S325), geschrieben von `2026-12-30_S325_ziele_auswerten.py`\n")
print(f"Weggelassen: {len(short)} Bruchstücke von Iowa (20 LU unter dem Median ihrer Datei). Nicht lesbare Tonnamen der TU: {sorted(unread) or 'keine'}.\n")
print("## 1. Zahl der Töne\n\n| Instrument | Sammlung | Töne je Stärke | Tasten |\n|---|---|---|---|")
for i in INST:
    for s in SOURCES:
        r = [z for z in rows if z["quelle"] == s and z["instrument"] == i]
        if r:
            print(f"| {NAME[i]} | {s} | " + ", ".join(f"{d} {sum(z['staerke'] == d for z in r)}" for d in DYN if any(z["staerke"] == d for z in r))
                  + f" | {min(z['midi'] for z in r)}–{max(z['midi'] for z in r)} |")

print("\n## 2. Lautheit über den Umfang\n\n| Instrument | Sammlung | Stärke | Tasten | Zahl | Spanne | größter Sprung (zwischen) | mittlerer | je Oktave |\n|" + "---|" * 9)
allseries = []
for i in INST:
    for s in SOURCES:
        for d in DYN:
            k = jumps(per_key(series(s, i, d)))
            if k:
                allseries.append((i, s, d, k))
                print(f"| {NAME[i]} | {s} | {d} | {k[4][0]}–{k[4][-1]} | {len(k[4])} | {fl(k[0])} | {fl(k[1][0])} ({k[1][1]}/{k[1][2]}) | {fl(k[2])} | {fl(k[3])} |")
    for name, inst in TU.items():
        if inst == i:
            for d in ("pp", "ff"):
                k = jumps({n: float(np.median(v)) for n, v in tu[(name, d)].items()})
                if k:
                    allseries.append((i, "TU " + ("historisch" if "hist" in name or "Classic" in name else "modern"), d, k))
                    print(f"| {NAME[i]} | {allseries[-1][1]} (dB) | {d} | {k[4][0]}–{k[4][-1]} | {len(k[4])} | {fl(k[0])} | {fl(k[1][0])} ({k[1][1]}/{k[1][2]}) | {fl(k[2])} | {fl(k[3])} |")

print("\n## 3. Dynamik je Taste (Median [10. bis 90. Perzentil])\n\n| Instrument | Sammlung | pp nach mf | mf nach ff | pp nach ff | Tasten |\n|---|---|---|---|---|---|")
dyn = []
for i in INST:
    for s in SOURCES:
        l = {d: per_key(series(s, i, d)) for d in DYN}
        cell = []
        for a, b in (("pp", "mf"), ("mf", "ff"), ("pp", "ff")):
            x = [l[b][k] - l[a][k] for k in l[a] if k in l[b]]
            cell.append(f"{fl(med(x))} [{fl(pct(x, 10))} … {fl(pct(x, 90))}]" if x else "–")
            if x and (a, b) == ("pp", "ff"):
                dyn.append((i, s, med(x)))
        if l["ff"]:
            print(f"| {NAME[i]} | {s} | " + " | ".join(cell) + f" | {len(set(l['pp']) & set(l['ff']))} |")
        if l["vl2"]:
            x = [l["vl3"][k] - l["vl2"][k] for k in l["vl2"] if k in l["vl3"]]
            print(f"| {NAME[i]} | {s} | vl2 nach vl3: {fl(med(x))} [{fl(pct(x, 10))} … {fl(pct(x, 90))}] | – | – | {len(x)} |")
    for name, inst in TU.items():
        if inst == i:
            a, b = tu[(name, "pp")], tu[(name, "ff")]
            x = [float(np.median(b[k]) - np.median(a[k])) for k in a if k in b]
            dyn.append((i, "TU " + name, med(x)))
            print(f"| {NAME[i]} | TU {name} (dB) | – | – | {fl(med(x))} [{fl(pct(x, 10))} … {fl(pct(x, 90))}] | {len(x)} |")

H = (1, 2, 3, 4, 5, 6, 7, 8, 10, 15)


def register(z):
    i = z["instrument"]
    return 1 if z["midi"] < SPLIT[i] else 2 if z["midi"] < TOP[i] else 3


print("\n## 4. Klangfarbe je Register und Stärke (Median über die Tasten, Teiltöne gegen ihre Summe in dB)\n\n| Instrument | Register | Sammlung | Stärke | "
      + " | ".join(f"H{h}" for h in H) + " | Schwerpunkt / f0 | Zahl |\n|" + "---|" * (6 + len(H)))
timbre = {}
for i in INST:
    for reg in (1, 2, 3):
        for s in SOURCES:
            for d in DYN:
                x = [z for z in series(s, i, d) if math.isfinite(z["f0"]) and register(z) == reg]
                if len(x) >= 4:
                    v = [med([z[f"h{h}"] for z in x]) for h in H]
                    c = med([z["schwerpunkt_hz"] / z["f0"] for z in x])
                    timbre[(i, reg, s, d)] = ({z["midi"] for z in x}, x)
                    print(f"| {NAME[i]} | {reg} | {s} | {d} | " + " | ".join(fl(a) for a in v) + f" | {fl(c, 2)} | {len(x)} |")

print("\n## 5. Heller mit der Stärke: ff gegen pp je Taste (dB, Median)\n\n| Instrument | Sammlung | H1 | H2 | H3 | H5 | H8 | H10 | Schwerpunkt ff : pp |\n|" + "---|" * 9)
for i in INST:
    for s in SOURCES:
        a, b = ({z["midi"]: z for z in series(s, i, d) if math.isfinite(z["f0"])} for d in ("pp", "ff"))
        ks = [k for k in a if k in b]
        if ks:
            print(f"| {NAME[i]} | {s} | " + " | ".join(fl(med([b[k][f"h{h}"] - a[k][f"h{h}"] for k in ks])) for h in (1, 2, 3, 5, 8, 10))
                  + f" | {fl(med([b[k]['schwerpunkt_hz'] / a[k]['schwerpunkt_hz'] for k in ks]), 2)} |")

print("\n## 6. Einschwingen (ms, Median [10. bis 90. Perzentil]), nur Töne mit wenigstens 25 dB Abstand vor dem Einsatz\n\n"
      "| Instrument | Sammlung | Stärke | bis 3 dB unter Pegel | Tonhöhe steht | in Perioden | bis 90 ms oder 18 Perioden | Zahl |\n|" + "---|" * 8)
for i in INST:
    for s in SOURCES:
        for d in DYN:
            x = [z for z in series(s, i, d) if math.isfinite(z["ansatz_3db_s"]) and z["ansatz_schwelle_db"] < -25]
            if len(x) >= 5:
                a, b, c = ([1000 * z["ansatz_3db_s"] for z in x], [1000 * z["ansatz_ton_s"] for z in x], [z["ansatz_ton_s"] * z["f0"] for z in x])
                ok = np.mean([math.isfinite(z["ansatz_ton_s"]) and (z["ansatz_ton_s"] <= 0.09 or z["ansatz_ton_s"] * z["f0"] <= 18) for z in x])
                print(f"| {NAME[i]} | {s} | {d} | {fl(med(a), 0)} [{fl(pct(a, 10), 0)} … {fl(pct(a, 90), 0)}] | {fl(med(b), 0)} [{fl(pct(b, 10), 0)} … {fl(pct(b, 90), 0)}]"
                      f" | {fl(med(c), 0)} | {fl(100 * ok, 0)} % | {len(x)} |")

print("\n## 7. Schwankung, Vibrato und Geräusch im gehaltenen Ton (Median)\n\n| Instrument | Sammlung | Stärke | Cent gesamt | Cent 0–2 / 2–8 / 8–20 Hz | dB gesamt | "
      "dB je Band | Vibrato Hz / Cent | Geräusch 0,1–2 / 2–8 / 8–16 kHz | Zahl |\n|" + "---|" * 10)
for i in INST:
    for s in SOURCES:
        for d in DYN:
            for var in (("n", "v") if (s == "iowa" and i in ("soprano", "alto")) or s == "vcsl" else (None,)):
                x = [z for z in series(s, i, d, var) if math.isfinite(z["f0"]) and z["fenster_s"] >= 0.8]
                if len(x) >= 5:
                    m = lambda k, n=1: fl(med([z[k] for z in x]), n)
                    v = [z for z in x if z["vib_cent"] >= 5]
                    vib = f"{fl(med([z['vib_hz'] for z in v]))} / {fl(med([z['vib_cent'] for z in v]), 0)} an {len(v)}" if v else "–"
                    label = d + ("" if var is None else ", ohne Vibrato" if var == "n" else ", mit Vibrato")
                    print(f"| {NAME[i]} | {s} | {label} | {m('sd_cent')} | {m('c_0_2')} / {m('c_2_8')} / {m('c_8_20')} | {m('sd_db')} | {m('d_0_2')} / {m('d_2_8')} / {m('d_8_20')} | {vib} | "
                          f"{m('geraeusch_01_2', 0)} / {m('geraeusch_2_8', 0)} / {m('geraeusch_8_16', 0)} | {len(x)} |")

print("\n## 8. Zwei echte Instrumente gegeneinander (Iowa gegen TinySOL)\n\nJe Register und Stärke der Median über die gemeinsamen Tasten, Betrag; Median [90. Perzentil] über die Gruppen, dB.\n\n| Instrument | "
      + " | ".join(f"H{h}" for h in H[:9]) + " | Schwerpunkt (Verhältnis) | Gruppen |\n|" + "---|" * 12)
groups = []
for i in INST:
    diff = defaultdict(list)
    for (inst, reg, s, d), (keys, x) in timbre.items():
        if inst == i and s == "iowa" and (i, reg, "tinysol", d) in timbre:
            other = {z["midi"]: z for z in timbre[(i, reg, "tinysol", d)][1]}
            ks = [z for z in x if z["midi"] in other]
            if len(ks) >= 4:
                g = {h: med([z[f"h{h}"] - other[z["midi"]][f"h{h}"] for z in ks]) for h in H[:9]}
                g["c"] = med([math.log2(z["schwerpunkt_hz"] / z["f0"] / (other[z["midi"]]["schwerpunkt_hz"] / other[z["midi"]]["f0"])) for z in ks])
                groups.append((i, reg, d, g))
                for h, v in g.items():
                    diff[h].append(abs(v))
    if diff:
        print(f"| {NAME[i]} | " + " | ".join(f"{fl(med(diff[h]))} [{fl(pct(diff[h], 90))}]" for h in H[:9]) + f" | {fl(2 ** med(diff['c']), 2)} [{fl(2 ** pct(diff['c'], 90), 2)}] | {len(diff['c'])} |")

print("\n## 9. Welche Schwelle halten echte Instrumente\n\n**Lautheit** (Spanne / größter / mittlerer Sprung), Reihen, die halten:\n\n| Schwelle | pp | mf | ff | davon nicht (mf, ff) |\n|---|---|---|---|---|")
for sp, gr, mi in ((12, 9, 3), (15, 12, 3), (15, 12, 4), (18, 12, 4), (18, 15, 4), (22, 15, 4)):
    cell, out = [], []
    for d in ("pp", "mf", "ff"):
        x = [(i, s, k) for i, s, dd, k in allseries if dd == d]
        ok = [k[0] <= sp and k[1][0] <= gr and k[2] <= mi for _, _, k in x]
        cell.append(f"{sum(ok)} von {len(x)}")
        if d != "pp":
            out += [f"{NAME[i]} {s} {d}" for (i, s, k), o in zip(x, ok) if not o]
    print(f"| {sp} / {gr} / {mi} | " + " | ".join(cell) + f" | {', '.join(out)} |")
print("\n**Klangfarbe:** Iowa und TinySOL gegen ihre Mitte (halber Abstand), eine Größe darf daneben liegen:\n\n| H1–H4 / H5–H10 / Schwerpunkt | Gruppen, die halten |\n|---|---|")
for lo, hi, c in ((2, 4, 1.15), (3, 5, 1.22), (4, 6, 1.3), (5, 8, 1.4)):
    ok = [sum(abs(v) / 2 > (math.log2(c) if h == "c" else lo if h <= 4 else hi) for h, v in g.items()) <= 1 for *_, g in groups]
    print(f"| {lo} dB / {hi} dB / {fl(c, 2)} | {sum(ok)} von {len(ok)} |")
print("\n**Dynamik pp nach ff** (Median je Reihe): " + ", ".join(f"{NAME[i]} {s} {fl(v)}" for i, s, v in sorted(dyn, key=lambda e: e[2])))


def line_free(l):
    t = np.array(sorted(l))
    y = np.array([l[a] for a in t])
    return dict(zip(t.tolist(), (y - np.polyval(np.polyfit(t / 12, y, 1), t / 12)).tolist()))


def levels(i, s, d):
    if not s.startswith("TU"):
        return per_key(series(s, i, d))
    name = next(n for n, k in TU.items() if k == i and (("hist" in n) == ("hist" in s)))
    return {a: float(np.median(v)) for a, v in tu[(name, d)].items()}


print("\n## 10. Lautheit ohne die Neigung (Abstand von der Ausgleichsgeraden über die Tasten)\n\n| Instrument | Sammlung | Stärke | je Oktave | Spanne | größter Sprung | mittlerer |\n|" + "---|" * 7)
free = []
for i, s, d, k in allseries:
    j = jumps(line_free(levels(i, s, d)))
    free.append((i, s, d, k[3], j))
    print(f"| {NAME[i]} | {s} | {d} | {fl(k[3])} | {fl(j[0])} | {fl(j[1][0])} | {fl(j[2])} |")
print("\nReihen, die halten (ohne historische Instrumente):\n\n| Schwelle | pp | mf | ff | nicht (mf, ff) |\n|---|---|---|---|---|")
for sp, gr, mi in ((12, 9, 3), (15, 12, 3), (15, 13.5, 3), (18, 14, 3), (20, 17, 3.5)):
    cell, out = [], []
    for d in ("pp", "mf", "ff"):
        x = [e for e in free if e[2] == d and "hist" not in e[1]]
        ok = [e[4][0] <= sp and e[4][1][0] <= gr and e[4][2] <= mi for e in x]
        cell.append(f"{sum(ok)} von {len(x)}")
        if d != "pp":
            out += [f"{NAME[e[0]]} {e[1]} {d}" for e, o in zip(x, ok) if not o]
    print(f"| {fl(sp)} / {fl(gr)} / {fl(mi)} | " + " | ".join(cell) + f" | {', '.join(out) or 'keine'} |")

print("\n## 11. Klangfarbe: Gruppen, in denen mehr als eine Größe 3 dB / 5 dB / 1,22 verfehlt (halber Abstand)\n")


def missed(g):
    return {("Schwerpunkt (Oktaven)" if h == "c" else f"H{h}"): v / 2 for h, v in g.items() if abs(v) / 2 > (math.log2(1.22) if h == "c" else 3 if h <= 4 else 5)}


for i, reg, d, g in groups:
    if len(missed(g)) > 1:
        print(f"- {NAME[i]}, Register {reg}, {d}: " + ", ".join(f"{h} {fl(v)}" for h, v in missed(g).items()))
for d in ("pp", "mf", "ff"):
    x = [g for _, _, e, g in groups if e == d]
    print(f"- {d}: {sum(len(missed(g)) <= 1 for g in x)} von {len(x)} Gruppen halten.")

print("\n## 12. Geradzahlige Teiltöne der Klarinette, erstes Register (dB, Median [10. bis 90. Perzentil] über die Tasten)\n\n| Sammlung | Stärke | H2 gegen H3 | H4 gegen H5 |\n|---|---|---|---|")
for s in ("iowa", "tinysol"):
    for d in ("pp", "mf", "ff"):
        x = timbre[("clarinet", 1, s, d)][1]
        print(f"| {s} | {d} | " + " | ".join(f"{fl(med(v))} [{fl(pct(v, 10))} … {fl(pct(v, 90))}]" for v in ([z["h2"] - z["h3"] for z in x], [z["h4"] - z["h5"] for z in x])) + " |")

print("\n## 13. Einschwingen: Anteil der Töne, die 3 dB unter dem Pegel in der Zeit erreichen\n\n| Instrument | Sammlung | Stärke | 90 ms | 120 ms | 150 ms | 300 ms | Zahl |\n|" + "---|" * 8)
for i in INST:
    for s in SOURCES:
        for d in DYN:
            x = [z["ansatz_3db_s"] for z in series(s, i, d) if math.isfinite(z["ansatz_3db_s"]) and z["ansatz_schwelle_db"] < -25]
            if len(x) >= 5:
                print(f"| {NAME[i]} | {s} | {d} | " + " | ".join(f"{100 * np.mean([v <= t for v in x]):.0f} %" for t in (0.09, 0.12, 0.15, 0.3)) + f" | {len(x)} |")
