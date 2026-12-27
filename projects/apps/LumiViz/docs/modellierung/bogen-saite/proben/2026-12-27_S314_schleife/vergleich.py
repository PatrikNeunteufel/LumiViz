# Aufruf: vergleich.py g|d <ordner der raster>
# Klassen zweier Raster vergleichen: gleiche Gruppe (H, S, Rest), Jaccard fuer Helmholtz, Stegkraft der gemeinsamen H-Punkte
import importlib.util
import pathlib
import sys

import numpy as np

h = pathlib.Path(__file__).parent
p = h / "../2026-12-26_S312_raster_auswerten.py"
spec = importlib.util.spec_from_file_location("ra", p.resolve())
ra = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ra)


def spektrum(x, fs, f0, n=20):
    x = (x - x.mean()) * np.hanning(len(x))
    X = np.abs(np.fft.rfft(x, 8 * len(x)))
    df = fs / (8 * len(x))
    return np.array([20 * np.log10(X[int(0.97 * k * f0 / df):int(1.03 * k * f0 / df) + 2].max()) for k in range(1, n + 1)])


satz = sys.argv[1]
namen = {"g": ["g_welle96", "g_welle48", "g_modal96", "g_modal48"], "d": ["d_welle96", "d_modal96", "d_welle192k", "d_modal96k"]}[satz]
d = {}
for n in namen:
    kopf, b, k, st = ra.lies(str(pathlib.Path(sys.argv[2]) / n))
    kl = ra.klassen(str(pathlib.Path(sys.argv[2]) / n))[3]
    d[n] = (kopf, b, k, st, kl)
    print(f"{n:12} Helmholtz {100 * np.mean(kl == 'H'):.1f} %  S {100 * np.mean(kl == 'S'):.1f} %")
paare = {"g": [(0, 1), (0, 2), (0, 3), (2, 3)], "d": [(0, 1), (2, 3)]}[satz]
for i, j in paare:
    A, B = d[namen[i]], d[namen[j]]
    gr = [np.where(x == "H", 0, np.where(x == "S", 1, 2)) for x in (A[4], B[4])]
    ha, hb = gr[0] == 0, gr[1] == 0
    ab = []
    for ib, ik in zip(*np.where(ha & hb)):
        f0 = float(A[0]["f0"])
        ab.append(spektrum(B[3][ib, ik], float(B[0]["fs"]), f0) - spektrum(A[3][ib, ik], float(A[0]["fs"]), f0)
                  - 20 * np.log10(len(B[3][ib, ik]) / len(A[3][ib, ik])))
    ab = np.array(ab)
    print(f"{namen[i]} / {namen[j]}: gleiche Gruppe {100 * np.mean(gr[0] == gr[1]):.1f} %, Jaccard H {np.sum(ha & hb) / np.sum(ha | hb):.2f}; "
          f"Teilton 1-20 der Stegkraft: Median der Betraege {np.median(np.abs(ab)):.2f} dB, Mittel je Teilton 1/5/10/20 "
          + " ".join(f"{np.median(ab[:, q - 1]):+.2f}" for q in (1, 5, 10, 20)))
