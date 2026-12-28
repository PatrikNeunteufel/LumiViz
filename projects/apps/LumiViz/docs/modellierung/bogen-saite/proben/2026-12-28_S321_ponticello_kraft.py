"""36-8c: ponticello at other distances and forces, against ordinary and against six cellists (BO33 a).

python -X utf8 2026-12-28_S321_ponticello_kraft.py <2026-12-28_S321_cello_klang.tsv> <folder> [<folder> ...]

Each folder comes from LUMIVIZ_36_8C_MEASUREMENT with LUMIVIZ_36_8C_PONTICELLO=<distance>:<force>. Per folder and instrument the
median over all notes and levels in dB; "gone" = share of notes whose fundamental and partials 2-4 both lose more than 30 dB (the
pitch jumps up). "err" = mean distance of the medians of the open cello strings to those of the players over the seven values.
"""
import csv, sys
from pathlib import Path
import numpy as np
from scipy.io import wavfile

BANDS = [(500, 1000), (1000, 2000), (2000, 4000), (4000, 8000)]
NAMES = ["loud", "h1", "h2-4", "0.5-1k", "1-2k", "2-4k", "4-8k"]


def bands(path, hz):
    fs, x = wavfile.read(path)
    x = x.mean(axis=1)[int(0.6 * fs): int(1.9 * fs)].astype(float)
    p = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2 / len(x) ** 2
    f = np.fft.rfftfreq(len(x), 1 / fs)
    b = lambda lo, hi: p[(f >= lo) & (f < hi)].sum() + 1e-20
    return 10 * np.log10([b(40, 1500) + 10 ** 0.4 * b(1500, 16000), b(0.7 * hz, 1.4 * hz), b(1.6 * hz, 4.4 * hz)] + [b(*q) for q in BANDS])


m = {(r["player"], r["exercise"], r["string"]): np.array([float(r[k]) for k in ("loudness", "h1", "h2-4", "0.5-1k", "1-2k", "2-4k", "4-8k")])
     for r in csv.DictReader(open(sys.argv[1], encoding="utf-8"), delimiter="\t")}
rec = np.median([m[(p, "extreme sul pont", s)] - m[(p, "ordinario legato", s)] for p in "123456" for s in "CGDA"], axis=0)
print(f"{'':28}" + " ".join(f"{n:>7}" for n in NAMES) + "    gone  slips")
print(f"{'recordings, cello open':28}" + " ".join(f"{x:7.1f}" for x in rec))
for folder in sys.argv[2:]:
    rows = list(csv.DictReader(open(Path(folder) / "list.tsv", encoding="utf-8"), delimiter="\t"))
    v = {(r["instrument"], r["string"], r["note"], r["level"], r["way"]): bands(Path(folder) / r["file"], 440 * 2 ** ((int(r["note"]) - 69) / 12)) for r in rows}
    slips = {(r["instrument"], r["string"], r["note"], r["level"]): float(r["slips"]) for r in rows if r["way"] == "ponticello"}
    for i in ("violin", "viola", "cello", "double_bass"):
        k = [q for q in slips if q[0] == i]
        d = np.array([v[q + ("ponticello",)] - v[q + ("open",)] for q in k])
        gone = np.mean((d[:, 1] < -30) & (d[:, 2] < -30))
        print(f"{Path(folder).name:14}{i:14}" + " ".join(f"{x:7.1f}" for x in np.median(d, axis=0)) + f"  {gone:5.2f}  {np.median([slips[q] for q in k]):.1f}")
    k = [q for q in slips if q[0] == "cello" and (q[1], q[2]) in (("0", "36"), ("1", "43"), ("2", "50"), ("3", "57")) and q[3] != "0"]
    d = np.median([v[q + ("ponticello",)] - v[q + ("open",)] for q in k], axis=0)
    print(f"{Path(folder).name:14}{'cello open':14}" + " ".join(f"{x:7.1f}" for x in d) + f"   err {np.mean(np.abs(d - rec)):.1f}")
