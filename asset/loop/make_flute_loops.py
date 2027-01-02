"""The bundled example of the core `jetPipe` (S331, stage 38-9; docs/audio/Instrumente_IC_Konzept.md §6b, IK2-8 a:
"one example <name>_demo per family").

    python asset/loop/make_flute_loops.py [--root <copy of asset/loop>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/flutes_demo.lvloop`: eight bars, 72 bpm, D minor. Bars 1 to 4 (Dm – Bb – Gm – A) the
flute slurs the melody and ends it with a trill, the alto flute moves below it, the organ holds the chords with a half closed
swell. Bars 5 to 8 (Dm – C – Bb – Dm) the shakuhachi plays alone over the organ: the head lowered (*meri*) at the beginning of
long notes, a *Slide* and a *Fall*; the flute answers with *Flutter tongue* and *Staccato*. In the last two bars the swell
opens and the tremulant runs. One channel per pattern. Every note lies in the key range of its instrument. Our own composition,
no third-party work.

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
LEGATO, SLIDE, FALL, SOFT = 16, 32, 64, 512
STACCATO, FLUTTER_TONGUE = 131072, 524288

# (step, length, pitch, velocity, articulations) per bar; quarter = 4 steps
FLUTE = [
    [(0, 6, 74, 0.6, 0), (6, 2, 76, 0.55, LEGATO), (8, 4, 77, 0.65, LEGATO), (12, 4, 81, 0.7, LEGATO)],
    [(0, 6, 82, 0.75, 0), (6, 2, 81, 0.6, LEGATO), (8, 6, 77, 0.6, LEGATO)],
    [(0, 4, 79, 0.65, 0), (4, 4, 82, 0.7, LEGATO), (8, 6, 86, 0.8, 0), (14, 2, 84, 0.65, LEGATO)],
    [(0, 10, 81, 0.7, 0), (10, 2, 79, 0.55, LEGATO), (12, 4, 76, 0.55, LEGATO)],
]
TRILL_AT = 3 * BAR             # the A5 of bar 4 …
TRILL = [1, 6.0, 0.3]          # … with B♭5: semitones, pairs of notes per second, start in s
ALTO_FLUTE = [
    [(0, 8, 65, 0.55, 0), (8, 8, 69, 0.55, LEGATO)],
    [(0, 8, 65, 0.55, 0), (8, 8, 62, 0.55, LEGATO)],
    [(0, 8, 67, 0.55, 0), (8, 8, 70, 0.55, LEGATO)],
    [(0, 8, 64, 0.55, 0), (8, 8, 61, 0.55, LEGATO)],
]
SHAKUHACHI = [
    [(0, 10, 74, 0.7, 0), (10, 2, 77, 0.65, LEGATO), (12, 4, 79, 0.7, LEGATO)],
    [(0, 8, 76, 0.7, 0), (8, 8, 72, 0.6, SLIDE)],
    [(0, 6, 74, 0.65, 0), (6, 2, 77, 0.65, LEGATO), (8, 8, 81, 0.8, 0)],
    [(0, 12, 74, 0.65, FALL)],
]
ANSWER = [  # the flute in bars 5 to 8
    [],
    [(8, 6, 84, 0.5, FLUTTER_TONGUE)],
    [(12, 1, 82, 0.5, STACCATO), (13, 1, 84, 0.5, STACCATO), (14, 1, 86, 0.55, STACCATO), (15, 1, 88, 0.55, STACCATO)],
    [(0, 4, 89, 0.6, 0), (4, 8, 86, 0.5, SOFT)],
]
ORGAN = [(50, 57, 65), (46, 58, 65), (43, 58, 62), (45, 57, 64), (38, 57, 65), (48, 55, 64), (46, 53, 62), (38, 50, 57, 65)]  # one chord per bar


def bars(list_):
    return [(t * BAR + s, l, h, w, a) for t, bar in enumerate(list_) for s, l, h, w, a in bar]


def flutes_demo():
    organ = [(t * BAR, BAR if t < 7 else 14, h, 0.6, 0) for t, chord in enumerate(ORGAN) for h in chord]
    patterns = [
        pattern("Flute", "flute", bars(FLUTE), 0.65, -0.2),
        pattern("Alto flute", "alto_flute", bars(ALTO_FLUTE), 0.6, 0.25),
        pattern("Shakuhachi", "shakuhachi", bars(SHAKUHACHI), 0.7, 0.1),
        pattern("Flute answer", "flute", bars(ANSWER), 0.55, -0.3),
        pattern("Organ", "pipe_organ", organ, 0.3, 0.0, {"tremulant": [(0, 0), (6 * BAR, 1)]}, bars=8),
    ]
    for m in patterns:
        if m["name"] == "Flute":
            for note in m["notes"]:
                if note[0] == TRILL_AT:
                    note += [[], 0, 0.0, 0.0, TRILL]  # bend, voice, offsets, trill (version 28)
            m["lanes"]["vibrato"] = [[0, 0], [8, 12], [16, 0], [20, 15], [30, 0], [40, 15], [46, 0], [3 * BAR, 0]]
        if m["name"] == "Shakuhachi":
            m["lanes"]["vibrato"] = [[0, 0], [5, 0], [9, 25], [10, 0], [2 * BAR + 10, 0], [2 * BAR + 15, 30], [3 * BAR, 0], [3 * BAR + 9, 25]]
            m["lanes"]["lines"] = {"head": [[0, -1], [3, 0], [BAR, 0], [BAR, 0.5], [BAR + 3, 0], [3 * BAR, 0], [3 * BAR, -1], [3 * BAR + 3, 0]]}
        if m["name"] == "Organ":
            m["lanes"]["lines"] = {"swell": [[0, 0.4], [3 * BAR, 0.6], [4 * BAR, 0.3], [6 * BAR, 0.3], [7 * BAR, 0.9]]}
    starts = {"Flute": 0, "Alto flute": 0, "Shakuhachi": 4, "Flute answer": 4, "Organ": 0}
    channels = [(m["name"], [(m["name"], starts[m["name"]], 1)]) for m in patterns]
    data = loop("Flutes demo", "Ambient", 72, loudness("modelled_instruments/flutes_demo", 0.3),  # LV1 a
                patterns, channels)
    data["version"] = 28
    # the swell on the clip (in bars from the start of the clip)
    curves = {"Flute": [[0.0, 0.75], [2.75, 1.0], [4.0, 0.7]], "Shakuhachi": [[0.0, 0.8], [2.75, 1.0], [4.0, 0.7]]}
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
    (target_path / "flutes_demo.lvloop").write_text(as_text(flutes_demo()), encoding="utf-8", newline="\n")
    print("1 loop of the flutes")


if __name__ == "__main__":
    main()
