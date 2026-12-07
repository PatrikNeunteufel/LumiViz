"""Liest aus einer pdftocairo-SVG-Seite Pfade einer Farbe mit ihrer Lage auf der Seite.

Aufruf: svg_punkte.py <seite.svg> <farbanfang, z. B. "rgb(83."> [fill|stroke]
Gibt je Pfad den ersten Punkt (M) und die Ausdehnung in Seitenkoordinaten aus.
"""
import re
import sys

text = open(sys.argv[1], encoding="utf-8").read()
farbe = sys.argv[2]
art = sys.argv[3] if len(sys.argv) > 3 else "fill"

zahl = r"[-+]?[0-9]*\.?[0-9]+(?:e[-+]?[0-9]+)?"
for m in re.finditer(r"<path[^>]*>", text):
    tag = m.group(0)
    if f'{art}="{farbe}' not in tag:
        continue
    d = re.search(r' d="([^"]*)"', tag)
    t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
    if not d:
        continue
    werte = [float(x) for x in re.findall(zahl, d.group(1))]
    xs, ys = werte[0::2], werte[1::2]
    a, b, c, dd, e, f = (1, 0, 0, 1, 0, 0)
    if t:
        a, b, c, dd, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
    px = [a * x + c * y + e for x, y in zip(xs, ys)]
    py = [b * x + dd * y + f for x, y in zip(xs, ys)]
    print(f"x {min(px):8.3f} .. {max(px):8.3f}   y {min(py):8.3f} .. {max(py):8.3f}   n={len(xs)}")
