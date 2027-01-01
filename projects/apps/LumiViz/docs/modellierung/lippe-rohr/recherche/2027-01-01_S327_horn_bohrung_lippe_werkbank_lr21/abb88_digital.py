"""Neu-Digitalisierung Wachter 2008 Abb. 88 (S. 82, PDF-S. 87) am nativen Rasterbild aus dem PDF
(Objekt 667, 1245 x 728 px, 4 Bit Palette; ausgelesen mit pdf_seitenbilder.py).

Kalibrierung (Gitterlinien, abb88_analyse.py):
  x: Spalte 41 = -0,2 m ... Spalte 1226 = 3,9 m  -> 289,02 px/m (3,46 mm/px); x = 0 bei Spalte 99 (helle Linie)
  r: Zeile 1 = +0,17 m ... Zeile 705 = -0,17 m   -> 2070,6 px/m (0,483 mm/px); r = 0 bei Zeile 353 (helle Linie)
Kontur rot (255,0,0), 1 px breit. Abschnittsgrenzen: gelbe/tuerkise Punkte auf der Nulllinie und rote Striche
nach innen. Radius = halber Abstand oberer/unterer Kontur (Spaltenweise); im steilen Becher zeilenweise.
Ausgabe: wachter777_F_abb88_spalten.tsv (jede Spalte), wachter777_F_abb88_knoten.tsv (Abschnittsgrenzen)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import abb88_analyse as a  # noqa: E402

PXM_X = (1226 - 41) / 4.1
PXM_R = (705 - 1) / 0.34
X0, R0 = 99, 353
ROT = (255, 0, 0)
MARKE = {(255, 255, 0), (0, 255, 255)}
HIER = os.path.dirname(os.path.abspath(__file__))

w, h, px = a.lade_ppm(a.PPM)


def xm(c):
    return (c - X0) / PXM_X


def kontur(c):
    oben = [y for y in range(0, R0) if px[y][c] == ROT]
    unten = [y for y in range(R0 + 1, h) if px[y][c] == ROT]
    if not oben or not unten:
        return None
    return min(oben), max(unten)


zeilen = []
for c in range(X0, w):
    k = kontur(c)
    if k is None:
        continue
    o, u = k
    r_px = (u - o) / 2.0
    mitte = (u + o) / 2.0 - R0
    zeilen.append((c, xm(c), o, u, r_px / PXM_R * 1e3, mitte))

# Becher zeilenweise: fuer jede Zeile oberhalb der Achse die roten Spalten (rechts von 3,5 m)
becher = []
for y in range(0, R0 - 25):
    cs = [c for c in range(X0 + int(3.5 * PXM_X), w) if px[y][c] == ROT]
    if cs:
        becher.append((y, (min(cs) + max(cs)) / 2.0, (R0 - y) / PXM_R * 1e3))
# untere Haelfte zur Kontrolle der Symmetrie
becher_u = {}
for y in range(R0 + 25, h):
    cs = [c for c in range(X0 + int(3.5 * PXM_X), w) if px[y][c] == ROT]
    if cs:
        becher_u[y - R0] = (min(cs) + max(cs)) / 2.0

knoten = sorted({c for c in range(w) for y in (R0 - 1, R0, R0 + 1) if px[y][c] in MARKE})
# benachbarte Spalten zusammenfassen
gruppen = []
for c in knoten:
    if gruppen and c - gruppen[-1][-1] <= 1:
        gruppen[-1].append(c)
    else:
        gruppen.append([c])

with open(os.path.join(HIER, "wachter777_F_abb88_spalten.tsv"), "w", encoding="utf-8") as f:
    f.write("# Wachter 2008, Abb. 88 (S. 82, PDF-S. 87), E. Schmid F/B-Doppelhorn Nr. 777, F-Seite, Ventilstellung 0, mit Mundstueck\n")
    f.write("# natives Bild 1245x728 px; 1 px = 3,46 mm in x, 0,483 mm in r; d = Abstand obere/untere Kontur in px * 0,483 mm\n")
    f.write("# Ablesefehler: x +-1,7 mm (halbes Pixel), d +-0,7 mm (je Kontur +-0,5 px)\n")
    f.write("spalte\tabstand_m\tzeile_oben\tzeile_unten\tdurchmesser_mm\tversatz_mitte_px\tquelle\tseite\n")
    for c, x, o, u, r, m in zeilen:
        f.write("%d\t%.4f\t%d\t%d\t%.2f\t%.1f\tWachter 2008 Abb. 88\tS. 82 (PDF 87)\n" % (c, x, o, u, 2 * r, m))

with open(os.path.join(HIER, "wachter777_F_abb88_becher_zeilen.tsv"), "w", encoding="utf-8") as f:
    f.write("# Becher zeilenweise (obere Haelfte): Zeile, mittlere Spalte der roten Pixel, Abstand, Durchmesser; Spalte der unteren Haelfte bei gleichem Radius\n")
    f.write("zeile\tspalte\tabstand_m\tdurchmesser_mm\tspalte_unten\tquelle\tseite\n")
    for y, c, r in becher:
        cu = becher_u.get(R0 - y)
        f.write("%d\t%.1f\t%.4f\t%.2f\t%s\tWachter 2008 Abb. 88\tS. 82 (PDF 87)\n" % (y, c, xm(c), 2 * r, "%.1f" % cu if cu else "-"))

with open(os.path.join(HIER, "wachter777_F_abb88_knoten.tsv"), "w", encoding="utf-8") as f:
    f.write("# Abschnittsgrenzen (gelb/tuerkis markierte Spalten auf der Nulllinie)\n")
    f.write("spalten\tabstand_m\n")
    for g in gruppen:
        f.write("%d-%d\t%.4f\n" % (g[0], g[-1], xm(sum(g) / len(g))))

print("Spalten:", len(zeilen), "Becherzeilen:", len(becher), "Knoten:", len(gruppen))
print("Ende der Kontur: Spalte", zeilen[-1][0], "x =", round(zeilen[-1][1], 4))
for c, x, o, u, r, m in zeilen[::25]:
    print("%5d %.3f m  d=%.2f mm  versatz=%.1f" % (c, x, 2 * r, m))
print("Knoten:", [round(xm(sum(g) / len(g)), 3) for g in gruppen])
