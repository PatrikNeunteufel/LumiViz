"""36-8d: Pizzicato ff gegen arco ff an Iowa, je Saite und Taste (LU), aus den Tabellen von 36-2."""
import csv
import statistics
from pathlib import Path

HERE = Path(__file__).parent


def read(kind):
    out = {}
    for r in csv.DictReader(open(HERE / f"2026-12-26_S311_ziele_{kind}.tsv", encoding="utf-8"), delimiter="\t"):
        if r["quelle"] == "iowa" and r["staerke"] == "ff":
            out.setdefault((r["instrument"], r["saite"], int(r["midi"])), []).append(float(r["lufs_max"]))
    return {k: statistics.median(v) for k, v in out.items()}


arco, pizz = read("arco"), read("pizz")
for name, strings in (("violin", "GDAE"), ("viola", "CGDA"), ("cello", "CGDA"), ("bass", "EADG")):
    both = sorted((s, m) for (i, s, m) in pizz if i == name and (i, s, m) in arco)
    diff = {k: pizz[(name, *k)] - arco[(name, *k)] for k in both}
    if not diff:
        print(name, "keine gemeinsamen Tasten")
        continue
    print(f"{name}: {len(diff)} Tasten, Median {statistics.median(diff.values()):.1f} LU")
    for s in strings:
        v = {m: d for (x, m), d in diff.items() if x == s}
        if v:
            low, high = [d for m, d in v.items() if m <= min(v) + 6], [d for m, d in v.items() if m > min(v) + 12]
            print(f"  {s}: Tasten {min(v)} bis {max(v)}, Median {statistics.median(v.values()):.1f}, untere sieben {statistics.median(low):.1f}"
                  + (f", ueber der Oktave {statistics.median(high):.1f}" if high else ""))
