"""Breite des Grundtons einer Gruppe gegen Mattheij 2010 (36-9): G5, 1,5 s, zeitgemitteltes Spektrum.

Die Arbeit nennt nicht, bei welcher Schwelle sie die Breite liest. Deshalb wird je Schwelle zuerst der Einzelton gerechnet
(dort: rund 10 Cent ohne, 60 mit Vibrato) und dann die Gruppe. Jede Stimme: Sinus mit eigener Verstimmung (normal, Streuung s),
langsamer Schwankung (3 Cent unter 2 Hz, 36-2) und wahlweise Vibrato (5,5 Hz +- 0,55 Hz; 26 Cent +- 3, Li u. a. 2017).
Aufruf: python 2026-12-29_S322_teiltonbreite.py
"""
import numpy as np

RATE, F0, T = 4000, 784.0, 1.5
n = int(RATE * T)
t = np.arange(n) / RATE
nfft = 1 << 17
f = np.fft.rfftfreq(nfft, 1 / RATE)
band = (f > F0 * 2 ** (-200 / 1200)) & (f < F0 * 2 ** (200 / 1200))
cent = 1200 * np.log2(f[band] / F0)
window = np.hanning(n)
rng = np.random.default_rng(322)


def voice(spread, vibrato, offset=0.0):
    k = int(4 * T) + 3
    slow = 3.0 * np.interp(t, np.linspace(0, T, k), rng.standard_normal(k))
    c = offset + spread * rng.standard_normal() + slow
    if vibrato:
        c = c + (26 + 3 * rng.standard_normal()) * np.sin(2 * np.pi * (5.5 + 0.55 * rng.standard_normal()) * t + rng.uniform(0, 2 * np.pi))
    phase = 2 * np.pi * np.cumsum(F0 * 2 ** (c / 1200)) / RATE + rng.uniform(0, 2 * np.pi)
    return np.sin(phase)


def width(count, spread, vibrato, db):
    x = sum(voice(spread, vibrato) for _ in range(count))
    s = np.abs(np.fft.rfft(x * window, nfft))[band]
    over = cent[s >= s.max() * 10 ** (db / 20)]
    return over[-1] - over[0]


def median(count, spread, vibrato, db, runs=60):
    return float(np.median([width(count, spread, vibrato, db) for _ in range(runs)]))


print("Ziele: einzeln 10 / 60; Gruppe ohne Vibrato 36 bis 54, mit 82 bis 149 Cent")
for db in (-3, -6, -10, -15, -20):
    print(f"\nSchwelle {db} dB: einzeln ohne {median(1, 0, False, db):.0f}, mit Vibrato {median(1, 0, True, db):.0f}")
    for count in (8, 14):
        for spread in (0.0, 3.5, 6.0, 8.0, 10.0, 14.0):
            print(f"  {count:2d} Stimmen, Streuung {spread:4.1f} Cent: ohne {median(count, spread, False, db):4.0f}, mit {median(count, spread, True, db):4.0f}")
