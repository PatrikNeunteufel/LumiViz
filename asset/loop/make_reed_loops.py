"""Das mitgelieferte Beispiel des Kerns `freeReed` (S192, Stufe 34j-9; docs/audio/Instrumente_IC_Konzept.md 34j-9, IK2-8 a:
„je Klasse ein Beispiel <name>_demo“).

    python asset/loop/make_reed_loops.py [--wurzel <kopie von asset/loop>]
    python asset/loop/instrument_levels.py --loops [--wurzel <kopie>]
    python asset/loop/instrument_catalog.py

Schreibt `asset/loop/modelled_instruments/free_reeds_demo.lvloop`: acht Takte, 104 bpm, zweimal Am – Dm – E – Am. Die
ersten vier Takte das Akkordeon (Musette: zwei Choere gegeneinander verstimmt) mit der Melodie und auf der Bass-Seite
(unter F3: Grundton und Quinte auf 1 und 3, der Akkord in der Lage des Basses auf 2 und 4), dazu das Harmonium mit
liegenden Akkorden; die letzten vier die Melodica mit der Melodie und die Mundharmonika mit Akkorden auf den Achteln
dazwischen, Bass und Harmonium laufen weiter. **Crescendo ueber die Expression am Clip** (ZV3 a: an einer Zunge ist die
Expression der Wind): das Harmonium schwillt ueber sechs Takte von 0,3 auf 1 an, der Bass ueber den ersten Takt von 0,5.
Keine Spuren am Muster (der Balgwechsel als Spur kommt mit 31g). Je Muster ein Kanal, Pan nach Lage. Selbst gesetzt,
kein fremdes Werk.

Die Lautstaerken der Muster sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt =
neu); die Lautstaerke des Loops kommt aus der gemessenen Tafel `loop_lautstaerke.LAUT` (LV1 a). Kein mitgelieferter Loop
wird auf die neuen Instrumente umgestellt (IK2-8 a). Kein Zufall: zwei Laeufe ergeben dieselbe Datei.
"""

import argparse
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

# Am – Dm – E – Am, die rechte Hand ueber F3 (die Bass-Seite des Akkordeons liegt darunter, `bassBelow` 53)
CHORDS = [(57, 60, 64), (57, 62, 65), (56, 59, 64), (57, 60, 64)]
# (Grundton, Quinte, Akkord) auf der Bass-Seite
BASS = [(45, 40, (48, 52)), (38, 45, (45, 50)), (40, 35, (44, 47)), (45, 40, (48, 52))]
# (Schritt, Laenge, Hoehe, Anschlag) je Takt; Viertel = 4 Schritte
MELODY = [
    [(0, 4, 76, 0.8), (4, 2, 72, 0.6), (6, 2, 74, 0.65), (8, 4, 76, 0.75), (12, 4, 81, 0.8)],
    [(0, 6, 77, 0.8), (6, 2, 76, 0.6), (8, 4, 74, 0.7), (12, 4, 69, 0.6)],
    [(0, 4, 71, 0.75), (4, 2, 68, 0.6), (6, 2, 71, 0.65), (8, 4, 76, 0.8), (12, 4, 74, 0.65)],
    [(0, 6, 72, 0.8), (6, 2, 71, 0.6), (8, 8, 69, 0.75)],
]


def melody():
    return [(t * BAR + s, l, h, a) for t, bar in enumerate(MELODY) for s, l, h, a in bar]


def bass():
    notes = []
    for t, (reason, fifth, akk) in enumerate(BASS):
        notes += [(t * BAR, 3, reason, 0.8), (t * BAR + 8, 3, fifth, 0.7)]
        notes += [(t * BAR + s, 2, h, 0.55) for s in (4, 12) for h in akk]
    return notes


def free_reeds_demo():
    accordion = pattern("Accordion", "accordion", melody(), loudness=0.7, pan=-0.1)
    accordion_bass = pattern("Accordion bass", "accordion", bass(), loudness=0.6, pan=-0.25)
    harmonium = pattern("Harmonium", "harmonium", per_bar(CHORDS, lambda t, a: [(0, 16, h, 0.6) for h in a]), loudness=0.5, pan=0.3)
    melodica = pattern("Melodica", "melodica", melody(), loudness=0.65, pan=0.15)
    harmonica = pattern("Harmonica", "harmonica",
                       per_bar(CHORDS, lambda t, a: [(s, 2, h + 12, 0.55) for s in (2, 6, 10, 14) for h in a]), loudness=0.5, pan=-0.3)
    channels = [("Accordion", [("Accordion", 0, 1)]), ("Accordion bass", [("Accordion bass", 0, 2)]),
               ("Harmonium", [("Harmonium", 0, 2)]), ("Melodica", [("Melodica", 4, 1)]), ("Harmonica", [("Harmonica", 4, 1)])]
    data = loop("Free reeds demo", "Folk", 104, loudness("modelled_instruments/free_reeds_demo", 0.3),  # LV1 a
                 [accordion, accordion_bass, harmonium, melodica, harmonica], channels)
    # das Crescendo am Clip (in Takten ab dem Beginn des Clips; seit Fassung 12 gelesen)
    curves = {"Harmonium": [[0.0, 0.3], [6.0, 1.0]], "Accordion bass": [[0.0, 0.5], [1.0, 1.0]]}
    for k in data["channels"]:
        for c in k["clips"]:
            c["expression"] = curves.get(c["pattern"], [])
    return data


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--wurzel", default=str(HERE), help="folder asset/loop (or a copy)")
    target_path = Path(parts.parse_args().wurzel) / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    (target_path / "free_reeds_demo.lvloop").write_text(als_text(free_reeds_demo()), encoding="utf-8", newline="\n")
    print("1 reed loop")


if __name__ == "__main__":
    main()
