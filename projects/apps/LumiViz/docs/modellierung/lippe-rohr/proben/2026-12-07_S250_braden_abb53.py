"""S250: das Profil von Mundstueck und Mundrohr aus Braden 2006 Abb. 5.3 (PDF S. 88, gedruckt 71), aus den Vektordaten.

Aufruf: braden_abb53.py <seite.svg> [liste|profil]
  seite.svg: pdftocairo -svg -f 88 -l 88 Braden_2006_…pdf seite.svg
  liste:  jeder gezeichnete Pfad mit Punktzahl und Ausdehnung (zum Finden von Kurve und Achsen)
  profil <x0> <x1> <y0> <y1> [von bis]: die Kurve in cm (Rahmen in Seitenkoordinaten: x bei 0 und 275 cm, y bei 0 und
          11 cm), von … bis cm (Vorgabe 0 … 32)

Der Rahmen ist der Pfad mit den Achsen; die Teilstriche bei x = 0, 50, …, 250 und y = 0, 1, …, 11 pruefen die Skala.
"""
import re
import sys

text = open(sys.argv[1], encoding="utf-8").read()
modus = sys.argv[2] if len(sys.argv) > 2 else "liste"
zahl = r"[-+]?[0-9]*\.?[0-9]+(?:e[-+]?[0-9]+)?"


def pfade():
    """Alle Pfade ausserhalb von <defs> (dort liegen die Glyphen) mit Seitenkoordinaten."""
    koerper = re.sub(r"<defs>.*?</defs>", "", text, flags=re.S)
    for m in re.finditer(r"<path[^>]*>", koerper):
        tag = m.group(0)
        d = re.search(r' d="([^"]*)"', tag)
        if not d:
            continue
        t = re.search(r'transform="matrix\(([^)]*)\)"', tag)
        a, b, c, dd, e, f = (1, 0, 0, 1, 0, 0)
        if t:
            a, b, c, dd, e, f = [float(x) for x in re.split(r"[ ,]+", t.group(1).strip())]
        # nur M / L (Kurven der Abbildung sind Polygonzuege)
        punkte = []
        for bef, x, y in re.findall(rf"([ML])\s*({zahl})\s+({zahl})", d.group(1)):
            x, y = float(x), float(y)
            punkte.append((bef, a * x + c * y + e, b * x + dd * y + f))
        if punkte:
            yield tag, punkte


alle = list(pfade())
if modus == "liste":
    for tag, p in alle:
        xs = [q[1] for q in p]
        ys = [q[2] for q in p]
        farbe = re.search(r'stroke="([^"]*)"', tag)
        print(f"n={len(p):5d}  x {min(xs):8.3f} .. {max(xs):8.3f}   y {min(ys):8.3f} .. {max(ys):8.3f}  {farbe.group(1) if farbe else '-'}")
    sys.exit(0)

# die Kurve: der Pfad mit den meisten Punkten
tag, kurve = max(alle, key=lambda tp: len(tp[1]))
x0, x1, y0, y1 = [float(v) for v in sys.argv[3:7]]  # Rahmen in Seitenkoordinaten: x bei 0 und 275 cm, y bei 0 und 11 cm
print(f"# Kurve mit {len(kurve)} Punkten; Rahmen x {x0} .. {x1}, y {y0} .. {y1}")
von = float(sys.argv[7]) if len(sys.argv) > 7 else 0.0
bis = float(sys.argv[8]) if len(sys.argv) > 8 else 32.0
print("# x cm   r cm")
for _, px, py in kurve:
    x = (px - x0) / (x1 - x0) * 275.0
    r = (py - y0) / (y1 - y0) * 11.0
    if von <= x <= bis:
        print(f"{x:7.3f}  {r:6.4f}")
