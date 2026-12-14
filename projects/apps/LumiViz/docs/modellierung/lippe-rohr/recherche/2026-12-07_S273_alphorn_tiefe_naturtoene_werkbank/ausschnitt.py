"""Ausschnitt eines Seitenbilds vergroessern und Hilfslinien einzeichnen:
python ausschnitt.py <bild> <x0> <y0> <x1> <y1> <faktor> <ziel> [--raster y_oben y_unten wert_oben wert_unten schritt]"""
import sys
from PIL import Image, ImageDraw

a = sys.argv
bild, x0, y0, x1, y1, fak, ziel = a[1], *map(int, a[2:6]), float(a[6]), a[7]
im = Image.open(bild).convert("RGB").crop((x0, y0, x1, y1))
im = im.resize((int(im.width * fak), int(im.height * fak)), Image.LANCZOS)
if "--raster" in a:
    i = a.index("--raster")
    yo, yu, wo, wu, st = map(float, a[i + 1:i + 6])
    d = ImageDraw.Draw(im)
    w = wo
    while w >= wu - 1e-9:
        y = (yo + (wo - w) / (wo - wu) * (yu - yo) - y0) * fak
        d.line([(0, y), (im.width, y)], fill=(255, 0, 0) if abs(w % 10) < 1e-9 else (0, 160, 255), width=1)
        w -= st
im.save(ziel)
print(ziel, im.size)
