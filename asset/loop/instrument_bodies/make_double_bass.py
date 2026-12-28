"""Writes the measured body of the double bass: `double_bass.lvinstbodyfit` (description) and `double_bass.lvinstbody` (stage 36-5,
S317; BO16 a).

Usage (from the project root; needs numpy and scipy):
    python -B asset/loop/instrument_bodies/make_double_bass.py <folder of the raw data> --ziel <folder>

**The two files are not in the repo and must not get there:** the measured data name no licence. Until it is settled this script
refuses to write next to the shipped bodies. The files lie in the folder of the measured data, subfolder `body`.

Sources: M. Rau, J. O. Smith, J. S. Abel, "A comparison of modal parameter extraction methods when applied to measurements of
stringed instruments", Forum Acusticum 2023, DOI 10.61782/fa.2023.0418, raw data of the bass by Wan Bernadel (five impacts: force,
velocity by laser, acceleration, sound pressure of one near microphone). University of Iowa Musical Instrument Samples, strings
2012 (double bass, arco, ff, anechoic, one position) - course of the radiation above 340 Hz.
Derivation and numbers: `projects/apps/LumiViz/docs/modellierung/bogen-saite/2026-12-28_S317_koerper_kontrabass.md`.

Steps (FIT_VERSION = `kFitVersion` in `InstrumentBody/Body.hpp`; one number for all fit scripts):
  1 Curves       velocity and pressure per force over the five impacts (H1); laser and hammer count in opposite directions
  2 Modes        fit of make_violin.py, 45 Hz to 6 kHz; one silent mode at 22 Hz stands for the bass moving as a whole
  3 Drawn modes  above 6 kHz as in figure_body.py: 6-10 kHz written as modes, 10-20 kHz the statistical part
  4 Radiation    below 340 Hz a real weight per mode, fitted to pressure per force with a free delay; above it the course of the
                 Iowa recordings, joined in the two bands below 340 Hz. The magnitude of the whole is the largest at which no
                 frequency radiates more power than it takes in, as for the cello and the viola. Before that CORRECTION as for the
                 violin (BO25 a, S320), over all bands
"""
import hashlib
import json
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import make_violin  # sets the threads before numpy
from make_violin import POWER, corrected, correction, fit_modes, loudness_over_range, terms
from make_guitar import FIT_VERSION, fingerprint_of
import figure_body

import numpy as np
from scipy.io import loadmat

NAME = "double_bass"
TITLE = "Double bass (Wan Bernadel)"
FROM, TO, DRAWN_TO, STAT_TO = 45.0, 6000.0, 10000.0, 20000.0
KEYS = [28, 33, 38, 43]
STRING_NAMES = ["4 (E1)", "3 (A1)", "2 (D2)", "1 (G2)"]
RANGE = (28, 72)                        # keys of the estimate of the loudness
LISTENING = ("left", "right")
SEED, DRAWN_SEED = 1, 2
WHOLE_HZ, WHOLE_Q = 22.0, 2.0
MICROPHONE_TO = 340.0
DAMPING_BAND, DAMPING_TEXT = (1000.0, 6000.0), "1-6 kHz"
CONDUCTANCE_BAND = (4500.0, 6000.0)
DENSITY_BAND = (1800.0, 6000.0)
# Iowa ff: bands in Hz, dB against the mean of 170 Hz - 1.4 kHz (probe 2026-12-28_S317_iowa_hochton.py)
EDGES = [60, 85, 120, 170, 240, 340, 480, 680, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000]
RADIATION = [7.8, 8.9, 6.0, 4.3, -4.9, 0.7, -2.7, -3.4, 1.5, -0.6, -5.2, -9.1, -8.8, -8.6, -5.9]
RADIATION_FROM_10K = -8.8               # no partials there: mean of 2.8-8 kHz carried on - assumption
# BO25 a: dB per band, mean of Iowa and TinySOL (ff) minus this body at the partials of the core (probe
# 2026-12-28_S319_abstrahlung_aus_stegkraft.py)
CORRECTION_EDGES = [60, 90, 125, 180, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000]
CORRECTION = [11.5, 5.0, 6.3, -2.3, -1.9, -1.1, 0.4, 1.7, 3.3, 3.1, 5.9, 6.5, 7.3, 11.0]
RATE, N = 48000, 1 << 18
LISTENING_DISTANCE = 1.2
SOURCE = ("M. Rau, J. O. Smith, J. S. Abel, A comparison of modal parameter extraction methods when applied to measurements of stringed "
          "instruments, Forum Acusticum 2023, raw data of the double bass (no licence stated for the data); course of the radiation "
          "above 340 Hz: University of Iowa Electronic Music Studios, Musical Instrument Samples (strings 2012), double bass arco ff, "
          "own measurement; correction over all bands: the same and TinySOL (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz, Zenodo 3685367, CC BY 4.0), own measurement")
TEXT = ("Measured body: modes fitted to the bridge admittance of a double bass from the raw data of Rau, Smith and Abel 2023, radiation "
        "below 340 Hz from the sound pressure of the same measurement, above from Iowa recordings. Four bridge points, one per open "
        "string, with the same value; two listening points at 1.2 m; 6-10 kHz drawn modes, above that a statistical part. bridgeAngle "
        "0 is the measured direction, taken as the direction of the bow.")


def read(folder):
    """f, velocity per force, pressure per force, files. Force: the first 4 ms; answer: 1.5 s with a soft end."""
    sums = {line.split(None, 1)[1].strip().lstrip("*"): line.split()[0]
            for line in (folder / "SHA256SUMS").read_text(encoding="utf-8").splitlines() if line.strip()}
    n = int(1.5 * RATE)
    end = np.ones(n)
    end[-(n // 4):] = 0.5 + 0.5 * np.cos(np.pi * np.arange(n // 4) / (n // 4))
    force, answer, files = [], [], []
    for path in sorted((folder / "MeasurementsLab" / "OtherInstruments" / "BassWanBernadel").glob("*.mat")):
        name = path.relative_to(folder).as_posix()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if sums.get(name) != digest:
            sys.exit(f"{name} is not the file from the archive (SHA-256 differs)")
        x = loadmat(path)["indata"]
        x = x - x[-RATE:].mean(axis=0)
        hit = x[:192, 0].copy()
        hit[-48:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(48) / 48)
        force.append(np.fft.rfft(hit, N))
        answer.append(np.fft.rfft(x[:n, [1, 3]] * end[:, None], N, axis=0))
        files.append({"file": name, "sha256": digest})
    if len(files) != 5:
        sys.exit(f"five measurements of the double bass expected under {folder}, found {len(files)}")
    F, R = np.array(force), np.array(answer)
    H = (R * np.conj(F)[..., None]).sum(0) / (np.abs(F) ** 2).sum(0)[:, None]
    return np.fft.rfftfreq(N, 1 / RATE), -H[:, 0], H[:, 1], files


def microphone_weights(f, p, fj, s, phi):
    """Real weight per mode from pressure per force up to MICROPHONE_TO; modes a little above take part, but are not used."""
    m = (f >= FROM) & (f < MICROPHONE_TO)
    f, p = f[m][::2], p[m][::2]
    w = 2 * np.pi * f
    part = fj < 1.15 * MICROPHONE_TO
    g = 1 / (np.abs(p) + 0.1 * np.abs(p).max())
    A = terms(w, fj[part], s[part]) * phi[part] * 1j * w[:, None] * g[:, None]
    M = np.concatenate([A.real, A.imag])
    best = None
    for delay in np.arange(0.0, 3.0, 0.05):
        q = p * g * np.exp(1j * w * delay * 1e-3)
        x = np.linalg.lstsq(M, np.concatenate([q.real, q.imag]), rcond=1e-3)[0]
        error = np.sqrt(np.mean(np.abs(A @ x - q) ** 2) / np.mean(np.abs(q) ** 2))
        if best is None or error < best[0]:
            best = float(error), float(delay), x
    weight = np.zeros(len(fj))
    weight[np.flatnonzero(part)] = best[2]
    weight[fj >= MICROPHONE_TO] = 0.0
    return weight, best[0], best[1]


def radiate(fine, fj, s, phi, low):
    """Complex weights per mode and listening point, mean square pressure per force, check."""
    P = terms(2 * np.pi * fine, fj, s) * 2j * np.pi * fine[:, None] * phi
    received = terms(2 * np.pi * fine, fj, s).real @ phi ** 2
    low_p2 = np.abs(P @ low) ** 2
    inside = [(fine >= a) & (fine < b) for a, b in zip(EDGES[:-1], EDGES[1:])]
    first = EDGES.index(int(MICROPHONE_TO))
    course = 10 ** (np.array(RADIATION) / 20)
    target = course * np.sqrt(low_p2[inside[first - 2] | inside[first - 1]]).mean() / course[first - 2:first].mean()
    high = fj >= MICROPHONE_TO
    band = np.clip(np.searchsorted(EDGES, fj[high], side="right") - 1, first, len(inside) - 1)
    H = np.abs(P[:, high]) ** 2
    level = np.full(len(inside), 0.02)
    for _ in range(80):
        p2 = low_p2 + H @ level[band] ** 2
        for b in range(first, len(inside)):
            level[b] *= np.clip(target[b] / np.sqrt(p2[inside[b]]).mean(), 0.5, 2) ** 0.7
    magnitude = low.copy()
    magnitude[high] = level[band]

    def squared(weight):
        return np.abs(P[:, ~high] @ weight[~high]) ** 2 + H @ weight[high] ** 2

    magnitude, correction_check = corrected(fine, squared, magnitude, fj, (CORRECTION_EDGES, CORRECTION, 0.0), MICROPHONE_TO)      # BO25 a
    p2 = squared(magnitude)
    share = p2 * POWER / received
    scale = float(np.sqrt(0.97 / share.max()))
    p2, share = p2 * scale ** 2, share * scale ** 2
    draw = make_violin.Random(SEED)
    weights = [[complex(g * scale * (np.exp(2j * np.pi * draw.equal()) if h else 1.0)) for _ in LISTENING] for g, h in zip(magnitude, high)]
    check = {"bands": [{"fromHz": a, "toHz": b, "bodyPaPerN": round(float(np.sqrt(p2[m]).mean()), 4),
                        "radiatedShare": round(float((p2[m] * POWER).sum() / received[m].sum()), 3)}
                       for a, b, m in zip(EDGES[:-1], EDGES[1:], inside)],
             **correction_check,
             "largestRadiatedShare": round(float(share.max()), 3), "largestShareAtHz": float(fine[share.argmax()]),
             "largestShareBelow340Hz": round(float(share[fine < MICROPHONE_TO].max()), 3)}
    return weights, p2, scale * target[0] / course[0], scale, check


def description_text(files, check_result):
    return {
        "format": "lumiviz-instrument-body-fit",
        "version": 1,
        "fitVersion": FIT_VERSION,
        "title": TITLE,
        "source": SOURCE,
        "measurement": {"files": files,
                        "content": "columns force N, velocity m/s (laser), acceleration m/s^2, sound pressure Pa; 48 kHz, 4 s",
                        "notStated": "licence of the data, place and direction of hammer and laser at the bridge, position of the "
                                     "microphone, whether the strings were damped"},
        "method": {"modes": "sum of phi^2 i w / (w0^2 - w^2 + 2 i s w), residue as a square, delay free, 45 Hz - 6 kHz, relative error; "
                            f"one silent mode at {WHOLE_HZ:.0f} Hz (Q {WHOLE_Q:.0f}) for the double bass moving as a whole",
                   "radiation": f"BO16 a: below {MICROPHONE_TO:.0f} Hz a real weight per mode, fitted to the sound pressure per force of the same "
                                "measurement (delay free); above it the course per band from the level of the partials of Iowa ff, the "
                                f"rounded corner of the string separated, drawn phase per listening point (seed {SEED}); magnitude: "
                                "the largest at which no frequency radiates more power than it takes in; BO25 a: before that corrected per "
                                "band to the mean of the recordings Iowa and TinySOL (ff), with the bridge force of the computed core",
                   "statistical": f"above {TO:.0f} Hz: density of the fitted modes 1.8-6 kHz, spread at the bridge from the mean conductance "
                                  f"4.5-6 kHz, damping law from the modes {DAMPING_TEXT}; up to {DRAWN_TO:.0f} Hz drawn by the script "
                                  f"(seed {DRAWN_SEED}) and written as modes"},
        "bridgePoints": [{"key": k, "source": f"open string {n}: the one measured point, the same for all four strings - assumption"}
                         for k, n in zip(KEYS, STRING_NAMES)],
        "listeningPoints": [{"name": n, "source": "below 340 Hz the direction of the one microphone, above a drawn direction, at 1.2 m"}
                            for n in LISTENING],
        "assumptions": ["the measured direction at the bridge is the one in which the bow moves the strings",
                        "all four strings meet the bridge with the same shape value",
                        "the microphone stood close to the instrument: below 340 Hz its near field is taken as the course at 1.2 m",
                        "above 10 kHz the radiation is carried on from 2.8-8 kHz, the recordings show no partials there"],
        "check": check_result,
    }


def make(folder, target_path):
    start = time.time()
    this = sys.modules[__name__]
    f, Y, p, files = read(folder)
    make_violin.FROM, make_violin.TO, make_violin.WHOLE_HZ, make_violin.WHOLE_Q = FROM, TO, WHOLE_HZ, WHOLE_Q
    m = (f >= FROM) & (f < TO)
    grid, y = f[m][::4], Y[m][::4]
    shift = np.exp(-2j * np.pi * grid * 1.2e-3)                   # the fit expects a delay around 1.2 ms
    fj, s, phi, phi0, tau, fit = fit_modes(grid, y * shift)
    fit = fit / shift
    this.DENSITY = float(((fj >= DENSITY_BAND[0]) & (fj < DENSITY_BAND[1])).sum() / (DENSITY_BAND[1] - DENSITY_BAND[0]))
    this.WHOLE = (WHOLE_HZ, WHOLE_Q, float(1 / phi0 ** 2))
    st, mean, fd, sd, phid = figure_body.statistics(this, fj, s, phi)
    fitted = len(fj)
    fj, s, phi = np.concatenate([fj, fd]), np.concatenate([s, sd]), np.concatenate([phi, phid])
    fine = np.arange(40.0, DRAWN_TO, 0.5)
    low, error, delay = microphone_weights(f, p, fj, s, phi)
    weights, p2, at_0_db, scale, radiation_check = radiate(fine, fj, s, phi, low)
    st_check = figure_body.set_statistical_radiation(this, st, mean, at_0_db * float(correction(DRAWN_TO, CORRECTION_EDGES, CORRECTION)) * 10 ** (RADIATION_FROM_10K / 20))
    areas = ((45, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 3000), (3000, 6000))
    ratio = 20 * np.log10(np.abs(fit / y))
    check_result = {
        "modes": len(fj) + 1, "modesFitted": fitted, "modesDrawn": len(fd), "massAsAWholeKg": round(this.WHOLE[2], 3),
        "delayUs": round(1e6 * (tau - 1.2e-3), 1),
        "bridgeErrorDb": {f"{a}-{b}": round(float(np.sqrt(np.mean(ratio[(grid >= a) & (grid < b)] ** 2))), 2) for a, b in areas},
        "smallestConductance": float((terms(2 * np.pi * fine, fj, s).real @ phi ** 2).min()),
        "microphone": {"relativeError": round(error, 3), "delayMs": round(delay, 2),
                       "distanceOfTheMagnitudeM": round(scale * LISTENING_DISTANCE, 3)},
        "radiationAt0Db": round(float(at_0_db), 4), "radiation": radiation_check,
        "loudnessOverRangeLu": dict(zip(("span", "largestJump", "meanJump"), loudness_over_range(fine, p2, range(RANGE[0], RANGE[1] + 1))),
                                    note=f"estimate: sawtooth of equal bridge force, keys {RANGE[0]}-{RANGE[1]}; threshold BO2 a 22 / 12 / 4"),
        "statistical": st_check,
    }

    def mode(freq, loss, shape, weight):
        return {"f": float(freq), "eta": float(loss), "airShare": 0.0, "springShare": 0.0, "tubeShare": 0.0, "airLoss": 0.0,
                "materialShares": [], "bridge": [float(shape)] * len(KEYS), "bridgeAngle": 0.0, "radiation": [[g.real, g.imag] for g in weight]}

    modes = [mode(WHOLE_HZ, 0.999 / WHOLE_Q, phi0, [0j] * len(LISTENING))]
    modes += [mode(a, 2 * b / (2 * np.pi * a), c, g) for a, b, c, g in zip(fj, s, phi, weights)]
    content = (json.dumps(description_text(files, check_result), indent=1) + "\n").encode("utf-8")
    (target_path / f"{NAME}.lvinstbodyfit").write_bytes(content)
    k = figure_body.body(this, modes, st, fingerprint_of(content), time.time() - start)
    k["computation"]["solver"] = "least squares (make_double_bass.py)"
    k["damping"]["source"] = f"drawn modes and statistical part only: fitted to the modes {DAMPING_TEXT}; the loss factor of each fitted mode is measured"
    (target_path / f"{NAME}.lvinstbody").write_bytes((json.dumps(k, indent=4) + "\n").encode("utf-8"))
    return check_result


if __name__ == "__main__":
    args = sys.argv[1:]
    if len(args) != 3 or args[1] != "--ziel":
        sys.exit(__doc__)
    destination = pathlib.Path(args[2]).resolve()
    if pathlib.Path(__file__).resolve().parents[3] in [destination, *destination.parents]:
        sys.exit("not into the repo: the licence of the measured data is not settled (BO16 a)")
    destination.mkdir(parents=True, exist_ok=True)
    print(json.dumps(make(pathlib.Path(args[0]), destination), indent=1))
