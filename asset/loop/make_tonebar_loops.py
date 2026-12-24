"""The bundled example of the core `bar` (S178, stage 34g; docs/audio/Instrumente_IC_Konzept.md 34g-6, IK2-8 a:
"one example <name>_demo per family").

    python asset/loop/make_tonebar_loops.py
    python asset/loop/instrument_levels.py --loops
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/bars_demo.lvloop` (there since S182, IL3 a): eight bars, 96 bpm, twice C – Am – F – G. The first four bars the
instruments with mallets (marimba broken, vibraphone in chords, xylophone and glockenspiel with the melody, the
tubular bells on beat one of bars 1 and 3), the last four those with a keyboard or a tongue (celesta with the melody,
kalimba broken, the two electric pianos in chords and in the bass). No lanes (motor, bow and pedals
enter the editor with 31g). One channel per instrument, pan by register. Our own composition, no third-party work.

The volumes are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old = new, as
for `grand_piano`). No bundled loop is switched to the new instruments (IK2-8 a). No randomness: two
runs give the same file.
"""

from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

# C – Am – F – G
CHORDS = [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62)]
# (step, length, pitch, velocity) per bar; quarter = 4 steps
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
