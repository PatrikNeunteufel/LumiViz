"""S252, LR18 a: Bohrung und gemessene Eingangsimpedanz der Smith-Watkins-B-Trompete (Kelly-Screamer-Mundstueck) aus
Harrison-Harsley 2018 (Dissertation Edinburgh), Abb. 4.15 und 4.16 (PDF S. 152 / 153, gedruckt 130 / 131), aus den
Vektordaten der Seiten.

Aufruf: trompete_sw.py <s152.svg> <s153.svg>
        (pdftocairo -svg -f 152 -l 152 HarrisonHarsley_2018_…pdf s152.svg; ebenso 153)

Rahmen aus den Teilstrichen (Seitenkoordinaten):
  Abb. 4.15: x 138,789 = 0 m, 515,308 = 1,4 m; y 647,840 = 0 m, 608,313 = 0,03 m (Achse „Radius (m)“).
  Abb. 4.16: x 138,789 = 0 Hz, 515,308 = 2000 Hz; y 556,121 = 1e5 Ohm, 407,715 = 1e9 Ohm (logarithmisch; „Input Impedance (Ω)“).
Kurven der Abb. 4.16: schwarz gemessen (J. Chick), blau Simulation mit RLC-Abschluss, rot eingebettetes 3D-System.
"""
import math
import re
import sys

zahl = r"[-+]?[0-9]*\.?[0-9]+(?:e[-+]?[0-9]+)?"


def pfade(datei):
    text = open(datei, encoding="utf-8").read()
    koerper = re.sub(r"<defs>.*?</defs>", "", text, flags=re.S)
    for m in re.finditer(r"<path[^>]*>", koerper):
        tag = m.group(0)
        d = re.search(r' d="([^"]*)"', tag)
        st = re.search(r'stroke="([^"]*)"', tag)
        if not d or not st:
            continue
        t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
        a, b, c, dd, e, f = (1, 0, 0, 1, 0, 0)
        if t:
            a, b, c, dd, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
        p = [(a * float(x) + c * float(y) + e, b * float(x) + dd * float(y) + f) for _, x, y in re.findall(rf"([ML])\s*({zahl})\s+({zahl})", d.group(1))]
        yield st.group(1), p


# --- Abb. 4.15: Bohrung ---
bohrung = None
for farbe, p in pfade(sys.argv[1]):
    if farbe == "rgb(0%, 0%, 0%)" and len(p) > 40 and min(q[1] for q in p) > 560.0:
        bohrung = p
        break
print(f"# Abb. 4.15: Bohrung, {len(bohrung)} Punkte; x m, Radius mm")
punkte = [((x - 138.789) / (515.308 - 138.789) * 1.4, (647.840 - y) / (647.840 - 608.313) * 0.03) for x, y in bohrung]
for x, r in punkte:
    print(f"  {x:8.5f}  {1e3 * r:7.3f}")

# --- Abb. 4.16: Impedanz ---
for name, farbe in (("gemessen (schwarz)", "rgb(0%, 0%, 0%)"), ("Simulation RLC-Abschluss (blau)", "rgb(0%, 44.700623%, 74.021912%)"),
                    ("Simulation eingebettet (rot)", "rgb(100%, 0%, 0%)")):
    k = []
    for f, p in pfade(sys.argv[2]):
        if f == farbe and len(p) > 500:
            k = [((x - 138.789) / (515.308 - 138.789) * 2000.0, 10.0 ** (5.0 + (556.121 - y) / (556.121 - 407.715) * 4.0)) for x, y in p]
    k.sort()
    print(f"\n# Abb. 4.16: {name}: {len(k)} Punkte, Abstand im Mittel {(k[-1][0] - k[0][0]) / len(k):.2f} Hz")
    print("#  n     Hz    MOhm   gg. n * 116,54 Hz Cent")
    n = 0
    letzte = -1e9
    for i in range(3, len(k) - 3):
        if not (k[i][1] >= max(q[1] for q in k[i - 3:i + 4])) or k[i][0] < letzte + 30.0:
            continue
        links = min((q[1] for q in k if k[i][0] - 40.0 < q[0] < k[i][0]), default=k[i][1])
        rechts = min((q[1] for q in k if k[i][0] < q[0] < k[i][0] + 40.0), default=k[i][1])
        if k[i][1] < 1.08 * max(links, rechts) or k[i][0] < 40.0:
            continue
        # Scheitel der Parabel durch drei Punkte in ln|Z|
        (x0, y0), (x1, y1), (x2, y2) = [(q[0], math.log(q[1])) for q in k[i - 1:i + 2]]
        nenner = (x0 - x1) * (x0 - x2) * (x1 - x2)
        a = (x2 * (y1 - y0) + x1 * (y0 - y2) + x0 * (y2 - y1)) / nenner
        b = (x2 * x2 * (y0 - y1) + x1 * x1 * (y2 - y0) + x0 * x0 * (y1 - y2)) / nenner
        hz = -b / (2.0 * a) if a < 0.0 else x1
        n += 1
        letzte = k[i][0]
        print(f"  {n:2d}  {hz:7.1f}  {k[i][1] / 1e6:6.1f}   {1200.0 * math.log2(hz / (n * 116.54)):+6.0f}")
