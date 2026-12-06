"""Das mitgelieferte Beispiel des Kerns `pluckedString` (S244, Stufe 34k-10; docs/audio/Instrumente_IC_Konzept.md 34k-10,
IK2-8 a: „je Klasse ein Beispiel <name>_demo“).

    python asset/loop/make_zupf_loops.py [--wurzel <kopie von asset/loop>]
    python asset/loop/instrument_pegel.py --loops [--wurzel <kopie>]
    python asset/loop/instrument_katalog.py

Schreibt `asset/loop/modelled_instruments/plucked_strings_demo.lvloop`: acht Takte, 92 bpm, zweimal Am – Dm – E – Am,
alle fuenf Zupfinstrumente. Durchgehend die Harfe mit Arpeggien in Achteln (die Lage des Basses) und das Cembalo mit
Akkorden auf 1 und 3. Die ersten vier Takte spielt die **Laute** die Melodie, in Takt 3 mit einem **Bend** um einen Ganzton
auf die Quinte von E; die letzten vier schlaegt die **Gitarre** die Akkorde (D D U U D U aus der Hand des Strum,
`halfBeat`) und die **Oud** spielt eine Linie mit Pull-off und Slide. Jede Note von Laute, Gitarre und Oud liegt fest auf
einer Saite (Tabs; die Saite ab der tiefsten wie `Note::saite`, der Satz aus dem Kern: `InstrumentModels/src/zupf/Saiten.cpp`).
Je Muster ein Kanal, Pan nach Lage. Selbst gesetzt, kein fremdes Werk.

Die Lautstaerken der Muster sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt =
neu); die Lautstaerke des Loops kommt aus der gemessenen Tafel `loop_lautstaerke.LAUT` (LV1 a). Kein mitgelieferter Loop
wird auf die neuen Instrumente umgestellt (IK2-8 a). Kein Zufall: zwei Laeufe ergeben dieselbe Datei.
"""

import argparse
import json
from pathlib import Path

from loop_lautstaerke import laut
from make_examples import TAKT, als_text, je_takt, loop, muster

HIER = Path(__file__).resolve().parent

LEGATO, SLIDE = 16, 32  # `Artikulation` (Spielweise.hpp)
# Am – Dm – E – Am
AKKORDE = [(57, 60, 64), (57, 62, 65), (56, 59, 64), (57, 60, 64)]
ARPEGGIO = [(45, 52, 57, 60, 64, 60, 57, 52), (38, 45, 50, 53, 57, 53, 50, 45), (40, 47, 52, 56, 59, 56, 52, 47),
            (45, 52, 57, 60, 64, 60, 57, 52)]
BASS = [45, 38, 40, 45]

# Laute (leer 38 41 43 48 53 57 62 67): (Schritt, Laenge, Hoehe, Staerke, Saite[, Artikulationen[, Bend]])
LAUTE = [
    (0, 4, 64, 0.8, 6), (4, 2, 60, 0.65, 5), (6, 2, 62, 0.7, 6), (8, 4, 64, 0.8, 6), (12, 4, 69, 0.85, 7),
    (16, 6, 65, 0.85, 6), (22, 2, 64, 0.65, 6), (24, 4, 62, 0.75, 6), (28, 4, 57, 0.7, 5),
    (32, 4, 59, 0.8, 5), (36, 2, 56, 0.65, 4), (38, 2, 59, 0.7, 5), (40, 8, 62, 0.85, 6, 0, [[0.0, 0.0], [0.3, 2.0]]),
    (48, 6, 60, 0.8, 5), (54, 2, 59, 0.65, 5), (56, 8, 57, 0.8, 5),
]
# Gitarre (leer 40 45 50 55 59 64): die Griffe (Hoehe, Saite)
GRIFFE = [[(45, 1), (52, 2), (57, 3), (60, 4), (64, 5)],
          [(50, 2), (57, 3), (62, 4), (65, 5)],
          [(40, 0), (47, 1), (52, 2), (56, 3), (59, 4), (64, 5)],
          [(45, 1), (52, 2), (57, 3), (60, 4), (64, 5)]]
SCHLAG = [(0, 4, 0.8), (4, 2, 0.65), (6, 4, 0.6), (10, 2, 0.55), (12, 2, 0.7), (14, 2, 0.55)]  # D D U U D U
# Oud (leer 36 41 45 50 55 60, bundlos)
OUD = [
    (0, 4, 57, 0.8, 4), (4, 4, 60, 0.75, 5), (8, 2, 59, 0.7, 4), (10, 2, 57, 0.7, 4, LEGATO), (12, 4, 52, 0.75, 3),
    (16, 4, 53, 0.8, 3), (20, 4, 57, 0.75, 4), (24, 4, 62, 0.8, 5), (28, 4, 60, 0.7, 5),
    (32, 4, 59, 0.8, 4), (36, 4, 56, 0.75, 4, SLIDE), (40, 4, 52, 0.7, 3), (44, 4, 56, 0.7, 4),
    (48, 8, 57, 0.85, 4), (56, 8, 45, 0.8, 2),
]


def datei(name):
    return json.loads((HIER / "instruments" / (name + ".lvinst")).read_text(encoding="utf-8"))


def umfang(name):
    for schicht in datei(name).get("layers", []):
        werte = schicht.get("coreParams")
        if werte:
            def wert(k):
                v = werte[k]
                return int(v["value"] if isinstance(v, dict) else v)
            return wert("noteMin"), wert("noteMax")
    raise SystemExit(f"{name}: keine Kern-Schicht")


def saiten_muster(name, inst, noten, laut_, pan):
    """Ein Instrument-Muster mit Saiten (Tabs): `noten` wie `LAUTE`; Saitenwahl und Strum aus der Datei des Instruments."""
    lo, hi = umfang(inst)
    zeilen = []
    for n in noten:
        schritt, laenge, hoehe, staerke, saite = n[:5]
        art = n[5] if len(n) > 5 else 0
        bend = n[6] if len(n) > 6 else None
        assert 0 <= schritt and schritt + laenge <= 4 * TAKT and lo <= hoehe <= hi and 0 < staerke <= 1, (name, n)
        zeile = [schritt, laenge, hoehe, staerke, saite, art]
        if bend:
            zeile.append(bend)
        zeilen.append(zeile)
    saiten = datei(inst)["strings"]
    return {"name": name, "kind": "instrument", "bars": 4, "instrument": inst, "volume": laut_, "pan": pan, "mute": False,
            "notes": sorted(zeilen), "stringChoice": saiten["stringChoice"], "strum": saiten["strum"]}


def gitarre():
    noten = []
    for takt, griff in enumerate(GRIFFE):
        for schritt, laenge, staerke in SCHLAG:
            noten += [(takt * TAKT + schritt, laenge, h, staerke, s) for h, s in griff]
    return noten


def plucked_strings_demo():
    harfe = muster("Harp", "concert_harp", je_takt(ARPEGGIO, lambda t, a: [(2 * i, 2, h, 0.8 if i == 0 else 0.6) for i, h in enumerate(a)]),
                   laut=0.6, pan=-0.3)
    cembalo = muster("Harpsichord", "harpsichord",
                     je_takt(range(4), lambda t, _: [(0, 4, BASS[t], 0.75)] + [(s, 4, h, 0.6) for s in (0, 8) for h in AKKORDE[t]]),
                     laut=0.45, pan=0.3)
    laute = saiten_muster("Lute", "lute", LAUTE, 0.75, -0.1)
    gitarre_ = saiten_muster("Guitar", "classical_guitar", gitarre(), 0.55, 0.2)
    oud = saiten_muster("Oud", "oud", OUD, 0.75, -0.15)
    kanaele = [("Harp", [("Harp", 0, 2)]), ("Harpsichord", [("Harpsichord", 0, 2)]), ("Lute", [("Lute", 0, 1)]),
               ("Guitar", [("Guitar", 4, 1)]), ("Oud", [("Oud", 4, 1)])]
    return loop("Plucked strings demo", "Folk", 92, laut("modelled_instruments/plucked_strings_demo", 0.3),  # LV1 a
                [harfe, cembalo, laute, gitarre_, oud], kanaele)


def main():
    teile = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    teile.add_argument("--wurzel", default=str(HIER), help="Ordner asset/loop (oder eine Kopie)")
    ziel = Path(teile.parse_args().wurzel) / "modelled_instruments"
    ziel.mkdir(parents=True, exist_ok=True)
    (ziel / "plucked_strings_demo.lvloop").write_text(als_text(plucked_strings_demo()), encoding="utf-8", newline="\n")
    print("1 Loop der Zupfinstrumente")


if __name__ == "__main__":
    main()
