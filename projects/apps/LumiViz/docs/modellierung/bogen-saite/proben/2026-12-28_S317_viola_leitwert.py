"""S317, 36-5: Leitwert Re Y je Band, Messung (Maestre Abb. 4) gegen die Modenliste. Aufruf: python -X utf8 -B <diese Datei> <m.npz> <moden.txt>"""
import sys

import numpy as np

d = np.load(sys.argv[1])
f, Y = d["viola_f"], d["viola_Y"]
t = np.loadtxt(sys.argv[2])
w, w0 = 2 * np.pi * f[:, None], 2 * np.pi * t[None, :, 0]
M = (1j * w / (w0 ** 2 - w ** 2 + 1j * w * w0 / t[None, :, 1]) / t[None, :, 2]).sum(axis=1)
print("Band Hz      Re Y Messung   Re Y Moden   |Y| Messung  |Y| Moden   Phase Messung  Moden (Grad, Median)")
for a, b in ((110, 180), (180, 300), (300, 500), (500, 800), (800, 1200), (1200, 1800), (1800, 2500), (2500, 3200), (3200, 4000), (4000, 5000), (5000, 6000), (6000, 7000), (7000, 8000)):
    m = (f >= a) & (f < b)
    print(f"{a:5d}-{b:5d}  {Y[m].real.mean():11.5f} {M[m].real.mean():13.5f} {np.abs(Y[m]).mean():12.5f} {np.abs(M[m]).mean():11.5f} "
          f"{np.degrees(np.median(np.angle(Y[m]))):12.0f} {np.degrees(np.median(np.angle(M[m]))):9.0f}")
print("Moden ueber 2,5 kHz (Hz, Q, kg):", "; ".join(f"{a:.0f} {q:.0f} {k:.2f}" for a, q, k in t[t[:, 0] > 2500]))
