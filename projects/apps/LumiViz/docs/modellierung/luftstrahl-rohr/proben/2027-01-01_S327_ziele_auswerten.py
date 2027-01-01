"""S327 (38-1): characteristic values of the air jet instruments, after ../../rohrblatt-rohr/proben/2026-12-30_S325_ziele_auswerten.py.

    python 2027-01-01_S327_ziele_auswerten.py <table _arco.tsv> <atem.tsv> <3_Audio_Features.csv> > report.md

table: ziele_messung, atem: `atem aufnahmen` (S326), both on the list of 2027-01-01_S327_ziele_liste.py. Loudness = maximum over 0.4 s
(BS.1770); jumps between pairs up to 4 semitones (KQ34 a). TU Berlin: sound power of the held tone, not weighted by hearing. The shakuhachi
(UNSW, no licence) is not part of the output unless a fourth argument is given: its values stay local.
"""
import csv
import math
import re
import sys
from collections import defaultdict

import numpy as np

DYN = ["pp", "mf", "ff", "x"]
SERIES = [("flute", "iowa", "n"), ("flute", "iowa", "v"), ("flute", "tinysol", "-"), ("altoflute", "iowa", "-"), ("recorder", "vcsl", "n"), ("recorder", "vcsl", "v"),
          ("organ8", "vcsl", "-"), ("organq", "vcsl", "-")]
NAME = {"flute": "Querflöte", "altoflute": "Altflöte", "recorder": "Altblockflöte", "organ8": "Renaissance-Orgel 8′", "organq": "Pfeifenorgel leise"}
SRC = {("iowa", "n"): "Iowa ohne Vibrato", ("iowa", "v"): "Iowa mit Vibrato", ("iowa", "-"): "Iowa", ("tinysol", "-"): "TinySOL", ("vcsl", "n"): "VCSL ohne Vibrato",
       ("vcsl", "v"): "VCSL mit Vibrato", ("vcsl", "-"): "VCSL"}
SPLIT = {"flute": (74, 86), "altoflute": (67, 79), "recorder": (80, 200), "organ8": (48, 72), "organq": (48, 72)}  # first key of the second and third register (organs: thirds)
TU = {"Transverse flute modern": "modern", "Keyed flute historical": "Klappenflöte", "Baroque traverse flute historical": "Traversflöte"}
H = (1, 2, 3, 4, 5, 6, 8)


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


def mid(x, n=1):
    return f"{fl(med(x), n)} [{fl(pct(x, 10), n)} … {fl(pct(x, 90), n)}]"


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


def pick(s, d=None):
    return [z for z in rows if (z["instrument"], z["quelle"], z["saite"]) == s and d in (None, z["staerke"])]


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


def line_free(l):
    t = np.array(sorted(l))
    y = np.array([l[a] for a in t])
    return dict(zip(t.tolist(), (y - np.polyval(np.polyfit(t / 12, y, 1), t / 12)).tolist()))


def label(s):
    return f"{NAME[s[0]]} | {SRC[s[1:]]}"


def register(z):
    a, b = SPLIT[z["instrument"]]
    return 1 if z["midi"] < a else 2 if z["midi"] < b else 3


HALF = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11, "h": 11}
tu = defaultdict(lambda: defaultdict(list))
for r in list(csv.reader(open(sys.argv[3], encoding="utf-8")))[2:]:
    if "_et_" in r[0] and r[1] in TU:
        m = re.fullmatch(r"([a-h])(k?)(\d)", r[5])
        tu[(r[1], r[4])][12 * (int(m[3]) + 1) + HALF[m[1]] + (1 if m[2] else 0)].append(float(r[6]))

print("# Kennzahlen 38-1 (S327), geschrieben von `2027-01-01_S327_ziele_auswerten.py`\n")
low = sorted((max(v for v in (z["h1"], z["h3"], z["h5"]) if math.isfinite(v)), z["datei"], z["midi"]) for z in rows if isinstance(z["h1"], float) and math.isfinite(z["h1"]) and z["instrument"] != "shakuhachi")
print(f"Oktavprobe: stärkster ungerader Teilton (H1, H3, H5) gegen den ganzen Ton, die fünf kleinsten von {len(low)}: " + ", ".join(f"{fl(a)} dB ({b} {k})" for a, b, k in low[:5]) + ".\n")
print("## 1. Zahl der Töne\n\n| Instrument | Sammlung | Töne je Stärke | Tasten | Tonhöhe gegen 440 Hz (Cent) |\n|---|---|---|---|---|")
for s in SERIES:
    r = pick(s)
    print(f"| {label(s)} | " + ", ".join(f"{d} {sum(z['staerke'] == d for z in r)}" for d in DYN if any(z["staerke"] == d for z in r)) + f" | {min(z['midi'] for z in r)}–{max(z['midi'] for z in r)} | "
          + "; ".join(f"{d} {mid([z['cent'] for z in r if z['staerke'] == d], 0)}" for d in DYN if any(z["staerke"] == d for z in r)) + " |")

print("\n## 2. Lautheit über den Umfang\n\nZuerst wie gemessen, dann ohne die Neigung (Abstand von der Ausgleichsgeraden).\n\n"
      "| Instrument | Sammlung | Stärke | Tasten | Zahl | Spanne | größter Sprung (zwischen) | mittlerer | je Oktave | ohne Neigung: Spanne | größter | mittlerer |\n|" + "---|" * 12)
free, raw = [], []
levels = {(label(s), d): per_key(pick(s, d)) for s in SERIES for d in DYN}
levels |= {(f"Querflöte | TU {TU[n]} (dB)", d): {k: float(np.median(v)) for k, v in tu[(n, d)].items()} for n in TU for d in ("pp", "ff")}
for (n, d), l in levels.items():
    k = jumps(l)
    if k:
        j = jumps(line_free(l))
        raw.append((n, d, k)), free.append((n, d, j))
        print(f"| {n} | {d} | {k[4][0]}–{k[4][-1]} | {len(k[4])} | {fl(k[0])} | {fl(k[1][0])} ({k[1][1]}/{k[1][2]}) | {fl(k[2])} | {fl(k[3])} | {fl(j[0])} | {fl(j[1][0])} | {fl(j[2])} |")

print("\n## 3. Dynamik je Taste (Median [10. bis 90. Perzentil])\n\n| Instrument | Sammlung | pp nach mf | mf nach ff | pp nach ff | Tasten | pp nach ff je Register |\n|" + "---|" * 7)
for n in dict.fromkeys(k[0] for k in levels):
    l = {d: levels.get((n, d), {}) for d in ("pp", "mf", "ff")}
    if l["pp"] and l["ff"]:
        cell = []
        for a, b in (("pp", "mf"), ("mf", "ff"), ("pp", "ff")):
            x = [l[b][k] - l[a][k] for k in l[a] if k in l[b]]
            cell.append(mid(x) if x else "–")
        a, b = SPLIT["altoflute" if n.startswith("Altfl") else "flute"]
        reg = [med([l["ff"][k] - l["pp"][k] for k in l["pp"] if k in l["ff"] and p <= k < q]) for p, q in ((0, a), (a, b), (b, 200))]
        print(f"| {n} | " + " | ".join(cell) + f" | {len(set(l['pp']) & set(l['ff']))} | " + " / ".join(fl(v) for v in reg) + " |")

print("\n## 4. Klangfarbe je Register und Stärke (Median über die Tasten, Teiltöne gegen ihre Summe in dB)\n\n| Instrument | Sammlung | Register | Stärke | " + " | ".join(f"H{h}" for h in H)
      + " | Schwerpunkt / f0 | Zahl |\n|" + "---|" * (6 + len(H)))
timbre = {}
for s in SERIES:
    for reg in (1, 2, 3):
        for d in DYN:
            x = [z for z in pick(s, d) if math.isfinite(z["f0"]) and register(z) == reg]
            if len(x) >= 4:
                timbre[(s, reg, d)] = {z["midi"]: z for z in x}
                print(f"| {label(s)} | {reg} | {d} | " + " | ".join(fl(med([z[f"h{h}"] for z in x])) for h in H) + f" | {fl(med([z['schwerpunkt_hz'] / z['f0'] for z in x]), 2)} | {len(x)} |")

print("\n## 5. Heller mit der Stärke: ff gegen pp je Taste (dB, Median)\n\n| Instrument | Sammlung | Register | H1 | H2 | H3 | H4 | H5 | H8 | Schwerpunkt ff : pp | Tasten |\n|" + "---|" * 11)
for s in SERIES:
    for reg in (1, 2, 3):
        a, b = timbre.get((s, reg, "pp")), timbre.get((s, reg, "ff"))
        if a and b:
            ks = [k for k in a if k in b]
            print(f"| {label(s)} | {reg} | " + " | ".join(fl(med([b[k][f"h{h}"] - a[k][f"h{h}"] for k in ks])) for h in (1, 2, 3, 4, 5, 8))
                  + f" | {fl(med([b[k]['schwerpunkt_hz'] / a[k]['schwerpunkt_hz'] for k in ks]), 2)} | {len(ks)} |")

print("\n## 6. Einschwingen (ms, Median [10. bis 90. Perzentil]), nur Töne mit wenigstens 25 dB Abstand vor dem Einsatz\n\n"
      "| Instrument | Sammlung | Stärke | bis 3 dB unter Pegel | Tonhöhe steht | in Perioden | 90 ms | 120 ms | 150 ms | 200 ms | 300 ms | Zahl |\n|" + "---|" * 12)
for s in SERIES:
    for d in DYN:
        x = [z for z in pick(s, d) if math.isfinite(z["f0"]) and math.isfinite(z["ansatz_3db_s"]) and z["ansatz_schwelle_db"] < -25]
        if len(x) >= 5:
            a = [1000 * z["ansatz_3db_s"] for z in x]
            print(f"| {label(s)} | {d} | {mid(a, 0)} | {mid([1000 * z['ansatz_ton_s'] for z in x], 0)} | {fl(med([z['ansatz_ton_s'] * z['f0'] for z in x]), 0)} | "
                  + " | ".join(f"{100 * np.mean([v <= t for v in a]):.0f} %" for t in (90, 120, 150, 200, 300)) + f" | {len(x)} |")

print("\n## 7. Vibrato\n\n| Instrument | Sammlung | Stärke | Töne mit Vibrato | Hz | Cent (Hub) | Pegel 2–8 Hz (dB, wirksam) |\n|" + "---|" * 7)
for s in SERIES:
    for d in DYN:
        x = [z for z in pick(s, d) if math.isfinite(z["f0"]) and z["fenster_s"] >= 0.8]
        v = [z for z in x if z["vib_cent"] >= 5]
        if x:
            print(f"| {label(s)} | {d} | {len(v)} von {len(x)} | " + (f"{mid([z['vib_hz'] for z in v])} | {mid([z['vib_cent'] for z in v], 0)}" if len(v) >= 3 else "– | –") + f" | {fl(med([z['d_2_8'] for z in x]), 2)} |")

print("\n## 8. Schwankung und Geräusch im gehaltenen Ton (Kette von S326: Fenster mit 0,2 s Abstand; Median)\n\nGeräusch je Oktave gegen den ganzen Ton; „–“, wo die Aufnahme es verdeckt.\n\n"
      "| Instrument | Sammlung | Stärke | Cent 0–2 / 2–8 / 8–20 Hz | dB 0–2 / 2–8 / 8–20 Hz | 250 | 500 | 1k | 2k | 4k | 8k | Zahl |\n|" + "---|" * 12)
var = defaultdict(list)
for z in open(sys.argv[2], encoding="utf-8"):
    w = z.rstrip().split("\t")
    if len(w) >= 26:
        d, v = (w[2].split("|") + ["-"])[:2]
        var[(w[1], w[0], v, d)].append((int(w[3]), [math.nan if "nan" in q else float(q) for q in w[4:]]))
for s in SERIES:
    for d in DYN:
        v = var.get((*s, d), [])
        if len(v) >= 5:
            m = lambda i: fl(med([x[i] for _, x in v]), 2 if i > 4 else 1)
            ger = []
            for b in range(1, 7):
                q = [x[8 + b] for _, x in v if not x[1] >= 25 or x[15 + b] >= 6 or math.isnan(x[15 + b])]
                ger.append(fl(med(q), 0) if 3 * len(q) >= len(v) else "–")
            print(f"| {label(s)} | {d} | {m(2)} / {m(3)} / {m(4)} | {m(5)} / {m(6)} / {m(7)} | " + " | ".join(ger) + f" | {len(v)} |")

print("\n## 9. Zwei echte Querflöten gegeneinander (Iowa gegen TinySOL)\n\nMedian über die gemeinsamen Tasten je Register und Stärke, dB (Iowa minus TinySOL).\n\n| Iowa | Register | Stärke | " + " | ".join(f"H{h}" for h in H) + " | Schwerpunkt (Verhältnis) | Tasten |\n|" + "---|" * (5 + len(H)))
groups = []
for (s, reg, d), x in timbre.items():
    o = timbre.get((("flute", "tinysol", "-"), reg, d))
    if s[1] == "iowa" and s[0] == "flute" and o:
        ks = [k for k in x if k in o]
        g = {h: med([x[k][f"h{h}"] - o[k][f"h{h}"] for k in ks]) for h in H}
        g["c"] = med([math.log2(x[k]["schwerpunkt_hz"] / x[k]["f0"] / (o[k]["schwerpunkt_hz"] / o[k]["f0"])) for k in ks])
        groups.append((s, reg, d, g))
        print(f"| {SRC[s[1:]]} | {reg} | {d} | " + " | ".join(fl(g[h]) for h in H) + f" | {fl(2 ** g['c'], 2)} | {len(ks)} |")

print("\n### Oben begrenzt\n\nLautheit ohne Neigung (Spanne / größter / mittlerer Sprung) je oberster Taste, Querflöte und Altflöte:\n\n| Reihe | Stärke | bis 96 (C7) | bis 91 (G6) | bis 88 (E6) |\n|---|---|---|---|---|")
for (n, d), l in levels.items():
    if ("Iowa" in n or "TinySOL" in n or "modern" in n) and len(l) >= 6:
        j = [jumps(line_free({k: v for k, v in l.items() if k <= top})) for top in (96, 91, 88)]
        print(f"| {n.replace(' | ', ' ')} | {d} | " + " | ".join(f"{fl(v[0])} / {fl(v[1][0])} / {fl(v[2])}" for v in j) + " |")

print("\n### Tonhöhe über der Stärke\n\nCent, ff minus pp und mf minus pp an derselben Taste, Median [10. bis 90. Perzentil].\n\n| Instrument | Sammlung | Register | mf minus pp | ff minus pp | Tasten |\n|---|---|---|---|---|---|")
for s in SERIES:
    for reg in (1, 2, 3):
        a, m, b = (timbre.get((s, reg, d), {}) for d in ("pp", "mf", "ff"))
        ks = [k for k in a if k in b and k in m]
        if ks:
            print(f"| {label(s)} | {reg} | {mid([m[k]['cent'] - a[k]['cent'] for k in ks], 0)} | {mid([b[k]['cent'] - a[k]['cent'] for k in ks], 0)} | {len(ks)} |")

print("\n## 10. Welche Schwelle halten echte Instrumente\n\n**Lautheit ohne Neigung** (Spanne / größter / mittlerer Sprung), Reihen, die halten:\n\n| Schwelle | pp | mf | ff | ohne Angabe | nicht (mf, ff, ohne Angabe) |\n|" + "---|" * 6)
for sp, gr, mi in ((12, 9, 3), (15, 12, 3), (15, 13.5, 3), (18, 14, 3), (20, 17, 3.5)):
    cell, out = [], []
    for d in DYN:
        x = [e for e in free if e[1] == d and "Klappen" not in e[0] and "Travers" not in e[0]]
        ok = [e[2][0] <= sp and e[2][1][0] <= gr and e[2][2] <= mi for e in x]
        cell.append(f"{sum(ok)} von {len(x)}")
        if d != "pp":
            out += [f"{e[0].replace(' | ', ' ')} {e[1]}" for e, o in zip(x, ok) if not o]
    print(f"| {fl(sp)} / {fl(gr)} / {fl(mi)} | " + " | ".join(cell) + f" | {', '.join(out) or 'keine'} |")
print("\n**Klangfarbe:** beide Querflöten gegen ihre Mitte (halber Abstand), eine Größe darf daneben liegen:\n\n| H1–H4 / H5–H8 / Schwerpunkt | Gruppen, die halten |\n|---|---|")


def missed(g, lo, hi, c):
    return [h for h, v in g.items() if math.isfinite(v) and abs(v) / 2 > (math.log2(c) if h == "c" else lo if h <= 4 else hi)]


for lo, hi, c in ((2, 4, 1.15), (3, 5, 1.22), (4, 6, 1.3), (5, 8, 1.4)):
    ok = [len(missed(g, lo, hi, c)) <= 1 for *_, g in groups]
    print(f"| {lo} dB / {hi} dB / {fl(c, 2)} | {sum(ok)} von {len(ok)}; nicht: " + (", ".join(f"{SRC[s[1:]]} R{r} {d} ({', '.join(('H' + str(h)) if h != 'c' else 'Schwerpunkt' for h in missed(g, lo, hi, c))})" for (s, r, d, g), o in zip(groups, ok) if not o) or "keine") + " |")

if len(sys.argv) > 4:
    print("\n## Shakuhachi (UNSW), nur lokal\n\n| Datei | Taste | Cent | LUFS | " + " | ".join(f"H{h}" for h in H) + " | Schwerpunkt / f0 | Cent 0–2 / 2–8 | dB 2–8 |\n|" + "---|" * (7 + len(H)))
    for z in rows:
        if z["instrument"] == "shakuhachi":
            print(f"| {z['datei']} | {z['midi']} | {fl(z['cent'], 0)} | {fl(z['lufs_max'])} | " + " | ".join(fl(z[f'h{h}']) for h in H) + f" | {fl(z['schwerpunkt_hz'] / z['f0'], 2)} | {fl(z['c_0_2'])} / {fl(z['c_2_8'])} | {fl(z['d_2_8'], 2)} |")
