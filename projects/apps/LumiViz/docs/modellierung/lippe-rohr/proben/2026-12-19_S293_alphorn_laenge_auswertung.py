"""Probe 34m-10g-3 (S293): Laenge des Alphorns (Kegel 1) mit der Lippe mit zwei Schwingungen — Auswertung des Messfalls
LUMIVIZ_34M10G_MESSUNG je Laenge, Naturtoene 2-18.

Aufruf: python 2026-12-19_S293_alphorn_laenge_auswertung.py <messfall.md> ...

Je Datei: Tasten auf +-10 Cent bei pp / mf / ff, groesste Abweichung; die Lage der Resonanz zum Ziel (Spalte "Spitze
Cent"); der Ton in der Mitte des klingenden Bereichs der Lippe im mf (Kriterium LR19 a / LF2 a: ab Versatz 0 stetig, ohne
Sprung ueber 60 Cent; Median der Naturtoene 4-12, im Raster des Versatzes von 25 Cent); wie weit die Lippe den Ton ueber und unter das Ziel traegt, am 2.
Naturton einzeln; Pegel ueber den Umfang.
"""
import re
import sys
from statistics import median


def lies(datei):
    tasten, versatz, toene = {}, [], {}
    for z in open(datei, encoding="utf-8"):
        t = [x.strip() for x in z.strip().strip("|").split("|")]
        if re.match(r"\| \d+ \| \d+ \| ", z) and len(t) == 12:
            zahl = lambda x: None if x == "–" else float(x)
            tasten[int(t[0])] = dict(spitze=float(t[3]), s=float(t[4].rstrip("*")), cent=[zahl(x.strip()) for x in t[5].split("/")],
                                     pegel=[zahl(x.strip()) for x in t[6].split("/")], neben=[float(x) for x in t[11].split("/")] if "/" in t[11] else [99.0] * 3)
        elif z.startswith("| Taste | -400"):
            versatz = [float(x) for x in t[1:]]
        elif versatz and re.match(r"\| \d+ \|", z):
            toene[int(t[0])] = [None if x == "–" else float(x) for x in t[1:]]
    return tasten, versatz, toene


def bereich(versatz, w):
    n = versatz.index(0.0)
    if w[n] is None:
        return None
    a = b = n
    while a > 0 and w[a - 1] is not None and abs(w[a - 1] - w[a]) <= 60.0:
        a -= 1
    while b + 1 < len(w) and w[b + 1] is not None and abs(w[b + 1] - w[b]) <= 60.0:
        b += 1
    m = 0.5 * (a + b)
    mitte = w[int(m)] if m == int(m) else 0.5 * (w[int(m)] + w[int(m) + 1])
    return w[a], w[b], mitte


for datei in sys.argv[1:]:
    tasten, versatz, toene = lies(datei)
    reihe = sorted(tasten)[:17]
    auf = [sum(1 for n in reihe if tasten[n]["cent"][k] is not None and abs(tasten[n]["cent"][k]) <= 10.0) for k in range(3)]
    weit = max((abs(c), n, k) for n in reihe for k, c in enumerate(tasten[n]["cent"]) if c is not None)
    b = {n: bereich(versatz, toene[n]) for n in reihe}
    mitten = [b[n][2] for n in reihe[2:11] if b[n]]
    spitzen = [tasten[n]["spitze"] for n in reihe]
    laut = [[tasten[n]["pegel"][k] for n in reihe if tasten[n]["pegel"][k] is not None] for k in range(3)]
    neben = [f"{n}{'pmf'[k] if k else 'p'}" for n in reihe for k in range(3) if -40.0 < tasten[n]["neben"][k] < 99.0]
    print(f"{datei.split('_')[-1]}: ±10 Cent {auf[0]}/{auf[1]}/{auf[2]} von {len(reihe)}, groesste {weit[0]:.1f} (Taste {weit[1]})"
          f" | Resonanz zum Ziel Median {median(spitzen):+.0f} ({min(spitzen):+.0f} … {max(spitzen):+.0f})"
          f" | Mitte des klingenden Bereichs, Naturtoene 4–12 {median(mitten):+.1f}"
          f" | Lippe Median {median([b[n][0] for n in reihe if b[n]]):+.0f} / {median([b[n][1] for n in reihe if b[n]]):+.0f}"
          f" | Taste 42 {b[42][0]:+.0f} / {b[42][1]:+.0f}, 49 {b[49][0]:+.0f} / {b[49][1]:+.0f}"
          f" | Pegel dB(A) {max(laut[0]) - min(laut[0]):.1f} / {max(laut[1]) - min(laut[1]):.1f} / {max(laut[2]) - min(laut[2]):.1f}"
          f" | neben {' '.join(neben) or '–'}")
