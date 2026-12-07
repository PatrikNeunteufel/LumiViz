"""S250: die gemessene Eingangsimpedanz der Conn 88H aus Braden 2006 Abb. 8.3 (PDF S. 115, gedruckt 98), schwarze Kurve,
aus den Vektordaten; dazu die Spitzen der gerechneten Kurve (rot, 11 Moden).

Aufruf: braden_abb83.py <seite.svg>     (pdftocairo -svg -f 115 -l 115 Braden_2006_…pdf seite.svg)

Rahmen (Seitenkoordinaten, aus den Teilstrichen): x 127,355 = 0 Hz, 531,402 = 1000 Hz; y 292,930 = 0, 106,270 = 5·10⁴ kΩ
(= 50 MΩ). Die Abb. 8.4 darunter (EFP gemessen, F = 58,3 Hz) ist aus den Kreuzen von Hand umgerechnet, siehe Bericht.
"""
import re
import sys

text = open(sys.argv[1], encoding="utf-8").read()
zahl = r"[-+]?[0-9]*\.?[0-9]+(?:e[-+]?[0-9]+)?"
X0, X1, Y0, Y1 = 127.355, 531.402, 292.930, 106.270


def kurve(farbe):
    koerper = re.sub(r"<defs>.*?</defs>", "", text, flags=re.S)
    punkte = []
    for m in re.finditer(r"<path[^>]*>", koerper):
        tag = m.group(0)
        if f'stroke="{farbe}"' not in tag:
            continue
        d = re.search(r' d="([^"]*)"', tag)
        t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
        a, b, c, dd, e, f = (1, 0, 0, 1, 0, 0)
        if t:
            a, b, c, dd, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
        p = [(a * float(x) + c * float(y) + e, b * float(x) + dd * float(y) + f) for _, x, y in re.findall(rf"([ML])\s*({zahl})\s+({zahl})", d.group(1))]
        if len(p) < 50 or max(q[1] for q in p) > 300.0:  # nur die Kurven der oberen Abbildung
            continue
        punkte += p
    punkte.sort()
    return [((x - X0) / (X1 - X0) * 1000.0, (y - Y0) / (Y1 - Y0) * 50.0) for x, y in punkte]


for name, farbe in (("gemessen (schwarz)", "rgb(0%, 0%, 0%)"), ("gerechnet, 11 Moden (rot)", "rgb(100%, 0%, 0%)")):
    k = kurve(farbe)
    print(f"# {name}: {len(k)} Punkte, Abstand im Mittel {(k[-1][0] - k[0][0]) / len(k):.2f} Hz")
    print("#  n   Hz    MOhm   gg. n*58,3 Hz Cent")
    n = 0
    for i in range(2, len(k) - 2):
        if k[i][1] > k[i - 1][1] and k[i][1] >= k[i + 1][1] and k[i][1] > k[i - 2][1] and k[i][1] >= k[i + 2][1] and k[i][1] > 2.0:
            # nur ausgepraegte Spitzen: 15 % ueber dem tiefsten Punkt 12 Hz links und rechts
            links = min(q[1] for q in k if k[i][0] - 14.0 < q[0] < k[i][0])
            rechts = min(q[1] for q in k if k[i][0] < q[0] < k[i][0] + 14.0)
            if k[i][1] < 1.15 * max(links, rechts):
                continue
            n += 1
            import math

            print(f"  {n:2d}  {k[i][0]:6.1f}  {k[i][1]:5.1f}   {1200.0 * math.log2(k[i][0] / (n * 58.3)):+6.0f}")
