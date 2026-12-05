"""Abklingen je Teilton (Aufnahme oder Modell, dieselbe Messkette)."""
import numpy as np
from scipy import signal


def spitze(hz, S, von, bis):
    a, b = np.searchsorted(hz, [von, bis])
    if b - a < 3:
        return None
    i = a + int(np.argmax(S[a:b]))
    if i <= a or i >= b - 1:
        return None
    y0, y1, y2 = np.log(S[i - 1:i + 2] + 1e-300)
    return hz[i] + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) * (hz[1] - hz[0])


def teiltonlagen(x, fs, f0, n_max=30, f_max=3000.0):
    """x ab dem Einsatz; je Teilton die Frequenz, mitgezogen ueber f_n = n f1 sqrt(1 + B n^2)."""
    a, e = int(0.1 * fs), min(int(1.6 * fs), len(x))
    S = np.abs(np.fft.rfft(x[a:e] * np.hanning(e - a), 1 << 20))
    hz = np.fft.rfftfreq(1 << 20, 1 / fs)
    ns, fs_ = [], []
    f1, B = f0, 0.0
    for n in range(1, n_max + 1):
        f = n * f1 * np.sqrt(1 + B * n * n)
        if f > f_max:
            break
        weite = 0.35 if n < 4 else 0.2
        p = spitze(hz, S, f - weite * f0, f + weite * f0)
        if p is None:
            continue
        ns.append(n)
        fs_.append(p)
        if len(ns) >= 4:
            N, F = np.array(ns[-12:], float), np.array(fs_[-12:])
            y = (F / N) ** 2
            (k1, k0), *_ = np.linalg.lstsq(np.stack([N ** 2, np.ones_like(N)], 1), y, rcond=None)
            if k0 > 0:
                f1, B = np.sqrt(k0), max(0.0, k1 / k0)
    N, F = np.array(ns, float), np.array(fs_)
    # robust: zweimal Ausreisser streichen
    gut = np.ones(len(N), bool)
    for _ in range(3):
        (k1, k0), *_ = np.linalg.lstsq(np.stack([N[gut] ** 2, np.ones(gut.sum())], 1), (F[gut] / N[gut]) ** 2, rcond=None)
        r = F - N * np.sqrt(np.maximum(k0 + k1 * N ** 2, 1.0))
        s = np.median(np.abs(r[gut])) + 0.05
        gut = np.abs(r) < 5 * s
    return N.astype(int), F, gut, np.sqrt(k0), k1 / k0


def huelle(x, fs, fn, breite, schritt=50):
    sos = signal.butter(4, breite, fs=fs, output="sos")
    y = x * np.exp(-2j * np.pi * fn * np.arange(len(x)) / fs)
    z = signal.sosfiltfilt(sos, y.real) + 1j * signal.sosfiltfilt(sos, y.imag)
    z = z[::fs // schritt]
    return 20 * np.log10(np.abs(z) + 1e-12), schritt


def raten(L, schritt, boden_db):
    """(frueh 0,1-1,5 s, langsamste ueber ein Fenster >= 3 s mit Gerade auf 1,5 dB, Sekunden ueber Boden) in 1/s."""
    ueber = L > boden_db + 12.0
    ende = len(L) - int(0.4 * schritt)
    unten = np.where(~ueber[:ende])[0]
    unten = unten[unten > 5]
    letzt = int(unten[0]) if len(unten) else ende
    t = np.arange(len(L)) / schritt

    def steig(a, b):
        p, rest, *_ = np.polyfit(t[a:b], L[a:b], 1, full=True)
        return -p[0] / 8.685889638, float(np.sqrt(rest[0] / (b - a))) if len(rest) else 9.9

    frueh = steig(int(0.1 * schritt), min(int(1.5 * schritt), letzt))[0] if letzt > int(0.4 * schritt) else np.nan
    best = np.nan
    for W in (3.0, 5.0, 8.0):
        w = int(W * schritt)
        for a in range(int(0.1 * schritt), letzt - w, schritt // 4):
            s, rms = steig(a, a + w)
            if rms < 1.0 and s > 0 and (np.isnan(best) or s < best):
                best = s
    return frueh, best, letzt / schritt
