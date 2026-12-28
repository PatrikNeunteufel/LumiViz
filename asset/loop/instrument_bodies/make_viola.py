"""Writes the measured body of the viola: `viola.lvinstbodyfit` (description) and `viola.lvinstbody` (stage 36-5, S317; BO15 a).

Usage (from the project root; needs numpy and scipy):
    python -B asset/loop/instrument_bodies/make_viola.py [--ziel <folder>]

**The files in the repo are authoritative, not a new run** - first write to a copy with `--ziel` and compare. Takes seconds.

Sources: E. Maestre, G. P. Scavone, J. O. Smith, "Digital modeling of bridge driving-point admittances from measurements on
violin-family instruments", SMAC 2013, Fig. 4 - bridge admittance of a viola in the direction of the bow, strings damped, magnitude
and phase. The axis names no reference; read as 1 s/kg, the violin of the same figure lies 0.9 dB above the three violins of this
folder and the cello 0.3 dB above the one of Mansour. University of Iowa Musical Instrument Samples, strings 2012 (viola, arco, ff,
anechoic, one position) - course of the radiation over frequency.
Derivation and numbers: `projects/apps/LumiViz/docs/modellierung/bogen-saite/2026-12-28_S317_koerper_viola.md`.

Steps (FIT_VERSION = `kFitVersion` in `InstrumentBody/Body.hpp`; one number for all fit scripts), computed by figure_body.py:
  1 Modes        MODES: frequency, Q and modal mass at the bridge, fitted to the curve from 110 Hz to 6 kHz (probe
                 `2026-12-28_S317_viola_fit.py`, 0.3 to 0.5 dB per band); the shape value is 1 / sqrt(mass). The fit finds a delay of -6 us left in the
                 figure, the same for its violin, viola and cello, and takes it out. One silent mode at 40 Hz stands for
                 the viola moving as a whole
  2 Drawn modes  above 6 kHz: density of the fitted modes up to 3 kHz (above that they overlap and the fit joins them), spread at
                 the bridge from the mean conductance 5-6 kHz, damping law from the modes 1-6 kHz. 6-10 kHz written as modes,
                 10-20 kHz the statistical part
  3 Radiation    RADIATION as for the cello (BO14 a). Below 570 Hz a mode radiates alike in all directions, above it the phase is
                 drawn (seed 1). Then CORRECTION as for the violin (BO25 a, S320), from 350 Hz on
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import figure_body
from make_guitar import FIT_VERSION

NAME = "viola"
TITLE = "Viola (Maestre)"
FROM, TO, DRAWN_TO, STAT_TO = 110.0, 6000.0, 10000.0, 20000.0
KEYS = [48, 55, 62, 69]
STRING_NAMES = ["4 (C3)", "3 (G3)", "2 (D4)", "1 (A4)"]
RANGE = (48, 96)                        # keys of the estimate of the loudness
LISTENING = ("left", "right")
SEED, DRAWN_SEED = 1, 2
MONOPOLE_TO = 570.0                     # 660 Hz of the violin, scaled by the length of the body (0.355 to 0.41 m)
AUDIBLE_FROM = 125.0
WHOLE = (40.0, 2.0, 0.31)               # f, Q, mass of the viola in its holder moving as a whole, silent, from the fit
DENSITY = 72 / 2890.0                 # fitted modes 110 Hz - 3 kHz
DAMPING_BAND, DAMPING_TEXT = (1000.0, 6000.0), "1-6 kHz"
CONDUCTANCE_BAND = (5000.0, 6000.0)
# Maestre et al. 2013 Fig. 4, Y_hh of the viola: f in Hz, Q, modal mass at the bridge in kg
MODES = [
    (115.294, 39.242, 39.659), (117.843, 38.183, 17.7178), (120.248, 45.235, 18.1397), (132.917, 20.475, 37.3367),
    (154.304, 15.032, 4.09379), (171.466, 178.392, 26.3032), (249.768, 18.652, 0.742222), (271.358, 21.606, 3.9922),
    (325.543, 7.482, 0.414173), (355.003, 24.877, 0.851923), (362.991, 27.762, 0.44354), (389.815, 15.896, 0.224824),
    (413.598, 55.938, 472.206), (423.459, 13.131, 0.348597), (451.664, 17.058, 0.0983618), (477.945, 15.413, 0.165156),
    (546.711, 37.245, 4.06183), (595.273, 123.035, 24.4001), (604.031, 78.874, 26.2776), (638.353, 22.081, 1.06999),
    (684.089, 63.480, 732.246), (703.517, 16.082, 1.30172), (752.666, 21.142, 1.35725), (766.152, 55.164, 429.156),
    (782.622, 44.786, 0.656325), (785.514, 22.585, 0.383654), (808.349, 70.228, 2.68945), (856.948, 15.699, 0.92667),
    (904.128, 19.649, 0.300499), (932.002, 25.899, 0.134629), (958.750, 52.427, 1.19238), (1020.422, 20.537, 0.173879),
    (1058.558, 47.315, 0.120047), (1095.651, 35.640, 0.145852), (1127.006, 68.822, 2.18784), (1161.048, 112.225, 1.12064),
    (1167.037, 36.592, 0.235548), (1206.060, 36.423, 0.632969), (1244.351, 29.493, 0.0905587), (1271.334, 81.045, 15.8242),
    (1328.917, 69.724, 1.13131), (1353.689, 42.343, 0.949526), (1389.350, 37.844, 0.240338), (1429.420, 37.049, 0.203405),
    (1457.203, 38.813, 0.0594617), (1520.029, 187.977, 5.00476), (1540.902, 72.215, 0.46295), (1593.370, 41.347, 0.0913563),
    (1620.478, 64.161, 0.448244), (1645.003, 31.751, 0.142656), (1686.765, 73.393, 0.34494), (1791.003, 25.187, 0.0758849),
    (1857.400, 49.387, 0.35933), (1932.001, 20.460, 0.0435821), (1981.276, 57.773, 0.0650929), (2023.652, 62.203, 0.0541319),
    (2028.948, 17.385, 5224.8), (2075.700, 55.956, 0.0777389), (2101.969, 35.536, 0.0457571), (2175.068, 27.292, 0.0129873),
    (2214.490, 47.815, 0.0812346), (2227.911, 44.146, 1.31039), (2281.018, 54.497, 0.0592634), (2309.995, 44.627, 39311.7),
    (2329.256, 82.997, 0.58265), (2331.171, 45.256, 0.0920434), (2386.506, 34.768, 0.0460375), (2588.006, 171.483, 1.29559),
    (2604.681, 113.358, 1.06413), (2671.982, 45.813, 0.316605), (2732.167, 42.014, 0.144948), (2821.487, 32.832, 0.103737),
    (3070.574, 42.175, 0.0635882), (3149.469, 82.842, 0.404478), (3350.248, 13.297, 0.0515342), (3514.615, 94.002, 1.24259),
    (3785.769, 28.743, 0.128361), (3838.712, 76.167, 4.40849), (3925.075, 45.392, 0.268753), (4110.711, 23.352, 0.115856),
    (4220.977, 64.087, 0.333961), (4451.098, 42.016, 0.420751), (4644.266, 19.777, 0.336165), (4938.667, 6.283, 0.0648242),
]
# Iowa ff: bands in Hz, dB against the mean of 300 Hz - 1.5 kHz (probe 2026-12-28_S317_iowa_hochton.py)
EDGES = [125, 190, 300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000]
RADIATION = [-21.4, -1.8, 1.6, -0.1, -2.7, 1.3, -0.8, -1.1, -0.3, -5.3, -9.0, -11.5, -13.3, -15.1]
RADIATION_FROM_10K = -13.8              # mean of 10-13 kHz (-13.9) and 13-16 kHz (-13.7) in power
# BO25 a: dB per band, mean of Iowa and TinySOL (ff) minus this body at the partials of the core (probe
# 2026-12-28_S319_abstrahlung_aus_stegkraft.py); 0 below 350 Hz
CORRECTION_EDGES = [250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000]
CORRECTION_FROM = 350.0
CORRECTION = [2.4, -1.5, -3.8, 2.3, 0.6, 3.8, 3.2, 4.6, 5.1, 4.7]
SOURCE = ("E. Maestre, G. P. Scavone, J. O. Smith, Digital modeling of bridge driving-point admittances from measurements on "
          "violin-family instruments, SMAC 2013, Fig. 4: bridge admittance of a viola in the direction of the bow; course of the "
          "radiation: University of Iowa Electronic Music Studios, Musical Instrument Samples (strings 2012), viola arco ff, own "
          "measurement; correction from 350 Hz on: the same and TinySOL (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz, Zenodo 3685367, CC BY 4.0), own measurement")
TEXT = ("Measured body: modes fitted to the bridge admittance of a viola after Maestre, Scavone and Smith 2013, course of the radiation "
        "from Iowa recordings. Four bridge points, one per open string, with the same value; two listening points at 1.2 m in drawn "
        "directions; 6-10 kHz drawn modes, above that a statistical part. bridgeAngle 0 is the direction of the bow.")


def description_text(check_result):
    return {
        "format": "lumiviz-instrument-body-fit",
        "version": 1,
        "fitVersion": FIT_VERSION,
        "title": TITLE,
        "source": SOURCE,
        "measurement": {"files": [], "content": "no measured data published: magnitude and phase read off the curve of a figure (vector "
                                                "graphic) and fitted; the modes are listed in make_viola.py",
                        "notStated": "the reference of the axis in dB (read as 1 s/kg, checked against the violin and the cello of the "
                                     "same figure), name and size of the viola; below 100 Hz the figure shows the holder"},
        "method": {"modes": "sum of phi^2 i w / (w0^2 - w^2 + 2 i s w), phi = 1 / sqrt(modal mass), fitted 110 Hz - 6 kHz, relative "
                            "error, delay free (-6 us, the same for the three instruments of the figure); one silent mode at "
                            "40 Hz (Q 2) for the viola moving as a whole; strings damped",
                   "radiation": "BO15 a, as BO14 a: course per band from the level of the partials of 100 notes ff (partial n as strong "
                                "as 1 / n), the rounded corner of the string separated (zero up to n = 4); magnitude: the largest at "
                                "which no frequency radiates more power than it takes in; real weight with a drawn sign below "
                                f"{MONOPOLE_TO:.0f} Hz, drawn phase per listening point above (seed {SEED}); BO25 a: from 350 Hz on corrected per band to "
                                "the mean of the recordings Iowa and TinySOL (ff), with the bridge force of the computed core; targetPaPerN is "
                                "the value before it",
                   "statistical": f"above {TO:.0f} Hz: density of the fitted modes 110 Hz - 3 kHz, spread at the bridge from the mean "
                                  f"conductance 5-6 kHz, damping law from the modes {DAMPING_TEXT}; up to {DRAWN_TO:.0f} Hz drawn by "
                                  f"the script (seed {DRAWN_SEED}) and written as modes"},
        "bridgePoints": [{"key": k, "source": f"open string {n}: the one measured point (edge of the bridge), the same for all four "
                                              "strings - assumption"} for k, n in zip(KEYS, STRING_NAMES)],
        "listeningPoints": [{"name": n, "source": "a drawn direction at 1.2 m (the radiation is known as a course over frequency only)"}
                            for n in LISTENING],
        "assumptions": ["bridgeAngle 0 means the direction of the bow, not the normal of the top plate",
                        "all four strings meet the bridge with the same shape value",
                        "the radiation comes from another viola and one microphone position, without a cross-check; which mode "
                        "radiates how strongly within a band is not measured"],
        "check": check_result,
    }


if __name__ == "__main__":
    figure_body.run(sys.modules[__name__])
