"""S325 (37-1): rise of the level at the onset from 15 dB to 3 dB below the held level, TinySOL (its files start at the onset).

    python 2026-12-30_S325_ansatz_anstieg.py <folder TinySOL>

Level: RMS over 10 ms or 2 periods, the longer; held level = median between 20 and 80 % of the file. Measures the rise only, not the time from
the start of the breath. `python … --test` checks it at a ramp of known length.
"""
import re
import sys
import wave
from collections import defaultdict
from pathlib import Path

import numpy as np

STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def rise(x, fs, f0):
    w, h = max(int(0.01 * fs), int(2 * fs / f0)), int(0.002 * fs)
    c = np.concatenate([[0.0], np.cumsum(x * x)])
    a = np.arange(0, len(x) - w, h)
    d = 10 * np.log10((c[a + w] - c[a]) / w + 1e-15)
    d -= np.median(d[int(0.2 * len(d)):int(0.8 * len(d))])
    hi = int(np.argmax(d >= -3))
    low = np.nonzero(d[:hi + 1] < -15)[0]
    return (hi - low[-1]) * 0.002 if len(low) else None


if sys.argv[1] == "--test":
    fs = 44100
    t = np.arange(2 * fs) / fs
    for f0, ramp in ((58.0, 0.2), (440.0, 0.1), (440.0, 0.3)):  # linear ramp: from 0.178 to 0.708 of its length
        r = rise(np.sin(2 * np.pi * f0 * t) * np.minimum(1, t / ramp), fs, f0)
        print(f"{f0} Hz, ramp {ramp} s: expected {0.53 * ramp:.3f} s, measured {r:.3f} s")
    sys.exit()
out, none = defaultdict(list), defaultdict(int)
for p in sorted(Path(sys.argv[1]).rglob("*.wav")):
    inst, _, note, dyn = p.stem.split("-")[:4]
    m = re.fullmatch(r"([A-G])(#?)(\d)", note)
    f0 = 440 * 2 ** ((12 * (int(m[3]) + 1) + STEP[m[1]] + (m[2] == "#") - 69) / 12)
    with wave.open(str(p)) as w:
        assert w.getsampwidth() == 2
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).mean(1) / 32768
        r = rise(x, w.getframerate(), f0)
    if r is None:
        none[(inst, dyn)] += 1
    else:
        out[(inst, dyn)].append((1000 * r, r * f0))
print("| Instrument | Stärke | Anstieg ms, Median [10. bis 90.] | in Perioden | bis 60 ms | bis 120 ms | Zahl | Datei beginnt zu laut |\n|" + "---|" * 8)
for k in sorted(out, key=lambda k: (k[0], ["pp", "mf", "ff"].index(k[1]))):
    a = np.array(out[k])
    q = np.percentile(a[:, 0], [50, 10, 90])
    print(f"| {k[0]} | {k[1]} | {q[0]:.0f} [{q[1]:.0f} … {q[2]:.0f}] | {np.median(a[:, 1]):.0f} | {100 * np.mean(a[:, 0] <= 60):.0f} % | {100 * np.mean(a[:, 0] <= 120):.0f} % | {len(a)} | {none[k]} |")
