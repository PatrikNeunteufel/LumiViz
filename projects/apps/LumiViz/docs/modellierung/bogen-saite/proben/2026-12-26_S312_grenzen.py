# S312 (36-3): Grenzen des Helmholtz-Bereichs aus einem klassifizierten Raster (beta x Kraft) und Vergleich mit Sollgeraden.
# Je Spalte (beta): der laengste zusammenhaengende Block von H; untere Grenze = geometrisches Mittel zwischen der untersten
# H-Zelle des Blocks und der Zelle darunter, obere Grenze entsprechend. Liegt der Block am Rand des Rasters, gilt die Grenze
# als "ausserhalb" (nicht in der Anpassung). Anpassung F = a * beta^p im Doppellogarithmus.
# Aufruf: python 2026-12-26_S312_grenzen.py <praefix>_klassen.npz [beta_von beta_bis]
import sys

import numpy as np


def block(spalte):
    best, start, n = (0, -1), None, len(spalte)
    for i in range(n + 1):
        h = i < n and spalte[i] == "H"
        if h and start is None:
            start = i
        if not h and start is not None:
            if i - start > best[0]:
                best = (i - start, start)
            start = None
    return best  # (Laenge, Start)


def grenzen(betas, kraefte, k):
    unten, oben = [], []
    for ib, b in enumerate(betas):
        laenge, start = block(k[ib])
        if laenge < 2:
            unten.append(np.nan)
            oben.append(np.nan)
            continue
        ende = start + laenge - 1
        unten.append(np.sqrt(kraefte[start] * kraefte[start - 1]) if start > 0 else -kraefte[0])
        oben.append(np.sqrt(kraefte[ende] * kraefte[ende + 1]) if ende < len(kraefte) - 1 else -kraefte[-1])
    return np.array(unten), np.array(oben)


def gerade(betas, werte, von, bis):
    m = np.isfinite(werte) & (werte > 0) & (betas >= von) & (betas <= bis)
    if m.sum() < 3:
        return None
    p = np.polyfit(np.log(betas[m]), np.log(werte[m]), 1)
    rest = np.log(werte[m]) - np.polyval(p, np.log(betas[m]))
    return np.exp(p[1]), p[0], int(m.sum()), float(np.std(rest))


def main():
    d = np.load(sys.argv[1])
    betas, kraefte, k = d["betas"], d["kraefte"], d["klassen"]
    von = float(sys.argv[2]) if len(sys.argv) > 2 else betas[0]
    bis = float(sys.argv[3]) if len(sys.argv) > 3 else betas[-1]
    unten, oben = grenzen(betas, kraefte, k)
    print("  beta   unten    oben   (negativ: Block reicht bis an den Rand des Rasters)")
    for b, u, o in zip(betas, unten, oben):
        print(f"{b:6.4f} {u:7.3f} {o:7.3f}")
    for name, w in (("untere Grenze", unten), ("obere Grenze", oben)):
        g = gerade(betas, w, von, bis)
        if g:
            print(f"{name}: F = {g[0]:.4g} * beta^{g[1]:.3f}  ({g[2]} Spalten, Streuung Faktor {np.exp(g[3]):.2f}); "
                  f"bei beta 0,05: {g[0] * 0.05 ** g[1]:.3f} N, bei 0,1: {g[0] * 0.1 ** g[1]:.3f} N")
        else:
            print(f"{name}: zu wenige Spalten im Raster")
    anteil = np.mean(k == "H")
    print(f"Anteil H im Raster: {100 * anteil:.1f} %")


if __name__ == "__main__":
    main()
