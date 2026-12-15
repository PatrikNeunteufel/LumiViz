"""Mischt Posaune * 10^(g/20) + Klavier * 10^(k/20) aus den getrennt gerechneten WAVs und misst: Abstand Posaune -
Klavier (Short-term, wo die Posaune spielt), LRA (EBU Tech 3342) und Spitze des Gemischs, je Verstaerkung g (dB) der
Posaune und k (dB) des Klaviers.

    python mischen.py <wav-ordner> <g1,g2,...> [k]
"""
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

o = Path(sys.argv[1])
gs = [float(v) for v in sys.argv[2].split(",")]
kdb = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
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


rate, p = lies("guilmant_posaune.wav")
_, k = lies("guilmant_klavier.wav")
k = k * 10 ** (kdb / 20)
sp, sk = st(p, rate), st(k, rate)
for g in gs:
    m = sp > -60
    d = sp[m] + g - sk[m]
    s = st(p * 10 ** (g / 20) + k, rate)
    l, integ = lra(s)
    spitze = 20 * np.log10(np.abs(p * 10 ** (g / 20) + k).max())
    print(f"Posaune {g:+.0f} dB, Klavier {kdb:+.0f} dB: Posaune - Klavier Median {np.median(d):+.1f} "
          f"(10 % {np.percentile(d, 10):+.1f}, 90 % {np.percentile(d, 90):+.1f}); LRA {l:.1f} LU; "
          f"integriert {integ:.1f} LUFS; leise Fenster (10 %) {np.percentile(s[s > -70], 10):.1f}; Spitze {spitze:+.1f} dBFS")
