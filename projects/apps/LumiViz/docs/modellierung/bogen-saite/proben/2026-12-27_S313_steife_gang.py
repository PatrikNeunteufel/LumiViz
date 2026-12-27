"""36-4: waechst das gemessene B mit der Lage wie bei echter Biegesteife (B ~ 1/L^2, also 2^(k/6))?"""
import csv
import math

import numpy as np

A = ('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/docs/modellierung/'
     'bogen-saite/proben/2026-12-26_S311_ziele_pizz.tsv')
OPEN = {'cello': dict(C=36, G=43, D=50, A=57), 'bass': dict(E=28, A=33, D=38, G=43)}
rows = list(csv.DictReader(open(A, encoding='utf-8'), delimiter='\t'))


def num(s):
    return float(s) if s not in ('', 'nan') else float('nan')


rng = np.random.default_rng(1)
print('Steigung von log2 B ueber der Lage, in Einheiten der Erwartung 1/6 je Halbton (1 = Biegesteife); 90 %-Bereich')
for i, ss in OPEN.items():
    for s, o in ss.items():
        k, y, st = [], [], []
        for r in rows:
            if r['instrument'] == i and r['saite'].upper() == s:
                B, e, p = num(r['b']), num(r['b_fehler']), int(r['midi']) - o
                if 0 <= p <= 14 and B > 0 and e < .3 * B:
                    k.append(p)
                    y.append(math.log2(B))
                    st.append(r['staerke'])
        k, y = np.array(k), np.array(y)
        z = y - k / 6
        keep = abs(z - np.median(z)) < 1.5          # Ausreisser ueber Faktor 2,8 weg
        k, y = k[keep], y[keep]
        sl = []
        for _ in range(2000):
            j = rng.integers(0, len(k), len(k))
            if np.ptp(k[j]) > 3:
                sl.append(np.polyfit(k[j], y[j], 1)[0] * 6)
        b0 = 2 ** np.median(y - k / 6)
        print(f'{i:6}{s}  B leer {b0:5.0f}e-6  Steigung {np.polyfit(k, y, 1)[0] * 6:5.2f} '
              f'[{np.percentile(sl, 5):5.2f} {np.percentile(sl, 95):5.2f}]  Toene {len(k)} von {len(keep)}, '
              f'Streuung Faktor {2 ** np.std(y - k / 6):.2f}')
