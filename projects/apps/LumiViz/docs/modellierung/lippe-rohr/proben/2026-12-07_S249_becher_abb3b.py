"""Liest die geglaetteten Kurven aus Marcinno u. a. 2026 Abb. 3b (Rasterbilder) ab.

Aufruf: becher.py <radius.png> <mittellinie.png>
Achsen: Gitterlinien (grau) als Stuetzen; Kurve: schwarze Linie je Spalte.
"""
import sys

import numpy as np
from PIL import Image


def gitter(bild):
    a = np.asarray(bild.convert("RGB")).astype(int)
    grau = (abs(a[:, :, 0] - a[:, :, 1]) < 6) & (abs(a[:, :, 1] - a[:, :, 2]) < 6) & (a[:, :, 0] > 150) & (a[:, :, 0] < 215)
    spalten = np.where(grau.mean(axis=0) > 0.45)[0]
    zeilen = np.where(grau.mean(axis=1) > 0.45)[0]

    def gruppen(idx):
        aus, akt = [], [idx[0]]
        for i in idx[1:]:
            if i - akt[-1] <= 2:
                akt.append(i)
            else:
                aus.append(float(np.mean(akt)))
                akt = [i]
        aus.append(float(np.mean(akt)))
        return aus

    return gruppen(spalten), gruppen(zeilen), a


def kurve(a, x0, x1, oben):
    # Kurve und Rahmen sind (56,56,56); der Rahmen liegt unten bei Zeile 379, die Legende links oben
    dunkel = (a[:, :, 0] < 75) & (abs(a[:, :, 0] - a[:, :, 1]) < 4) & (abs(a[:, :, 1] - a[:, :, 2]) < 4)
    punkte = []
    for x in range(int(x0) + 2, int(x1) - 1):
        ab = oben if x < 325 else 22
        ys = np.where(dunkel[ab:372, x])[0] + ab
        if len(ys) and ys.max() - ys.min() < 12:
            punkte.append((x, float(ys.mean())))
    return punkte


for datei, xw, yw, name in ((sys.argv[1], (0, 500), None, "radius"), (sys.argv[2], (0, 500), None, "mitte")):
    bild = Image.open(datei)
    sp, ze, a = gitter(bild)
    print(name, "Gitter x:", [round(v, 1) for v in sp], "y:", [round(v, 1) for v in ze], bild.size)

# Zuordnung von Hand nach der Ausgabe oben; zweiter Aufruf mit "auswerten"
if len(sys.argv) > 3 and sys.argv[3] == "auswerten":
    # Radius: x-Gitter 0..500 in 100er-Schritten, y-Gitter 90..50 in 5er-Schritten (oben nach unten)
    b = Image.open(sys.argv[1])
    sp, ze, a = gitter(b)
    fx = np.polyfit(sp, [0, 100, 200, 300, 400, 500][: len(sp)], 1)
    ze = [z for z in ze if z not in (18.0, 87.0)]  # Kanten der Legende
    fy = np.polyfit(ze, [85, 80, 75, 70, 65, 60, 55, 50], 1)
    pk = kurve(a, sp[0] - 2, sp[-1] + 2, 60)
    xr = np.array([np.polyval(fx, p[0]) for p in pk])
    rr = np.array([np.polyval(fy, p[1]) for p in pk])
    b2 = Image.open(sys.argv[2])
    sp2, ze2, a2 = gitter(b2)
    gx = np.polyfit(sp2, [0, 100, 200, 300, 400, 500][: len(sp2)], 1)
    ze2 = [z for z in ze2 if z not in (18.0, 87.0)]  # Kanten der Legende
    gy = np.polyfit(ze2, [250, 200, 150, 100, 50, 0, -50], 1)
    pk2 = kurve(a2, sp2[0] - 2, sp2[-1] + 2, 90)
    xm = np.array([np.polyval(gx, p[0]) for p in pk2])
    ym = np.array([np.polyval(gy, p[1]) for p in pk2])
    print("Radius: x von", xr.min().round(1), "bis", xr.max().round(1), " Mittellinie: x von", xm.min().round(1), "bis", xm.max().round(1))
    # Bogenlaenge der Mittellinie
    ordn = np.argsort(xm)
    xm, ym = xm[ordn], ym[ordn]
    # glaetten ueber 15 Punkte gegen Pixelstufen
    kern = np.ones(15) / 15
    yg = np.convolve(ym, kern, mode="same")
    yg[:7], yg[-7:] = ym[:7], ym[-7:]
    s = np.concatenate([[0], np.cumsum(np.hypot(np.diff(xm), np.diff(yg)))])
    print("Bogenlaenge gesamt (mm):", s[-1].round(1), " y am Ende:", ym[-1].round(1))
    print(" x mm | Mittellinie y mm | Bogen s mm | Radius mm")
    for x in list(range(0, 500, 25)) + [int(min(xr.max(), xm.max()))]:
        y = np.interp(x, xm, yg)
        sx = np.interp(x, xm, s)
        r = np.interp(x, xr[np.argsort(xr)], rr[np.argsort(xr)])
        print(f"{x:5d} | {y:7.1f} | {sx:7.1f} | {r:6.1f}")
