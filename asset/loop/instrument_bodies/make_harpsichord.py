"""Schreibt den Bauplan des Cembalos `harpsichord.lvinstbodyplan` (Stufe 34k-5, S197; KQ2 a, KQ13 a, KQ14 a).

Aufruf (vom Projekt-Root):
    python -I -B asset/loop/instrument_bodies/make_harpsichord.py [--geometrie <json>] [--dicke <json>] [--ziel <ordner>]
                                                              [--tiefe <m>] [--offen <anteil>]

**Massgebend ist die Datei im Repo, nicht ein neuer Lauf** — zuerst mit `--ziel` in eine Kopie schreiben und
vergleichen. Danach den Koerper neu rechnen (README.md hier).

Der Boden ist der des Cembalos von Johann Daniel Dulcken, Antwerpen 1755 (MK&G Hamburg, 2000.526), nach
R. Bader, N. Plath & K. Kontopidis, „Dulcken 1755 harpsichord …“, arXiv 2511.09037 (2025), CC BY 4.0:
  Abb. 2  Eingabe ihres Rechenmodells: Umriss, Stegstifte 8' und 4', Anhangleiste des 4', Querleiste, vier Rippen
          (gelesen mit `…/gezupfte-saite/proben/2026-11-13_S197_dulcken_geometrie.py`, 14 px je cm)
  Abb. 1  gemessene Dicke des Bodens, 497 Punkte, Farbstufen von 0,5 mm (`…_dulcken_dicke.py`)
  Text    Rippen und Querleiste „about 2 cm“, Stege „1.9 - 1.2 cm“, Anhangleiste 1 cm; Holz der Rechnung:
          E laengs 11 GPa, laengs/quer 8, Dichte 430, Querzahl 0,3; gemessen: Luftresonanz 37 Hz, Abklingzeit des
          Bodens am 8'-Steg 235 ms
Die Saiten des `harpsichord` sind die des Taskin 1769 (KQ2 a) — der Koerper ist der eines anderen Instruments.

Was woher kommt:
  Umriss, Stege, Stifte, Leisten   Abb. 2; die Treppe des Rechenmodells geglaettet
  Dicke                            Abb. 1 als Raster von 2 cm (`plate.thicknessGrid`); wo die Karte nichts zeigt, der
                                   naechste gelesene Wert
  Hoehe der Leisten                Text (2 cm; Anhangleiste 1 cm); Breiten: Anhangleiste aus Abb. 2 (5,5 cm),
                                   Rippen 1 cm, Querleiste 1,5 cm — Annahme
  Stege                            8' 19 mm (Bass) bis 12 mm (Diskant) hoch (Lesart von „1.9 - 1.2 cm“), 13 bis 9 mm
                                   breit; 4' 12 bis 9 mm hoch, 9 bis 7 mm breit; Buche — Annahme
  Holz                             wie die Rechnung der Quelle; Schubmoduln im Verhaeltnis wie bei Chabassier 2013
  Rose                             Lage und Durchmesser (7,7 cm) aus dem Foto unter Abb. 1; offener Anteil — Annahme
  Hohlraum                         Flaeche des Bodens mal Tiefe; das Instrument ist 256 mm hoch (Sammlung online
                                   MK&G), die Tiefe unter dem Boden ist nicht belegt — Annahme 20,7 cm (KQ15 a):
                                   Helmholtz bei starrer Wand 37,0 Hz wie die Rechnung der Quelle; mit dem
                                   nachgiebigen Boden liegt die Luftmode bei 31,7 Hz, 14 % unter den gemessenen 37 Hz
  Stegpunkte                       je Taste des Dulcken (H1 bis d''', 35 bis 86) ein Punkt auf der Linie des 8'-Stegs,
                                   quer gleichmaessig verteilt wie die Stifte des 4'-Stegs (13,0 mm); die neun
                                   Tasten des Taskin ausserhalb (29 bis 34, 87 bis 89) am Punkt der naechsten
                                   Randtaste (KQ16 a); dazu je Taste ein Punkt auf der Linie des 4'-Stegs (GZ12 a)
  Daempfung                        alpha = 13,8 / T60 mit T60 = 235 ms (gemessen am 8'-Steg), fuer alle Frequenzen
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

DEPTH = 0.207           # m, Hohlraum unter dem Boden — Annahme (KQ15 a): mit ihr gibt die Formel fuer starre Waende
                        # die 37 Hz, die die Quelle aus Lochradius und Volumen selbst rechnet
TASKIN_FROM, TASKIN_TO = 29, 89   # F1 bis f''' — der Umfang des `harpsichord` (KQ2 a)
ROSE = (1.402, 0.209)   # m, Mitte
ROSE_RADIUS = 0.0385    # m
ROSE_OPEN = 1.0        # Anteil der Kreisflaeche
T60 = 0.235             # s, gemessen (Bader u. a. 2025, 3.1)
FIRST_KEY = 35        # H1 (HH), 52 Tasten bis d''' (86)
KEYS = 52


def thinned(line_shape, every_nth):
    result = line_shape[::every_nth]
    if result[-1] != line_shape[-1]:
        result.append(line_shape[-1])
    return result


def smoothed(line_shape, half=2):
    """Gleitendes Mittel entlang der Stiftreihe (die Stifte springen im Bild um ein Pixel)."""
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
    """Je Taste ein Punkt auf der Linie des 8'-Stegs. Die Saiten laufen laengs und liegen quer gleich weit
    auseinander; die Flecken des 8'-Stegs lassen sich im Bild nicht einzelnen Tasten zuordnen (im Bass zwei
    Stifte je Taste, sonst einer). Quer liegt Taste k deshalb dort, wo die Reihe des 4'-Stegs (ein Stift je
    Taste) sie hinlegt: gleichmaessig zwischen ihrem ersten und letzten Stift."""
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
    """Das gelesene Raster in mm -> m; Luecken mit dem naechsten gelesenen Wert gefuellt."""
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
        # die Rippe endet 1 cm vor der Querleiste und 5 mm vor der Wand (die Linie muss in der Platte liegen)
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
    # KQ16 a: die neun Tasten des Taskin ausserhalb des Dulcken bekommen den Punkt der naechsten Randtaste
    rim = "outside the 52 keys of the Dulcken 1755 (KQ16 a): the point of key {} of 52, the nearest one; the soundboard ends there"
    bottom = [{"key": t, "x": points[0]["x"], "y": points[0]["y"], "source": rim.format(1)} for t in range(TASKIN_FROM, FIRST_KEY)]
    top = [{"key": t, "x": points[-1]["x"], "y": points[-1]["y"], "source": rim.format(KEYS)}
            for t in range(FIRST_KEY + KEYS, TASKIN_TO + 1)]
    points = [{**p, "bridge": 0} for p in bottom + points + top]
    # GZ12 a, RG1 a (S304): je Taste ein zweiter Punkt auf dem 4'-Steg, quer wie auf dem 8'-Steg, die Randtasten nach KQ16 a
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
