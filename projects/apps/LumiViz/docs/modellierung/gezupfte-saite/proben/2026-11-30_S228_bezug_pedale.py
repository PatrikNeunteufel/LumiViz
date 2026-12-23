"""S228, 34k-7d-6 — die Bezugsdatei des Pruefstands fuer die Pedale der Harfe im Kern `pluckedString` (PD1 a bis PD4 a).

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_pedale.txt`.

Rechnung und Spalten wie `2026-11-30_S227_bezug_mitschwingen.py`, dazu je Fall `pedale` (C D E F G A H). Die Saite der Note nach
dem Diagramm (PD3 a: ♮ vor ♯ vor ♭, sonst die Saite der Taste mit eigenem Pedal), die mitschwingenden Saiten die, deren Ton 0, 5
oder 7 Halbtoene modulo 12 von der Note liegt (PD2 a). Der Stegpunkt: die Taste, wenn es die Saite der Taste ist (KQ22 a), sonst
die weisse Taste der Saite (dieselbe Oese).

Dazu je Stegpunkt `punktfilter`: dieselbe Rechnung mit dem Filter der Tafel `werte/zupf_umlauf.json` statt des genauen Umlaufs
(`2026-11-30_S228_pedale_einklang.py`) — nach einer neuen Tafel neu schreiben. Grund: zwei Saiten im Einklang haengen an
Zehntel-Cent (+-0,15 Cent bewegen einzelne Punkte um bis 3,4 dB), die Abweichung des Kerns vom genauen Umlauf ist dort die des
Filters, nicht der Schleife.
"""
import importlib.util
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("mitschwingen", P / "2026-11-30_S227_bezug_mitschwingen.py")
bm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bm)
dg, ps, hm = bm.dg, bm.ps, bm.dg.hm
STAMM = [0, 2, 4, 5, 7, 9, 11]
FAELLE = {  # Name -> (Taste, Pedale C D E F G A H)
    "harfe_51_esdur": (51, (0, 0, -1, 0, 0, -1, -1)),
    "harfe_59_cesdur": (59, (-1, -1, -1, -1, -1, -1, -1)),
    "harfe_63_dim7": (63, (0, 1, -1, 1, -1, 0, 1)),
    "harfe_48_ganzton": (48, (0, 0, 0, 1, 1, 1, 1)),
    "harfe_61_cdur": (61, (0, 0, 0, 0, 0, 0, 0)),
}


def fall(name):
    taste, pedale = FAELLE[name]
    alle = {t + 1: (sa, L) for t, sa, L in hm.saiten()}      # weisse Taste -> Werte, Laenge in ♮
    ped = {n: pedale[STAMM.index(n % 12)] for n in alle}
    spielt = next(((taste - p, p) for p in (0, 1, -1) if taste - p in alle and ped[taste - p] == p), None)
    if spielt is None:
        spielt = (taste, 0) if taste in alle else (taste - 1, 1)

    def eintrag(nat, p):
        eigene = not (p == 0 or (p == 1 and (nat + 1) % 12 not in STAMM) or (p == -1 and nat == min(alle)))
        sa, L = alle[nat]
        return sa, L * 2 ** (-p / 12), nat if eigene else nat + p
    reihe = [eintrag(*spielt)] + [eintrag(n, ped[n]) for n in sorted(alle)
                                  if n != spielt[0] and (n + ped[n] - taste) % 12 in (0, 5, 7)]
    L = reihe[0][1]
    return "concert_harp", reihe, 1, 0.36 * L, 0.004, 25.0, 0.0075, 2.0, taste


def main():
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_pedale.txt"
    aus = ["# Bezug des Kerns pluckedString mit den Pedalen der Harfe (34k-7d-6, S228) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-11-30_S228_bezug_pedale.py; Spalten wie zupf_mitschwingen.txt,",
           "# dazu pedale <C> <D> <E> <F> <G> <A> <H>; punktfilter <taste> <dB 0-1 s> <1-3 s> (mit dem Filter der Tafel statt genau)"]
    spec = importlib.util.spec_from_file_location("einklang", P / "2026-11-30_S228_pedale_einklang.py")
    ek = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ek)
    dg.fall = fall
    w = ps.frequenzen()
    for name, (_, pedale) in FAELLE.items():
        davor = len(aus)
        bm.rechne(name, w, aus)
        aus.insert(davor + 1, "pedale " + " ".join(str(p) for p in pedale))
        aus += [f"punktfilter {t} {bm.zahl(a)} {bm.zahl(b)}" for t, a, b in ek.rechne(name, w, "filter")]
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
