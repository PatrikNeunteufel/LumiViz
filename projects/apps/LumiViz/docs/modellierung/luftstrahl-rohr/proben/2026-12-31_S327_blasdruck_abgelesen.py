"""Blowing pressure per note of recorder and flute, read from two figures, and the dimensionless jet velocity from it.

Usage: python 2026-12-31_S327_blasdruck_abgelesen.py

Blanc et al. 2010 Fig. 8 (p. 647): soprano and alto recorder, one player; marks read at 450 dpi from their pixel positions.
Fletcher 1975 Fig. 1 (p. 234): flute, players A to D, pp mf ff; marks read against the printed scale.
Writes the two tables to ../recherche/ and prints theta = U / (f W), U = sqrt(2 P / rho).
"""
import math
import pathlib

OUT = pathlib.Path(__file__).parent.parent / "recherche"
RHO = 1.2
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# pixel row of each mark; axis: 1000 Pa at row 419, 626 rows per decade (checked at 200, 2000 and 4000 Pa)
SOPRANO = {3: 687, 4: 707, 5: 665, 6: 682, 7: 632, 8: 607, 9: 590, 10: 562, 11: 541, 12: 517, 13: 518, 14: 488, 15: 476,
           16: 461, 17: 457, 18: 426, 19: 399, 20: 403, 21: 405, 22: 390, 23: 371, 24: 380, 25: 354, 26: 318, 28: 333,
           29: 335, 30: 334, 31: 196}
ALTO = {-4: 628, -3: 660, -2: 602, -1: 660, 0: 585, 1: 585, 2: 563, 3: 530, 4: 527, 5: 497, 6: 510, 7: 475, 8: 487, 9: 497,
        10: 487, 11: 470, 12: 443, 13: 411, 14: 400, 15: 389, 16: 379, 17: 367, 18: 360, 19: 318, 20: 291}
WINDOW = {"soprano": 4.45e-3, "alto": 5.60e-3}  # Blanc et al. 2010 Table I

# mbar, (ff, mf, pp) per player
FLUTE = {60: [(4, 3, 2), (4.7, 4, 3), (2.4, 1.6, 1.4), (2, 1.4, 1.07)],
         67: [(5.5, 4.5, 2.6), (4.4, 4, 3.5), (3.2, 2.2, 2.35), (3.5, 2, 1.06)],
         72: [(7, 5.1, 3.5), (5.5, 3.8, 4.4), (4, 3.5, 3), (4.1, 2.2, 1.2)],
         79: [(10, 9, 6), (7, 5.9, 6.4), (5.8, 5.6, 6.3), (5.1, 3.2, 2.6)],
         84: [(15, 10, 8), (10.7, 9.6, 10.2), (10, 9, 8.6), (9, 4.75, 4.3)],
         91: [(18, 15, 13.7), (14.7, 10.8, 12.2), (13.1, 12.6, 10.7), (13, 8, 7.5)],
         96: [(24, 23, 21.5), (17.6, 14.7, 15.5), (17.7, 19, 16.6), (19, 14, 10)]}


def name(key):
    return NAMES[key % 12] + str(key // 12 - 1)


def hz(key):
    return 440 * 2 ** ((key - 69) / 12)


def slope(points):
    """Exponent n of P ~ f^n, least squares in the logarithms."""
    x, y = zip(*[(math.log(f), math.log(p)) for f, p in points])
    mx, my = sum(x) / len(x), sum(y) / len(y)
    return sum((a - mx) * (b - my) for a, b in zip(x, y)) / sum((a - mx) ** 2 for a in x)


rows = ["# Munddruck je Note, abgelesen aus Blanc u. a. 2010 Fig. 8 (S. 647), ein Spieler; Ablesefehler rund 3 %",
        "floete\ttaste\tnote\tdruck_pa\ttheta"]
for kind, marks in (("soprano", SOPRANO), ("alto", ALTO)):
    points = [(69 + n, 1000 * 10 ** ((419 - y) / 626)) for n, y in marks.items()]
    for key, p in points:
        theta = math.sqrt(2 * p / RHO) / (hz(key) * WINDOW[kind])
        rows.append(f"{kind}\t{key}\t{name(key)}\t{p:.0f}\t{theta:.1f}")
        if key % 12 in (0, 5):
            print(rows[-1].replace("\t", "  "))
    print(f"{kind}: P ~ f^{slope([(hz(k), p) for k, p in points]):.2f}, without the top note "
          f"f^{slope([(hz(k), p) for k, p in points[:-1]]):.2f}")
(OUT / "2026-12-31_S327_blasdruck_blanc_2010.tsv").write_bytes(("\n".join(rows) + "\n").encode("utf-8"))

rows = ["# Blasdruck der Querfloete, abgelesen aus Fletcher 1975 Fig. 1 (S. 234); Ablesefehler rund 5 %",
        "spieler\ttaste\tnote\tff_pa\tmf_pa\tpp_pa"]
for i, player in enumerate("ABCD"):
    for key, marks in FLUTE.items():
        rows.append(f"{player}\t{key}\t{name(key)}\t" + "\t".join(f"{100 * v:.0f}" for v in marks[i]))
    ratio = [marks[i][0] / marks[i][2] for marks in FLUTE.values()]
    mf = [(hz(k), m[i][1]) for k, m in FLUTE.items()]
    print(f"flute player {player}: ff/pp " + " ".join(f"{r:.2f}" for r in ratio) + f", mf ~ f^{slope(mf):.2f}")
(OUT / "2026-12-31_S327_blasdruck_fletcher_1975.tsv").write_bytes(("\n".join(rows) + "\n").encode("utf-8"))
