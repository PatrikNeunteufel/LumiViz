"""First modes per fingering of the measured oboe (rb21) and of an early German bassoon (Rachor, Heckel4).

Usage: python 2026-12-30_S325_bohrungen_oboe_fagott.py <folder "ergebnisse" of the Research-Werkbank>

Uses rohr.py of run rb11 itself, with Eq. (16) of Debut et al. 2005 corrected (see S324). Linear, no reed, no lip; the
reed enters only as a volume at the input. The calculation is a check of the dimensions, not a tuning.

Oboe: Moennich 1055, Nederveen & de Bruijn 1967 Tab. III and Fig. 1, two bores:
  "tsv"   the bore as in the file of rb21 (Fig. 1 up to 136 mm, d1 of Tab. III from 158 mm: a step of about 0.3 mm)
  "cone"  Tab. II for the upper joint. Its "diameters" are radii: only then do the two volumes give the 0.52 cm^3 of the
          text, and the cone meets Fig. 1. From 304 mm on Tab. III.
Bassoon: Heckel4-O-Murry (about 1840-1850, 18 keys), data sheet of D. Rachor, both pages read as images; crook of
  Grothe 2014 p. 34 (radius 2.1 -> 4.4 mm over 328 mm), because the sheet has none. Eleven holes; side keys are missing.
"""
import pathlib
import sys

import numpy as np

RUNS = pathlib.Path(sys.argv[1])
source = (RUNS / "2026-11-17_rb11_rohrblatt_grundlagen" / "rohr.py").read_text("utf-8")
WRONG = "hr = 0.82 * b * (1 + (0.77 * k * b) ** 2) / (1 + 0.77 * k * b)"
RIGHT = "hr = 0.82 * b * (1 + 0.77 * k * b) / (1 + (0.77 * k * b) ** 2)"
assert source.count(WRONG) == 1
rohr = {}
exec(source.replace(WRONG, RIGHT), rohr)


def modes(bore, holes, volume, lo, hi, step=0.5):
    f = np.arange(lo, hi, step)
    z = rohr["Bohrung"](bore, holes, volumen=volume).impedanz(f)
    return rohr["moden"](f, z, 3)


def report(name, rows):
    cents = [r[2] for r in rows]
    print(f"\n{name}: mean {np.mean(cents):+.0f}, sigma {np.std(cents, ddof=1):.0f}, range {min(cents):+.0f} to {max(cents):+.0f} cents")
    print("  " + "  ".join(f"{n} {c:+.0f} ({q:.2f}/{r:.2f})" for n, _, c, q, r in rows))


def row(name, midi, m):
    want = 440 * 2 ** ((midi - 69) / 12)
    ratio = [m[i][0] / m[0][0] if len(m) > i else float("nan") for i in (1, 2)]
    return name, m[0][0], 1200 * np.log2(m[0][0] / want), ratio[0], ratio[1]


# --- oboe -------------------------------------------------------------------------------------------------------------
folder = RUNS / "2026-12-30_rb21_bohrungen_tonloecher"


def tsv(name):
    lines = [x for x in (folder / name).read_text("utf-8").splitlines() if x and not x.startswith("#")]
    head = lines[0].split("\t")
    return [dict(zip(head, x.split("\t"))) for x in lines[1:]]


BORE = [(float(p["x_mm"]) / 1000, float(p["d_mm"]) / 2000) for p in tsv("oboe_moennich1055_bohrung.tsv")]
HOLES = [(p["loch"], float(p["abstand_mm"]) / 1000, float(p["d_loch_mm"]) / 2000, float(p["kamin_mm"]) / 1000)
         for p in tsv("oboe_moennich1055_loecher.tsv") if p["kamin_mm"]]

R0, L0, R1, L1 = 1.11, 86.0, 2.0, 154.0  # Tab. II, main tube, read as radii
cone_volume = np.pi / 3 * (L1 - L0) * (R0 * R0 + R0 * R1 + R1 * R1) / 1000
staple_volume = np.pi / 3 * (91 - 33) * (0.87 ** 2 + 0.87 * 2.4 + 2.4 ** 2) / 1000
print(f"Tab. II read as radii: main tube {cone_volume:.2f} cm^3, staple and reed {staple_volume:.2f} cm^3 (text: both about 0.52);"
      f" as diameters {cone_volume / 4:.2f} and {staple_volume / 4:.2f}")
CONE = [p for p in BORE if p[0] < 0.066] + [(x / 1000, (R0 + (R1 - R0) / (L1 - L0) * x) / 1000) for x in (66.5, 300.0)] + \
       [p for p in BORE if p[0] > 0.303]

CHAIN = [("B3", "A#3", "22"), ("C4", "B3", "21"), ("C#4", "C4", "20"), ("D4", "C4", "19"), ("D#4", "D4", "17"), ("E4", "D4", "16"),
         ("F4", "E4", "15"), ("F+", "E4", "14a"), ("F#4", "F+", "13"), ("G4", "F#4", "12"), ("G#4", "G4", "11"), ("A4", "G4", "10"),
         ("A#4", "A4", "8"), ("B4", "A4", "7"), ("C5", "B4", "6"), ("C#5", "C5", "4a"), ("D5", "C5", "3")]
fingering = {"A#3": set()}
for tone, closed, hole in CHAIN:
    fingering[tone] = fingering[closed] | {hole}
MIDI = {t: 58 + i for i, t in enumerate("A#3 B3 C4 C#4 D4 D#4 E4 F4 F#4 G4 G#4 A4 A#4 B4 C5 C#5 D5".split())}
for label, bore in (("tsv", BORE), ("cone", CONE)):
    for volume in (0.0, 0.13e-6, 0.25e-6):
        rows = []
        for tone, midi in MIDI.items():
            holes = [(x, b, h, n in fingering[tone]) for n, x, b, h in HOLES]
            rows.append(row(tone, midi, modes(bore, holes, volume, 150, 2000, 1.0)))
        report(f"oboe, bore {label}, volume {volume * 1e6:.2f} cm^3", rows)

# --- bassoon ----------------------------------------------------------------------------------------------------------
CROOK = 328.0
WING = CROOK                      # top of the wing joint; the 50 mm of the crook in the wing are not known for this pair
BOOT = WING + 500 - 35            # top of the boot, small bore (the tenon of 35 mm sits in the socket)
UTUBE = 23.4                      # distance of the two bore axes: 43.3 - (19.9 + 20) / 2
TURN = BOOT + 365 + UTUBE         # start of the large bore; distances there count from the top of the boot
LONG = TURN + 365 - 36.4          # lower end of the long joint
BELL = LONG + 610 - 38.5          # lower end of the bell (socket over the tenon)
END = BELL + 336
points = [(0, 4.2), (CROOK - .1, 8.8), (WING, 10.5)]
points += [(WING + 500 - x, d) for d, x in ((11, 395), (12, 375), (13, 320), (14, 210), (15, 125), (15.9, 0.1))]
points += [(BOOT + x, d) for d, x in ((16.5, 35), (17, 120), (18, 195), (19, 280), (19.9, 365))]
points += [(TURN + 365 - x, d) for d, x in ((20, 345), (21, 285), (22, 225), (23, 142), (24.1, 36.5))]
points += [(LONG + 610 - x, d) for d, x in ((24.2, 610), (25, 587), (26, 545), (27, 470), (28, 420), (29, 365), (30, 310), (31, 240),
                                            (32, 195), (33, 135), (34.5, 38.5))]
points += [(BELL + 38.6, 34.5), (END, 37.5)]
assert all(a[0] < b[0] for a, b in zip(points[:-1], points[1:])), points
bore = [(x / 1000, d / 2000) for x, d in points]
B_HOLES = [("F3", WING + 223, 5.9, 27.2, 13.8), ("E3", WING + 295, 7.3, 28.7, 14), ("D3", WING + 335, 6.3, 32.6, 14.2),
           ("C3", BOOT + 56, 7.1, 20.5, 16.2), ("B2", BOOT + 114, 7.2, 21.5, 17), ("A2", BOOT + 275, 9.8, 22.5, 19),
           ("G2", TURN + 365 - 310, 10.7, 16.5, 20.1), ("F2", TURN + 365 - 108, 11.5, 20, 23.2), ("E2", LONG + 48, 15.5, 5.7, 25.6),
           ("D2", LONG + 259, 17.7, 5.2, 29.4), ("C2", LONG + 544, 15.4, 5, 33.3)]
radius = lambda x: float(np.interp(x, [p[0] for p in points], [p[1] for p in points]))  # noqa: E731
print(f"\nbassoon: length with crook {END:.0f} mm; bore at the holes, sheet minus profile: "
      + " ".join(f"{d - radius(x):+.1f}" for _, x, _, _, d in B_HOLES) + " mm")
B_MIDI = {"A#1": 34, "C2": 36, "D2": 38, "E2": 40, "F2": 41, "G2": 43, "A2": 45, "B2": 47, "C3": 48, "D3": 50, "E3": 52, "F3": 53}
for volume in (0.0, 1.0e-6, 1.9e-6):
    rows = []
    for tone, midi in B_MIDI.items():
        first = [n for n, *_ in B_HOLES].index(tone) if tone != "A#1" else len(B_HOLES)
        holes = [(x / 1000, d / 2000, h / 1000, i >= first) for i, (_, x, d, h, _) in enumerate(B_HOLES)]
        rows.append(row(tone, midi, modes(bore, holes, volume, 35, 700)))
    report(f"bassoon, volume {volume * 1e6:.1f} cm^3", rows)
