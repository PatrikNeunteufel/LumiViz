"""S317, BO7 a: was der Fingerverlust am gestrichenen Ton aendert, gemessen und gerechnet.

Aufruf: python -X utf8 -B <diese Datei> <Ordner mit <c|v>_<saite>_<fassung>.tsv aus wolf.exe>
Messung (Iowa, arco): gleiche Tonhoehe gegriffen auf der tieferen Saite gegen leer auf der hoeheren. Der Koerper ist bei beiden gleich, der
Unterschied der Teiltonpegel (gegen Teilton 1 bis 4) ist der der Saiten mit Finger. Rechnung: dieselbe Differenz an der Stegkraft.
"""
import csv
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OPEN = {"violin": dict(G=55, D=62, A=69, E=76), "viola": dict(C=48, G=55, D=62, A=69), "cello": dict(C=36, G=43, D=50, A=57), "bass": dict(E=28, A=33, D=38, G=43)}
BANDS = ((5, 8), (9, 13), (14, 20), (21, 30))
rng = np.random.default_rng(1)


def bands(level):
    """Leistung der Teiltoene je Band gegen die Teiltoene 1 bis 4, dB."""
    p = 10 ** (np.asarray(level) / 10)
    low = 10 * np.log10(np.nanmean(p[:4])) if np.isfinite(p[:4]).any() else np.nan
    return np.array([10 * np.log10(np.nanmean(p[a - 1:b])) - low if np.isfinite(p[a - 1:b]).sum() > 2 else np.nan for a, b in BANDS])


rows = [r for r in csv.DictReader(open(HERE / "2026-12-26_S311_ziele_arco.tsv", encoding="utf-8"), delimiter="\t") if r["quelle"] == "iowa"]
columns = [c for c in rows[0] if c.startswith("h") and c[1:].isdigit()]


def levels(r):
    return np.array([float(r[f"h{k}"]) if r.get(f"h{k}") not in (None, "", "nan") else np.nan for k in range(1, 31)])


print("Messung: gegriffen minus leer in dB, Teiltoene " + " | ".join(f"{a}-{b}" for a, b in BANDS))
every = []
for inst, strings in OPEN.items():
    s, found = list(strings), []
    for low, high in zip(s[:-1], s[1:]):
        for dyn in ("pp", "mf", "ff"):
            pick = lambda string: [levels(r) for r in rows if r["instrument"] == inst and r["staerke"] == dyn and r["saite"] == string and int(r["midi"]) == strings[high]]
            found += [bands(a) - bands(b) for a in pick(low) for b in pick(high)]
    found = np.array(found)
    every.append(found)
    print(f"  {inst:7s} " + " | ".join(f"{v:5.1f}" for v in np.nanmedian(found, axis=0)) + f"   ({len(found)} Paare)")
e = np.concatenate(every)
boot = np.nanmedian(e[rng.integers(0, len(e), (2000, len(e)))], axis=1)
print("  alle    " + " | ".join(f"{m:5.1f} [{a:.1f} {b:.1f}]" for m, a, b in zip(np.nanmedian(e, axis=0), *np.nanpercentile(boot, (5, 95), axis=0))))

folder = pathlib.Path(sys.argv[1])
print("\nRechnung: Stegkraft gegriffen minus leer (gleiche Taste), Median der haltenden Kraefte beider Saiten")
SETS = {"c": ("cello", {1: "G", 2: "D"}), "v": ("violin", {1: "D", 2: "A"})}
for tag, (inst, strings) in SETS.items():
    low, high = strings
    key = OPEN[inst][strings[high]]
    for version in ("heute", "mansour", "finger", "voll", "beides"):
        paths = [folder / f"{tag}_{k}_{version}.tsv" for k in (low, high)]
        if not all(p.exists() for p in paths):
            continue
        spectrum = []
        for p in paths:
            r = [q for q in csv.DictReader(open(p), delimiter="\t") if abs(float(q["key"]) - key) < 0.1 and float(q["depth"]) < 0.1 and float(q["one"]) > 0.8]
            spectrum.append(np.median([[float(q[f"p{k}"]) for k in range(1, 31)] for q in r], axis=0) if r else np.full(30, np.nan))
        print(f"  {inst:7s} {version:8s} " + " | ".join(f"{v:5.1f}" for v in bands(spectrum[0]) - bands(spectrum[1])))

print("\nRechnung: Fassung minus heute, alle Tasten einer Saite (ohne die leere), nur haltende Laeufe; dazu die kleinste haltende Kraft")
for path in sorted(folder.glob("*_heute.tsv")):
    base = {(r["key"], r["force"]): r for r in csv.DictReader(open(path), delimiter="\t")}
    for version in ("mansour", "finger", "voll", "beides"):
        other = {(r["key"], r["force"]): r for r in csv.DictReader(open(str(path).replace("heute", version)), delimiter="\t")}
        holds = lambda r: float(r["depth"]) < 0.1 and float(r["one"]) > 0.8
        d = [bands([float(other[k][f"p{n}"]) for n in range(1, 31)]) - bands([float(base[k][f"p{n}"]) for n in range(1, 31)]) for k in base if holds(base[k]) and holds(other[k])]
        first = lambda t: {k: min((float(f) for q, f in t if q == k and holds(t[q, f])), default=np.nan) for k in {q for q, _ in t}}
        a, b = first(base), first(other)
        ratio = [b[k] / a[k] for k in a if np.isfinite(a[k]) and np.isfinite(b[k])]
        if d:
            print(f"  {path.stem[:-6]:5s} {version:8s} " + " | ".join(f"{v:5.1f}" for v in np.nanmedian(d, axis=0)) + f"   ({len(d)} Laeufe)   Kraft x {np.exp(np.mean(np.log(ratio))):.2f}")
