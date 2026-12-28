"""S319 (36-7): Abstrahlung nur oberhalb einer Grenze berichtigen? Klangfarbe (BO3 a) gegen Lautheit ueber den Umfang (BO2 a).

Lautheit geschaetzt: gemessener Wert des Kerns plus Aenderung der K-bewerteten Leistung der Teiltoene 1 bis 30.
Dazu: wie stark schwankt der Pegel der Teiltoene innerhalb eines Bands, beim Kern und bei den Aufnahmen (Spitzen und Taeler des Koerpers)?

    python 2026-12-28_S319_abstrahlung_grenze.py <voll_arco.tsv des Kerns> <kurven.json> [<voll_arco.tsv, gefiltert mit „mitte“, zur Pruefung>]
"""
import csv
import importlib.util
import json
import math
import os
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
args = sys.argv[1:]
sys.argv = ["", "tabelle", args[0], args[1], ""]
src = (HERE / "2026-12-28_S319_abstrahlung_fassungen.py").read_text(encoding="utf-8").split('if sys.argv[1] == "tabelle":')[0]
m = {"__file__": str(HERE / "x.py")}
exec(compile(src, "fassungen", "exec"), m)
OPEN, LOW = m["OPEN"], dict(violin=dict(G=55, D=62, A=69, E=76), viola=dict(C=48, G=55, D=62, A=69), cello=dict(C=36, G=43, D=50, A=57), bass=dict(E=28, A=33, D=38, G=43))


def with_loudness(path):
    z = m["read"](path)
    for a, b in zip(z, csv.DictReader(open(path, encoding="utf-8"), delimiter="\t")):
        a["l"] = float(b["lufs_max"])
    return z


def k_weight(f):
    """shape of ITU-R BS.1770: high shelf of 4 dB around 1.7 kHz, high pass around 38 Hz"""
    s = (f / 1681.97) ** 2
    q = 0.7072
    shelf = ((1.5849 * s - 1) ** 2 + 1.2589 ** 2 / q ** 2 * s) / ((s - 1) ** 2 + s / q ** 2)
    h = (f / 38.135) ** 2
    return shelf * h ** 2 / ((h - 1) ** 2 + h / 0.5003 ** 2)


def apply(z, corr):
    f = z["f0"] * np.arange(1, 31)
    p = 10 ** (z["h"] / 10) * k_weight(f)
    return {**m["moved"](z, corr), "l": z["l"] + 10 * math.log10(np.nansum(p * 10 ** (corr(f) / 10)) / np.nansum(p))}


def range_of(core, inst, st):
    at = {z["midi"]: z["l"] for z in core if z["i"] == inst and z["st"] == st and z["s"] == max((s for s, o in LOW[inst].items() if o <= z["midi"]), key=lambda s: LOW[inst][s])}
    pairs = [abs(at[a] - at[b]) for a in at for b in at if 0 < b - a <= 4]
    return max(at.values()) - min(at.values()), max(pairs), float(np.median(pairs))


core, curves = with_loudness(args[0]), json.load(open(args[1]))
rec = m["read"](HERE / "2026-12-26_S311_ziele_arco.tsv")
sets = [[z for z in rec if z["q"] == q] for q in m["ALL"]]
LIMIT = dict(bass=(22, 12, 4))


def report(name, changed):
    groups = [m["held"](changed, sets, i)[0] for i in OPEN]
    rows, cells = 0, []
    for i in OPEN:
        got = {st: range_of(changed, i, st) for st in ("soft", "mf", "ff")}
        ok = [all(g <= x for g, x in zip(got[st], LIMIT.get(i, (18, 15, 4) if st == "soft" else (15, 12, 3)))) for st in got]
        rows += sum(ok)
        cells.append(f"{got['mf'][0]:.1f} / {got['mf'][1]:.1f}; {got['ff'][0]:.1f} / {got['ff'][1]:.1f} ({sum(ok)})")
    print(f"| {name} | {' / '.join(map(str, groups))} = **{sum(groups)}** | **{rows}** | " + " | ".join(cells) + " |")


print("| Fassung | BO3 a von 48 | BO2 a von 12 | Spanne / groesster Sprung mf; ff (Reihen, die halten): Violine | Viola | Cello | Kontrabass |\n" + "|---" * 7 + "|")
report("heute", core)
if len(args) > 2:
    report("mitte, am Klang gemessen", with_loudness(args[2]))
for v in ("mitte", "frei"):
    for limit in (0, 350, 700, 1000, 1400):
        def corr_of(i):
            base = m["correction"](curves, v, i)
            return lambda f: base(f) * np.clip(np.log2(np.maximum(f, 1.0) / limit) * 2 + 0.5, 0, 1) if limit else base(f)
        c = {i: corr_of(i) for i in OPEN}
        report(f"{v}, ab {limit} Hz", [apply(z, c[z["i"]]) for z in core])

print("\nStreuung des Pegels + 20 lg n der Teiltoene 1-10 im Band, ff, gegen das Mittel ihres Tons und des Bands (dB, Median der Betraege mal 1,48)")
edges = np.array([60, 125, 250, 500, 1000, 2000, 4000])
print("| Instrument | Quelle | " + " | ".join(f"{a}-{b}" for a, b in zip(edges[:-1], edges[1:])) + " |\n" + "|---" * 8 + "|")
for i in OPEN:
    for name, data in (("Kern", core), *zip(m["ALL"], sets)):
        n = [z for z in data if z["i"] == i and z["st"] == "ff"]
        if len(n) < 20:
            continue
        v = np.array([z["h"][:10] + 20 * np.log10(np.arange(1, 11)) for z in n])
        b = np.array([np.digitize(z["f0"] * np.arange(1, 11), edges) - 1 for z in n])
        for _ in range(20):
            v = v - np.nanmedian(v, axis=1)[:, None]
            for q in range(len(edges) - 1):
                if (b == q).sum() > 3:
                    v[b == q] -= np.nanmedian(v[b == q])
        print(f"| {i} | {name} | " + " | ".join(f"{1.48 * np.nanmedian(np.abs(v[b == q])):.1f}" if (b == q).sum() > 15 else "–" for q in range(len(edges) - 1)) + " |")
