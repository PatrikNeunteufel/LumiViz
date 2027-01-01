"""Reference for the unit test of 38-2: mouth and bore in series, from the formulas of the probes (independent of the C++ code).

Usage: python 2027-01-01_S327_mund_bezug.py    prints the rows of test_InstrumentModelsFlutes.cpp
"""
import importlib.util
import math
import pathlib

import numpy as np

HERE = pathlib.Path(__file__).parent


def probe(name):
    spec = importlib.util.spec_from_file_location(name, HERE / f"2027-01-01_S327_{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


G = probe("griffe")
M = G.M


class Air:
    """The air of the library (`airAt`)."""

    def __init__(self, celsius):
        d = celsius - 26.85
        self.c, self.rho = 347.23 * (1 + 0.00166 * d), 1.1769 * (1 - 0.00335 * d)


def outside(air, f):
    return (2 * math.pi * f) ** 2 * air.rho / (4 * math.pi * air.c)


def row(name, label, air, total):
    for hz in (300.0, 700.0, 1500.0, 2900.0):
        z = complex(total(np.array([hz]))[0]) + outside(air, hz)
        print(f'        {{"{name}", {label}, {hz:.1f}, {z.real:.6e}, {z.imag:.6e}}},')


air = Air(26.85)
for name, s, shift in (("flute", 1.0, 0), ("alto_flute", 4 / 3, -5)):
    points, holes = M.flute_table()
    points = [(x * s, r * s) for x, r in points]
    holes = [dict(h, x=h["x"] * s, b=h["b"] * s, h=h["h"] * s, pad=tuple(v * s for v in h["pad"])) for h in holes]
    body = M.Flute(air, points, holes)
    for key in (60, 76, 94) if s == 1 else (69,):
        op = G.open_holes(G.FLUTE[key])
        row(name, key + shift, air, lambda f: M.lips(air, 2 * np.pi * f, M.mouth_hole(air, 2 * np.pi * f, body.down(f, op), s), scale=s))

points = [((540 - x) / 1e3, d / 2e3) for x, d in reversed(M.SHAKU_BORE)]
holes = [dict(x=(540 - x) / 1e3, b=d / 2e3, h=h / 1e3) for x, d, h in reversed(M.SHAKU_HOLES)]
for key, grip in ((62, "XXXXX"), (66, "OhXXX"), (81, "OOOXX")):
    body = M.Flute(air, points, [dict(h, b=h["b"] * (0.5 if g == "h" else 1)) for h, g in zip(holes, reversed(grip))])
    row("shakuhachi", key, air, lambda f: body.down(f, [g in "Oh" for g in reversed(grip)]) + 2j * np.pi * f * air.rho * 0.046 / (math.pi * points[0][1] ** 2))
