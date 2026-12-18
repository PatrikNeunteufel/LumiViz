"""Probe 34m-10g (S286): steht je ein Ton im traegen Band unter einer Spitze der Impedanz?

Aufruf: python 2026-12-18_S286_lippe_band.py <ausgabe von lippe_kennlinie kurz=1> …

Zaehlt je Datei die statisch gespielten Toene (Kessel ueber 60 dB) und davon die, die zwischen einer Spitze und dem
Abstand `anteil` (0,4) zur naechsttieferen Spitze darunter liegen und mehr als `rand` (10) Cent unter der Spitze - das
ist grob das Band, in dem die Bohrung traege wirkt (zwischen der Spitze und dem Minimum der Impedanz darunter).
"""
import re
import sys

ANTEIL, RAND = 0.4, 10.0


def main():
    for datei in sys.argv[1:]:
        toene = im_band = 0
        spitzen = []
        kopf = ""
        funde = []
        for zeile in open(datei, encoding="utf-8", errors="replace"):
            if zeile.startswith("## "):
                kopf = zeile[3:40].strip()
                continue
            if zeile.startswith("Spitzen"):
                spitzen = sorted(float(x) for x in re.findall(r"([+-]\d+) /", zeile))
                continue
            teile = zeile.split("|")
            if len(teile) < 3 or zeile.startswith("Versatz"):
                continue
            feld = teile[-2]
            if "kein" in feld:
                continue
            w = feld.replace("~", " ").split()
            try:
                ton, kessel = float(w[0]), float(w[2])
            except (ValueError, IndexError):
                continue
            if kessel < 60.0:
                continue
            toene += 1
            for i in range(1, len(spitzen)):
                oben, unten = spitzen[i], spitzen[i - 1]
                if oben - ANTEIL * (oben - unten) < ton < oben - RAND:
                    im_band += 1
                    funde.append(f"{kopf} Versatz {teile[0].strip()}: Ton {ton:+.0f}, Spitze {oben:+.0f}")
        print(f"{datei}: {toene} Toene, davon {im_band} im Band unter einer Spitze")
        for f in funde[:40]:
            print("   ", f)


main()
