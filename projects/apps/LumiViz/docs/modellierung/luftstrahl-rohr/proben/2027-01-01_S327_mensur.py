"""Scales for the rank of organ pipes (38-2, FL15): dimensions, quality and stretch of the resonances, radiation, Ising number per key.

Usage: python 2027-01-01_S327_mensur.py

Air at 20 C, a' = 440 Hz. Radiation: flow of mouth and end as two small sources in the open, per Pa in the mouth at the first resonance,
as level in 1 m; it says how even a rank is, not how loud. Ising number (1 / f) sqrt(2 p d / (rho h^3)) with a flue of 0.4 mm and 700 Pa: about 2 where
a pipe speaks best, 3 where it overblows (textbook, from memory).
"""
import importlib.util
import math
import pathlib

import numpy as np

spec = importlib.util.spec_from_file_location("mouth", pathlib.Path(__file__).parent / "2027-01-01_S327_mund_und_griffe.py")
M = importlib.util.module_from_spec(spec)
spec.loader.exec_module(M)
AIR = M.Air(20.0)
SCALES = {"a  normal scale - 4 keys, mouth 0.24, cut-up 0.32": (4, 16.0, 0.24, 0.32), "b  normal scale, mouth 0.25, cut-up 0.25": (0, 16.0, 0.25, 0.25),
          "c  Silbermann: - 4.4 keys, halved after 15.6, 0.236, 0.32": (4.4, 15.6, 0.236, 0.32)}

for name, (narrow, half, share, cut) in SCALES.items():
    print(f"\n{name}\n  key diameter mouth cut-up length (mm)   Q   resonances 2 to 4 (cents)   level dB   Ising")
    levels = []
    for key in range(36, 97, 12):
        f = 440 * 2 ** ((key - 69) / 12)
        d = 0.1555 * 2 ** (-(key - 36) / half - narrow / 16)
        r, b = d / 2, share * math.pi * d
        h = cut * b
        t = math.tan(math.pi * cut / 4)
        mass = AIR.rho * (4 / (math.pi * b) * math.log(0.5 * t + 0.5 / t) + 0.82 / (math.pi * r))
        l = AIR.c / (2 * f) - 0.6133 * r - mass * math.pi * r * r / AIR.rho
        for _ in range(5):
            pipe = M.Flute(AIR, [(0, r), (l, r)], [])
            total = lambda g: pipe.down(g, []) + 2j * np.pi * g * mass + (2 * np.pi * g) ** 2 * AIR.rho / (4 * math.pi * AIR.c)
            _, cents, q = M.resonance(total, f, 100)
            l += AIR.c / 2 * (1 / f - 1 / (f * 2 ** (cents / 1200)))
        higher = [M.resonance(total, n * f, 130)[1] for n in (2, 3, 4)]
        w = np.array([2 * math.pi * f])
        mouth = -1 / total(np.array([f]))[0]
        g = M.gamma(AIR, r, w)[0]
        zc = AIR.rho * AIR.c / (math.pi * r * r)
        p_in = pipe.down(np.array([f]), [])[0] * -mouth
        end = -mouth * np.cosh(g * l) - p_in / zc * np.sinh(g * l)
        k = w[0] / AIR.c
        flow = math.sqrt(abs(mouth) ** 2 + abs(end) ** 2 + 2 * (mouth * np.conj(end)).real * math.sin(k * l) / (k * l))
        levels.append(20 * math.log10(AIR.rho * f * flow / 2 / 2e-5))
        ising = math.sqrt(2 * 700 * 0.4e-3 / (AIR.rho * h ** 3)) / f
        print(f"  {key:3d} {1e3 * d:7.1f} {1e3 * b:6.1f} {1e3 * h:5.1f} {1e3 * l:8.1f}   {q:4.0f}   " + " ".join(f"{x:+4.0f}" for x in higher) + f"   {levels[-1]:5.1f}   {ising:4.2f}")
    print(f"  level per octave {np.polyfit(range(len(levels)), levels, 1)[0]:+.1f} dB")
