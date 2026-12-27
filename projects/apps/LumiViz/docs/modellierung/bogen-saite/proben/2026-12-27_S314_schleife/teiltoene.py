# Teiltoene der Stegkraft eines Laufs des Pruefstands: teiltoene.py <..._steg.f32> <erwarteter Grundton Hz>
# Bezug des Tests "36-4 bowed string: under the bow like the test bench S312" (Wellenleiter, aus der Ruhe):
#   pruef.exe lauf saite=G2 gesetz=klassisch beta=0.075 kraft=1 fs=96000 dauer=3 helmholtz=0 bauart=welle aus=<name>
import sys

import numpy as np

fs = 96000.0
x = np.fromfile(sys.argv[1], dtype="<f4").astype(float)
n, hop = 24000, 2400
ab = len(x) - n - hop
w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n)


def anteil(ab, hz):
    return np.sum(x[ab:ab + n] * w * np.exp(-2j * np.pi * hz * np.arange(n) / fs)) * 4 / n


f = float(sys.argv[2])
for _ in range(3):
    r = anteil(ab + hop, f) / anteil(ab, f) * np.exp(-2j * np.pi * f * hop / fs)
    f += np.angle(r) * fs / (2 * np.pi * hop)
print("f0 %.4f Hz, Laenge %d" % (f, len(x)))
print("N:", ", ".join("%.5f" % abs(anteil(ab, k * f)) for k in range(1, 21)))
