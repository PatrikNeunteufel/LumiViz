"""37-8c: how long are the staccato notes of VCSL (tenor saxophone, CC0), and how do they end against the sustained ones?

python 2026-12-31_S326_staccato_vcsl.py <VCSL_TenorSaxophone>
Per note, envelope in windows of 5 ms (hop 1 ms): rise -20 -> -3 dB, length between the first and the last time above -10 dB,
fall -3 -> -20 dB and -20 -> -40 dB behind the last time above -3 dB; medians per folder and octave.
"""
import re
import sys
import wave
from pathlib import Path

import numpy as np

SEMI = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}


def read(path):
    with wave.open(str(path), "rb") as w:
        n, ch, width, rate = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = np.frombuffer(w.readframes(n), np.uint8).reshape(-1, width)
    x = np.zeros(len(raw), np.int32)
    for k in range(width):
        x |= raw[:, k].astype(np.int32) << (8 * (4 - width + k))
    return x.reshape(-1, ch).mean(axis=1) / 2.0**31, rate


def measure(path):
    x, rate = read(path)
    hop, half = rate // 1000, rate * 5 // 2000
    power = np.concatenate([[0.0], np.cumsum(x * x)])
    at = np.arange(half, len(x) - half, hop)
    level = 10 * np.log10((power[at + half] - power[at - half]) / (2 * half) + 1e-14)
    top = np.percentile(level[level > level.max() - 12], 80)
    level = level - top
    floor = np.percentile(level, 2)

    def last_above(db):
        return np.nonzero(level > db)[0][-1]

    def first_above(db):
        return np.nonzero(level > db)[0][0]

    end = last_above(-3)

    def below(db):
        later = np.nonzero(level[end:] < db)[0]
        return end + later[0] if len(later) else -1

    b20, b40 = below(-20), below(-40)
    return [first_above(-3) - first_above(-20), last_above(-10) - first_above(-10), b20 - end if b20 > 0 else np.nan,
            b40 - b20 if b40 > 0 and floor < -45 else np.nan]


root = Path(sys.argv[1])
for folder in ("Staccato", "Non-Vibrato"):
    rows = []
    for f in sorted((root / folder).glob("*.wav")):
        note, octave, vl = re.search(r"_([A-G]#?)(\d)_vl(\d)", f.name).groups()
        rows.append([12 * (int(octave) + 1) + SEMI[note], int(vl)] + measure(f))
    r = np.array(rows, float)
    print(folder, len(r), "notes; ms: rise 20-3 dB, length at -10 dB, fall 3-20 dB, 20-40 dB")
    for lo, hi in ((0, 47), (48, 59), (60, 71), (72, 99), (0, 99)):
        q = r[(r[:, 0] >= lo) & (r[:, 0] <= hi)]
        if len(q):
            print("  keys %2d-%2d (%2d):" % (lo, hi, len(q)), *["%7.0f" % v for v in np.nanmedian(q[:, 2:], axis=0)],
                  "| 10/90 % length", *["%5.0f" % v for v in np.percentile(q[:, 3], (10, 90))])
