# S312 (36-3): den Stapel der G-Saiten-Raster auswerten (je Gesetz: vier Abtastraten, drei Bogengeschwindigkeiten, schneller Anstrich).
# Eingabe: Ordner mit s_G2_<gesetz>_<fall>.{tsv,_klassen.npz} aus "pruefstand raster" und "…_raster_auswerten.py".
# Ausgabe (Text): je Gesetz
#   - Anteil Helmholtz im Raster und Uebereinstimmung mit den gemessenen Grenzlinien (van Walstijn u. a. 2026, Abb. 10 links)
#   - Einsatz: Zeit vom ersten Gleiten bis jede Periode genau eine Gleitphase hat, an den Punkten, die Helmholtz erreichen;
#     Anteil innerhalb von 90 ms oder 18 Perioden (das laengere; BO4 a)
#   - Raten: Anteil der Zellen mit gleicher Gruppe (H / S / sonst) wie bei 192 kHz
#   - Bogengeschwindigkeit: untere Grenze des Helmholtz-Bereichs bei 0,05 / 0,1 / 0,2 m/s
#   - Rechenzeit des ganzen Laufs (Saite und Reibung) in Prozent der Echtzeit
# Aufruf: python 2026-12-26_S312_stapel_auswerten.py <ordner>
import os
import sys

import numpy as np

GESETZE = ("klassisch", "rekonstruiert", "thermisch")


def lies(ordner, name):
    pfad = os.path.join(ordner, name)
    with open(pfad + ".tsv", encoding="utf-8") as f:
        kopf = dict(p.split("=") for p in f.readline().strip("# \n").split())
        spalten = f.readline().strip().split("\t")
        z = np.array([[float(v) for v in zeile.split("\t")] for zeile in f.read().strip().split("\n")])
    d = np.load(pfad + "_klassen.npz")
    nb, nk = d["klassen"].shape
    t = {s: z[:, i].reshape(nb, nk) for i, s in enumerate(spalten)}
    return kopf, d["betas"], d["kraefte"], d["klassen"], t


def gruppe(k):
    g = np.full(k.shape, "x", dtype="<U1")
    g[k == "H"] = "H"
    g[k == "S"] = "S"
    return g


def linien(betas, kraefte, k):
    unten = 7.29e-3 * betas ** -1.602
    oben = 0.106 * betas ** -1.586
    m = betas < 0.15
    soll = (kraefte[None, :] >= unten[:, None]) & (kraefte[None, :] <= oben[:, None])
    return np.mean((k == "H")[m] == soll[m])


def untere_grenze(betas, kraefte, k, von=0.05, bis=0.13):
    """Median ueber die Spalten: unterste Kraft, ab der mindestens drei von vier folgenden Zellen Helmholtz sind, mal beta^1,6"""
    werte = []
    for ib, b in enumerate(betas):
        if not von <= b <= bis:
            continue
        h = (k[ib] == "H").astype(int)
        for ik in range(len(kraefte) - 3):
            if h[ik] and h[ik : ik + 4].sum() >= 3:
                if ik > 0:
                    werte.append(np.sqrt(kraefte[ik] * kraefte[ik - 1]) * b ** 1.6)
                break
    return (np.median(werte), len(werte)) if werte else (np.nan, 0)


def main():
    ordner = sys.argv[1]
    for g in GESETZE:
        print(f"== {g}")
        ref = lies(ordner, f"s_G2_{g}_fs192000")
        for fs in (44100, 48000, 96000, 192000):
            kopf, betas, kraefte, k, t = lies(ordner, f"s_G2_{g}_fs{fs}")
            f0, dauer = float(kopf["f0"]), float(kopf["dauer"])
            m = betas < 0.15
            hel = k == "H"
            warte = t["einsatz"] - t["erster_schlupf"]
            gut = hel & (t["einsatz"] >= 0)
            grenze = max(0.09, 18.0 / f0)
            schnell = np.mean(warte[gut] <= grenze) if gut.any() else np.nan
            echt = 100.0 * t["sekunden"].sum() / (k.size * dauer)
            gleich = np.mean(gruppe(k) == gruppe(ref[3]))
            print(f"  fs {fs:6d}: Helmholtz {100 * hel[m].mean():5.1f} % (beta < 0,15); gegen Messlinien {100 * linien(betas, kraefte, k):5.1f} %; "
                  f"gleich wie 192 kHz {100 * gleich:5.1f} %; Einsatz innerhalb {grenze * 1e3:.0f} ms an {100 * schnell:5.1f} % der H-Punkte "
                  f"(Median {np.median(warte[gut]) * f0 if gut.any() else float('nan'):.1f} Perioden); Rechenzeit {echt:5.2f} % Echtzeit")
        kopf, betas, kraefte, k, t = lies(ordner, f"s_G2_{g}_schnell")
        f0 = float(kopf["f0"])
        hel = k == "H"
        warte = t["einsatz"] - t["erster_schlupf"]
        gut = hel & (t["einsatz"] >= 0)
        grenze = max(0.09, 18.0 / f0)
        print(f"  Anstrich 2 m/s^2 (48 kHz): Helmholtz {100 * hel[betas < 0.15].mean():5.1f} %; Einsatz innerhalb {grenze * 1e3:.0f} ms an "
              f"{100 * np.mean(warte[gut] <= grenze) if gut.any() else float('nan'):5.1f} % der H-Punkte (Median {np.median(warte[gut]) * f0 if gut.any() else float('nan'):.1f} Perioden)")
        zeile = []
        for name, vb in (("vb0.05", 0.05), ("fs48000", 0.1), ("vb0.2", 0.2)):
            kopf, betas, kraefte, k, t = lies(ordner, f"s_G2_{g}_{name}")
            u, n = untere_grenze(betas, kraefte, k)
            zeile.append(f"{vb} m/s: {u * 0.1 ** -1.6:.3f} N ({n} Spalten, Helmholtz {100 * (k == 'H')[betas < 0.15].mean():.0f} %)")
        print("  untere Grenze, auf beta 0,1 umgerechnet: " + "; ".join(zeile))


if __name__ == "__main__":
    main()
