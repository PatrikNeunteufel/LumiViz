"""Window inertance after Ernoult & Fabre 2017 for their five recorders, and the blowing pressures read off Bak 1976 Fig. 20.

Usage: python 2026-12-31_S327_fenster_und_bak.py [<folder for the pressure table>]

The bars of their Fig. 10 ("Rec. Model", read by eye, about +-10) check that the formulas are read correctly.
Bak: page 269 rendered at 110 dpi; the axis is logarithmic, 40 mm H2O at y = 100 and 5 mm H2O at y = 885.
"""
import math
import pathlib
import sys

import numpy as np

RHO = 1.2
# Table 1: edge angle (degrees), height of the ears, radius of the bore, width H, window length W (mm)
RECORDERS = {"bass": (17, 7.5, 16.0, 19.2, 7.5), "tenor": (17, 6.5, 11.2, 14.5, 4.5), "alto": (15, 5.6, 8.8, 12.2, 4.45),
             "soprano": (15, 4.0, 6.6, 9.5, 3.0), "sopranino": (13, 2.6, 5.3, 7.5, 3.0)}
FIG10 = {"bass": 135, "tenor": 190, "alto": 195, "soprano": 270, "sopranino": 295}


def inertance(alpha, le, rp, h, w):
    """Eq. (28) to (30): edge, right angle bend, radiation; kg/m^4. Lengths in m, angle in rad."""
    edge = RHO / h * (math.tan(alpha) * math.log(1 + le / (w * math.tan(alpha))) + 32 ** -alpha * 0.85 * math.sqrt(le / h))
    d = 2 * w * h / (math.pi * rp ** 2)
    bend = 2 * RHO / (math.pi * h) * (math.log((1 + d * d / 4) / (2 * d)) + 2 / d * (1 - d * d / 4) * math.atan(d / 2))
    radiation = RHO / (w * h) * 0.695 * math.sqrt(w * h / math.pi)
    return edge, bend, radiation


print("recorder    edge  bend  rad.   M_w  Fig.10  as length of the bore (mm)")
for name, (a, le, rp, h, w) in RECORDERS.items():
    parts = inertance(math.radians(a), le / 1e3, rp / 1e3, h / 1e3, w / 1e3)
    m = sum(parts)
    print(f"{name:10s} {parts[0]:5.0f} {parts[1]:5.0f} {parts[2]:5.0f} {m:5.0f} {FIG10[name]:6d}  {1e3 * m * math.pi * (rp / 1e3) ** 2 / RHO:6.1f}")

BAK = [(65, "F4", 840), (67, "G4", 848), (69, "A4", 693), (70, "Bb4", 677), (72, "C5", 535), (74, "D5", 530), (76, "E5", 554),
       (77, "F5", 547), (79, "G5", 503), (81, "A5", 517), (82, "Bb5", 508), (84, "C6", 398), (86, "D6", 336), (88, "E6", 272), (89, "F6", 168)]
rows = [(k, n, 9.80665 * 40 * 8 ** (-(y - 100) / 785)) for k, n, y in BAK]
print("\nBak Fig. 20 (Pa):", "  ".join(f"{n} {p:.0f}" for _, n, p in rows))
slope = np.polyfit([math.log(440 * 2 ** ((k - 69) / 12)) for k, *_ in rows], [math.log(p) for *_, p in rows], 1)[0]
print(f"p ~ f^{slope:.2f}")
blanc = pathlib.Path(__file__).parent.parent / "recherche/2026-12-31_S327_blasdruck_blanc_2010.tsv"
alto = {int(z.split("\t")[1]): float(z.split("\t")[3]) for z in blanc.read_text("utf-8").splitlines() if z.startswith("alto\t")}
print("Blanc alto / Bak:", "  ".join(f"{n} {alto[k] / p:.1f}" for k, n, p in rows if k in alto))
if len(sys.argv) > 1:
    out = pathlib.Path(sys.argv[1]) / "2026-12-31_S327_blasdruck_bak_1976.tsv"
    out.write_text("# Blasdruck je Note, bei dem eine Altblockflöte in F rein spielt (A4 = 440 Hz), künstlich angeblasen: abgelesen aus Bak 1976\n"
                   "# Fig. 20 (ARIPUC 10, S. 269); Ablesefehler rund 2 %. Kein Druck eines Spielers und keine Stärke.\n"
                   "taste\tnote\tdruck_pa\n" + "".join(f"{k}\t{n}\t{p:.0f}\n" for k, n, p in rows), encoding="utf-8", newline="\n")
