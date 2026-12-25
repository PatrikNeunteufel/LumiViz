"""Writes the build plan of the oud `oud.lvinstbodyplan` (stage 34k-5; S196: KQ5 a, KQ6 a, KQ10 a; searched anew in S209:
KQ38 a, KQ41 a, KQ42 a–KQ45 a).

Usage (from the project root):
    python -I -B asset/loop/instrument_bodies/make_oud.py [--umriss <oud_umriss.json>] [--ziel <folder>]

**The file in the repo is authoritative, not a new run** — first write to a copy with `--ziel` and
compare. Then recompute the body (README.md here).

Source: M. Abdallah, E. Dreik, A. Sassi, M. Paurobally, S. Sassi, "Vibroacoustic sensitivity of an oud soundboard
to bracing geometry", Meccanica 61:89 (2026), CC BY 4.0. A **substitute build plan** (KQ6 a): sourced dimensions go in,
every missing dimension stands as an assumption with a remark in the build plan. The assumptions are set such that the first five
modes hit the five peaks of the measured curve (Fig. 6: 139 / 203 / 280 / 362 / 385 Hz) **if the
accelerometer of the measurement (5.8 g at response point 3) is included in the calculation** (KQ43 a). The build plan describes
the instrument without the accelerometer: its modes are at 141 / 214 / 275 / 373 / 389 Hz (with accelerometer
139 / 203 / 275 / 351 / 389 Hz: +0.3 / +0.2 / −1.9 / −3.0 / +1.1 %).
Reading (KQ42 a): 139 Hz is the mode of the air, 203 Hz the first top-plate mode; the peak at 101 Hz has no
counterpart (presumably neck or shell, which are rigid here).
Derivation: `projects/apps/LumiViz/docs/modellierung/gezupfte-saite/2026-11-19_S207_spruenge_je_taste.md` §12;
search scaffold `…/proben/2026-11-19_S209_oud_*`; the first state `…/2026-11-13_S196_oud_zweiter_fall.md`.

What comes from where:
  Outline           read from Fig. 3 (S195, `…/proben/2026-11-12_S195_oud_umriss.json`; width 37, length 50 cm)
  Wood              Tab. 1 (Sitka spruce, orthotropic; the source computes everything from one material)
  Beams             position read from Fig. 3, dimensions Tab. 2. **Ends 2 mm before the rim — assumption (KQ42 a):** Fig. 3
                    draws them 1.0–1.65 cm before it; built that way the antinode of the radiating mode lies in the hole area
                    instead of at the bridge. The inner ends of beams 4 and 5 at the large hole as drawn
  Holes             radii after the dimensions in Fig. 3 (R 5.3 and R 2.0 cm), position read from Fig. 3
  Rosettes          Fig. 4 and 5 a show rosettes in all three holes; their mass is not sourced.
                    **Assumption (KQ44 a):** mass at the hole rim, 11.4 g at the large and 1 g each at the small holes,
                    as a soft ring (5 mm wide, center 3 mm outside the hole rim, 10 mm high, E 10 MPa, the
                    density from the mass) — carries mass and almost no stiffness
  Shell             21 cm deep (dimension in Fig. 3); assumption: every cross-section is half an ellipse, its depth
                    proportional to the width of the top plate at that position
  Top-plate thickness  assumption 2.23 mm (not in the source; fitted)
  Bridge            position 41 cm below the upper end of the body (dimension in Fig. 3), length 17 cm read from Fig. 3;
                    cross-section 25.8 x 8.6 mm at 650 kg/m3 and E 10 GPa (24.5 g) — assumption, fitted
  Bridge points     one per course, key = the open string in Arabic tuning C2 F2 A2 D3 G3 C4 (D'Addario
                    EJ95A, KQ5 a); distance of the courses 11 mm — assumption
  Damping           from the half-power widths of the isolated peaks in Fig. 6 (139 / 280 / 362 / 385 Hz:
                    η 3.4 / 3.3 / 1.6 / 1.5 %; `…/proben/2026-11-13_S196_oud_abb6_daempfung.py`), least squares
                    for α = b·f + c; extrapolated above 400 Hz
  Air in the cavity end correction 1.52 radii (fitted; with the rosettes in the holes), Q factor set to 30
"""
import json
import math
import pathlib
import sys

OUTLINE = "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-12_S195_oud_umriss.json"
SOURCE = ("M. Abdallah, E. Dreik, A. Sassi, M. Paurobally, S. Sassi, Vibroacoustic sensitivity of an oud soundboard "
          "to bracing geometry, Meccanica 61:89 (2026), CC BY 4.0")

THICKNESS = 0.00223       # m, assumption (KQ45 a; fitted)
DEPTH = 0.21          # m, shell (Fig. 3)
BRIDGE_Y = 0.09         # m from the lower end: 50 − 41 cm (Fig. 3)
BRIDGE = (0.17, 0.0258, 0.0086)  # m: length (Fig. 3), width, height (assumption, fitted)
BRIDGE_DENSITY = 650.0   # kg/m3, assumption
BRIDGE_E = 10.0e9       # Pa, assumption
MOUTH_OPENING = 1.52       # Radii, fitted
RIM_DISTANCE = 0.002  # m, beam ends before the rim (KQ42 a, assumption)
COURSE_SPACING = 0.011  # m, assumption
OPEN_STRINGS = [(36, "C2"), (41, "F2"), (45, "A2"), (50, "D3"), (55, "G3"), (60, "C4")]

BEAMS = [  # Name, y cm, x from, x to (cm; None = up to RIM_DISTANCE before the rim), c mm, width mm (Tab. 2)
    ("brace 1", 4.11, None, None, 10.0, 4.2),
    ("brace 2", 17.53, None, None, 8.0, 4.2),
    ("brace 3", 23.68, None, None, 7.0, 5.0),
    ("brace 5", 30.05, None, -5.8, 7.0, 6.6),
    ("brace 4", 30.05, 5.8, None, 7.0, 6.6),
    ("brace 6", 36.38, None, None, 10.0, 4.2),
    ("brace 7", 39.82, None, None, 10.0, 4.2),
]
BEAM_CENTER = 16.5  # mm, height b in the center (Tab. 2)

HOLES = [  # x cm, y cm, radius cm, corners
    (0.0, 30.0, 5.3, 48),
    (-10.3, 20.4, 2.0, 24),
    (10.3, 20.4, 2.0, 24),
]
ROSETTES = [("rosette", 11.4), ("rosette left", 1.0), ("rosette right", 1.0)]  # Name, mass g (KQ44 a), per hole
RING = (0.003, 0.005, 0.010, 1.0e7, 48)  # m outside the hole rim, width, height, E in Pa, corners


def half_width(contour, y):
    """Half width of the top plate at the height y (m), from the outline."""
    xs = []
    for a, b in zip(contour, contour[1:] + contour[:1]):
        if (a[1] - y) * (b[1] - y) <= 0 and a[1] != b[1]:
            xs.append(a[0] + (y - a[1]) / (b[1] - a[1]) * (b[0] - a[0]))
    return max(xs)


def rib(contour, name, y, x0, x1, c, breadth):
    rim = half_width(contour, y / 100) - RIM_DISTANCE
    a = -rim if x0 is None else x0 / 100
    b = rim if x1 is None else x1 / 100
    return {"name": name, "material": "sitka",
            "line": [[round(a, 5), y / 100], [round((a + b) / 2, 5), y / 100], [round(b, 5), y / 100]],
            "height": [c / 1000, BEAM_CENTER / 1000, c / 1000],
            "width": [breadth / 1000] * 3}


def hole(x, y, r, corners):
    # Polygon with the area of the circle: R² · n/2 · sin(2π/n) = π r²
    radius = r / 100.0 * math.sqrt(2.0 * math.pi / (corners * math.sin(2.0 * math.pi / corners)))
    return [[round(x / 100.0 + radius * math.cos(2.0 * math.pi * k / corners), 6),
             round(y / 100.0 + radius * math.sin(2.0 * math.pi * k / corners), 6)] for k in range(corners)]


def ring_radius(r):
    return r / 100.0 + RING[0]


def rosette_material(name, gramm, r):
    _, breadth, rise, e, _ = RING
    density = gramm / 1000.0 / (2.0 * math.pi * ring_radius(r) * breadth * rise)
    return {"name": name, "kind": "orthotropic", "density": round(density, 2),
            "ex": e, "ey": e, "gxy": 0.4 * e, "gxz": 0.4 * e, "gyz": 0.4 * e, "nuxy": 0.3, "lossFactor": 0.0,
            "source": f"assumed (KQ44 a): carries the mass of the rosette in the hole ({gramm:g} g, not given in the "
                      "source) as a soft ring at the rim of the hole; the density follows from the mass, the modulus "
                      "is set so low that the ring adds almost no stiffness"}


def rosette_rib(name, x, y, r):
    _, breadth, rise, _, corners = RING
    rr = ring_radius(r)
    line_shape = [[round(x / 100.0 + rr * math.cos(2.0 * math.pi * k / corners), 6),
              round(y / 100.0 + rr * math.sin(2.0 * math.pi * k / corners), 6)] for k in range(corners + 1)]
    return {"name": name, "material": name, "line": line_shape, "height": [rise] * (corners + 1), "width": [breadth] * (corners + 1)}


def build(mass):
    # Outline: up on the right, down on the left; x transverse (center 0), y longitudinal from the lower end, meters
    right = [(u[2] / 100.0, u[0] / 100.0) for u in mass["umriss"]]
    left = [(u[1] / 100.0, u[0] / 100.0) for u in reversed(mass["umriss"])]
    contour = [[round(x, 5), round(y, 5)] for x, y in right + left]

    # Volume of the shell: V = (π/2) · (depth / half the largest width) · ∫ b(y)² dy, b = half width
    half = [(u[0] / 100.0, (u[2] - u[1]) / 200.0) for u in mass["umriss"]]
    largest = max(b for _, b in half)
    integral = sum((half[k + 1][0] - half[k][0]) * (half[k][1] ** 2 + half[k + 1][1] ** 2) / 2.0 for k in range(len(half) - 1))
    volume_m3 = math.pi / 2.0 * (DEPTH / largest) * integral

    center = (len(OPEN_STRINGS) - 1) / 2.0
    bridge_g = BRIDGE[0] * BRIDGE[1] * BRIDGE[2] * BRIDGE_DENSITY * 1000.0
    return {
        "format": "lumiviz-instrument-body-plan",
        "version": 11,
        "title": "Oud",
        "description": "Substitute plan of an Arabic oud soundboard with its air cavity (KQ6 a; searched anew in S209: "
                       "KQ42 a-KQ45 a). Outline, brace positions, sound holes, bowl depth, bridge position and length "
                       "from Abdallah et al. 2026 Fig. 3; brace sizes Table 2; wood Table 1. Assumptions: plate "
                       "thickness 2.23 mm, braces ending 2 mm before the rim (Fig. 3 draws 10-16.5 mm), cross-section "
                       "and wood of the bridge, mass of the rosettes in the three holes (carried as soft rings at the "
                       "rims of the holes), cross-section of the bowl, end correction of the holes, rim clamped and "
                       "bowl rigid (as in the source's FE), spacing of the courses at the bridge. Set so that the "
                       "first five modes meet the peaks of the measured response (Fig. 6: 139 / 203 / 280 / 362 / "
                       "385 Hz) within 3 % when the accelerometer of the measurement (5.8 g at response point 3) is "
                       "added; the plan describes the instrument without it (141 / 214 / 275 / 373 / 389 Hz). 139 Hz "
                       "is the air mode, 203 Hz the first mode of the soundboard; the measured peak at 101 Hz has no "
                       "counterpart (neck and bowl are rigid here).",
        "source": SOURCE,
        "units": "SI: m, kg/m^3, Pa",
        "materials": [{
            "name": "sitka", "kind": "orthotropic", "density": 460.0,
            "ex": 10.34e9, "ey": 0.80e9, "gxy": 0.63e9, "gxz": 0.66e9, "gyz": 0.03e9, "nuxy": 0.467,
            "lossFactor": 0.0,
            "source": "Abdallah et al. 2026 Table 1 (x = L, y = R, z = T)"}, {
            "name": "bridgewood", "kind": "orthotropic", "density": BRIDGE_DENSITY,
            "ex": BRIDGE_E, "ey": BRIDGE_E, "gxy": round(BRIDGE_E / 2.6, 1), "gxz": round(BRIDGE_E / 2.6, 1), "gyz": round(BRIDGE_E / 2.6, 1),
            "nuxy": 0.3, "lossFactor": 0.0,
            "source": "assumed: a hardwood bridge taken as isotropic (density and modulus not given in the source)"}]
                     + [rosette_material(name, gramm, l[2]) for (name, gramm), l in zip(ROSETTES, HOLES)],
        "plate": {"material": "sitka", "grainAngle": 90.0, "outline": contour, "thickness": THICKNESS,
                  "holes": [hole(*l) for l in HOLES]},
        "ribs": [rib(contour, *b) for b in BEAMS]
                + [rosette_rib(name, l[0], l[1], l[2]) for (name, _), l in zip(ROSETTES, HOLES)],
        "bridges": [{"name": "bridge", "material": "bridgewood",
                     "line": [[-BRIDGE[0] / 2, BRIDGE_Y], [0.0, BRIDGE_Y], [BRIDGE[0] / 2, BRIDGE_Y]],
                     "height": [BRIDGE[2]] * 3, "width": [BRIDGE[1]] * 3}],
        "bridgePoints": [{"key": piano_key, "x": round((k - center) * COURSE_SPACING, 5), "y": BRIDGE_Y,
                          "source": f"course {len(OPEN_STRINGS) - k} ({name}, open string; Arabic tuning, D'Addario EJ95A); "
                                    "bridge 41 cm below the top of the body (Fig. 3); courses 11 mm apart (assumed)"}
                         for k, (piano_key, name) in enumerate(OPEN_STRINGS)],
        "listeningPoints": [{"name": "front", "x": 0.0, "y": 0.25, "z": 0.5, "source": "assumed: 0.5 m in front of the soundboard"}],
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0, "source": "off: the soundboard closes the bowl"},
        "damping": {"a": 0.0, "b": 0.06, "c": 23.0,
                    "source": "half-power widths of the isolated peaks of the measured response (Abdallah et al. 2026 "
                              "Fig. 6, read from the figure): eta 3.4 / 3.3 / 1.6 / 1.5 % at 139 / 280 / 362 / 385 Hz; "
                              "least squares for alpha = b f + c; extrapolated above 400 Hz"},
        "cavity": {"volume": round(volume_m3, 6), "endCorrection": MOUTH_OPENING, "q": 30.0,
                   "source": "bowl 21 cm deep (Abdallah et al. 2026 Fig. 3, side view); assumed: every cross-section half "
                             "an ellipse with its depth proportional to the width of the soundboard there; end correction "
                             "fitted to the measured air mode at 139 Hz (the holes carry rosettes), Q of the air assumed",
                   "openings": [], "kind": "singlePressure", "tube": {"sections": [], "q": 30.0, "source": ""},
                   "openingModel": "endCorrection", "surroundings": "wall",
                   "innerLoss": {"openings": [], "points": [], "source": ""}},
        "rim": {"support": "clamped", "rotationalStiffness": 0.0, "source": "rim clamped and bowl rigid, as in the FE model of the source (Abdallah et al. 2026); assumed", "sections": []},
        "barOverlap": "first",
        "pointSprings": [],
        "_steg_g": bridge_g,
    }


if __name__ == "__main__":
    args = sys.argv[1:]
    contour = args[args.index("--umriss") + 1] if "--umriss" in args else OUTLINE
    target_path = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    plan = build(json.load(open(contour, encoding="utf-8-sig")))
    bridge_g = plan.pop("_steg_g")
    target_path.mkdir(parents=True, exist_ok=True)
    file = target_path / "oud.lvinstbodyplan"
    file.write_text(json.dumps(plan, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(file, f"(cavity {plan['cavity']['volume'] * 1000:.2f} l, bridge {bridge_g:.1f} g)")
