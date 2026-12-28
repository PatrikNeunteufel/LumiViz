"""Writes the measured bodies of three violins: `violin_stoppani`, `violin_levaggi`, `violin_klimke`, each as
`.lvinstbodyfit` (description) and `.lvinstbody` (stage 36-5, S315; F-7 a, BO11 a, BO12 a).

Usage (from the project root; needs numpy and scipy):
    python -B asset/loop/instrument_bodies/make_violin.py <CNSM folder> [--ziel <folder>]

The measurement is outside the repo, in the archive (folder `CNSM_Zenodo18696786`, see `docs/archiv/Index_samples.md`).
**The files in the repo are authoritative, not a new run** - first write to a copy with `--ziel` and compare.
Run time about 1 min (the three violins side by side).

Sources: H. Pauget Ballesteros, "CNSM Dataset", Zenodo 18696786 (2026), CC BY 4.0 - bridge admittance, series "Phase 2" of
each violin. G. Bissinger, "Structural acoustics of good and bad violins", JASA 124(3), 1764-1773 (2008), Fig. 2 -
radiativity (pressure per force, rms over 266 points at 1.2 m, mean of 17 violins).
Derivation and numbers: `projects/apps/LumiViz/docs/modellierung/bogen-saite/2026-12-27_S315_koerper_violine.md`.

The fit in five steps (FIT_VERSION = `kFitVersion` in `InstrumentBody/Body.hpp`; one number for all fit scripts):
  1 Curve        mean of the measurements of the series on a grid of 1.5625 Hz
  2 Modes        Y(w) e^(i w tau) = sum phi_j^2 * i w / (w_j^2 - w^2 + 2 i s_j w), 180 Hz - 6 kHz, by least squares on the
                 relative error. The residue is a square, so the body is passive by itself. tau, the delay of the measuring
                 chain (1.22 ms), is free. Start: the peaks of Re Y; then modes are added where the error is largest. One
                 mode at 40 Hz (Q 2, silent) stands for the violin moving as a whole (1 / (i w m))
  3 Radiation    one magnitude per band of Bissinger Fig. 2, set so that the band mean of the rms pressure per force over all
                 directions is the measured one. Below 660 Hz a mode radiates alike in all directions (real weight, sign
                 drawn), above it the phase is drawn per mode and listening point (seed 1). At no frequency does the body
                 radiate more power than it takes in. Above 4 kHz the last value falls as the mean of two anechoic
                 recordings, TU-Note and Iowa (ff, the rounded corner of the string separated; BO12-2 a, probe
                 `2026-12-28_S317_violine_abfall.py`): 4 dB at 4-5 kHz to 17 dB from 10 kHz on.
                 Then CORRECTION (BO25 a, S320): what the partials of the computed core lack against the mean of the recordings
                 (Iowa, TinySOL, TU-Note, ff), from 350 Hz on, per mode; if a frequency would then radiate more power than it
                 takes in, the whole body becomes quieter (`2026-12-28_S319_abstrahlung_je_band.md`)
  4 Damping      alpha(f) = b f + c from the fitted modes 1.5-6 kHz, for the statistical part
  5 Drawn modes  above 6 kHz: density of the fitted modes 3-6 kHz, spread at the bridge from the mean of Re Y 6-8 kHz
                 (mean Re Y = density * phi^2 / 4; from 8 kHz on the measurement does not carry, Re Y becomes negative).
                 6-10 kHz drawn here and written as modes, because the radiation falls there; 10-20 kHz the statistical part
"""
import hashlib
import json
import os
import pathlib
import sys
import time
from concurrent.futures import ProcessPoolExecutor

os.environ["OPENBLAS_NUM_THREADS"] = "2"   # fixed: the fit depends on it
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import numpy as np
from scipy.optimize import least_squares, nnls
from scipy.signal import find_peaks

from make_guitar import FIT_VERSION, Random, drag, fingerprint_of

BODY_VERSION = 9                      # `kBodyVersion` in InstrumentBody/Body.hpp
VIOLINS = {"stoppani": "Stoppani", "levaggi": "Levaggi", "klimke": "Klimke"}
SERIES = 2
FROM, TO, DRAWN_TO, STAT_TO = 180.0, 6000.0, 10000.0, 20000.0
STEP = 1.5625
WHOLE_HZ, WHOLE_Q = 40.0, 2.0          # the mode of the violin moving as a whole
KEYS = [55, 62, 69, 76]
STRING_NAMES = ["4 (G3)", "3 (D4)", "2 (A4)", "1 (E5)"]
LISTENING = ("left", "right")
SEED, DRAWN_SEED = 1, 2
MONOPOLE_TO = 660.0
# Bissinger 2008 Fig. 2, line "average", Pa/N. The axis contradicts itself: the label 0.2 does not fit the ticks. Read by the
# labels (BO12 a) - then the radiated share of the energy is closer to Fig. 4 of the same paper.
BANDS = [(300, 499)] + [(c - 125, c + 125) for c in range(625, 4000, 250)]
RADIATIVITY_A0 = 0.345
RADIATIVITY = [0.254, 0.249, 0.350, 0.361, 0.344, 0.388, 0.458, 0.545, 0.699, 0.556, 0.518, 0.435, 0.453, 0.451, 0.433]
# above 4 kHz: dB against 3-4 kHz, mean of TU-Note Violin (microphone BuK) and Iowa (both anechoic, ff), level of the partials
# + 20 lg n without the rounded corner of the string (BO12-2 a)
FALL = [((4000, 5000), -3.7), ((5000, 6000), -7.2), ((6000, 8000), -10.9), ((8000, 10000), -14.5)]
FALL_FROM_10K = -17.2
# BO25 a: dB per band, mean of the recordings minus this body at the partials of the core (probes
# 2026-12-28_S319_abstrahlung_aus_stegkraft.py and 2026-12-28_S320_violinen_berichtigung.py). 0 below 350 Hz, half an octave of transition
CORRECTION_EDGES = [250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000]
CORRECTION_FROM = 350.0
CORRECTION = {"stoppani": [8.8, -0.4, 4.2, -2.0, -1.8, -1.8, -1.9, 3.4, 3.2, 2.5],
              "levaggi": [6.8, -1.4, 3.2, 1.4, -3.2, -4.3, -1.6, 4.1, 4.1, 3.5],                  # BO25-1 a (S321)
              "klimke": [7.1, 0.1, 2.8, -0.7, -2.1, -4.0, -0.1, 0.3, 4.8, 5.9]}
LAST = 0.443                            # Bissinger, mean of the four bands 3-4 kHz
DISTANCE = 1.2
DENSITY_AIR, SPEED = 1.2, 343.0
POWER = 4 * np.pi * DISTANCE ** 2 / (DENSITY_AIR * SPEED)      # radiated power per squared pressure
SOURCE = ("H. Pauget Ballesteros, CNSM Dataset, Zenodo 18696786 (2026), CC BY 4.0: bridge admittance of the violin {}, "
          "series Phase {}; radiation: G. Bissinger, Structural acoustics of good and bad violins, J. Acoust. Soc. Am. "
          "124(3), 1764-1773 (2008), Fig. 2; its fall above 4 kHz: own measurement of TU-Note Violin (TU Berlin, CC BY-ND 4.0) and "
          "University of Iowa Musical Instrument Samples (strings 2012)")
CORRECTION_SOURCE = "; correction from 350 Hz on: the same two and TinySOL (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz, Zenodo 3685367, CC BY 4.0), own measurement"


# ---------------------------------------------------------------- 1 Curve
def read(folder, violin):
    grid = np.arange(0, 12000, STEP)
    sums = {line.split(None, 1)[1].strip().lstrip("*").replace("\\", "/"): line.split()[0]
            for line in (folder / "SHA256SUMS").read_text(encoding="utf-8").splitlines() if line.strip()}
    curves, files = [], []
    for path in sorted((folder / "admittances" / f"Phase {SERIES}" / violin).glob("measurement_*.csv")):
        name = path.relative_to(folder).as_posix()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if sums.get(name) != digest:
            sys.exit(f"{name} is not the file from the archive (SHA-256 differs)")
        d = np.loadtxt(path, delimiter=",", skiprows=1)
        curves.append(np.interp(grid, d[:, 0], d[:, 1]) + 1j * np.interp(grid, d[:, 0], d[:, 2]))
        files.append({"file": name, "sha256": digest})
    if not curves:
        sys.exit(f"no measurements of {violin} under {folder}")
    return grid, np.array(curves), files


# ---------------------------------------------------------------- 2 Modes
def terms(w, f, s):
    """i w / (w_j^2 - w^2 + 2 i s_j w), frequencies x modes."""
    return 1j * w[:, None] / ((2 * np.pi * f) ** 2 - w[:, None] ** 2 + 2j * s * w[:, None])


def fit_modes(f, Y, rounds=7):
    w = 2 * np.pi * f
    g = 1 / np.abs(Y)
    whole = terms(w, np.array([WHOLE_HZ]), np.array([np.pi * WHOLE_HZ / WHOLE_Q]))[:, 0]

    def parts(p):
        n = (len(p) - 2) // 3
        return n, p[:n], np.exp(p[n:2 * n]), p[2 * n:3 * n], p[-2], p[-1] * 1e-3

    def model(p):
        _, fj, s, phi, phi0, tau = parts(p)
        B = terms(w, fj, s)
        v = np.exp(-1j * w * tau)
        return B, v, (B @ phi ** 2 + whole * phi0 ** 2) * v

    def res(p):
        d = (model(p)[2] - Y) * g
        return np.concatenate([d.real, d.imag])

    def jac(p):
        _, fj, s, phi, phi0, _ = parts(p)
        B, v, M = model(p)
        gv = (g * v)[:, None]
        slope = B * B / (1j * w[:, None])                      # B / denominator
        J = np.concatenate([gv * (-slope * 8 * np.pi ** 2 * fj * phi ** 2), gv * (-slope * 2j * w[:, None] * s * phi ** 2),
                            gv * B * 2 * phi, gv * whole[:, None] * 2 * phi0, (g * M * -1j * w * 1e-3)[:, None]], axis=1)
        return np.concatenate([J.real, J.imag])

    tau = 1.2
    Z = (Y * np.exp(1j * w * tau * 1e-3)).real
    i, _ = find_peaks(10 * np.log10(np.maximum(Z, 1e-7)), prominence=1.0)
    s0 = np.pi * f[i] / 40
    p = np.concatenate([f[i], np.log(s0), np.sqrt(np.maximum(Z[i], 1e-7) * 2 * s0), [2.0, tau]])
    for turn in range(rounds):
        n = (len(p) - 2) // 3
        lo = np.concatenate([np.full(n, FROM), np.log(np.pi * p[:n] / 300), np.full(n, -np.inf), [0.0, 0.8]])
        hi = np.concatenate([np.full(n, TO), np.log(np.pi * p[:n] / 6), np.full(n, np.inf), [np.inf, 1.6]])
        solution = least_squares(res, np.clip(p, lo + 1e-9, hi - 1e-9), jac=jac, bounds=(lo, hi), x_scale="jac", max_nfev=25)
        p = solution.x
        if turn == rounds - 1:
            break
        # modes without a contribution are dropped, new ones go where the error is largest
        n, fj, s, phi, _, _ = parts(p)
        stays = phi ** 2 / (2 * s) / np.interp(fj, f, np.abs(Y)) > 0.03
        fj, s, phi = fj[stays], s[stays], np.abs(phi[stays])
        error = np.abs(solution.fun[:len(f)] + 1j * solution.fun[len(f):])
        smooth = np.convolve(error, np.ones(7) / 7, mode="same")
        new = [k for k in find_peaks(smooth, height=0.10, distance=8)[0] if np.min(np.abs(fj - f[k]), initial=1e9) > f[k] / 67]
        new = sorted(new, key=lambda k: -smooth[k])[:12]
        s_new = np.pi * f[new] / 50
        p = np.concatenate([fj, f[new], np.log(s), np.log(s_new), phi, np.sqrt(0.3 * np.abs(Y[new]) * s_new), p[-2:]])
    n, fj, s, phi, phi0, tau = parts(p)
    order = np.argsort(fj)
    return fj[order], s[order], np.abs(phi[order]), abs(phi0), tau, model(p)[2]


# ---------------------------------------------------------------- 3 Radiation
def radiation_bands(fj, s, phi):
    """Bands, target per band in Pa/N and band per mode: Bissinger 2008, above 4 kHz the fall from TU-Note and Iowa."""
    a0 = np.flatnonzero((fj > 240) & (fj < 300))
    a0 = fj[a0[np.argmax(phi[a0] ** 2 / s[a0])]]
    bands = [(a0 - 10, a0 + 10)] + BANDS + [b for b, _ in FALL]
    target = np.array([RADIATIVITY_A0] + RADIATIVITY + [LAST * 10 ** (d / 20) for _, d in FALL])
    return bands, target, np.where(fj <= 300, 0, 1 + np.searchsorted([hi for _, hi in bands[1:]], fj, side="right"))


def correction(f, edges, values, from_hz=0.0):
    """Factor on the pressure at f (BO25 a): `values` in dB at the centres of the bands, between them linear in log f, outside the last
    value; below `from_hz` nothing, with a transition of half an octave around it. Shared with figure_body.py and make_double_bass.py."""
    e, f = np.asarray(edges, float), np.asarray(f, float)
    db = np.interp(np.log(f), np.log(np.sqrt(e[:-1] * e[1:])), values)
    if from_hz:
        db = db * np.clip(np.log2(f / from_hz) * 2 + 0.5, 0, 1)
    return 10 ** (db / 20)


def corrected(f, squared, G, fj, wanted, signed_to):
    """The magnitudes G times a factor smooth over frequency, so that the level of the sound changes by `wanted` (edges, dB, from Hz) in
    every band. The factor per mode alone is not enough: far tails of strong modes carry part of the sound of other bands. Below
    `signed_to` the modes add with their sign; more of a factor would only raise the peaks there, not the valleys, so it stays."""
    edges, values, from_hz = wanted
    extra = np.zeros(len(edges) - 1)
    inside = [(f >= a) & (f < b) for a, b in zip(edges[:-1], edges[1:])]
    free = np.array(edges[:-1]) >= signed_to
    plain, before = correction(fj, edges, values, from_hz), squared(G)
    aim = 20 * np.log10(correction(f, edges, values, from_hz))
    for _ in range(40):
        gain = plain * correction(fj, edges, extra)
        rest = aim - 10 * np.log10(squared(G * gain) / before)
        extra = np.clip(extra + 0.6 * free * np.array([np.median(rest[m]) for m in inside]), -4, 4)
    return G * gain, {"correctionDb": dict(zip(map(str, edges), values)),
                      "restOfCorrectionDb": [round(float(np.median(rest[m])), 1) for m in inside]}


def radiation(f, fj, s, phi, bands, target, band_of, monopole_to=MONOPOLE_TO, audible_from=FROM, wanted=None, fill=False):
    """Magnitude per mode. The mean square pressure per force over all directions: below `monopole_to` the modes add with their
    sign, above it their powers add (independent phases per direction). `wanted`: correction of the finished magnitudes
    (`corrected`); then the whole is scaled down if a frequency would radiate more than it takes in, with `fill` also up to that
    limit. Shared with figure_body.py."""
    w = 2 * np.pi * f
    B = terms(w, fj, s)
    received = B.real @ phi ** 2
    P = B * (1j * w[:, None]) * phi                              # pressure per force and unit weight
    low = fj < monopole_to
    draw = Random(SEED)
    sign = np.array([1.0 if draw.equal() < 0.5 else -1.0 for _ in fj])
    inside = [(f >= lo) & (f <= hi) for lo, hi in bands]
    level, limit = np.full(len(bands), 0.05), np.ones(len(fj))

    def squared(weight):
        return np.abs(P[:, low] @ (weight * sign)[low]) ** 2 + np.abs(P[:, ~low]) ** 2 @ weight[~low] ** 2

    audible = f >= audible_from
    own = [np.abs(f - x) <= max(y / (2 * np.pi), STEP) for x, y in zip(fj, s)]
    for turn in range(200):
        p2 = squared(level[band_of] * limit)
        if turn < 160:
            level *= np.clip(target / np.array([np.sqrt(p2[m]).mean() for m in inside]), 0.5, 2) ** 0.7
            p2 = squared(level[band_of] * limit)
        if turn < 40:                                            # first the levels, then the limit
            continue
        share = p2 * POWER / received
        for j, m in enumerate(own):
            peak = share[m].max(initial=0.0)
            if peak > 0.98:
                limit[j] *= (0.97 / peak) ** 0.5
        if turn >= 160 and share[audible].max() <= 1.0:
            break
    G, scale, correction_check = level[band_of] * limit, 1.0, {}
    if wanted is not None:
        G, correction_check = corrected(f, squared, G, fj, wanted, monopole_to)
        scale = float(np.sqrt(0.97 / (squared(G) * POWER / received)[audible].max()))
        G = G * (scale if fill else min(1.0, scale))
        scale = scale if fill else min(1.0, scale)
    p2 = squared(G)
    share = p2 * POWER / received
    check = {"bands": [{"fromHz": round(float(lo), 1), "toHz": round(float(hi), 1), "targetPaPerN": round(float(t), 3),
                        "bodyPaPerN": round(float(np.sqrt(p2[m]).mean()), 3),
                        "radiatedShare": round(float((p2[m] * POWER).sum() / received[m].sum()), 3)}
                       for (lo, hi), t, m in zip(bands, target, inside)],
             "largestRadiatedShare": round(float(share[audible].max()), 3), "limitedModes": int((limit < 0.999).sum())}
    if wanted is not None:
        check.update(correction_check, scaleAfterCorrectionDb=round(float(20 * np.log10(scale)), 2))
    weights = []
    for j in range(len(fj)):
        if low[j]:
            weights.append([complex(G[j] * sign[j], 0.0)] * len(LISTENING))
        else:
            weights.append([complex(G[j] * np.exp(2j * np.pi * draw.equal())) for _ in LISTENING])
    return weights, p2, check


# ---------------------------------------------------------------- 5 Statistics
def statistics(grid, Y, tau, fj, s):
    use = (fj >= 1500) & (fj < TO)
    x = fj[use]
    b, c = nnls(np.stack([x, np.ones_like(x)], axis=1) / x[:, None], 2 * s[use] / x)[0]
    band = (3000.0, TO)
    count = int(((fj >= band[0]) & (fj < band[1])).sum())
    density = count / (band[1] - band[0])
    m = (grid >= TO) & (grid < 8000)
    mean = float((Y[m] * np.exp(2j * np.pi * grid[m] * tau)).real.mean())
    st = {"fromHz": DRAWN_TO, "toHz": STAT_TO, "density": density, "rise": 0.0, "bridgeSpread": [float(np.sqrt(4 * mean / density))] * len(KEYS),
          "bridgeAngle": 0.0, "parallelFactor": 0.0, "radiation": [1.0] * len(LISTENING), "seed": SEED, "bandFromHz": band[0],
          "bandToHz": band[1], "bandModes": count, "damping": [0.0, float(b), float(c)]}
    between = drag({**st, "fromHz": TO, "toHz": DRAWN_TO, "seed": DRAWN_SEED})
    f = np.arange(DRAWN_TO, STAT_TO, 5.0)
    w = 2 * np.pi * f
    drawn = drag(st)
    fd, sd, bridge = np.array(drawn[0]), np.array(drawn[1]), np.array(drawn[2])
    p2 = np.abs(terms(w, fd, sd) * w[:, None]) ** 2 @ bridge[:, 0] ** 2
    st["radiation"] = [float(LAST * 10 ** (FALL_FROM_10K / 20) / np.sqrt(p2).mean())] * len(LISTENING)
    check = {"drawnModes": len(fd), "drawnFirstHz": [float(v) for v in fd[:3]], "drawnLastHz": float(fd[-1]),
             "meanConductance6to8kHz": round(mean, 5),
             "radiatedShareAbove10kHz": round(float((p2 * st["radiation"][0] ** 2 * POWER).mean() / mean), 3)}
    return st, check, np.array(between[0]), np.array(between[1]), np.abs(np.array(between[2])[:, 0])


def loudness_over_range(f, p2, keys=range(55, 101)):
    """Span, largest and mean jump (pairs up to 4 semitones) in LU for a sawtooth of equal bridge force at the given keys:
    K-weighted, over +-15 cents. An estimate without the bow and without the reaction of the body on the string."""
    def k_weight(x):
        z = np.exp(-2j * np.pi * x / 48000)
        shelf = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
        high = (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)
        return np.abs(shelf * high) ** 2

    level = []
    for key in keys:
        total = 0.0
        for cent in np.linspace(-15, 15, 7):
            fn = 440 * 2 ** ((key - 69 + cent / 100) / 12) * np.arange(1, 60)
            fn = fn[fn < DRAWN_TO]
            total += np.sum(np.interp(fn, f, p2) * k_weight(fn) / np.arange(1, len(fn) + 1) ** 2)
        level.append(10 * np.log10(total / 7))
    level = np.array(level)
    jumps = np.concatenate([np.abs(level[k:] - level[:-k]) for k in range(1, 5)])
    return [round(float(v), 1) for v in (np.ptp(level), jumps.max(), np.median(jumps))]


# ---------------------------------------------------------------- Files
def description_text(violin, files, tau, check_result):
    return {
        "format": "lumiviz-instrument-body-fit",
        "version": 1,
        "fitVersion": FIT_VERSION,
        "title": f"Violin ({violin})",
        "source": SOURCE.format(violin, SERIES) + (CORRECTION_SOURCE if "correctionDb" in check_result["radiation"] else ""),
        "measurement": {"files": files,
                        "content": "columns f, H (velocity per force, taken as m/s per N), Force, Velocity; step 1.5625 Hz",
                        "delayMs": round(tau * 1e3, 4),
                        "notStated": "the dataset does not state unit, place and direction of the hammer and the pick-up"},
        "method": {"modes": "sum of phi^2 i w / (w0^2 - w^2 + 2 i s w), residue as a square, delay free, 180 Hz - 6 kHz, relative "
                            f"error; one silent mode at {WHOLE_HZ:.0f} Hz (Q {WHOLE_Q:.0f}) for the violin moving as a whole",
                   "radiation": "BO12 a: magnitude per band so that the rms pressure per force over all directions at 1.2 m has "
                                "the band mean of Bissinger 2008 Fig. 2 (average of 17 violins, read by the axis labels: the "
                                f"label 0.2 does not fit the ticks); real weight with a drawn sign below {MONOPOLE_TO:.0f} Hz, "
                                "drawn phase per listening point above (seed 1); at no frequency more power radiated than taken "
                                "in; above 4 kHz the last value falls as the mean of the anechoic recordings TU-Note and "
                                "Iowa (ff, two other violins; the rounded corner of the string separated)"
                                + ("; BO25 a: from 350 Hz on corrected per band to the mean of the recordings Iowa, TinySOL and "
                                   "TU-Note (ff), with the bridge force of the computed core; targetPaPerN is the value before it"
                                   if "correctionDb" in check_result["radiation"] else ""),
                   "statistical": f"above {TO:.0f} Hz: density of the fitted modes 3-6 kHz, spread at the bridge from the mean "
                                  "conductance 6-8 kHz (above that the measurement does not carry), damping law from the fitted "
                                  f"modes 1.5-6 kHz; up to {DRAWN_TO:.0f} Hz drawn by the script (seed {DRAWN_SEED}) and written "
                                  "as modes"},
        "bridgePoints": [{"key": k, "source": f"open string {n}: the one measured point of the bridge, the same for all four "
                                              "strings - assumption"} for k, n in zip(KEYS, STRING_NAMES)],
        "listeningPoints": [{"name": n, "source": "a drawn direction at 1.2 m (the radiation is known as a mean over all "
                                                  "directions only)"} for n in LISTENING],
        "assumptions": ["the measured direction at the bridge is the one in which the bow moves the strings (parallel to the top "
                        "plate, as in Bissinger 2008); bridgeAngle 0 means this direction, not the normal of the top plate",
                        "all four strings meet the bridge with the same shape value",
                        "the radiation is the mean of 17 other violins; which mode radiates how strongly within a band is not measured",
                        "narrow neighbouring modes can stand for one peak that moves between the measurements"],
        "check": check_result,
    }


def body(name, violin, modes, st, fingerprint, seconds):
    a, b, c = st["damping"]
    return {
        "format": "lumiviz-instrument-body",
        "version": BODY_VERSION,
        "title": f"Violin ({violin})",
        "description": f"Measured body: modal fit to the bridge admittance of the violin {violin} of the CNSM dataset, radiation "
                       "after Bissinger 2008 (mean of 17 violins). Four bridge points, one per open string, with the same value; "
                       "two listening points at 1.2 m in drawn directions; 6-10 kHz drawn modes, above that a statistical part. bridgeAngle 0 is the "
                       f"measured direction, taken as the direction of the bow. See {name}.lvinstbodyfit.",
        "units": "f in Hz; eta loss factor; bridge: mode shape at the bridge point along the measured direction, 1/sqrt(kg) (modal "
                 "mass 1/value^2); radiation: complex pressure per modal acceleration at the listening point, sqrt(kg)/m^2",
        "origin": "measurement",
        "plan": {"file": "", "fingerprint": ""},
        "measurement": {"file": f"{name}.lvinstbodyfit", "fingerprint": fingerprint, "fitVersion": FIT_VERSION},
        "computation": {"version": 0, "mesher": "", "solver": "least squares (make_violin.py)", "order": 0, "meshForHz": 0,
                        "fromHz": WHOLE_HZ, "toHz": DRAWN_TO, "unknowns": 0, "seconds": round(seconds, 1)},
        "bridgePoints": KEYS,
        "bridgePointBridges": [0] * len(KEYS),
        "listeningPoints": list(LISTENING),
        "air": {"density": DENSITY_AIR, "speedOfSound": SPEED},
        "damping": {"law": "alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)", "a": a, "b": b, "c": c,
                    "source": "statistical part only: fitted to the fitted modes 1.5-6 kHz; the loss factor of each fitted mode is "
                              "measured",
                    "perMaterial": "not used: no materials"},
        "materials": [],
        "modes": modes,
        "statistical": {"fromHz": st["fromHz"], "toHz": st["toHz"], "density": st["density"], "rise": st["rise"],
                        "bridgeSpread": st["bridgeSpread"], "bridgeAngle": st["bridgeAngle"],
                        "parallelFactor": st["parallelFactor"], "radiation": st["radiation"], "seed": str(st["seed"]),
                        "bandFromHz": st["bandFromHz"], "bandToHz": st["bandToHz"], "bandModes": st["bandModes"],
                        "materialShares": [], "damping": {"a": a, "b": b, "c": c}},
    }


def make(job):
    folder, target, key = job
    violin, name, start = VIOLINS[key], f"violin_{key}", time.time()
    grid, curves, files = read(folder, violin)
    Y = curves.mean(axis=0)
    sel = (grid >= FROM) & (grid <= TO)
    fj, s, phi, phi0, tau, fit = fit_modes(grid[sel], Y[sel])
    st, st_check, fd, sd, phid = statistics(grid, Y, tau, fj, s)
    fitted = len(fj)
    fj, s, phi = np.concatenate([fj, fd]), np.concatenate([s, sd]), np.concatenate([phi, phid])
    fine = np.arange(FROM, DRAWN_TO, 1.0)
    values = CORRECTION.get(key)
    wanted = None if values is None else (CORRECTION_EDGES, values, CORRECTION_FROM)
    weights, p2, radiation_check = radiation(fine, fj, s, phi, *radiation_bands(fj, s, phi), wanted=wanted)
    if wanted is not None:                                         # the statistical part goes on from the last band
        end = float(correction(DRAWN_TO, CORRECTION_EDGES, values)) * 10 ** (radiation_check["scaleAfterCorrectionDb"] / 20)
        st["radiation"] = [x * end for x in st["radiation"]]
        st_check["radiatedShareAbove10kHz"] = round(st_check["radiatedShareAbove10kHz"] * end ** 2, 3)
    areas = (("180-400", 180, 400), ("400-700", 400, 700), ("700-1500", 700, 1500), ("1500-3000", 1500, 3000), ("3000-6000", 3000, 6000))

    def rms(a, lo, hi):
        m = (grid[sel] >= lo) & (grid[sel] < hi)
        return round(float(np.sqrt(np.mean((20 * np.log10(np.abs(a[..., m]) / np.abs(Y[sel][m]))) ** 2))), 2)

    received = terms(2 * np.pi * fine, fj, s).real @ phi ** 2
    check_result = {
        "modes": len(fj) + 1, "modesFitted": fitted, "modesDrawn": len(fd), "massAsAWholeKg": round(float(1 / phi0 ** 2), 3),
        "bridgeErrorDb": {n: rms(fit, lo, hi) for n, lo, hi in areas},
        "measurementsAgainstMeanDb": {n: rms(curves[:, sel], lo, hi) for n, lo, hi in areas},
        "smallestConductance": float(received.min()),
        "radiation": radiation_check,
        "loudnessOverRangeLu": dict(zip(("span", "largestJump", "meanJump"), loudness_over_range(fine, p2)),
                                    note="estimate: sawtooth of equal bridge force, keys 55-100, mean over all directions; "
                                         "threshold BO2 a 15 / 12 / 3"),
        "statistical": st_check,
    }

    def mode(f, loss, shape, weight):
        return {"f": float(f), "eta": float(loss), "airShare": 0.0, "springShare": 0.0, "tubeShare": 0.0, "airLoss": 0.0,
                "materialShares": [], "bridge": [float(shape)] * len(KEYS), "bridgeAngle": 0.0,
                "radiation": [[g.real, g.imag] for g in weight]}

    modes = [mode(WHOLE_HZ, 1 / WHOLE_Q * 0.999, phi0, [0j] * len(LISTENING))]
    modes += [mode(f, 2 * sj / (2 * np.pi * f), q, g) for f, sj, q, g in zip(fj, s, phi, weights)]
    content = (json.dumps(description_text(violin, files, tau, check_result), indent=1) + "\n").encode("utf-8")
    (target / f"{name}.lvinstbodyfit").write_bytes(content)
    k = body(name, violin, modes, st, fingerprint_of(content), time.time() - start)
    (target / f"{name}.lvinstbody").write_bytes((json.dumps(k, indent=4) + "\n").encode("utf-8"))
    return name, check_result, time.time() - start


if __name__ == "__main__":
    args = sys.argv[1:]
    if not args or args[0].startswith("--"):
        sys.exit(__doc__)
    target_path = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    target_path.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(len(VIOLINS)) as pool:
        for done, result, took in pool.map(make, [(pathlib.Path(args[0]), target_path, key) for key in VIOLINS]):
            print(f"== {done}, {took:.0f} s\n{json.dumps(result, indent=1)}", flush=True)
