"""31i-1: Spruenge von Taste zu Taste. Je Groesse der Abstand einer Taste vom Mittel ihrer Nachbarn (dB; Zeiten als Faktor).
Schritt 1: chromatisch, nur Modell. Schritt 3: wie Salamander aufgenommen ist, alle drei vergleichbar."""
import math, statistics as st, sys
d = {}
for z in open(sys.argv[1], encoding='utf-8'):
    n, m, *w = z.strip().split('|')
    d.setdefault(n, {})[int(m)] = [float(x) for x in w]
G = [('Pegel dB', 0), ('Lautheit LU', 4), ('Zeit bis -20 dB', 1), ('Zeit bis -30 dB', 2), ('Zeit bis -40 dB', 3)]
for schritt, wer in ((1, ('heute', 'suche')), (3, ('salamander', 'heute', 'suche'))):
    print('\nSchritt', schritt, 'Halbton/Halbtoene: Median | 90 % | groesster (Taste)')
    for g, i in G:
        for n in wer:
            f = (lambda x: x) if i in (0, 4) else (lambda x: math.log(x) if x > 0 else None)
            r = []
            for m in range(24, 97, schritt):
                a = [f(d[n][k][i]) if k in d[n] else None for k in (m - schritt, m, m + schritt)]
                if None not in a: r.append((abs(a[1] - (a[0] + a[2]) / 2), m))
            r.sort()
            t = (lambda x: '%.2f' % x) if i in (0, 4) else (lambda x: 'x%.2f' % math.exp(x))
            print('  %-16s %-10s n=%2d %s | %s | %s (%s)' % (g, n, len(r), t(st.median(x for x, _ in r)), t(r[int(.9 * (len(r) - 1))][0]), t(r[-1][0]), ', '.join(str(m) for _, m in r[-4:][::-1])))
