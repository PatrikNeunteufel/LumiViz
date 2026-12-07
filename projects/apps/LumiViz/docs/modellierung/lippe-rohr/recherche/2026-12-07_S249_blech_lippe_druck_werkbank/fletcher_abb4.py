"""Vermisst Abb. 4 von Fletcher & Tarnopolsky 1999 (Scan) aus dem PPM-Ausschnitt (pdftoppm -r 220).

Aufruf: python fletcher_abb4.py <bild.ppm> [x,y ...]
1. Gitter: Spalten/Zeilen, in denen mehr als 45 % der Pixel dunkel sind (Achsen und Gitterlinien).
2. Je angegebener Naeherung x,y (Pixel): im Fenster 30 x 30 px die dunklen Pixel, die nicht auf einer Gitterlinie liegen;
   Mitte = Mittelpunkt des umschliessenden Rechtecks der groessten zusammenhaengenden Gruppe.
"""
import sys


def lies_ppm(pfad):
    with open(pfad, "rb") as f:
        daten = f.read()
    teile, pos = [], 0
    while len(teile) < 4:
        while daten[pos:pos + 1].isspace():
            pos += 1
        start = pos
        while not daten[pos:pos + 1].isspace():
            pos += 1
        teile.append(daten[start:pos])
    return int(teile[1]), int(teile[2]), daten[pos + 1:]


b, h, px = lies_ppm(sys.argv[1])


def dunkel(x, y):
    i = 3 * (y * b + x)
    return px[i] + px[i + 1] + px[i + 2] < 300


spalten = [x for x in range(b) if sum(dunkel(x, y) for y in range(h)) > 0.45 * h]
zeilen = [y for y in range(h) if sum(dunkel(x, y) for x in range(b)) > 0.45 * b]
print("Gitterspalten:", spalten)
print("Gitterzeilen:", zeilen)
gs, gz = set(spalten), set(zeilen)

for arg in sys.argv[2:]:
    x0, y0 = (int(v) for v in arg.split(","))
    pkt = {(x, y) for x in range(x0 - 15, x0 + 16) for y in range(y0 - 15, y0 + 16)
           if 0 <= x < b and 0 <= y < h and dunkel(x, y) and x not in gs and y not in gz}
    beste = []
    rest = set(pkt)
    while rest:
        s = rest.pop()
        grp, stapel = [s], [s]
        while stapel:
            cx, cy = stapel.pop()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (cx + dx, cy + dy)
                    if n in rest:
                        rest.discard(n)
                        grp.append(n)
                        stapel.append(n)
        if len(grp) > len(beste):
            beste = grp
    xs = [p[0] for p in beste]
    ys = [p[1] for p in beste]
    print("Naeherung %s: Mitte %.1f, %.1f  Rechteck %dx%d  Pixel %d" % (
        arg, (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, max(xs) - min(xs) + 1, max(ys) - min(ys) + 1, len(beste)))
