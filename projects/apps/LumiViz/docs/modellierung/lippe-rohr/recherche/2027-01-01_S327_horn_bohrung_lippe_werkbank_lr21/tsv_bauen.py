"""Baut die Abgabedateien fuer das Schmid-Horn Nr. 777 (F-Seite) aus der Neu-Digitalisierung:
  horn_schmid777_F_bohrung.tsv   Profil (Abstand, Durchmesser, Quelle, Seite, Ablesefehler) - Mundstueck Abb. 52 + Abb. 88
  horn_schmid777_F_abschnitte.tsv Abschnittsliste an den markierten Knoten von Abb. 88 (Durchmesser je Knoten)
  horn_schmid777_F_spitzen.tsv    gemessene Spitzen Tab. 85 (offen und gestopft)
Dazu Vergleich mit der Digitalisierung aus S202 (bohrung_F_punkte.txt im LumiViz-Repo, nur gelesen).
Aufruf: python tsv_bauen.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gegenprobe as g  # noqa: E402

HIER = os.path.dirname(os.path.abspath(__file__))
S202 = (r"C:\Users\patri\source\repos\Visuals_Project\cmake\LumiViz\projects\apps\LumiViz\docs\modellierung\lippe-rohr"
        r"\recherche\2026-11-16_S202_waldhorn_tuba_grundlagen_werkbank\bohrung_F_punkte.txt")

spalten, becher = g.lies_profil()
p = g.profil(True)
mst_x = {x / 1e3 for x, _ in g.MST}
with open(os.path.join(HIER, "horn_schmid777_F_bohrung.tsv"), "w", encoding="utf-8") as f:
    f.write("# Engelbert Schmid F/B-Doppelhorn Nr. 777, F-Seite, Ventilstellung 0, ohne Hand; Abstand ab Mundstueckrand\n")
    f.write("# Wachter 2008 Abb. 88 ist die an die BIAS-Messung angeglichene Mensur (S. 81-83); Stimmzug laenger als bei der Messung (S. 83)\n")
    f.write("abstand_m\tdurchmesser_mm\tquelle\tseite\tmarke\tablesefehler\n")
    for x, r in p:
        if any(abs(x - m) < 1e-9 for m in mst_x):
            f.write("%.5f\t%.2f\tWachter 2008 Abb. 52 (Mundstueck H. Ebner)\tS. 55 (PDF 60)\twoertlich\t-\n" % (x, 2e3 * r))
        elif 2e3 * r < 60:
            f.write("%.4f\t%.2f\tWachter 2008 Abb. 88\tS. 82 (PDF 87)\tabgelesen (Spalte)\tx +-1,7 mm; d +-0,5 mm\n" % (x, 2e3 * r))
        else:
            f.write("%.4f\t%.2f\tWachter 2008 Abb. 88\tS. 82 (PDF 87)\tabgelesen (Zeile)\tx +-3,5 mm; d +-1,0 mm\n" % (x, 2e3 * r))

# Abschnitte an den Knoten
kn = []
for z in open(os.path.join(HIER, "wachter777_F_abb88_knoten.tsv"), encoding="utf-8"):
    if z[0].isdigit():
        kn.append(float(z.split("\t")[1]))
# Knotenpaare (zwei markierte Spalten je Grenze, ~7 mm auseinander) zusammenlegen
grenzen = []
for x in kn:
    if grenzen and x - grenzen[-1][-1] < 0.009:
        grenzen[-1].append(x)
    else:
        grenzen.append([x])


def d_bei(x):
    best = min(spalten, key=lambda s: abs(s[0] - x))
    if best[1] >= 60:
        b = min(becher, key=lambda s: abs(s[0] - x))
        return b[1]
    return best[1]


with open(os.path.join(HIER, "horn_schmid777_F_abschnitte.tsv"), "w", encoding="utf-8") as f:
    f.write("# Abschnittsgrenzen aus Abb. 88 (gelb/tuerkis markierte Spalten auf der Nulllinie, Paare zusammengelegt); d links/rechts 2 px neben der Grenze\n")
    f.write("grenze_m\td_links_mm\td_rechts_mm\tquelle\tseite\n")
    for gr in grenzen:
        a, b = gr[0], gr[-1]
        f.write("%.4f\t%.2f\t%.2f\tWachter 2008 Abb. 88\tS. 82 (PDF 87)\n" % ((a + b) / 2, d_bei(a - 0.007), d_bei(b + 0.007)))

with open(os.path.join(HIER, "horn_schmid777_F_spitzen.tsv"), "w", encoding="utf-8") as f:
    f.write("# Wachter 2008 Tab. 85 (S. 78, PDF 83), am Seitenbild gelesen; offen = ohne Stopfdaempfer\n")
    f.write("n\tf_offen_Hz\tn_gestopft\tf_gestopft_Hz\tquelle\n")
    gest = [54.5, 92, 141.7, 184.9, 230.3, 277.9, 321.1, 365.4, 415.2, 459.5, 500.5, 549.2, 596.8, 639.6]
    for n, fo, fg in zip(range(2, 16), g.TAB85, gest):
        f.write("%d\t%.1f\t%d\t%.1f\tWachter 2008 Tab. 85\n" % (n, fo, n, fg))
    f.write("-\t-\t16\t689.9\tWachter 2008 Tab. 85 (untere Tafel)\n")

# Vergleich mit S202
alt = []
for z in open(S202, encoding="utf-8"):
    if z.startswith("#"):
        continue
    t = z.split()
    alt.append((float(t[0]), float(t[1])))
print("Vergleich neu (natives Bild) gegen S202 (600-dpi-Bild), Durchmesser mm:")
print(" x[m]   S202     neu    diff")
for xq in [0.10, 0.20, 0.30, 0.50, 1.00, 1.50, 2.00, 2.50, 2.80, 3.00, 3.20, 3.40, 3.50, 3.60, 3.70, 3.75, 3.80, 3.84]:
    a = min(alt, key=lambda s: abs(s[0] - xq))
    n = min(p, key=lambda s: abs(s[0] - xq))
    print("%5.2f  %6.2f  %6.2f  %+5.2f" % (xq, a[1] * (1 if a[1] > 20 or xq < 3.6 else 1), 2e3 * n[1], 2e3 * n[1] - a[1]))
print("Grenzen:", len(grenzen))
