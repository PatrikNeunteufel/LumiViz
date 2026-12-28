"""Optionen der Bogenfuehrung gegen BO3 a, an denselben Tasten. S319 (36-7). Aufruf: 2026-12-28_S319_optionen.py <name=kern_arco.tsv> ..."""
import csv
import math
import sys
from pathlib import Path

import numpy as np

R = Path(__file__).resolve().parent / "2026-12-26_S311_ziele_arco.tsv"
OPEN = dict(violin="GDAE", viola="CGDA", cello="CGDA", bass="EADG")


def read(p):
    out = []
    for z in csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"):
        for k in ("lufs_max", "schwerpunkt_hz", *[f"h{i}" for i in range(1, 11)]):
            try:
                z[k] = float(z[k])
            except ValueError:
                z[k] = math.nan
        z["midi"] = int(float(z["midi"]))
        out.append(z)
    return out


sets = {a.split("=")[0]: read(a.split("=")[1]) for a in sys.argv[1:]}
common = set.intersection(*[{(z["instrument"], z["saite"], z["midi"]) for z in s} for s in sets.values()])
rec = read(R)
med = lambda x: float(np.nanmedian(x)) if len(x) else math.nan
print("| Option | Instrument | BO3 Gruppen | H5–H10 pp / mf / ff | Kippen pp→ff | H1–H4 pp / mf / ff | Schwerpunkt pp / mf / ff | LU pp→ff | H5 pp→ff |\n" + "|---" * 9 + "|")
for name, s in sets.items():
    allgood = alln = 0
    for i, strings in OPEN.items():
        hi, lo, sp, good, n = {}, {}, {}, 0, 0
        for st in ("pp", "mf", "ff"):
            for g in strings:
                r = [[z for z in rec if z["instrument"] == i and z["staerke"] == st and z["saite"] == g and z["quelle"] == q] for q in ("iowa", "tinysol", "tunote")]
                r = [x for x in r if len(x) >= 5]
                keys = {z["midi"] for x in r for z in x}
                m = [z for z in s if z["instrument"] == i and z["staerke"] == st and z["saite"] == g and z["midi"] in keys and (i, g, z["midi"]) in common]
                if not m or not r:
                    continue
                off = [med([z[f"h{k}"] for z in m]) - np.mean([med([z[f"h{k}"] for z in x]) for x in r]) for k in range(1, 11)]
                c = med([z["schwerpunkt_hz"] for z in m]) / math.exp(np.mean([math.log(med([z["schwerpunkt_hz"] for z in x])) for x in r]))
                wrong = sum(abs(o) > (3 if k < 4 else 5) for k, o in enumerate(off)) + (max(c, 1 / c) > 1.22)
                good, n = good + (wrong <= 1), n + 1
                hi.setdefault(st, []).append(np.mean(off[4:])), lo.setdefault(st, []).append(np.mean(off[:4])), sp.setdefault(st, []).append(c)
        a = {(z["saite"], z["midi"]): z for z in s if z["instrument"] == i and z["staerke"] == "pp" and (i, z["saite"], z["midi"]) in common}
        b = {(z["saite"], z["midi"]): z for z in s if z["instrument"] == i and z["staerke"] == "ff" and (i, z["saite"], z["midi"]) in common}
        lu = med([b[k]["lufs_max"] - a[k]["lufs_max"] for k in a if k in b]) if a else math.nan
        h5 = med([b[k]["h5"] - a[k]["h5"] for k in a if k in b]) if a else math.nan
        t = lambda d, p=1: " / ".join(f"{np.mean(d[x]):+.{p}f}" if x in d else "-" for x in ("pp", "mf", "ff"))
        allgood, alln = allgood + good, alln + n
        print(f"| {name} | {i} | {good}/{n} | {t(hi)} | {np.mean(hi['ff']) - np.mean(hi['pp']):+.1f} | {t(lo)} | {t(sp, 2)} | {lu:.1f} | {h5:+.1f} |")
    print(f"| **{name}** | alle | **{allgood}/{alln}** | | | | | | |")
