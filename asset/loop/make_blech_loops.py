"""Das mitgelieferte Beispiel des Kerns `lipReed` (S273, Stufe 34m-10, AL1 a; docs/audio/Instrumente_IC_Konzept.md 34m-10,
IK2-8 a: „je Klasse ein Beispiel <name>_demo“).

    python asset/loop/make_blech_loops.py [--wurzel <kopie von asset/loop>]
    python asset/loop/instrument_pegel.py --loops [--wurzel <kopie>]
    python asset/loop/instrument_katalog.py

Schreibt `asset/loop/modelled_instruments/brass_demo.lvloop`: acht Takte, 96 bpm, zweimal B – Gm – Es – F. Die Trompete
spielt die Melodie zweimal, in Takt 3 mit **Growl**, am Ende jeder Phrase mit einem **Fall** (BW1 a, BW2 a). Die Posaune
spielt in den ersten vier Takten offen den Bass, mit einem **Crescendo ueber die Expression am Clip** (an der Lippe ist die
Expression der Blasdruck, SK4 a), in den letzten vier mit dem **Cup-Daempfer** (Schalter-Spur `mute` 2, BW3 a, SR2 a) eine
Gegenstimme in langen Toenen, das Wah des Harmon zum Schluss. Die Toene der Posaune liegen auf ihren spielbaren Tasten (die
Luecke 35–40, NT1 a). Je Muster ein Kanal, Pan nach Lage. Selbst gesetzt, kein fremdes Werk.

Seit S274 (34m-10 nach LR11-2 a) dazu `alphorn_demo.lvloop`: zwei Alphoerner, acht Takte, 66 bpm — die Melodie in den
Naturtoenen 6–16 mit dem „Alphorn-Fa“ (11. Naturton) und gebundenen Abgaengen, ein Anschwellen der Expression je Phrase
am Clip; darunter lange Toene der Naturtoene 4–6 und zum Schluss der 2. Naturton im Piano. Selbst gesetzt.

Die Lautstaerken der Muster sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt =
neu); die Lautstaerke des Loops kommt aus der gemessenen Tafel `loop_lautstaerke.LAUT` (LV1 a). Kein Zufall: zwei Laeufe
ergeben dieselbe Datei.
"""

import argparse
from pathlib import Path

from loop_lautstaerke import laut
from make_examples import TAKT, als_text, loop

HIER = Path(__file__).resolve().parent

FALL, GROWL = 64, 256  # `Artikulation` (Spielweise.hpp)

# (Schritt, Laenge, Hoehe, Anschlag, Artikulationen) je Takt; Viertel = 4 Schritte
MELODIE = [
    [(0, 4, 70, 0.75, 0), (4, 2, 74, 0.6, 0), (6, 2, 77, 0.7, 0), (8, 8, 74, 0.8, 0)],
    [(0, 4, 74, 0.7, 0), (4, 4, 72, 0.6, 0), (8, 4, 70, 0.65, 0), (12, 4, 67, 0.6, 0)],
    [(0, 6, 70, 0.75, 0), (6, 2, 72, 0.6, 0), (8, 4, 75, 0.8, GROWL), (12, 4, 74, 0.65, 0)],
    [(0, 4, 72, 0.7, 0), (4, 4, 69, 0.6, 0), (8, 7, 72, 0.8, FALL)],
]
# der Bass der Posaune: Grundton und Quinte; Es als Es3 (Es2 liegt in der Luecke der Posaune)
BASS = [(46, 53), (43, 50), (51, 58), (41, 48)]
# die Gegenstimme mit Daempfer: je Takt ein langer Ton
GEGEN = [62, 58, 55, 57]


def noten(liste, artikulationen=True, takte=4):
    """Noten als [Schritt, Laenge, Hoehe, Staerke, Saite, Artikulationen] (Saite −1: keine)."""
    aus = []
    for s, l, h, w, art in liste:
        assert 0 <= s and s + l <= takte * TAKT and 21 <= h <= 108 and 0 < w <= 1, (s, l, h, w)
        aus.append([s, l, h, w, -1, art if artikulationen else 0])
    return sorted(aus)


def muster(name, inst, liste, laut_, pan, schalter=None, takte=4):
    m = {"name": name, "kind": "instrument", "bars": takte, "instrument": inst, "volume": laut_, "pan": pan, "mute": False,
         "notes": noten(liste, takte=takte)}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["switches"] = {k: [list(p) for p in v] for k, v in (schalter or {}).items()}
    return m


def brass_demo():
    melodie = [(t * TAKT + s, l, h, w, a) for t, takt in enumerate(MELODIE) for s, l, h, w, a in takt]
    bass = [(t * TAKT + s, l, h, w, 0) for t, (g, q) in enumerate(BASS) for s, l, h, w in ((0, 6, g, 0.75), (8, 4, q, 0.6), (12, 4, g, 0.6))]
    gegen = [(t * TAKT, TAKT, h, 0.65, 0) for t, h in enumerate(GEGEN)]
    trompete = muster("Trumpet", "trumpet", melodie, 0.7, 0.2)
    posaune = muster("Trombone", "trombone", bass, 0.7, -0.25)
    # Cup (2) von Anfang an; im letzten Takt der Harmon (3) mit der Hand zu und nach einem Viertel auf
    gedaempft = muster("Trombone muted", "trombone", gegen, 0.65, -0.15,
                       {"mute": [(0, 2), (3 * TAKT, 3)], "wah": [(3 * TAKT, 0), (3 * TAKT + 4, 1)]})
    kanaele = [("Trumpet", [("Trumpet", 0, 2)]), ("Trombone", [("Trombone", 0, 1)]),
               ("Trombone muted", [("Trombone muted", 4, 1)])]
    daten = loop("Brass demo", "Jazz", 96, laut("modelled_instruments/brass_demo", 0.3),  # LV1 a
                 [trompete, posaune, gedaempft], kanaele)
    # das Crescendo am Clip (in Takten ab dem Beginn des Clips)
    kurven = {"Trombone": [[0.0, 0.4], [4.0, 1.0]]}
    for k in daten["channels"]:
        for c in k["clips"]:
            c["expression"] = kurven.get(c["pattern"], [])
    return daten


# --- das Alphorn (S274, 34m-10 nach LR11-2 a) ---------------------------------------------------------------------------
LEGATO = 16  # `Artikulation` (Spielweise.hpp): gebunden
# die Naturtoene des Alphorns in Fis auf ihren Tasten (LR19 a, LR10 a): Naturton -> Taste
NATURTON = {2: 42, 3: 49, 4: 54, 5: 58, 6: 61, 7: 64, 8: 66, 9: 68, 10: 70, 11: 72, 12: 73, 13: 74, 14: 76, 15: 77, 16: 78}
# die Melodie in Naturtoenen: (Schritt, Laenge, Naturton, Anschlag, gebunden) je Takt; Viertel = 4 Schritte. Zwei Phrasen
# in der Lage 8–16 mit dem „Alphorn-Fa“ (11. Naturton) in Takt 3 und 7, gebundene Abgaenge.
ALPHORN_MELODIE = [
    [(0, 8, 8, 0.6, 0), (8, 4, 10, 0.65, 1), (12, 4, 12, 0.7, 1)],
    [(0, 12, 16, 0.85, 0), (12, 4, 14, 0.65, 1)],
    [(0, 4, 12, 0.7, 0), (4, 4, 11, 0.65, 1), (8, 4, 10, 0.6, 1), (12, 4, 9, 0.6, 1)],
    [(0, 16, 8, 0.6, 0)],
    [(0, 4, 12, 0.7, 0), (4, 4, 14, 0.75, 1), (8, 8, 16, 0.85, 1)],
    [(0, 4, 15, 0.7, 0), (4, 4, 14, 0.65, 1), (8, 8, 12, 0.7, 1)],
    [(0, 4, 11, 0.65, 0), (4, 4, 10, 0.6, 1), (8, 4, 9, 0.6, 1), (12, 4, 8, 0.55, 1)],
    [(0, 4, 6, 0.5, 0), (4, 12, 8, 0.5, 1)],
]
# das zweite Alphorn: je Takt ein langer Ton in der tiefen Lage, zum Schluss der 2. Naturton leise (LR11-2 a)
ALPHORN_TIEF = [(4, 0.5), (6, 0.55), (5, 0.5), (4, 0.45), (6, 0.55), (6, 0.5), (5, 0.45), (2, 0.4)]


def alphorn_demo():
    """Zwei Alphoerner, acht Takte, 66 bpm: die Melodie in den Naturtoenen 6–16, gebunden absteigend, darunter lange
    Toene der Naturtoene 4–6 und zum Schluss der 2. Naturton im Piano. Alle Toene auf den spielbaren Tasten (NT1 a)."""
    oben = [(t * TAKT + s, l, NATURTON[n], w, LEGATO if g else 0)
            for t, takt in enumerate(ALPHORN_MELODIE) for s, l, n, w, g in takt]
    unten = [(t * TAKT, TAKT, NATURTON[n], w, 0) for t, (n, w) in enumerate(ALPHORN_TIEF)]
    melodie = muster("Alphorn 1", "alphorn", oben, 0.7, 0.25, takte=8)
    tief = muster("Alphorn 2", "alphorn", unten, 0.65, -0.25, takte=8)
    kanaele = [("Alphorn 1", [("Alphorn 1", 0, 1)]), ("Alphorn 2", [("Alphorn 2", 0, 1)])]
    daten = loop("Alphorn demo", "Folk", 66, laut("modelled_instruments/alphorn_demo", 0.3), [melodie, tief], kanaele)  # LV1 a
    # ein Anschwellen der Expression in jeder Phrase der Melodie (am Clip, in Takten)
    kurven = {"Alphorn 1": [[0.0, 0.55], [1.0, 1.0], [3.5, 0.6], [4.0, 0.55], [5.0, 1.0], [7.5, 0.5]]}
    for k in daten["channels"]:
        for c in k["clips"]:
            c["expression"] = kurven.get(c["pattern"], [])
    return daten


def main():
    teile = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    teile.add_argument("--wurzel", default=str(HIER), help="Ordner asset/loop (oder eine Kopie)")
    ziel = Path(teile.parse_args().wurzel) / "modelled_instruments"
    ziel.mkdir(parents=True, exist_ok=True)
    (ziel / "brass_demo.lvloop").write_text(als_text(brass_demo()), encoding="utf-8", newline="\n")
    (ziel / "alphorn_demo.lvloop").write_text(als_text(alphorn_demo()), encoding="utf-8", newline="\n")
    print("2 Loops des Blechs")


if __name__ == "__main__":
    main()
