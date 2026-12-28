"""S317, BO7 a: Abklingrate je Teilton gezupfter Toene, zweites Verfahren neben InstrumentMeasure::measureTone.

Aufruf: python -X utf8 -B <diese Datei> <Ordner der .f32 aus ziele_messung mit ZIELE_STUECKE> <ziel.npz>
Je Teilton n: auf 0 Hz gemischt, mit Hann-Fenster (6 Perioden, wenigstens 30 ms) gemittelt; Rate aus der Geraden von 2 bis 14 dB unter
dem Hoechstwert, wenn der Boden (letzte 0,2 s) wenigstens 6 dB tiefer liegt als das Ende der Geraden. Das ist die mittlere Anfangsrate, ohne
Zerlegung in zwei Stufen. Zuerst Probe an synthetischen Toenen mit bekannter Rate (eine Rate; zwei Richtungen mit zwei Raten).
"""
import os
import pathlib
import re
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np  # noqa: E402

RATE, N = 48000, int(os.environ.get("TEILTOENE", 10))


def fundamental(x, expected):
    """Grundton aus den Teiltoenen 1 bis 6 (Spitzen der FFT ueber 0,6 s nach dem Einsatz), Steife vernachlaessigt: Median von f_n / n."""
    n = 1 << 17
    s = np.abs(np.fft.rfft(x[:int(0.6 * RATE)] * np.hanning(len(x[:int(0.6 * RATE)])), n))
    best = []
    for k in range(1, 7):
        a, b = (int(expected * k * q * n / RATE) for q in (0.965, 1.035))
        if b < len(s):
            i = a + int(np.argmax(s[a:b]))
            best.append((s[i], i * RATE / n / k))
    best.sort(reverse=True)
    return float(np.median([b for _, b in best[:3]])), s, n


def rates(x, expected):
    power = np.convolve(x ** 2, np.ones(480) / 480, mode="same")
    on = int(np.argmax(power > 0.1 * power.max()))
    x = x[max(0, on - 480):]
    f1, s, m = fundamental(x[960:], expected)
    out = np.full((N, 2), np.nan)                                  # Rate, Pegel gegen den staerksten Teilton
    L = max(int(0.03 * RATE), int(6 * RATE / f1))
    w = np.hanning(L)
    w /= w.sum()
    step = max(48, L // 24)
    peaks = []
    for k in range(1, N + 1):
        a, b = int((f1 * k - 0.3 * f1) * m / RATE), int((f1 * k * (1 + 4e-4 * k * k) + 0.3 * f1) * m / RATE)
        if b >= len(s) or f1 * k > 12000:
            break
        fk = (a + int(np.argmax(s[a:b]))) * RATE / m
        z = x * np.exp(-2j * np.pi * fk * np.arange(len(x)) / RATE)
        c = np.concatenate([[0], np.cumsum(z)])                    # schnelle Mittelung: zwei Rechtecke hintereinander
        h = L // 2
        y = (c[h:] - c[:-h]) / h
        c = np.concatenate([[0], np.cumsum(y)])
        y = ((c[h:] - c[:-h]) / h)[::step]
        e = 20 * np.log10(np.abs(y) + 1e-12)
        t = np.arange(len(e)) * step / RATE
        top = int(np.argmax(e[:max(3, int(0.4 * RATE / step))]))
        floor = 10 * np.log10(np.mean(np.abs(y[-max(3, int(0.2 * RATE / step)):]) ** 2) + 1e-24)
        peaks.append(e[top])
        out[k - 1, 1] = e[top]
        after = e[top:]
        below = np.flatnonzero(after < e[top] - 14)
        if not len(below) or e[top] - 14 < floor + 6:
            continue
        a = int(np.flatnonzero(after < e[top] - 2)[0])
        b = int(below[0])
        if b - a < 4:
            continue
        out[k - 1, 0] = -np.polyfit(t[a:b], after[a:b], 1)[0] / 8.686
    out[:, 1] -= max(peaks)
    return f1, out


def job(path):
    m = re.fullmatch(r"([a-z]+)_([A-G])_(\d+)_(pp|mf|ff)_(\d+)", path.stem)
    x = np.fromfile(path, np.float32).astype(float)
    if len(x) < 0.4 * RATE:
        return None
    f1, r = rates(x, 440 * 2 ** ((int(m[3]) - 69) / 12))
    return m[1], m[2], int(m[3]), m[4], f1, r


def test():
    rng = np.random.default_rng(1)
    t = np.arange(4 * RATE) / RATE
    print("Probe: Rechnung mit bekannter Rate, gemessen / wahr")
    for f1 in (41, 98, 220, 440, 880):
        for r0 in (1.0, 4.0, 15.0):
            x = sum(np.exp(-r0 * k ** 0.5 * t) * np.sin(2 * np.pi * f1 * k * np.sqrt(1 + 1e-4 * k * k) * t + rng.uniform(0, 6)) / k for k in range(1, 13)) * 0.1 + 1e-5 * rng.normal(size=len(t))
            x = np.concatenate([1e-5 * rng.normal(size=9600), x])
            r = rates(x, f1)[1][:, 0] / (r0 * np.sqrt(np.arange(1, N + 1)))
            print(f"  {f1:4d} Hz, {r0:4.1f} 1/s: " + " ".join(f"{v:5.2f}" for v in r))
    print("  zwei Richtungen, Raten 6 und 1,5 1/s, Anteil der schnellen am Anfang:")
    for share in (0.9, 0.7, 0.5):
        x = 0.1 * (share * np.exp(-6 * t) + (1 - share) * np.exp(-1.5 * t)) * np.sin(2 * np.pi * 220 * t) + 1e-5 * rng.normal(size=len(t))
        print(f"    {share:.1f}: {rates(x, 220)[1][0, 0]:.2f} 1/s")


if __name__ == "__main__":
    test()
    files = sorted(pathlib.Path(sys.argv[1]).glob("*.f32"))
    with ProcessPoolExecutor(10) as pool:
        r = [q for q in pool.map(job, files, chunksize=16) if q]
    np.savez(sys.argv[2], inst=[q[0] for q in r], string=[q[1] for q in r], key=[q[2] for q in r], dyn=[q[3] for q in r], f1=[q[4] for q in r],
             rate=[q[5][:, 0] for q in r], level=[q[5][:, 1] for q in r])
    print(len(r), "Toene")
