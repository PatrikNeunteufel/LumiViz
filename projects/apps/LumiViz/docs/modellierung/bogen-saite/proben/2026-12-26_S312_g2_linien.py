# S312 (36-3): ein gerechnetes Raster der Cello-G-Saite gegen die Grenzlinien der Messung aus van Walstijn u. a. 2026, Abb. 10 links.
# Die Linien sind von den Autoren "approximate" gezogen und im Werkbank-Bericht bs21 am Bild abgelesen:
#   Helmholtz unten  F = 7,29e-3 N * beta^-1,602   (gueltig beta 0,020 bis 0,125)
#   Helmholtz oben   F = 0,106 N   * beta^-1,586   (gueltig beta 0,076 bis 0,197)
# Gezaehlt wird je Zelle, ob Rechnung und Linien dasselbe sagen (Helmholtz ja oder nein). S-Bewegung zaehlt als "nicht Helmholtz";
# die Messung zeigt sie fuer beta 0,15 bis 0,2, dort gilt der Vergleich nur eingeschraenkt (Spalten ab beta 0,15 getrennt genannt).
# Ein Punkt-fuer-Punkt-Vergleich mit den Messdaten selbst ersetzt das, sobald sie vorliegen.
# Aufruf: python 2026-12-26_S312_g2_linien.py <praefix>_klassen.npz
import sys

import numpy as np


def main():
    d = np.load(sys.argv[1])
    betas, kraefte, k = d["betas"], d["kraefte"], d["klassen"]
    unten = 7.29e-3 * betas ** -1.602
    oben = 0.106 * betas ** -1.586
    gleich = n = gleich2 = n2 = 0
    falsch_unten = falsch_oben = 0
    for ib, b in enumerate(betas):
        for ik, f in enumerate(kraefte):
            soll = unten[ib] <= f <= oben[ib]
            ist = k[ib, ik] == "H"
            if b < 0.15:
                n += 1
                gleich += soll == ist
                if soll != ist:
                    if f < np.sqrt(unten[ib] * oben[ib]):
                        falsch_unten += 1
                    else:
                        falsch_oben += 1
            else:
                n2 += 1
                gleich2 += soll == ist
    print(f"beta < 0,15: {gleich}/{n} = {100 * gleich / n:.1f} % gleich; Abweichungen an der unteren Grenze {falsch_unten}, an der oberen {falsch_oben}")
    print(f"beta >= 0,15: {gleich2}/{n2} = {100 * gleich2 / n2:.1f} % gleich (dort misst man S-Bewegung)")
    # Lage der Grenzen je Spalte: Verhaeltnis Rechnung / Linie
    vu, vo = [], []
    for ib, b in enumerate(betas):
        if b >= 0.15:
            continue
        h = np.where(k[ib] == "H")[0]
        if len(h) < 2:
            continue
        # unterste und oberste Zelle des H-Bereichs, Ausreisser (einzelne Zellen) durch Median der drei aeussersten ersetzt
        u = kraefte[np.sort(h)[min(1, len(h) - 1)]]
        o = kraefte[np.sort(h)[-min(2, len(h))]]
        if kraefte[0] < unten[ib] < kraefte[-1] and h.min() > 0:
            vu.append(u / unten[ib])
        if kraefte[0] < oben[ib] < kraefte[-1] and h.max() < len(kraefte) - 1:
            vo.append(o / oben[ib])
    if vu:
        print(f"untere Grenze Rechnung / Messlinie: Median {np.median(vu):.2f} (10. bis 90. Perzentil {np.percentile(vu, 10):.2f} bis {np.percentile(vu, 90):.2f}, {len(vu)} Spalten)")
    if vo:
        print(f"obere Grenze Rechnung / Messlinie:  Median {np.median(vo):.2f} (10. bis 90. Perzentil {np.percentile(vo, 10):.2f} bis {np.percentile(vo, 90):.2f}, {len(vo)} Spalten)")


if __name__ == "__main__":
    main()
