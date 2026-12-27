"""36-4: Verlustwerte nach Valette fuer Violine, Viola, Kontrabass; Gegenprobe des Verfahrens am Cello.

Verfahren: eta_F und eta_A vom Cello (Mansour 2016, starre Enden), eta_B an den Raten der Teiltoene ab n = 5
(dort traegt die Saite, nicht der Koerper). Raten: Percival 2013 Tab. 3.5 (r5, r10) bzw. Iowa gezupft (n = 5, 8, 10).
"""
import csv
import math

import numpy as np

A = ('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/docs/modellierung/'
     'bogen-saite/proben/2026-12-26_S311_ziele_pizz.tsv')
G = 9.80665


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


# Name: (Laenge m, Taste, Zug N, B 1e-6, Herkunft des B)
S = {
    'Violine G Dominant': (.329, 55, 44.57, 79), 'Violine D Dominant': (.329, 62, 43.72, 45),
    'Violine A Dominant': (.329, 69, 56.25, 211), 'Violine E Dominant': (.329, 76, 72.56, 69),
    'Viola C Dominant': (.37, 48, 4.9 * G, 275), 'Viola G Dominant': (.37, 55, 4.8 * G, 152),
    'Viola D Dominant': (.37, 62, 5.0 * G, 98), 'Viola A Dominant': (.37, 69, 6.0 * G, 78),
    'Cello C Mansour': (.69, 36, 131.5, 97.8), 'Cello G Mansour': (.69, 43, 135.5, 28.7),
    'Cello D Mansour': (.69, 50, 135.9, 37.9), 'Cello A Mansour': (.69, 57, 171, 39.5),
    'Bass E Spirocore': (1.06, 28, 33 * G, 288), 'Bass A Spirocore': (1.06, 33, 32 * G, 207),
    'Bass D Spirocore': (1.06, 38, 31 * G, 178), 'Bass G Spirocore': (1.06, 43, 30.5 * G, 103)}
MAN = {'C': (12e-5, 4.7e-2, .07), 'G': (20e-5, 13e-2, .04), 'D': (23e-5, 12.5e-2, .11), 'A': (22e-5, 11.4e-2, .12)}
# Percival Tab. 3.5: r1 r2 r3 r4 r5 r10
PER = {
    'Violine E': [(3.0, 3.1, 7.4, 5.9, 6.1, 11.4), (2.9, 3.9, 7.8, 6.1, 8.6, 15.3), (2.9, 2.2, 6.7, 7.3, 6.0, 9.5),
                  (3.7, 4.3, 5.9, 6.4, 7.9, 12.6), (2.8, 2.6, 6.6, 4.1, 7.7, 11.7)],
    'Violine A': [(2.5, 4.5, 6.1, 7.5, 11.2, 29.3), (1.7, 4.8, 5.5, 8.6, 11.0, 30.0), (1.7, 3.8, 3.8, 6.1, 8.6, 25.2),
                  (2.5, 4.7, 5.0, 6.8, 8.1, 32.1), (2.1, 4.8, 4.8, 8.0, 10.5, 38.5)],
    'Violine D': [(1.7, 3.6, 6.1, 8.2, 10.3, 28.7), (1.2, 4.1, 3.5, 8.5, 8.8, 26.9), (1.5, 3.4, 3.9, 4.6, 8.5, 28.3),
                  (1.3, 1.8, 4.1, 4.1, 7.9, 18.3), (1.0, 2.1, 3.6, 4.5, 9.1, 45.6)],
    'Violine G': [(.7, 2.0, 2.0, 4.1, 6.4, 20.1), (.6, 1.0, 2.8, 3.6, 4.3, 20.0), (1.0, 2.5, 3.0, 4.8, 5.4, 24.9),
                  (.4, 2.1, 1.9, 2.5, 3.5, 9.1), (.6, 1.5, 1.6, 3.8, 5.8, 22.1)],
    'Viola A': [(2.9, 3.1, 6.1, 8.3, 7.2, 21.6), (2.3, 2.3, 5.3, 4.7, 5.4, 15.7)],
    'Viola D': [(1.3, 4.2, 2.9, 4.5, 6.0, 17.5), (.9, 2.9, 5.1, 4.5, 6.7, 12.1)],
    'Viola G': [(1.4, 1.1, 3.3, 3.2, 3.9, 18.2), (.9, .7, 1.4, 1.7, 3.2, 10.4)],
    'Viola C': [(.6, 1.8, 3.4, 4.2, 6.3, 11.5), (.6, 2.1, 1.3, 3.1, 3.5, 8.1)],
    'Cello A': [(2.5, 2.5, 4.7, 4.0, 6.8, 15.7), (1.6, 3.3, 2.8, 2.9, 3.1, 6.7), (1.7, 2.4, 3.5, 3.9, 3.9, 8.3)],
    'Cello D': [(.8, 1.8, 3.8, 4.1, 4.9, 17.8), (1.3, 2.9, 4.2, 5.0, 7.7, 17.6), (1.8, 1.5, 3.4, 2.4, 2.9, 10.2)],
    'Cello G': [(.3, 1.1, 1.5, 2.0, 1.3, 6.6), (.6, 2.4, 1.2, 1.8, 2.6, 7.6), (.5, 2.1, 1.4, 2.2, 2.8, 7.5)],
    'Cello C': [(.4, 2.2, 2.8, 2.7, 4.0, 15.3), (.4, 1.3, 1.6, 2.7, 3.3, 16.2), (.4, 1.4, 1.3, 2.1, 3.1, 11.3)]}
NP = (1, 2, 3, 4, 5, 10)

rows = list(csv.DictReader(open(A, encoding='utf-8'), delimiter='\t'))


def num(s):
    return float(s) if s not in ('', 'nan') else float('nan')


def iowa(inst, s, o, quant):
    """Raten je Teilton, Lagen 0..5; nur Toene mit Pegel des Teiltons ueber -45 dB."""
    res = {}
    for n in range(1, 13):
        v = []
        for r in rows:
            if r['instrument'] == inst and r['saite'].upper() == s and 0 <= int(r['midi']) - o <= 5:
                t = num(r[f't_spaet{n}'])
                if .05 < t < 60 and num(r[f'h{n}']) > -45:
                    v.append(6.908 / t)
        if len(v) >= 5:
            res[n] = float(np.percentile(v, quant))
    return res


def rate(T, m, EI, L, eta, n):
    eF, eB, eA = eta
    k = n * math.pi / L
    w = k * math.sqrt((T + EI * k * k) / m)
    return w / 2 * (T * (eF + eA / w) + EI * eB * k * k) / (T + EI * k * k)


print('Saite                T N    m g/m  Z0    EI 1e-4  eta_B    r1    r2    r3    r5    r8    r10   r20   | gemessen (Median / kleinste)')
for name, (L, key, T, b) in S.items():
    inst, s, _ = name.split()
    f1 = hz(key)
    m = T / (2 * L * f1) ** 2
    EI = b * 1e-6 * T * L * L / math.pi ** 2
    eF, eBm, eA = MAN[s] if s in MAN and inst != 'Violine' else (22e-5, 11.4e-2, .12)
    if inst == 'Bass':
        eF, eBm, eA = 20e-5, 0, .06
    if inst == 'Viola':
        eF, eA = 22e-5, .12
    if inst == 'Bass':
        lo, md = iowa('bass', s, key, 20), iowa('bass', s, key, 50)
        ziel = {n: lo[n] for n in (5, 6, 7, 8, 9, 10, 11, 12) if n in lo}
    else:
        p = np.array(PER[f'{inst} {s}'])
        md = dict(zip(NP, np.median(p, axis=0)))
        lo = dict(zip(NP, p.min(axis=0)))
        ziel = {5: md[5], 10: md[10]}
    # eta_B: kleinste Quadrate im Logarithmus
    grid = np.geomspace(1e-3, 10, 4000)
    err = [sum(math.log(rate(T, m, EI, L, (eF, g, eA), n) / z) ** 2 for n, z in ziel.items()) for g in grid]
    eB = float(grid[int(np.argmin(err))])
    r = [rate(T, m, EI, L, (eF, eB, eA), n) for n in (1, 2, 3, 5, 8, 10, 20)]
    g = ' '.join(f'{n}:{md[n]:.1f}/{lo[n]:.1f}' for n in sorted(md) if n in lo)
    print(f'{name:20}{T:6.1f} {m * 1e3:6.2f} {math.sqrt(T * m):5.3f} {EI * 1e4:8.3f} {eB:7.3f} '
          + ' '.join(f'{v:5.2f}' for v in r) + f'  | {g}')
    if inst == 'Cello':
        q = [rate(T, m, EI, L, MAN[s], n) for n in (1, 2, 3, 5, 8, 10, 20)]
        print(f'{"  Mansour selbst":20}{"":28}{MAN[s][1]:7.3f} ' + ' '.join(f'{v:5.2f}' for v in q))
