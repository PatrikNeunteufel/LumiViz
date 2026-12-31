"""The bundled example of the core `reedPipe` (S326, stage 37-9; docs/audio/Instrumente_IC_Konzept.md §6b, IK2-8 a:
"one example <name>_demo per family").

    python asset/loop/make_woodwind_loops.py [--root <copy of asset/loop>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/woodwinds_demo.lvloop`: eight bars, 88 bpm, F major. Bars 1 to 4 oboe, clarinet and
bassoon (F – Dm – Bb – C): the oboe slurs the melody and ends it with a trill, the clarinet breaks the chords *staccato*, the
bassoon plays the bass. Bars 5 to 8 the saxophones (F – Bb – Gm C – F): the soprano takes the melody over with *Growl*, a
*Slide* and a *Fall* at the end, the alto holds the middle voice and ends in *Subtone*, the tenor plucks the bass with *Slap*.
One channel per pattern. Every note lies in the key range of its instrument. Our own composition, no third-party work.

The volumes of the patterns are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old =
new); the volume of the loop comes from the measured table `loop_volume.VOLUMES` (LV1 a). No randomness: two runs
give the same file.
"""

import argparse
from pathlib import Path

from loop_volume import loudness
from make_brass_loops import pattern
from make_examples import BAR, as_text, loop

HERE = Path(__file__).resolve().parent

# `Articulation` (Articulation.hpp)
LEGATO, SLIDE, FALL, GROWL = 16, 32, 64, 256
STACCATO, SLAP, SUBTONE = 131072, 262144, 1048576

# (step, length, pitch, velocity, articulations) per bar; quarter = 4 steps
OBOE = [
    [(0, 6, 72, 0.65, 0), (6, 2, 74, 0.6, LEGATO), (8, 4, 77, 0.7, LEGATO), (12, 4, 76, 0.65, LEGATO)],
    [(0, 6, 74, 0.7, 0), (6, 2, 72, 0.6, LEGATO), (8, 8, 69, 0.6, LEGATO)],
    [(0, 4, 70, 0.65, 0), (4, 4, 74, 0.7, LEGATO), (8, 6, 77, 0.75, 0), (14, 2, 79, 0.7, LEGATO)],
    [(0, 8, 79, 0.75, 0), (8, 4, 76, 0.65, LEGATO), (12, 4, 72, 0.6, LEGATO)],
]
TRILL_AT = 3 * BAR             # the G5 of bar 4 …
TRILL = [2, 6.0, 0.25]         # … with A5: semitones, pairs of notes per second, start in s
CLARINET = [(57, 60, 65, 60), (57, 62, 65, 62), (58, 62, 65, 62), (55, 60, 64, 60)]  # eighths, twice per bar
BASSOON = [(41, 48), (38, 45), (46, 41), (36, 43)]
SOPRANO = [
    [(0, 4, 77, 0.7, 0), (4, 2, 79, 0.65, LEGATO), (6, 2, 81, 0.7, LEGATO), (8, 6, 84, 0.85, GROWL), (14, 2, 81, 0.7, LEGATO)],
    [(0, 6, 82, 0.8, 0), (6, 2, 80, 0.7, LEGATO), (8, 8, 77, 0.7, LEGATO)],
    [(0, 4, 79, 0.7, 0), (4, 4, 82, 0.8, SLIDE), (8, 4, 81, 0.75, 0), (12, 4, 79, 0.65, LEGATO)],
    [(0, 10, 77, 0.75, FALL)],
]
ALTO = [
    [(0, 8, 69, 0.55, 0), (8, 8, 72, 0.55, LEGATO)],
    [(0, 8, 70, 0.55, 0), (8, 8, 68, 0.55, LEGATO)],
    [(0, 8, 70, 0.55, 0), (8, 8, 67, 0.55, LEGATO)],
    [(0, 14, 69, 0.6, SUBTONE)],
]
TENOR = [(53, 57, 60, 57), (46, 50, 53, 56), (55, 58, 48, 52)]  # quarters; bar 8 one long root


def bars(list_):
    return [(t * BAR + s, l, h, w, a) for t, bar in enumerate(list_) for s, l, h, w, a in bar]


def woodwinds_demo():
    clarinet = [(t * BAR + 2 * i, 2, four[i % 4], 0.55 if i % 4 == 0 else 0.42, STACCATO) for t, four in enumerate(CLARINET) for i in range(8)]
    bassoon = [(t * BAR + 8 * i, 8, h, 0.6, LEGATO if i else 0) for t, pair in enumerate(BASSOON) for i, h in enumerate(pair)]
    tenor = [(t * BAR + 4 * i, 2, h, 0.8 if i == 0 else 0.65, SLAP) for t, four in enumerate(TENOR) for i, h in enumerate(four)]
    tenor.append((3 * BAR, 14, 53, 0.55, SUBTONE))
    patterns = [
        pattern("Oboe", "oboe", bars(OBOE), 0.65, -0.2),
        pattern("Clarinet", "clarinet", clarinet, 0.6, 0.25),
        pattern("Bassoon", "bassoon", bassoon, 0.65, 0.1),
        pattern("Soprano sax", "soprano_saxophone", bars(SOPRANO), 0.65, -0.25),
        pattern("Alto sax", "alto_saxophone", bars(ALTO), 0.6, 0.0),
        pattern("Tenor sax", "tenor_saxophone", tenor, 0.65, 0.3),
    ]
    for m in patterns:
        if m["name"] == "Oboe":
            for note in m["notes"]:
                if note[0] == TRILL_AT:
                    note += [[], 0, 0.0, 0.0, TRILL]  # bend, voice, offsets, trill (version 28)
            m["lanes"]["vibrato"] = [[0, 0], [8, 12], [16, 0], [24, 14], [32, 0], [3 * BAR, 0]]
        if m["name"] == "Soprano sax":
            m["lanes"]["vibrato"] = [[0, 0], [8, 15], [24, 0], [28, 25], [32, 0], [3 * BAR, 0], [3 * BAR + 6, 25]]
    channels = [(m["name"], [(m["name"], 0 if i < 3 else 4, 1)]) for i, m in enumerate(patterns)]
    data = loop("Woodwinds demo", "Classical", 88, loudness("modelled_instruments/woodwinds_demo", 0.3),  # LV1 a
                patterns, channels)
    data["version"] = 28
    # the swell on the clip (in bars from the start of the clip)
    curves = {"Oboe": [[0.0, 0.75], [2.75, 1.0], [4.0, 0.75]], "Soprano sax": [[0.0, 0.8], [0.75, 1.0], [2.5, 1.0], [4.0, 0.7]]}
    for k in data["channels"]:
        k["gain"] = 0.0
        for c in k["clips"]:
            c["expression"] = curves.get(c["pattern"], [])
    return data


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--root", default=str(HERE), help="folder asset/loop (or a copy)")
    target_path = Path(parts.parse_args().root) / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    (target_path / "woodwinds_demo.lvloop").write_text(as_text(woodwinds_demo()), encoding="utf-8", newline="\n")
    print("1 loop of the woodwinds")


if __name__ == "__main__":
    main()
