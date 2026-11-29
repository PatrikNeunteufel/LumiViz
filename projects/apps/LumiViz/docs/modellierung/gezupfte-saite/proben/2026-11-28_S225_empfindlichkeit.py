"""S225, SU1 a — wie stark haengt die Lautheit am Hoerort an der Lage der Teiltoene? (Cembalo 84, dazu die Nachbarn im Bezug)

Aufruf (vom Projekt-Root):  python -X utf8 -B <dieses Skript> [<fall> ...]        (ohne Faelle: cembalo_84, cembalo_60, harfe_91, gitarre_83)

Nur der Bezug, keine Schleife: je Fall die Lautheit am Hoerort, wenn die ganze Saite um -3 ... +3 Cent verstimmt wird (die Zugkraft
der Saite skaliert). Bleibt die Lautheit gleich, ist sie unempfindlich gegen die Schwelle von UL2 a (3 Cent); springt sie, haengt
sie an schmalen Moden des Koerpers. Dazu je Band die Zahl, die mittlere Breite und der mittlere Abstand der Moden.

GH1 a: dieselbe Reihe mit geglaetteter Abstrahlung (`bz.glatte_abstrahlung`, |H|^2 ueber 1/3 Oktave), dazu je der Pegel
1-2 s gegen 0-0,4 s. Ergebnis: `2026-11-28_S225_empfindlichkeit.txt`.
"""
import importlib.util
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("lautheit", P / "2026-11-28_S225_cembalo_lautheit.py")
cl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cl)
bz, ps = cl.bz, cl.ps

CENT = [-3.0, -2.0, -1.0, -0.5, 0.0, 0.5, 1.0, 2.0, 3.0]


def lautheit_verstimmt(instrument, taste, stufe, w, cent):
    original = bz.eingaben

    def verstimmt(*a):
        t = list(original(*a))
        # Verstimmung ueber die Laenge: kuerzer = hoeher, alle Teiltoene gleich (Zug und Biegesteife bleiben, die Steife aendert
        # sich mit 1/L^2 um das Doppelte der Cent, hier ohne Belang)
        t[1] = [L * 2.0 ** (-cent / 1200.0) for L in t[1]]
        return tuple(t)

    bz.eingaben = verstimmt
    try:
        kraft, Hz = cl.bezugskraft(instrument, taste, stufe, w)
    finally:
        bz.eingaben = original
    werte = []
    for H in (Hz, bz.glatte_abstrahlung(Hz, w)):
        p = cl.druck(kraft, H)
        werte += [ps.momentary_max(p), ps.rms_db(p, 1, 2) - ps.rms_db(p, ps.VORLAUF, ps.VORLAUF + 0.4)]
    return np.array(werte), Hz


def main():
    namen = sys.argv[1:] or ["cembalo_84", "cembalo_60", "harfe_91", "gitarre_83"]
    w = ps.frequenzen()
    faelle = {f[0]: f for f in bz.faelle()}
    for name in namen:
        _, instrument, taste, stufe = faelle[name]
        print(f"{name}: der Bezug bei Verstimmung (gegen 0 Cent)", flush=True)
        werte = {}
        for c in CENT:
            werte[c], Hz = lautheit_verstimmt(instrument, taste, stufe, w, c)
        for j, was in enumerate(("am Hoerort, Lautheit LU", "am Hoerort, 1-2 s gegen 0-0,4 s dB", "geglaettet, Lautheit LU", "geglaettet, 1-2 s gegen 0-0,4 s dB")):
            print(f"    {was:36} " + "  ".join(f"{c:+.1f}: {werte[c][j] - werte[0.0][j]:+.3f}" for c in CENT), flush=True)
        kp = ps.lade_koerper(bz.KOERPER[instrument])
        f, eta = np.asarray(kp["f"]), np.asarray(kp["eta"])
        for lo, hi in [(2000, 4000), (4000, 8000), (8000, 12000), (12000, 20000)]:
            m = (f >= lo) & (f < hi)
            if m.any():
                print(f"    {lo}-{hi} Hz: {m.sum()} Moden, Breite (eta f) im Mittel {np.mean(eta[m] * f[m]):.1f} Hz, Abstand {(hi - lo) / m.sum():.1f} Hz")


if __name__ == "__main__":
    main()
