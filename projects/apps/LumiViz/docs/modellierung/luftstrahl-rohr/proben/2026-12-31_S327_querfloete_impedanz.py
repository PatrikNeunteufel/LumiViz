"""Boehm flute Pearl PF-661: resonances from the dimensions of Dickens 2007 against the impedances measured at UNSW.

Usage: python 2026-12-31_S327_querfloete_impedanz.py <ModernFlute.xml> <Cfoot.xlsx> [<degrees C>]

  ModernFlute.xml  from github.com/buha/flute-thesis, in ...\\cmake\\quellen\\luftstrahl-rohr
  Cfoot.xlsx       Wolfe et al. 2001, UNSW, no licence: only in ...\\cmake\\samples\\Klasse 9 - Luftstrahl-Rohr, never in the repo

Bore, holes and losses use the formulas of the reed class (../../rohrblatt-rohr/proben/2026-12-30_S325_tonloch_bezug.py).
One value is fitted: the extra length at the mouth hole, once for all fingerings (it stands for the short pipe of the
impedance head). Output per fingering: the first three minima, measured and in cents of the calculation against them.
"""
import importlib.util
import math
import pathlib
import re
import sys
import xml.etree.ElementTree as ET
import zipfile

import numpy as np

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("holes", HERE.parent.parent / "rohrblatt-rohr/proben/2026-12-30_S325_tonloch_bezug.py")
T = importlib.util.module_from_spec(spec)
spec.loader.exec_module(T)
CELSIUS = float(sys.argv[3]) if len(sys.argv) > 3 else 25.0
T.C = 331.45 * math.sqrt(1 + CELSIUS / 273.15) * 1.0013  # about half humid
T.RHO = 1.2929 * 273.15 / (273.15 + CELSIUS) * 0.995

# distances (rounded) of the holes that are open; D# key open from E4 on except where noted
LOW = [524, 557]
FOOT = [490] + LOW
OPEN = {"C4": [], "C#4": [557], "D4": LOW, "D#4": FOOT, "E4-5": [459] + FOOT, "F4-5": [430, 459] + FOOT,
        "F#4-5": [403, 430] + FOOT, "G4-5": [377, 403, 430, 459] + FOOT, "G#4-5": [352, 403, 430, 459] + FOOT,
        "A4-5": [330, 353, 377, 403, 430, 459] + FOOT, "A#4-5": [307, 330, 353, 377, 430, 459] + FOOT,
        "B4-5": [286, 307, 330, 353, 377, 403, 430, 459] + FOOT}


def flute(path):
    """Bore below the mouth hole [(x, r)], holes [(x, b, h)] and the closed part above it, in m."""
    root = ET.fromstring(re.sub(r"<!DOCTYPE[^>]*>", "", pathlib.Path(path).read_text("utf-8")))
    x, points, holes, after_foot = 0.0, [], [], False
    for part in root.find("downstream"):
        value = {k.tag: k.text for k in part}
        if part.tag == "bore":
            if x > 0.6:  # the C foot ends here; what follows is the B foot
                break
            r1, r2, l = (float(value[k]) / 1e3 for k in ("radius1", "radius2", "length"))
            if not points or abs(points[-1][1] - r1) > 1e-9:
                points.append((x + (1e-9 if points else 0), r1))
            x += l
            points.append((x, r2))
        elif x < 0.6:
            holes.append((x, float(value["radius"]) / 1e3, float(value["length"]) / 1e3))
    up = root.find("upstream")[0]
    mouth = {k.tag: float(k.text) / 1e3 for k in root.find("embouchurehole")}
    return points, holes, [float(up.find(k).text) / 1e3 for k in ("radius1", "radius2", "length")], mouth


def measured(path):
    """{fingering: complex Z} and the frequencies."""
    z = zipfile.ZipFile(path)
    names = re.findall(r"<t[^>]*>([^<]*)", z.read("xl/sharedStrings.xml").decode())

    def sheet(i):
        """{column header: values}; read by cell reference, empty cells become nan."""
        rows = re.findall(r"<row .*?</row>", z.read(f"xl/worksheets/sheet{i}.xml").decode(), re.S)
        cells = [dict(re.findall(r'<c r="([A-Z]+)\d+"[^>]*><v>([^<]*)</v>', r)) for r in rows]
        return {names[int(s)]: np.array([float(c.get(k, "nan")) for c in cells[1:]]) for k, s in cells[0].items()}
    re_, im_ = sheet(1), sheet(2)
    f = re_.pop("Freq_Hz")
    ok = np.isfinite(f)
    return f[ok], {n: (re_[n] + 1j * im_[n])[ok] for n in re_}


def minima(f, z, count=3):
    a = np.log(np.abs(z))
    # smoothed over 5 points, then a parabola through 7 points around each minimum of depth
    s = np.convolve(a, np.ones(5) / 5, "same")
    out = []
    w = max(4, int(round(40 / (f[1] - f[0]))))
    for i in range(w, len(f) - w):
        if s[i] == s[i - w:i + w + 1].min() and s[i - w:i + w + 1].max() - s[i] > 0.5:
            p = np.polyfit(f[i - 3:i + 4] - f[i], a[i - 3:i + 4], 2)
            out.append(f[i] - p[1] / (2 * p[0]) if p[0] > 0 else f[i])
    return out[:count]


def calculate(f, geometry, open_, extra):
    points, holes, up, mouth = geometry
    w = 2 * np.pi * f
    out = np.zeros(len(f), complex)
    chosen = [(x, b, h, any(abs(x * 1e3 - o) < 0.6 for o in open_)) for x, b, h in holes]
    for i, wi in enumerate(w):
        down = T.impedance(points, chosen, 0.0, f[i])
        r = 0.5 * (up[0] + up[1])
        m = T.cylinder(r, up[2], wi)
        z = 1 / (1 / down + m[1, 0] / m[0, 0])
        n = 6  # mouth hole as a cone in steps, then the extra length
        for k in range(n):
            rk = mouth["radiusin"] + (k + 0.5) / n * (mouth["radiusout"] - mouth["radiusin"])
            m = T.cylinder(rk, mouth["length"] / n, wi)
            z = (m[0, 0] * z + m[0, 1]) / (m[1, 0] * z + m[1, 1])
        m = T.cylinder(mouth["radiusout"], extra, wi)
        out[i] = (m[0, 0] * z + m[0, 1]) / (m[1, 0] * z + m[1, 1])
    return out


def main():
    geometry = flute(sys.argv[1])
    print("holes (mm):", " ".join(f"{1e3 * x:.0f}" for x, *_ in geometry[1]), " end", f"{1e3 * geometry[0][-1][0]:.1f}", f" air {CELSIUS} C")
    f, z = measured(sys.argv[2])
    goal = {n: minima(f, z[n]) for n in OPEN}
    # near each measured minimum a coarse grid is enough; the calculation is smooth
    cents = {}
    lengths = (0.004, 0.008, 0.012, 0.016)
    for extra in lengths:
        for n, o in OPEN.items():
            row = []
            for t in goal[n]:
                g = np.linspace(t * 0.92, t * 1.08, 33)
                a = np.log(np.abs(calculate(g, geometry, o, extra)))
                i = min(max(int(np.argmin(a)), 1), 31)
                p = np.polyfit(g[i - 1:i + 2] - g[i], a[i - 1:i + 2], 2)
                row.append(1200 * math.log2((g[i] - p[1] / (2 * p[0])) / t))
            cents[extra, n] = row
    first = [np.mean([cents[e, n][0] for n in OPEN]) for e in lengths]
    best = float(np.interp(0, first[::-1], lengths[::-1]))
    print("mean deviation of the first minimum per extra length:", " ".join(f"{1e3 * e:.0f} mm {c:+.0f}" for e, c in zip(lengths, first)))
    print(f"extra length for mean zero: {1e3 * best:.1f} mm")
    rows = []
    for n in OPEN:
        row = [float(np.interp(best, lengths, [cents[e, n][k] for e in lengths])) for k in range(len(goal[n]))]
        rows.append(row)
        print(f"{n:6s} measured " + " ".join(f"{v:7.1f}" for v in goal[n]) + "   calculated " + " ".join(f"{v:+5.0f}" for v in row))
    for k in range(3):
        c = [r[k] for r in rows if len(r) > k]
        print(f"minimum {k + 1}: mean {np.mean(c):+.0f}, spread (sd) {np.std(c):.0f}, largest {max(c, key=abs):+.0f} cents")


if __name__ == "__main__":
    main()
