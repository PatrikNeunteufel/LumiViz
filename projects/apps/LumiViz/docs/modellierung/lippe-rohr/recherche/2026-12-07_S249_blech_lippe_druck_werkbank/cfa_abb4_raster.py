"""Vermisst Abb. 4 von Gilbert, Leblanc, Vergez 2018 aus einem Rasterbild (PPM, P6) von pdftoppm.

Aufruf: python cfa_abb4_raster.py <bild.ppm>
Achsen: der schwarze Rahmen der Abbildung (MATLAB-Achsen: links 0 Hz, rechts 500 Hz, unten 0 Pa, oben 6000 Pa).
Marker: zusammenhaengende Gruppen blauer bzw. gruener Pixel; Mitte = Mitte des umschliessenden Rechtecks.
"""
import sys


def lies_ppm(pfad):
    with open(pfad, "rb") as f:
        daten = f.read()
    teile = []
    pos = 0
    while len(teile) < 4:
        while daten[pos:pos + 1].isspace():
            pos += 1
        if daten[pos:pos + 1] == b"#":
            while daten[pos:pos + 1] != b"\n":
                pos += 1
            continue
        start = pos
        while not daten[pos:pos + 1].isspace():
            pos += 1
        teile.append(daten[start:pos])
    pos += 1
    assert teile[0] == b"P6"
    b, h = int(teile[1]), int(teile[2])
    return b, h, daten[pos:]


b, h, px = lies_ppm(sys.argv[1])


def farbe(x, y):
    i = 3 * (y * b + x)
    return px[i], px[i + 1], px[i + 2]


def schwarz(c):
    return c[0] < 60 and c[1] < 60 and c[2] < 60


# Rahmen: Spalten/Zeilen mit langen schwarzen Strecken
spalten = [x for x in range(b) if sum(1 for y in range(h) if schwarz(farbe(x, y))) > 0.6 * h]
zeilen = [y for y in range(h) if sum(1 for x in range(b) if schwarz(farbe(x, y))) > 0.6 * b]
print("Rahmen-Spalten:", spalten)
print("Rahmen-Zeilen:", zeilen)
x0 = (spalten[0] + spalten[1]) / 2 if len(spalten) > 1 and spalten[1] - spalten[0] < 4 else spalten[0]
x1 = spalten[-1]
y_oben = zeilen[0]
y_unten = zeilen[-1]
# Linienmitte bei mehrpixeligen Linien
def mitte(liste, wert):
    grp = [v for v in liste if abs(v - wert) < 5]
    return sum(grp) / len(grp)
x0, x1 = mitte(spalten, spalten[0]), mitte(spalten, spalten[-1])
y_oben, y_unten = mitte(zeilen, zeilen[0]), mitte(zeilen, zeilen[-1])
print("Achsen px: x0=%.2f x1=%.2f oben=%.2f unten=%.2f" % (x0, x1, y_oben, y_unten))


def klasse(c):
    r, g, bl = c
    if bl > 150 and r < 120 and g < 120:
        return "blau"
    if g > 150 and r < 120 and bl < 120:
        return "gruen"
    return None


gesehen = set()
gruppen = []
for y in range(h):
    for x in range(b):
        if (x, y) in gesehen:
            continue
        k = klasse(farbe(x, y))
        if k is None:
            continue
        stapel = [(x, y)]
        gesehen.add((x, y))
        pkt = []
        while stapel:
            cx, cy = stapel.pop()
            pkt.append((cx, cy))
            for dx in (-2, -1, 0, 1, 2):
                for dy in (-2, -1, 0, 1, 2):
                    nx, ny = cx + dx, cy + dy
                    if 0 <= nx < b and 0 <= ny < h and (nx, ny) not in gesehen and klasse(farbe(nx, ny)) == k:
                        gesehen.add((nx, ny))
                        stapel.append((nx, ny))
        xs = [p[0] for p in pkt]
        ys = [p[1] for p in pkt]
        gruppen.append((k, min(xs), max(xs), min(ys), max(ys)))

# Ein Kreis zerfaellt beim Kantenglaetten in Bruchstuecke: Bruchstuecke derselben Farbe, die naeher
# als 30 px beieinander liegen, zu einem Kreis zusammenfassen; Mitte = Mitte des gemeinsamen Rechtecks.
kreise = []
for k, xa, xb, ya, yb in gruppen:
    for c in kreise:
        if c[0] == k and xa < c[2] + 30 and xb > c[1] - 30 and ya < c[4] + 30 and yb > c[3] - 30:
            c[1], c[2], c[3], c[4] = min(c[1], xa), max(c[2], xb), min(c[3], ya), max(c[4], yb)
            break
    else:
        kreise.append([k, xa, xb, ya, yb])
gruppen = [(c[0], (c[1] + c[2]) / 2, (c[3] + c[4]) / 2, c[2] - c[1], c[4] - c[3]) for c in kreise]

print("Kreise (Farbe, Freq Hz, Druck Pa, Breite px, Hoehe px):")
for k, cx, cy, br, ho in sorted(gruppen, key=lambda g: (g[0], g[1])):
    f = (cx - x0) / (x1 - x0) * 500.0
    p = (y_unten - cy) / (y_unten - y_oben) * 6000.0
    print("  %-5s %7.1f %7.0f %5d %5d" % (k, f, p, br, ho))
