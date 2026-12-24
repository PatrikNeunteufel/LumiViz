"""Das mitgelieferte Beispiel des Kerns `bar` (S178, Stufe 34g; docs/audio/Instrumente_IC_Konzept.md 34g-6, IK2-8 a:
„je Klasse ein Beispiel <name>_demo“).

    python asset/loop/make_tonebar_loops.py
    python asset/loop/instrument_levels.py --loops
    python asset/loop/instrument_catalog.py

Schreibt `asset/loop/modelled_instruments/bars_demo.lvloop` (seit S182 dort, IL3 a): acht Takte, 96 bpm, zweimal C – Am – F – G. Die ersten vier Takte die
Stabspiele mit Schlaegel (Marimba gebrochen, Vibraphon in Akkorden, Xylophon und Glockenspiel mit der Melodie, die
Roehrenglocken auf der Eins von Takt 1 und 3), die letzten vier die mit Tastatur oder Zunge (Celesta mit der Melodie,
Kalimba gebrochen, die beiden elektrischen Klaviere in Akkorden und im Bass). Keine Spuren (Motor, Bogen und Pedale
kommen mit 31g in den Editor). Je Instrument ein Kanal, Pan nach Lage. Selbst gesetzt, kein fremdes Werk.

Die Lautstaerken sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt = neu, wie
bei `grand_piano`). Kein mitgelieferter Loop wird auf die neuen Instrumente umgestellt (IK2-8 a). Kein Zufall: zwei
Laeufe ergeben dieselbe Datei.
"""

from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

# C – Am – F – G
CHORDS = [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62)]
# (Schritt, Laenge, Hoehe, Anschlag) je Takt; Viertel = 4 Schritte
MELODY = [
    [(0, 4, 76, 0.8), (4, 4, 79, 0.7), (8, 6, 84, 0.85), (14, 2, 83, 0.6)],
    [(0, 4, 81, 0.8), (4, 4, 76, 0.65), (8, 8, 72, 0.7)],
    [(0, 4, 77, 0.8), (4, 4, 81, 0.7), (8, 4, 84, 0.8), (12, 4, 81, 0.65)],
    [(0, 6, 79, 0.8), (6, 2, 77, 0.6), (8, 8, 74, 0.7)],
]


def melody(offset=0):
    return [(t * BAR + s, l, h + offset, a) for t, bar in enumerate(MELODY) for s, l, h, a in bar]


def mallets():
    marimba = per_bar(CHORDS, lambda t, a: [(s, 2, (a[0] - 12, a[1] - 12, a[2] - 12, a[1], a[0], a[2] - 12, a[1] - 12, a[0])[i], 0.8 if i % 2 == 0 else 0.6)
                                             for i, s in enumerate(range(0, 16, 2))])
    vibes = per_bar(CHORDS, lambda t, a: [(0, 8, h, 0.6) for h in a] + [(8, 8, h, 0.5) for h in (a[1], a[2], a[0] + 12)])
    xylophone = melody()
    harmonics_pattern = [(n[0], n[1], n[2] + 12, n[3] * 0.8) for n in melody() if n[2] + 12 <= 96]
    tubes = [(0, 16, 60, 0.7), (2 * BAR, 16, 57, 0.6)]
    return [
        pattern("Marimba", "marimba", marimba, loudness=0.8, pan=-0.3),
        pattern("Vibraphone", "vibraphone", vibes, loudness=0.7, pan=0.2),
        pattern("Xylophone", "xylophone", xylophone, loudness=0.6, pan=0.35),
        pattern("Glockenspiel", "glockenspiel", harmonics_pattern, loudness=0.45, pan=0.5),
        pattern("Tubular bells", "tubular_bells", tubes, loudness=0.55, pan=-0.5),
    ]


def keys():
    celesta = melody()
    kalimba = per_bar(CHORDS, lambda t, a: [(s, 2, (a[0], a[2], a[1], a[2])[i] + 12, 0.7) for i, s in enumerate((0, 4, 8, 12))])
    tine = per_bar(CHORDS, lambda t, a: [(0, 6, h - 12, 0.65) for h in a] + [(8, 6, h - 12, 0.55) for h in a])
    reed = per_bar(CHORDS, lambda t, a: [(0, 4, a[0] - 12, 0.8), (6, 2, a[0] - 5, 0.6), (8, 4, a[0] - 12, 0.7), (12, 4, a[0], 0.6)])
    return [
        pattern("Celesta", "celesta", celesta, loudness=0.6, pan=0.3),
        pattern("Kalimba", "kalimba", kalimba, loudness=0.6, pan=-0.35),
        pattern("Tine piano", "tine_electric_piano", tine, loudness=0.6, pan=-0.1),
        pattern("Reed piano", "reed_electric_piano", reed, loudness=0.7, pan=0.1),
    ]


def bars_demo():
    first, second = mallets(), keys()
    channels = [(m["name"], [(m["name"], 0, 1)]) for m in first] + [(m["name"], [(m["name"], 4, 1)]) for m in second]
    return loop("Bars demo", "Ambient", 96, loudness("modelled_instruments/bars_demo", 0.3), first + second, channels)  # LV1 a


def main():
    (HERE / "modelled_instruments" / "bars_demo.lvloop").write_text(als_text(bars_demo()), encoding="utf-8", newline="\n")
    print("1 tone bar loop")


if __name__ == "__main__":
    main()
