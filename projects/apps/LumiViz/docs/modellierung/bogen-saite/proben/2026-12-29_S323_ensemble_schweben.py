"""Vier gegen acht Stimmen am Signal (36-9e): Schweben, Breite und Einsatz der Hoerproben `ensemble_36`.

Je Einzelton die Teiltoene 1 bis 8 (Band +-90 Cent um die gemessene Lage, 0,7 bis 2,9 s, beide Kanaele):
- Schweben: Varianz der Intensitaet durch das Quadrat ihres Mittels. N gleich starke Stimmen mit unabhaengiger Phase geben
  1 - 1/N (4: 0,75; 8: 0,875; sehr viele: 1), eine Stimme ohne Pegelschwankung 0.
- Breite des Teiltons bei -10 dB in Cent, im zeitgemittelten Spektrum.
- Anstieg: Zeit von 10 auf 90 % der geglaetteten Huellkurve (30 ms).
Jede Zahl ist der Median ueber Teiltoene, Kanaele und Toene; dahinter die Spanne vom 25. zum 75. Perzentil.
Aufruf: python 2026-12-29_S323_ensemble_schweben.py <Ordner klaenge>
"""
import collections
import pathlib
import sys
import wave

import numpy as np


def read(path):
    with wave.open(str(path)) as w:
        raw = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(float) / 32768
        return raw.reshape(-1, w.getnchannels()), w.getframerate()


def partials(x, rate, key):
    n = len(x)
    nfft = 1 << 19
    s = np.abs(np.fft.rfft(x * np.hanning(n), nfft)) ** 2
    f = np.fft.rfftfreq(nfft, 1 / rate)
    f0 = 440 * 2 ** ((key - 69) / 12)

    def centre(target, cents):
        b = (f > target * 2 ** (-cents / 1200)) & (f < target * 2 ** (cents / 1200))
        return float((f[b] * s[b]).sum() / s[b].sum())

    # Lage aus dem staerksten der ersten vier Teiltoene
    best = max(range(1, 5), key=lambda k: s[(f > k * f0 * 0.95) & (f < k * f0 * 1.05)].max())
    f0 = centre(best * f0, 80) / best
    spec = np.fft.fft(x)
    freq = np.fft.fftfreq(n, 1 / rate)
    for k in range(1, 9):
        lo, hi = k * f0 * 2 ** (-90 / 1200), k * f0 * 2 ** (90 / 1200)
        if hi > 10000:
            break
        band = np.fft.ifft(np.where((freq > lo) & (freq < hi), spec, 0))
        cut = int(0.1 * rate)
        i = np.abs(band[cut:-cut]) ** 2
        b = (f > lo) & (f < hi)
        over = 1200 * np.log2(f[b][s[b] >= s[b].max() * 0.1])
        yield i.var() / i.mean() ** 2, over[-1] - over[0], 1200 * np.log2(f0 / (440 * 2 ** ((key - 69) / 12)))


def rise(x, rate):
    n = int(0.03 * rate)
    e = np.sqrt(np.convolve((x ** 2).sum(axis=1), np.ones(n) / n, "same"))
    top = np.median(e[int(0.7 * rate):int(2.5 * rate)])
    return 1000 * (np.argmax(e > 0.9 * top) - np.argmax(e > 0.1 * top)) / rate


groups = collections.defaultdict(list)
rises = collections.defaultdict(list)
print("Klang: Lage gegen die Taste (Cent), Schweben, Breite (Cent), Anstieg (ms)")
for path in sorted(pathlib.Path(sys.argv[1]).glob("*.wav")):
    if path.stem.startswith("phrase"):
        continue
    name, key, version = path.stem.split("_", 2)
    x, rate = read(path)
    values = [v for c in range(x.shape[1]) for v in partials(x[int(0.6 * rate):int(3.0 * rate), c], rate, int(key))]
    r = rise(x, rate)
    a = np.array(values)
    print(f"  {path.stem:28s} {a[0, 2]:6.0f} {np.median(a[:, 0]):6.2f} {np.median(a[:, 1]):6.0f} {r:6.0f}")
    groups[(name, version)] += values
    groups[("alle", version)] += values
    rises[version].append(r)

print("\nGruppe, Fassung: Schweben (25 bis 75 %), Breite (25 bis 75 %), Zahl")
for (name, version), values in sorted(groups.items()):
    a = np.array(values)
    q = lambda c: np.percentile(a[:, c], [50, 25, 75])
    s, w = q(0), q(1)
    print(f"  {name:7s} {version:12s} {s[0]:5.2f} ({s[1]:.2f} bis {s[2]:.2f})  {w[0]:4.0f} ({w[1]:.0f} bis {w[2]:.0f})  {len(a)}")
print("\nAnstieg im Median (ms):", {v: round(float(np.median(r))) for v, r in rises.items()})
