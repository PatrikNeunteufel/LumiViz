"""Vermisst Abb. 4 von Gilbert, Leblanc, Vergez 2018 (CFA) aus den Vektordaten der PDF-Seite 4.

Aufruf: python cfa_abb4_punkte.py <pdf>
Gibt alle kleinen Kreise (Marker) mit Farbe und Lage aus, dazu die Achsen aus den Achsbeschriftungen.
"""
import sys
import fitz  # PyMuPDF

pdf = sys.argv[1]
doc = fitz.open(pdf)
seite = doc[3]

# Achsbeschriftungen der Abbildung (Zahlen) mit Lage
woerter = seite.get_text("words")
zahlen = [(w[0], w[1], w[2], w[3], w[4]) for w in woerter if w[4].isdigit() and w[1] > 600 and w[1] < 900 and w[0] < 520]
print("Beschriftungen (x0,y0,x1,y1,text):")
for z in zahlen:
    print("  %.2f %.2f %.2f %.2f %s" % z)

marker = []
for d in seite.get_drawings():
    r = d["rect"]
    if r.width < 6 and r.height < 6 and r.width > 1.5 and abs(r.width - r.height) < 0.6:
        marker.append(((r.x0 + r.x1) / 2, (r.y0 + r.y1) / 2, d.get("color"), r.width))
print("Marker (cx, cy, Farbe, Breite):")
for m in sorted(marker):
    print("  %.3f %.3f %s %.2f" % m)

# Achslinien: lange waagrechte/senkrechte Linien
print("lange Linien:")
for d in seite.get_drawings():
    for it in d["items"]:
        if it[0] == "l":
            p, q = it[1], it[2]
            if (abs(p.x - q.x) < 0.1 and abs(p.y - q.y) > 100) or (abs(p.y - q.y) < 0.1 and abs(p.x - q.x) > 100):
                print("  (%.2f,%.2f)-(%.2f,%.2f) %s dashes=%s" % (p.x, p.y, q.x, q.y, d.get("color"), d.get("dashes")))
