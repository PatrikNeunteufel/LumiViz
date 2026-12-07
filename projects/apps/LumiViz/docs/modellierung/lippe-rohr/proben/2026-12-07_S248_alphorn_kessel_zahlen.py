import sys
import numpy as np

ordner = sys.argv[1]
fs = 6000.0


def fenster(t, x, von, bis):
    m = (t >= von) & (t < bis)
    tt, xx = t[m], x[m]
    p = np.polyfit(tt, xx, 1)
    r = xx - np.polyval(p, tt)
    rms = np.sqrt(np.mean(r * r))
    # Frequenz aus dem Spektrum (Hann, auf 0,1 Hz aufgefuellt)
    n = len(r)
    w = np.hanning(n)
    nfft = 1 << 18
    s = np.abs(np.fft.rfft(r * w, nfft))
    f = np.fft.rfftfreq(nfft, 1 / fs)
    k = np.argmax(s[f > 20]) + np.searchsorted(f, 20)
    return rms, f[k], np.mean(xx)


print("Spitze  mal  Filter  rms 0.3-0.6  rms 1.2-1.5  sigma 1/s  Hz(1.0-1.5)  Mittel")
for n in range(2, 10):
    for mal in ("1.5", "3"):
        for filt in ("2048", "8192"):
            d = np.loadtxt(f"{ordner}/alphorn_n{n}_{mal}A_{filt}.csv", delimiter=",", skiprows=1)
            t, x = d[:, 0], d[:, 1]
            r1, _, _ = fenster(t, x, 0.3, 0.6)
            r2, _, m2 = fenster(t, x, 1.2, 1.5)
            _, hz, _ = fenster(t, x, 1.0, 1.5)
            sig = np.log(r2 / r1) / 0.9 if r1 > 0 and r2 > 0 else float("nan")
            print(f"{n:6d} {mal:>4} {filt:>7} {r1:12.3g} {r2:12.3g} {sig:9.2f} {hz:11.1f} {m2:8.1f}")
