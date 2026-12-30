"""Reference for the tone holes of InstrumentModels (37-2): the same formulas written a second time, with numpy.

Usage: python 2026-12-30_S325_tonloch_bezug.py

Prints the input impedance of clarinet, oboe and bassoon (dimensions from Debut et al. 2005 Tab. 3 and from the tables in
../recherche/) for a few hole patterns at a few frequencies. The unit test `test_InstrumentModelsWoodwind.cpp` compares the
library with these numbers. Air: `airAt(26.85)`.

Formulas: Debut, Kergomard & Laloë 2005 eqs. (8), (11)-(15), (25)-(27); mouth: cylindrical flange, Grothe 2014 eq. (2.23);
resistance of the mouth Z_ch (kb)^2 / 4, Noreland et al. 2013 eq. (12); end of the bore: Silva et al. 2009 Tab. 1.
"""
import pathlib

import numpy as np

C, RHO, ETA, SQPR, GAM = 347.23, 1.1769, 1.846e-5, 0.8410, 1.4017
DATA = pathlib.Path(__file__).parent.parent / "recherche"


def gamma(r, w):
    rv = r * np.sqrt(w * RHO / ETA)
    return 1j * w / C * (1 + (1 - 1j) * (1 + (GAM - 1) / SQPR) / (np.sqrt(2) * rv))


def cylinder(r, l, w):
    z, g = RHO * C / (np.pi * r * r), gamma(r, w) * l
    return np.array([[np.cosh(g), z * np.sinh(g)], [np.sinh(g) / z, np.cosh(g)]])


def hole(R, b, h, is_open, w):
    k, d, zh = w / C, b / R, RHO * C / (np.pi * b * b)
    t = h + b * d / 8 * (1 + 0.207 * d ** 3)
    ts = b * (0.82 - 0.193 * d - 1.09 * d ** 2 + 1.27 * d ** 3 - 0.71 * d ** 4)
    f = np.tanh(1.84 * t / b)
    ta = -b * d * d / (1.78 * (f if is_open else 1 / f) + 0.94 + 0.54 * d + 0.285 * d * d)
    if is_open:
        tr = b * (0.822 - 0.47 * (b / (R + h)) ** 0.8)
        zs = zh * np.tanh(gamma(b, w) * t + (k * b) ** 2 / 4 + 1j * k * tr)
    else:
        zs = zh / np.tanh(gamma(b, w) * t)
    zs += 1j * zh * k * ts
    za = 1j * w * RHO * ta / (np.pi * R * R)
    # the T circuit: series za/2, shunt zs - za/4, series za/2
    series = np.array([[1, za / 2], [0, 1]])
    return series @ np.array([[1, 0], [1 / (zs - za / 4), 1]]) @ series


def end(r, w):
    x = (w / C * r) ** 2
    m = (1 + 0.8 * x) / (1 + 1.3 * x + 0.266 * x ** 2 + 0.0263 * x ** 3)
    l = r * 0.6133 * (1 + 0.0599 * x) / (1 + 0.238 * x - 0.0153 * x ** 2 + 0.0015 * x ** 3)
    R = -m * np.exp(-2j * w / C * l)
    return RHO * C / (np.pi * r * r) * (1 + R) / (1 - R)


def impedance(points, holes, volume, f):
    """points [(x, r)], holes [(x, b, h, open)] ascending, all in m."""
    w = 2 * np.pi * f
    xs = sorted(set([p[0] for p in points] + [h[0] for h in holes]))
    m = np.eye(2, dtype=complex)
    for x0, x1 in zip(xs[:-1], xs[1:]):
        for h in holes:
            if h[0] == x0:
                m = m @ hole(radius(points, x0), h[1], h[2], h[3], w)
        r0, r1 = radius(points, x0), radius(points, x1, before=True)
        n = max(1, int(np.ceil((x1 - x0) / 0.25e-3))) if r0 != r1 else 1
        for i in range(n):
            m = m @ cylinder(r0 + (i + 0.5) / n * (r1 - r0), (x1 - x0) / n, w)
    zl = end(points[-1][1], w)
    z = (m[0, 0] * zl + m[0, 1]) / (m[1, 0] * zl + m[1, 1])
    return z / (1 + 1j * w * volume / (RHO * C * C) * z)


def radius(points, x, before=False):
    """At a step the value behind it, with `before` the value in front of it."""
    pairs = list(zip(points[:-1], points[1:]))
    for (xa, ra), (xb, rb) in (reversed(pairs) if not before else pairs):
        if xa <= x <= xb and xb > xa:
            return ra + (x - xa) / (xb - xa) * (rb - ra)
    raise ValueError(x)


def rows(name):
    lines = [x for x in (DATA / name).read_text("utf-8").splitlines() if x and not x.startswith("#")]
    head = lines[0].split("\t")
    return [dict(zip(head, x.split("\t"))) for x in lines[1:]]


def clarinet():
    profile = [(12, 14.8), (89, 14.8), (117.5, 14.6), (117.5, 15.6), (152.5, 14.5), (492.5, 14.5), (526, 15.1), (565, 16.9),
               (578.2, 18.4), (598, 22.2), (664, 60)]
    holes = [((float(p["abstand_mm"]) - 12) / 1000, float(p["radius_mm"]) / 1000, float(p["kamin_mm"]) / 1000, p["loch"])
             for p in rows("2026-12-30_S325_rb21_klarinette_lochfolge.tsv") if p.get("radius_mm")]
    return [((x - 12) / 1000, d / 2000) for x, d in profile], sorted(holes), 0.0


def oboe():
    points = [(float(p["x_mm"]) / 1000, float(p["d_mm"]) / 2000) for p in rows("2026-12-30_S325_rb21_oboe_moennich1055_bohrung.tsv")]
    holes = [(float(p["abstand_mm"]) / 1000, float(p["d_loch_mm"]) / 2000, float(p["kamin_mm"] or 6) / 1000, p["loch"].rstrip("a"))
             for p in rows("2026-12-30_S325_rb21_oboe_moennich1055_loecher.tsv") if p["d_loch_mm"]]
    # the table counts from the tip of the reed; the bore starts behind it (26 mm, d 2.80 mm), the reed is the volume
    points = [(0.0, 1.40e-3)] + [(x - 0.026, r) for x, r in points if x > 0.026]
    return points, sorted((x - 0.026, b, h, n) for x, b, h, n in holes), 0.45e-6


CASES = [("clarinet", clarinet, "", "all closed"), ("clarinet", clarinet, "1 2 3 5 8", "written B3"),
         ("clarinet", clarinet, "1 2 3 24", "written D5"), ("oboe", oboe, "", "all closed"),
         ("oboe", oboe, "22 21 19 16 14 13 12", "G4")]
if __name__ == "__main__":
    for name, make, names, label in CASES:
        points, holes, volume = make()
        chosen = [(x, b, h, n in names.split()) for x, b, h, n in holes]
        assert sum(h[3] for h in chosen) == len(names.split()), names
        for f in (150.0, 440.0, 1000.0, 2500.0):
            z = impedance(points, chosen, volume, f)
            print(f'        {{"{name}", "{label}", {f:.1f}, {z.real:.6e}, {z.imag:.6e}}},')
