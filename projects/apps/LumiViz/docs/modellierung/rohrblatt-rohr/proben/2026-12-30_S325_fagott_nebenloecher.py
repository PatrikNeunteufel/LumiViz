"""Side holes and high range of the bassoon (37-3).

Usage: python 2026-12-30_S325_fagott_nebenloecher.py <page 10 of Petersen et al. 2021 as svg>
  pdftocairo -svg -f 10 -l 10 Petersen_2021_Fagott_Tonlochgitter.pdf pf10.svg

1  places of all 32 holes of a modern Heckel and which are open in Bb1, Bb2, F3, from the marks beside Fig. 7
2  what the closed side holes do to the fingerings of the library (bore Heckel1 of woodwind/Bores.cpp)
3  one hole for each missing semitone, its place from the pitch
4  the second and third mode of all fingerings: which keys above F3 they reach
"""
import importlib.util
import pathlib
import re
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("rohr", HERE / "2026-12-30_S325_rohr.py")
R = importlib.util.module_from_spec(spec)
spec.loader.exec_module(R)
AIR = R.Air(26.85)
VOLUME = 1.9e-6

CROOK, BOOT = 328.0, 328.0 + 522.0 - 37.1
TURN = BOOT + 365.0 + 45.0 - (19.7 + 20.0) / 2
TOP = TURN + 365.0
LONG = TOP - 39.5
BELL = LONG + 612.0 - 37.7
END = BELL + 336.0
# diameters in mm as in Bores.cpp
BORE = [(0, 4.2), (CROOK, 8.8), (CROOK + 1e-3, 9.8)] + [(CROOK + 522 - b, a) for a, b in ((10, 445), (11, 363), (12, 313), (13, 247), (14, 190), (15, 144), (16, 80))]
BORE += [(BOOT, 17.5), (BOOT + 1e-3, 17.1), (BOOT + 185, 18), (BOOT + 280, 19), (BOOT + 365, 19.7), (TURN, 20.0)]
BORE += [(TOP - b, a) for a, b in ((21, 290), (22, 238), (23, 170), (24, 75))] + [(LONG, 24.5)]
BORE += [(LONG + 612 - b, a) for a, b in ((25, 528), (26, 465), (27, 403), (28, 348), (29, 285), (30, 240), (31, 175), (32, 125))] + [(BELL, 34.7), (BELL + 1e-3, 34.0), (END, 36.8)]
BORE = [(x, d / 2) for x, d in BORE]
# main holes: x, diameter, chimney
MAIN = [("f", CROOK + 247, 5.5, 22.4), ("e", CROOK + 308, 7.9, 27.4), ("d", CROOK + 353, 6.2, 31.2), ("c", BOOT + 53, 7.0, 21.4), ("B", BOOT + 113, 7.0, 22.8), ("A", BOOT + 275, 9.8, 28.2),
        ("G", TOP - 306, 10.2, 19.5), ("F", TOP - 115, 9.9, 23.0), ("E", LONG + 50, 15.4, 7.0), ("D", LONG + 263, 17.6, 7.0), ("C", LONG + 547, 15.0, 6.1)]
KEYS = [53, 52, 50, 48, 47, 45, 43, 41, 40, 38, 36, 34]
# Petersen et al. 2021 Table II: number of the hole: radius, chimney (mm)
LONG_CHIMNEYS = {7: (2.4, 27.8), 8: (3.5, 30.8), 9: (2.7, 31.0), 11: (2.5, 22.3), 13: (3.1, 26.8), 14: (2.1, 21.8), 15: (3.5, 25.8), 16: (3.6, 29.7), 18: (1.4, 24.7), 26: (7.4, 26.8)}
NAMES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"]


def name(key):
    return NAMES[key % 12] + str(key // 12 - 1)


def marks(path):
    """[(x m, closed in Bb1, Bb2, F3)] from the discs at the right of the three panels."""
    t = open(path, encoding="utf-8").read()
    got = {}
    for m in re.finditer(r"<path[^>]*?/>", t, re.S):
        s = m.group(0)
        d = re.search(r'\bd="([^"]*)"', s).group(1)
        n = re.findall(r"[-\d.]+", re.sub("[A-Za-z]", " ", d))
        tr = re.search(r"matrix\(([^)]*)\)", s)
        if len(n) % 2 or len(n) < 8 or d.count("C") != 8:
            continue
        n = np.array(n, float).reshape(-1, 2)
        a, b, c, e, g, h = [float(v) for v in re.split("[ ,]+", tr.group(1).strip())] if tr else (1, 0, 0, 1, 0, 0)
        n = np.stack([a * n[:, 0] + c * n[:, 1] + g, b * n[:, 0] + e * n[:, 1] + h], 1)
        w, q = n.max(0) - n.min(0), (n.max(0) + n.min(0)) / 2
        if 1 < w[0] < 3 and 289 < q[0] < 295:
            # a light grey face is an open hole, a red one a closed hole
            rgb = [float(v) for v in re.findall(r"([\d.]+)%", re.search(r'fill="([^"]*)"', s).group(1))]
            got[round(float(q[1]), 2)] = rgb[0] - rgb[1] > 40
    ys = sorted(got)
    third = len(ys) // 3
    top, mid, low = ys[:third], ys[third : 2 * third], ys[2 * third :]
    return [((y - 431.5) / 31.12, got[y], got[mid[i]], got[low[i]]) for i, y in enumerate(top)]


def holes(open_names, extra=()):
    out = [dict(x=x / 1e3, b=d / 2e3, h=h / 1e3, open=n in open_names) for n, x, d, h in list(MAIN) + list(extra)]
    return sorted(out, key=lambda q: q["x"])


def modes(open_names, extra=(), count=3, f=np.arange(40.0, 900.0, 1.0)):
    return R.peaks(f, R.impedance([(x / 1e3, r / 1e3) for x, r in BORE], holes(open_names, extra), f, AIR, VOLUME, 8e-3), count)


ORDER = [m[0] for m in MAIN]


def fingering(i):
    return ORDER[i:]  # everything from hole i to the bell


def main():
    fig = marks(sys.argv[1])
    print("1  holes of the modern Heckel (Petersen et al. 2021, Fig. 7), mm from the crook; c closed, o open in Bb1 Bb2 F3; radius/chimney where given")
    for i, (x, *s) in enumerate(fig, 1):
        print("  %2d %5.0f  %s  %s" % (i, 1e3 * x, "".join("c" if q else "o" for q in s), "%.1f/%.1f" % LONG_CHIMNEYS[i] if i in LONG_CHIMNEYS else ""))
    base = {k: modes(fingering(i)) for i, k in enumerate(KEYS)}
    print("\n2  first mode of the fingerings in cents, without side holes and with 21 closed side holes at the places of Fig. 7")
    # a hole of the figure counts as a side hole when it is not the nearest one of a main hole
    taken = set()
    for n, x, d, h in MAIN:
        taken.add(min((i for i in range(len(fig)) if i not in taken), key=lambda i: abs(1e3 * fig[i][0] - x)))
    side = []
    for i, (x, *_) in enumerate(fig):
        if i not in taken:
            b, h = LONG_CHIMNEYS.get(i + 1, (None, None))
            r = float(np.interp(1e3 * x, *np.array(BORE).T))
            side.append((i + 1, 1e3 * x, b, h, r))
    for title, share, short in (("radius 0.3 of the bore, chimney 8 mm", 0.3, 8.0), ("0.4, 12 mm", 0.4, 12.0), ("0.5, 15 mm", 0.5, 15.0)):
        extra = [("s%d" % i, x, 2 * (b or share * r), h or short) for i, x, b, h, r in side]
        volume = sum(np.pi * (d / 2) ** 2 * h for _, x, d, h in extra) / 1e3
        print("  %-38s %.1f cm³" % (title, volume), " ".join("%s %+.0f" % (name(k), R.cents(modes(fingering(i), extra, 1)[0][0], base[k][0][0])) for i, k in enumerate(KEYS)))
    print("  without:", " ".join("%s %+.0f" % (name(k), R.cents(base[k][0][0], R.key_hz(k))) for k in KEYS))

    print("\n3  one hole for each missing semitone (radius and chimney = mean of the neighbours, radius times 0.8; target = mean deviation of the neighbours)")
    dev = {k: R.cents(base[k][0][0], R.key_hz(k)) for k in KEYS}
    made = []
    for key in (35, 37, 39, 42, 44, 46, 49, 51):
        i = KEYS.index(key - 1)  # fingering of the note below
        above, below = MAIN[i - 1], (MAIN[i] if i < len(MAIN) else None)
        d = 0.8 * (0.5 * (above[2] + below[2]) if below else above[2])
        h = 0.5 * (above[3] + below[3]) if below else above[3]
        target = 0.5 * (dev[key - 1] + dev[key + 1])
        lo, hi = above[1] - 60.0, (below[1] if below else END - 5)
        f = R.key_hz(key) * 2 ** np.linspace(-0.2, 0.2, 81)
        while hi - lo > 0.5:
            mid = (lo + hi) / 2
            p = modes(fingering(i) + ["new"], [("new", mid, d, h)], 1, f)
            e = R.cents(p[0][0], R.key_hz(key)) - target if p else -1
            lo, hi = (mid, hi) if e > 0 else (lo, mid)
        near = min(fig, key=lambda q: abs(1e3 * q[0] - lo))
        made.append((name(key), lo, d, h))
        print("  %-3s at %5.0f mm (d %4.1f, chimney %4.1f; between %s %.0f and %s), nearest hole of Fig. 7 at %.0f" % (
            name(key), lo, d, h, above[0], above[1], "%s %.0f" % (below[0], below[1]) if below else "bell", 1e3 * near[0]))
    print("  rows for Bores.cpp:", ", ".join('{"%s", %.1f, %.2f, %.2f}' % q for q in made))
    shift = " ".join("%s %+.0f" % (name(k), R.cents(modes(fingering(i), made, 1)[0][0], base[k][0][0])) for i, k in enumerate(KEYS))
    print("  the eight new holes closed move the other notes by", shift)

    placed = []
    for n, x, d, h in made:
        x = min((1e3 * q[0] for q in fig), key=lambda q: abs(q - x))
        placed.append((n, x, d, h))
    out = []
    for (n, *_), key in zip(made, (35, 37, 39, 42, 44, 46, 49, 51)):
        p = modes(fingering(KEYS.index(key - 1)) + [n], placed, 2)
        out.append("%s %+.0f (f2/f1 %.2f)" % (n, R.cents(p[0][0], R.key_hz(key)), p[1][0] / p[0][0]))
    print("  the same eight holes at the places of Fig. 7 instead, cents:", ", ".join(out))

    print("\n4  modes 2 and 3 of all 20 fingerings: key reached (cents), height and Q against the first mode")
    table = []
    for i, k in enumerate(KEYS):
        table.append((k, fingering(i)))
    for (n, *_), key in zip(made, (35, 37, 39, 42, 44, 46, 49, 51)):
        table.append((key, fingering(KEYS.index(key - 1)) + [n]))
    reach = {}
    for key, opened in sorted(table, key=lambda q: q[0]):
        p = modes(opened, made, 4)
        t = "  %-3s f1 %+4.0f" % (name(key), R.cents(p[0][0], R.key_hz(key)))
        for j in (1, 2, 3):
            if j < len(p):
                near = 69 + 12 * np.log2(p[j][0] / 440)
                n = int(round(near))
                t += "   mode %d %-3s %+3.0f (f%d/f1 %.2f, %+4.1f dB, Q %2.0f)" % (j + 1, name(n), 100 * (near - n), j + 1, p[j][0] / p[0][0], 20 * np.log10(p[j][1] / p[0][1]), p[j][2])
                if n > 53 and j < 3:
                    reach.setdefault(n, []).append("%s mode %d %+.0f" % (name(key), j + 1, 100 * (near - n)))
        print(t)
    print("  keys above F3:", "; ".join("%s: %s" % (name(k), ", ".join(v)) for k, v in sorted(reach.items())))


main()
