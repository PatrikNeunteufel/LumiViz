# S312 (36-3): Einsatz der Helmholtz-Bewegung aus der Stegkraft des ganzen Laufs, mit derselben Regime-Erkennung wie fuer den
# gehaltenen Ton (gleitendes Fenster von 8 Perioden, Schritt 2 Perioden).
# Einsatz = Anfang des ersten Fensters, ab dem bis zum Ende jedes Fenster Helmholtz zeigt, gemessen vom ersten Gleiten.
# Schwelle BO4 a: 90 ms oder 18 Perioden, das laengere.
# Eingabe: <praefix>.tsv und <praefix>_ganz.f32 aus "pruefstand raster ... ganz=1".
# Aufruf: python 2026-12-26_S312_einsatz.py <praefix> [<praefix> ...]
import importlib.util
import os
import sys

import numpy as np

hier = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("regime", os.path.join(hier, "2026-12-26_S312_regime.py"))
regime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(regime)


def einsatz(x, rate, f0, beta, vb, z0):
    T0 = rate / f0
    breite, schritt = int(8 * T0), int(2 * T0)
    letzte_nicht = -1
    n_fenster = 0
    for a in range(0, len(x) - breite, schritt):
        k = regime.klassifiziere(x[a : a + breite], rate, f0, beta, vb, z0)
        if k != "H":
            letzte_nicht = a
        n_fenster += 1
    if letzte_nicht + schritt >= len(x) - breite - 2 * schritt:
        return None                      # am Ende kein Helmholtz
    return (letzte_nicht + schritt) / rate if letzte_nicht >= 0 else 0.0


def main():
    for praefix in sys.argv[1:]:
        with open(praefix + ".tsv", encoding="utf-8") as f:
            kopf = dict(p.split("=") for p in f.readline().strip("# \n").split())
            spalten = f.readline().strip().split("\t")
            z = np.array([[float(v) for v in zeile.split("\t")] for zeile in f.read().strip().split("\n")])
        rate, f0, z0, vb = float(kopf["ganzrate"]), float(kopf["f0"]), float(kopf["Z0"]), float(kopf["vb"])
        n = int(kopf["nganz"])
        ganz = np.fromfile(praefix + "_ganz.f32", dtype=np.float32).reshape(len(z), n)
        schlupf = z[:, spalten.index("erster_schlupf")]
        grenze = max(0.09, 18.0 / f0)
        warte = []
        for i in range(len(z)):
            e = einsatz(ganz[i].astype(float), rate, f0, z[i, 2], vb, z0)
            if e is None or schlupf[i] < 0:
                continue
            warte.append(max(0.0, e - schlupf[i]))
        warte = np.array(warte)
        if len(warte) == 0:
            print(f"{os.path.basename(praefix)}: kein Punkt endet in Helmholtz")
            continue
        print(f"{os.path.basename(praefix)}: {len(warte)} von {len(z)} Punkten enden in Helmholtz; Einsatz innerhalb {grenze * 1e3:.0f} ms an "
              f"{100 * np.mean(warte <= grenze):.1f} %; Median {np.median(warte) * f0:.1f} Perioden, 90. Perzentil {np.percentile(warte, 90) * f0:.1f} Perioden")


if __name__ == "__main__":
    main()
