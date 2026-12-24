"""Das mitgelieferte Beispiel der Klasse 1 ohne Fluegel (S181, Stufe 34i; docs/audio/Instrumente_IC_Konzept.md 34i-6,
IK2-8 a: „je Klasse ein Beispiel <name>_demo“, KL2 a: `keys_demo`).

    python asset/loop/make_family1_loops.py
    python asset/loop/instrument_levels.py --loops
    python asset/loop/instrument_catalog.py

Schreibt `asset/loop/modelled_instruments/keys_demo.lvloop` (seit S182 dort, IL3 a): acht Takte, 104 bpm, zweimal F – Dm – Bb – C mit leichtem Swing. Die ersten
vier Takte die Klaviere mit Hammer (das Upright in Akkorden und Bass, das Honky-tonk mit der Melodie eine Oktave hoeher),
die letzten vier die elektrischen (der CP-70 in Akkorden, das Clavinet modal mit einem Riff in Sechzehnteln). Keine
Spuren (Pedale, Daempferschieber und Tonabnehmer kommen mit 31g in den Editor). Je Instrument ein Kanal, Pan nach Lage.
Selbst gesetzt, kein fremdes Werk. Der Umfang: CP-70 E1–E7 (28–100), Clavinet F1–E6 (29–88).

Die Lautstaerken sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt = neu, wie bei
`grand_piano`). Kein mitgelieferter Loop wird auf die neuen Instrumente umgestellt (IK2-8 a). Kein Zufall: zwei Laeufe
ergeben dieselbe Datei.
"""

from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

# F – Dm – Bb – C
CHORDS = [(53, 57, 60), (50, 53, 57), (46, 50, 53), (48, 52, 55)]
# (Schritt, Laenge, Hoehe, Anschlag) je Takt; Viertel = 4 Schritte
MELODY = [
    [(0, 3, 72, 0.8), (3, 1, 74, 0.6), (4, 4, 77, 0.75), (8, 2, 76, 0.65), (10, 6, 72, 0.7)],
    [(0, 4, 69, 0.75), (4, 2, 72, 0.6), (6, 2, 74, 0.6), (8, 8, 77, 0.8)],
    [(0, 3, 74, 0.75), (3, 1, 72, 0.6), (4, 4, 70, 0.7), (8, 4, 74, 0.7), (12, 4, 77, 0.65)],
    [(0, 6, 76, 0.8), (6, 2, 74, 0.6), (8, 8, 72, 0.7)],
]


def melody(offset=0):
    return [(t * BAR + s, l, h + offset, a) for t, bar in enumerate(MELODY) for s, l, h, a in bar]


def hammer():
    upright = per_bar(CHORDS, lambda t, a: [(0, 2, a[0] - 12, 0.75), (4, 2, a[0] - 5, 0.55), (8, 2, a[0] - 12, 0.7), (12, 2, a[0] - 5, 0.55)]
                      + [(s, 2, h + 12, 0.5) for s in (2, 6, 10, 14) for h in a])
    honky = [(s, l, h + 12, a) for s, l, h, a in melody() if h + 12 <= 96]
    return [
        pattern("Upright piano", "upright_piano", upright, loudness=0.7, pan=-0.2),
        pattern("Honky-tonk piano", "honky_tonk_piano", honky, loudness=0.6, pan=0.25),
    ]


def electric():
    cp70 = per_bar(CHORDS, lambda t, a: [(0, 6, h + 12, 0.6) for h in a] + [(8, 4, h + 12, 0.5) for h in a] + [(0, 8, a[0] - 12, 0.7)])
    riff = per_bar(CHORDS, lambda t, a: [(s, 1, (a[0], a[0] + 12, a[1] + 12, a[0] + 12)[i % 4], 0.8 if i % 4 == 0 else 0.55)
                                          for i, s in enumerate((0, 2, 3, 6, 8, 10, 11, 14))])
    return [
        pattern("Electric grand", "electric_grand_piano", cp70, loudness=0.6, pan=0.15),
        pattern("Clavinet modal", "clavinet_modal", riff, loudness=0.6, pan=-0.3),
    ]


def keys_demo():
    first, second = hammer(), electric()
    channels = [(m["name"], [(m["name"], 0, 1)]) for m in first] + [(m["name"], [(m["name"], 4, 1)]) for m in second]
    return loop("Keys demo", "Jazz", 104, loudness("modelled_instruments/keys_demo", 0.3), first + second, channels,
                swing=0.15)  # LV1 a


def main():
    (HERE / "modelled_instruments" / "keys_demo.lvloop").write_text(als_text(keys_demo()), encoding="utf-8", newline="\n")
    print("1 loop of family 1")


if __name__ == "__main__":
    main()
