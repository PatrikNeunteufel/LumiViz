"""Mittlere Tempi je Abschnitt aus den Tabellen von 2026-12-21_S302_gegenprobe_ballade.py (Viertel je Minute).

Aufruf: python <diese Datei> <ordner mit cort1.tsv cort2.tsv mois1.tsv mois2.tsv hamb1.tsv hamb2.tsv>
Mittel = Viertel zwischen zwei Stellen / Zeit dazwischen; in Klammern die mittlere Guete der Ausrichtung (Korrelation).
"""
import sys

ABSCHNITTE = [(1, 7, "Largo"), (8, 30, "Moderato"), (31, 35, "ritenuto T.31, Kadenz"), (36, 39, "(a tempo)"), (40, 44, "agitato"),
              (45, 62, "sempre piu mosso"), (63, 64, "calando"), (65, 67, "smorz., ritenuto"), (68, 91, "meno mosso"),
              (68, 81, "  davon 68-81"), (82, 91, "  davon 82-91"),
              (92, 93, "rallent."), (94, 105, "a tempo"), (106, 125, "ff A-Dur"), (126, 135, "sempre piu animato"),
              (136, 137, "piu vivo"), (138, 153, "scherzando"), (154, 165, "leggieramente"), (166, 179, "ff Es-Dur"),
              (180, 190, "con forza"), (191, 193, "riten., rallent."), (194, 205, "meno mosso"),
              (206, 207, "appassionato, poco rit."), (208, 251, "Presto"), (208, 242, "  davon 208-242"),
              (243, 250, "  davon 243-250"), (251, 257, "riten./accel."), (258, 261, "poco rit., accel."), (262, 264, "Schluss")]


def lies(pfad):
    z = [l.rstrip("\n").split("\t") for l in open(pfad, encoding="utf-8")][1:]
    return [(int(a), int(b), float(c), float(d), float(e)) for a, b, c, d, e in z]


def mittel(w, von, bis):
    i = next((k for k, x in enumerate(w) if x[:2] == (von, 1)), None)
    j = next((k for k, x in enumerate(w) if x[:2] == (bis + 1, 1)), None)
    if j is None and w[-1][0] == bis and bis == 264:
        j = len(w) - 1
    if i is None or j is None:
        return "-"
    return "%6.1f (%.2f)" % (60 * (j - i) / (w[j][2] - w[i][2]), sum(x[4] for x in w[i:j]) / (j - i))


o = sys.argv[1]
seiten = {}
for n in ("cort1", "cort2", "mois1", "mois2", "hamb1", "hamb2"):
    try:
        seiten[n] = lies(o + "/" + n + ".tsv")
        print(n, "Takt", seiten[n][0][:3], "bis", seiten[n][-1][:3])
    except OSError:
        pass
print("%-26s" % "Abschnitt" + "".join("%16s" % n for n in seiten))
for a, b, name in ABSCHNITTE:
    print("%3d-%3d %-18s" % (a, b, name[:18]) + "".join("%16s" % mittel(w, a, b) for w in seiten.values()))
if len(sys.argv) > 2:
    print("je Takt")
    for t in range(1, 265):
        print(t, "".join("%16s" % mittel(w, t, t) for w in seiten.values()))
