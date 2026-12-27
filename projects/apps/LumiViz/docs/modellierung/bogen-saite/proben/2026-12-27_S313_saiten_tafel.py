"""S313 (36-4): Tafel der 16 Saiten. Verluste vom Cello uebertragen (Mansour 2016 Tab. 2.1): die Guete ueber der
Teiltonnummer ist an den vier Cellosaiten fast gleich, also eta_F, eta_A / omega_1 und eta_B * B gleich halten."""
import math

import numpy as np

G = 9.80665
MAN = {'C': (65.4, 97.8e-6, 12e-5, 4.7e-2, .07), 'G': (98.0, 28.7e-6, 20e-5, 13e-2, .04),
       'D': (146.8, 37.9e-6, 23e-5, 12.5e-2, .11), 'A': (220.0, 39.5e-6, 22e-5, 11.4e-2, .12)}
print('Cello, starre Enden:  eta_F 1e-5   eta_A/w1 1e-5   eta_B*B 1e-6')
x = []
for s, (f, b, eF, eB, eA) in MAN.items():
    v = (eF * 1e5, eA / (2 * math.pi * f) * 1e5, eB * b * 1e6)
    x.append(v)
    print(f'  {s}  {v[0]:6.1f} {v[1]:12.1f} {v[2]:14.2f}')
mF, mA, mB = np.exp(np.mean(np.log(x), axis=0))
print(f'  geometrisches Mittel {mF:.1f} {mA:.1f} {mB:.2f}')

# Name, Laenge m, Taste, Zug N, B 1e-6, Quelle B
T = [('Violine G', .329, 55, 44.57, 79), ('Violine D', .329, 62, 43.72, 45), ('Violine A', .329, 69, 56.25, 211),
     ('Violine E', .329, 76, 72.56, 69),
     ('Viola C', .37, 48, 4.9 * G, 275), ('Viola G', .37, 55, 4.8 * G, 152), ('Viola D', .37, 62, 5.0 * G, 98),
     ('Viola A', .37, 69, 6.0 * G, 78),
     ('Cello C', .69, 36, 131.5, 97.8), ('Cello G', .69, 43, 135.5, 28.7), ('Cello D', .69, 50, 135.9, 37.9),
     ('Cello A', .69, 57, 171, 39.5),
     ('Kontrabass E', 1.06, 28, 33 * G, 324), ('Kontrabass A', 1.06, 33, 32 * G, 182),
     ('Kontrabass D', 1.06, 38, 31 * G, 174), ('Kontrabass G', 1.06, 43, 30.5 * G, 103)]
print('\nSaite          T N     m g/m   Z0 kg/s  B 1e-6  EI 1e-4   eta_F 1e-5  eta_B   eta_A   r1    r5    r10   T60(1) s')
for name, L, key, t, b in T:
    f = 440 * 2 ** ((key - 69) / 12)
    m = t / (2 * L * f) ** 2
    EI = b * 1e-6 * t * L * L / math.pi ** 2
    if name.startswith('Cello'):
        _, _, eF, eB, eA = MAN[name[-1]]
    else:
        eF, eA, eB = mF * 1e-5, mA * 1e-5 * 2 * math.pi * f, mB / b
    r = []
    for n in (1, 5, 10):
        w = 2 * math.pi * f * n * math.sqrt(1 + b * 1e-6 * n * n)
        r.append(w / 2 * ((eF + eA / w) + b * 1e-6 * n * n * eB) / (1 + b * 1e-6 * n * n))
    print(f'{name:13}{t:6.1f} {m * 1e3:7.2f} {math.sqrt(t * m):8.3f} {b:7.1f} {EI * 1e4:9.3f} {eF * 1e5:9.1f} '
          f'{eB:9.4f} {eA:7.3f} {r[0]:5.2f} {r[1]:5.2f} {r[2]:5.2f} {6.908 / r[0]:7.1f}')
