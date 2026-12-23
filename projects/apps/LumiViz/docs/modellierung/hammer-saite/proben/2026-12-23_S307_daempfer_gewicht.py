"""31i-3 (FW3 a): Gewicht des Daempfers je Teilton, gegen Lehtonen u. a. 2009.
Zaeher Widerstand gleichmaessig ueber den Filz [a, b] (Anteile der Laenge): sigma_k = sigma_D * w_k / w_bezug,
w_k = Mittel von sin^2(k pi x) ueber [a, b]. Pegel = Summe der Energien. Zeiten als Ausgleichsgerade (60 dB)."""
import math

LAGE = {'C1': (192 / 1573, 290 / 1573), 'G2': (0.126, 0.200), 'G3': (0.129, 0.210)}
HAMMER = 0.12


def gewicht(n, a, b):
    return 0.5 - (math.sin(2 * n * math.pi * b) - math.sin(2 * n * math.pi * a)) / (4 * n * math.pi * (b - a))


def gerade(energien, raten, von, bis):
    ts = [von + (bis - von) * i / 60 for i in range(61)]
    ls = [10 * math.log10(sum(e * math.exp(-2 * r * t) for e, r in zip(energien, raten)) + 1e-30) for t in ts]
    mt, ml = sum(ts) / 61, sum(ls) / 61
    st = sum((t - mt) * (l - ml) for t, l in zip(ts, ls)) / sum((t - mt) ** 2 for t in ts)
    return -60 / st


def main():
    ziel = {'G3': (0.32, 0.38), 'G2': (0.70, 0.60)}
    for ton, (fr, sp) in ziel.items():
        a, b = LAGE[ton]
        for abfall in (1.0, 2.0, 4.0):  # dB je Teilton, um den die Kraft am Steg mit k faellt
            n = 24
            w = [gewicht(k, a, b) for k in range(1, n + 1)]
            e = [math.sin(k * math.pi * HAMMER) ** 2 * 10 ** (-abfall * k / 10) for k in range(1, n + 1)]
            # Bezug so, dass die Zeit danach (0,2 ... 0,5 s) die gemessene ist
            lo, hi = 0.01, 2.0
            for _ in range(60):
                m = math.sqrt(lo * hi)
                r = [math.log(1000) / sp * x / m for x in w]
                if gerade(e, r, 0.2, 0.5) > sp:
                    hi = m
                else:
                    lo = m
            r = [math.log(1000) / sp * x / m for x in w]
            print(f'{ton} Abfall {abfall}: Bezug {m:.3f} (w1 {w[0]:.3f}, kleinstes {min(w[:12]):.3f}), '
                  f'Beruehrung {gerade(e, r, 0.02, 0.18):.2f} s gegen {fr}, danach {gerade(e, r, 0.2, 0.5):.2f} gegen {sp}')
        gleich = [math.log(1000) / sp] * n
        print(f'{ton} gleich fuer alle: Beruehrung {gerade(e, gleich, 0.02, 0.18):.2f} s gegen {fr}')
    a, b = LAGE['C1']
    print('C1 Zeit je Teilton gegen Teilton 8:', [round(gewicht(8, a, b) / gewicht(k, a, b), 2) for k in range(1, 13)])


main()
