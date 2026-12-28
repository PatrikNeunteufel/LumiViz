"""Shared by make_cello.py and make_viola.py: a body whose modes are read off a published curve of the bridge admittance (stage
36-5, S317). `i` is the module of the instrument with its values (MODES, RADIATION, ...) and texts.

Steps: modes as given; above the measured range drawn modes (up to DRAWN_TO written as modes, up to STAT_TO the statistical part);
radiation per band with the largest magnitude at which no frequency radiates more power than it takes in.
"""
import json
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from make_violin import BODY_VERSION, DENSITY_AIR, POWER, SPEED, correction, loudness_over_range, radiation, terms  # sets the threads before numpy
from make_guitar import FIT_VERSION, drag, fingerprint_of

import numpy as np
from scipy.optimize import nnls


def statistics(i, fj, s, phi):
    use = (fj >= i.DAMPING_BAND[0]) & (fj < i.DAMPING_BAND[1])
    b, c = nnls(np.stack([fj[use], np.ones(use.sum())], axis=1) / fj[use][:, None], 2 * s[use] / fj[use])[0]
    f = np.arange(*i.CONDUCTANCE_BAND, 1.0)
    mean = float((terms(2 * np.pi * f, fj, s).real @ phi ** 2).mean())
    st = {"fromHz": i.DRAWN_TO, "toHz": i.STAT_TO, "density": i.DENSITY, "rise": 0.0,
          "bridgeSpread": [float(np.sqrt(4 * mean / i.DENSITY))] * len(i.KEYS), "bridgeAngle": 0.0, "parallelFactor": 0.0,
          "radiation": [1.0] * len(i.LISTENING), "seed": i.SEED, "bandFromHz": i.DAMPING_BAND[0], "bandToHz": i.DAMPING_BAND[1], "bandModes": int(use.sum()),
          "damping": [0.0, float(b), float(c)]}
    between = drag({**st, "fromHz": i.TO, "toHz": i.DRAWN_TO, "seed": i.DRAWN_SEED})
    return st, mean, np.array(between[0]), np.array(between[1]), np.abs(np.array(between[2])[:, 0])


def set_statistical_radiation(i, st, mean, target):
    f = np.arange(i.DRAWN_TO, i.STAT_TO, 5.0)
    w = 2 * np.pi * f
    drawn = drag(st)
    fd = np.array(drawn[0])
    p2 = np.abs(terms(w, fd, np.array(drawn[1])) * w[:, None]) ** 2 @ np.array(drawn[2])[:, 0] ** 2
    st["radiation"] = [float(target / np.sqrt(p2).mean())] * len(i.LISTENING)
    return {"drawnModes": len(fd), "drawnFirstHz": [float(v) for v in fd[:3]], "drawnLastHz": float(fd[-1]),
            f"meanConductance{i.CONDUCTANCE_BAND[0] / 1000:.0f}to{i.CONDUCTANCE_BAND[1] / 1000:.0f}kHz": round(mean, 5),
            "radiatedShareAbove10kHz": round(float((p2 * st["radiation"][0] ** 2 * POWER).mean() / mean), 3)}


def body(i, modes, st, fingerprint, seconds):
    a, b, c = st["damping"]
    return {
        "format": "lumiviz-instrument-body",
        "version": BODY_VERSION,
        "title": i.TITLE,
        "description": i.TEXT + f" See {i.NAME}.lvinstbodyfit.",
        "units": "f in Hz; eta loss factor; bridge: mode shape at the bridge point along the measured direction, 1/sqrt(kg) (modal "
                 "mass 1/value^2); radiation: complex pressure per modal acceleration at the listening point, sqrt(kg)/m^2",
        "origin": "measurement",
        "plan": {"file": "", "fingerprint": ""},
        "measurement": {"file": f"{i.NAME}.lvinstbodyfit", "fingerprint": fingerprint, "fitVersion": FIT_VERSION},
        "computation": {"version": 0, "mesher": "", "solver": f"read off a figure (make_{i.NAME}.py)", "order": 0, "meshForHz": 0,
                        "fromHz": i.WHOLE[0] if hasattr(i, "WHOLE") else i.FROM, "toHz": i.DRAWN_TO, "unknowns": 0, "seconds": round(seconds, 1)},
        "bridgePoints": i.KEYS,
        "bridgePointBridges": [0] * len(i.KEYS),
        "listeningPoints": list(i.LISTENING),
        "air": {"density": DENSITY_AIR, "speedOfSound": SPEED},
        "damping": {"law": "alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)", "a": a, "b": b, "c": c,
                    "source": "drawn modes and statistical part only: fitted to the modes " + i.DAMPING_TEXT + "; the loss factor of each mode "
                              "below is read off",
                    "perMaterial": "not used: no materials"},
        "materials": [],
        "modes": modes,
        "statistical": {"fromHz": st["fromHz"], "toHz": st["toHz"], "density": st["density"], "rise": st["rise"],
                        "bridgeSpread": st["bridgeSpread"], "bridgeAngle": st["bridgeAngle"],
                        "parallelFactor": st["parallelFactor"], "radiation": st["radiation"], "seed": str(st["seed"]),
                        "bandFromHz": st["bandFromHz"], "bandToHz": st["bandToHz"], "bandModes": st["bandModes"],
                        "materialShares": [], "damping": {"a": a, "b": b, "c": c}},
    }


def make(i, target_path):
    start = time.time()
    table = np.array(i.MODES)
    fj, s, phi = table[:, 0], np.pi * table[:, 0] / table[:, 1], 1 / np.sqrt(table[:, 2])
    st, mean, fd, sd, phid = statistics(i, fj, s, phi)
    fj, s, phi = np.concatenate([fj, fd]), np.concatenate([s, sd]), np.concatenate([phi, phid])
    fine = np.arange(i.FROM - 5, i.DRAWN_TO, 0.5)
    bands = list(zip(i.EDGES[:-1], i.EDGES[1:]))
    band_of = np.clip(np.searchsorted(i.EDGES, fj, side="right") - 1, 0, len(bands) - 1)
    course = 10 ** (np.array(i.RADIATION) / 20)
    # the magnitude: first far below the limit, then scaled up to it (the radiated power grows with the square)
    scale = 1e-3
    share = largest_share(i, fine, fj, s, phi, radiation(fine, fj, s, phi, bands, course * scale, band_of, i.MONOPOLE_TO, i.AUDIBLE_FROM)[1])
    scale *= np.sqrt(0.97 / share)
    wanted, end = None, 1.0
    if hasattr(i, "CORRECTION"):                                 # BO25 a
        wanted = (i.CORRECTION_EDGES, i.CORRECTION, i.CORRECTION_FROM)
        end = float(correction(i.DRAWN_TO, i.CORRECTION_EDGES, i.CORRECTION))
    weights, p2, radiation_check = radiation(fine, fj, s, phi, bands, course * scale, band_of, i.MONOPOLE_TO, i.AUDIBLE_FROM, wanted, True)
    if wanted is not None:
        end *= 10 ** (radiation_check["scaleAfterCorrectionDb"] / 20)
    st_check = set_statistical_radiation(i, st, mean, scale * end * 10 ** (i.RADIATION_FROM_10K / 20))
    received = terms(2 * np.pi * fine, fj, s).real @ phi ** 2
    check_result = {
        "modes": len(fj), "modesReadOff": len(i.MODES), "modesDrawn": len(fd), "smallestConductance": float(received.min()),
        "radiationAt0Db": round(float(scale), 4), "radiation": radiation_check,
        "loudnessOverRangeLu": dict(zip(("span", "largestJump", "meanJump"), loudness_over_range(fine, p2, range(i.RANGE[0], i.RANGE[1] + 1))),
                                    note=f"estimate: sawtooth of equal bridge force, keys {i.RANGE[0]}-{i.RANGE[1]}, mean over all directions; "
                                         "threshold BO2 a 15 / 12 / 3"),
        "statistical": st_check,
    }

    modes = [{"f": float(f), "eta": float(2 * sj / (2 * np.pi * f)), "airShare": 0.0, "springShare": 0.0, "tubeShare": 0.0,
              "airLoss": 0.0, "materialShares": [], "bridge": [float(q)] * len(i.KEYS), "bridgeAngle": 0.0,
              "radiation": [[g.real, g.imag] for g in row]} for f, sj, q, row in zip(fj, s, phi, weights)]
    whole = getattr(i, "WHOLE", None)                           # f, Q, mass: the instrument moving as a whole, silent
    if whole:
        modes.insert(0, {**modes[0], "f": whole[0], "eta": 0.999 / whole[1], "bridge": [float(1 / np.sqrt(whole[2]))] * len(i.KEYS),
                         "radiation": [[0.0, 0.0]] * len(i.LISTENING)})
    content = (json.dumps(i.description_text(check_result), indent=1) + "\n").encode("utf-8")
    (target_path / f"{i.NAME}.lvinstbodyfit").write_bytes(content)
    k = body(i, modes, st, fingerprint_of(content), time.time() - start)
    (target_path / f"{i.NAME}.lvinstbody").write_bytes((json.dumps(k, indent=4) + "\n").encode("utf-8"))
    return check_result


def largest_share(i, f, fj, s, phi, p2):
    received = terms(2 * np.pi * f, fj, s).real @ phi ** 2
    return float((p2 * POWER / received)[f >= i.AUDIBLE_FROM].max())


def run(i):
    """`make_<instrument>.py [--ziel <folder>]`"""
    args = sys.argv[1:]
    target = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    target.mkdir(parents=True, exist_ok=True)
    print(json.dumps(make(i, target), indent=1))
