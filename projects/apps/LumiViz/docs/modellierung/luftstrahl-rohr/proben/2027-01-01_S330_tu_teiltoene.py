"""S330 (38-4, FL22 a): partials and level of the modern flute of TU Berlin, as the mean over the 32 microphones and per microphone.

    python 2027-01-01_S330_tu_teiltoene.py <folder written by 2027-01-01_S330_tu_export.m> <out.tsv> [<filter>]
    python 2027-01-01_S330_tu_teiltoene.py --test

Like the chain of the other recordings (../../rohrblatt-rohr/proben/2026-12-30_S325_ziele_messung.cpp): frames of 12 periods, Blackman-Harris,
partials 1 to 30 at the pitch of the frame, power against the sum of the partials. Here the power is the mean over the microphones, which is the
quantity the model gives (mean over all directions). `floor_n` is the power half way between the partials n and n + 1: a partial less than
6 dB above it is noise. The output belongs beside the recordings, not into the repo (CC BY-NC-SA).
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

RATE, PARTIALS, PERIODS = 44100, 30, 12


def window(n):
    t = 2 * np.pi * np.arange(n) / n
    return 0.35875 - 0.48829 * np.cos(t) + 0.14128 * np.cos(2 * t) - 0.01168 * np.cos(3 * t)


def measure(x, key):
    """x: frames x microphones in Pa; returns pitch in Hz, level in dB SPL per microphone, power (partial x microphone) and floor."""
    f0 = 440 * 2 ** ((key - 69) / 12)
    n = int(round(PERIODS * RATE / f0))
    w = window(n)
    w = w / w.sum()
    t = np.arange(n) / RATE
    cents = np.arange(-140, 141, 4)
    search = [np.exp(-2j * np.pi * h * f0 * 2 ** (cents / 1200)[:, None] * t) * w for h in (1, 2, 3)]
    power = np.zeros((PARTIALS, x.shape[1]))
    between = np.zeros((PARTIALS, x.shape[1]))
    pitch, frames = [], range(0, len(x) - n + 1, n // 2)
    for a in frames:
        y = x[a:a + n]
        s = sum((np.abs(e @ y) ** 2).sum(axis=1) for e in search)
        i = min(max(int(np.argmax(s)), 1), len(cents) - 2)
        p, q, r = np.log(s[i - 1:i + 2])
        c = cents[i] + 4 * float(np.clip(0.5 * (p - r) / min(p - 2 * q + r, -1e-9), -0.5, 0.5))
        f = f0 * 2 ** (c / 1200)
        pitch.append(f)
        h = np.arange(1, PARTIALS + 1)
        h = h[(h + 0.5) * f < 0.48 * RATE]
        for k, out in ((h, power), (h + 0.5, between)):
            out[:len(h)] += 2 * np.abs((np.exp(-2j * np.pi * k[:, None] * f * t) * w) @ y) ** 2
    m = max(1, len(pitch))
    return np.array(pitch), 10 * np.log10((x ** 2).mean(axis=0) / 4e-10), power / m, between / m


def held(x):
    """Like the chain: the longest stretch within 6 dB of the loudest mean over 0.3 s, 0.15 s off at both ends; None if too short."""
    r = int(0.05 * RATE)
    e = np.array([(x[i:i + r] ** 2).mean() for i in range(0, len(x) - r + 1, r)])
    if len(e) < 12:
        return None
    m = db(np.convolve(e, np.ones(6) / 6, "valid"))
    best, q = (0, 0), 0
    while q < len(m):
        w = q
        while w < len(m) and m[w] >= m.max() - 6:
            w += 1
        best = max(best, (w - q, q), key=lambda v: v[0])
        q = max(w, q + 1)
    a, b = (best[1] + 3) * r, (best[1] + best[0] + 2) * r
    return (a, b) if b >= a + 6 * r else None


def db(p):
    return 10 * np.log10(np.maximum(p, 1e-30))


def one(args):
    folder, name, strength, key, tuning, mics, steady, which = args
    x = np.fromfile(os.path.join(folder, name), dtype=np.float32).reshape(-1, mics).astype(float)
    part = held(x) if which == "held" else (max(0, steady[0] - 1), steady[1])
    if part is None:
        part, which = (max(0, steady[0] - 1), steady[1]), "held:short"
    x = x[part[0]:part[1]]
    pitch, level, power, between = measure(x, key)
    total = power.mean(axis=1)
    h = db(total / total.sum())
    fl = db(between.mean(axis=1) / total.sum())
    each = db(power / power.sum(axis=0))
    c = (total * np.arange(1, PARTIALS + 1)).sum() / total.sum()
    cell = [name.replace("_recordings.f32", "").replace("Transverse_flute_modern_", ""), which, strength, str(key), f"{len(x) / RATE:.2f}", f"{np.median(pitch):.2f}",
            f"{1200 * math.log2(np.median(pitch) / (440 * 2 ** ((key - 69) / 12))):.1f}", f"{np.std(1200 * np.log2(pitch / np.median(pitch))):.1f}",
            f"{db((10 ** (level / 10)).mean()):.2f}", f"{c:.3f}"]
    cell += [f"{v:.2f}" for v in h] + [f"{v:.2f}" for v in fl]
    for n in range(8):  # spread over the microphones
        cell += [f"{v:.1f}" for v in np.percentile(each[n], [10, 50, 90])]
    return "\t".join(cell)


def test():
    rng = np.random.default_rng(1)
    t = np.arange(2 * RATE) / RATE
    want = np.array([0, -10, -3, -30, -25, -50])
    f = 440 * 2 ** ((72 - 69) / 12) * 2 ** ((15 + 10 * np.sin(2 * np.pi * 5 * t)) / 1200)
    phase = 2 * np.pi * np.cumsum(f) / RATE
    x = sum(10 ** (v / 20) * np.sin((n + 1) * phase + n) for n, v in enumerate(want))[:, None] * np.ones(4) + 1e-4 * rng.standard_normal((len(t), 4))
    pitch, level, power, between = measure(x, 72)
    got = db(power.mean(axis=1))[:6]
    got -= got[0]
    print("partials", np.round(got, 2), "wanted", want, " pitch", round(1200 * math.log2(np.median(pitch) / 523.251), 1), "wanted 15")
    assert np.all(np.abs(got - want) < 0.5)


if __name__ == "__main__":
    if sys.argv[1] == "--test":
        test()
        sys.exit()
    folder, tones = sys.argv[1], []
    for f in sorted(os.listdir(folder)):
        if f.startswith("tones_"):
            for line in open(os.path.join(folder, f)):
                name, strength, key, tuning, mics, s0, s1 = line.split()
                if len(sys.argv) < 4 or sys.argv[3] in name:
                    tones += [(folder, name, strength, int(key), float(tuning), int(mics), (int(s0), int(s1)), v) for v in ("held", "steady")]
    head = ["tone", "window", "strength", "key", "seconds", "hz", "cent", "sd_cent", "spl_db", "centroid"] + [f"h{n}" for n in range(1, 31)] + [f"floor_{n}" for n in range(1, 31)]
    head += [f"mic{p}_h{n}" for n in range(1, 9) for p in (10, 50, 90)]
    with ProcessPoolExecutor(8) as pool, open(sys.argv[2], "w") as out:
        print("\t".join(head), file=out)
        for row in sorted(pool.map(one, tones), key=lambda r: (r.split("\t")[1][:4], r.split("\t")[2], int(r.split("\t")[3]))):
            print(row, file=out)
