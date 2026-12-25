"""Writes the measured body of the classical guitar: `classical_guitar.lvinstbodyfit` (description) and
`classical_guitar.lvinstbody` (stage 34k-5, S199; KQ3 a, KQ23 a, KQ24 a, KQ25 a, KQ26 a; step 4 after KQ28 a, S201;
steps 7 and 8 after KQ35-1 a and KQ35-2 a, S206).

Usage (from the project root; needs numpy and scipy):
    python -B asset/loop/instrument_bodies/make_guitar.py <qualified_selected_impulses.mat> [--ziel <folder>]

The measurement file is outside the repo (archive, removable disk):
`...\\cmake\\samples\\FieldClass 2 - Gezupfte String\\Mores_2021_Zenodo4604577\\qualified_selected_impulses.mat`.
**The files in the repo are authoritative, not a new run** — first write to a copy with `--ziel` and
compare. Run time about 5 min.

Source: R. Mores, "Archive for the acoustical documentation of classical Spanish guitars, flamenco guitars and romantic
guitars - bridge mobility", Zenodo 4604577 (2021), CC BY 4.0 — guitar g34 (Manuel Contreras 1971; KQ23 a).
Approach after Ducceschi, Russo & Webb, DAFx26 (2026) sec. 3.4, with deviations. Derivation and numbers:
`projects/apps/LumiViz/docs/modellierung/gezupfte-saite/2026-11-15_S199_gitarre_modalfit.md`.

The fit in eight steps (FIT_VERSION = `kFitVersion` in `InstrumentBody/Body.hpp`; increment it if the
same measurement would yield a different body):
  1 Curves       accelerance A/F and pressure P/F per strike point from 1 s, exponential window 3 1/s from the strike (is
                 subtracted from the damping), the force only 5 ms around the strike
  2 Poles        ESPRIT over all six bridge curves together, per third-octave band 60 Hz - 5 kHz; modes below -25 dB against
                 their band and duplicate poles are dropped
  3 Pairs        below 300 Hz: a pair whose distance is smaller than the mean width becomes one pole (frequency and
                 damping readjusted) if the error in the band rises by at most 0.2 dB because of it
  4 Bridge       normal modes with a shape phi(x) = a + b x + c x^2 along the bridge saddle (rigid bar with
                 bending). First on the six bridge curves alone (R(strike, accelerometer) = phi(x_strike)
                 phi(x_accelerometer), Gauss-Newton) - that is the start. Then on the bridge curves and the nine sound
                 curves (three strike points, three microphones: P/F = sum phi(x_strike) G) together, both with equal
                 weight, alternating the weights per microphone and the shape, eight rounds (KQ28 a): the two accelerometers
                 at the ends of the bridge saddle alone do not determine the shape between 500 and 1000 Hz. From this phi at
                 every string
  5 Radiation    per listening point (microphone bass = left, treble = right, 10 cm above the top plate): up to the limit one
                 complex weight per mode from the fit to P/F for all three strike points; above it one magnitude per
                 third-octave band with a drawn sign (seed 1), set so that the third-octave level is right on average over the
                 strike points (KQ24 a). The limit (500 Hz or 1 kHz) by the smaller error over both listening points.
  6 Damping      the damping law alpha(f) = a f^2 + b f + c from the decay at the microphones per third-octave band
                 2.5-10 kHz (Schroeder curve, -5 ... -25 dB) - for the drawn modes (KQ26 a)
  7 Density      (KQ35 a, S205/S206) above 2.2 kHz ESPRIT finds only the modes that are strong at the measuring points.
                 2.2-5 kHz: the fitted modes stay; in addition modes drawn up to the density of the luthier's guitar
                 after Elie et al. 2011 Fig. 4b (0.027 / 0.026 / 0.0235 /Hz up to 3 / 4 / 5 kHz; seed 1).
                 If the shape values are normally distributed and only the share r of the modes is found, those with
                 |z| < t are missing, P(|z| > t) = r; their share of the energy is m = erf(t / sqrt 2) - t sqrt(2 / pi)
                 exp(-t^2 / 2). A drawn mode is a randomly chosen fitted mode of the same band (shape
                 along the bridge saddle and radiation weight stay together), its shape value times
                 sqrt((m / (1 - r)) / ((1 - m) / r)), sign drawn, damping by the law; the phase of the
                 radiation weight drawn, its magnitude per band set so that the third-octave level pressure per force
                 is again where it is with the fitted modes alone (at most the magnitude of the copied mode).
                 From 5 kHz the statistical part up to 20 kHz: density 0.0215 /Hz (Elie 5-6 kHz, continued above -
                 assumption), spread at the bridge = that of the fitted modes 2.5-5 kHz times sqrt(r / (1 - m)) (the mean
                 admittance stays); the magnitude of the radiation per listening point set so that the third-octave level
                 6.3 / 8 / 10 kHz is right on average - computed with the modes that `draw_modes` draws from it (replicated
                 here: SplitMix64, Rayleigh, Box-Muller; seed 1). The measurement carries up to about 10 kHz (signal-to-noise
                 ratio at the microphones 11-16 dB); above that the law is continued, not checked.
  8 Direction    (KQ35-1 a, KQ35-2 a) the measurement only gives the motion perpendicular to the top plate. Per mode an angle
                 against the perpendicular: |tan| = 10^((Yzy - Yzz) / 20) of the band after Elie 2012 Fig. 3.17 (Yamaha
                 CG131S, 183 Hz - 4 kHz; below 150 Hz the values of 150-300 Hz, above 4 kHz those of 1-4 kHz - assumption),
                 sign drawn (seed 7). In addition per mode a second one that moves the bridge only parallel to the top plate
                 (angle 90 degrees): halfway to the next mode, damping like the mode, without radiation,
                 shape value = kappa^(1/4) times the perpendicular shape value of the mode, kappa = 10^(dYyy / 10) -
                 10^(2 dYzy / 10) of the band - it carries the amount by which Yyy exceeds one angle per mode. Number, position
                 and damping of these modes are assumptions. The statistical part carries angle and share for the
                 drawn modes. The file holds per mode the shape value along its direction (`bridge`) and the
                 angle (`bridgeAngle`): perpendicular bridge cos, parallel bridge sin.
"""
import hashlib
import json
import math
import pathlib
import sys
import time

import numpy as np
import scipy.io as sio
import scipy.signal as sig
from scipy.optimize import least_squares, minimize, nnls

FIT_VERSION = 4
BODY_VERSION = 8                      # `kBodyVersion` in InstrumentBody/Body.hpp
GUITAR = 34
MAT_SHA256 = "8a016fab0b3f086a49b2e740c2588fc61938fd09251aab5314413ea4bab72fb6"
FS = 48000
N_FULL = (10000 / 92.90) * 4.4482        # N per full scale (hammer 92.90 mV/lbf, +-10 V)
A_FULL = (10000 / 10.64) * 9.80665       # m/s2 per full scale (accelerometer 10.64 mV/g)
P_FULL = 10000 / 50.0                    # Pa per full scale (microphone 50 mV/Pa)
PLACES = ("bass", "center", "treble")
WINDOW_S = 3.0
FROM, TO = 60.0, 5000.0
STAT_TO = 20000.0                       # End of the statistical part
STAT_BAND = (2500.0, 5000.0)             # what density and spread at the bridge are estimated from
STAT_SEED = 1
# Step 7 (KQ35 a): target of the mode density after Elie et al. 2011 Fig. 4b (the luthier's guitar; read off in
# report 23 of the research workbench): from, to, modes per Hz; from 5 kHz the value of 5-6 kHz
TARGET_DENSITY = [(2200.0, 3000.0, 0.027), (3000.0, 4000.0, 0.026), (4000.0, 5000.0, 0.0235)]
TARGET_DENSITY_FROM_5K = 0.0215
FILL_SEED = 1
# Magnitude of the radiation of the drawn modes: per fill band the third-octave bands (2.5; 3.15; 4; 5 kHz) it depends on
# - the 4 kHz band reaches into two fill bands -, step per round in dB times FILL_RELAX, at most the magnitude of the
# copied mode. S206 compared over eight seeds: with ([0], [1, 2], [3]), 3 and without a cap (probe S205) the
# 4 kHz band is up to 8.6 dB above the measurement depending on the seed, this way at most 1.3 dB.
FILL_THIRD = ([0], [1, 2], [2, 3])
FILL_RELAX = 1.0
FILL_MAX = 1.0
# Step 8 (KQ35-1 a): Elie 2012 Fig. 3.17 (report 23 Tab. 2.2): from, to, Yzy - Yzz, Yyy - Yzz in dB
ELIE = [(150, 300, -14.2, -22.1), (300, 500, -18.3, -23.7), (500, 1000, -13.5, -10.4), (1000, 1500, -19.3, -19.2),
        (1500, 2000, -9.5, -11.7), (2000, 2500, -13.5, -15.1), (2500, 3000, -16.9, -16.2), (3000, 3500, -12.9, -18.9),
        (3500, 4000, -9.2, -14.2)]
ELIE_TOTAL = (-12.9, -15.6)             # 1-4 kHz
DIRECTION_SEED = 7
PAIRS = [("bass", "bass"), ("bass", "treble"), ("center", "bass"), ("center", "treble"), ("treble", "bass"),
         ("treble", "treble")]
STRING_SPACING = 0.0116
X_STRIKE = {"bass": -2 * STRING_SPACING, "center": 0.0, "treble": 2 * STRING_SPACING}
X_AUFN = {"bass": -0.036, "treble": 0.036}
X_STRINGS = [(k - 2.5) * STRING_SPACING for k in range(6)]     # String 6 (E2) ... 1 (E4), bass negative
KEYS = [40, 45, 50, 55, 59, 64]
STRING_NAMES = ["6 (E2)", "5 (A2)", "4 (D3)", "3 (G3)", "2 (B3)", "1 (E4)"]
MICROPHONES = (("left", "mbass"), ("right", "mtreble"))
SHAPE_MICROPHONES = ("mbass", "mtreble", "east")           # Step 4: all three microphones carry the shape at the strike
                                                           # point
JOINT_ROUNDS = 8
SOURCE = ("R. Mores, Archive for the acoustical documentation of classical Spanish guitars, flamenco guitars and "
          "romantic guitars - bridge mobility, Zenodo 4604577 (2021), CC BY 4.0; guitar g34: Manuel Contreras, Madrid "
          "1971, classical Spanish, cedar / Rio palisander, scale 662 mm, 1670 g, measured in the free-field laboratory "
          "of the Hamburg University of Applied Sciences on 3 Dec. 2018")


# ---------------------------------------------------------------- 1 Curves
def frfs(data):
    result = {}
    hz = np.fft.rfftfreq(FS, 1 / FS)
    for place, x in data.items():
        ip = int(np.argmax(np.abs(x[:, 0])))
        start = max(0, ip - 48)
        t = (np.arange(FS) - start) / FS
        w = np.where(t >= 0, np.exp(-WINDOW_S * t), 0.0)
        fw = np.zeros(FS)
        fw[start:start + 240] = sig.windows.tukey(240, 0.3)
        F = np.fft.rfft(x[:, 0] * fw * N_FULL)
        for channel, name in ((1, "treble"), (2, "bass")):
            result[(place, name)] = np.fft.rfft(x[:, channel] * w * A_FULL) / F
        for channel, name in ((3, "east"), (4, "mtreble"), (5, "mbass")):
            result[(place, name)] = np.fft.rfft(x[:, channel] * w * P_FULL) / F
    return hz, result


# ---------------------------------------------------------------- 2 Pole
def esprit(x, k):
    kan, n = x.shape
    l = n // 2
    h = np.concatenate([np.lib.stride_tricks.sliding_window_view(x[c], l).T for c in range(kan)], axis=1)
    u, _, _ = np.linalg.svd(h, full_matrices=False)
    k = min(k, u.shape[1] - 1)
    us = u[:, :k]
    return np.linalg.eigvals(np.linalg.lstsq(us[:-1], us[1:], rcond=None)[0])


def poles_in_band(acc, fl, fh, order):
    fc, bw = 0.5 * (fl + fh), fh - fl
    dez = max(1, int(FS // max(4.0 * bw, 200.0)))
    rate = FS / dez
    t = np.arange(FS) / FS
    kan = []
    for y in acc:
        hb = np.fft.irfft(y, FS) * np.exp(-2j * np.pi * fc * t)
        if dez > 1:
            hb = sig.lfilter(sig.firwin(8 * dez + 1, 0.8 / dez), 1.0, hb)[4 * dez::dez]
        n = int(min(len(hb), 0.35 * rate))
        kan.append(hb[2:n + 2])
    z = esprit(np.array(kan), order)
    f = fc + np.angle(z) * rate / (2 * np.pi)
    s = -np.log(np.abs(z)) * rate - WINDOW_S
    good = (f >= fl) & (f < fh) & (s > 0.5) & (s < 0.25 * 2 * np.pi * f)
    return f[good], s[good]


def basis(hz, f, s):
    w = 2 * np.pi * hz[:, None]
    wj = 2 * np.pi * f[None, :]
    return 1j * w / (wj ** 2 - w ** 2 + 2j * s[None, :] * w)


def residuals(hz, y, f, s, sel):
    w = 2 * np.pi * hz[sel]
    b = np.concatenate([basis(hz[sel], f, s), (1 / (1j * w))[:, None], (1j * w)[:, None] * 1e-8], axis=1)
    weight = 1.0 / np.maximum(np.abs(y[sel]), 1e-6)
    a = np.concatenate([(b * weight[:, None]).real, (b * weight[:, None]).imag])
    r = np.concatenate([(y[sel] * weight).real, (y[sel] * weight).imag])
    x = np.linalg.lstsq(a, r, rcond=None)[0]
    return x, b @ x


def free(hz, mob, f, s, sel):
    xs, fits = [], []
    for y in mob:
        x, yf = residuals(hz, y, f, s, sel)
        xs.append(x)
        fits.append(yf)
    xs = np.array(xs)
    return xs[:, :len(f)], xs[:, len(f):], fits


def error_text(hz, sel, mob, fits, from_, to):
    m = (hz[sel] >= from_) & (hz[sel] < to)
    d = [20 * np.log10(np.abs(yf[m]) / np.abs(y[sel][m])) for y, yf in zip(mob, fits)]
    return float(np.sqrt(np.mean(np.concatenate(d) ** 2)))


def pole(hz, acc, mob, sel):
    edges = [FROM * 2 ** (k / 3) for k in range(int(np.ceil(3 * np.log2(TO / FROM))) + 1)]
    edges[-1] = TO
    fs_, ss_ = [], []
    for fl, fh in zip(edges, edges[1:]):
        rim = 0.08 * (fh - fl)
        f, s = poles_in_band(acc, fl - rim, fh + rim, order=int(np.clip(6 + 0.02 * (fh - fl) * 3, 8, 40)))
        inner = (f >= fl) & (f < fh)
        fs_.extend(f[inner])
        ss_.extend(s[inner])
    f, s = np.array(fs_), np.array(ss_)
    sort_order = np.argsort(f)
    f, s = f[sort_order], s[sort_order]
    for _ in range(3):
        R, _, _ = free(hz, mob, f, s, sel)
        peak = np.abs(R) / (2 * s[None, :])
        band = np.array([[np.sqrt(np.mean(np.abs(y[(hz > fj / 1.12) & (hz < fj * 1.12)]) ** 2)) for fj in f] for y in mob])
        stays = (peak / band).max(axis=0) > 10 ** (-25 / 20)
        for i in range(len(f) - 1):
            if stays[i] and stays[i + 1] and (f[i + 1] - f[i]) < 0.25 * (s[i] + s[i + 1]) / (2 * np.pi):
                stays[i if peak[:, i].max() < peak[:, i + 1].max() else i + 1] = False
        if stays.all():
            break
        f, s = f[stays], s[stays]
    return f, s


# ---------------------------------------------------------------- 3 Pairs
def merge_pairs(hz, mob, f, s, sel, report_text):
    i = 0
    while i < len(f) - 1:
        if f[i + 1] < 300.0 and (f[i + 1] - f[i]) < 0.5 * (s[i] + s[i + 1]) / np.pi:
            from_, to = 0.85 * f[i], 1.15 * f[i + 1]
            previous = error_text(hz, sel, mob, free(hz, mob, f, s, sel)[2], from_, to)
            f1, s1 = np.delete(f, i + 1), np.delete(s, i + 1)

            def target_path(p):
                ff, ss = f1.copy(), s1.copy()
                ff[i], ss[i] = p[0], abs(p[1])
                return error_text(hz, sel, mob, free(hz, mob, ff, ss, sel)[2], from_, to)

            release = minimize(target_path, [0.5 * (f[i] + f[i + 1]), 0.5 * (s[i] + s[i + 1])], method="Nelder-Mead",
                           options={"xatol": 0.01, "fatol": 1e-3, "maxiter": 300})
            accepts = release.fun <= previous + 0.2
            report_text.append({"pair": [round(float(f[i]), 2), round(float(f[i + 1]), 2)], "errorPairDb": round(previous, 2),
                            "errorSingleDb": round(float(release.fun), 2), "merged": bool(accepts),
                            "single": [round(float(release.x[0]), 2), round(float(np.pi * release.x[0] / abs(release.x[1])), 1)]})
            if accepts:
                f1[i], s1[i] = release.x[0], abs(release.x[1])
                f, s = f1, s1
                continue        # check the same position again against the next pole
        i += 1
    sort_order = np.argsort(f)
    return f[sort_order], s[sort_order]


# ---------------------------------------------------------------- 4 bridge
def bridge_fit(hz, mob, f, s, sel, R, rest):
    J = len(f)
    B = basis(hz[sel], f, s)
    w = 2 * np.pi * hz[sel]
    rest_b = np.stack([1 / (1j * w), 1j * w * 1e-8], axis=1)
    xh = np.array([X_STRIKE[p[0]] for p in PAIRS])
    xs = np.array([X_AUFN[p[1]] for p in PAIRS])
    Y = np.array([y[sel] for y in mob])
    weight = 1.0 / np.maximum(np.abs(Y), 1e-6)
    ib, it = PAIRS.index(("bass", "bass")), PAIRS.index(("treble", "treble"))
    a0, b0 = np.zeros(J), np.zeros(J)
    for j in range(J):
        best = None
        pb, pt = np.sqrt(abs(R[ib, j])), np.sqrt(abs(R[it, j]))
        for vz in (1.0, -1.0):
            b = (vz * pt - pb) / (X_AUFN["treble"] - X_AUFN["bass"])
            a = pb - b * X_AUFN["bass"]
            failures = np.sum(((a + b * xh) * (a + b * xs) - R[:, j]) ** 2)
            if best is None or failures < best[0]:
                best = (failures, a, b)
        a0[j], b0[j] = best[1], best[2]
    scale = np.array([1.0, 30.0, 900.0])
    ph = np.stack([xh ** k * scale[k] for k in range(3)])
    ps = np.stack([xs ** k * scale[k] for k in range(3)])
    p0 = np.concatenate([a0, b0 / scale[1], np.zeros(J), rest.ravel()])
    nk, n = len(PAIRS), B.shape[0]

    def shapes(p):
        k = p[:3 * J].reshape(3, J)
        return k.T @ ph, k.T @ ps

    def model(p):
        fh, fs_ = shapes(p)
        return (fh * fs_).T @ B.T + p[3 * J:].reshape(nk, 2) @ rest_b.T

    def res(p):
        d = (model(p) - Y) * weight
        return np.concatenate([d.real.ravel(), d.imag.ravel()])

    def jac(p):
        fh, fs_ = shapes(p)
        Jm = np.zeros((2, nk, n, 3 * J + 2 * nk))
        for q in range(nk):
            gb = weight[q][:, None] * B
            for k in range(3):
                block = gb * (ph[k, q] * fs_[:, q] + ps[k, q] * fh[:, q])[None, :]
                Jm[0, q, :, k * J:(k + 1) * J] = block.real
                Jm[1, q, :, k * J:(k + 1) * J] = block.imag
            rb = weight[q][:, None] * rest_b
            Jm[0, q, :, 3 * J + 2 * q:3 * J + 2 * q + 2] = rb.real
            Jm[1, q, :, 3 * J + 2 * q:3 * J + 2 * q + 2] = rb.imag
        return Jm.reshape(2 * nk * n, -1)

    release = least_squares(res, p0, jac=jac, method="trf", max_nfev=200, x_scale="jac")
    k = release.x[:3 * J].reshape(3, J) * scale[:, None]
    return k[0], k[1], k[2], list(model(release.x))


def shared(hz, H, mob, f, s, sel, a, b, c):
    """KQ28 a: the shape per mode on the six bridge curves AND the nine sound curves together. Alternating the weights per
    microphone (linear, without a residual term - the body file carries none) and a, b, c per mode with the residual of the
    bridge curves (Gauss-Newton on every second frequency); errors relative, both kinds of curves with equal weight."""
    J = len(f)
    hzs = hz[sel]
    w = 2 * np.pi * hzs
    Bm = basis(hzs, f, s)
    Bp = Bm * (1j * w[:, None])
    rest_b = np.stack([1 / (1j * w), 1j * w * 1e-8], axis=1)
    xh_p = np.array([X_STRIKE[p[0]] for p in PAIRS])
    xs_p = np.array([X_AUFN[p[1]] for p in PAIRS])
    xh = np.array([X_STRIKE[o] for o in PLACES])
    Ybridge = np.array([y[sel] for y in mob])
    weight_bridge = 1.0 / np.maximum(np.abs(Ybridge), 1e-6)
    speed_of_sound = [(h, mik) for h in range(len(PLACES)) for mik in SHAPE_MICROPHONES]
    Ymik = np.array([H[(PLACES[h], mik)][sel] for h, mik in speed_of_sound])
    weight_mic = 1.0 / np.maximum(np.abs(Ymik), 1e-9)
    scale = np.array([1.0, 30.0, 900.0])
    nk, n = len(PAIRS), len(hzs)
    ph_h = np.stack([xh_p ** e * scale[e] for e in range(3)])
    ph_s = np.stack([xs_p ** e * scale[e] for e in range(3)])
    pm_h = np.stack([xh ** e * scale[e] for e in range(3)])
    i2 = slice(None, None, 2)
    n2 = len(hzs[i2])

    def weights(k):
        fm = k.T @ pm_h                                             # (J, strike points)
        G = {}
        for mik in SHAPE_MICROPHONES:
            rows = [q for q, (_, m) in enumerate(speed_of_sound) if m == mik]
            A = np.concatenate([Bp * fm[:, speed_of_sound[q][0]][None, :] * weight_mic[q][:, None] for q in rows])
            G[mik] = np.linalg.lstsq(A, np.concatenate([Ymik[q] * weight_mic[q] for q in rows]), rcond=None)[0]
        return G

    def bridge_rest(k):
        core = ((k.T @ ph_h) * (k.T @ ph_s)).T @ Bm.T
        rest = np.zeros((nk, 2))
        for q in range(nk):
            A = rest_b * weight_bridge[q][:, None]
            r = (Ybridge[q] - core[q]) * weight_bridge[q]
            rest[q] = np.linalg.lstsq(np.concatenate([A.real, A.imag]), np.concatenate([r.real, r.imag]), rcond=None)[0]
        return rest

    def parts(p):
        return p[:3 * J].reshape(3, J), p[3 * J:].reshape(nk, 2)

    k = np.stack([a, b, c]) / scale[:, None]
    contour = []
    for _ in range(JOINT_ROUNDS):
        G = weights(k)
        Gq = np.array([G[m] for _, m in speed_of_sound])                    # (sound curves, J)

        def res(p):
            kk, rest = parts(p)
            ds = (((kk.T @ ph_h) * (kk.T @ ph_s)).T @ Bm[i2].T + rest @ rest_b[i2].T - Ybridge[:, i2]) * weight_bridge[:, i2]
            fm = kk.T @ pm_h
            dm = np.array([(Bp[i2] @ (fm[:, h] * Gq[q]) - Ymik[q][i2]) * weight_mic[q][i2] for q, (h, _) in enumerate(speed_of_sound)])
            return np.concatenate([ds.real.ravel(), ds.imag.ravel(), dm.real.ravel(), dm.imag.ravel()])

        def jac(p):
            kk, _ = parts(p)
            fh, fs_ = kk.T @ ph_h, kk.T @ ph_s
            Js = np.zeros((2, nk, n2, 3 * J + 2 * nk))
            for q in range(nk):
                gb = weight_bridge[q][i2][:, None] * Bm[i2]
                for e in range(3):
                    block = gb * (ph_h[e, q] * fs_[:, q] + ph_s[e, q] * fh[:, q])[None, :]
                    Js[0, q, :, e * J:(e + 1) * J] = block.real
                    Js[1, q, :, e * J:(e + 1) * J] = block.imag
                rb = weight_bridge[q][i2][:, None] * rest_b[i2]
                Js[0, q, :, 3 * J + 2 * q:3 * J + 2 * q + 2] = rb.real
                Js[1, q, :, 3 * J + 2 * q:3 * J + 2 * q + 2] = rb.imag
            Jm = np.zeros((2, len(speed_of_sound), n2, 3 * J + 2 * nk))
            for q, (h, _) in enumerate(speed_of_sound):
                gb = weight_mic[q][i2][:, None] * Bp[i2] * Gq[q][None, :]
                for e in range(3):
                    Jm[0, q, :, e * J:(e + 1) * J] = (gb * pm_h[e, h]).real
                    Jm[1, q, :, e * J:(e + 1) * J] = (gb * pm_h[e, h]).imag
            return np.concatenate([Js.reshape(2 * nk * n2, -1), Jm.reshape(2 * len(speed_of_sound) * n2, -1)])

        release = least_squares(res, np.concatenate([k.ravel(), bridge_rest(k).ravel()]), jac=jac, method="trf", max_nfev=25,
                            x_scale="jac")
        k = parts(release.x)[0]
        contour.append(round(float(np.sqrt(np.mean(release.fun ** 2))), 4))
    fits = list(((k.T @ ph_h) * (k.T @ ph_s)).T @ Bm.T + bridge_rest(k) @ rest_b.T)
    k = k * scale[:, None]
    return k[0], k[1], k[2], fits, contour


# ---------------------------------------------------------------- 5 Radiation
def radiation(hz, H, f, s, a, b, c, sel):
    w = 2 * np.pi * hz[sel]
    B = basis(hz[sel], f, s) * (1j * w[:, None])              # -w^2 / (w_j^2 - w^2 + 2 i s_j w)
    phi = np.array([a + b * X_STRIKE[o] + c * X_STRIKE[o] ** 2 for o in PLACES])
    n = B.shape[0]
    centers = [m for m in (63 * 2 ** (k / 3) for k in range(20)) if m * 2 ** (1 / 6) <= TO * 1.02]
    mm = np.array(centers)

    def third(y):
        return np.array([10 * np.log10(np.mean(np.abs(y[(hz[sel] >= m / 2 ** (1 / 6)) & (hz[sel] < m * 2 ** (1 / 6))]) ** 2))
                         for m in centers])

    per_limit = {}
    for limit in (500.0, 1000.0):
        weights, failures = [], []
        for _, mik in MICROPHONES:
            Y = np.concatenate([H[(o, mik)][sel] for o in PLACES])
            weight = 1.0 / np.maximum(np.abs(Y), 1e-9)
            A = np.concatenate([B * phi[k][None, :] for k in range(3)])
            rest = np.zeros((3 * n, 6), dtype=complex)
            for k in range(3):
                rest[k * n:(k + 1) * n, 2 * k] = 1.0
                rest[k * n:(k + 1) * n, 2 * k + 1] = 1e4 / w ** 2
            M = np.concatenate([A, rest], axis=1)
            G = np.linalg.lstsq(M * weight[:, None], Y * weight, rcond=None)[0][:len(f)]
            measured_text = np.array([third(Y.reshape(3, n)[k]) for k in range(3)])
            top = f >= limit
            G[top] = np.random.default_rng(1).choice([-1.0, 1.0], size=int(top.sum())) * np.median(np.abs(G[top]))
            for _ in range(12):
                syn = np.array([third((B * phi[k][None, :]) @ G) for k in range(3)])
                for ib, bm in enumerate(centers):
                    jm = top & (f >= bm / 2 ** (1 / 6)) & (f < bm * 2 ** (1 / 6))
                    if bm * 2 ** (1 / 6) > limit and jm.any():
                        diff = 10 * np.log10(np.mean(10 ** (measured_text[:, ib] / 10)) / np.mean(10 ** (syn[:, ib] / 10)))
                        G[jm] *= 10 ** (np.clip(diff, -6, 6) / 20)
            syn = np.array([third((B * phi[k][None, :]) @ G) for k in range(3)])
            d = (syn - measured_text)[:, mm >= 95]                       # from the 100 Hz band on (the lowest string is
                                                                         # at 82 Hz)
            weights.append(G)
            failures.append({"all": float(np.sqrt(np.mean(d ** 2))),
                         "bands": {name: round(float(np.sqrt(np.mean((syn - measured_text)[:, (mm >= lo) & (mm < hi)] ** 2))), 2)
                                   for name, lo, hi in (("100-400", 95, 450), ("500-1000", 450, 1120),
                                                        ("1250-2500", 1120, 2800), ("3150-5000", 2800, 5700))}})
        per_limit[limit] = (weights, failures, float(np.sqrt(np.mean([e["all"] ** 2 for e in failures]))))
    limit = min(per_limit, key=lambda g: per_limit[g][2])
    return limit, per_limit[limit][0], {str(int(g)): {"rmsDb": round(v[2], 2), "left": v[1][0]["bands"], "right": v[1][1]["bands"]}
                                          for g, v in per_limit.items()}


# ---------------------------------------------------------------- 6 Statistics
class Random:
    """SplitMix64 and the conversions like `lumi::body::Random` (InstrumentBody/Statistics.hpp)."""
    M64 = (1 << 64) - 1

    def __init__(self, seed):
        self.z = seed

    def next_(self):
        self.z = (self.z + 0x9E3779B97F4A7C15) & self.M64
        z = self.z
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & self.M64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & self.M64
        return z ^ (z >> 31)

    def equal(self):
        return ((self.next_() >> 11) + 0.5) * (1.0 / 9007199254740992.0)

    def rayleigh(self):
        return math.sqrt(-4.0 * math.log(self.equal()) / math.pi)

    def normal(self):
        u = self.equal()
        v = self.equal()
        return math.sqrt(-2.0 * math.log(u)) * math.cos(2.0 * math.pi * v)


def drag(st):
    """Like `lumi::body::draw_modes`: f, sigma, shape values along the direction (modes x strings), weights (modes x
    listening points), angles in degrees. With `bridgeAngle` every mode carries the angle with a drawn sign; with
    `parallelFactor` a second one per mode, only parallel to the top plate, is added (KQ35-1 a, KQ35-2 a)."""
    z = Random(st["seed"])
    a, b, c = st["damping"]
    angle0, share = st.get("bridgeAngle", 0.0), st.get("parallelFactor", 0.0)
    f, fs_, ss_, bridge, G, wi = st["fromHz"], [], [], [], [], []
    while True:
        f += z.rayleigh() / (st["density"] + st["rise"] * (f - st["fromHz"]))
        if f >= st["toHz"]:
            break
        fs_.append(f)
        ss_.append(0.5 * (a * f * f + b * f + c))
        bridge.append([s * z.normal() for s in st["bridgeSpread"]])
        row = []
        for magnitude in st["radiation"]:
            phase = 2.0 * math.pi * z.equal()
            row.append(complex(magnitude * math.cos(phase), magnitude * math.sin(phase)))
        G.append(row)
        wi.append(0.0 if angle0 == 0.0 else (angle0 if z.equal() < 0.5 else -angle0))
    fs_, ss_, bridge, G, wi = np.array(fs_), np.array(ss_), np.array(bridge), np.array(G), np.array(wi)
    if not share > 0.0 or len(fs_) < 2:
        return fs_, ss_, bridge, G, wi
    n = len(fs_)
    fy = 0.5 * (fs_[:-1] + fs_[1:])
    all_ = lambda own, add: np.concatenate([own, add])[np.argsort(np.concatenate([2 * np.arange(n), 2 * np.arange(n - 1) + 1]))]  # noqa: E731
    return (all_(fs_, fy), all_(ss_, ss_[:-1] * fy / fs_[:-1]),                 # the same loss factor as the mode
            all_(bridge, share * bridge[:-1] * np.cos(np.radians(wi[:-1]))[:, None]),
            all_(G, np.zeros_like(G[:-1])), all_(wi, np.full(n - 1, 90.0)))


def decay(x, ip, center):
    """alpha (1/s, energy ~ exp(-alpha t)) from the Schroeder curve of the third-octave band, -5 ... -25 dB, noise subtracted."""
    sos = sig.butter(4, [center / 2 ** (1 / 6), center * 2 ** (1 / 6)], btype="band", fs=FS, output="sos")
    y = sig.sosfilt(sos, x)[ip:] ** 2
    n = int(0.25 * FS)
    e = np.cumsum((y[:n] - np.mean(y[-4800:]))[::-1])[::-1]
    db = 10 * np.log10(np.maximum(e, 1e-300) / e[0])
    end = int(np.argmax(db < -25)) if (db < -25).any() else n
    m = db[:end] <= -5
    return float(-np.polyfit((np.arange(n) / FS)[:end][m], db[:end][m], 1)[0] / (10 * np.log10(np.e)))


def damping_law(data):
    """Step 6: alpha(f) = a f^2 + b f + c from the decay at the microphones per third-octave band 2.5 ... 10 kHz."""
    centers = [1000 * 2 ** (k / 3) for k in range(4, 11)]
    alpha = []
    for m in centers:
        value_list = []
        for x in data.values():
            ip = int(np.argmax(np.abs(x[:, 0])))
            value_list += [decay(x[:, channel], ip, m) for channel in (4, 5)]
        alpha.append(float(np.median(value_list)))
    fm, al = np.array(centers), np.array(alpha)
    law = nnls(np.stack([fm ** 2, fm, np.ones(len(fm))], axis=1) / al[:, None], np.ones(len(fm)))[0]
    return centers, alpha, [float(v) for v in law]


def cut_off(r):
    """t with P(|z| > t) = r and the energy share m of the modes with |z| < t (z normally distributed)."""
    lo, hi = 0.0, 8.0
    for _ in range(60):
        t = 0.5 * (lo + hi)
        lo, hi = (t, hi) if math.erfc(t / math.sqrt(2)) > r else (lo, t)
    return t, math.erf(t / math.sqrt(2)) - t * math.sqrt(2 / math.pi) * math.exp(-t * t / 2)


def form(q, x):
    """phi(x) = a + b x + c x^2 per mode (rows of q) at the places x."""
    return q[:, 0:1] + q[:, 1:2] * x[None, :] + q[:, 2:3] * x[None, :] ** 2


def bridge_error(hz, mob, fa, sa, qa, from_, to):
    """rms of 20 lg |model / measurement| over the six bridge curves in the band, with two residual terms per curve."""
    sel = (hz >= from_) & (hz < to)
    w = 2 * np.pi * hz[sel]
    B = basis(hz[sel], fa, sa)
    rest = np.stack([1 / (1j * w), 1j * w * 1e-8], axis=1)
    xh = np.array([X_STRIKE[p[0]] for p in PAIRS])
    xa = np.array([X_AUFN[p[1]] for p in PAIRS])
    result = []
    for q, y in enumerate(mob):
        yf = B @ (form(qa, xh[q:q + 1])[:, 0] * form(qa, xa[q:q + 1])[:, 0])
        weight = 1.0 / np.maximum(np.abs(y[sel]), 1e-6)
        A = np.concatenate([(rest * weight[:, None]).real, (rest * weight[:, None]).imag])
        r = np.concatenate([((y[sel] - yf) * weight).real, ((y[sel] - yf) * weight).imag])
        yf = yf + rest @ np.linalg.lstsq(A, r, rcond=None)[0]
        result.append(20 * np.log10(np.abs(yf) / np.abs(y[sel])))
    return float(np.sqrt(np.mean(np.concatenate(result) ** 2)))


def elie_band(x):
    """Yzy - Yzz, Yyy - Yzz in dB for a mode at x Hz."""
    return next(((a, b) for lo, hi, a, b in ELIE if lo <= x < hi), ELIE[0][2:] if x < 150 else ELIE_TOTAL)


def parallel_share(dzy, dyy):
    """Shape value of the mode only parallel to the top plate against the perpendicular shape value of its mode (KQ35-1 a)."""
    return max(0.0, 10 ** (dyy / 10) - 10 ** (2 * dzy / 10)) ** 0.25


def density_and_statistics(hz, H, mob, f, s, abc, G, centers, alpha, law):
    """Step 7: fills up 2.2-5 kHz and sets the statistical part. -> f, sigma, abc, G per mode (fitted ones
    first, then the drawn ones), the statistical part, the check figures."""
    xs = np.array(X_STRINGS)
    bridge = form(abc, xs)
    w = 2 * np.pi * np.maximum(hz, 1e-9)
    selp = (hz >= centers[0] / 2 ** (1 / 6)) & (hz < centers[-1] * 2 ** (1 / 6))

    def third(p):
        return np.array([10 * np.log10(np.mean(p[(hz[selp] >= m / 2 ** (1 / 6)) & (hz[selp] < m * 2 ** (1 / 6))])) for m in centers])

    measured_text = [third(np.mean([np.abs(H[(o, mik)][selp]) ** 2 for o in PLACES], axis=0)) for _, mik in MICROPHONES]

    def loudness_level(fa, sa, phi, g):
        B = basis(hz[selp], fa, sa) * (1j * w[selp, None])
        return [third(np.mean([np.abs(B @ (phi[:, i] * g[:, h])) ** 2 for i in range(len(KEYS))], axis=0))
                for h in range(len(MICROPHONES))]

    def with_statistics(fa, sa, qa, ga, st):
        fz, sz, stegz, gz, wz = drag(st)
        return (np.concatenate([fa, fz]), np.concatenate([sa, sz]),
                np.concatenate([form(qa, xs), stegz * np.cos(np.radians(wz))[:, None]]), np.concatenate([ga, gz]))

    bands = (("1000-2200", 1000, 2200), ("2200-3000", 2200, 3000), ("3000-4000", 3000, 4000), ("4000-5000", 4000, 5000),
               ("2500-5000", 2500, 5000))
    error_before = {n: round(bridge_error(hz, mob, f, s, abc, lo, hi), 2) for n, lo, hi in bands}

    # 2.2-5 kHz: per band the share r of the modes found and the shape value of the missing ones
    plan = []
    for lo, hi, target in TARGET_DENSITY:
        im = np.where((f >= lo) & (f < hi))[0]
        r = len(im) / (target * (hi - lo))
        t, m = cut_off(r)
        plan.append((lo, hi, target, im, r, m, (m / (1 - r)) / ((1 - m) / r)))
    z = Random(FILL_SEED)
    fn, sn, qn, gn, bn = [], [], [], [], []
    for nr, (lo, hi, target, im, r, m, rho) in enumerate(plan):
        x = lo
        zus = target - len(im) / (hi - lo)
        while True:
            x += z.rayleigh() / zus
            if x >= hi:
                break
            j = im[int(z.equal() * len(im)) % len(im)]
            vz = 1.0 if z.equal() < 0.5 else -1.0
            fn.append(x)
            sn.append(0.5 * (law[0] * x * x + law[1] * x + law[2]))
            qn.append(abc[j] * vz * math.sqrt(rho))
            ph = 2 * math.pi * z.equal()
            gn.append(G[j] * complex(math.cos(ph), math.sin(ph)))
            bn.append(nr)
    fa, sa = np.concatenate([f, fn]), np.concatenate([s, sn])
    qa, gn, bn = np.concatenate([abc, np.array(qn)]), np.array(gn), np.array(bn)
    # the magnitude of the radiation of the drawn modes per band: the third-octave level as with the fitted ones alone
    only = loudness_level(f, s, bridge, G)
    scale = np.ones(len(plan))
    for _ in range(12):
        syn = loudness_level(fa, sa, form(qa, xs), np.concatenate([G, gn * scale[bn][:, None]]))
        ab = np.mean([syn[h] - only[h] for h in range(len(MICROPHONES))], axis=0)
        for b, tb in enumerate(FILL_THIRD):
            scale[b] = min(FILL_MAX, max(0.02, scale[b] * 10 ** (-FILL_RELAX * np.mean(ab[tb]) / 20)))
    ga = np.concatenate([G, gn * scale[bn][:, None]])

    # from 5 kHz: density after Elie, spread at the bridge such that the mean admittance stays
    from_, to = STAT_BAND
    band = (f >= from_) & (f < to)
    r_st = band.sum() / sum(target * (min(hi, to) - max(lo, from_)) for lo, hi, target in TARGET_DENSITY)
    _, m_st = cut_off(r_st)
    factor = math.sqrt(r_st / (1 - m_st))
    angle_value = math.degrees(math.atan(10 ** (ELIE_TOTAL[0] / 20)))
    st = {"fromHz": TO, "toHz": STAT_TO, "density": TARGET_DENSITY_FROM_5K, "rise": 0.0,
          # in the file the shape value along the direction: perpendicular it is smaller by cos
          "bridgeSpread": [float(v) for v in np.sqrt(np.mean(bridge[band] ** 2, axis=0)) * factor / math.cos(math.radians(angle_value))],
          "bridgeAngle": angle_value, "parallelFactor": parallel_share(*ELIE_TOTAL),
          "radiation": [float(v) for v in np.sqrt(np.mean(np.abs(G[band]) ** 2, axis=0))],
          "seed": STAT_SEED, "bandFromHz": from_, "bandToHz": to, "bandModes": int(band.sum()),
          "damping": list(law)}
    target_b = slice(4, 7)                                                       # 6,3 / 8 / 10 kHz
    for _ in range(12):
        syn = loudness_level(*with_statistics(fa, sa, qa, ga, st))
        for h in range(len(MICROPHONES)):
            st["radiation"][h] *= float(10 ** (np.mean((measured_text[h] - syn[h])[target_b]) / 20))
    syn = loudness_level(*with_statistics(fa, sa, qa, ga, st))
    fz = drag(st)[0]
    check_result = {
        "decayBandsHz": [round(m) for m in centers], "decayAlphaMeasured": [round(a, 1) for a in alpha],
        "decayAlphaLaw": [round(float(law[0] * m * m + law[1] * m + law[2]), 1) for m in centers],
        "fill": {"seed": FILL_SEED,
                 "bands": [{"fromHz": lo, "toHz": hi, "targetPerHz": target, "fitted": int(len(im)), "drawn": int((bn == nr).sum()),
                            "foundShare": round(r, 3), "missingEnergyShare": round(m, 4),
                            "shapeSquaredDrawnDb": round(10 * math.log10(rho), 1),
                            "radiationDrawnDb": round(20 * math.log10(scale[nr]), 1)}
                           for nr, (lo, hi, target, im, r, m, rho) in enumerate(plan)],
                 "note": "drawn: modes added up to the target density; shapeSquaredDrawnDb: squared bridge value of a drawn "
                         "mode against the fitted mode it copies; radiationDrawnDb: magnitude of its radiation weight "
                         "against that mode (at most 0 dB), set so that the third-octave level stays as with the fitted "
                         "modes alone"},
        "bridgeErrorDb": {"fitted": error_before,
                          "filled": {n: round(bridge_error(hz, mob, fa, sa, qa, lo, hi), 2) for n, lo, hi in bands},
                          "note": "rms of 20 lg |model / measured| over the six bridge mobilities with two residual terms "
                                  "per curve; fitted modes alone and with the drawn modes"},
        "bridgeSpreadFactor": round(factor, 3),
        "levelBandsHz": [round(m) for m in centers],
        "levelErrorDb": {name: [round(float(v), 2) for v in syn[h] - measured_text[h]] for h, (name, _) in enumerate(MICROPHONES)},
        "drawnModes": int(len(fz)), "drawnFirstHz": [float(v) for v in fz[:3]], "drawnLastHz": float(fz[-1]),
        "note": "level: third-octave level of pressure per force, model (mean over the six strings, all modes) minus "
                "measured (mean over the three strikes); the radiation of the statistical part is set on the bands "
                "6.3 / 8 / 10 kHz; alpha in 1/s, energy ~ exp(-alpha t); drawnModes, drawnFirstHz and drawnLastHz are "
                "the modes `ziehe` of InstrumentBody draws from the statistical part, including the in-plane modes"}
    return fa, sa, qa, ga, len(f), st, check_result


def direction(fa, sa, qa, ga, fitted, st):
    """Step 8: per mode the angle and the modes only parallel to the top plate. -> the modes of the file (ascending), the
    check figures. `fitted`: how many modes at the start are fitted, the others drawn."""
    xs = np.array(X_STRINGS)
    order = np.argsort(fa, kind="stable")
    f, s, vertical, g = fa[order], sa[order], form(qa, xs)[order], ga[order]
    origin = np.where(order < fitted, "fitted", "drawn")
    eta = s / (np.pi * f)
    z = Random(DIRECTION_SEED)
    tan = np.array([(1.0 if z.equal() < 0.5 else -1.0) * 10 ** (elie_band(x)[0] / 20) for x in f])
    angle_value = np.degrees(np.arctan(tan))
    modes = [{"f": float(f[j]), "eta": float(eta[j]), "airShare": 0.0, "springShare": 0.0, "tubeShare": 0.0, "airLoss": 0.0,
              "materialShares": [],
              "bridge": [float(v) for v in vertical[j] / math.cos(math.radians(angle_value[j]))], "bridgeAngle": float(angle_value[j]),
              "radiation": [[float(v.real), float(v.imag)] for v in g[j]]} for j in range(len(f))]
    # per mode a second one only parallel to the top plate, halfway to the next; the last one against the first drawn
    # mode of the statistical part, if it is still within the window
    next_ = np.append(f[1:], drag(st)[0][0])
    parallel = 0
    for j in range(len(f)):
        fy = 0.5 * (f[j] + next_[j])
        if fy >= TO:
            continue
        modes.append({"f": float(fy), "eta": float(eta[j]), "airShare": 0.0, "springShare": 0.0, "tubeShare": 0.0, "airLoss": 0.0,
                      "materialShares": [],
                      "bridge": [float(v) for v in parallel_share(*elie_band(f[j])) * vertical[j]], "bridgeAngle": 90.0,
                      "radiation": [[0.0, 0.0] for _ in MICROPHONES]})
        parallel += 1
    modes.sort(key=lambda m: m["f"])

    # Check on string 1 (E4) against Elie: Yzy - Yzz and Yyy - Yzz per band, all modes (including the drawn ones)
    fz, sz, stegz, _, wz = drag(st)
    fn = np.concatenate([[m["f"] for m in modes], fz])
    en = np.concatenate([[m["eta"] for m in modes], sz / (np.pi * fz)])
    phi = np.concatenate([[m["bridge"][-1] for m in modes], stegz[:, -1]])
    wi = np.radians(np.concatenate([[m["bridgeAngle"] for m in modes], wz]))
    pz, py = phi * np.cos(wi), phi * np.sin(wi)
    hz = np.arange(150.0, 4000.0, 0.5)
    w = 2 * np.pi * hz[:, None]
    wn = 2 * np.pi * fn[None, :]
    core = 1j * w / (wn ** 2 - w ** 2 + 1j * en[None, :] * wn * w)
    Yzz, Yzy, Yyy = core @ (pz * pz), core @ (pz * py), core @ (py * py)
    e = lambda y, m: 10 * np.log10(np.mean(np.abs(y[m]) ** 2))                # noqa: E731
    rows = []
    for lo, hi, dzy, dyy in ELIE + [(1000, 4000) + ELIE_TOTAL]:
        m = (hz >= lo) & (hz < hi)
        rows.append({"fromHz": lo, "toHz": hi, "elieDb": [dzy, dyy],
                       "bodyDb": [round(float(e(Yzy, m) - e(Yzz, m)), 1), round(float(e(Yyy, m) - e(Yzz, m)), 1)]})
    check_result = {"modesFitted": int((origin == "fitted").sum()), "modesDrawn": int((origin == "drawn").sum()),
                "modesInPlane": parallel, "seed": DIRECTION_SEED,
                "statisticalAngleDeg": round(st["bridgeAngle"], 3), "statisticalParallelFactor": round(st["parallelFactor"], 4),
                "string1Bands": rows,
                "note": "string1Bands: band levels of the cross term and of the in-plane admittance against the normal "
                        "admittance at string 1 (E4), in dB: [Yzy - Yzz, Yyy - Yzz]; elieDb after Elie 2012 Fig. 3.17 "
                        "(Yamaha CG131S), bodyDb from all modes of this body including the drawn ones"}
    return modes, check_result


# ---------------------------------------------------------------- Files
def description_text(check_result):
    return {
        "format": "lumiviz-instrument-body-fit",
        "version": 1,
        "fitVersion": FIT_VERSION,
        "title": "Classical guitar",
        "description": "Modal fit to the measured bridge mobility and near-field sound pressure of a classical Spanish "
                       "guitar from the Mores archive (KQ3 a, KQ23 a to KQ25 a). The body file carries, per mode, the "
                       "frequency, the loss factor, the mode shape at each of the six strings and a radiation weight "
                       "for two listening points. Method after Ducceschi, Russo & Webb (DAFx26, 2026, Sec. 3.4) with "
                       "the full one-second response instead of 62.5 ms, poles from ESPRIT over all six bridge "
                       "responses, and normal modes with one shape along the saddle (rigid bar with bending).",
        "source": SOURCE,
        "dataset": {"doi": "10.5281/zenodo.4604577", "license": "CC BY 4.0", "file": "qualified_selected_impulses.mat",
                    "sha256": MAT_SHA256, "guitar": GUITAR, "sampleRate": FS,
                    "channels": "1 hammer, 2 accelerometer treble, 3 accelerometer bass, 4 microphone upper east, "
                                "5 microphone treble, 6 microphone bass; three strikes of 1 s: bass, center, treble",
                    "sensitivities": "hammer 92.90 mV/lbf, accelerometers 10.64 mV/g, microphones 50 mV/Pa, full "
                                     "scale 10 V (batch_extract_bridge_mobility_archive.m of the archive)"},
        "positions": {"units": "m along the saddle from its centre, bass side negative",
                      "strikes": X_STRIKE, "accelerometers": X_AUFN, "stringSpacing": STRING_SPACING,
                      "source": "Mores 2021, Method Fig. 3: strikes between strings 6/5, 4/3 and 2/1, accelerometers at "
                                "the ends of the saddle just outside strings 6 and 1; string spacing 11.6 mm assumed "
                                "(usual size), accelerometers +-36 mm estimated from the photograph (+-3 mm)"},
        "fit": {"fromHz": FROM, "toHz": TO, "window": f"exponential {WINDOW_S} 1/s from the strike, subtracted from the damping",
                "poles": "multichannel ESPRIT per third-octave band over the six bridge accelerances; modes below -25 dB "
                         "of their band and double poles dropped",
                "pairs": "below 300 Hz a pair closer than its mean width becomes one pole (frequency and damping "
                         "re-fitted) if the error in its band rises by at most 0.2 dB",
                "bridge": "normal modes with one shape phi(x) = a + b x + c x^2 along the saddle: first Gauss-Newton on "
                          "the six mobilities alone (residue(strike, sensor) = phi(x_strike) phi(x_sensor)), then "
                          "together with the nine curves of sound pressure per force (three strikes, three "
                          "microphones: sum of phi(x_strike) G), equal weight, error weighted by 1/|Y|, alternating "
                          "between the weights per microphone and the shape, eight rounds (KQ28 a)",
                "radiation": "per listening point one complex weight per mode up to the split frequency, fitted to the "
                             "pressure per force of all three strikes; above it one magnitude per third-octave band "
                             "with a drawn sign (seed 1), set so that the band level matches on average over the strikes",
                "statistical": f"statistical part {TO:.0f}-{STAT_TO:.0f} Hz (KQ26 a), quantities from the measurement: "
                               "damping law alpha(f) = a f^2 + b f + c from the decay at the microphones per "
                               "third-octave band 2.5-10 kHz (Schroeder curve, -5 to -25 dB); density and bridge "
                               "spread see `density`; radiation magnitude "
                               "per listening point set so that the third-octave level at 6.3 / 8 / 10 kHz matches "
                               "on average. The measurement carries up to about 10 kHz (signal to noise at the "
                               "microphones 11-16 dB at 10 kHz, below 10 dB above); above that the law is continued "
                               "and not checked. Only the product of bridge value and radiation weight is determined "
                               "by the measurement there, not their split.",
                "density": "KQ35 a: ESPRIT finds above 2.2 kHz only the modes that are strong at the measuring points. "
                           "2.2-5 kHz: the fitted modes stay; modes are drawn (seed 1) up to the modal density of the "
                           "luthier's guitar in Elie, Gautier & David, Acta Acustica united with Acustica 97 (2011) "
                           "Fig. 4b (0.027 / 0.026 / 0.0235 per Hz up to 3 / 4 / 5 kHz, read off the figure). A drawn "
                           "mode copies a fitted mode of its band (shape along the saddle and radiation weight stay "
                           "together) with a smaller bridge value: with normally distributed shape values and the "
                           "share r of the modes found, the missing ones are those with |z| < t, P(|z| > t) = r; "
                           "damping after the law, phase of the radiation drawn, its magnitude per band set so that "
                           "the third-octave level of pressure per force stays as with the fitted modes alone (at most "
                           "the magnitude of the copied mode). From "
                           "5 kHz the statistical part with 0.0215 per Hz (Elie 5-6 kHz, continued above - "
                           "assumption) and the bridge spread of the fitted modes 2.5-5 kHz times sqrt(r / (1 - m)) "
                           "(the mean admittance stays).",
                "direction": "KQ35-1 a, KQ35-2 a: the measurement gives the motion normal to the top plate only. Per "
                             "mode an angle against the normal with |tan| = 10^((Yzy - Yzz) / 20) of its band after "
                             "B. Elie, thesis Universite du Maine 2012, Fig. 3.17 (Yamaha CG131S at the E4 string, "
                             "183 Hz - 4 kHz; below 150 Hz the values of 150-300 Hz, above 4 kHz those of 1-4 kHz - "
                             "assumption), sign drawn (seed 7). In addition per mode a second one that moves the bridge "
                             "in the plane of the top only (angle 90): halfway to the next mode, damping of the mode, "
                             "no radiation, bridge value = kappa^(1/4) times the normal bridge value of the mode with "
                             "kappa = 10^(dYyy / 10) - 10^(2 dYzy / 10) of the band - it carries what Yyy exceeds one "
                             "angle per mode. Number, place and damping of these modes are assumptions. The "
                             "statistical part carries the angle and the factor of 1-4 kHz for the drawn modes. In "
                             "the body file `bridge` is the value along the direction of `bridgeAngle`.",
                "directionBandsDb": [{"fromHz": lo, "toHz": hi, "YzyMinusYzz": a, "YyyMinusYzz": b} for lo, hi, a, b in ELIE]
                                    + [{"fromHz": 1000, "toHz": 4000, "YzyMinusYzz": ELIE_TOTAL[0], "YyyMinusYzz": ELIE_TOTAL[1]}]},
        "bridgePoints": [{"key": t, "x": round(x, 5),
                          "source": f"open string {n}: phi at its place on the saddle from the fitted shape; the key is "
                                    "the open string (fretted notes use the played string)"}
                         for t, x, n in zip(KEYS, X_STRINGS, STRING_NAMES)],
        "listeningPoints": [{"name": "left", "source": "microphone 'bass': 10 cm above the top plate, 10 cm from the "
                                                       "bridge centre towards the bass side (Mores 2021, Method 2c) - near field"},
                            {"name": "right", "source": "microphone 'treble': 10 cm above the top plate, 10 cm from the "
                                                        "bridge centre towards the treble side - near field"}],
        "assumptions": ["scale of the guitar 662 mm; the strings after Woodhouse et al. 2012 are for 650 mm",
                        "only the motion normal to the top plate is measured on this guitar; the direction at the bridge "
                        "follows band levels of another guitar (Elie 2012), the in-plane modes are assumed in number, "
                        "place and damping",
                        "the modal density above 2.2 kHz follows another guitar (Elie 2011); the modes drawn for it are not measured",
                        "the listening points lie in the near field (10 cm); the other bodies listen at about 1 m",
                        "left = bass side, right = treble side: assigned"],
        "check": check_result,
    }


def body(modes, st, fit_file, fingerprint, seconds):
    return {
        "format": "lumiviz-instrument-body",
        "version": BODY_VERSION,
        "title": "Classical guitar",
        "description": "Measured body: modal fit to guitar g34 of the Mores archive (Manuel Contreras, Madrid 1971, "
                       "cedar / Rio palisander, scale 662 mm). Six bridge points, one per open string; two listening "
                       "points 10 cm above the top plate (near field); above 5 kHz a statistical part fitted to the "
                       "measurement. Above 2.2 kHz modes are drawn up to the modal density after Elie 2011; the "
                       "direction at the bridge and the in-plane modes follow Elie 2012. See classical_guitar.lvinstbodyfit.",
        "units": "f in Hz; eta loss factor; bridge: mode shape at the bridge point along the direction of bridgeAngle, "
                 "1/sqrt(kg) (modal mass 1/value^2); bridgeAngle: direction in which the mode moves the bridge, degrees "
                 "from the normal of the top plate, across the strings (normal component bridge * cos, in-plane "
                 "component bridge * sin; 90 = in-plane only); radiation: complex pressure per modal acceleration at "
                 "the listening point, sqrt(kg)/m^2 (fitted to the measured pressure per force)",
        "origin": "measurement",
        "plan": {"file": "", "fingerprint": ""},
        "measurement": {"file": fit_file, "fingerprint": fingerprint, "fitVersion": FIT_VERSION},
        "computation": {"version": 0, "mesher": "", "solver": "ESPRIT, Gauss-Newton (make_gitarre.py)", "order": 0,
                        "meshForHz": 0, "fromHz": FROM, "toHz": TO, "unknowns": 0, "seconds": round(seconds, 1)},
        "bridgePoints": KEYS,
        "listeningPoints": [name for name, _ in MICROPHONES],
        "air": {"density": 1.29, "speedOfSound": 340},
        "damping": {"law": "alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)",
                    "a": st["damping"][0], "b": st["damping"][1], "c": st["damping"][2],
                    "source": "statistical part only: fitted to the measured decay at the microphones, third-octave "
                              "bands 2.5-10 kHz (KQ26 a); the loss factor of each fitted mode is measured",
                    "perMaterial": "not used: no materials"},
        "materials": [],
        "modes": modes,
        "statistical": {"fromHz": st["fromHz"], "toHz": st["toHz"], "density": st["density"], "rise": st["rise"],
                        "bridgeSpread": st["bridgeSpread"], "bridgeAngle": st["bridgeAngle"],
                        "parallelFactor": st["parallelFactor"], "radiation": st["radiation"], "seed": str(st["seed"]),
                        "bandFromHz": st["bandFromHz"], "bandToHz": st["bandToHz"], "bandModes": st["bandModes"],
                        "materialShares": [],
                        "damping": {"a": st["damping"][0], "b": st["damping"][1], "c": st["damping"][2]}},
    }


def fingerprint_of(content: bytes) -> str:
    """Like `measurementFingerprint` in `loop/Body`: SHA-256 over the bytes without carriage returns."""
    return hashlib.sha256(content.replace(b"\r", b"")).hexdigest()


if __name__ == "__main__":
    args = sys.argv[1:]
    if not args or args[0].startswith("--"):
        sys.exit(__doc__)
    target_path = pathlib.Path(args[args.index("--ziel") + 1]) if "--ziel" in args else pathlib.Path(__file__).resolve().parent
    start = time.time()
    raw = pathlib.Path(args[0]).read_bytes()
    if hashlib.sha256(raw).hexdigest() != MAT_SHA256:
        sys.exit("the measurement file is not the one from the archive (SHA-256 differs)")
    d = sio.loadmat(args[0])["qualified_selected_impulses"][GUITAR - 1]
    data = {place: d[o * FS:(o + 1) * FS, :] for o, place in enumerate(PLACES)}
    hz, H = frfs(data)
    sel = (hz >= FROM) & (hz <= TO)
    w = 2 * np.pi * np.maximum(hz, 1e-9)
    acc = [H[p] for p in PAIRS]
    mob = [y / (1j * w) for y in acc]

    f, s = pole(hz, acc, mob, sel)
    pairs = []
    f, s = merge_pairs(hz, mob, f, s, sel, pairs)
    R, rest, fits_free = free(hz, mob, f, s, sel)
    a, b, c, fits_alone = bridge_fit(hz, mob, f, s, sel, R, rest)
    a, b, c, fits_bridge, contour = shared(hz, H, mob, f, s, sel, a, b, c)
    limit, G, jet = radiation(hz, H, f, s, a, b, c, sel)
    centers, alpha, law = damping_law(data)
    fa, sa, qa, ga, fitted, st, st_check = density_and_statistics(hz, H, mob, f, s, np.stack([a, b, c], axis=1),
                                                                     np.array(G).T, centers, alpha, law)
    modes, direction_check = direction(fa, sa, qa, ga, fitted, st)
    areas = (("60-400", 60, 400), ("400-1000", 400, 1000), ("1000-2500", 1000, 2500), ("2500-5000", 2500, 5000))
    m6 = (f > 85) & (f < 240)
    phi6 = a + b * X_STRINGS[0] + c * X_STRINGS[0] ** 2
    check_result = {
        "modes": len(modes), "modesFitted": int(len(f)), "modesAbove1kHz": int((f > 1000).sum()),
        "bridgeErrorDb": {"free": {n: round(error_text(hz, sel, mob, fits_free, lo, hi), 2) for n, lo, hi in areas},
                          "normalModesBridgeOnly": {n: round(error_text(hz, sel, mob, fits_alone, lo, hi), 2) for n, lo, hi in areas},
                          "normalModes": {n: round(error_text(hz, sel, mob, fits_bridge, lo, hi), 2) for n, lo, hi in areas},
                          "jointRounds": contour,
                          "note": "rms of 20 lg |fit / measured| over the six bridge mobilities; normalModesBridgeOnly: "
                                  "shape from the bridge mobilities alone (start), normalModes: shape from bridge "
                                  "mobilities and sound pressure together (KQ28 a, in the body); jointRounds: rms of "
                                  "the relative error over all fifteen curves after each round"},
        "pairs": pairs,
        "effectiveMassString6Kg": {"value": round(float(1 / np.sum(phi6[m6] ** 2)), 4), "band": "85-240 Hz",
                                   "reference": "Wright 1996 Table 5.4: 0.062 kg (guitar BR2, sound hole sealed)"},
        "radiation": {"splitHz": limit, "thirdOctaveErrorDb": jet,
                      "note": "rms error of the third-octave level over bands and the three strikes, per split frequency"},
        "statistical": st_check,
        "direction": direction_check,
    }
    target_path.mkdir(parents=True, exist_ok=True)
    fit_file = target_path / "classical_guitar.lvinstbodyfit"
    content = (json.dumps(description_text(check_result), indent=1) + "\n").encode("utf-8")
    fit_file.write_bytes(content)
    k = body(modes, st, fit_file.name, fingerprint_of(content), time.time() - start)
    (target_path / "classical_guitar.lvinstbody").write_bytes((json.dumps(k, indent=4) + "\n").encode("utf-8"))
    print(json.dumps(check_result, indent=1))
    print(f"{fit_file} and classical_guitar.lvinstbody: {len(modes)} modes up to {TO:.0f} Hz ({len(f)} fitted, "
          f"{direction_check['modesDrawn']} drawn, {direction_check['modesInPlane']} only parallel to the top plate), limit of the radiation "
          f"{limit:.0f} Hz, statistical up to {STAT_TO:.0f} Hz ({st_check['drawnModes']} drawn modes), "
          f"{time.time() - start:.0f} s")
