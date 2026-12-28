"""36-8c: tasto, ponticello and mute at the core `bowedString`, against ordinary, and the cello against six cellists (BO33 a).

python -X utf8 2026-12-28_S321_stelle_kern.py <folder of LUMIVIZ_36_8C_MEASUREMENT> <2026-12-28_S321_cello_klang.tsv>

Reads the WAVs (through the body, mono of both listening points) and gives loudness (weight as in cello_klang) and bands against the
ordinary place, open. For the cello also the difference to the recordings: open strings, the level whose bow speed is that of the
recordings (0.2 m/s).
"""
import csv, sys
from pathlib import Path
import numpy as np
from scipy.io import wavfile

BANDS = [(500, 1000), (1000, 2000), (2000, 4000), (4000, 8000)]
NAMES = ["loud", "h1", "h2-4", "0.5-1k", "1-2k", "2-4k", "4-8k"]


def bands(path, hz):
    fs, x = wavfile.read(path)
    x = x.mean(axis=1) if x.ndim > 1 else x
    x = x[int(0.6 * fs): int(1.9 * fs)].astype(float)
    p = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2 / len(x) ** 2
    f = np.fft.rfftfreq(len(x), 1 / fs)
    b = lambda lo, hi: p[(f >= lo) & (f < hi)].sum() + 1e-20
    loud = b(40, 1500) + 10 ** 0.4 * b(1500, 16000)
    return 10 * np.log10([loud, b(0.7 * hz, 1.4 * hz), b(1.6 * hz, 4.4 * hz)] + [b(*q) for q in BANDS])


rows = list(csv.DictReader(open(Path(sys.argv[1]) / "list.tsv", encoding="utf-8"), delimiter="\t"))
v = {(r["instrument"], r["string"], r["note"], r["level"], r["way"]): bands(Path(sys.argv[1]) / r["file"], 440 * 2 ** ((int(r["note"]) - 69) / 12)) for r in rows}
info = {(r["instrument"], r["string"], r["note"], r["level"], r["way"]): r for r in rows}
print(f"{'':32}{'n':>3} " + " ".join(f"{n:>7}" for n in NAMES) + "   slips per period, share held")
for i in ("violin", "viola", "cello", "double_bass"):
    for w in ("tasto", "ponticello", "muted", "tastoMuted", "ponticelloMuted"):
        for level in sorted({k[3] for k in v}, key=int, reverse=True):
            k = [q for q in v if q[0] == i and q[4] == w and q[3] == level]
            if not k:
                continue
            d = np.array([v[q] - v[q[:4] + ("open",)] for q in k])
            s = np.median([float(info[q]["slips"]) for q in k])
            h = np.mean([float(info[q]["one"]) > 0.9 for q in k])
            print(f"{i:12}{w:16}{level:>4}{len(k):3} " + " ".join(f"{x:7.1f}" for x in np.median(d, axis=0)) + f"   {s:.1f} {h:.2f}")

m = {}
for r in csv.DictReader(open(sys.argv[2], encoding="utf-8"), delimiter="\t"):
    m[(r["player"], r["exercise"], r["string"])] = np.array([float(r[k]) for k in ("loudness", "h1", "h2-4", "0.5-1k", "1-2k", "2-4k", "4-8k")])
STRING = {"0": ("C", 36), "1": ("G", 43), "2": ("D", 50), "3": ("A", 57)}
print("\ncello, open strings, against the recordings: core / median of the players (10-90 %)")
for w, ex in (("tasto", "sul tasto"), ("ponticello", "extreme sul pont")):
    for s, (name, note) in STRING.items():
        rec = np.array([m[(p, ex, name)] - m[(p, "ordinario legato", name)] for p in "123456"])
        for level in sorted({k[3] for k in v}, key=int, reverse=True):
            q = ("cello", s, str(note), level, w)
            if q not in v:
                continue
            d = v[q] - v[q[:4] + ("open",)]
            print(f"  {w:11}{name} {level:>4} " + "  ".join(f"{NAMES[j]} {d[j]:.1f}/{np.median(rec[:, j]):.1f} ({np.percentile(rec[:, j], 10):.0f}..{np.percentile(rec[:, j], 90):.0f})" for j in range(7)) + f"  speed {float(info[q]['speed']):.2f}")
