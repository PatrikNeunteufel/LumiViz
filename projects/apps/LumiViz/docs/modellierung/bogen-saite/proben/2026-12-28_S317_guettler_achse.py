"""S317, 36-5: meint die Achse bei Guettler u. a. 2008 Abb. 7 10 log |Y| oder 20 log |Y|? Aufruf: python -X utf8 -B <diese Datei> <g.npz>

Eine Eingangsmobilitaet ist minimalphasig: aus ln |Y| folgt die Phase (Hilbert-Transformation). Gelesen als 10 log muss die Steigung der
gezeichneten gegen die gerechnete Phase 1 sein, bei 20 log 0,5. Frei bleiben Versatz und Laufzeit (Raender des Bandes).
"""
import sys

import numpy as np

d = np.load(sys.argv[1])
for name in ("cushion", "pliant"):
    f, level, degrees = d[name + "_f"], d[name + "_dB"], d[name + "_deg"]
    phase = -np.radians(degrees + 180)
    x = np.concatenate([np.arange(0.5, 20, 0.5), f, np.arange(498, 6000, 0.5)])
    ln = np.interp(x, f, level * np.log(10) / 10)
    g = f[(f > 45) & (f < 450)] + 0.25
    own = np.interp(g, x, ln)
    computed = np.array([2 * w / np.pi * np.sum((ln - o) / (x ** 2 - w ** 2)) * 0.5 for w, o in zip(g, own)])
    drawn = np.interp(g, f, phase)
    for a, b in ((45, 450), (45, 130), (130, 250), (250, 450)):
        m = (g > a) & (g < b)
        slope = np.linalg.lstsq(np.stack([computed[m], np.ones(m.sum()), g[m]], axis=1), drawn[m], rcond=None)[0][0]
        print(f"{name} {a}-{b} Hz: Steigung {slope:.2f}, Korrelation {np.corrcoef(computed[m], drawn[m])[0, 1]:.2f}")
