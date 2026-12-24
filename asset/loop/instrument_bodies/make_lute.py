"""Schreibt den Bauplan der Laute `lute.lvinstbodyplan` (Stufe 34k-5, S197; KQ4 a, KQ6 a, KQ11 a, KQ12 a; seit S232
LK1 a bis LK5 a).

Aufruf (vom Projekt-Root):
    python -I -B asset/loop/instrument_bodies/make_lute.py [--umriss <laute_umriss.json>] [--ziel <ordner>]

**Massgebend ist die Datei im Repo, nicht ein neuer Lauf** — zuerst mit `--ziel` in eine Kopie schreiben und
vergleichen. Danach den Koerper neu rechnen (README.md hier).

Ein **Ersatz-Bauplan** (KQ6 a) aus zwei Quellen, die verschiedene Lauten beschreiben:
  Form     J. Santa Maria Bouquet, Messzeichnung der Laute von Sixtus Rauwolf 1598 (CL.93), Musikmuseet Kopenhagen,
           2020 (Vektor-PDF 1:1; gelesen mit `…/gezupfte-saite/proben/2026-11-13_S197_laute_umriss.py`)
  Ziel     J. Woodhouse, „The acoustics of double decays“, JASA 150 (2021), Abb. 1: gemessene Stegadmittanz einer
           8-choerigen Renaissancelaute mit 0,625 m Mensur (aus dem Bild gelesen, `…_laute_abb1_kurve.txt`)
Die Rauwolf-Laute hat 677,4 mm Mensur (Masszahl Steg–Sattel); nach KQ12 a gehen alle Laengen mal 625/677,4 ein.
Zielgroessen nach LK1 a (erweitert KQ11 a), gerechnet am Messpunkt der Quelle (Steg, zwischen Chor 1 und 2) mit der
Last der gedaempften Saiten (2,47 N s/m): je Terzband 100-1000 Hz das Mittel Modell minus Messung <= 3 dB; die Spitzen
132 / 277 / 341 / 476 Hz in Lage (5 %) und Hoehe (±6 dB); die Breite bei -3 dB der Spitzen 132 / 341 / 476 Hz auf ±30 %.
Herleitung: `projects/apps/LumiViz/docs/modellierung/gezupfte-saite/2026-11-13_S197_laute.md`; die Groessen der Decke
aus der dritten Suche S231 (LK5 a, LK6 a, `…/proben/2026-12-02_S231_laute_suche/suche3_beste.txt`, Geruest
`…/proben/2026-12-02_S231_laute_suche.py`, das diesen Schreiber ueber die Konstanten unten aendert).

Was woher kommt:
  Umriss, Rose      Rauwolf-Zeichnung (475 x 326,5 mm; Rose 110 mm, Mitte 287,4 mm ueber dem unteren Ende), mal Massstab
  Steg              Lage 89 mm ueber dem unteren Ende, 139 mm lang, 12 mm breit (Masszahlen der Zeichnung)
  Hohlraum          aus den sieben Querschnitten der Zeichnung 14,0 l, mal Massstab hoch drei
  Holz              Sitka-Fichte wie bei der Oud (Abdallah u. a. 2026 Tab. 1) — Annahme (LK2 a: die Querwerte streuten
                    unter den guten Fassungen ueber den ganzen Bereich, festgehalten)
  Stegpunkte        je Chor einer, Taste = die leere Saite (8-choerig in G: Woodhouse & Lynch-Aird 2019 Tab. II);
                    Spanne der Saiten 122,5 mm (Masszahl am Steg der Zeichnung, dort fuer elf Choere) — Annahme
  Suche S231        gegen Woodhouse 2021 Abb. 1 angepasst (LK5 a): Decke 2,86 mm; Balken 11,7 mm in der Mitte, 6,2 mm an
                    den Enden, der zweite zu 82 %, der unterste 15,0 mm hoeher, der zweite 6,8 mm tiefer (Lagen am
                    Original); Stegleiste 14,6 g und 12,6 mm hoch am Original (nach dem Massstab im Bauplan 12,4 g, die
                    Hoehe bleibt); Rose zu 84 % offen; Rand als Drehfeder 2,6e4 N
  Daempfung, Luft   alpha = 0,00008 f + 39,07 1/s, Guete der Luft 30,2: zur Decke aus der Suche angepasst, am Netz des
                    Koerpers (LK6 a, S232; am Netz der Suche waren es 53,57 1/s und 26,5)
Bekannte Abweichungen (LK6 a): Baender 159-200, 252-317, 317-400 und 504-800 Hz, Breiten 341 / 476 Hz — sie haengen am
Modell der Decke auf starrer Muschel.
"""
import json
import math
import pathlib
import sys

OUTLINE = "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-13_S197_laute_umriss.json"
SOURCE = ("Shape: J. Santa Maria Bouquet, measured drawing of the lute by Sixtus Rauwolf 1598 (CL.93), Musikmuseet "
          "Copenhagen, 2020, scaled by 625/677.4. Targets: J. Woodhouse, The acoustics of double decays, JASA 150 "
          "(2021), Fig. 1 (bridge admittance of an 8-course Renaissance lute, CC BY 4.0), read from the figure")

SCALE = 625.0 / 677.4   # Mensur der gemessenen Laute durch die der Rauwolf-Laute (KQ12 a)
# Die Groessen der dritten Suche S231 (LK5 a) mit den Stellen aus `suche3_beste.txt`
THICKNESS = 2.86002            # mm
BEAM_HEIGHT = 11.7099     # mm in der Mitte
SECOND_SHARE = 0.818621  # Hoehe des zweiten Balkens durch die der uebrigen
BEAMS = [(128.0 + 14.9805, BEAM_HEIGHT), (190.0 - 6.78883, BEAM_HEIGHT * SECOND_SHARE)] + \
         [(y, BEAM_HEIGHT) for y in (228.0, 287.4, 347.0, 392.0, 432.0)]  # mm am Original
BEAM_END = 6.24654      # mm
BEAM_WIDTH = 4.5        # mm, Annahme
ROSE_OPEN = 0.839032      # Anteil der Kreisflaeche
VOLUME_M3 = 14.0             # l am Original (Querschnitte der Zeichnung)
BRIDGE_Y = 89.0 + 6.0        # mm: Vorderkante 89 (Masszahl), Leiste 12 mm breit
BRIDGE_LENGTH = 139.0        # mm (Masszahl)
BRIDGE_WIDTH = 12.0         # mm (Masszahl)
BRIDGE_MASS = 0.0145515     # kg am Original (im Bauplan mal Massstab hoch zwei, die Hoehe wird nicht skaliert)
BRIDGE_HEIGHT = 12.5756       # mm
BRIDGE_DENSITY = BRIDGE_MASS / (BRIDGE_HEIGHT / 1000.0 * BRIDGE_LENGTH / 1000.0 * BRIDGE_WIDTH / 1000.0)  # kg/m3, so wie die Suche
RIM_TORSION_SPRING = 10.0 ** 4.41164   # N, ein Wert fuer den ganzen Rand (LK4 a)
# LK6 a (S232): Daempfung und Guete der Luft am Netz des Koerpers angepasst (5 kHz, Moden bis 1,5 kHz;
# `…/proben/2026-12-03_S232_laute_feinnetz.py fall`), nicht am Netz der Suche
DAMPING_B = 0.00008      # alpha = b f + c (1/s, f in Hz)
DAMPING_C = 39.074
Q_FACTOR_AIR = 30.16
STRING_SPAN = 122.5      # mm (Masszahl)
OPEN_STRINGS = [(38, "D2"), (41, "F2"), (43, "G2"), (48, "C3"), (53, "F3"), (57, "A3"), (62, "D4"), (67, "G4")]


def build(mass):
    s = SCALE
    half = [(p[0], (p[2] - p[1]) / 2.0) for p in mass["umriss"]]   # halbe Breite je Station (mm), symmetrisch

    def half_width(y):
        for k in range(len(half) - 1):
            if half[k][0] <= y <= half[k + 1][0]:
                t = (y - half[k][0]) / (half[k + 1][0] - half[k][0])
                return half[k][1] + t * (half[k + 1][1] - half[k][1])
        return 0.0

    def m(v):
        return round(v * s / 1000.0, 5)

    # Umriss: unten rund (feiner), dann alle 10 mm, oben am Halsansatz gerade
    stations = [0.0, 2.5, 5.0, 7.5, 10.0, 15.0, 20.0, 30.0] + [float(v) for v in range(40, 470, 10)] + [472.5]
    right = [(max(half_width(y), 0.0), y) for y in stations]
    right[0] = (0.0, 0.0)
    top = mass["laenge"]
    points = right + [(right[-1][0], top), (-right[-1][0], top)] + [(-x, y) for x, y in reversed(right[1:])]
    contour = [[m(x), m(y)] for x, y in points]

    rose_y, rose_r = mass["rose"]["x"], mass["rose"]["durchmesser"] / 2.0
    hole_r = rose_r * math.sqrt(ROSE_OPEN)
    corners = 48
    rr = hole_r * math.sqrt(2.0 * math.pi / (corners * math.sin(2.0 * math.pi / corners)))  # Vieleck mit der Kreisflaeche
    hole = [[round(rr * math.cos(2 * math.pi * k / corners) * s / 1000, 6),
             round((rose_y + rr * math.sin(2 * math.pi * k / corners)) * s / 1000, 6)] for k in range(corners)]

    def rib(name, y, x0, x1, rise):
        return {"name": name, "material": "spruce",
                "line": [[m(x0), m(y)], [m((x0 + x1) / 2), m(y)], [m(x1), m(y)]],
                "height": [BEAM_END * s / 1000, rise * s / 1000, BEAM_END * s / 1000],
                "width": [BEAM_WIDTH * s / 1000] * 3}

    ribs = []
    for n, (y, rise) in enumerate(BEAMS, 1):
        b = half_width(y) - 1.0             # bis an die Muschel (1 mm vor dem Umriss)
        if abs(y - rose_y) < hole_r + 2.0:    # schneidet die Rose: geteilt, 3 mm vor ihrem Rand endend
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
