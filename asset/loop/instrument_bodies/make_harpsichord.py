"""Writes the build plan of the harpsichord `harpsichord.lvinstbodyplan` (stage 34k-5, S197; KQ2 a, KQ13 a, KQ14 a).

Usage (from the project root):
    python -I -B asset/loop/instrument_bodies/make_harpsichord.py [--geometrie <json>] [--dicke <json>] [--ziel <folder>]
                                                              [--tiefe <m>] [--offen <share>]

**The file in the repo is authoritative, not a new run** — first write to a copy with `--ziel` and
compare. Then recompute the body (README.md here).

The soundboard is that of the harpsichord by Johann Daniel Dulcken, Antwerp 1755 (MK&G Hamburg, 2000.526), after
R. Bader, N. Plath & K. Kontopidis, "Dulcken 1755 harpsichord …", arXiv 2511.09037 (2025), CC BY 4.0:
  Fig. 2  input of their numerical model: outline, bridge pins 8' and 4', hitchpin rail of the 4', cutoff bar, four ribs
          (read with `…/gezupfte-saite/proben/2026-11-13_S197_dulcken_geometrie.py`, 14 px per cm)
  Fig. 1  measured thickness of the soundboard, 497 points, color steps of 0.5 mm (`…_dulcken_dicke.py`)
  Text    ribs and cutoff bar "about 2 cm", bridges "1.9 - 1.2 cm", hitchpin rail 1 cm; wood of the calculation:
          E longitudinal 11 GPa, longitudinal/transverse 8, density 430, Poisson ratio 0.3; measured: air resonance 37 Hz,
          decay time of the soundboard at the 8' bridge 235 ms
The strings of the `harpsichord` are those of the Taskin 1769 (KQ2 a) — the body is that of another instrument.

What comes from where:
  Outline, bridges, pins, ribs     Fig. 2; the staircase of the numerical model smoothed
  Thickness                        Fig. 1 as a grid of 2 cm (`plate.thicknessGrid`); where the map shows nothing, the
                                   nearest value read
  Height of the ribs               text (2 cm; hitchpin rail 1 cm); widths: hitchpin rail from Fig. 2 (5.5 cm),
                                   ribs 1 cm, cutoff bar 1.5 cm — assumption
  Bridges                          8' 19 mm (bass) to 12 mm (treble) high (reading of "1.9 - 1.2 cm"), 13 to 9 mm
                                   wide; 4' 12 to 9 mm high, 9 to 7 mm wide; beech — assumption
  Wood                             as in the calculation of the source; shear moduli in the ratio of Chabassier 2013
  Rose                             position and diameter (7.7 cm) from the photo below Fig. 1; open share — assumption
  Cavity                           area of the soundboard times depth; the instrument is 256 mm high (online collection
                                   MK&G), the depth below the soundboard is not sourced — assumption 20.7 cm (KQ15 a):
                                   Helmholtz with rigid walls 37.0 Hz like the calculation of the source; with the
                                   compliant soundboard the air mode is at 31.7 Hz, 14 % below the measured 37 Hz
  Bridge points                    per key of the Dulcken (B1 to d''', 35 to 86) one point on the line of the 8' bridge,
                                   evenly distributed transversely like the pins of the 4' bridge (13.0 mm); the nine
                                   keys of the Taskin outside (29 to 34, 87 to 89) at the point of the nearest
                                   edge key (KQ16 a); in addition one point per key on the line of the 4' bridge (GZ12 a)
  Damping                          alpha = 13.8 / T60 with T60 = 235 ms (measured at the 8' bridge), for all frequencies
"""
import json
import math
import pathlib
import sys

PROBES = "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/"
GEOMETRY = PROBES + "2026-11-13_S197_dulcken_geometrie.json"
THICKNESS = PROBES + "2026-11-13_S197_dulcken_dicke.json"
SOURCE = ("R. Bader, N. Plath, K. Kontopidis, Dulcken 1755 harpsichord, arXiv 2511.09037 (2025), CC BY 4.0: Fig. 2 "
          "(geometry), Fig. 1 (measured thickness), both read from the figures; overall size from the online "
          "collection of the Museum fuer Kunst und Gewerbe Hamburg (2000.526)")

DEPTH = 0.207           # m, cavity below the soundboard — assumption (KQ15 a): with it the formula for rigid walls gives
                        # the 37 Hz that the source itself computes from hole radius and volume
TASKIN_FROM, TASKIN_TO = 29, 89   # F1 to f''' — the key range of the `harpsichord` (KQ2 a)
ROSE = (1.402, 0.209)   # m, center
ROSE_RADIUS = 0.0385    # m
ROSE_OPEN = 1.0        # Share of the circle area
T60 = 0.235             # s, measured (Bader et al. 2025, 3.1)
FIRST_KEY = 35        # B1 (BB), 52 keys up to d''' (86)
KEYS = 52


def thinned(line_shape, every_nth):
    result = line_shape[::every_nth]
    if result[-1] != line_shape[-1]:
        result.append(line_shape[-1])
    return result


def smoothed(line_shape, half=2):
    """Moving average along the row of pins (the pins jump by one pixel in the image)."""
    result = []
    for k in range(len(line_shape)):
        part = line_shape[max(0, k - half):k + half + 1]
        result.append([sum(p[0] for p in part) / len(part), sum(p[1] for p in part) / len(part)])
    result[0], result[-1] = list(line_shape[0]), list(line_shape[-1])
    return result


def rib(name, material, line_shape, height_from, height_to, width_from, width_to):
    n = len(line_shape)
    return {"name": name, "material": material,
            "line": [[round(p[0], 4), round(p[1], 4)] for p in line_shape],
            "height": [round(height_from + (height_to - height_from) * k / (n - 1), 5) for k in range(n)],
            "width": [round(width_from + (width_to - width_from) * k / (n - 1), 5) for k in range(n)]}


def keys_at_bridge(bridge8, bridge4, keys):
    """One point per key on the line of the 8' bridge. The strings run longitudinally and are equally far
    apart transversely; the spots of the 8' bridge cannot be assigned to individual keys in the image (in the bass two
    pins per key, otherwise one). Transversely key k therefore lies where the row of the 4' bridge (one pin per
    key) puts it: evenly between its first and last pin."""
    y0, y1 = bridge4[0][1], bridge4[-1][1]
    line_shape = sorted(bridge8, key=lambda p: p[1])
    result = []
    for k in range(keys):
        y = y0 + (y1 - y0) * k / (keys - 1)
        for a, b in zip(line_shape, line_shape[1:]):
            if a[1] <= y <= b[1] and b[1] > a[1]:
                t = (y - a[1]) / (b[1] - a[1])
                result.append([a[0] + t * (b[0] - a[0]), y])
                break
    assert len(result) == keys
    return result


def grid(thickness):
    """The grid read in mm -> m; gaps filled with the nearest value read."""
    nx, ny, w = thickness["nx"], thickness["ny"], thickness["werte"]
    known = [(i, j, w[j][i]) for j in range(ny) for i in range(nx) if w[j][i] is not None]
    value_list = []
    for j in range(ny):
        for i in range(nx):
            v = w[j][i]
            if v is None:
                v = min(known, key=lambda b: (b[0] - i) ** 2 + (b[1] - j) ** 2)[2]
            value_list.append(round(v / 1000.0, 5))
    return {"origin": [0.0, 0.0], "step": thickness["schritt"], "nx": nx, "ny": ny, "values": value_list}


def build(geo, thickness, nesting, open_):
    contour = [[round(p[0], 4), round(p[1], 4)] for p in geo["umriss"]]
    bridge8 = geo["steg8"]
    bridge4 = geo["steg4"]
    keys = keys_at_bridge(bridge8, bridge4, KEYS)
    corners = 32
    r = ROSE_RADIUS * math.sqrt(open_) * math.sqrt(2.0 * math.pi / (corners * math.sin(2.0 * math.pi / corners)))
    hole = [[round(ROSE[0] + r * math.cos(2 * math.pi * k / corners), 5), round(ROSE[1] + r * math.sin(2 * math.pi * k / corners), 5)]
            for k in range(corners)]
    ribs = [rib("4' hitchpin rail", "spruce", thinned(smoothed(geo["anhangleiste4"]["linie"], 1), 1),
                     0.010, 0.010, geo["anhangleiste4"]["breite"], geo["anhangleiste4"]["breite"]),
              rib("cutoff bar", "spruce", geo["querleiste"], 0.020, 0.020, 0.015, 0.015)]
    for n, rp in enumerate(geo["rippen"], 1):
        # the rib ends 1 cm before the cutoff bar and 5 mm before the wall (the line must lie within the plate)
        (x0, y0), (x1, y1) = rp
        long_length = math.dist(rp[0], rp[1])
        a, b = 0.005 / long_length, 1.0 - 0.012 / long_length
        ribs.append(rib(f"rib {n}", "spruce", [[x0 + (x1 - x0) * a, y0 + (y1 - y0) * a], [x0 + (x1 - x0) * b, y0 + (y1 - y0) * b]],
                             0.020, 0.020, 0.010, 0.010))
    bridges = [rib("8' bridge", "beech", thinned(smoothed(bridge8, 3), 4), 0.019, 0.012, 0.013, 0.009),
             rib("4' bridge", "beech", thinned(smoothed(bridge4), 3), 0.012, 0.009, 0.009, 0.007)]
    points = [{"key": FIRST_KEY + k, "x": round(p[0], 4), "y": round(p[1], 4),
               "source": f"key {k + 1} of 52 of the Dulcken 1755 on the line of the 8' bridge (Bader et al. 2025 Fig. 2, read "
                         "from the figure); across the strings evenly spaced as the pins of the 4' bridge"}
              for k, p in enumerate(keys)]
    # KQ16 a: the nine keys of the Taskin outside the Dulcken get the point of the nearest edge key
    rim = "outside the 52 keys of the Dulcken 1755 (KQ16 a): the point of key {} of 52, the nearest one; the soundboard ends there"
    bottom = [{"key": t, "x": points[0]["x"], "y": points[0]["y"], "source": rim.format(1)} for t in range(TASKIN_FROM, FIRST_KEY)]
    top = [{"key": t, "x": points[-1]["x"], "y": points[-1]["y"], "source": rim.format(KEYS)}
            for t in range(FIRST_KEY + KEYS, TASKIN_TO + 1)]
    points = [{**p, "bridge": 0} for p in bottom + points + top]
    # GZ12 a, RG1 a (S304): per key a second point on the 4' bridge, transversely as on the 8' bridge, the edge keys
    # after KQ16 a
    four = keys_at_bridge(bridge4, bridge4, KEYS)
    for t in range(TASKIN_FROM, TASKIN_TO + 1):
        k = min(max(t - FIRST_KEY, 0), KEYS - 1)
        points.append({"key": t, "bridge": 1, "x": round(four[k][0], 4), "y": round(four[k][1], 4),
                       "source": f"key {k + 1} of 52 of the Dulcken 1755 on the line of the 4' bridge (Bader et al. 2025 Fig. 2, read "
                                 "from the figure); across the strings as on the 8' bridge"
                                 + ("" if k == t - FIRST_KEY else "; outside the 52 keys: the nearest one (KQ16 a)")})
    return {
        "format": "lumiviz-instrument-body-plan",
        "version": 12,
        "title": "Harpsichord (soundboard of the Dulcken 1755)",
        "description": "Soundboard of the harpsichord by Johann Daniel Dulcken, Antwerp 1755 (MK&G Hamburg), with its air "
                       "cavity (KQ13 a): outline, both bridges with their pins, the 4' hitchpin rail, cutoff bar and "
                       "four ribs from Fig. 2 of Bader, Plath & Kontopidis 2025, the measured thickness from Fig. 1 as "
                       "a grid. Assumptions: widths of the bars, cross-sections and wood of the bridges, shear moduli, "
                       "open share of the rose, depth of the cavity, rim clamped and case rigid. The strings of the "
                       "instrument `harpsichord` are those of the Taskin 1769 (KQ2 a): another instrument.",
        "source": SOURCE,
        "units": "SI: m, kg/m^3, Pa",
        "materials": [
            {"name": "spruce", "kind": "orthotropic", "density": 430.0,
             "ex": 11.0e9, "ey": 11.0e9 / 8.0, "gxy": 0.66e9, "gxz": 1.2e9, "gyz": 0.042e9, "nuxy": 0.3, "lossFactor": 0.0,
             "source": "Bader et al. 2025, Sect. 2.2 (assumed there: Ex 11 GPa, Ex/Ey 8, density 430, Poisson 0.3); "
                       "shear moduli assumed as in Chabassier, Joly & Chaigne 2013 Table I"},
            {"name": "beech", "kind": "orthotropic", "density": 750.0,
             "ex": 13.7e9, "ey": 2.24e9, "gxy": 1.61e9, "gxz": 1.06e9, "gyz": 0.46e9, "nuxy": 0.3, "lossFactor": 0.0,
             "source": "assumed: beech as in Chabassier, Joly & Chaigne 2013 Table I (the source computes all parts as spruce)"}],
        "plate": {"material": "spruce", "grainAngle": 0.0, "outline": contour, "thickness": 0.0043,
                  "thicknessGrid": grid(thickness), "holes": [hole]},
        "ribs": ribs,
        "bridges": bridges,
        "bridgePoints": points,
        "listeningPoints": [{"name": "above", "x": 0.9, "y": 0.3, "z": 1.0,
                             "source": "assumed: 1 m above the soundboard (as the microphones in Valimaki et al. 2004)"}],
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0, "source": "off: the soundboard closes the case"},
        "damping": {"a": 0.0, "b": 0.0, "c": round(6.0 * math.log(10.0) / T60, 2),
                    "source": "decay time of the soundboard measured at the 8' bridge, T60 = 235 ms (Bader et al. 2025, "
                              "Sect. 3.1): alpha = 6 ln 10 / T60 for all frequencies"},
        "cavity": {"volume": round(geo["flaeche"] * nesting, 5), "endCorrection": 1.7, "q": 30.0,
                   "source": f"area of the soundboard ({geo['flaeche']} m2, Fig. 2) times an assumed depth of {nesting} m "
                             "(the instrument is 256 mm high); rose 7.7 cm wide (photo under Fig. 1); end correction and "
                             "Q of the air assumed. Measured air resonance: 37 Hz (Bader et al. 2025, Sect. 3.2); with this "
                             "depth the rigid-wall Helmholtz frequency is 37 Hz as the source computes it, the mode coupled "
                             "to the soundboard lies 14 % lower (KQ15 a: known deviation)",
                   "openings": [], "kind": "singlePressure", "tube": {"sections": [], "q": 30.0, "source": ""},
                   "openingModel": "endCorrection", "surroundings": "wall",
                   "innerLoss": {"openings": [], "points": [], "source": ""}},
        "rim": {"support": "clamped", "rotationalStiffness": 0.0, "source": "assumed: rim clamped (every plan up to version 5 was computed this way)", "sections": []},
        "barOverlap": "first",
        "pointSprings": [],
    }


if __name__ == "__main__":
    args = sys.argv[1:]

    def number_value(name, default_value):
        return args[args.index(name) + 1] if name in args else default_value

    geo = json.load(open(number_value("--geometrie", GEOMETRY), encoding="utf-8-sig"))
    thickness = json.load(open(number_value("--dicke", THICKNESS), encoding="utf-8-sig"))
    target_path = pathlib.Path(number_value("--ziel", str(pathlib.Path(__file__).resolve().parent)))
    plan = build(geo, thickness, float(number_value("--tiefe", DEPTH)), float(number_value("--offen", ROSE_OPEN)))
    target_path.mkdir(parents=True, exist_ok=True)
    file = target_path / "harpsichord.lvinstbodyplan"
    file.write_text(json.dumps(plan, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(file, f"(cavity {plan['cavity']['volume'] * 1000:.1f} l, {len(plan['bridgePoints'])} bridge points, alpha {plan['damping']['c']} 1/s)")
