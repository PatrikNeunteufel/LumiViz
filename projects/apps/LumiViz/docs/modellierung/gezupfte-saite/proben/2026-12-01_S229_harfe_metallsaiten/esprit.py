"""Komponenten eines Teiltons (Frequenz, Abklingrate, Amplitude) mit ESPRIT am demodulierten Band."""
import numpy as np
from scipy import signal


def band(x, fs, fn, breite, rate):
    """Basisband um fn, dezimiert auf rund `rate`."""
    q = int(fs // rate)
    y = x * np.exp(-2j * np.pi * fn * np.arange(len(x)) / fs)
    h = signal.firwin(6 * q + 1 if 6 * q + 1 > 4 * int(fs / breite) else 4 * int(fs / breite) | 1, breite, fs=fs)
    z = signal.fftconvolve(y, h, mode="same")
    return z[::q], fs / q


def esprit(z, r, K):
    N = len(z)
    M = N // 2
    H = np.lib.stride_tricks.sliding_window_view(z, M)
    R = H.T @ H.conj() / len(H)
    w, V = np.linalg.eigh(R)
    U = V[:, -K:]
    p = np.linalg.eigvals(np.linalg.lstsq(U[:-1], U[1:], rcond=None)[0])
    t = np.arange(N)
    E = p[None, :] ** t[:, None]
    a, *_ = np.linalg.lstsq(E, z, rcond=None)
    rest = float(np.mean(np.abs(z - E @ a) ** 2))
    return np.angle(p) * r / (2 * np.pi), -np.log(np.abs(p)) * r, np.abs(a), rest


def komponenten(x, fs, fn, breite, boden, von=0.15, hoechstens=6.0, Kmax=4):
    """Liste (f, alpha, dB); Ordnung nach dem Rest (hoert auf, wenn er unter Boden + 3 dB liegt oder kaum faellt)."""
    z, r = band(x, fs, fn, breite, 4.0 * breite)
    L = 20 * np.log10(np.abs(z) + 1e-12)
    a = int(von * r)
    lang = min(len(z) - a - int(0.2 * r), int(hoechstens * r))
    g = signal.convolve(np.abs(z[a:a + lang]) ** 2, np.ones(max(1, int(0.3 * r))) / max(1, int(0.3 * r)), mode="same")
    unten = np.where(10 * np.log10(g + 1e-24) < boden + 12)[0]
    unten = unten[unten > int(0.2 * r)]
    if len(unten):
        lang = int(unten[0])
    if lang < 0.5 * r or lang < 24:
        return [], 0.0
    s = z[a:a + lang]
    P = float(np.mean(np.abs(s) ** 2))
    best = None
    for K in range(1, Kmax + 1):
        f, al, amp, rest = esprit(s, r, K)
        if best is not None and rest > 0.5 * best[3]:
            break
        best = (f, al, amp, rest)
        if 10 * np.log10(rest + 1e-24) < boden + 1:
            break
    f, al, amp, rest = best
    o = [(fn + f[i], al[i], 20 * np.log10(amp[i])) for i in np.argsort(-amp) if al[i] > 0]
    return o, lang / r


if __name__ == "__main__":
    fs = 44100
    t = np.arange(int(12 * fs)) / fs
    rng = np.random.default_rng(3)
    for soll in ([(100.0, 0.57, 1.0)], [(100.0, 0.68, 1.0), (100.15, 0.11, 0.2), (99.75, 0.21, 0.15)], [(500.0, 2.0, 1.0), (500.2, 0.6, 0.1)],
                 [(1200.0, 4.0, 1.0)]):
        for rausch in (1e-4, 3e-3):
            x = sum(a * np.exp(-al * t) * np.cos(2 * np.pi * f * t + i) for i, (f, al, a) in enumerate(soll)) + rausch * rng.standard_normal(len(t))
            # Nachbarteilton
            x += 0.5 * np.exp(-0.5 * t) * np.cos(2 * np.pi * (soll[0][0] + 41) * t)
            br = 8.0
            boden = 20 * np.log10(rausch) + 10 * np.log10(2 * br / fs)
            k, d = komponenten(x, fs, soll[0][0], br, boden)
            print(soll, rausch, f"{d:.1f} s ->", [(round(f, 2), round(al, 3), round(a, 1)) for f, al, a in k])
