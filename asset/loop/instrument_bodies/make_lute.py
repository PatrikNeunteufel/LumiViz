"""Writes the build plan of the lute `lute.lvinstbodyplan` (stage 34k-5, S197; KQ4 a, KQ6 a, KQ11 a, KQ12 a; since S232
LK1 a to LK5 a).

Usage (from the project root):
    python -I -B asset/loop/instrument_bodies/make_lute.py [--umriss <laute_umriss.json>] [--ziel <folder>]

**The file in the repo is authoritative, not a new run** — first write to a copy with `--ziel` and
compare. Then recompute the body (README.md here).

A **substitute build plan** (KQ6 a) from two sources that describe different lutes:
  Shape    J. Santa Maria Bouquet, measured drawing of the lute by Sixtus Rauwolf 1598 (CL.93), Musikmuseet Copenhagen,
           2020 (vector PDF 1:1; read with `…/gezupfte-saite/proben/2026-11-13_S197_laute_umriss.py`)
  Target   J. Woodhouse, "The acoustics of double decays", JASA 150 (2021), Fig. 1: measured bridge admittance of an
           8-course Renaissance lute with 0.625 m scale length (read from the image, `…_laute_abb1_kurve.txt`)
The Rauwolf lute has 677.4 mm scale length (dimension bridge–nut); after KQ12 a all lengths go in times 625/677.4.
Target quantities after LK1 a (extends KQ11 a), computed at the measuring point of the source (bridge, between course 1 and 2)
with the load of the damped strings (2.47 N s/m): per third-octave band 100-1000 Hz the mean model minus measurement <= 3 dB; the
peaks 132 / 277 / 341 / 476 Hz in position (5 %) and height (±6 dB); the width at -3 dB of the peaks 132 / 341 / 476 Hz to ±30 %.
Derivation: `projects/apps/LumiViz/docs/modellierung/gezupfte-saite/2026-11-13_S197_laute.md`; the quantities of the top plate
from the third search S231 (LK5 a, LK6 a, `…/proben/2026-12-02_S231_laute_suche/suche3_beste.txt`, scaffold
`…/proben/2026-12-02_S231_laute_suche.py`, which changes this writer through the constants below).

What comes from where:
  Outline, rose     Rauwolf drawing (475 x 326.5 mm; rose 110 mm, center 287.4 mm above the lower end), times scale
  Bridge            position 89 mm above the lower end, 139 mm long, 12 mm wide (dimensions of the drawing)
  Cavity            from the seven cross-sections of the drawing 14.0 l, times scale cubed
  Wood              Sitka spruce as for the oud (Abdallah et al. 2026 Tab. 1) — assumption (LK2 a: the transverse values
                    scattered over the whole range among the good versions, held fixed)
  Bridge points     one per course, key = the open string (8 courses in G: Woodhouse & Lynch-Aird 2019 Tab. II);
                    span of the strings 122.5 mm (dimension at the bridge of the drawing, for eleven courses there) — assumption
  Search S231       fitted to Woodhouse 2021 Fig. 1 (LK5 a): top plate 2.86 mm; beams 11.7 mm in the center, 6.2 mm at
                    the ends, the second at 82 %, the lowest 15.0 mm higher, the second 6.8 mm lower (positions on the
                    original); bridge bar 14.6 g and 12.6 mm high on the original (after the scale 12.4 g in the build plan, the
                    height stays); rose 84 % open; rim as a torsion spring 2.6e4 N
  Damping, air      alpha = 0.00008 f + 39.07 1/s, Q factor of the air 30.2: fitted to go with the top plate from the search, on the
                    mesh of the body (LK6 a, S232; on the mesh of the search they were 53.57 1/s and 26.5)
Known deviations (LK6 a): bands 159-200, 252-317, 317-400 and 504-800 Hz, widths 341 / 476 Hz — they depend on the
model of the top plate on a rigid bowl.
"""
import json
import math
import pathlib
import sys

OUTLINE = "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-13_S197_laute_umriss.json"
SOURCE = ("Shape: J. Santa Maria Bouquet, measured drawing of the lute by Sixtus Rauwolf 1598 (CL.93), Musikmuseet "
          "Copenhagen, 2020, scaled by 625/677.4. Targets: J. Woodhouse, The acoustics of double decays, JASA 150 "
          "(2021), Fig. 1 (bridge admittance of an 8-course Renaissance lute, CC BY 4.0), read from the figure")

SCALE = 625.0 / 677.4   # Scale length of the measured lute divided by that of the Rauwolf lute (KQ12 a)
# The quantities of the third search S231 (LK5 a) with the digits from `suche3_beste.txt`
THICKNESS = 2.86002            # mm
BEAM_HEIGHT = 11.7099     # mm in the center
SECOND_SHARE = 0.818621  # Height of the second beam divided by that of the others
BEAMS = [(128.0 + 14.9805, BEAM_HEIGHT), (190.0 - 6.78883, BEAM_HEIGHT * SECOND_SHARE)] + \
         [(y, BEAM_HEIGHT) for y in (228.0, 287.4, 347.0, 392.0, 432.0)]  # mm am Original
BEAM_END = 6.24654      # mm
BEAM_WIDTH = 4.5        # mm, assumption
ROSE_OPEN = 0.839032      # Share of the circle area
VOLUME_M3 = 14.0             # l on the original (cross-sections of the drawing)
BRIDGE_Y = 89.0 + 6.0        # mm: front edge 89 (dimension), bar 12 mm wide
BRIDGE_LENGTH = 139.0        # mm (dimension)
BRIDGE_WIDTH = 12.0         # mm (dimension)
BRIDGE_MASS = 0.0145515     # kg on the original (in the build plan times scale squared, the height is not scaled)
BRIDGE_HEIGHT = 12.5756       # mm
BRIDGE_DENSITY = BRIDGE_MASS / (BRIDGE_HEIGHT / 1000.0 * BRIDGE_LENGTH / 1000.0 * BRIDGE_WIDTH / 1000.0)  # kg/m3, as in the search
RIM_TORSION_SPRING = 10.0 ** 4.41164   # N, one value for the whole rim (LK4 a)
# LK6 a (S232): damping and Q factor of the air fitted on the mesh of the body (5 kHz, modes up to 1.5 kHz;
# `…/proben/2026-12-03_S232_laute_feinnetz.py fall`), not on the mesh of the search
DAMPING_B = 0.00008      # alpha = b f + c (1/s, f in Hz)
DAMPING_C = 39.074
Q_FACTOR_AIR = 30.16
STRING_SPAN = 122.5      # mm (dimension)
OPEN_STRINGS = [(38, "D2"), (41, "F2"), (43, "G2"), (48, "C3"), (53, "F3"), (57, "A3"), (62, "D4"), (67, "G4")]


def build(mass):
    s = SCALE
    half = [(p[0], (p[2] - p[1]) / 2.0) for p in mass["umriss"]]   # half width per station (mm), symmetric

    def half_width(y):
        for k in range(len(half) - 1):
            if half[k][0] <= y <= half[k + 1][0]:
                t = (y - half[k][0]) / (half[k + 1][0] - half[k][0])
                return half[k][1] + t * (half[k + 1][1] - half[k][1])
        return 0.0

    def m(v):
        return round(v * s / 1000.0, 5)

    # Outline: round at the bottom (finer), then every 10 mm, straight at the top at the neck joint
    stations = [0.0, 2.5, 5.0, 7.5, 10.0, 15.0, 20.0, 30.0] + [float(v) for v in range(40, 470, 10)] + [472.5]
    right = [(max(half_width(y), 0.0), y) for y in stations]
    right[0] = (0.0, 0.0)
    top = mass["laenge"]
    points = right + [(right[-1][0], top), (-right[-1][0], top)] + [(-x, y) for x, y in reversed(right[1:])]
    contour = [[m(x), m(y)] for x, y in points]

    rose_y, rose_r = mass["rose"]["x"], mass["rose"]["durchmesser"] / 2.0
    hole_r = rose_r * math.sqrt(ROSE_OPEN)
    corners = 48
    rr = hole_r * math.sqrt(2.0 * math.pi / (corners * math.sin(2.0 * math.pi / corners)))  # Polygon with the area of the circle
    hole = [[round(rr * math.cos(2 * math.pi * k / corners) * s / 1000, 6),
             round((rose_y + rr * math.sin(2 * math.pi * k / corners)) * s / 1000, 6)] for k in range(corners)]

    def rib(name, y, x0, x1, rise):
        return {"name": name, "material": "spruce",
                "line": [[m(x0), m(y)], [m((x0 + x1) / 2), m(y)], [m(x1), m(y)]],
                "height": [BEAM_END * s / 1000, rise * s / 1000, BEAM_END * s / 1000],
                "width": [BEAM_WIDTH * s / 1000] * 3}

    ribs = []
    for n, (y, rise) in enumerate(BEAMS, 1):
        b = half_width(y) - 1.0             # up to the bowl (1 mm before the outline)
        if abs(y - rose_y) < hole_r + 2.0:    # cuts the rose: split, ending 3 mm before its rim
            a = math.sqrt(max((hole_r + 3.0) ** 2 - (y - rose_y) ** 2, 0.0))
            ribs.append(rib(f"bar {n} bass", y, -b, -a, rise))
            ribs.append(rib(f"bar {n} treble", y, a, b, rise))
        else:
            ribs.append(rib(f"bar {n}", y, -b, b, rise))

    bridge_height = BRIDGE_MASS / (BRIDGE_DENSITY * BRIDGE_LENGTH / 1000 * BRIDGE_WIDTH / 1000)
    distance = STRING_SPAN / (len(OPEN_STRINGS) - 1)
    center = (len(OPEN_STRINGS) - 1) / 2.0
    return {
        "format": "lumiviz-instrument-body-plan",
        "version": 11,
        "title": "Lute",
        "description": "Substitute plan of a Renaissance lute soundboard with its air cavity (KQ6 a, KQ11 a, KQ12 a, "
                       "LK1 a to LK6 a). Outline, rose, bridge position and length and the volume of the bowl from the "
                       "measured drawing of the Rauwolf lute of 1598, all lengths scaled by 625/677.4 to the string "
                       "length of the lute whose bridge admittance was measured (Woodhouse 2021 Fig. 1). Assumed: seven "
                       "transverse bars reaching the bowl, the wood, a rigid bowl, the spacing of the courses. Fitted "
                       "against the whole measured curve (search S231): plate thickness, bars, bridge bar, open share of "
                       "the rose, rotational spring of the rim, damping and Q of the air, so that the computed bridge "
                       "admittance between courses 1 and 2, loaded with the damped strings (2.47 N s/m), meets the "
                       "third-octave bands 100-1000 Hz within 3 dB, the peaks at 132 / 277 / 341 / 476 Hz within 5 % "
                       "and 6 dB and their widths within 30 %. Known deviations: widths at 341 / 476 Hz, bands "
                       "159-200, 252-400 and 504-800 Hz (the model of a plate on a rigid bowl); the measured peaks at "
                       "150 and 378 Hz have no counterpart.",
        "source": SOURCE,
        "units": "SI: m, kg/m^3, Pa",
        "materials": [
            {"name": "spruce", "kind": "orthotropic", "density": 460.0,
             "ex": 10.34e9, "ey": 0.80e9, "gxy": 0.63e9, "gxz": 0.66e9, "gyz": 0.03e9, "nuxy": 0.467, "lossFactor": 0.0,
             "source": "assumed: Sitka spruce as in Abdallah et al. 2026 Table 1 (the wood of the lute is not measured)"},
            {"name": "pear", "kind": "orthotropic", "density": BRIDGE_DENSITY,
             "ex": 8.0e9, "ey": 1.0e9, "gxy": 0.8e9, "gxz": 0.8e9, "gyz": 0.3e9, "nuxy": 0.35, "lossFactor": 0.0,
             "source": "assumed: pearwood, round values; density from the mass and height of the bridge bar found in "
                       "search S231 (LK5 a: 14.6 g and 12.6 mm on the original, 12.4 g after scaling)"}],
        "plate": {"material": "spruce", "grainAngle": 90.0, "outline": contour, "thickness": THICKNESS / 1000, "holes": [hole]},
        "ribs": ribs,
        "bridges": [{"name": "bridge", "material": "pear",
                     "line": [[m(-BRIDGE_LENGTH / 2), m(BRIDGE_Y)], [m(BRIDGE_LENGTH / 2), m(BRIDGE_Y)]],
                     "height": [round(bridge_height, 6)] * 2, "width": [BRIDGE_WIDTH * s / 1000] * 2}],
        "bridgePoints": [{"key": piano_key, "x": m((k - center) * distance), "y": m(BRIDGE_Y),
                          "source": f"course {len(OPEN_STRINGS) - k} ({name}, open string; 8-course lute in G, Woodhouse & "
                                    "Lynch-Aird 2019 Table II); bridge 89 mm above the lower end and string span 122.5 mm "
                                    "(Rauwolf drawing, scaled; the span is that of its eleven courses - assumed)"}
                         for k, (piano_key, name) in enumerate(OPEN_STRINGS)],
        "listeningPoints": [{"name": "front", "x": 0.0, "y": 0.25, "z": 0.5, "source": "assumed: 0.5 m in front of the soundboard"}],
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0, "source": "off: the soundboard closes the bowl"},
        "damping": {"a": 0.0, "b": DAMPING_B, "c": DAMPING_C,
                    "source": "fitted to the plate from search S231 against the whole measured bridge admittance "
                              "(Woodhouse 2021 Fig. 1, read from the figure) on the mesh of this body (LK6 a), computed "
                              "with the load of the damped strings; extrapolated above 1 kHz"},
        "cavity": {"volume": round(VOLUME_M3 / 1000 * s ** 3, 6), "endCorrection": 1.7, "q": Q_FACTOR_AIR,
                   "source": "volume from the seven cross-sections of the bowl in the Rauwolf drawing (14.0 l), scaled; "
                             "rose computed as a hole of 84 % of its circle (fitted, search S231); end correction of a "
                             "hole in a thin wide wall assumed; Q of the air fitted with the damping on the mesh of this body "
                             "(LK3 a, LK6 a: the rose radiates with a Q of about 30 at 132 Hz)",
                   "openings": [], "kind": "singlePressure", "tube": {"sections": [], "q": 30.0, "source": ""},
                   "openingModel": "endCorrection", "surroundings": "wall",
                   "innerLoss": {"openings": [], "points": [], "source": ""}},
        "rim": {"support": "elastic", "rotationalStiffness": RIM_TORSION_SPRING,
                "source": "fitted in search S231 (LK4 a, LK5 a): one rotational spring for the whole rim, the bowl rigid",
                "sections": []},
        "barOverlap": "first",
        "pointSprings": [],
    }


if __name__ == "__main__":
    args = sys.argv[1:]
    contour = args[args.index("--umriss") + 1] if "--umriss" in args else OUTLINE
    target_path = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    plan = build(json.load(open(contour, encoding="utf-8-sig")))
    target_path.mkdir(parents=True, exist_ok=True)
    file = target_path / "lute.lvinstbodyplan"
    file.write_text(json.dumps(plan, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(file, f"(cavity {plan['cavity']['volume'] * 1000:.2f} l, {len(plan['ribs'])} bars)")
