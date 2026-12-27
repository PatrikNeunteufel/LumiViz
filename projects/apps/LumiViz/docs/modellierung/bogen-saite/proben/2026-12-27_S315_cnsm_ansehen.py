# S315 (36-5): die Stegadmittanzen der drei CNSM-Violinen (Zenodo 18696786, CC BY 4.0) ansehen, bevor etwas gefittet wird.
# Prueft: Streuung zwischen den Messungen, Anteil mit negativem Realteil (am selben Punkt gemessen muss Re Y >= 0 sein),
# ob H = Geschwindigkeit / Kraft ist, und nennt die staerksten Spitzen unter 1 kHz.
# Aufruf: python 2026-12-27_S315_cnsm_ansehen.py <CNSM-Ordner> <bild.png>
import pathlib
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from scipy.signal import find_peaks

wurzel, bild = pathlib.Path(sys.argv[1]), sys.argv[2]
raster = np.arange(0, 12000, 1.5625)      # die Messungen haben verschiedene Raster
baender = [(100, 200), (200, 400), (400, 700), (700, 1500), (1500, 3000), (3000, 6000), (6000, 10000)]
fig, achsen = plt.subplots(3, 2, figsize=(18, 14), sharex="col")
for z, violine in enumerate(("Klimke", "Levaggi", "Stoppani")):
    for phase in (1, 2):
        kurven = []
        for datei in sorted((wurzel / "admittances" / f"Phase {phase}" / violine).glob("measurement_*.csv")):
            d = np.loadtxt(datei, delimiter=",", skiprows=1)
            f, H = d[:, 0], d[:, 1] + 1j * d[:, 2]
            F, V = d[:, 3] + 1j * d[:, 4], d[:, 5] + 1j * d[:, 6]
            m = (f > 100) & (f < 6000)
            abw = np.max(np.abs(V[m] / F[m] - H[m]) / np.abs(H[m]))
            kurven.append(np.interp(raster, f, H.real) + 1j * np.interp(raster, f, H.imag))
            print(f"{violine} P{phase} {datei.stem}: Schritt {f[1]:.4f} Hz bis {f[-1]:.0f}, V/F gegen H max {abw:.1e}, Kraft 6 kHz gegen 200 Hz "
                  f"{20 * np.log10(abs(F[np.argmin(abs(f - 6000))]) / abs(F[np.argmin(abs(f - 200))])):.1f} dB")
            achsen[z, 0].plot(f, 20 * np.log10(np.abs(H) + 1e-9), lw=0.8, color=f"C{phase - 1}", alpha=0.7)
            achsen[z, 1].semilogx(f[1:], 20 * np.log10(np.abs(H[1:]) + 1e-9), lw=0.8, color=f"C{phase - 1}", alpha=0.7)
        K, f = np.array(kurven), raster
        mittel = K.mean(axis=0)
        for a, b in baender:
            m = (f >= a) & (f < b)
            db = 20 * np.log10(np.abs(K[:, m]))
            print(f"   {a:5d}-{b:5d} Hz: Pegel {10 * np.log10(np.mean(np.abs(mittel[m]) ** 2)):6.1f} dB, Streuung "
                  f"{np.mean(db.std(axis=0, ddof=1)):4.1f} dB, Re Y < 0 an {100 * np.mean(K[:, m].real < 0):3.0f} %")
        m = (f > 180) & (f < 1000)
        p = 20 * np.log10(np.abs(mittel[m]))
        i, e = find_peaks(p, prominence=4)
        print("   Spitzen:", ", ".join(f"{f[m][k]:.0f} Hz {p[k]:.0f} dB" for k in i))
    achsen[z, 0].set(title=f"{violine} (blau Phase 1, orange Phase 2)", xlim=(150, 1200), ylim=(-70, -10), ylabel="dB re 1 m/s/N")
    achsen[z, 1].set(xlim=(100, 12000), ylim=(-80, -10))
    for q in (0, 1):
        achsen[z, q].grid(alpha=0.3)
fig.tight_layout()
fig.savefig(bild, dpi=70)
