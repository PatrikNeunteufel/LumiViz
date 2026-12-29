"""Optionen der Verstimmung gegen Mattheij 2010, mit der Rechnung aus 2026-12-29_S322_teiltonbreite.py (36-9, BO37).

Dazu, wie weit der frueheste von n Einsaetzen vor dem Mittel liegt (Streuung 40 ms, BO38).
Aufruf: python 2026-12-29_S322_teiltonbreite_optionen.py
"""
import importlib.util
from pathlib import Path

import numpy as np

spec = importlib.util.spec_from_file_location("breite", Path(__file__).with_name("2026-12-29_S322_teiltonbreite.py"))
b = importlib.util.module_from_spec(spec)
source = Path(spec.origin).read_text(encoding="utf-8").split('print("Ziele')[0]  # ohne die grosse Tabelle
exec(compile(source, spec.origin, "exec"), b.__dict__)


def normal(s, cut):
    def draw():
        while True:
            x = s * b.rng.standard_normal()
            if abs(x) <= cut:
                return x
    return draw


OPTIONS = {
    "normal 10, hoechstens 17": normal(10, 17),
    "normal 10": normal(10, 1e9),
    "gleich +-12 (Paetynen)": lambda: b.rng.uniform(-12, 12),
    "gleich +-6 (Vorlage)": lambda: b.rng.uniform(-6, 6),
}


def width(draw, count, vibrato, db):
    x = sum(b.voice(0.0, vibrato, draw()) for _ in range(count))
    s = np.abs(np.fft.rfft(x * b.window, b.nfft))[b.band]
    over = b.cent[s >= s.max() * 10 ** (db / 20)]
    return over[-1] - over[0]


print("Median der Breite in Cent, ohne / mit Vibrato; Ziel 36 bis 54 / 82 bis 149")
for name, draw in OPTIONS.items():
    for count in (8, 12):
        row = []
        for db in (-10, -15):
            row.append(" / ".join(f"{np.median([width(draw, count, v, db) for _ in range(80)]):.0f}" for v in (False, True)))
        print(f"  {name:26s} {count:2d} Stimmen: bei -10 dB {row[0]:9s} bei -15 dB {row[1]}")
for n in (2, 4, 8, 12, 16):
    first = 40 * b.rng.standard_normal((20000, n)).min(axis=1)
    print(f"  {n:2d} Stimmen: frueheste im Mittel {first.mean():.0f} ms, 5 %-Wert {np.quantile(first, 0.05):.0f} ms")
