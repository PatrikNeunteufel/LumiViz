"""The bundled example of the core `pluckedString` (S244, stage 34k-10; docs/audio/Instrumente_IC_Konzept.md 34k-10,
IK2-8 a: "one example <name>_demo per family").

    python asset/loop/make_pluck_loops.py [--wurzel <copy of asset/loop>]
    python asset/loop/instrument_levels.py --loops [--wurzel <copy>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/plucked_strings_demo.lvloop`: eight bars, 92 bpm, twice Am – Dm – E – Am,
all five plucked instruments. Throughout, the harp with arpeggios in eighths (the register of the bass) and the harpsichord
with chords on 1 and 3. In the first four bars the **lute** plays the melody, in bar 3 with a **bend** by a whole tone
onto the fifth of E; in the last four the **guitar** strums the chords (D D U U D U from the hand of the Strum,
`halfBeat`) and the **oud** plays a line with pull-off and slide. Every note of lute, guitar and oud is fixed to
one string (tabs; the string counted from the lowest like `Note::stringIndex`, the set from the core: `InstrumentModels/src/zupf/StringSets.cpp`).
One channel per pattern, pan by register. Our own composition, no third-party work.

The volumes of the patterns are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old =
new); the volume of the loop comes from the measured table `loop_volume.VOLUMES` (LV1 a). No bundled loop
is switched to the new instruments (IK2-8 a). No randomness: two runs give the same file.
"""

import argparse
import json
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, per_bar, loop, pattern

HERE = Path(__file__).resolve().parent

LEGATO, SLIDE = 16, 32  # `Articulation` (Articulation.hpp)
# Am – Dm – E – Am
CHORDS = [(57, 60, 64), (57, 62, 65), (56, 59, 64), (57, 60, 64)]
ARPEGGIO = [(45, 52, 57, 60, 64, 60, 57, 52), (38, 45, 50, 53, 57, 53, 50, 45), (40, 47, 52, 56, 59, 56, 52, 47),
            (45, 52, 57, 60, 64, 60, 57, 52)]
BASS = [45, 38, 40, 45]

# Lute (open 38 41 43 48 53 57 62 67): (step, length, pitch, strength, string[, articulations[, bend]])
LUTE = [
    (0, 4, 64, 0.8, 6), (4, 2, 60, 0.65, 5), (6, 2, 62, 0.7, 6), (8, 4, 64, 0.8, 6), (12, 4, 69, 0.85, 7),
    (16, 6, 65, 0.85, 6), (22, 2, 64, 0.65, 6), (24, 4, 62, 0.75, 6), (28, 4, 57, 0.7, 5),
    (32, 4, 59, 0.8, 5), (36, 2, 56, 0.65, 4), (38, 2, 59, 0.7, 5), (40, 8, 62, 0.85, 6, 0, [[0.0, 0.0], [0.3, 2.0]]),
    (48, 6, 60, 0.8, 5), (54, 2, 59, 0.65, 5), (56, 8, 57, 0.8, 5),
]
# Guitar (open 40 45 50 55 59 64): the grips (pitch, string)
GRIPS = [[(45, 1), (52, 2), (57, 3), (60, 4), (64, 5)],
          [(50, 2), (57, 3), (62, 4), (65, 5)],
          [(40, 0), (47, 1), (52, 2), (56, 3), (59, 4), (64, 5)],
          [(45, 1), (52, 2), (57, 3), (60, 4), (64, 5)]]
STRUM = [(0, 4, 0.8), (4, 2, 0.65), (6, 4, 0.6), (10, 2, 0.55), (12, 2, 0.7), (14, 2, 0.55)]  # D D U U D U
# Oud (open 36 41 45 50 55 60, fretless)
OUD = [
    (0, 4, 57, 0.8, 4), (4, 4, 60, 0.75, 5), (8, 2, 59, 0.7, 4), (10, 2, 57, 0.7, 4, LEGATO), (12, 4, 52, 0.75, 3),
    (16, 4, 53, 0.8, 3), (20, 4, 57, 0.75, 4), (24, 4, 62, 0.8, 5), (28, 4, 60, 0.7, 5),
    (32, 4, 59, 0.8, 4), (36, 4, 56, 0.75, 4, SLIDE), (40, 4, 52, 0.7, 3), (44, 4, 56, 0.7, 4),
    (48, 8, 57, 0.85, 4), (56, 8, 45, 0.8, 2),
]


def file(name):
    return json.loads((HERE / "instruments" / (name + ".lvinst")).read_text(encoding="utf-8"))


def key_range(name):
    for layer in file(name).get("layers", []):
        value_list = layer.get("coreParams")
        if value_list:
            def number_value(k):
                v = value_list[k]
                return int(v["value"] if isinstance(v, dict) else v)
            return number_value("noteMin"), number_value("noteMax")
    raise SystemExit(f"{name}: no core layer")


def string_pattern(name, inst, notes, volume_, pan):
    """An instrument pattern with strings (tabs): `notes` like `LUTE`; string choice and Strum from the file of the instrument."""
    lo, hi = key_range(inst)
    rows = []
    for n in notes:
        step, length, rise, strength, string_index = n[:5]
        art = n[5] if len(n) > 5 else 0
        bend = n[6] if len(n) > 6 else None
        assert 0 <= step and step + length <= 4 * BAR and lo <= rise <= hi and 0 < strength <= 1, (name, n)
        row = [step, length, rise, strength, string_index, art]
        if bend:
            row.append(bend)
        rows.append(row)
    strings = file(inst)["strings"]
    return {"name": name, "kind": "instrument", "bars": 4, "instrument": inst, "volume": volume_, "pan": pan, "mute": False,
            "notes": sorted(rows), "stringChoice": strings["stringChoice"], "strum": strings["strum"]}


def guitar():
    notes = []
    for bar, grip in enumerate(GRIPS):
        for step, length, strength in STRUM:
            notes += [(bar * BAR + step, length, h, strength, s) for h, s in grip]
    return notes


def plucked_strings_demo():
    harp = pattern("Harp", "concert_harp", per_bar(ARPEGGIO, lambda t, a: [(2 * i, 2, h, 0.8 if i == 0 else 0.6) for i, h in enumerate(a)]),
                   loudness=0.6, pan=-0.3)
    cembalo = pattern("Harpsichord", "harpsichord",
                     per_bar(range(4), lambda t, _: [(0, 4, BASS[t], 0.75)] + [(s, 4, h, 0.6) for s in (0, 8) for h in CHORDS[t]]),
                     loudness=0.45, pan=0.3)
    lute = string_pattern("Lute", "lute", LUTE, 0.75, -0.1)
    guitar_ = string_pattern("Guitar", "classical_guitar", guitar(), 0.55, 0.2)
    oud = string_pattern("Oud", "oud", OUD, 0.75, -0.15)
    channels = [("Harp", [("Harp", 0, 2)]), ("Harpsichord", [("Harpsichord", 0, 2)]), ("Lute", [("Lute", 0, 1)]),
               ("Guitar", [("Guitar", 4, 1)]), ("Oud", [("Oud", 4, 1)])]
    return loop("Plucked strings demo", "Folk", 92, loudness("modelled_instruments/plucked_strings_demo", 0.3),  # LV1 a
                [harp, cembalo, lute, guitar_, oud], channels)


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--wurzel", default=str(HERE), help="folder asset/loop (or a copy)")
    target_path = Path(parts.parse_args().wurzel) / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    (target_path / "plucked_strings_demo.lvloop").write_text(als_text(plucked_strings_demo()), encoding="utf-8", newline="\n")
    print("1 loop of the plucked instruments")


if __name__ == "__main__":
    main()
