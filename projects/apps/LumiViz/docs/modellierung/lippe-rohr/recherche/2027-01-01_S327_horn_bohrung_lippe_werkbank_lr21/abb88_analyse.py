"""Schritt 1 der Neu-Digitalisierung von Wachter 2008 Abb. 88 am nativen Bild (1245 x 728 px, aus dem PDF gelesen):
Farben, Gitterlinien, PNG-Ausschnitte zum Ansehen. Nur Standardbibliothek.
Aufruf: python abb88_analyse.py"""
import os
import struct
import zlib
from collections import Counter

HIER = os.path.dirname(os.path.abspath(__file__))
PPM = os.path.join(HIER, "seiten", "seite087_obj667_1245x728.ppm")


def lade_ppm(p):
    d = open(p, "rb").read()
    kopf, rest = d.split(b"\n", 1)
    _, w, h, _ = kopf.split()
    w, h = int(w), int(h)
    px = [[tuple(rest[3 * (y * w + x):3 * (y * w + x) + 3]) for x in range(w)] for y in range(h)]
    return w, h, px


def png(p, w, h, rows):
    raw = b"".join(b"\x00" + bytes([c for px in r for c in px]) for r in rows)

    def chunk(t, dat):
        return struct.pack(">I", len(dat)) + t + dat + struct.pack(">I", zlib.crc32(t + dat) & 0xffffffff)
    open(p, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                        + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def ausschnitt(px, x0, x1, y0, y1, f, name):
    rows = []
    for y in range(y0, y1):
        r = []
        for x in range(x0, x1):
            r += [px[y][x]] * f
        for _ in range(f):
            rows.append(r)
    png(os.path.join(HIER, "seiten", name), (x1 - x0) * f, (y1 - y0) * f, rows)


if __name__ == "__main__":
    w, h, px = lade_ppm(PPM)
    farben = Counter(c for r in px for c in r)
    print("Farben:", farben.most_common(16))
    png(os.path.join(HIER, "seiten", "abb88_nativ.png"), w, h, px)
    for farbe, _ in farben.most_common(16):
        spalten = Counter(x for y in range(h) for x in range(w) if px[y][x] == farbe)
        zeilen = Counter(y for y in range(h) for x in range(w) if px[y][x] == farbe)
        sv = [x for x, n in sorted(spalten.items()) if n > 0.4 * h]
        zv = [y for y, n in sorted(zeilen.items()) if n > 0.4 * w]
        print(farbe, "Spalten >40%:", sv[:60], "... n=", len(sv))
        print(farbe, "Zeilen >40%:", zv[:60], "... n=", len(zv))
