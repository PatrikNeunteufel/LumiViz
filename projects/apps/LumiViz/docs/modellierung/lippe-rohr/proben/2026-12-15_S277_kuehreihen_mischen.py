"""Kuehreihen der Appenzeller (S277): mischt Alphorn * 10^(a/20) + Gitarre * 10^(g/20) + Klavier aus den getrennt
gerechneten WAVs (`alphorn.wav`, `gitarre.wav`, `klavier.wav`, Lautstaerke 0,125) und misst je Paar (a, g):
Alphorn − Begleitung (Short-term 3 s, Schritt 1 s, K-Bewertung; nur Fenster, in denen das Alphorn spielt),
Gitarre − Klavier (wo beide spielen), LRA nach EBU Tech 3342, integrierte Lautheit, leise Fenster (10 %), Spitze.
Dazu je Kanal allein Median und LRA.

    python kuehreihen_mischen.py <wav-ordner> <a1,a2,...> <g1,g2,...>
"""
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

o = Path(sys.argv[1])
alphorn_db = [float(v) for v in sys.argv[2].split(",")]
gitarre_db = [float(v) for v in sys.argv[3].split(",")]
B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]


def lies(name):
    with wave.open(str(o / name)) as w:
        rate, kan, n = w.getframerate(), w.getnchannels(), w.getnframes()
        return rate, np.frombuffer(w.readframes(n), dtype="<i2").astype(float).reshape(-1, kan) / 32768


def st(x, rate):
    y = lfilter(B2, A2, lfilter(B1, A1, x, axis=0), axis=0)
    c = np.concatenate([[0.0], np.cumsum((y ** 2).sum(axis=1))])
    f = 3 * rate
    return np.array([-0.691 + 10 * np.log10(max((c[i + f] - c[i]) / f, 1e-20)) for i in range(0, len(x) - f, rate)])


def lra(s):
    s = s[s > -70]
    integ = -0.691 + 10 * np.log10(np.mean(10 ** ((s + 0.691) / 10)))
    s = s[s > integ - 20]
    return np.percentile(s, 95) - np.percentile(s, 10), integ


rate, a = lies("alphorn.wav")
_, g = lies("gitarre.wav")
_, k = lies("klavier.wav")
n = min(len(a), len(g), len(k))
a, g, k = a[:n], g[:n], k[:n]
sa, sg, sk = st(a, rate), st(g, rate), st(k, rate)
for name, s in (("Alphorn", sa), ("Gitarre", sg), ("Klavier", sk)):
    l, integ = lra(s)
    print(f"{name} allein: Median {np.median(s[s > -70]):.1f} LUFS, LRA {l:.1f} LU, integriert {integ:.1f}")
for gdb in gitarre_db:
    beg = g * 10 ** (gdb / 20) + k
    sb = st(beg, rate)
    m = (sg > -60) & (sk > -60)
    d_gk = sg[m] + gdb - sk[m]
    for adb in alphorn_db:
        x = a * 10 ** (adb / 20) + beg
        s = st(x, rate)
        m = sa > -60
        d = sa[m] + adb - sb[m]
        l, integ = lra(s)
        print(f"Alphorn {adb:+.0f} dB, Gitarre {gdb:+.0f} dB: Alphorn − Begleitung Median {np.median(d):+.1f} "
              f"(10 % {np.percentile(d, 10):+.1f}, 90 % {np.percentile(d, 90):+.1f}); Gitarre − Klavier Median "
              f"{np.median(d_gk):+.1f} (10 % {np.percentile(d_gk, 10):+.1f}, 90 % {np.percentile(d_gk, 90):+.1f}); "
              f"LRA {l:.1f} LU; integriert {integ:.1f} LUFS; leise Fenster (10 %) {np.percentile(s[s > -70], 10):.1f}; "
              f"Spitze {20 * np.log10(np.abs(x).max()):+.1f} dBFS")
