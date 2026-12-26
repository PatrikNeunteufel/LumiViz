# S312 (36-3): ein gerechnetes Raster (20 x 20, D3) Zelle fuer Zelle mit einem Teilbild von Abb. 3 (Galluzzo u. a. 2017) vergleichen.
# Gezaehlt wird in drei Gruppen: H (Helmholtz), S (S-Bewegung), sonst (Mehrfachgleiten, dauerndes Gleiten, raucous, ALF, nicht
# einzuordnen). Zellen, die in der Abbildung unter der roten Linie liegen und nicht lesbar sind ("?"), zaehlen nicht.
# Dazu: wie weit die Grenze des Helmholtz-Bereichs je Spalte auseinanderliegt (in Rasterschritten der Kraft, 19,6 % je Schritt).
# Aufruf: python 2026-12-26_S312_abb3_vergleich.py <abb3.txt> <teilbild a|b|c|d> <praefix>_klassen.npz
import sys

import numpy as np


def lies_abb(pfad, teil):
    g = np.empty((20, 20), dtype="<U1")
    aktiv, ik = False, 19
    for z in open(pfad, encoding="utf-8"):
        z = z.strip()
        if z.startswith("["):
            aktiv, ik = (z == f"[{teil}]"), 19
            continue
        if aktiv and z and not z.startswith("#"):
            t = z.split()
            for ib in range(20):
                g[ib, ik] = t[1 + ib]
            ik -= 1
    return g


def gruppe(k):
    return "H" if k == "H" else ("S" if k == "S" else ("?" if k == "?" else "x"))


def rand(spalte):
    """unterste und oberste H-Zelle des laengsten H-Blocks (Index), sonst None"""
    best, start = (0, -1), None
    for i in range(len(spalte) + 1):
        h = i < len(spalte) and spalte[i] == "H"
        if h and start is None:
            start = i
        if not h and start is not None:
            if i - start > best[0]:
                best = (i - start, start)
            start = None
    if best[0] == 0:
        return None
    return best[1], best[1] + best[0] - 1


def main():
    abb = lies_abb(sys.argv[1], sys.argv[2])
    d = np.load(sys.argv[3])
    k = d["klassen"]
    gleich = zaehlt = hh = h_abb = h_ich = 0
    for ib in range(20):
        for ik in range(20):
            a, b = gruppe(abb[ib, ik]), gruppe(k[ib, ik])
            if a == "?":
                continue
            zaehlt += 1
            gleich += a == b
            h_abb += a == "H"
            h_ich += b == "H"
            hh += a == "H" and b == "H"
    print(f"Teilbild {sys.argv[2]}: {zaehlt} lesbare Zellen, gleiche Gruppe {gleich} ({100 * gleich / zaehlt:.1f} %); "
          f"Helmholtz Abbildung {h_abb}, Rechnung {h_ich}, beide {hh} (Jaccard {hh / max(1, h_abb + h_ich - hh):.2f})")
    du, do = [], []
    for ib in range(20):
        ra, rb = rand(["H" if c == "H" or c == "?" else "x" for c in abb[ib]]), rand(list(k[ib]))
        if ra and rb:
            if ra[0] > 0 and rb[0] > 0:
                du.append(rb[0] - ra[0])
            if ra[1] < 19 and rb[1] < 19:
                do.append(rb[1] - ra[1])
    if du:
        print(f"  untere Grenze: Rechnung minus Abbildung im Mittel {np.mean(du):+.2f} Schritte (Faktor {1.196 ** np.mean(du):.2f}), "
              f"Streuung {np.std(du):.2f}, {len(du)} Spalten")
    if do:
        print(f"  obere Grenze:  Rechnung minus Abbildung im Mittel {np.mean(do):+.2f} Schritte (Faktor {1.196 ** np.mean(do):.2f}), "
              f"Streuung {np.std(do):.2f}, {len(do)} Spalten")


if __name__ == "__main__":
    main()
