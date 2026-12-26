# S312 (36-3): Abb. 3 aus Galluzzo, Woodhouse, Mansour 2017 (S. 7) Zeichen fuer Zeichen aus dem Seitenbild lesen.
#
# Eingabe: Ausschnitt der Seite 7 bei 600 dpi (pdftoppm -r 600 -f 7 -l 7 -x 2650 -y 700 -W 2000 -H 1700 -png <pdf> <ziel>).
# Die Datei selbst liegt ausserhalb des Repos (Urheberrecht); abgelegt wird nur, was gelesen wurde.
# Je Teilbild 20 x 20 Punkte, logarithmisch: beta 0,02 bis 0,18, Kraft 0,1 bis 3 N.
# Zeichen der Quelle -> Klasse: Quadrat H (Helmholtz), Kreuz M (Mehrfachgleiten), Punkt K (dauerndes Gleiten), Plus R (raucous),
#                               Stern S (S-Bewegung), Dreieck A (ALF).
# Aufruf: python 2026-12-26_S312_abb3_lesen.py <bild.png> <ziel.txt> [<pruefbild.png>]
import sys

import numpy as np
from PIL import Image


def rahmen(dunkel):
    """Vier Teilbilder: lange waagrechte und senkrechte Linien suchen."""
    def laengster_lauf(m):
        # je Zeile die laengste zusammenhaengende Folge dunkler Punkte
        aus = np.zeros(m.shape[0], dtype=int)
        for i, z in enumerate(m):
            k = np.diff(np.concatenate(([0], z.astype(np.int8), [0])))
            a, e = np.where(k == 1)[0], np.where(k == -1)[0]
            aus[i] = (e - a).max() if len(a) else 0
        return aus

    zeilen = np.where(laengster_lauf(dunkel) > 550)[0]
    spalten = np.where(laengster_lauf(dunkel.T) > 550)[0]

    def gruppen(v):
        g = [[v[0]]]
        for a in v[1:]:
            if a - g[-1][-1] <= 3:
                g[-1].append(a)
            else:
                g.append([a])
        return [int(np.mean(x)) for x in g]

    return gruppen(zeilen), gruppen(spalten)


def lies_zelle(dunkel, rot, cx, cy, halb, xmin, xmax):
    """Ein Zeichen lesen. Innen (+-halb) zaehlt die Tinte; fuer die Form wird ein groesseres Fenster (+-16) angesehen."""
    cx, cy = int(round(cx)), int(round(cy))
    W = 16
    xa, xb = max(cx - W, xmin), min(cx + W + 1, xmax)
    z = np.zeros((2 * W + 1, 2 * W + 1), dtype=bool)
    r = np.zeros_like(z)
    z[:, xa - (cx - W) : xb - (cx - W)] = dunkel[cy - W : cy + W + 1, xa:xb]
    r[:, xa - (cx - W) : xb - (cx - W)] = rot[cy - W : cy + W + 1, xa:xb]
    innen = z[W - halb : W + halb + 1, W - halb : W + halb + 1]
    n = int(innen.sum())
    rotanteil = float(r[W - halb : W + halb + 1, W - halb : W + halb + 1].mean())
    if n < 6:
        return "?", n
    yy, xx = np.mgrid[-W : W + 1, -W : W + 1]
    rad = np.hypot(xx, yy)
    if n < 70 and z[rad <= 6].sum() >= 0.8 * n:
        return "K", n
    mitte = z[rad <= 2.5].mean()
    scheibe = z[rad <= 6.5].mean()
    ring = (np.abs(xx) >= 4) & (np.abs(xx) <= 10) | (np.abs(yy) >= 4) & (np.abs(yy) <= 10)
    gerade = z[((np.abs(yy) <= 2) | (np.abs(xx) <= 2)) & (rad >= 4) & (rad <= 10)].mean()
    schraeg = z[((np.abs(xx - yy) <= 2) | (np.abs(xx + yy) <= 2)) & (rad >= 5) & (rad <= 13)].mean()
    if mitte > 0.6:
        if scheibe > 0.8:
            return "S", n
        return ("R" if gerade > schraeg else "M"), n
    # hohl: Quadrat (rund 23 Punkte hoch) oder Dreieck mit der Spitze unten (rund 31 Punkte)
    ys, xs = np.where(z[:, W - 13 : W + 14])
    hoehe = ys.max() - ys.min() + 1 if len(ys) else 0
    oben = z[W - 13 : W - 8].any(axis=0)
    unten = z[W + 9 : W + 15].any(axis=0)
    bo = np.where(oben)[0]
    bu = np.where(unten)[0]
    breite_o = bo.max() - bo.min() + 1 if len(bo) else 0
    breite_u = bu.max() - bu.min() + 1 if len(bu) else 0
    if hoehe >= 27 and breite_o >= 24 and breite_u <= 14:
        return "A", n
    if rotanteil > 0.3:
        return "?", n
    return "H", n


def main():
    bild = np.array(Image.open(sys.argv[1]).convert("RGB")).astype(int)
    r, g, b = bild[..., 0], bild[..., 1], bild[..., 2]
    dunkel = (r < 120) & (g < 120) & (b < 120)
    rot = (r > 170) & (g < 90) & (b < 90)
    zl, sp = rahmen(dunkel)
    print("Rahmen Zeilen", zl, "Spalten", sp)
    # je Teilbild: oben/unten und links/rechts
    # Durchgehend sind nur die untere und die linke Rahmenlinie (oben und rechts kreuzt die rote Linie). Breite und Hoehe
    # der Teilbilder bei 600 dpi: 717 x 678 Punkte (am Bild gemessen).
    assert len(zl) == 2 and len(sp) == 2, "Rahmen nicht gefunden"
    B, Hh = 717, 678
    teile = {"a": (sp[0], sp[0] + B, zl[0] - Hh, zl[0]), "b": (sp[1], sp[1] + B, zl[0] - Hh, zl[0]),
             "c": (sp[0], sp[0] + B, zl[1] - Hh, zl[1]), "d": (sp[1], sp[1] + B, zl[1] - Hh, zl[1])}
    betas = 0.02 * (0.18 / 0.02) ** (np.arange(20) / 19.0)
    kraefte = 0.1 * (3.0 / 0.1) ** (np.arange(20) / 19.0)
    aus = []
    pruef = bild.copy().astype(np.uint8)
    farbe = {"H": (0, 160, 0), "M": (0, 0, 255), "K": (150, 150, 150), "R": (255, 140, 0), "S": (200, 0, 200), "A": (0, 200, 200),
             "?": (255, 0, 0)}
    for name, (x0, x1, y0, y1) in teile.items():
        # Gitter aus den Achsenstrichen (am Bild gemessen, 600 dpi): beta 0,02 liegt 20 Punkte rechts der linken Rahmenlinie,
        # beta 0,18 677 Punkte weiter; Kraft 0,1 N liegt 93 Punkte ueber der unteren Rahmenlinie, 3 N 566 Punkte hoeher
        # (383 Punkte je Dekade der Kraft, 709 je Dekade von beta).
        cx = x0 + 20.0 + 677.0 * np.arange(20) / 19.0
        cy = y1 - 93.0 - 566.0 * np.arange(20) / 19.0   # Index 0 = kleinste Kraft (unten)
        schritt = min(cx[1] - cx[0], cy[0] - cy[1])
        halb = int(schritt / 2) - 1
        gitter = np.empty((20, 20), dtype="<U1")
        for ib in range(20):
            for ik in range(20):
                k, n = lies_zelle(dunkel, rot, cx[ib], cy[ik], halb, x0 + 10, x1 - 9)
                gitter[ib, ik] = k
                c = farbe[k]
                yy, xx = int(cy[ik]), int(cx[ib])
                pruef[yy - halb : yy + halb, xx - halb] = c
                pruef[yy - halb : yy + halb, xx + halb] = c
                pruef[yy - halb, xx - halb : xx + halb] = c
                pruef[yy + halb, xx - halb : xx + halb] = c
        aus.append((name, gitter))
        print(f"Teilbild {name}: Gitter x {cx[0]:.0f}..{cx[-1]:.0f} (Schritt {cx[1] - cx[0]:.1f}), y {cy[0]:.0f}..{cy[-1]:.0f} (Schritt {cy[0] - cy[1]:.1f})")
    with open(sys.argv[2], "w", encoding="utf-8") as f:
        f.write("# Abb. 3 aus Galluzzo, Woodhouse, Mansour 2017, S. 7, aus dem Seitenbild (600 dpi) gelesen.\n")
        f.write("# H Helmholtz, M Mehrfachgleiten, K dauerndes Gleiten, R raucous, S S-Bewegung, A ALF, ? nicht lesbar\n")
        f.write("# Zeilen: Kraft von oben (3 N) nach unten (0,1 N); Spalten: beta 0,02 bis 0,18 (je 20, logarithmisch)\n")
        for name, gitter in aus:
            f.write(f"[{name}]\n")
            for ik in range(19, -1, -1):
                f.write(f"{kraefte[ik]:6.3f}  " + " ".join(gitter[ib, ik] for ib in range(20)) + "\n")
    if len(sys.argv) > 3:
        Image.fromarray(pruef).save(sys.argv[3])
    for name, gitter in aus:
        print(f"[{name}]")
        for ik in range(19, -1, -1):
            print(f"{kraefte[ik]:6.3f}  " + " ".join(gitter[ib, ik] for ib in range(20)))


if __name__ == "__main__":
    main()
