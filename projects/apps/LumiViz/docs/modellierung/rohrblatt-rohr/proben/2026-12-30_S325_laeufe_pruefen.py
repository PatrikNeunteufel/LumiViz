"""Independent check of the runs of Iowa: split at the pauses, key by a comb over 12 partials against the gaps between them."""
import csv
import pathlib
import re
import sys
from collections import defaultdict

import numpy as np

STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(n):
    m = re.fullmatch(r"([A-G])([#b]?)(\d)", n)
    return 12 * (int(m[3]) + 1) + STEP[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]]


def aiff(p):
    b, pos, n = p.read_bytes(), 12, 1
    while pos + 8 <= len(b):
        k, size = b[pos:pos + 4], int.from_bytes(b[pos + 4:pos + 8], "big")
        if k == b"COMM":
            n = int.from_bytes(b[pos + 8:pos + 10], "big")
        if k == b"SSND":
            x = np.frombuffer(b[pos + 16:pos + 8 + size - size % 2], ">i2").astype(float) / 32768
            return x[: len(x) // n * n].reshape(-1, n).mean(1), 44100
        pos += 8 + size + size % 2


def key(x, fs, lo, hi):
    n = 1 << 17
    s = np.abs(np.fft.rfft(x * np.hanning(len(x)), n)) ** 2
    df, best = fs / n, []
    for k in np.arange(lo - 14, hi + 14.01, 0.1):
        f = 440 * 2 ** ((k - 69) / 12)
        on = off = 0.0
        for h in range(1, 13):
            if (h + 0.5) * f > fs / 2:
                break
            w = max(2, int(0.012 * h * f / df)) if h * f * 0.012 < 0.2 * f else int(0.2 * f / df)
            c = int(h * f / df)
            on += np.sqrt(s[c - w:c + w + 1].max())
            for g in (1 / 3, 1 / 2, 2 / 3):
                c = int((h - g) * f / df)
                off += np.sqrt(s[c - w:c + w + 1].max()) / 3
        best.append((on - 1.5 * off, k))
    return max(best)[1]


table = defaultdict(list)
for z in csv.DictReader(open(sys.argv[2], encoding="utf-8"), delimiter="\t"):
    if z["quelle"] == "iowa":
        table[z["datei"]].append((int(z["midi"]), float(z["lufs_max"])))
bad = 0
for p in sorted(pathlib.Path(sys.argv[1]).rglob("*.aiff")):
    if p.parent.name not in sys.argv[3].split(","):
        continue
    x, fs = aiff(p)
    notes = re.findall(r"[A-G][b#]?\d", p.stem.split(".")[-1])
    lo, hi = midi(notes[0]), midi(notes[-1])
    w = int(0.005 * fs)
    e = 10 * np.log10(np.mean(x[: len(x) // w * w].reshape(-1, w) ** 2, 1) + 1e-12)
    on = e > np.percentile(e, 80) - 24
    edge = np.flatnonzero(np.diff(np.concatenate([[0], on.astype(int), [0]])))
    seg = [(a, b) for a, b in zip(edge[::2], edge[1::2]) if (b - a) * 0.005 > 0.35]
    got = []
    for a, b in seg:
        m = (a + b) // 2 * w
        h = min(int(0.5 * fs), (b - a) * w // 2 - w)
        got.append((round(key(x[m - h // 2:m + h // 2 + 1], fs, lo, hi)), round(float(np.median(e[a:b])), 1)))
    t = sorted(table[p.name])
    keys, tk = [g[0] for g in got], [k for k, _ in t]
    good = keys == list(range(lo, hi + 1))
    wrong = [k for k in tk if k not in keys]
    if not good or tk != keys:
        bad += 1
        print(p.name, f"names {lo}-{hi}\n   comb  {got}\n   table {t}")
print("files that differ:", bad)
