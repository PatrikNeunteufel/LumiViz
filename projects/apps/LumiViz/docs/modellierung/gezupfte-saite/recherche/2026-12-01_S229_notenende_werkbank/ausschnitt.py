"""Schneidet Abb. 2 aus Le Carrou u. a. 2009 (Seitenbild S. 10) aus und vergroessert sie.

Aufruf: python ausschnitt.py <seitenbild.png> <ziel.png> <x0> <y0> <x1> <y1> <faktor>
"""
import sys
from PIL import Image

quelle, ziel = sys.argv[1], sys.argv[2]
x0, y0, x1, y1, f = (int(v) for v in sys.argv[3:8])
bild = Image.open(quelle)
print("Groesse Seite:", bild.size)
teil = bild.crop((x0, y0, x1, y1))
teil = teil.resize((teil.width * f, teil.height * f), Image.LANCZOS)
teil.save(ziel)
print("gespeichert:", ziel, teil.size)
