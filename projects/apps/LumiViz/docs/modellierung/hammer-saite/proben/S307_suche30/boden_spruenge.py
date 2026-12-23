"""S307: woher die Lautheitsspruenge des Fluegels kommen. Je Taste die Leistung der ersten Teiltoene durch den Boden
(Moden der Koerperdatei), einmal an den zwei Hoerorten, einmal als Bewegung der Platte (alle Moden mit gleicher Abstrahlung)."""
import csv, json, math, statistics as st, sys
import numpy as np
B = json.load(open('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop/instrument_bodies/steinway_d.lvinstbody', encoding='utf-8'))
M = B['modes']
f = np.array([m['f'] for m in M]); eta = np.array([m['eta'] for m in M])
br = np.array([m['bridge'] for m in M]); P = B['bridgePoints']
rad = np.array([[complex(*r) for r in m['radiation']] for m in M])
mittel = np.sqrt((np.abs(rad) ** 2).mean())
lufs = {}
for z in open(sys.argv[1]):
    n, m, *w = z.split('|')
    if n == 'heute': lufs[int(m)] = float(w[4])


def k_gewicht(x):  # K-Bewertung genaehert: Hochpass 38 Hz, Anhebung 4 dB ab 1,7 kHz
    return (x ** 2 / (x ** 2 + 38 ** 2)) ** 2 * (1 + 1.5 * x ** 2 / (x ** 2 + 1700 ** 2))


def pegel(taste, art, breiter=1.0):
    f0 = 440 * 2 ** ((taste - 69) / 12); s = 0
    for k in range(1, 40):
        x = f0 * k * math.sqrt(1 + 3e-4 * k * k)
        if x > 5000: break
        h = br[:, P.index(taste)] * x * x / (f ** 2 - x ** 2 + 1j * eta * breiter * f * x)
        a = 10 ** (-(1.5 * k) / 20)
        if art == 'orte': e = (np.abs((h[:, None] * rad).sum(0)) ** 2).sum()
        else: e = 2 * (np.abs(h) ** 2).sum() * mittel ** 2  # viele Orte: die Moden mitteln sich als Leistung
        s += a * a * e * k_gewicht(x)
    return 10 * math.log10(s)


def spruenge(v):
    r = sorted((abs(v[m] - (v[m - 1] + v[m + 1]) / 2), m) for m in range(25, 96))
    return 'Median %.1f | 90 %% %.1f | groesster %.1f (%s)' % (st.median(x for x, _ in r), r[int(.9 * 70)][0], r[-1][0], ', '.join(str(m) for _, m in r[-4:][::-1]))


T = range(24, 97)
print('Kern           ', spruenge(lufs))
for name, art, b in (('zwei Hoerorte  ', 'orte', 1), ('viele Orte     ', 'viele', 1), ('zwei, Daempfung x2', 'orte', 2), ('viele, Daempfung x2', 'viele', 2)):
    v = {t: pegel(t, art, b) for t in T}
    print(name, spruenge(v), '| Korrelation mit dem Kern %.2f' % np.corrcoef([v[t] for t in T], [lufs[t] for t in T])[0, 1])
