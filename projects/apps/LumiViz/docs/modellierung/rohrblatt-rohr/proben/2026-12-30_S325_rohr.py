"""Bore with tone holes as transfer matrices, vectorized over the frequency (37-3); the formulas of 2026-12-30_S325_tonloch_bezug.py.

points [(x, r)] and holes [dict(x, b, h, open, extra)] in m, ascending. `peaks` refines each peak with a parabola and gives the Q.
"""
import numpy as np


class Air:
    def __init__(self, celsius=26.85):
        d = celsius - 26.85
        self.c = 347.23 * (1 + 0.00166 * d)
        self.rho = 1.1769 * (1 - 0.00335 * d)
        self.eta = 1.846e-5 * (1 + 0.0025 * d)
        self.sqpr, self.gam = 0.8410, 1.4017


def mul(m, e):
    a, b, c, d = m
    return a * e[0] + b * e[2], a * e[1] + b * e[3], c * e[0] + d * e[2], c * e[1] + d * e[3]


def gamma(r, w, air):
    rv = r * np.sqrt(w * air.rho / air.eta)
    return 1j * w / air.c * (1 + (1 - 1j) * (1 + (air.gam - 1) / air.sqpr) / (np.sqrt(2) * rv))


def hole(R, q, w, air):
    b, h = q["b"], q["h"]
    k, d, zh = w / air.c, min(b / R, 1.0), air.rho * air.c / (np.pi * b * b)
    t = h + b * d / 8 * (1 + 0.207 * d ** 3)
    ts = b * (0.82 - 0.193 * d - 1.09 * d ** 2 + 1.27 * d ** 3 - 0.71 * d ** 4)
    f = np.tanh(1.84 * t / b)
    ta = -b * d * d / (1.78 * (f if q["open"] else 1 / f) + 0.94 + 0.54 * d + 0.285 * d * d)
    g = gamma(b, w, air) * t
    if q["open"]:
        tr = b * (0.822 - 0.47 * (b / (R + h)) ** 0.8) + q.get("extra", 0.0)
        zs = zh * np.tanh(g + (k * b) ** 2 / 4 + 1j * k * tr)
    else:
        # q["pad"]: absorption of the closed pad, admittance as a share of that of a free wave over its area, full above 250 Hz
        zs = 1 / (np.tanh(g) / zh + q.get("pad", 0.0) * np.minimum(w / (2 * np.pi * 250), 1.0) / zh)
    zs = zs + 1j * zh * k * ts
    za = 1j * w * air.rho * ta / (np.pi * R * R)
    q4 = za / (4 * zs)
    n = 1 - q4
    return (1 + q4) / n, za / n, 1 / (zs * n), (1 + q4) / n


def end(r, w, air):
    x = (w / air.c * r) ** 2
    m = (1 + 0.8 * x) / (1 + 1.3 * x + 0.266 * x ** 2 + 0.0263 * x ** 3)
    l = r * 0.6133 * (1 + 0.0599 * x) / (1 + 0.238 * x - 0.0153 * x ** 2 + 0.0015 * x ** 3)
    R = -m * np.exp(-2j * w / air.c * l)
    return air.rho * air.c / (np.pi * r * r) * (1 + R) / (1 - R)


def impedance(points, holes, f, air=None, volume=0.0, step=4e-3):
    air = air or Air()
    f = np.asarray(f, float)
    w = 2 * np.pi * f
    x, r = np.array(points).T
    cuts = sorted(set(x) | {q["x"] for q in holes})
    m = (np.ones_like(w, complex), 0j * w, 0j * w, np.ones_like(w, complex))
    at = {}
    for q in holes:
        at.setdefault(q["x"], []).append(q)

    def radius(p, side):
        i = np.searchsorted(x, p, "right" if side > 0 else "left")
        i = min(max(i, 1), len(x) - 1)
        return r[i - 1] + (r[i] - r[i - 1]) * (p - x[i - 1]) / (x[i] - x[i - 1]) if x[i] > x[i - 1] else r[i]

    for x0, x1 in zip(cuts[:-1], cuts[1:]):
        for q in at.get(x0, []):
            m = mul(m, hole(radius(x0, 1), q, w, air))
        r0, r1 = radius(x0, 1), radius(x1, -1)
        n = 1 if abs(r0 - r1) < 1e-9 else int(np.ceil((x1 - x0) / step))
        for i in range(n):
            rr = r0 + (i + 0.5) / n * (r1 - r0)
            g, z = gamma(rr, w, air) * (x1 - x0) / n, air.rho * air.c / (np.pi * rr * rr)
            ch, sh = np.cosh(g), np.sinh(g)
            m = mul(m, (ch, z * sh, sh / z, ch))
    zl = end(r[-1], w, air)
    z = (m[0] * zl + m[1]) / (m[2] * zl + m[3])
    return with_volume(z, f, volume, air)


def with_volume(z, f, volume, air=None):
    air = air or Air()
    return z / (1 + 2j * np.pi * np.asarray(f) * volume / (air.rho * air.c ** 2) * z)


def peaks(f, z, count=3, low=0.0):
    """(Hz, |Z|, Q) of the first peaks above `low`."""
    a = np.abs(z)
    out = []
    for k in range(1, len(a) - 1):
        if a[k] > a[k - 1] and a[k] >= a[k + 1] and f[k] > low:
            window = a[(f > f[k] * 0.93) & (f < f[k] * 1.07)]
            if a[k] < window.max():
                continue
            y0, y1, y2 = np.log(a[k - 1 : k + 2])
            d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)
            top = np.exp(y1 - 0.25 * (y0 - y2) * d)
            i = j = k
            while i > 0 and a[i] > top / 2 ** 0.5:
                i -= 1
            while j < len(a) - 1 and a[j] > top / 2 ** 0.5:
                j += 1
            at = lambda u, v: f[u] + (f[v] - f[u]) * (top / 2 ** 0.5 - a[u]) / (a[v] - a[u])
            width = at(j - 1, j) - at(i, i + 1) if a[i] < top / 2 ** 0.5 and a[j] < top / 2 ** 0.5 else np.inf
            out.append((f[k] + d * (f[k + 1] - f[k]), top, (f[k] + d * (f[k + 1] - f[k])) / width))
            if len(out) == count:
                break
    return out


def cents(a, b):
    return 1200 * np.log2(a / b)


def key_hz(k):
    return 440 * 2 ** ((k - 69) / 12)


def unsw(folder, name):
    """{label: Z} and the frequencies of a file of the UNSW (stays outside of the repository); cached beside the file as .npz."""
    import pathlib

    cache = pathlib.Path(folder) / (name + ".npz")
    if not cache.exists():
        import openpyxl

        book = openpyxl.load_workbook(pathlib.Path(folder) / (name + ".xlsx"), read_only=True, data_only=True)
        got = []
        for sheet in ("real", "imaginary"):
            rows = list(book[sheet].iter_rows(values_only=True))
            got.append(np.array([q for q in rows[1:] if q[0] is not None], float))
            head = rows[0]
        np.savez(cache, head=np.array(head[1:], str), f=got[0][:, 0], z=(got[0] + 1j * got[1])[:, 1:])
    d = np.load(cache)
    return d["f"], {h: d["z"][:, i] for i, h in enumerate(d["head"])}
