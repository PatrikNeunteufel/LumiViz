"""Example loops for the articulations from stage 24 (S136, decision Patrik S-W22 a;
docs/audio/Saiten_Konzept.md §3).

    python asset/loop/make_articulation_loops.py

Writes four `asset/loop/*_demo.lvloop`, each with a clear focus:

- `strum_demo` — Folk, Guitar: G D Em C, the hand in eighths (D D U U D U results
  from the alternating hand, because the ups lie on the eighths in between;
  an up hits only the upper strings), in the fourth bar *Together* on beat one
  and a slowly broken final chord (Spread 40 ms per string).
- `palm_mute_demo` — Rock, Drop D Guitar and Finger Bass: power chords in
  muted eighths, only downstrokes (pattern of the hand `DDDDDDDD`), beat one
  of every bar open; the final chord with *Let ring*.
- `harmonics_demo` — Ambient, Clean Guitar: natural flageolets at the 12th, 7th
  and 5th fret with *Let ring*, below them the Nylon Guitar with an arpeggio and
  *Let ring*.
- `tapping_demo` — Rock, Overdrive Guitar: the same run on the high E string,
  two bars tapped, two plucked — for comparison.

Every pattern with a string instrument carries the Strum of its instrument
(`SPREAD_MS` from `make_string_instruments.py`), where needed with its own pattern of the
hand. `make_string_instruments.strum_in_loops` leaves these loops out
(`OWN_STRUM`).

**Order:** `make_string_loops.py`, this script, then
`make_string_instruments.py` (it counts the genres from these examples too).
Two runs give the same files. Everything is set by calculation, not by
ear.
"""

from make_examples import HERE, as_text
from make_genres import Build
from make_string_instruments import OWN_STRUM, SPREAD_MS

# the bits of `Note::articulations` (include/loop/Articulation.hpp)
PALM_MUTE, LET_RING, TAPPING, HARMONIC = 1, 2, 4, 8
NO_STRING = -1


def string_pattern(b, name, inst, notes, loudness=0.8, pan=0.0, hand=None, strokes=()):
    """A pattern with a string instrument. `notes`: (step, length, pitch, strength[, string[,
    articulations[, bend]]]) — the bend as `[[time, semitones], …]` (`.lvloop` version 10, since S138 for
    `make_tab_loops.py`); `hand`: the pattern of the hand as text (`D`/`U` per position) or None (Alternate);
    `strokes`: (step, kind, spread or None) — kind `hand`, `down`, `up`, `together`."""
    rows = []
    for n in notes:
        step, length, rise, strength = n[:4]
        string_index = n[4] if len(n) > 4 else NO_STRING
        kind = n[5] if len(n) > 5 else 0
        bend = n[6] if len(n) > 6 else None
        assert 0 <= step and length >= 1 and step + length <= b.steps * 4, (name, step, length)
        assert 21 <= rise <= 108 and 0 < strength <= 1, (name, rise, strength)
        assert not bend or all(0 <= z <= 1 and 0 <= h <= 4 for z, h in bend), (name, bend)
        row = [step, length, rise, strength]
        if string_index >= 0 or kind or bend:
            row.append(string_index)
        if kind or bend:
            row.append(kind)
        if bend:
            row.append(bend)
        rows.append(row)
    strum = {"spread": SPREAD_MS[inst], "hand": "halfBeat"}
    if hand:
        strum["pattern"] = hand
    pattern = {"name": name, "kind": "instrument", "bars": 4, "instrument": inst, "volume": loudness, "pan": pan,
              "mute": False, "notes": sorted(rows), "stringChoice": "perChord", "strum": strum}
    if strokes:
        pattern["strokes"] = [dict({"step": s, "stroke": kind}, **({"spread": sp} if sp is not None else {}))
                             for s, kind, sp in strokes]
    b.patterns.append(pattern)
    return name


def done(b):
    loop = b.done()
    loop["version"] = 9  # Strum, strokes and articulations exist since version 9
    return loop


# --- strum_demo ---------------------------------------------------------------------------

def strum():
    b = Build("Porch Swing", "Folk", 92, 0.4)
    # per bar the chord for Down (all strings) and Up (the upper ones) — G D Em C in open positions
    akk = [((43, 47, 50, 55, 59, 67), (55, 59, 67)), ((50, 57, 62, 66), (57, 62, 66)),
           ((40, 47, 52, 55, 59, 64), (55, 59, 64)), ((48, 52, 55, 60, 64), (55, 60, 64))]
    notes = []
    for bar, (from_, is_open) in enumerate(akk):
        t = 16 * bar
        if bar < 3:
            beats = ((0, 4, from_, 0.8), (4, 2, from_, 0.75), (6, 4, is_open, 0.6), (10, 2, is_open, 0.6), (12, 2, from_, 0.75),
                        (14, 2, is_open, 0.6))
        else:
            # beat one at once (Together), then a down, an up and the slowly broken ending
            beats = ((0, 4, from_, 0.85), (4, 2, from_, 0.7), (6, 6, is_open, 0.6), (12, 4, from_, 0.8))
        notes += [(t + s, l, h, v) for s, l, a, v in beats for h in a]
    guitar = string_pattern(b, "Guitar", "guitar", notes, 0.85, 0.15,
                            strokes=((48, "together", None), (60, "hand", 40.0)))
    beat = b.drums("Brush", [("Kick", "kit:kick", 0.5, 0.0, "x.......x......."),
                             ("Snare", "kit:snare", 0.35, 0.0, "....x.......x..."),
                             ("Hi-Hat", "kit:hat_closed", 0.3, 0.3, "x.x.x.x.x.x.x.x.")])
    b.channel("Drums", (beat, 0, 2))
    b.channel("Guitar", (guitar, 0, 2))
    return done(b)


# --- palm_mute_demo -----------------------------------------------------------------------

def palm_mute():
    b = Build("Chug", "Rock", 132, 0.35)
    akk = [(38, 45, 50), (41, 48, 53), (43, 50, 55), (38, 45, 50)]
    reason = [38, 41, 43, 38]  # the bass on the root notes of the low string (D2 is its open D string)
    guitar, bass = [], []
    for bar, (a, g) in enumerate(zip(akk, reason)):
        t = 16 * bar
        if bar < 3:
            guitar += [(t, 2, h, 0.9) for h in a]                                         # beat one open
            guitar += [(t + s, 2, h, 0.75, NO_STRING, PALM_MUTE) for s in range(2, 16, 2) for h in a[:2]]
            bass += [(t, 2, g, 0.9)] + [(t + s, 2, g, 0.75, NO_STRING, PALM_MUTE) for s in range(2, 16, 2)]
        else:
            guitar += [(t, 16, h, 0.9, NO_STRING, LET_RING) for h in a]                 # rings out
            bass += [(t, 16, g, 0.9)]
    riff = string_pattern(b, "Riff", "drop_d_guitar", guitar, 0.8, -0.2, hand="DDDDDDDD")
    low = string_pattern(b, "Bass", "finger_bass", bass, 0.9, 0.1, hand="DDDDDDDD")
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.9, 0.0, ["x.x...x.x.x...x.", "x.x...x.x.x...x.", "x.x...x.x.x...x.",
                                                            "x..............."]),
                            ("Snare", "kit:snare", 0.8, 0.0, ["....x.......x...", "....x.......x...", "....x.......x...",
                                                              "................"]),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, ["x.x.x.x.x.x.x.x.", "x.x.x.x.x.x.x.x.",
                                                                     "x.x.x.x.x.x.x.x.", "x..............."])])
    b.channel("Drums", (beat, 0, 2))
    b.channel("Riff", (riff, 0, 2))
    b.channel("Bass", (low, 0, 2))
    return done(b)


# --- harmonics_demo -----------------------------------------------------------------------

def harmonics():
    b = Build("Glass Bells", "Ambient", 76, 0.4)
    # sounding tones of natural flageolets (S-W7 a: the piano roll shows the sound): 12th, 7th, 5th fret
    bells = [(52, 59, 64, 67), (62, 69, 74, 76), (52, 59, 64, 67), (64, 71, 76, 79)]
    # one stroke per note: one after another, not overlapping — otherwise the string would be occupied and the
    # string choice would take an artificial flageolet; Let ring lets each one sound until the next note
    # on its string
    top = [(16 * t + 4 * i, 4, h, 0.8, NO_STRING, HARMONIC | LET_RING)
            for t, motif in enumerate(bells) for i, h in enumerate(motif)]
    arpeggio = [(40, 47, 52, 55, 59, 55, 52, 47), (48, 52, 55, 60, 64, 60, 55, 52),
                (43, 47, 50, 55, 59, 55, 50, 47), (50, 57, 62, 66, 69, 66, 62, 57)]
    bottom = [(16 * t + 2 * i, 2, h, 0.6 if i else 0.7, NO_STRING, LET_RING)
             for t, sequence in enumerate(arpeggio) for i, h in enumerate(sequence)]
    harmonics_pattern = string_pattern(b, "Harmonics", "clean_guitar", top, 0.8, 0.3)
    nylon = string_pattern(b, "Arpeggio", "nylon_guitar", bottom, 0.75, -0.25)
    beat = b.drums("Pulse", [("Kick", "kit:kick", 0.4, 0.0, "x.........x....."),
                             ("Hi-Hat", "kit:hat_closed", 0.2, 0.3, "..x...x...x...x.")])
    b.channel("Pulse", (beat, 4, 1))
    b.channel("Harmonics", (harmonics_pattern, 0, 2))
    b.channel("Arpeggio", (nylon, 0, 2))
    return done(b)


# --- tapping_demo -------------------------------------------------------------------------

HIGH_E = 5  # the high E string (the position in `strings.open`)


def tapping():
    b = Build("Tap Dance", "Rock", 112, 0.35)
    # on the high E string per beat: tapped at the top, then two positions of the left hand — Am, F, Am, F
    run_name = {"Am": (81, 69, 72, 69), "F": (77, 65, 69, 65)}
    sequence = ["Am", "F", "Am", "F"]
    notes = []
    for bar, chord in enumerate(sequence):
        kind = TAPPING if bar < 2 else 0  # two bars tapped, two plucked
        notes += [(16 * bar + 4 * strike + i, 1, h, 0.85 if i == 0 else 0.7, HIGH_E, kind)
                  for strike in range(4) for i, h in enumerate(run_name[chord])]
    guitar = string_pattern(b, "Tapping", "overdrive_guitar", notes, 0.75, 0.0)
    bass = string_pattern(b, "Bass", "finger_bass",
                         [(16 * t, 16, g, 0.85) for t, g in enumerate((33, 29, 33, 29))], 0.85, 0.0)
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.8, 0.0, "x.......x.x....."),
                            ("Snare", "kit:snare", 0.7, 0.0, "....x.......x..."),
                            ("Hi-Hat", "kit:hat_closed", 0.4, 0.25, "x.x.x.x.x.x.x.x.")])
    b.channel("Drums", (beat, 0, 2))
    b.channel("Tapping", (guitar, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return done(b)


EXAMPLES = {"strum_demo": strum, "palm_mute_demo": palm_mute, "harmonics_demo": harmonics, "tapping_demo": tapping}
assert tuple(EXAMPLES) == OWN_STRUM, "EIGENES_STRUM in make_saiten_instrumente.py nachziehen"


def main():
    for name, build in EXAMPLES.items():
        (HERE / (name + ".lvloop")).write_text(as_text(build()), encoding="utf-8", newline="\n")
    print(len(EXAMPLES), "examples of the articulations")


if __name__ == "__main__":
    main()
