"""36-4: Steife und Abklingen der Saiten - Iowa gezupft gegen Mansour 2016 (Cello), Pickering 1985 (Violine)."""
import csv
import math

import numpy as np

A = ('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/docs/modellierung/'
     'bogen-saite/proben/2026-12-26_S311_ziele_pizz.tsv')
OPEN = {'violin': dict(G=55, D=62, A=69, E=76), 'viola': dict(C=48, G=55, D=62, A=69),
        'cello': dict(C=36, G=43, D=50, A=57), 'bass': dict(E=28, A=33, D=38, G=43)}
MANSOUR = {'A': (220, 171, 1.85e-3, 3.26e-4, 22e-5, 11.4e-2, .12),
           'D': (146.8, 135.9, 3.31e-3, 2.48e-4, 23e-5, 12.5e-2, .11),
           'G': (98, 135.5, 7.4e-3, 1.88e-4, 20e-5, 13e-2, .04),
           'C': (65.4, 131.5, 16.14e-3, 6.2e-4, 12e-5, 4.7e-2, .07)}
MB = {'A': 39.5, 'D': 37.9, 'G': 28.7, 'C': 97.8}


def num(s):
    return float(s) if s not in ('', 'nan') else float('nan')


def rate(p, length, n):
    _, T, m, EI, eF, eB, eA = p
    k = n * math.pi / length
    w = k * math.sqrt((T + EI * k * k) / m)
    q = (T + EI * k * k) / (T * (eF + eA / w) + EI * eB * k * k)
    return w / 2 / q


rows = list(csv.DictReader(open(A, encoding='utf-8'), delimiter='\t'))
print('B auf die leere Saite umgerechnet (1e-6): Median [25 75], Zahl; Lagen 0..12, Fehler < 30 %')
print('r: Abklingrate der Amplitude 1/s, Teilton:20. Perzentil/Median')
for i, strings in OPEN.items():
    for s, o in strings.items():
        b = []
        rn = {n: [] for n in range(1, 13)}
        for r in rows:
            if r['instrument'] != i or r['saite'].upper() != s:
                continue
            k = int(r['midi']) - o
            if k < 0 or k > 12:
                continue
            B, e = num(r['b']), num(r['b_fehler'])
            if B > 0 and e < 0.3 * B:
                b.append(B / 2 ** (k / 6))
            for n in rn:
                t = num(r[f't_spaet{n}'])
                if 0.05 < t < 60 and num(r[f'h{n}']) > -45:
                    rn[n].append(6.908 / t)
        q = np.percentile(b, [25, 50, 75]) if b else [float('nan')] * 3
        out = ' '.join(f'{n}:{np.percentile(rn[n], 20):.1f}/{np.median(rn[n]):.1f}'
                       for n in (1, 2, 3, 5, 8, 10, 12) if len(rn[n]) > 4)
        extra = ''
        if i == 'cello':
            extra = f' | Mansour B {MB[s]} r ' + ' '.join(
                f'{n}:{rate(MANSOUR[s], .69, n):.2f}' for n in (1, 2, 3, 5, 8, 10, 12))
        print(f'{i:7}{s} B {q[1]:6.0f} [{q[0]:.0f} {q[2]:.0f}] n={len(b):3d}  {out}{extra}')

P = '''DomE 72.56 .383 0 -1 0 2 1 1 6
SupE2 84.01 .443 2 1 2 2 4 6 6
SupE1 73.76 .389 0 -1 0 2 1 4 4
CorE 72.25 .381 0 1 2 2 3 4 5
DomA 56.25 .666 1 3 5 6 5 10 10
JarA 56.07 .664 9 6 7 9 10 12 13
EudA 48.89 .579 0 -1 0 1 1 4 4
DomD 43.72 1.162 -2 1 -2 3 0 2 3
JarD 61.73 1.641 5 8 8 11 11 15 24
EudD 41.01 1.091 2 3 4 6 7 11 14
SupD 57.14 1.519 1 3 3 6 10 11 17
DomG 44.57 2.661 1 0 1 3 1 4 4
JarG 46.13 2.753 4 6 8 12 20 30 40
EudG 39.18 2.338 1 4 3 4 6 11 14
SupG 49.92 2.979 1 7 5 5 6 9 13'''
n = np.arange(2, 9)
x = 865.6 * (n * n - 1)
print('Pickering 1985: B (1e-6) kleinste Quadrate, Standardfehler; EI in 1e-5 N m2')
for line in P.splitlines():
    a = line.split()
    c = np.array([float(v) for v in a[3:]])
    B = (x @ c) / (x @ x)
    err = np.std(c - B * x, ddof=1) / math.sqrt(x @ x)
    T = float(a[1])
    print(f'{a[0]:6} B {B * 1e6:5.0f} +- {err * 1e6:3.0f}  EI {B * T * .329 ** 2 / math.pi ** 2 * 1e5:5.2f}')
for d, T in ((.264e-3, 84.01), (.249e-3, 73.76), (.259e-3, 72.25)):
    EI = 2.05e11 * math.pi * d ** 4 / 64
    print(f'Stahl massiv d {d}: EI {EI * 1e5:.2f}e-5, B {math.pi ** 2 * EI / T / .329 ** 2 * 1e6:.0f}e-6')
