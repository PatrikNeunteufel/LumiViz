"""The mouth as a second open end (38-2): resonances per fingering of folk flute, Boehm flute, alto recorder and shakuhachi.

Usage: python 2027-01-01_S327_mund_und_griffe.py folk | shakuhachi
       python 2027-01-01_S327_mund_und_griffe.py flute <Cfoot.xlsx>                      (UNSW, local only)
       python 2027-01-01_S327_mund_und_griffe.py recorder <folder Musikmuseet_CL417_...>  (local only, FL4-1 a)

All formulas vectorised over frequency, SI units. Sources:
  losses, open and closed holes   Debut, Kergomard & Laloe 2005 (as in 37-2), cross checked with the probe of S325
  open hole under a hanging pad   Dalmont et al. 2001 eqs. (48), (51), (52), as in Dickens 2007 (Woodwind.c, openKeyedHoleLoadZ)
  finger in a closed hole         Dickens 2007: the hole gets shorter by 0.76 b^2 / a
  mouth hole                      side hole next to the closed end; lips and face as the pipe of Wolfe et al. 2001; Dickens 2007 to compare
  window of a recorder            Ernoult & Fabre 2017 eqs. (28) to (30)
  end                             Silva et al. 2009 Tab. 1
"""
import importlib.util
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
TABLES = HERE.parent / "recherche"
ETA, SQPR, GAM = 1.846e-5, 0.8410, 1.4017


class Air:
    def __init__(self, celsius, humid=False):
        self.c = 331.45 * math.sqrt(1 + celsius / 273.15) * (1.0013 if humid else 1)
        self.rho = 1.2929 * 273.15 / (273.15 + celsius) * (0.995 if humid else 1)


def load(path, argv=()):
    """Another probe as a module, without its output."""
    import contextlib
    import io
    spec = importlib.util.spec_from_file_location(path.stem.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    old, sys.argv = sys.argv, [str(path), *argv]
    with contextlib.redirect_stdout(io.StringIO()):
        spec.loader.exec_module(module)
    sys.argv = old
    return module


def gamma(air, r, w):
    rv = r * np.sqrt(w * air.rho / ETA)
    return 1j * w / air.c * (1 + (1 - 1j) * (1 + (GAM - 1) / SQPR) / (np.sqrt(2) * rv))


def through(air, r, l, w, z):
    """Impedance in front of a cylinder that is loaded with z."""
    zc, t = air.rho * air.c / (math.pi * r * r), np.tanh(gamma(air, r, w) * l)
    return zc * (z + zc * t) / (zc + z * t)


def cone(air, r0, r1, l, w, z, step=0.5e-3):
    n = max(1, math.ceil(l / step)) if r0 != r1 else 1
    for i in reversed(range(n)):
        z = through(air, r0 + (i + 0.5) / n * (r1 - r0), l / n, w, z)
    return z


def silva(air, r, w):
    """(|R|, end length) of a pipe without flange."""
    k2 = (w / air.c * r) ** 2
    m = (1 + 0.8 * k2) / (1 + 1.3 * k2 + 0.266 * k2 ** 2 + 0.0263 * k2 ** 3)
    l = r * 0.6133 * (1 + 0.0599 * k2) / (1 + 0.238 * k2 - 0.0153 * k2 ** 2 + 0.0015 * k2 ** 3)
    return m, l


def radiation(air, r, w):
    m, l = silva(air, r, w)
    R = -m * np.exp(-2j * w / air.c * l)
    return air.rho * air.c / (math.pi * r * r) * (1 + R) / (1 - R)


def pad_length(b, pad, q, height, wall=0.0, thickness=0.0):
    """Extra end length of an open hole under a hanging pad (Dalmont et al. 2001), with the 0.1 b of Dickens."""
    extra = b / (3.5 * (height / b) ** 0.8 * (height / b + 3 * wall / b) ** -0.4 + 30 * (height / pad) ** 2.6) + 0.1 * b
    if q > 0:
        d = 1.64 * b / q - 0.15 * b / pad - 1.1 + thickness * b / q ** 2
        extra /= 1 + 5 * d ** -1.35 * (height / b) ** -0.2
    return extra


def at_hole(air, R, hole, w, z):
    """Impedance in front of a side hole; hole = dict(b, h, open, pad=(radius, hole in it, height) | None, finger=bool)."""
    b, h = hole["b"], hole["h"]
    k, d, zh = w / air.c, b / R, air.rho * air.c / (math.pi * b * b)
    if not hole["open"] and hole.get("finger"):
        h = max(h - 0.76 * d * b, 0.0)
    t = h + b * d / 8 * (1 + 0.207 * d ** 3)
    ts = b * (0.82 - 0.193 * d - 1.09 * d ** 2 + 1.27 * d ** 3 - 0.71 * d ** 4)
    f = math.tanh(1.84 * t / b)
    ta = -b * d * d / (1.78 * (f if hole["open"] else 1 / f) + 0.94 + 0.54 * d + 0.285 * d * d)
    if hole["open"]:
        tr = b * (0.822 - 0.47 * (b / (R + h)) ** 0.8)
        if hole.get("pad"):
            tr += pad_length(b, *hole["pad"])
        zs = zh * np.tanh(gamma(air, b, w) * t + (k * b) ** 2 / 4 + 1j * k * tr)
    else:
        zs = zh / np.tanh(gamma(air, b, w) * t)
    zs = zs + 1j * zh * k * ts
    za = 1j * w * air.rho * ta / (math.pi * R * R)
    return za / 2 + 1 / (1 / (zs - za / 4) + 1 / (z + za / 2))


class Flute:
    """points [(x, r)], holes [dict(x, b, h, ...)] ascending; x from the mouth; a step is two points at one place."""

    def __init__(self, air, points, holes, end_open=True):
        self.air, self.points, self.holes = air, points, holes

    def down(self, f, open_, from_=0.0):
        """Input impedance below the mouth; `open_`: one bool per hole."""
        air, w = self.air, 2 * np.pi * np.asarray(f, float)
        z = radiation(air, self.points[-1][1], w)
        for (xa, ra), (xb, rb) in reversed(list(zip(self.points[:-1], self.points[1:]))):
            if xb <= xa:
                continue
            at = lambda x: ra + (x - xa) / (xb - xa) * (rb - ra)
            x = xb
            for i in reversed([i for i, h in enumerate(self.holes) if xa <= h["x"] < xb]):
                h = self.holes[i]
                z = cone(air, at(h["x"]), at(x), x - h["x"], w, z)
                z = at_hole(air, at(h["x"]), dict(h, open=open_[i]), w, z)
                x = h["x"]
            z = cone(air, ra, at(x), x - xa, w, z)
        return z


def resonance(total, goal, span=250, step=4):
    """Minimum of |total(f)| next to `goal`: (f, cents against the goal, quality factor)."""
    c = np.arange(-span, span + 1, step)
    f = goal * 2 ** (c / 1200)
    a = np.abs(total(f))
    low = [i for i in range(1, len(a) - 1) if a[i] <= a[i - 1] and a[i] <= a[i + 1]]
    if not low:
        return float("nan"), float("nan"), float("nan")
    i = min(low, key=lambda i: abs(c[i]))
    p = np.polyfit([-step, 0, step], a[i - 1:i + 2] ** 2, 2)
    cents = c[i] - p[1] / (2 * p[0])
    # Z ~ R (1 + 2j Q (f - f0) / f0): slope of the imaginary part over the real part
    f0 = goal * 2 ** (cents / 1200)
    z = total(np.array([f0 * 0.999, f0, f0 * 1.001]))
    q = (z[2].imag - z[0].imag) / 0.002 / (2 * z[1].real)
    return f0, cents, q


def summary(name, cents):
    c = np.array([x for x in cents if np.isfinite(x)])
    print(f"  {name}: n = {len(c)}, mean {c.mean():+.1f}, spread {c.std():.1f}, largest {c[np.argmax(abs(c - c.mean()))]:+.0f} cents")


# ---------------------------------------------------------------------------------------------------- folk flute
# grip (hole 1 next to the mouth, X closed), number of the resonance; deviations in cents read off Fig. 6 (+-1):
# 1D model of the authors with their window impedance, 3D finite elements (both against A4 = 440 Hz), played (against 443.9 Hz)
FOLK = [("A4", 69, "XXXXXX", -19, -20.7, -25), ("B4", 71, "XXXXXO", -6.5, -1.8, 8.5), ("C#5", 73, "XXXXOO", -5.5, 0, 4.5),
        ("D5", 74, "XXXOOO", -3, -2, 7.5), ("E5", 76, "XXOOOO", 4.3, 8.8, 23.5), ("F#5", 78, "XOOOOO", -13.5, -9, 18.7),
        ("G#5", 80, "OOOOOO", -6.5, -1.3, 30.7), ("A5", 81, "OXXXXX", 2, -2, 5), ("B5", 83, "XXXXXO", -9.7, -2.3, -1.8),
        ("C#6", 85, "XXXXOO", -9, -0.3, -2.3), ("D6", 86, "XXXOOO", -6.5, -2.3, -1.4), ("E6", 88, "XXOOOO", -5.7, 3.2, 1.5),
        ("F#6", 90, "XOOOOO", -23.3, -14.2, -14.5), ("G#6", 92, "OOOOOO", -26, -15.3, -10.2), ("A6", 93, "OXXOOO", 4, 8, 5.2),
        ("B6", 95, "XXOOOO", -53.7, -29.7, -6.8), ("C#7", 97, "XOOOOO", -50, -36.3, -44.7)]
# end correction of the mouth from the finite elements, Fig. 3, read at 0, 2, 4, 6, 8, 10, 12 kHz (+-0.2 mm)
FOLK_FE = ([0, 2000, 4000, 6000, 8000, 10000, 12000], [21.0, 19.3, 15.2, 11.8, 9.6, 8.1, 7.0])


def folk():
    air = Air(27.0)
    t = {(a, b): float(c) for a, b, c in (z.split("\t") for z in (TABLES / "2026-12-31_S327_volksfloete_rucz_2026.tsv")
                                          .read_text("utf-8").splitlines() if not z.startswith(("#", "teil")))}
    L, r0, r1 = t["rohr", "laenge"] / 1e3, t["rohr", "innen_d_oben"] / 2e3, t["rohr", "innen_d_unten"] / 2e3
    wall = lambda x: (t["rohr", "wand_oben"] + x / L * (t["rohr", "wand_unten"] - t["rohr", "wand_oben"])) / 1e3
    W = t["mund", "hoehe"] / 1e3
    parts = load(HERE / "2026-12-31_S327_fenster_und_bak.py").inertance(
        math.atan((t["rohr", "wand_oben"]) / t["mund", "oberlippe"]), t["mund", "ohren"] / 1e3, r0, t["mund", "breite"] / 1e3, W)
    print("window after Ernoult & Fabre (edge, bend, radiation) as length of the bore:",
          " ".join(f"{1e3 * m / 1.2 * math.pi * r0 ** 2:.1f}" for m in parts), "mm; finite elements 21.0 mm, Fig. 3 gives 34.6 for the model")
    for closed in ("wall", "1.5 mm"):
        for place in (0.0, W / 2, W):  # where the end correction counts from: lower lip, middle, upper lip
            holes = []
            for i in range(1, 7):
                x = t[f"loch{i}", "abstand"] / 1e3
                holes.append(dict(x=x - place, b=t[f"loch{i}", "d"] / 2e3, h=wall(x)))
            points = [(0.0, r0 + place / L * (r1 - r0)), (L - place, r1)]
            rows = []
            for note, key, grip, tmm, fem, played in FOLK:
                flute = Flute(air, points, [dict(h, h=h["h"] if g == "O" or closed == "wall" else 1.5e-3) for h, g in zip(holes, grip)])

                def total(f):
                    w = 2 * np.pi * f
                    l = np.interp(f, *FOLK_FE) / 1e3
                    return flute.down(f, [g == "O" for g in grip]) + 1j * air.rho * air.c / (math.pi * r0 ** 2) * np.tan(w / air.c * l)
                goal = 440 * 2 ** ((key - 69) / 12)
                f0, cents, q = resonance(total, goal * 2 ** (fem / 1200), 120)
                rows.append((note, grip, f0, cents + fem, tmm, fem, played, q))
            d = np.array([r[3] for r in rows])
            print(f"closed hole {closed}, from {1e3 * place:.1f} mm behind the lower lip: against 1D model "
                  f"{np.mean(d - [r[4] for r in rows]):+.1f} (spread {np.std(d - [r[4] for r in rows]):.1f}), against finite elements "
                  f"{np.mean(d - [r[5] for r in rows]):+.1f} (spread {np.std(d - [r[5] for r in rows]):.1f})")
            if closed == "1.5 mm" and place == 0.0:
                best = rows
    print("\nlower lip, closed 1.5 mm; cents: calculated | 1D model | finite elements | played (443.9 Hz) | Q")
    for r in best:
        print(f"  {r[0]:4s} {r[1]} {r[2]:7.1f} Hz {r[3]:+6.1f} {r[4]:+6.1f} {r[5]:+6.1f} {r[6]:+6.1f}  Q {r[7]:4.1f}")


# ---------------------------------------------------------------------------------------------------- shakuhachi
# Yoshikawa & Kajiwara 2015: bore (from the foot, mm), holes 1 to 5, end correction of the embouchure, played frequencies (Table 1)
SHAKU_BORE = [(0, 17.8), (60, 15.6), (119, 16.2), (171, 16.2), (200, 17.0), (320, 17.6), (350, 18.4), (390, 18.8), (430, 18.8), (460, 18.0),
              (490, 18.0), (540, 20.3)]
SHAKU_HOLES = [(119, 10, 7.7), (171, 10, 7.2), (220, 9.8, 7.4), (284, 10, 7.0), (320, 10, 9.4)]
SHAKU = {"A": ("OOOXX", 37.1, [444, 898, 1322, 1903]), "B": ("XOOXX", 43.1, [433, 853, 1475, 1856]), "C": ("XXOXX", 33.9, [426, 920, 1273, 1834]),
         "D": ("OOOOO", 44.7, [587, 1170]), "E": ("OOOXO", 48.4, [569, 1318, 1928]), "F": ("XOXOO", 35.5, [591, 1244, 1852]),
         "G": ("XXXXO", 41.6, [600, 1207, 1828])}


# resonances of the same instrument measured with a loudspeaker at 26.9 C (section 3.2): only the modes that are also calculated there
SHAKU_MEASURED = {"D": [591, 1185], "E": [1316, 1951], "F": [602, 1259, 1860], "G": [615, 1234, 1846, 454, 887, 1505]}


def minima(total, top=2200.0):
    f = np.arange(250.0, top, 4.0)
    a = np.abs(total(f))
    return [f[i] for i in range(1, len(f) - 1) if a[i] < a[i - 1] and a[i] <= a[i + 1]]


def shakuhachi():
    air = Air(23.0)
    points = [((540 - x) / 1e3, d / 2e3) for x, d in reversed(SHAKU_BORE)]
    holes = [dict(x=(540 - x) / 1e3, b=d / 2e3, h=h / 1e3) for x, d, h in reversed(SHAKU_HOLES)]
    flute = Flute(air, points, holes)
    r0 = points[0][1]
    for label, fixed in (("end correction per fingering", None), ("one end correction 40.6 mm (mean)", 40.6)):
        all_ = []
        print(label)
        for name, (grip, de, goals) in SHAKU.items():
            l = (fixed or de) / 1e3
            total = lambda f: flute.down(f, [g == "O" for g in reversed(grip)]) + 1j * air.rho * air.c / (math.pi * r0 ** 2) * np.tan(2 * np.pi * f / air.c * l)
            row = [resonance(total, g) for g in goals]
            all_.append([r[1] for r in row])
            print(f"  {name} {grip} " + "  ".join(f"{g:5d} Hz {r[1]:+5.0f} (Q {r[2]:3.0f})" for g, r in zip(goals, row)))
        for k in range(4):
            summary(f"register {k + 1}", [r[k] for r in all_ if len(r) > k])
    warm = Flute(Air(26.9), points, holes)
    print("measured with a loudspeaker, 26.9 C; cents of the calculation with the end correction per fingering | with 40.6 mm")
    for name, goals in SHAKU_MEASURED.items():
        grip, de, _ = SHAKU[name]
        row = []
        for l in (de, 40.6):
            total = lambda f: warm.down(f, [g == "O" for g in reversed(grip)]) + 1j * warm.air.rho * warm.air.c / (math.pi * r0 ** 2) * np.tan(2 * np.pi * f / warm.air.c * l / 1e3)
            row.append([resonance(total, g)[1] for g in goals])
        print(f"  {name} " + "  ".join(f"{g} Hz {a:+.0f} | {b:+.0f}" for g, a, b in zip(goals, *row)))
    for name in "ABC":
        total = lambda f: flute.down(f, [g == "O" for g in reversed(SHAKU[name][0])]) + 1j * air.rho * air.c / (math.pi * r0 ** 2) * np.tan(2 * np.pi * f / air.c * 40.6e-3)
        print(f"  {name}: all minima", " ".join(f"{v:.0f}" for v in minima(total)), "Hz")


# ---------------------------------------------------------------------------------------------------- Boehm flute
def flute_table():
    rows = [z.split("\t") for z in (TABLES / "2026-12-31_S327_querfloete_masse_dickens_2007.tsv").read_text("utf-8").splitlines()
            if not z.startswith(("#", "teil"))]
    num = lambda s: float(s) / 1e3
    points, holes = [], []
    for r in rows:
        if r[0] == "rohr" and r[1] != "Kork":
            a, b = (num(r[2]), num(r[4])), (num(r[3]), num(r[5]))
            points += [a, b] if not points or points[-1] != a else [b]
        elif r[0] == "loch":
            holes.append(dict(x=num(r[2]), b=num(r[4]), h=num(r[6]), pad=(num(r[7]), num(r[8]), num(r[9])), name=r[1]))
    return points, holes


CORK, HOLE_IN, HOLE_OUT, RISER, LIPS = (8.53e-3, 8.4e-3, 17.5e-3), 6.4e-3, 5.7e-3, 4.4e-3, (3.9e-3, 6.0e-3)


def mouth_hole(air, w, down, scale=1.0, dickens=False):
    """Impedance at the outside of the mouth hole: a side hole next to the closed end, widening towards the bore (formulas of 37-2).
    `dickens` adds the terms he fitted: the hole starts at the free opening of 3.9 mm, and 0.5 b^3 / a^2 more length inside."""
    a, b, d = CORK[0] * scale, HOLE_IN * scale, HOLE_IN / CORK[0]
    r = math.sqrt(CORK[0] * CORK[1]) * scale
    up = air.rho * air.c / (math.pi * r * r) / np.tanh(gamma(air, r, w) * CORK[2] * scale)
    za = 1j * w * air.rho * -b * d * d / (1.78 + 0.94 + 0.54 * d + 0.285 * d * d) / (math.pi * a * a)
    z = 1 / (1 / (down + za / 2) + 1 / (up + za / 2))
    inner = b * (0.82 - 1.4 * d ** 2 + 0.75 * d ** 2.7) + (0.5 * b * d ** 2 if dickens else 0)
    z = z + 1j * w * air.rho * inner / (math.pi * b * b)
    outer = (LIPS[0] if dickens else HOLE_OUT) * scale
    return cone(air, outer, b, RISER * scale + b * d * (1 + 0.207 * d ** 3) / 8, w, z, 0.2e-3)


def lips(air, w, z, length=None, scale=1.0):
    """The pipe that stands for lips and face (Wolfe et al. 2001, section 3.4): r 3.9 mm, 6.0 mm long."""
    return through(air, LIPS[0] * scale, (length or LIPS[1]) * scale, w, z)


def flute(cfoot):
    old = load(HERE / "2026-12-31_S327_querfloete_impedanz.py")
    f, z = old.measured(cfoot)
    air = Air(25.0, humid=True)
    points, holes = flute_table()
    for label, pads, dickens in (("side hole and pipe of the impedance head, no pads", False, False), ("the same with pads", True, False),
                                 ("with the two additions of Dickens, pads", True, True)):
        flute_ = Flute(air, points, [dict(h, pad=h["pad"] if pads else None) for h in holes])
        rows = []
        for n, o in old.OPEN.items():
            open_ = [any(abs(h["x"] * 1e3 - v) < (0.1 if v == 352 else 0.6) for v in o) for h in holes]
            total = lambda g: lips(air, 2 * np.pi * g, mouth_hole(air, 2 * np.pi * g, flute_.down(g, open_), dickens=dickens))
            rows.append((n, [resonance(total, g, 200)[1] for g in old.minima(f, z[n])]))
        print(label)
        for k in range(3):
            summary(f"minimum {k + 1}", [r[k] for _, r in rows if len(r) > k])


# ---------------------------------------------------------------------------------------------------- alto recorder
def recorder(folder):
    folder = pathlib.Path(folder)
    rows = [z.split("\t") for z in (folder / "2026-12-31_S327_altblockfloete_masse_cl417.tsv").read_text("utf-8").splitlines() if not z.startswith("#")]
    bore = [(float(r[2]) / 1e3, float(r[5]) / 2e3) for r in rows if r[0] == "bohrung" and r[1] != "ende"]
    head = {r[1]: float(r[5]) / 1e3 for r in rows if r[0] == "kopf"}
    W, H = head["fenster_laenge_W"], head["fenster_breite"]
    x0 = head["kernspalt_ende_x"]
    end = next(float(r[2]) / 1e3 for r in rows if r[:2] == ["bohrung", "ende"])
    tuning = [z.split("\t") for z in (folder / "2026-12-31_S327_altblockfloete_stimmung_cl417.tsv").read_text("utf-8").splitlines()
              if not z.startswith(("#", "note"))]
    window = load(HERE / "2026-12-31_S327_fenster_und_bak.py").inertance

    def run(celsius=20.0, place=0.0, finger=True, undercut=0.0, thumb=1.5e-3, mass=1.0):
        air = Air(celsius)
        o = x0 + place * W
        points = [(0.0, bore[0][1])] + [(x - o, r) for x, r in bore if x > o] + [(end - o, bore[-1][1])]
        holes = [dict(x=float(r[2]) / 1e3 - o, b=float(r[5]) / 2e3, h=float(r[6]) / 1e3, finger=finger) for r in rows if r[0] == "loch"]
        m = mass * sum(window(math.radians(15), 5.6e-3, bore[0][1], H, W)) * air.rho / 1.2
        out = []
        for note, _, _, pa, grip, _, freq, _ in tuning:
            hs = [dict(h) for h in holes]
            for h in hs:
                h["b"] += undercut / 2
            if "Ø" in grip:
                hs[0]["b"] = thumb
            fl = Flute(air, points, hs)
            open_ = [str(i) not in grip for i in range(len(hs))]
            total = lambda f: fl.down(f, open_) + 2j * np.pi * f * m
            f0, cents, q = resonance(total, float(freq), 200)
            theta = math.sqrt(2 * float(pa) / air.rho) / (float(freq) * W)
            out.append((note, grip, cents, q, theta, "Ø" in grip or note == "g#''"))
        return out

    base = dict()
    for label, change in (("20 C, length from the block, fingers in the holes", {}), ("no fingers in the holes", dict(finger=False)),
                          ("25 C", dict(celsius=25.0)), ("30 C", dict(celsius=30.0)), ("length from the middle of the window", dict(place=0.5)),
                          ("undercut: holes 0.5 mm wider", dict(undercut=0.5e-3)), ("window inertance - 20 %", dict(mass=0.8)),
                          ("window inertance - 40 %", dict(mass=0.6)), ("thumb half open d 2 mm", dict(thumb=1e-3)), ("thumb half open d 4 mm", dict(thumb=2e-3))):
        r = run(**{**base, **change})
        low, high = [x[2] for x in r if not x[5]], [x[2] for x in r if x[5]]
        print(f"  {label:50s} register 1 {np.mean(low):+5.0f} ({np.std(low):3.0f})   register 2 {np.mean(high):+5.0f} ({np.std(high):3.0f})   step {np.mean(high) - np.mean(low):4.0f}")

    # the jet: in phase with the resonance when its transit takes half a period (jet drive, Verge 1997), c_p = share of the jet velocity
    print("\njet: played minus resonance = 1200 / ln 2 * tan(phi) / (2 Q), phi = pi - 2 pi / (theta c_p), limited to 75 degrees")
    for celsius in (20.0, 25.0):
        r = run(celsius=celsius)
        seen = np.array([-x[2] for x in r])
        print(f"  {celsius} C: correlation of played minus resonance with theta {np.corrcoef(seen, [x[4] for x in r])[0, 1]:.2f}")
        for cp in (0.3, 0.35, 0.4, 0.45, 0.5):
            phi = np.array([min(math.pi - 2 * math.pi / (x[4] * cp), math.radians(75)) for x in r])
            jet = 1200 / math.log(2) * np.tan(np.maximum(phi, -math.radians(75))) / (2 * np.array([x[3] for x in r]))
            rest = seen - jet
            first = np.array([not x[5] for x in r])
            print(f"    c_p {cp:.2f}: jet register 1 {jet[first].mean():+4.0f}, register 2 {jet[~first].mean():+4.0f}; rest {rest.mean():+4.0f}, spread {rest.std():3.0f}, "
                  f"registers {rest[first].mean():+4.0f} / {rest[~first].mean():+4.0f}")
    print("\nnote, grip, resonance against played, Q, theta (20 C)")
    for note, grip, cents, q, theta, _ in run():
        print(f"  {note:6s} {grip:10s} {cents:+5.0f}  Q {q:4.1f}  theta {theta:4.1f}")


if __name__ == "__main__":
    {"folk": folk, "shakuhachi": shakuhachi, "flute": flute, "recorder": recorder}[sys.argv[1]](*sys.argv[2:])
