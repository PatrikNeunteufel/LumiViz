"""The bundled example of the core `bowedString` (S323, stage 36-10e; docs/audio/Instrumente_IC_Konzept.md §6b, IK2-8 a:
"one example <name>_demo per family").

    python asset/loop/make_bow_loops.py [--root <copy of asset/loop>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/bowed_strings_demo.lvloop`: eight bars, 84 bpm, D minor. Bars 1 to 4 **solo**: the
violin sings slurred phrases with vibrato, the viola answers *pizzicato*, the cello bows the bass (Dm – Bb – F – C). Bars 5
to 8 the **sections**: the violins take the melody over with a swell on the clip, the violas play a two-part *tremolo*, in
bar 6 *sul ponticello*, then *spiccato* eighths, the cellos bow the bass (Dm – Bb – Gm – A). One channel per pattern, pan as
in the orchestra. No note carries a string or a direction: the program finds them (BO27 a, BO28 a). Our own composition, no
third-party work.

The double bass is not in it: its body is not in the repo (BO16 a). Its two loops of nuances are written by
`make_modelled_loops.py --local`.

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

LEGATO, SPICCATO, TREMOLO, PIZZICATO = 16, 2048, 4096, 16384  # `Articulation` (Articulation.hpp)
PONTICELLO, ORDINARY = 2, 1  # the switch lane `contact`

# (step, length, pitch, velocity, articulations) per bar; quarter = 4 steps
VIOLIN = [
    [(0, 6, 74, 0.7, 0), (6, 2, 76, 0.65, LEGATO), (8, 4, 77, 0.75, LEGATO), (12, 4, 74, 0.65, LEGATO)],
    [(0, 6, 77, 0.75, 0), (6, 2, 74, 0.65, LEGATO), (8, 8, 70, 0.65, LEGATO)],
    [(0, 4, 72, 0.7, 0), (4, 4, 77, 0.75, LEGATO), (8, 6, 81, 0.85, 0), (14, 2, 79, 0.75, LEGATO)],
    [(0, 6, 79, 0.8, 0), (6, 2, 76, 0.7, LEGATO), (8, 8, 72, 0.65, LEGATO)],
]
VIOLA = [(57, 62, 57), (58, 62, 58), (57, 60, 57), (55, 60, 55)]  # on the beats 2, 3 and 4
CELLO = [(38, 45), (46, 41), (41, 48), (36, 43)]
VIOLINS = [
    [(0, 6, 81, 0.75, 0), (6, 2, 79, 0.7, LEGATO), (8, 4, 77, 0.75, LEGATO), (12, 4, 74, 0.7, LEGATO)],
    [(0, 6, 82, 0.8, 0), (6, 2, 81, 0.75, LEGATO), (8, 8, 77, 0.75, LEGATO)],
    [(0, 4, 79, 0.8, 0), (4, 4, 77, 0.75, LEGATO), (8, 4, 74, 0.75, 0), (12, 4, 70, 0.7, LEGATO)],
    [(0, 8, 73, 0.75, 0), (8, 8, 76, 0.7, LEGATO)],
]
VIOLAS_TREMOLO = [(62, 65), (62, 65)]
VIOLAS_SPICCATO = [(58, 62), (57, 61)]
CELLOS = [(38, 45), (46, 41), (43, 50), (45, 40)]


def bars(list_):
    return [(t * BAR + s, l, h, w, a) for t, bar in enumerate(list_) for s, l, h, w, a in bar]


def bass(list_, strength):
    return [(t * BAR + 8 * i, 8, h, strength, LEGATO if i else 0) for t, pair in enumerate(list_) for i, h in enumerate(pair)]


def bowed_strings_demo():
    pizzicato = [(t * BAR + 4 * (i + 1), 2, h, 0.6, PIZZICATO) for t, three in enumerate(VIOLA) for i, h in enumerate(three)]
    violas = [(t * BAR, BAR, h, 0.55, TREMOLO) for t, two in enumerate(VIOLAS_TREMOLO) for h in two]
    violas += [((t + 2) * BAR + 2 * i, 1, two[i % 2], 0.7 if i % 4 == 0 else 0.55, SPICCATO)
               for t, two in enumerate(VIOLAS_SPICCATO) for i in range(8)]
    patterns = [
        pattern("Violin", "violin", bars(VIOLIN), 0.7, -0.25),
        pattern("Viola pizzicato", "viola", pizzicato, 0.6, 0.15),
        pattern("Cello", "cello", bass(CELLO, 0.65), 0.6, 0.3),
        pattern("Violins", "violin_section", bars(VIOLINS), 0.7, -0.3),
        pattern("Violas", "viola_section", violas, 0.55, 0.15,
                {"contact": [(0, ORDINARY), (BAR, PONTICELLO), (2 * BAR, ORDINARY)]}),
        pattern("Cellos", "cello_section", bass(CELLOS, 0.7), 0.6, 0.35),
    ]
    # vibrato on the long tones of the melody, in cents
    for m in patterns:
        if m["name"] in ("Violin", "Violins"):
            m["lanes"]["vibrato"] = [[0, 15], [4, 25], [12, 20], [2 * BAR, 25], [4 * BAR, 15]]
    channels = [(m["name"], [(m["name"], 0 if i < 3 else 4, 1)]) for i, m in enumerate(patterns)]
    data = loop("Bowed strings demo", "Classical", 84, loudness("modelled_instruments/bowed_strings_demo", 0.3),  # LV1 a
                patterns, channels)
    # the swell on the clip (in bars from the start of the clip)
    curves = {"Violin": [[0.0, 0.7], [2.5, 1.0], [4.0, 0.7]], "Violins": [[0.0, 0.65], [2.0, 1.0], [3.0, 0.9], [4.0, 0.55]]}
    for k in data["channels"]:
        for c in k["clips"]:
            c["expression"] = curves.get(c["pattern"], [])
    return data


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--root", default=str(HERE), help="folder asset/loop (or a copy)")
    target_path = Path(parts.parse_args().root) / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    (target_path / "bowed_strings_demo.lvloop").write_text(as_text(bowed_strings_demo()), encoding="utf-8", newline="\n")
    print("1 loop of the bowed instruments")


if __name__ == "__main__":
    main()
