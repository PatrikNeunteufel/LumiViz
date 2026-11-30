"""Zeichnung A.2 (Le Carrou 2006, PDF 158) als PGM (pdftoppm -gray, 200 dpi) lesen; dunkle Laeufe je Zeile / Spalte.

Aufruf: python ausschnitt.py <pgm> z <zeile> [<zeile> ...]   -> x-Laeufe dunkler Pixel (Grauwert < 128) je Zeile
        python ausschnitt.py <pgm> s <spalte> [<spalte> ...] -> y-Laeufe je Spalte
"""
import sys


def lies_pgm(pfad):
    with open(pfad, "rb") as f:
        daten = f.read()
    teile, pos = [], 0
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
    assert teile[0] == b"P5", teile[0]
    b, h = int(teile[1]), int(teile[2])
    return b, h, daten[pos:pos + b * h]


def laeufe(werte):
    out, start = [], None
    for i, v in enumerate(werte):
        if v < 128 and start is None:
            start = i
        if v >= 128 and start is not None:
            out.append((start, i - 1))
            start = None
    if start is not None:
        out.append((start, len(werte) - 1))
    return out


if __name__ == "__main__":
    b, h, px = lies_pgm(sys.argv[1])
    print("Bild", b, "x", h)
    art = sys.argv[2]
    for a in map(int, sys.argv[3:]):
        if art == "z":
            print("Zeile", a, laeufe(px[a * b:(a + 1) * b]))
        else:
            print("Spalte", a, laeufe([px[y * b + a] for y in range(h)]))
