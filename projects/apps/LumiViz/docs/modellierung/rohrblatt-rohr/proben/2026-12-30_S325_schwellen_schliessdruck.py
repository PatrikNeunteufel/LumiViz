"""Alto saxophone of the template: which mode starts first, with the opening and the closing pressure read from the measurement.

Usage: python 2026-12-30_S325_schwellen_schliessdruck.py <folder of the run rb11 in the Research-Werkbank>

S324 used K, M, q_r of Munoz Arancon et al. 2016 with an assumed opening of 0.41 mm and p_M = K H = 2.0 kPa.
The thesis (2017) shows the measured loops: mezzoforte (Fig. 2.5c) closes at about 40 hPa and opens to about 0.57 mm at
-3 hPa. With Tab. 2.6 (K 4.8e6, k_c 7.0e11, y_c 0.036 mm) this gives H = 0.64 mm and p_M = K H + k_c y_c^2 = 4.0 kPa.
Range from Fig. 3.18 (two players): closing at about 45 to 60 hPa. Doc & Vergez 2015: 7.35 kPa (alto, artificial mouth).
Width 12 mm as in rb11, reed area 1 cm^2 as in S324 (assumption), linear thresholds only.
"""
import pathlib
import sys

import numpy as np

run = pathlib.Path(sys.argv[1])
sys.path.insert(0, str(run))
import teil3_schwellen as t  # noqa: E402
from rohr import C, RHO, modal_z, schwellen  # noqa: E402

W, K, M = 0.012, 4.8e6, 0.269
WR = np.sqrt(K / M)
H = (4000 - 7.0e11 * (0.36e-4) ** 2) / K
print(f"H = {H * 1e3:.2f} mm from p_M = 4.0 kPa; k_c y_c^2 = {7.0e11 * (0.36e-4) ** 2:.0f} Pa")
bore = t.kegel(0.00625, 0.028, 1.05)
volume = np.pi * 0.00625 ** 2 * (0.00625 / 0.028) / 3
ZC = RHO * C / (np.pi * 0.00625 ** 2)
SETS = [("S324, 2.0 kPa, 0.41 mm", 0.41e-3, 2.0e3, 1.0), ("measured mf, 4.0 kPa, 0.64 mm", H, 4.0e3, 1.0),
        ("5.5 kPa, 0.64 mm", H, 5.5e3, 1.0), ("7.35 kPa, 0.64 mm", H, 7.35e3, 1.0),
        ("measured mf, resonance x 1.5", H, 4.0e3, 1.5), ("measured mf, resonance x 2", H, 4.0e3, 2.0)]
MODES = {}
for key in (49, 53, 57, 61, 65, 70, 76):
    target = 1 if key >= 67 else 0
    length = t.laenge_fuer(bore, volume, 1.05, 440 * 2 ** ((key - 69) / 12), target)
    MODES[key] = target, t.vorlage_moden(bore, volume, length, 1.05, key >= 67)
for name, h, pm, factor in SETS:
    a0 = W * h * np.sqrt(2 / (RHO * pm))
    print(f"\n{name}: zeta = {a0 * ZC:.2f}, resonance {WR * factor / 2 / np.pi:.0f} Hz")
    for key, (target, m) in MODES.items():
        f = np.arange(30.0, 1.15 * m[min(3, len(m) - 1)][0], 0.5)
        windows = []
        for i in range(min(3, len(m))):
            lo = 0.5 * (m[i - 1][0] + m[i][0]) if i else 0.6 * m[0][0]
            hi = 0.5 * (m[i][0] + m[i + 1][0]) if i + 1 < len(m) else 1.1 * m[i][0]
            windows.append((lo, hi))
        s = schwellen(f, 1 / modal_z(m, f), a0, WR * factor, 0.88, reedfluss=1e-4 * h / pm, fenster=windows)
        g = [x[0] if x else 9.0 for x in s]
        text = " / ".join(f"{x:.3f}" if x < 9 else "-" for x in g)
        best = int(np.argmin(g))
        verdict = "no mode" if min(g) == 9 else "right" if best == target else "WRONG"
        print(f"  key {key} target {target + 1}: {text}  {verdict}, blowing pressure {min(g) * pm / 1000:.2f} kPa")
