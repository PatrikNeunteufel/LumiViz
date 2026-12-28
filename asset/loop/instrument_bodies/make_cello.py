"""Writes the measured body of the cello: `cello.lvinstbodyfit` (description) and `cello.lvinstbody` (stage 36-5, S317;
BO13 a, BO14 a).

Usage (from the project root; needs numpy and scipy):
    python -B asset/loop/instrument_bodies/make_cello.py [--ziel <folder>]

**The files in the repo are authoritative, not a new run** - first write to a copy with `--ziel` and compare. Takes seconds.

Sources: H. Mansour, "The bowed string and its playability: Theory, simulation and analysis", PhD thesis, McGill University
(2016), Fig. 2.13a - bridge admittance of a cello in the direction of the bow, strings damped, calibrated, 90 Hz - 7 kHz. The 55
modes are read off the curve of the body model in that figure (probe `2026-12-26_S312_koerper_fit.py`, S312) and lie within
-0.9 to +1.1 dB of the measured curve per band (S316); the mode at 97 Hz is fitted to the measured curve itself (S317). University of Iowa Musical Instrument Samples, strings 2012 (cello, arco, ff,
anechoic, one position) - course of the radiation over frequency.
Derivation and numbers: `projects/apps/LumiViz/docs/modellierung/bogen-saite/2026-12-28_S317_abstrahlung_cello.md`.

Steps (FIT_VERSION = `kFitVersion` in `InstrumentBody/Body.hpp`; one number for all fit scripts):
  1 Modes        MODES: frequency, Q and modal mass at the bridge; the shape value is 1 / sqrt(mass)
  2 Drawn modes  above 7 kHz nothing is measured. Density as counted on a cello by Schleske (61 modes up to 1.5 kHz; a plate has
                 the same density at all frequencies), spread at the bridge from the mean conductance 5-7 kHz (mean Re Y =
                 density * phi^2 / 4), damping law from the modes 200-1500 Hz. 7-10 kHz drawn here and written as modes,
                 10-20 kHz the statistical part
  3 Radiation    RADIATION: course per band (partial n of the bowed string is as strong as 1 / n, the rounded corner of the string
                 separated). It leaves the magnitude free: as large as possible with no frequency radiating more power than it takes
                 in. Below 310 Hz a mode radiates alike in all directions, above it the phase is drawn (seed 1)
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import figure_body
from make_guitar import FIT_VERSION

NAME = "cello"
TO, DRAWN_TO, STAT_TO = 7200.0, 10000.0, 20000.0      # the last mode read off lies at 7.1 kHz
FROM = 60.0
KEYS = [36, 43, 50, 57]
STRING_NAMES = ["4 (C2)", "3 (G2)", "2 (D3)", "1 (A3)"]
LISTENING = ("left", "right")
SEED, DRAWN_SEED = 1, 2
MONOPOLE_TO = 310.0                     # 660 Hz of the violin, scaled by the length of the body (0.355 to 0.75 m)
DENSITY = 61 / 1500.0
TITLE = "Cello (Mansour)"
RANGE = (36, 81)                        # keys of the estimate of the loudness
AUDIBLE_FROM = FROM
DAMPING_BAND, DAMPING_TEXT = (200.0, 1500.0), "200-1500 Hz"
CONDUCTANCE_BAND = (5000.0, 7000.0)
# Mansour 2016 Fig. 2.13a: f in Hz, Q, modal mass at the bridge in kg. The mode at 97 Hz is fitted to the measured curve (S317, probe
# 2026-12-28_S317_cello_mode97.py): the curve of the body model is 3 dB too high and too narrow there (Q 78)
MODES = [
    (60.493, 132.618, 3.74913), (97.001, 34.624, 4.024), (128.026, 72.752, 24.3935), (161.013, 79.106, 5.05337),
    (166.004, 50.466, 4.34703), (189.031, 39.157, 0.321947), (199.471, 35.149, 0.628413), (266.068, 97.080, 9.85731),
    (276.015, 92.772, 7.15114), (295.454, 11.412, 1.28638), (314.831, 35.016, 0.426641), (331.084, 49.703, 2.95212),
    (367.687, 30.391, 0.376563), (386.609, 34.798, 0.310317), (400.995, 95.776, 4.62861), (433.016, 56.599, 0.211912),
    (466.286, 32.200, 1.43128), (537.059, 22.846, 0.199142), (560.849, 58.049, 1.43789), (583.941, 65.671, 3.17282),
    (642.392, 41.583, 0.421261), (682.114, 52.107, 0.410876), (710.884, 51.652, 0.80939), (731.076, 30.206, 0.530175),
    (762.867, 41.216, 0.263865), (835.735, 75.822, 0.633859), (853.890, 43.504, 0.194322), (898.352, 10.635, 0.421832),
    (968.081, 44.408, 0.0860269), (1073.389, 24.997, 0.0756032), (1095.523, 85.326, 0.289197), (1207.181, 10.737, 0.142969),
    (1274.129, 158.793, 4.67336), (1314.233, 104.850, 4.38984), (1380.433, 90.295, 3.44098), (1427.724, 88.039, 4.85087),
    (1484.021, 92.744, 1.90157), (1514.247, 65.909, 0.684388), (1548.025, 43.148, 0.665545), (1602.684, 40.269, 1.01137),
    (1717.341, 23.353, 0.0849672), (1781.906, 111.842, 1.11319), (1832.685, 67.579, 0.312662), (1880.512, 45.458, 0.180193),
    (1988.761, 32.375, 0.129289), (2053.246, 21.720, 0.0867893), (2124.776, 37.734, 0.167654), (2195.087, 64.433, 0.414057),
    (2382.766, 14.345, 0.0685254), (2463.806, 53.355, 0.734222), (2857.526, 16.262, 0.193058), (4159.430, 4.000, 0.112516),
    (5123.959, 35.345, 0.995365), (6065.040, 4.000, 0.15294), (7100.000, 4.000, 0.785304),
]
# Iowa ff: bands in Hz, dB against the mean of 180 Hz - 1.4 kHz (probe 2026-12-28_S317_iowa_hochton.py)
EDGES = [60, 90, 125, 180, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000]
RADIATION = [-19.8, 0.0, 1.5, 1.7, -0.6, -0.8, 0.7, -1.0, 0.0, -0.1, 3.9, -2.1, -6.3, -7.3, -4.6]
RADIATION_FROM_10K = -7.0               # mean of 10-13 kHz (-6.3) and 13-16 kHz (-8.0) in power
SOURCE = ("H. Mansour, The bowed string and its playability: Theory, simulation and analysis, PhD thesis, McGill University (2016), "
          "Fig. 2.13a: bridge admittance of a cello in the direction of the bow; course of the radiation: University of Iowa "
          "Electronic Music Studios, Musical Instrument Samples (strings 2012), cello arco ff, own measurement")
TEXT = ("Measured body: modes of the bridge admittance of a cello after Mansour 2016, course of the radiation from Iowa "
        "recordings. Four bridge points, one per open string, with the same value; two listening points at 1.2 m in drawn "
        "directions; 7-10 kHz drawn modes, above that a statistical part. bridgeAngle 0 is the direction of the bow.")


def description_text(check_result):
    return {
        "format": "lumiviz-instrument-body-fit",
        "version": 1,
        "fitVersion": FIT_VERSION,
        "title": "Cello (Mansour)",
        "source": SOURCE,
        "measurement": {"files": [], "content": "no measured data published: modes read off the curve of the body model in the figure (vector "
                                                "graphic), the one at 97 Hz off the measured curve; listed in make_cello.py",
                        "notStated": "outside 90 Hz - 7 kHz nothing is measured; the mode at 60 Hz comes from the body model"},
        "method": {"modes": "sum of phi^2 i w / (w0^2 - w^2 + 2 i s w), phi = 1 / sqrt(modal mass); strings damped",
                   "radiation": "BO14 a: course per band from the level of the partials of 100 notes ff (partial n as strong as 1 / n), "
                                "the rounded corner of the string separated (zero up to n = 4); magnitude: the largest at which no "
                                "frequency radiates more power than it takes in; real weight with a drawn sign below "
                                f"{MONOPOLE_TO:.0f} Hz, drawn phase per listening point above (seed {SEED})",
                   "statistical": f"above {TO:.0f} Hz: density 61 modes per 1.5 kHz (counted by Schleske on a cello), spread at the "
                                  "bridge from the mean conductance 5-7 kHz, damping law from the modes 200-1500 Hz; up to "
                                  f"{DRAWN_TO:.0f} Hz drawn by the script (seed {DRAWN_SEED}) and written as modes"},
        "bridgePoints": [{"key": k, "source": f"open string {n}: the one measured point (corner at the C string), the same for all "
                                              "four strings - assumption"} for k, n in zip(KEYS, STRING_NAMES)],
        "listeningPoints": [{"name": n, "source": "a drawn direction at 1.2 m (the radiation is known as a course over frequency only)"}
                            for n in LISTENING],
        "assumptions": ["bridgeAngle 0 means the direction of the bow, not the normal of the top plate",
                        "all four strings meet the bridge with the same shape value",
                        "the radiation comes from another cello and one microphone position; above 8 kHz it may be up to 5 dB too high "
                        "(cross-check against a measurement with 32 microphones); which mode radiates how strongly within a band is "
                        "not measured",
                        "the wolf note lies at F#3 to G3, on the strongest modes of this body"],
        "check": check_result,
    }


if __name__ == "__main__":
    figure_body.run(sys.modules[__name__])
