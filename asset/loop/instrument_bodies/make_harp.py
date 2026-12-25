"""Writes the build plan of the concert harp `concert_harp.lvinstbodyplan` (stage 34k-5, S198; KQ1 a, KQ17 a, KQ18 a, KQ19 a, KQ20 a,
KQ21 a; S199: KQ22 a; S211: KQ46 a, KQ49 a, KQ50 a, KQ51 a, KQ52 a).

Usage (from the project root):
    python -I -B asset/loop/instrument_bodies/make_harp.py [--saiten <saitenorte.json>] [--ziel <folder>]

**The file in the repo is authoritative, not a new run** — first write to a copy with `--ziel` and
compare. Then recompute the body (README.md here).

Source: A. J. Bell, "An Acoustical Investigation of the Concert Harp", PhD, University of St Andrews 1988 — the Salvi
"Orchestra" (46 strings). All numbers read from the image (the text layer of the file is OCR). Derivation:
`projects/apps/LumiViz/docs/modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md`.

Coordinates: x transverse (center 0), y longitudinal from the bass end (0) to the treble (1.31 m). Grain of the soundboard transverse (x).

What comes from where:
  Soundboard        Fig. 2.4 a: 131 cm, 41 -> 10 cm wide, 10 -> 3 mm thick, grain transverse; 1 mm veneer in front (extra)
  Soundboard wood   calibrated on the free soundboard without ribs (Tab. 3.1 / 3.2, eleven modes within 3 %): 500 kg/m3,
                    E 7.3 GPa across the soundboard, 0.855 GPa longitudinal, G 0.45 GPa; mass 1.371 kg (measured 1.28-1.51)
  Cover strip       Fig. 2.4 b: beech, outside in the center, 33 -> 18 mm wide, 5 -> 3 mm high
  Tension strip     Fig. 2.4 d: beech, inside in the center, taken off the drawing (+-1 mm height, +-2 mm width)
  two ribs          Fig. 2.4 c: spruce, 105 cm, 15 -> 7 mm high, 11.5 -> 5 mm wide, halfway to the rim
  Beech             Chabassier, Joly & Chaigne 2013 Tab. I — assumption
  Cavity            Tab. 4.1: 27 l, six openings in the back of the shell (area, lip); longitudinal position from
                    Fig. 2.8 (coarse). S215 (KQ59 a, KQ61 a, KQ63 a): the air as a tube along y — cross-section semicircular,
                    depth equal to half the width (Fig. 2.7, half cone), hence S ~ width^2, set to the volume;
                    end correction such that the Helmholtz mode with all openings is at 190 Hz (ch. 4,
                    KQ60 a); Q factor of the air in the openings 4.4 and longitudinally 28 from Bell's twelve Q factors of the
                    air modes (Fig. 4.8, 4.11-4.15; report sec. 23)
  Rim               supported (elastic with spring 0): the displacement held, the rotation free — checked on the position
                    of the antinodes along the cover strip (Fig. 7.8-7.16; report sec. 11)
  Bass sides        KQ50 a, KQ51 a: the two sides from the bass end to y = 0.6 m as separate sections of the rim with a
                    torsion spring 7000 N, the displacement held (translational spring 1e12 N/m2, as in the fine search) —
                    fitted, without a source: otherwise the soundboard is too soft in the bass part (S(1,1)- without air
                    146 Hz; report sec. 19-20)
  Strings           KQ46 a, KQ49 a, KQ52 a: per string one spring at its eyelet, k = 0.3 E A / L, without loss;
                    diameters and lengths Bell Tab. 2.1 / 2.2, E nylon 4, gut 5.5, steel core 200 GPa (assumptions);
                    0.3 reproduces the five shifts on stringing (Fig. 7.8-7.16) with the smallest sum of
                    squares (report sec. 20.6)
  Treble edge       a section of the rim (KQ20 a, KQ21 a): the displacement not held, translational spring 3e6 N/m2 —
                    fitted, not measured: with it S(1,7) at the eyelets is within the threshold (-5.4 instead of
                    -7.4 dB), the level at Bell's measuring point 2 rises by 5-10 dB (Fig. 6.6; report sec. 12)
  Damping           alpha = a f^2 + c from the Q factors of box G in the harp without strings (Fig. 7.10-7.16:
                    249 / 316 / 432 / 545 / 757 / 905 Hz with Q 39 / 45 / 43 / 31 / 33 / 18; without S(1,6), Q 10);
                    eta = alpha / (2 pi f); extrapolated above 1 kHz
  Bridge points     one per string, at its eyelet in the center of the cover strip (Fig. 2.9, by hand on the image, +-0.5 cm);
                    key = the string with the pedal in the middle (Bell Tab. 2.1 / 2.2 gives the strings in the
                    basic setting, a semitone lower) — assumption: D1 ... G7, the white keys 26 ... 103
  Keys              KQ22 a: per chromatic key 25 ... 104 one bridge point, 80 points at 46 places — the black
                    key at the eyelet of the string below it (pedal down), key 25 at the lowest string (pedal
                    up); the body thus gives a response for every key that one of the 46 strings reaches.
                    Neighboring eyelets differ on average by 1.5 dB per third-octave band, 0.4 dB broadband
Target quantities after KQ40 a and KQ31-2 a (without strings, box G in the harp): both modes with air and S(1,2) ... S(1,6)
in position <= 7 %, place of the strongest antinode <= 2 measuring points, height of the antinodes <= 6 dB; the known
deviations are held with their value by the test "air cavity the bundled harp". Measuring points after Fig. 6.3: y = 0.035 (40 - place) - 0.057 m.
"""
import json
import math
import pathlib
import sys

STRINGS = "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-14_S198_harfe_saitenorte.json"
SOURCE = ("A. J. Bell, An Acoustical Investigation of the Concert Harp, PhD thesis, University of St Andrews 1988 "
          "(Salvi Orchestra, 46 strings); all numbers read from the figures and tables")

LENGTH = 1.31
WIDTH_BASS, WIDTH_TREBLE = 0.41, 0.10
THICKNESS_BASS, THICKNESS_TREBLE = 0.010, 0.003
VENEER = 0.001
STEP = 0.01
# Openings (Tab. 4.1): no., area m2, lip m; longitudinal position (share of the length from the bass end, Fig. 2.8);
# length along the box m (Fig. 2.8, dimension A; no. 6 oval in the bottom block)
OPENINGS = [(1, 91e-4, 0.016, 0.19, 0.165), (2, 93e-4, 0.015, 0.356, 0.180), (3, 77e-4, 0.015, 0.524, 0.184),
              (4, 68e-4, 0.013, 0.694, 0.184), (5, 58e-4, 0.012, 0.87, 0.172), (6, 67e-4, 0.021, 0.03, 0.115)]
# S218 (KQ71 a): the inner loss of the air from Bell's Q factors with only opening 6 open (Fig. 4.8, 4.11-4.15 i, box A in
# sand): Helmholtz and A1-A5, Hz and Q
INNER_ONLY_6 = [(75.0, 10.0), (168.0, 10.0), (283.0, 12.0), (414.0, 23.0), (545.0, 30.0), (680.0, 36.0)]
# Tension strip (Fig. 2.4 d): y from the bass end m, height m, width m
PULL_RIB = [(0.0, 0.020, 0.032), (0.29, 0.025, 0.036), (0.55, 0.019, 0.039), (0.80, 0.013, 0.034), (1.05, 0.0072, 0.027),
             (1.28, 0.0056, 0.020)]
# Frequencies of the 46 strings in the basic setting (Tab. 2.1 / 2.2), string 00 ... 44
STRINGS_HZ = [2960, 2637, 2489, 2218, 1976, 1864, 1661, 1480, 1318, 1244, 1109, 988, 932, 830, 740, 659, 622, 554, 494, 466,
             415, 370, 330, 311, 277, 247, 233, 207, 185, 165, 155, 139, 123, 116, 104, 92, 82, 77, 69, 61, 58, 52, 46, 41, 39,
             35]
NAMES = ["00", "0"] + [str(k) for k in range(1, 45)]
# Strings (Tab. 2.1 / 2.2, read from the image, S198), string 00 ... 34: diameter mm, length m (00 ... 8 nylon, from 9 gut);
# string 35 ... 44: diameter of the steel core mm, length m
GUT_FROM = 10
STRINGS_MONO = [(0.52, 0.071), (0.52, 0.082), (0.56, 0.088), (0.56, 0.095), (0.61, 0.105), (0.62, 0.113), (0.65, 0.123),
               (0.69, 0.132), (0.70, 0.143), (0.69, 0.154), (0.70, 0.164), (0.73, 0.177), (0.76, 0.192), (0.80, 0.208),
               (0.85, 0.225), (0.90, 0.242), (0.95, 0.265), (1.00, 0.285), (1.06, 0.327), (1.12, 0.354), (1.18, 0.385),
               (1.24, 0.421), (1.30, 0.455), (1.36, 0.498), (1.44, 0.542), (1.52, 0.591), (1.60, 0.644), (1.68, 0.699),
               (1.76, 0.753), (1.84, 0.813), (1.92, 0.880), (2.00, 0.945), (2.10, 0.999), (2.20, 1.053), (2.35, 1.103)]
STRINGS_METAL = [(0.80, 1.150), (0.80, 1.180), (0.80, 1.222), (0.85, 1.257), (0.90, 1.299), (0.95, 1.330), (1.00, 1.359),
                 (1.10, 1.397), (1.10, 1.421), (1.25, 1.445), (1.30, 1.475)]
E_NYLON, E_DARM, E_STEEL = 4.0e9, 5.5e9, 200.0e9
FACTOR_STRINGS = 0.3
# Bass sides (KQ50 a, KQ51 a)
BASS_SIDES_TO = 0.6
BASS_SIDES_TORSION_SPRING = 7000.0
HELD = 1.0e12


def string_springs():
    """E A / L in N/m per string 00 ... 44 and the material."""
    result = []
    for i, (d, L) in enumerate(STRINGS_MONO):
        e, kind = (E_NYLON, "nylon, E 4 GPa") if i < GUT_FROM else (E_DARM, "gut, E 5.5 GPa")
        result.append((e * math.pi * (d / 2000) ** 2 / L, f"{kind}, {d} mm, {L} m"))
    for core, L in STRINGS_METAL:
        result.append((E_STEEL * math.pi * (core / 2000) ** 2 / L, f"steel core, E 200 GPa, core {core} mm, {L} m"))
    assert len(result) == len(STRINGS_HZ)
    return result
WHITE = {0, 2, 4, 5, 7, 9, 11}


def breadth(y):
    return WIDTH_BASS + (WIDTH_TREBLE - WIDTH_BASS) * y / LENGTH


# S215 (KQ59 a, KQ61 a, KQ63 a, KQ60 a): the air as a tube along y
VOLUME_M3 = 0.027              # Bell Tab. 4.1
TUBE_STEP = 0.05          # m between two cross-sections (S ~ w^2 is almost linear between them)
# S218 (KQ71 a): the openings from their geometry - end correction and Q factors then do not apply; written are
# the defaults of the library
MOUTH_OPENING = 1.7
Q_FACTOR_OPENINGS = 30.0
Q_FACTOR_LONGITUDINAL = 30.0


def cross_sections():
    """Semicircle with the radius of half the width (Fig. 2.7), set to the volume (trapezoid like the library)."""
    ys = [round(i * TUBE_STEP, 4) for i in range(int(LENGTH / TUBE_STEP) + 1)]
    if ys[-1] < LENGTH:
        ys.append(LENGTH)
    s = [breadth(y) ** 2 for y in ys]
    v = sum(0.5 * (s[i] + s[i - 1]) * (ys[i] - ys[i - 1]) for i in range(1, len(ys)))
    k = VOLUME_M3 / v
    return [{"y": y, "area": round(k * w, 8)} for y, w in zip(ys, s)], k


def keys():
    """Key per string: the basic setting (Bell) plus one semitone — the pedal in the middle."""
    result = []
    for hz in STRINGS_HZ:
        reason = int(round(69.0 + 12.0 * math.log2(hz / 440.0)))
        result.append(reason + 1)
    assert all(t % 12 in WHITE for t in result), "jede Saite liegt mit dem Pedal in der Mitte auf einer weissen Taste"
    assert all(a > b for a, b in zip(result, result[1:])), "die Saiten fallen von 00 nach 44"
    assert result[0] == 103 and result[-1] == 26
    return result


def build(strings):
    assert [s["name"] for s in strings] == NAMES
    # Edges: 0 bass end, 1 right bass side, 2 right side, 3 treble edge, 4 left side, 5 left bass side
    xb = round(breadth(BASS_SIDES_TO) / 2, 5)
    contour = [[-WIDTH_BASS / 2, 0.0], [WIDTH_BASS / 2, 0.0], [xb, BASS_SIDES_TO], [WIDTH_TREBLE / 2, LENGTH],
              [-WIDTH_TREBLE / 2, LENGTH], [-xb, BASS_SIDES_TO]]
    nx, ny = int(round(WIDTH_BASS / STEP)) + 1, int(round(LENGTH / STEP)) + 1
    value_list = []
    for j in range(ny):
        y = min(j * STEP, LENGTH)
        value_list.extend([round(THICKNESS_BASS + (THICKNESS_TREBLE - THICKNESS_BASS) * y / LENGTH + VENEER, 6)] * nx)
    ribs = [{"name": "straining bar", "material": "beech",
               "line": [[0.0, max(0.005, p[0])] for p in PULL_RIB],
               "height": [p[1] for p in PULL_RIB], "width": [p[2] for p in PULL_RIB]}]
    for side_name, name in ((-1, "left"), (1, "right")):
        y0, y1 = 0.10, 1.15
        ribs.append({"name": "harmonic bar " + name, "material": "spruce",
                       "line": [[round(side_name * breadth(y0) / 4, 5), y0], [round(side_name * breadth(y1) / 4, 5), y1]],
                       "height": [0.015, 0.007], "width": [0.0115, 0.005]})
    # KQ22 a: one bridge point per chromatic key — the white key at the eyelet of its string (pedal in the middle),
    # the black one at the eyelet of the string below it (pedal down), key 25 at the lowest string (pedal up)
    points = []
    for s, hz, piano_key in zip(strings, STRINGS_HZ, keys()):
        string_index = f"string {s['name']} (Bell 1988 Table 2.1 / 2.2: {hz} Hz with the pedal up)"
        eyelet = "eyelet on the centre line of the cover bar, read by eye from Fig. 2.9"
        points.append({"key": piano_key, "x": 0.0, "y": s["ort"],
                       "source": f"{string_index}; the key is the string with the pedal in the middle - assumed; {eyelet}"})
        if (piano_key + 1) % 12 not in WHITE:
            points.append({"key": piano_key + 1, "x": 0.0, "y": s["ort"],
                           "source": f"{string_index}; the key is the string with the pedal down - assigned (KQ22 a): a black "
                                     f"key sits on the string below; {eyelet}"})
        if piano_key == 26:
            points.append({"key": 25, "x": 0.0, "y": s["ort"],
                           "source": f"{string_index}; the key is the string with the pedal up - assigned (KQ22 a): the lowest "
                                     f"key sits on the lowest string; {eyelet}"})
    points.sort(key=lambda p: p["key"])
    assert [p["key"] for p in points] == list(range(25, 105)), "je Taste 25 ... 104 genau ein Stegpunkt"
    assert len({p["y"] for p in points}) == len(strings), "80 Tasten an 46 Orten"
    return {
        "format": "lumiviz-instrument-body-plan",
        "version": 11,
        "title": "Concert harp",
        "description": "Soundboard of the Salvi Orchestra concert harp with the air of its soundbox (Bell 1988; KQ1 a, "
                       "KQ17 a to KQ21 a). Spruce board 131 cm, 41 to 10 cm wide, 10 to 3 mm thick, grain across, "
                       "with the beech cover bar outside, the beech straining bar and two spruce bars inside. The wood "
                       "of the board is calibrated on the free board without bars (Tables 3.1 and 3.2). Cavity of 27 l "
                       "with six apertures in the back of the shell. The rim is supported (deflection held, rotation "
                       "free): checked on the position of the antinodes along the cover bar (Figs. 7.8 to 7.16). "
                       "The treble edge is held by a spring only, the bass sides up to 0.6 m carry a rotational "
                       "spring (both fitted, not measured; KQ50 a, KQ51 a). The body is the strung harp (KQ46 a): each "
                       "string is a spring at its eyelet, 0.3 E A / L (KQ52 a). "
                       "Targets without strings (KQ40 a, KQ31-2 a): both modes with air within 7 % of 170 / 216 Hz, "
                       "S(1,2) to S(1,6) within 7 %, the strongest antinode within two testing positions, the "
                       "antinodes within 6 dB; known deviations are held with their values in the test. The shell is "
                       "rigid; the air is a tube along the box (KQ59 a) with the apertures as pistons in a wall from "
                       "their geometry - mass and radiation as matrices, the inner loss from Bell (KQ71 a).",
        "source": SOURCE,
        "units": "SI: m, kg/m^3, Pa",
        "materials": [
            {"name": "spruce", "kind": "orthotropic", "density": 500.0, "ex": 7.3e9, "ey": 0.855e9, "gxy": 0.45e9,
             "gxz": 1.2e9, "gyz": 0.042e9, "nuxy": 0.3, "lossFactor": 0.0,
             "source": "calibrated on the free soundboard without bars (Bell 1988 Tables 3.1 and 3.2: eleven modes within "
                       "3 %, mass 1.371 kg against 1.28-1.51 kg measured); ex across the board (along the grain), ey "
                       "along the board with the veneer; transverse shear assumed"},
            {"name": "beech", "kind": "orthotropic", "density": 750.0, "ex": 13.7e9, "ey": 2.24e9, "gxy": 1.61e9,
             "gxz": 1.06e9, "gyz": 0.46e9, "nuxy": 0.3, "lossFactor": 0.0,
             "source": "assumed: Chabassier, Joly & Chaigne 2013 Table I"}],
        "plate": {"material": "spruce", "grainAngle": 0.0, "outline": contour, "thickness": 0.006,
                  "thicknessGrid": {"origin": [-WIDTH_BASS / 2, 0.0], "step": STEP, "nx": nx, "ny": ny, "values": value_list},
                  "holes": []},
        "ribs": ribs,
        "bridges": [{"name": "cover bar", "material": "beech", "line": [[0.0, 0.005], [0.0, LENGTH - 0.005]],
                     "height": [0.005, 0.003], "width": [0.033, 0.018]}],
        "bridgePoints": points,
        "listeningPoints": [{"name": "front", "x": 0.0, "y": 0.6, "z": 1.0, "source": "assumed: 1 m in front of the soundboard"}],
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0, "source": "off: the soundboard closes the soundbox"},
        "damping": {"a": 2.6e-4, "b": 0.0, "c": 20.5,
                    "source": "fit to the Q of soundbox G in the harp without strings (Bell 1988 Figs. 7.10-7.16: 249 / 316 / "
                              "432 / 545 / 757 / 905 Hz with Q 39 / 45 / 43 / 31 / 33 / 18; S(1,6) with Q 10 left out); "
                              "extrapolated above 1 kHz"},
        "cavity": {"volume": VOLUME_M3, "endCorrection": MOUTH_OPENING, "q": Q_FACTOR_OPENINGS,
                   "source": "volume and apertures: Bell 1988 Table 4.1; the apertures from their geometry (KQ71 a, "
                             "S218): the end correction and the Q of the air are not used",
                   "kind": "tube",
                   "tube": {"sections": cross_sections()[0], "q": Q_FACTOR_LONGITUDINAL,
                            "source": "the soundbox is a half cone with a semicircular section, its depth about half "
                                      "the width of the board along the whole length (Bell 1988 Fig. 2.7) - so the "
                                      "section goes with the width squared, scaled to the volume of Table 4.1 "
                                      f"(factor {cross_sections()[1]:.4f} on the width squared; the outer half circle "
                                      "would give 0.393, the bars, struts and blocks take the rest); with this "
                                      "section the longitudinal air modes with aperture 6 open lie within 0 / -2 / -2 / "
                                      "-3 % of Bell (283 / 414 / 545 / 680 Hz, Figs. 4.12-4.15; KQ59 a, KQ61 a, S215)"},
                   "openings": [{"x": 0.0, "y": round(share * LENGTH, 4), "z": round(-breadth(share * LENGTH) / 2, 4),
                                 "area": area, "lipLength": lip, "length": length,
                                 "source": f"aperture {nr} (Bell 1988 Table 4.1; position and length along the box "
                                           "from Fig. 2.8, a rectangle of that length; depth assumed as half the width "
                                           "of the board)"}
                                for nr, area, lip, share, length in OPENINGS],
                   # S218 (KQ71 a, harp report 24.2, 25.6): the apertures as pistons in a wall from their geometry
                   "openingModel": "geometry",
                   "surroundings": "wall",
                   "innerLoss": {"openings": [5], "points": [{"f": f, "q": q} for f, q in INNER_ONLY_6],
                                 "source": "Q of the air modes of soundbox A in sand with aperture 6 only open (Bell 1988 "
                                           "Figs. 4.8, 4.11-4.15 i: Helmholtz and A1-A5); the computation takes off the "
                                           "radiation of aperture 6. Choice of a wall: Bell finds the Helmholtz mode of "
                                           "the free box at 187 Hz and in sand at 190 Hz (pp. 85, 114 f.)"}},
        "rim": {"support": "elastic", "rotationalStiffness": 0.0,
                "source": "supported: the board sits between the holding bar and the rim bar (Bell 1988 Fig. 2.6); with a "
                          "rotational spring or a clamped rim the antinodes lie 6-9 testing positions too far towards the "
                          "bass (Figs. 7.8-7.16)",
                "sections": [{"name": "treble edge", "edges": [3, 3], "translationalStiffness": 3.0e6,
                              "rotationalStiffness": 0.0,
                              "source": "fitted, not measured: with this spring S(1,7) lies within 6 dB at the eyelets "
                                        "(-5.4 instead of -7.4 dB) and the level at Bell's testing position 2 rises by "
                                        "5 to 10 dB towards the measurement (Bell 1988 Fig. 6.6); the edge sits on the "
                                        "top block of the shell"}] + [
                    {"name": name, "edges": [edge, edge], "translationalStiffness": HELD,
                     "rotationalStiffness": BASS_SIDES_TORSION_SPRING,
                     "source": f"fitted, without a source (KQ50 a, KQ51 a): the side from the bass end to y = "
                               f"{BASS_SIDES_TO} m held (deflection held by a stiff spring of {HELD:g} N/m2, as in "
                               f"the fine search) with a rotational spring of {BASS_SIDES_TORSION_SPRING:g} N; without it "
                               f"the board is too soft in the bass (S(1,1)- without air at 146 Hz); version F4 of "
                               f"the fine search S210, checked against all targets"}
                    for name, edge in (("right bass side", 1), ("left bass side", 5))]},
        "barOverlap": "add",
        "pointSprings": [
            {"x": 0.0, "y": s["ort"], "stiffness": round(FACTOR_STRINGS * ea_l, 3), "lossFactor": 0.0,
             "source": f"string {s['name']} as a spring at its eyelet (KQ46 a, KQ52 a): k = {FACTOR_STRINGS} E A / L, "
                       f"{text} (Bell 1988 Table 2.1 / 2.2; E assumed); the factor fits the five shifts on stringing "
                       f"(Figs. 7.8-7.16) with the least sum of squares; without loss (KQ49 a: assumed, as the probe "
                       f"S209)"}
            for s, (ea_l, text) in zip(strings, string_springs())],
    }


if __name__ == "__main__":
    args = sys.argv[1:]
    source = args[args.index("--saiten") + 1] if "--saiten" in args else STRINGS
    target_path = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    plan = build(json.load(open(source, encoding="utf-8"))["saiten"])
    target_path.mkdir(parents=True, exist_ok=True)
    file = target_path / "concert_harp.lvinstbodyplan"
    file.write_text(json.dumps(plan, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(file, f"({len(plan['bridgePoints'])} bridge points, keys {plan['bridgePoints'][0]['key']}-{plan['bridgePoints'][-1]['key']}, "
          f"cavity {plan['cavity']['volume'] * 1000:.0f} l, {len(plan['cavity']['openings'])} openings)")
