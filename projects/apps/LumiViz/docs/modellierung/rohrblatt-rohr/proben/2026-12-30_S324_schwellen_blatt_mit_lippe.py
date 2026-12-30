"""Which mode starts first on the alto saxophone of the template with a reed measured under the lip?

Usage: python 2026-12-30_S324_schwellen_blatt_mit_lippe.py <folder of the run rb11 in the Research-Werkbank>

rb11 changed the damping (q_r = 0.8) and the resonance (Tonetti) one at a time. Gaillard et al. 2024, Tab. A7, gives a
complete set for a tenor saxophone in playing condition (their reference 42, Munoz Arancon et al. 2016):
K_a = 4.8e6 N/m^3, M_a = 0.269 kg/m^2, resonance 672 Hz, q_r = 0.88. This puts it into the same threshold calculation.
Bore, opening (12 mm x 0.41 mm) and everything else as in rb11. The effective area of the reed is not given in Tab. A7:
once as in rb11 (3.25 mg), once 1 cm^2 (assumption). Linear thresholds only, no time domain.
"""
import pathlib
import sys

import numpy as np

run = pathlib.Path(sys.argv[1])
sys.path.insert(0, str(run))
import teil3_schwellen as t  # noqa: E402
from rohr import RHO, modal_z, schwellen  # noqa: E402

W, H = 0.012, 0.41e-3
K, M = 4.8e6, 0.269
WR = np.sqrt(K / M)
assert abs(WR / (2 * np.pi) - 672) < 1
SETS = {
    "template": (2 * np.pi * 1500, 0.4, 8000.0, None),
    "lip, 3.25 mg": (WR, 0.88, K * H, 3.25e-6 * WR * WR / K),
    "lip, 1 cm^2": (WR, 0.88, K * H, 1e-4),
}


def first_modes(m, wr, qr, pm, area):
    a0 = W * H * np.sqrt(2 / (RHO * pm))
    if area is None:
        area = 3.25e-6 * wr * wr * H / pm
    f = np.arange(30.0, 1.15 * m[min(3, len(m) - 1)][0], 0.5)
    windows = []
    for i in range(min(3, len(m))):
        lo = 0.5 * (m[i - 1][0] + m[i][0]) if i else 0.6 * m[0][0]
        hi = 0.5 * (m[i][0] + m[i + 1][0]) if i + 1 < len(m) else 1.1 * m[i][0]
        windows.append((lo, hi))
    return schwellen(f, 1 / modal_z(m, f), a0, wr, qr, reedfluss=area * H / pm, fenster=windows)


bore = t.kegel(0.00625, 0.028, 1.05)
volume = np.pi * 0.00625 ** 2 * (0.00625 / 0.028) / 3
for key in (49, 53, 57, 61, 65, 70, 76):
    target = 1 if key >= 67 else 0
    length = t.laenge_fuer(bore, volume, 1.05, 440 * 2 ** ((key - 69) / 12), target)
    modes = t.vorlage_moden(bore, volume, length, 1.05, key >= 67)
    parts = []
    for name, reed in SETS.items():
        s = first_modes(modes, *reed)
        g = [x[0] if x else 9.0 for x in s]
        text = " ".join(f"{x:.3f}" if x < 9 else "  -  " for x in g)
        parts.append(f"{name}: {text} {'ok   ' if int(np.argmin(g)) == target else 'WRONG'}")
    print(f"key {key} (target mode {target + 1}) | " + " | ".join(parts))
