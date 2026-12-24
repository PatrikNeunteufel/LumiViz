"""The bundled example of the core `lipReed` (S273, stage 34m-10, AL1 a; docs/audio/Instrumente_IC_Konzept.md 34m-10,
IK2-8 a: "one example <name>_demo per family").

    python asset/loop/make_brass_loops.py [--wurzel <copy of asset/loop>]
    python asset/loop/instrument_levels.py --loops [--wurzel <copy>]
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/brass_demo.lvloop`: eight bars, 96 bpm, twice Bb – Gm – Eb – F. The trumpet
plays the melody twice, in bar 3 with **Growl**, at the end of every phrase with a **Fall** (BW1 a, BW2 a). The trombone
plays the bass open in the first four bars, with a **crescendo through the expression on the clip** (at the lip the
expression is the blowing pressure, SK4 a), in the last four with the **cup mute** (switch lane `mute` 2, BW3 a, SR2 a) a
countermelody in long tones, with the wah of the harmon at the end. The tones of the trombone lie on its playable keys (the
gap 35–40, NT1 a). One channel per pattern, pan by register. Our own composition, no third-party work.

Since S274 (34m-10 according to LR11-2 a) also `alphorn_demo.lvloop`: two alphorns, eight bars, 66 bpm — the melody in the
natural tones 6–16 with the "alphorn fa" (11th natural tone) and slurred descents, a swell of the expression per phrase
on the clip; below it long tones of the natural tones 4–6 and at the end the 2nd natural tone in piano. Our own composition.

The volumes of the patterns are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old =
new); the volume of the loop comes from the measured table `loop_volume.VOLUMES` (LV1 a). No randomness: two runs
give the same file.
"""

import argparse
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, loop

HERE = Path(__file__).resolve().parent

FALL, GROWL = 64, 256  # `Articulation` (Articulation.hpp)

# (step, length, pitch, velocity, articulations) per bar; quarter = 4 steps
MELODY = [
    [(0, 4, 70, 0.75, 0), (4, 2, 74, 0.6, 0), (6, 2, 77, 0.7, 0), (8, 8, 74, 0.8, 0)],
    [(0, 4, 74, 0.7, 0), (4, 4, 72, 0.6, 0), (8, 4, 70, 0.65, 0), (12, 4, 67, 0.6, 0)],
    [(0, 6, 70, 0.75, 0), (6, 2, 72, 0.6, 0), (8, 4, 75, 0.8, GROWL), (12, 4, 74, 0.65, 0)],
    [(0, 4, 72, 0.7, 0), (4, 4, 69, 0.6, 0), (8, 7, 72, 0.8, FALL)],
]
# the bass of the trombone: root and fifth; Eb as Eb3 (Eb2 lies in the gap of the trombone)
BASS = [(46, 53), (43, 50), (51, 58), (41, 48)]
# the countermelody with the mute: one long tone per bar
COUNTER_MELODY = [62, 58, 55, 57]


def notes(list_, articulations=True, bars=4):
    """Notes as [step, length, pitch, strength, string, articulations] (string −1: none)."""
    result = []
    for s, l, h, w, art in list_:
        assert 0 <= s and s + l <= bars * BAR and 21 <= h <= 108 and 0 < w <= 1, (s, l, h, w)
        result.append([s, l, h, w, -1, art if articulations else 0])
    return sorted(result)


def pattern(name, inst, list_, volume_, pan, switch_control=None, bars=4):
    m = {"name": name, "kind": "instrument", "bars": bars, "instrument": inst, "volume": volume_, "pan": pan, "mute": False,
         "notes": notes(list_, bars=bars)}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["switches"] = {k: [list(p) for p in v] for k, v in (switch_control or {}).items()}
    return m


def brass_demo():
    melody = [(t * BAR + s, l, h, w, a) for t, bar in enumerate(MELODY) for s, l, h, w, a in bar]
    bass = [(t * BAR + s, l, h, w, 0) for t, (g, q) in enumerate(BASS) for s, l, h, w in ((0, 6, g, 0.75), (8, 4, q, 0.6), (12, 4, g, 0.6))]
    counterpart = [(t * BAR, BAR, h, 0.65, 0) for t, h in enumerate(COUNTER_MELODY)]
    trumpet = pattern("Trumpet", "trumpet", melody, 0.7, 0.2)
    trombone = pattern("Trombone", "trombone", bass, 0.7, -0.25)
    # Cup (2) from the start; in the last bar the harmon (3) with the hand closed and open after a quarter
    damped = pattern("Trombone muted", "trombone", counterpart, 0.65, -0.15,
                       {"mute": [(0, 2), (3 * BAR, 3)], "wah": [(3 * BAR, 0), (3 * BAR + 4, 1)]})
    channels = [("Trumpet", [("Trumpet", 0, 2)]), ("Trombone", [("Trombone", 0, 1)]),
               ("Trombone muted", [("Trombone muted", 4, 1)])]
    data = loop("Brass demo", "Jazz", 96, loudness("modelled_instruments/brass_demo", 0.3),  # LV1 a
                 [trumpet, trombone, damped], channels)
    # the crescendo on the clip (in bars from the start of the clip)
    curves = {"Trombone": [[0.0, 0.4], [4.0, 1.0]]}
    for k in data["channels"]:
        for c in k["clips"]:
            c["expression"] = curves.get(c["pattern"], [])
    return data


# --- the alphorn (S274, 34m-10 according to LR11-2 a) -------------------------------------------------------------------
LEGATO = 16  # `Articulation` (Articulation.hpp): slurred
# the natural tones of the alphorn in F# on their keys (LR19 a, LR10 a): natural tone -> key
NATURAL_TONE = {2: 42, 3: 49, 4: 54, 5: 58, 6: 61, 7: 64, 8: 66, 9: 68, 10: 70, 11: 72, 12: 73, 13: 74, 14: 76, 15: 77, 16: 78}
# the melody in natural tones: (step, length, natural tone, velocity, slurred) per bar; quarter = 4 steps. Two phrases
# in the register 8–16 with the "alphorn fa" (11th natural tone) in bars 3 and 7, slurred descents.
ALPHORN_MELODY = [
    [(0, 8, 8, 0.6, 0), (8, 4, 10, 0.65, 1), (12, 4, 12, 0.7, 1)],
    [(0, 12, 16, 0.85, 0), (12, 4, 14, 0.65, 1)],
    [(0, 4, 12, 0.7, 0), (4, 4, 11, 0.65, 1), (8, 4, 10, 0.6, 1), (12, 4, 9, 0.6, 1)],
    [(0, 16, 8, 0.6, 0)],
    [(0, 4, 12, 0.7, 0), (4, 4, 14, 0.75, 1), (8, 8, 16, 0.85, 1)],
    [(0, 4, 15, 0.7, 0), (4, 4, 14, 0.65, 1), (8, 8, 12, 0.7, 1)],
    [(0, 4, 11, 0.65, 0), (4, 4, 10, 0.6, 1), (8, 4, 9, 0.6, 1), (12, 4, 8, 0.55, 1)],
    [(0, 4, 6, 0.5, 0), (4, 12, 8, 0.5, 1)],
]
# the second alphorn: one long tone per bar in the low register, at the end the 2nd natural tone softly (LR11-2 a)
ALPHORN_LOW = [(4, 0.5), (6, 0.55), (5, 0.5), (4, 0.45), (6, 0.55), (6, 0.5), (5, 0.45), (2, 0.4)]


def alphorn_demo():
    """Two alphorns, eight bars, 66 bpm: the melody in the natural tones 6–16, slurred descending, below it long
    tones of the natural tones 4–6 and at the end the 2nd natural tone in piano. All tones on the playable keys (NT1 a)."""
    top = [(t * BAR + s, l, NATURAL_TONE[n], w, LEGATO if g else 0)
            for t, bar in enumerate(ALPHORN_MELODY) for s, l, n, w, g in bar]
    bottom = [(t * BAR, BAR, NATURAL_TONE[n], w, 0) for t, (n, w) in enumerate(ALPHORN_LOW)]
    melody = pattern("Alphorn 1", "alphorn", top, 0.7, 0.25, bars=8)
    low = pattern("Alphorn 2", "alphorn", bottom, 0.65, -0.25, bars=8)
    channels = [("Alphorn 1", [("Alphorn 1", 0, 1)]), ("Alphorn 2", [("Alphorn 2", 0, 1)])]
    data = loop("Alphorn demo", "Folk", 66, loudness("modelled_instruments/alphorn_demo", 0.3), [melody, low], channels)  # LV1 a
    # a swell of the expression in every phrase of the melody (on the clip, in bars)
    curves = {"Alphorn 1": [[0.0, 0.55], [1.0, 1.0], [3.5, 0.6], [4.0, 0.55], [5.0, 1.0], [7.5, 0.5]]}
    for k in data["channels"]:
        for c in k["clips"]:
            c["expression"] = curves.get(c["pattern"], [])
    return data


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--wurzel", default=str(HERE), help="folder asset/loop (or a copy)")
    target_path = Path(parts.parse_args().wurzel) / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    (target_path / "brass_demo.lvloop").write_text(als_text(brass_demo()), encoding="utf-8", newline="\n")
    (target_path / "alphorn_demo.lvloop").write_text(als_text(alphorn_demo()), encoding="utf-8", newline="\n")
    print("2 brass loops")


if __name__ == "__main__":
    main()
