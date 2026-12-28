"""S319 (36-7): Wie viel der Abweichung nach BO3 a haengt an der Frequenz (Abstrahlung des Koerpers) und wie viel an der Staerke (Bogen)?

Je Instrument eine Korrektur ueber der Frequenz, fuer alle Saiten und Staerken dieselbe: Stuetzstellen je halbe Oktave, linear in log f, mit
kleiner Kruemmungsstrafe an die Abweichungen H1 bis H10 aller Gruppen angepasst. Was danach bleibt, kann keine Abstrahlung richten. Die Zahl
ist eine Obergrenze: Anpassung und Pruefung nutzen dieselben Aufnahmen; darunter dieselbe Rechnung mit der jeweils geprueften Saite ausgelassen.

    python 2026-12-28_S319_versatz_je_band.py <name=kern_arco.tsv> ...
"""
import csv
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
OPEN = dict(violin="GDAE", viola="CGDA", cello="CGDA", bass="EADG")


def read(p):
    out = []
    for z in csv.DictReader(open(p, encoding="utf-8"), delimiter="\t"):
        for k in ("schwerpunkt_hz", *[f"h{i}" for i in range(1, 11)]):
            try:
                z[k] = float(z[k])
            except ValueError:
                z[k] = math.nan
        z["midi"] = int(float(z["midi"]))
        out.append(z)
    return out


def med(x):
    x = np.array(x, float)
    return float(np.nanmedian(x)) if np.isfinite(x).any() else math.nan


sets = {a.split("=")[0]: read(a.split("=")[1]) for a in sys.argv[1:]}
common = set.intersection(*[{(z["instrument"], z["saite"], z["midi"]) for z in s} for s in sets.values()])
rec = [z for z in read(HERE / "2026-12-26_S311_ziele_arco.tsv")]


def groups(s, inst):
    g = []
    for st in ("pp", "mf", "ff"):
        for string in OPEN[inst]:
            r = [[z for z in rec if z["instrument"] == inst and z["staerke"] == st and z["saite"] == string and z["quelle"] == q] for q in ("iowa", "tinysol", "tunote")]
            r = [x for x in r if len(x) >= 5]
            keys = {z["midi"] for x in r for z in x}
            m = [z for z in s if z["instrument"] == inst and z["staerke"] == st and z["saite"] == string and z["midi"] in keys and (inst, string, z["midi"]) in common]
            if not m or not r:
                continue
            hz = 440 * 2 ** ((med([z["midi"] for z in m]) - 69) / 12)
            off = np.array([med([z[f"h{k}"] for z in m]) - np.mean([med([z[f"h{k}"] for z in x]) for x in r]) for k in range(1, 11)])
            g.append((st, string, hz * np.arange(1, 11), off))
    return g


def fit(g):
    x = np.log2(np.concatenate([a[2] for a in g]))
    y = np.concatenate([a[3] for a in g])
    ok = np.isfinite(y)
    x, y = x[ok], y[ok]
    knots = np.arange(math.floor(x.min() * 2) / 2, x.max() + 0.5, 0.5)
    rows = np.zeros((len(x), len(knots)))
    p = np.clip((x - knots[0]) / 0.5, 0, len(knots) - 1.001)
    i = p.astype(int)
    rows[np.arange(len(x)), i], rows[np.arange(len(x)), i + 1] = 1 - (p - i), p - i
    bend = np.diff(np.eye(len(knots)), 2, axis=0)
    c = np.linalg.lstsq(np.vstack([rows, bend]), np.concatenate([y, np.zeros(len(bend))]), rcond=None)[0]
    return lambda f: np.interp(np.log2(f), knots, c)


def wrong(off):
    return sum(abs(o) > (3 if k < 4 else 5) for k, o in enumerate(off))


print("Gruppen mit hoechstens einem Teilton ausserhalb (ohne Schwerpunkt); Rest: quadratisches Mittel H1–H10 in dB; Kippen: H5–H10 ff minus pp\n")
print("| Fassung | Instrument | wie gerechnet | mit Korrektur je Band | dieselbe, Saite ausgelassen | Rest vorher | nachher | Kippen | Korrektur bei 0,25 / 0,5 / 1 / 2 / 4 kHz |\n" + "|---" * 9 + "|")
for name, s in sets.items():
    t = np.zeros(4, int)
    for inst in OPEN:
        g = groups(s, inst)
        c = fit(g)
        a = sum(wrong(o) <= 1 for *_, o in g)
        b = sum(wrong(o - c(f)) <= 1 for *_, f, o in g)
        out = {string: fit([x for x in g if x[1] != string]) for string in OPEN[inst]}
        d = sum(wrong(o - out[string](f)) <= 1 for _, string, f, o in g)
        rms = lambda v: math.sqrt(np.nanmean(np.square(v)))
        tilt = np.nanmean([o[4:] for st, *_, o in g if st == "ff"]) - np.nanmean([o[4:] for st, *_, o in g if st == "pp"])
        t += (a, b, d, len(g))
        print(f"| {name} | {inst} | {a}/{len(g)} | {b}/{len(g)} | {d}/{len(g)} | {rms([o for *_, o in g]):.1f} | {rms([o - c(f) for *_, f, o in g]):.1f} | {tilt:+.1f} | "
              + " / ".join(f"{-c(f):+.1f}" for f in (250, 500, 1000, 2000, 4000)) + " |")
    print(f"| **{name}** | alle | **{t[0]}/{t[3]}** | **{t[1]}/{t[3]}** | **{t[2]}/{t[3]}** | | | | |")
