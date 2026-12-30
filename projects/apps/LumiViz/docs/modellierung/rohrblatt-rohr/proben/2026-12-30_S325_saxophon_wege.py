"""Tone holes of soprano, alto and tenor saxophone, three ways (37-3).

Usage: python 2026-12-30_S325_saxophon_wege.py <folder with UNSW_Imped*Sax.xlsx> <folder with the svg pages> [fit | built]
       python 2026-12-30_S325_saxophon_wege.py dump      the tables of way 1 for woodwind/Bores.cpp (needs no measurement)
  svg pages: pdftocairo -svg -f 7 -l 7 Petersen_…2020….pdf Peters_7.svg ; -f 8 Colinot -> Colino_8.svg ; -f 4 / 9 Doc -> Doc_Ve_4.svg, Doc_Ve_9.svg

way 1  one hole per semitone: "drawing" = places and radii as drawn, "solved" = the places follow from the pitch, radius = share of the bore
       "built" = solved again with every hole in place (palm keys, register holes, the holes above) and with the pads: woodwind/Bores.cpp
way 2  the same holes moved to the measurement of the UNSW (only with "fit"; prints what is left, never the values — the data are not free)
way 3  effective length: a cone without holes, cut where the first mode is right
Runs well under a minute; the measurement stays outside of the repository.
"""
import importlib.util
import pathlib
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("rohr", HERE / "2026-12-30_S325_rohr.py")
R = importlib.util.module_from_spec(spec)
spec.loader.exec_module(R)

AIR = R.Air(26.85)
CHIMNEY = 4.0  # mm, assumed (metal saxophone)

# written notes of the first register, from low Bb
NOTES = ["Bb3", "B3", "C4", "C#4", "D4", "D#4", "E4", "F4", "F#4", "G4", "G#4", "A4", "Bb4", "B4", "C5", "C#5"]
G = ["B3", "C4", "D4", "E4", "F4", "F#4", "G4"]
OPEN = {"Bb3": [], "B3": ["B3"], "C4": G[:2], "C#4": G[:2] + ["C#4"], "D4": G[:3], "D#4": G[:3] + ["D#4"], "E4": G[:4], "F4": G[:5], "F#4": G[:4] + ["F#4"], "G4": G,
        "G#4": G + ["G#4"], "A4": G + ["A4"], "Bb4": G + ["A4", "Bb4"], "B4": G + ["A4", "bis", "B4"], "C5": G + ["A4", "C5"], "C#5": G + ["A4", "bis", "B4", "C5", "C#5"]}
UNSW_NAME = {"C#4": "Cx4", "D#4": "Dx4", "F#4": "Fx4norm", "G#4": "Gx4", "Bb4": "Ax4norm", "C5": "C5norm", "C#5": "Cx5"}

# tenor: drawing Jensch & Grothe 2021 Fig. 3 (places) and Fig. 4 (radii)
TENOR_BORE = [(0, 6.0), (45, 8.3), (60, 8.3), (62, 6.3), (110, 7.3), (140, 8.4), (200, 9.9), (240, 11.4), (270, 12.5), (320, 13.0), (325, 13.9), (400, 16.1), (480, 18.7),
              (600, 21.8), (710, 23.8), (800, 25.9), (870, 28), (940, 30), (1000, 31), (1070, 32.1), (1140, 34.1), (1220, 37.2), (1310, 40.3), (1360, 43.4), (1425, 47.5), (1443, 54), (1462, 75)]
TENOR = [("R1", 158, 1.0), ("p1", 342, 7.7), ("p2", 365, 7.7), ("R2", 382, 1.0), ("p3", 388, 7.7), ("p4", 409.5, 7.7), ("p5", 440, 7.7), ("C#5", 462.4, 5.45), ("C5", 504, 12.1),
         ("cTr", 516, 12.7), ("B4", 548, 9.9), ("bis", 594, 11.0), ("Bb4", 596, 11.0), ("A4", 635.6, 14.65), ("G#4", 683.5, 11.6), ("G4", 734.8, 14.4), ("F#4", 780, 13.7),
         ("fTr", 785, 16.1), ("F4", 838, 13.4), ("E4", 898.7, 19.05), ("D#4", 969.4, 15.5), ("D4", 1024, 17.75), ("C#4", 1109, 16.3), ("C4", 1187, 21.2), ("B3", 1265.4, 21.0)]

# alto: places Ukshini & Dirckx 2025 Fig. 2 (from the tip of the mouthpiece), bore Petersen et al. 2020 (6.25 mm + 0.028 x from the neck)
ALTO = {"R1": 141, "R2": 310, "C#5": 374, "C5": 398, "B4": 434, "bis": 472.5, "A4": 501, "G#4": 540, "G4": 576, "F#4": 612, "F4": 660, "E4": 701, "D#4": 741, "D4": 771,
        "C#4": 811, "C4": 871, "B3": 920.5}


def radius_at(bore, x):
    return float(np.interp(x, [p[0] for p in bore], [p[1] for p in bore]))


SHARE = {n: b / radius_at(TENOR_BORE, x) for n, x, b in TENOR}


class Sax:
    pad = 0.0

    def __init__(self, name, bore, holes, low_key, volume, chimney=CHIMNEY):
        self.name, self.bore, self.holes, self.low, self.volume, self.chimney = name, bore, holes, low_key, volume, chimney

    def z(self, f, opened, volume=None, bore=None, start=0.0):
        """`start` mm: input behind the mouthpiece."""
        bore = bore or self.bore
        if start:
            bore = [(start, radius_at(bore, start + 1e-6))] + [p for p in bore if p[0] > start]
        q = [dict(x=x / 1e3, b=b / 1e3, h=(6.0 if n[0] == "R" else self.chimney) / 1e3, open=n in opened, pad=self.pad) for n, x, b in sorted(self.holes, key=lambda h: h[1])]
        return R.impedance([(x / 1e3, r / 1e3) for x, r in bore], q, f, AIR, self.volume if volume is None else volume, 5e-3)

    def key(self, note):
        return self.low + NOTES.index(note)


def first(sax, opened, hz, bore=None):
    f = hz * 2 ** np.linspace(-0.25, 0.25, 61)
    p = R.peaks(f, sax.z(f, opened, bore=bore), 1)
    return R.cents(p[0][0], hz) if p else (300.0 if abs(sax.z(f[-1:], opened)[0]) > abs(sax.z(f[:1], opened)[0]) else -300.0)


def root(fun, x0, step):
    """secant with a limit of the step; `fun` falls with x (longer = lower)."""
    a, fa = x0, fun(x0)
    b = a + np.clip(fa / 1200 * 700, -step, step)
    for _ in range(9):
        fb = fun(b)
        if abs(fb) < 0.3:
            return b
        slope = (fb - fa) / (b - a) if b != a else -1.7
        slope = min(slope, -0.3)
        a, fa, b = b, fb, b - np.clip(fb / slope, -step, step)
    return b


def solve(sax, share, target=0.0, spare=()):
    """Low Bb sets the length of the cone, then each hole from the bell upwards the pitch of the first fingering that uses it."""
    scale = sax.scale
    base = list(sax.bore)
    cut = sax.bell_from

    def lengthened(d):
        slope = (base[-1 - sax.bell_points][1] - base[-2 - sax.bell_points][1]) / (base[-1 - sax.bell_points][0] - base[-2 - sax.bell_points][0])
        return [(x + (d if x >= cut else 0), r + (d * slope if x >= cut else 0)) for x, r in base]

    sax.holes = []
    hz = R.key_hz(sax.low)
    d = root(lambda q: first(sax, [], hz, lengthened(q)) - target, 0.0, 60)
    sax.bore = lengthened(d)
    order = ["B3", "C4", "C#4", "D4", "D#4", "E4", "F4", "F#4", "G4", "G#4", "A4", "Bb4", "B4", "C5", "C#5"]
    guess = {n: x for n, x, _ in TENOR}
    for note in order:
        own = {"B4": ["bis", "B4"]}.get(note, [note])
        hz = R.key_hz(sax.key(note))

        def with_hole(x):
            kept = [h for h in sax.holes]
            for n in own:
                xx = x if n == note else x + (guess["bis"] - guess["B4"]) * scale
                kept.append((n, xx, share[n] * radius_at(sax.bore, xx)))
            return kept

        def error(x):
            old, sax.holes = sax.holes, with_hole(x)
            try:
                return first(sax, OPEN[note], hz) - target
            finally:
                sax.holes = old

        x = root(error, sax.offset + guess[note] * scale, 25)
        sax.holes = with_hole(x)
    return d


def table(sax, reference=None, notes=NOTES, bores=None):
    f = np.arange(60 if sax.low < 50 else 120, 1500 if sax.low < 50 else 2600, 1.0)
    rows = {}
    keep = sax.holes
    if bores:
        sax.holes = []
    for n in notes:
        if n not in OPEN or (n in ("Bb4",) and not any(h[0] == "Bb4" for h in keep) and bores is None):
            continue
        opened = [] if bores else OPEN[n]
        p = R.peaks(f, sax.z(f, opened, bore=bores[n] if bores else None), 3)
        if len(p) == 3:
            rows[n] = (R.cents(p[0][0], R.key_hz(sax.key(n))), p[1][0] / p[0][0], p[2][0] / p[0][0], p[0][1] / 1e6, p[1][1] / 1e6, p[2][1] / 1e6, p[0][2])
    sax.holes = keep
    return rows


def measured(folder, file, sax, low):
    f, z = R.unsw(folder, file)
    out = {}
    for n in NOTES:
        name = UNSW_NAME.get(n, n)
        if name not in z and name + "norm" in z:
            name += "norm"
        if name in z:
            p = R.peaks(f, R.with_volume(z[name], f, sax.volume), 3, low=low)
            if len(p) == 3:
                out[n] = (R.cents(p[0][0], R.key_hz(sax.key(n))), p[1][0] / p[0][0], p[2][0] / p[0][0], p[0][1] / 1e6, p[1][1] / 1e6, p[2][1] / 1e6, p[0][2])
    return out


def upper(sax, folder=None, file=None):
    """Second register: register hole R2 up to G#5, R1 above; the palm keys p5 .. p1 for D6 .. F#6 are placed on the second mode."""
    bells = {n: x for n, x, _ in TENOR}
    base = list(sax.holes)
    slot = sax.offset + sax.scale * np.array([bells["R1"], bells["R2"]])
    if any(n == "C#5" for n, _, _ in base):
        near = [x for n, x, _ in base if n == "C#5"][0] - bells["C#5"] * sax.scale
        slot = slot + near - sax.offset
    base = [h for h in base if h[0][0] not in "Rp"] + [("R1", slot[0], 1.0), ("R2", slot[1], 1.0)]
    f0, z0 = R.unsw(folder, file) if folder else (None, {})
    line, m_line, palm = [], [], []
    names = [("D5", "D4"), ("D#5", "D#4"), ("E5", "E4"), ("F5", "F4"), ("F#5", "F#4"), ("G5", "G4"), ("G#5", "G#4"), ("A5", "A4"), ("Bb5", "Bb4"), ("B5", "B4"), ("C6", "C5"), ("C#6", "C#5"),
             ("D6", "p5"), ("D#6", "p4"), ("E6", "p3"), ("F6", "p2")]

    def second(opened, hz, holes):
        keep, sax.holes = sax.holes, holes
        f = hz * 2 ** np.linspace(-0.3, 0.3, 91)
        p = sorted(R.peaks(f, sax.z(f, opened), 3), key=lambda q: -q[1])
        sax.holes = keep
        return R.cents(p[0][0], hz) if p else 300.0

    for i, (name, low) in enumerate(names):
        hz = R.key_hz(sax.low + 16 + i)
        if low[0] != "p":
            e = second(OPEN[low] + ["R2" if i < 7 else "R1"], hz, base)
        else:
            x = ([q for q in base if q[0] == "C#5"][0][1]) - 14 * sax.scale * (1 + len(palm))
            opened = OPEN["C#5"] + palm + [low, "R1"]
            put = lambda at: base + [(low, at, 0.53 * radius_at(sax.bore, at))]
            x = root(lambda at: second(opened, hz, put(at)), x, 12)
            base, palm, e = put(x), palm + [low], second(opened, hz, put(x))
            line.append("%s at %.0f" % (low, x))
        line.append("%s %+.0f" % (name, e))
        label = name.replace("#", "x").replace("Bb", "Ax")
        label = label if label in z0 else label + "norm"
        if label in z0:
            w = (f0 > hz * 0.8) & (f0 < hz * 1.25)
            p = sorted(R.peaks(f0[w], R.with_volume(z0[label][w], f0[w], sax.volume), 3), key=lambda q: -q[1])
            if p:
                m_line.append("%s %+.0f" % (name, R.cents(p[0][0], hz)))
    print("  second register, cents:", ", ".join(line))
    if m_line:
        print("  second register, measured:", ", ".join(m_line))
    return base


def compare(title, rows, ref=None):
    """Deviation from the reference: f1 in cents, f2/f1 and f3/f1 in cents, heights in dB (mean and largest)."""
    print("\n" + title)
    d = []
    for n, r in rows.items():
        t = "  %-4s f1 %+5.0f  f2/f1 %.3f  f3/f1 %.3f  %4.0f %4.0f %4.0f MPa  Q %3.0f" % (n, *r)
        if ref and n in ref:
            m = ref[n]
            e = (r[0] - m[0], R.cents(r[1], m[1]), R.cents(r[2], m[2]), *(20 * np.log10(r[i] / m[i]) for i in (3, 4, 5)))
            d.append(e)
            t += "  | against measured %+4.0f %+4.0f %+4.0f ct  %+5.1f %+5.1f %+5.1f dB" % e
        print(t)
    if d:
        d = np.array(d)
        print("  mean     ", np.round(d.mean(0), 1), " rms about the mean", np.round(d.std(0), 1), " largest", np.round(np.abs(d).max(0), 1))
        return d
    a = np.array(list(rows.values()))
    print("  f1 %+.0f..%+.0f  f2/f1 %.2f..%.2f  f3/f1 %.2f..%.2f" % (a[:, 0].min(), a[:, 0].max(), a[:, 1].min(), a[:, 1].max(), a[:, 2].min(), a[:, 2].max()))


def tenor(mouthpiece=None, straight=False):
    """mouthpiece: volume in cm³ of a cylinder of 62 mm in place of the drawn profile; straight: a cone of 1.52° (UNSW) in place of the drawn body."""
    bore = TENOR_BORE
    if straight:
        bore = bore[:3] + [(62, 6.3), (700, 6.3 + 638 * 0.02654)] + [p for p in bore if p[0] >= 1310]
    if mouthpiece:
        r = np.sqrt(mouthpiece * 1e3 / np.pi / 62)
        bore = [(0, r), (61.9, r)] + bore[3:]
    s = Sax("tenor", bore, TENOR, 44, 3.25e-6)
    s.scale, s.offset, s.bell_from, s.bell_points = 1.0, 0.0, 1310, 5
    return s


def alto(neck=68.0, end=1050.0, volume=2.3e-6):
    """neck: mm from the tip to the input of the neck. Mouthpiece as a cylinder that holds 9.1 cm³ less the volume of the reed (rb11); bell flare like the tenor (assumption)."""
    rm = np.sqrt((9100 - volume * 1e9) / (np.pi * neck))
    cone = lambda x: 6.25 + 0.028 * (x - neck)
    bore = [(0, rm), (neck, rm), (neck + 1e-3, 6.25), (end - 110, cone(end - 110)), (end - 75, cone(end - 75) + 1.0), (end - 27, cone(end - 27) + 2.0), (end - 13, 39.5), (end, 61)]
    s = Sax("alto", bore, [], 49, volume)
    s.scale, s.offset, s.bell_from, s.bell_points = 0.69, 40.0, end - 111, 4
    s.neck = neck
    s.holes = [(n, x, 1.0 if n[0] == "R" else SHARE[n] * radius_at(bore, x)) for n, x in ALTO.items()]
    return s


def soprano(volume=1.1e-6):
    """Chen et al. 2009: cone of 1.74° from 9.2 mm bore, mouthpiece 2.25 cm³ and 44 mm long, with the reed the volume of the missing cone (3.35 cm³); bell flare like the tenor, length from the lowest note."""
    lm, slope = 44.0, np.tan(np.radians(1.74))
    rm = np.sqrt(2250 / (np.pi * lm))
    cone = lambda x: 4.6 + slope * (x - lm)
    end = 690.0
    bore = [(0, rm), (lm, rm), (lm + 1e-3, 4.6), (end - 75, cone(end - 75)), (end - 48, cone(end - 48) + 0.8), (end - 18, cone(end - 18) + 2), (end - 9, cone(end) + 6), (end, 45)]
    s = Sax("soprano", bore, [], 56, volume)
    s.scale, s.offset, s.bell_from, s.bell_points = 0.47, 20.0, end - 76, 4
    return s


def effective_length(sax):
    """way 3: the cone of the body without holes and without bell, cut per note."""
    out = {}
    for n in NOTES:
        hz = R.key_hz(sax.key(n))
        full = sax.bore[: -sax.bell_points]
        slope = (full[-1][1] - full[-2][1]) / (full[-1][0] - full[-2][0])

        def cone(l):
            inside = [p for p in full if p[0] < l]
            r = radius_at(full, l) if l < full[-1][0] else full[-1][1] + slope * (l - full[-1][0])
            return inside + [(l, r)]

        keep, sax.holes = sax.holes, []
        lo, hi = 80.0, 1700.0
        f = np.arange(60.0, 1300.0, 4.0)
        while hi - lo > 0.3:
            mid = (lo + hi) / 2
            p = R.peaks(f, sax.z(f, [], bore=cone(mid)), 1)
            lo, hi = (mid, hi) if not p or p[0][0] > hz else (lo, mid)
        out[n] = cone(lo)
        sax.holes = keep
    return out


def svg_curve(path, wanted, matrix):
    """All points of the numbered paths, page units turned with the matrix of the path."""
    t = open(path, encoding="utf-8").read()
    pts = []
    for i, m in enumerate(re.finditer(r"<path[^>]*?/>", t, re.S)):
        if i in wanted:
            s = m.group(0)
            n = np.array(re.findall(r"[-\d.]+", re.sub(r"[A-Za-z]", " ", re.search(r'\bd="([^"]*)"', s).group(1))), float).reshape(-1, 2)
            a, b, c, d, e, g = [float(v) for v in re.split(r"[ ,]+", re.search(r"matrix\(([^)]*)\)", s).group(1).strip())]
            pts.append(np.stack([a * n[:, 0] + c * n[:, 1] + e, b * n[:, 0] + d * n[:, 1] + g], 1))
    p = np.concatenate(pts)
    p = p[np.argsort(p[:, 0], kind="stable")]
    (x0, v0, x1, v1), (y0, w0, y1, w1), log = matrix
    f = v0 + (p[:, 0] - x0) / (x1 - x0) * (v1 - v0)
    z = w0 + (p[:, 1] - y0) / (y1 - y0) * (w1 - w0)
    return f, 10 ** z if log else z


def curve_peaks(f, a, count=4, low=100):
    grid = np.arange(low, f.max(), 0.5)
    env = np.interp(grid, *np.array([(q, a[(f > q - 0.8) & (f < q + 0.8)].max()) for q in grid if ((f > q - 0.8) & (f < q + 0.8)).any()]).T)
    return [(round(float(p[0]), 1), round(float(p[1]), 1), round(float(p[2]))) for p in R.peaks(grid, env, count, low=low + 20)]


def alto_curves(folder):
    pt = 72 / 110
    out = {}
    # axes in points of the page, read off the rendered page at 110 dpi (frame of the plot)
    out["B3 Colinot 2020"] = curve_peaks(*svg_curve(folder / "Colino_8.svg", {251}, ((234.4, 150, 385.6, 1865), (223.2, 0, 86.4, 12), False)))
    out["C4 Doc 2015"] = curve_peaks(*svg_curve(folder / "Doc_Ve_9.svg", set(range(560, 566)), ((541.5 * pt, 0, 806.5 * pt, 1200), (293.5 * pt, 0, 106.5 * pt, 20), False)))
    out["G4 Doc 2015"] = curve_peaks(*svg_curve(folder / "Doc_Ve_4.svg", set(range(703, 709)), ((116.5 * pt, 100, 406.5 * pt, 1000), (690 * pt, -2, 461 * pt, 2), True)), 3, 140)
    out["G#4 Petersen 2020"] = curve_peaks(*svg_curve(folder / "Peters_7.svg", {465}, ((164 * pt, 0, 398.5 * pt, 2000), (556.5 * pt, 0, 456 * pt, 15), False)))
    out["C5 Petersen 2020"] = curve_peaks(*svg_curve(folder / "Peters_7.svg", {216}, ((164 * pt, 0, 398.5 * pt, 2000), (221 * pt, 0, 120.5 * pt, 20), False)))
    return out


def alto_against(sax, curves, bores=None):
    f = np.arange(80, 1500, 0.5)
    print("\nalto: %s against the published curves (Hz; heights relative to the first peak in dB)" % sax.name)
    total = []
    for label, m in curves.items():
        n = label.split()[0]
        opened = OPEN[n] if any(h[0] == "bis" for h in sax.holes) else [o for o in OPEN[n] if o != "bis"]
        keep = sax.holes
        if bores:
            sax.holes, opened = [], []
        z = sax.z(f, opened, volume=0.0, start=sax.neck + 0.002 if "Petersen" in label else 0.0, bore=bores[n] if bores else None)
        sax.holes = keep
        p = R.peaks(f, z, len(m))
        e = [R.cents(a[0], b[0]) for a, b in zip(p, m)]
        h = [20 * np.log10(a[1] / p[0][1] / (b[1] / m[0][1])) for a, b in zip(p, m)]
        total += e[:3]
        print("  %-18s measured %s  computed %s  cents %s  dB %s  Q %s / %s" % (label, [q[0] for q in m], [round(float(q[0]), 1) for q in p], np.round(e).astype(int).tolist(), np.round(np.array(h, float), 1).tolist(),
                                                                                 [int(min(q[2], 999)) for q in m][:3], [int(q[2]) for q in p][:3]))
    print("  cents of the first three modes: mean %+.0f, rms about the mean %.0f" % (np.mean(total), np.std(total)))


def fit(sax, ref):
    """way 2: length, places and radii of the holes against f1, f2, f3 of the measurement; returns the rows."""
    from scipy.optimize import least_squares

    names = [h[0] for h in sax.holes]
    notes = [n for n in NOTES if n in ref]
    x0, b0 = np.array([h[1] for h in sax.holes]), np.array([h[2] for h in sax.holes])
    f = np.arange(60 if sax.low < 50 else 120, 1000 if sax.low < 50 else 2000, 3.0)

    def put(v):
        k = len(names)
        sax.holes = [(n, x0[i] + 10 * v[i], b0[i] * np.exp(0.1 * v[k + i])) for i, n in enumerate(names)]
        sax.volume = sax.base_volume + v[2 * k] * 1e-6 * 0.3

    def cost(v):
        put(v)
        e = []
        for n in notes:
            p = R.peaks(f, sax.z(f, OPEN[n]), 3)
            m = ref[n]
            hz = R.key_hz(sax.key(n)) * 2 ** (m[0] / 1200)
            e += [R.cents(p[i][0], hz * (1, m[1], m[2])[i]) / (5, 10, 25)[i] if len(p) > i else 8.0 for i in range(3)]
        return np.r_[e, 0.3 * v]

    sax.base_volume = sax.volume
    r = least_squares(cost, np.zeros(2 * len(names) + 1), diff_step=0.05, max_nfev=4)
    put(r.x)
    k = len(names)
    print("\nway 2 %s: places moved by %.1f mm rms (largest %.1f), radii by %.0f %% rms (largest %.0f)" % (sax.name, 10 * np.sqrt(np.mean(r.x[:k] ** 2)), 10 * np.abs(r.x[:k]).max(),
          10 * np.sqrt(np.mean(r.x[k:2 * k] ** 2)), 10 * np.abs(r.x[k:2 * k]).max()))


PAD = 0.010  # RO11-1 a; the first pass above still prints 0.018, fitted without palm keys


def built(kind, rounds=4):
    """way 1 as the library has it: the places follow from the pitch with all holes present and pads that absorb PAD."""
    s = {"soprano": soprano, "alto": lambda: alto(68), "tenor": lambda: tenor(6.6, True)}[kind]()
    s.bell_from += solve(s, SHARE) - 1.0
    s.holes = upper(s)
    s.pad = PAD
    share = {n: b / radius_at(s.bore, x) for n, x, b in s.holes}
    move = lambda name, x: [(n, x, b if n[0] == "R" else share[n] * radius_at(s.bore, x)) if n == name else (n, y, b) for n, y, b in s.holes]
    palms = ["p5", "p4", "p3", "p2"]

    def error(name, hz, opened, x, mode):
        keep, s.holes = s.holes, move(name, x)
        f = hz * 2 ** np.linspace(-0.25, 0.25, 81)
        p = R.peaks(f, s.z(f, opened), 3)
        s.holes = keep
        return R.cents((max(p, key=lambda q: q[1]) if mode == 2 else p[0])[0], hz)

    for turn in range(rounds):
        base, k = list(s.bore), s.bell_points
        slope = (base[-1 - k][1] - base[-2 - k][1]) / (base[-1 - k][0] - base[-2 - k][0])
        longer = lambda d: [(x + d, r + d * slope) if x >= s.bell_from else (x, r) for x, r in base]
        d = root(lambda q: first(s, [], R.key_hz(s.low), longer(q)), 0.0, 20)
        s.bore = longer(d)
        s.bell_from += d
        moved = abs(d)
        jobs = [(n, R.key_hz(s.key(n)), OPEN[n], 1) for n in NOTES[1:]]
        jobs += [(n, R.key_hz(s.low + 28 + i), OPEN["C#5"] + ["R1"] + palms[: i + 1], 2) for i, n in enumerate(palms)]
        for name, hz, opened, mode in jobs:
            at = [x for n, x, _ in s.holes if n == name][0]
            x = root(lambda q: error(name, hz, opened, q, mode), at, 12)
            shift = x - at
            s.holes = move(name, x)
            if name == "B4":
                s.holes = move("bis", [y for n, y, _ in s.holes if n == "bis"][0] + shift)
            moved = max(moved, abs(shift))
        print("  round %d: the largest move %.2f mm" % (turn + 1, moved))
    return s


def second_register(s):
    out = []
    for i, low in enumerate(NOTES[4:]):
        hz = R.key_hz(s.low + 16 + i)
        f = hz * 2 ** np.linspace(-0.3, 0.3, 121)
        out.append("%s %+.0f" % (low[:-1] + str(int(low[-1]) + 1), R.cents(max(R.peaks(f, s.z(f, OPEN[low] + ["R2" if i < 7 else "R1"]), 3), key=lambda q: q[1])[0], hz)))
    print("  second register, cents:", ", ".join(out))


def as_built(job):
    import contextlib
    import io

    kind, folder, svg = job
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        s = built(kind)
        ref = measured(folder, *{"soprano": ("UNSW_ImpedSopranoSax", s, 150), "tenor": ("UNSW_ImpedTenorSax", s, 80)}[kind]) if kind != "alto" else None
        for s.pad in (PAD, 0.0):
            compare("%s, built, pads %.3f, length %.0f mm" % (kind, s.pad, s.bore[-1][0]), table(s), ref)
            if kind == "alto":
                s.name = "built, pads %.3f" % s.pad
                alto_against(s, alto_curves(svg))
            second_register(s)
    return out.getvalue()


def dump(kind):
    """way 1 as rows (mm, diameters) for woodwind/Bores.cpp."""
    s = built(kind)
    rows = sorted(s.holes, key=lambda q: q[1])
    out = [kind, "  bore  " + ", ".join("{%.2f, %.3f}" % (x, 2 * r) for x, r in s.bore)]
    out.append("  holes " + ", ".join('{"%s", %.2f, %.3f, %.1f}' % (n, x, 2 * b, 6.0 if n[0] == "R" else s.chimney) for n, x, b in rows))
    return "\n".join(out)


def run(job):
    import contextlib
    import io

    kind, folder, svg = job
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        if kind.startswith("tenor"):
            s = tenor()
            ref = measured(folder, "UNSW_ImpedTenorSax", s, 80)
            if kind == "tenor":
                compare("tenor, way 1 drawing", table(s), ref)
                drawn = {n: (x, b) for n, x, b in TENOR}
                for title, share, mp, line in (("as drawn", SHARE, None, False), ("mouthpiece 6.6 cm³ (missing cone)", SHARE, 6.6, False), ("straight cone", SHARE, None, True),
                                               ("straight cone, mouthpiece 6.6 cm³ (missing cone)", SHARE, 6.6, True)):
                    q = tenor(mp, line)
                    d = solve(q, share)
                    compare("tenor, way 1 solved, %s (cone %+.1f mm)" % (title, d), table(q), ref)
                    print("  places against the drawing, mm:", " ".join("%s %+.0f" % (n, x - drawn[n][0]) for n, x, b in q.holes))
                    upper(q, folder, "UNSW_ImpedTenorSax")
                    if line and mp:
                        print("  holes x/b mm:", " ".join("%s %.0f/%.1f" % (n, x, b) for n, x, b in q.holes))
                        q.pad = 0.018
                        compare("tenor, the same with pads that absorb 0.018", table(q), ref)
                        q.pad = 0.0
                        for c in (3.0, 6.0):
                            q = tenor(mp, line)
                            q.chimney = c
                            solve(q, share)
                            compare("tenor, the same with chimneys of %.0f mm" % c, table(q), ref)
                compare("tenor, way 3 effective length", table(s, bores=effective_length(s)), ref)
            else:
                s = tenor(6.6, True)
                solve(s, SHARE)
                fit(s, ref)
                compare("tenor, way 2 fitted", table(s), ref)
        elif kind.startswith("soprano"):
            s = soprano()
            ref = measured(folder, "UNSW_ImpedSopranoSax", s, 150)
            if kind == "soprano":
                for title, share, volume in (("share 0.54, reed 1.1 cm³", {n: 0.54 for n in SHARE}, 1.1e-6), ("shares of the tenor, reed 1.1 cm³", SHARE, 1.1e-6)):
                    q = soprano(volume)
                    ref = measured(folder, "UNSW_ImpedSopranoSax", q, 150)
                    d = solve(q, share)
                    compare("soprano, way 1 solved, %s (cone %+.1f mm, length %.0f mm)" % (title, d, q.bore[-1][0]), table(q), ref)
                    print("  holes x/b mm:", " ".join("%s %.0f/%.1f" % (n, x, b) for n, x, b in q.holes))
                    upper(q, folder, "UNSW_ImpedSopranoSax")
                    q.pad = 0.018
                    compare("soprano, the same with pads that absorb 0.018", table(q), ref)
                    q.pad = 0.0
                compare("soprano, way 3 effective length", table(q, bores=effective_length(q)), ref)
            else:
                solve(s, SHARE)
                fit(s, ref)
                compare("soprano, way 2 fitted", table(s), ref)
        else:
            curves = alto_curves(svg)
            print("published curves of the alto (Hz, height, Q):")
            for n, c in curves.items():
                print("  ", n, c)
            for neck in (60, 68, 76):
                s = alto(neck)
                s.name = "drawing, neck at %d mm" % neck
                alto_against(s, curves)
            compare("alto, way 1 drawing (neck at 68 mm)", table(alto(68)))
            q = alto(68)
            drawn = dict(ALTO)
            d = solve(q, SHARE)
            q.name = "solved (cone %+.1f mm)" % d
            compare("alto, way 1 solved (cone %+.1f mm)" % d, table(q))
            print("  places against the drawing, mm:", " ".join("%s %+.0f" % (n, x - drawn[n]) for n, x, b in q.holes if n in drawn))
            print("  holes x/b mm:", " ".join("%s %.0f/%.1f" % (n, x, b) for n, x, b in q.holes))
            alto_against(q, curves)
            for q.pad in (0.009, 0.018, 0.027):
                q.name = "solved, pads absorb %.3f" % q.pad
                alto_against(q, curves)
            q.pad = 0.0
            upper(q)
            bores = effective_length(q)
            compare("alto, way 3 effective length", table(q, bores=bores))
            q.name = "way 3, effective length"
            alto_against(q, curves, bores)
    return out.getvalue()


if __name__ == "__main__":
    if sys.argv[1:] == ["dump"]:
        with ProcessPoolExecutor(3) as pool:
            print("\n".join(pool.map(dump, ["soprano", "alto", "tenor"])))
        sys.exit()
    if "built" in sys.argv:
        with ProcessPoolExecutor(3) as pool:
            print("\n".join(pool.map(as_built, [(j, sys.argv[1], pathlib.Path(sys.argv[2])) for j in ("soprano", "alto", "tenor")])))
        sys.exit()
    jobs = ["tenor2", "soprano2"] if "fit" in sys.argv else ["tenor", "soprano", "alto"]
    with ProcessPoolExecutor(5) as pool:
        for text in pool.map(run, [(j, sys.argv[1], pathlib.Path(sys.argv[2])) for j in jobs]):
            print(text)
