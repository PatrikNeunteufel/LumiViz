"""Probe 34m-10g (S286): die Reichweite der Linie lip aus der Tafel „Der Ton im mf je Versatz“ des Messfalls
LUMIVIZ_34M10G_MESSUNG, mit berichtigten Oktavfehlern der Tonhoehenmessung.

Aufruf: python 2026-12-18_S286_lippe_messfall_reichweite.py <messfall.md> …

`grundtonAmEnde` springt an tiefen Toenen vereinzelt auf die Oktave (Merker S282). Ein Wert, der um 1200 ± 80 Cent ueber
dem Mittel seiner Nachbarn liegt, wird um 1200 Cent berichtigt. Reichweite: von Versatz 0 aus der letzte Ton, bevor er
fehlt oder um mehr als 60 Cent springt; dazu, wohin er springt.
"""
import sys


def lies(datei):
    zeilen = open(datei, encoding="utf-8", errors="replace").read().splitlines()
    tafeln, i = [], 0
    while i < len(zeilen):
        if zeilen[i].startswith("## "):
            name = zeilen[i][3:].strip()
        if zeilen[i].startswith("| Taste | -400"):
            versatz = [float(x) for x in zeilen[i].strip("|").split("|")[1:]]
            i += 2
            reihen = {}
            while i < len(zeilen) and zeilen[i].startswith("|"):
                t = [x.strip() for x in zeilen[i].strip("|").split("|")]
                reihen[int(t[0])] = [None if x == "–" else float(x) for x in t[1:]]
                i += 1
            tafeln.append((name, versatz, reihen))
            continue
        i += 1
    return tafeln


def berichtige(w):
    w = list(w)
    for j, x in enumerate(w):
        if x is None:
            continue
        nachbarn = [w[k] for k in (j - 1, j + 1) if 0 <= k < len(w) and w[k] is not None and w[k] < 600.0]
        if nachbarn and abs(x - 1200.0 - sum(nachbarn) / len(nachbarn)) < 80.0:
            w[j] = x - 1200.0
    return w


def main():
    for datei in sys.argv[1:]:
        for name, versatz, reihen in lies(datei):
            print(f"\n{datei} — {name}\n")
            print("| Taste | Ton bei 0 | ab (bei Versatz) | danach | auf (bei Versatz) | danach |")
            print("|---|---|---|---|---|---|")
            ab, auf = [], []
            for note, roh in reihen.items():
                w = berichtige(roh)
                null = versatz.index(0.0)
                if w[null] is None:
                    print(f"| {note} | kein Ton | | | | |")
                    continue

                def lauf(schritt):
                    letzter, bei, j = w[null], 0.0, null + schritt
                    while 0 <= j < len(w):
                        if w[j] is None:
                            return letzter, bei, "kein Ton"
                        if abs(w[j] - letzter) > 60.0:
                            return letzter, bei, f"Sprung auf {w[j]:+.0f}"
                        letzter, bei = w[j], versatz[j]
                        j += schritt
                    return letzter, bei, "Ende der Tafel"

                a, ba, da = lauf(-1)
                u, bu, du = lauf(+1)
                ab.append(a - w[null])
                auf.append(u - w[null])
                print(f"| {note} | {w[null]:+.0f} | {a - w[null]:+.0f} ({ba:+.0f}) | {da} | {u - w[null]:+.0f} ({bu:+.0f}) | {du} |")
            if ab:
                ab.sort()
                auf.sort()
                print(f"\nab: Median {ab[len(ab) // 2]:+.0f} ({ab[0]:+.0f} … {ab[-1]:+.0f}); auf: Median {auf[len(auf) // 2]:+.0f} ({auf[0]:+.0f} … {auf[-1]:+.0f})")


main()
