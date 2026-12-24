"""The bundled example of the core `freeReed` (S192, stage 34j-9; docs/audio/Instrumente_IC_Konzept.md 34j-9, IK2-8 a:
"one example <name>_demo per family").

    python asset/loop/make_reed_loops.py [--wurzel <copy of asset/loop>]
    python asset/loop/instrument_levels.py --loops [--wurzel <copy>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/free_reeds_demo.lvloop`: eight bars, 104 bpm, twice Am – Dm – E – Am. The
first four bars the accordion (musette: two ranks detuned against each other) with the melody and on the bass side
(below F3: root and fifth on 1 and 3, the chord in the register of the bass on 2 and 4), with the harmonium on
sustained chords; the last four the melodica with the melody and the harmonica with chords on the eighths
in between, bass and harmonium go on. **Crescendo through the expression on the clip** (ZV3 a: on a reed the
expression is the wind): the harmonium swells over six bars from 0.3 to 1, the bass over the first bar from 0.5.
No lanes on the pattern (the bellows change as a lane comes with 31g). One channel per pattern, pan by register. Our own
composition, no third-party work.

The volumes of the patterns are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old =
new); the volume of the loop comes from the measured table `loop_volume.VOLUMES` (LV1 a). No bundled loop
is switched to the new instruments (IK2-8 a). No randomness: two runs give the same file.
"""

import argparse
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

# Am – Dm – E – Am, the right hand above F3 (the bass side of the accordion lies below, `bassBelow` 53)
CHORDS = [(57, 60, 64), (57, 62, 65), (56, 59, 64), (57, 60, 64)]
# (root, fifth, chord) on the bass side
BASS = [(45, 40, (48, 52)), (38, 45, (45, 50)), (40, 35, (44, 47)), (45, 40, (48, 52))]
# (step, length, pitch, velocity) per bar; quarter = 4 steps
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
    # the crescendo on the clip (in bars from the start of the clip; read since version 12)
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
