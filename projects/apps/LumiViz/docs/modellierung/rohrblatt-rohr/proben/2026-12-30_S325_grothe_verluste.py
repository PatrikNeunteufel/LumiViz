"""Losses: thin tube and crook of Grothe 2014 (Fig. 2.14 a, c), the first-order wavenumber against Zwikker-Kosten; Q on a fine grid."""
import numpy as np
from scipy.special import jv

C, RHO, ETA, PR, GAM = 343.2, 1.2041, 1.8205e-5, 0.71, 1.4


def cyl(r, l, w, model):
    s = np.pi * r * r
    rv = r * np.sqrt(w * RHO / ETA)
    if model == "first":
        g = 1j * w / C * (1 + (1 - 1j) * (1 + (GAM - 1) / PR ** .5) / (2 ** .5 * rv))
        zc = RHO * C / s
    else:
        F = lambda x: 2 * jv(1, x * (-1j) ** .5) / (x * (-1j) ** .5 * jv(0, x * (-1j) ** .5))
        z = 1j * w * RHO / s / (1 - F(rv))
        y = 1j * w * s / (RHO * C * C) * (1 + (GAM - 1) * F(rv * PR ** .5))
        g, zc = np.sqrt(z * y), np.sqrt(z / y)
    c, h = np.cosh(g * l), np.sinh(g * l)
    return c, zc * h, h / zc, c


def z_in(points, f, model, volume=0.0, step=5e-3):
    w = 2 * np.pi * f
    a, b, c, d = 1, 0, 0, 1
    for (x0, r0), (x1, r1) in zip(points[:-1], points[1:]):
        if x1 <= x0:
            continue
        n = 1 if r0 == r1 else int(np.ceil((x1 - x0) / step))
        for i in range(n):
            e = cyl(r0 + (i + .5) / n * (r1 - r0), (x1 - x0) / n, w, model)
            a, b, c, d = a * e[0] + b * e[2], a * e[1] + b * e[3], c * e[0] + d * e[2], c * e[1] + d * e[3]
    r = points[-1][1]
    zl = RHO * C / (np.pi * r * r) * ((w / C * r) ** 2 / 4 + 1j * .6133 * w / C * r)
    z = (a * zl + b) / (c * zl + d)
    return z / (1 + 1j * w * volume / (RHO * C * C) * z)


def peaks(points, model, lo, hi, volume=0.0, df=.1):
    f = np.arange(lo, hi, df)
    z = abs(z_in(points, f, model, volume))
    out = []
    for k in range(1, len(z) - 1):
        if z[k] > z[k - 1] and z[k] >= z[k + 1]:
            g = z[k] / 2 ** .5
            i = j = k
            while i > 0 and z[i] > g:
                i -= 1
            while j < len(z) - 1 and z[j] > g:
                j += 1
            out.append("%.1f/%.0f/Q%.1f" % (f[k], z[k] / 1e6, f[k] / (f[j] - f[i])))
    return out


for model in ("first", "exact"):
    print(model, "tube", *peaks([(0, .0021), (1.002, .0021)], model, 40, 800))
    print(model, "crook", *peaks([(0, .0021), (.328, .0044)], model, 150, 1400))
    print(model, "cone 2.55 m", *peaks([(0, .0021), (.328, .0044), (2.55, .0184)], model, 30, 260))
