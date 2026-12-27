# S315 (36-5): warum ist Re Y der CNSM-Violinen an der Haelfte der Stellen negativ - Laufzeit der Messkette oder Transfermobilitaet
# (Schlag und Aufnahme an verschiedenen Stellen)? Zwei Proben:
#  1 Laufzeit: Y * exp(+i w tau) mit tau von -0,2 bis 2 ms; bei einem Antriebspunkt gibt es ein tau mit Re Y >= 0 fast ueberall.
#  2 Vorzeichen: freie Residuen einer Partialbruchsumme an den Spitzen 180-1000 Hz bei diesem tau; am Antriebspunkt sind alle
#    Residuen reell und positiv, bei einer Transfermobilitaet reell mit wechselndem Vorzeichen.
# Gegenprobe: dieselbe Rechnung an einem erfundenen Antriebspunkt und einer erfundenen Transfermobilitaet mit 0,5 ms Laufzeit.
# Aufruf: python 2026-12-27_S315_cnsm_laufzeit.py <CNSM-Ordner>
import pathlib
import sys

import numpy as np
from scipy.optimize import least_squares
from scipy.signal import find_peaks

wurzel = pathlib.Path(sys.argv[1])
TAU = np.arange(-0.2e-3, 2.0e-3, 5e-6)


def laufzeit(f, H, von, bis):
    m = (f >= von) & (f < bis)
    anteil = [np.sum(np.minimum((H[m] * np.exp(2j * np.pi * f[m] * t)).real, 0) ** 2) / np.sum(np.abs(H[m]) ** 2) for t in TAU]
    k = int(np.argmin(anteil))
    return TAU[k], anteil[k], np.mean((H[m] * np.exp(2j * np.pi * f[m] * TAU[k])).real < 0)


def residuen(f, H, tau0):
    """Pole und komplexe Residuen 180-1000 Hz, Laufzeit frei um tau0; Rest als Masse und Feder."""
    m = (f >= 180) & (f <= 1000)
    w, Y = 2 * np.pi * f[m], H[m]
    spitzen, _ = find_peaks(20 * np.log10(np.abs(Y)), prominence=1.5)
    f0 = f[m][spitzen]

    def loese(p):
        n = len(f0)
        wj, s = 2 * np.pi * p[:n], np.abs(p[n:2 * n])
        A = 1j * w[:, None] / (wj ** 2 - w[:, None] ** 2 + 2j * s * w[:, None])
        A = np.concatenate([A, (1 / (1j * w))[:, None], (1j * w)[:, None] * 1e-6], axis=1)
        g = 1 / np.abs(Y)
        x = np.linalg.lstsq(A * g[:, None], Y * g, rcond=None)[0]
        d = (A @ x - Y) * g
        return x, d

    p = least_squares(lambda p: np.concatenate([loese(p)[1].real, loese(p)[1].imag]),
                      np.concatenate([f0, np.pi * f0 / 40]), x_scale=np.concatenate([f0 * 0.01, np.pi * f0 / 40]), max_nfev=60).x
    x, d = loese(p)
    n = len(f0)
    return p[:n], np.pi * p[:n] / np.abs(p[n:2 * n]), x[:n] * np.exp(2j * np.pi * p[:n] * tau0), np.sqrt(np.mean(np.abs(d) ** 2))


def bericht(name, f, H):
    teile = [f"{a}-{b} Hz: {t * 1e3:.3f} ms, negativ {100 * r:.1f} % der Energie / {100 * z:.0f} % der Stellen"
             for a, b in ((180, 1000), (1000, 4000), (180, 6000)) for t, r, z in [laufzeit(f, H, a, b)]]
    print(name, "|", " | ".join(teile))
    m = (f > 1000) & (f < 8000)
    print("   Laufzeit aus der mittleren Steigung der Phase 1-8 kHz:",
          f"{-np.polyfit(2 * np.pi * f[m], np.unwrap(np.angle(H[m])), 1)[0] * 1e3:.3f} ms")
    fj, q, r, fehler = residuen(f, H, laufzeit(f, H, 180, 6000)[0])
    print("   Pole:", ", ".join(f"{a:.0f} Hz Q {b:.0f} |R| {abs(c):.2f} {np.degrees(np.angle(c)):+.0f}°" for a, b, c in zip(fj, q, r)),
          f"(rel. Fehler {fehler:.2f})")


raster = np.arange(0, 12000, 1.5625)
rng = np.random.default_rng(1)
fj = np.concatenate([[270, 400, 450, 530, 700, 800, 920], np.arange(1030, 9000, 45)])
form = rng.normal(size=(2, len(fj)))
wr = 2 * np.pi * raster[:, None]
B = 1j * wr / ((2 * np.pi * fj) ** 2 - wr ** 2 + 2j * (np.pi * fj / 40) * wr)
verzug = np.exp(-2j * np.pi * raster * 0.5e-3)
bericht("GEGENPROBE Antriebspunkt 0,5 ms", raster, (B @ form[0] ** 2) * verzug)
bericht("GEGENPROBE Transfer 0,5 ms", raster, (B @ (form[0] * form[1])) * verzug)
for violine in ("Klimke", "Levaggi", "Stoppani"):
    for phase in (1, 2):
        K = []
        for datei in sorted((wurzel / "admittances" / f"Phase {phase}" / violine).glob("measurement_*.csv")):
            d = np.loadtxt(datei, delimiter=",", skiprows=1)
            K.append(np.interp(raster, d[:, 0], d[:, 1]) + 1j * np.interp(raster, d[:, 0], d[:, 2]))
        bericht(f"{violine} P{phase}", raster, np.mean(K, axis=0))
