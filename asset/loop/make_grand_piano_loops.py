"""The bundled loops of the grand piano (S157, stage 31d-8 "playable", decision Patrik SP1 a;
docs/audio/Spielweisen_Konzept.md §4.1, subplan 31d-8, step 8.4).

    python asset/loop/make_grand_piano_loops.py
    python asset/loop/instrument_levels.py --loops

Writes `asset/loop/modelled_instruments/grand_piano_demo.lvloop` (there since S182, IL3 a): eight bars, 72 bpm, left hand broken
chords (root, fifth, third an octave higher, octave as eighths; C, Am, F, G, C, Am, G,
C held in the last bar), right hand a melody of quarters and halves. No lanes,
no pedal (sympathetic resonance comes with 31e). Our own composition, no third-party work.

A grand piano plays in **one** pattern with both hands, in one channel, pan 0 (HD1 a, S157):
one damper system, one pedal lane; the soundboard provides the space. The volume is set for the
level of the instrument at the reference (`instrument_levels.LEVELS`: old = new, DL1 a).

Afterwards `instrument_levels.py --loops` (brings the loop to the level of the instruments, like
every other one) and `instrument_catalog.py` (the genre of the loop becomes the genre of
`grand_piano`). 31d-9 and 31h-3 extend this script for the Chopin loops (CH1 a, CH2 a).
No randomness: two runs give the same file.

Also writes `asset/loop/modelled_instruments/half_pedal_demo.lvloop` (S306, HP7-3 a): the half pedal on the grand piano —
G3 and then a triad, held for one second each, once each with *Sustain* 0, 0.25, 0.5, 0.75 and 1; one bar per
position (4 s), the pedal comes before the release and goes back shortly before the next bar. Version 14 like the
nocturne (points as jumps), the level is in `loop_volume.VOLUMES` (LV1 a).

Also writes `asset/loop/modelled_instruments/full/nocturne_demo.lvloop` (31d-9, S158; under full/ since S182): the whole Nocturne Op. 9 No. 2, from the data in
`nocturne_op9_2.py` — one pattern *Piano* with both hands (HD1 a), voices *Right hand* / *Left hand* by staff
(N5 a), pedal lane Sustain according to *Ped.* and ✱ (N3 a), strength from the table with hairpins (N2 a, DY1 a), fixed tempo
♪ = 132 (N4 a), pickup bar in front (N7 a), cadenza and final fermata according to N8 a; version 14, always all fields. What the
description of the loop says (table, tempo passages, ornaments, deviations) is in README.md.
`instrument_levels.py --loops` leaves version 14 untouched — the level is set here (`NOCTURNE_GAIN_DB`).
"""

import math
from pathlib import Path

import nocturne_op9_2
from whole_piece import PieceSet, Piece, note_with_offset, lane_list, pitch  # noqa: F401 (names for probes)
from loop_volume import loudness
from make_examples import BAR, als_text, loop, pattern

HERE = Path(__file__).resolve().parent

EIGHTH = BAR // 8

# the root of the left hand per bar (MIDI); the last bar holds C
CHORDS = [36, 33, 41, 43, 36, 33, 43]


def left_hand():
    notes = []
    for bar, reason in enumerate(CHORDS):
        # root, fifth, third an octave higher, octave — twice per bar; major except on A (minor)
        third = 15 if reason == 33 else 16
        sequence = [reason, reason + 7, reason + third, reason + 12] * 2
        for i, rise in enumerate(sequence):
            notes.append((bar * BAR + i * EIGHTH, EIGHTH, rise, 0.55 if i == 0 else 0.45))
    ending = len(CHORDS) * BAR
    notes += [(ending, BAR, h, 0.5) for h in (36, 43, 52)]
    return notes


# (step in the bar, length, pitch, velocity) per bar; quarter = 4 steps
MELODY = [
    [(0, 4, 76, 0.7), (4, 4, 74, 0.6), (8, 8, 72, 0.65)],
    [(0, 4, 72, 0.6), (4, 4, 76, 0.7), (8, 8, 81, 0.8)],
    [(0, 4, 79, 0.7), (4, 4, 77, 0.6), (8, 4, 76, 0.6), (12, 4, 74, 0.55)],
    [(0, 8, 74, 0.65), (8, 4, 71, 0.55), (12, 4, 67, 0.5)],
    [(0, 4, 72, 0.65), (4, 4, 76, 0.7), (8, 8, 79, 0.75)],
    [(0, 4, 81, 0.8), (4, 4, 79, 0.7), (8, 8, 76, 0.65)],
    [(0, 4, 74, 0.6), (4, 4, 71, 0.55), (8, 4, 74, 0.6), (12, 4, 67, 0.5)],
    [(0, 16, 72, 0.6)],
]


def right_hand():
    return [(bar * BAR + s, l, h, a) for bar, notes in enumerate(MELODY) for s, l, h, a in notes]


def grand_piano_demo():
    bars = len(MELODY)
    return loop(
        "Grand piano demo", "Classical", 72, loudness("modelled_instruments/grand_piano_demo", 0.35),  # LV1 a
        # both hands in one pattern (HD1 a); the voices per note (HD2 a) enter the file with 31d-9
        [pattern("Piano", "grand_piano", left_hand() + right_hand(), loudness=0.8, pan=0.0, bars=bars)],
        [("Piano", [("Piano", 0, 1)])],
    )


# --- the half pedal (S306) ------------------------------------------------------------------------------------------

PEDAL_POSITIONS = (0.0, 0.25, 0.5, 0.75, 1.0)


def half_pedal_demo():
    notes, sustain = [], []
    for t in range(2 * len(PEDAL_POSITIONS)):
        start = t * BAR
        pedal_position = PEDAL_POSITIONS[t % len(PEDAL_POSITIONS)]
        for rise in ((55,) if t < len(PEDAL_POSITIONS) else (48, 55, 64)):  # G3, dann C3 G3 E4
            notes.append([start, 4, rise, 0.7])  # one beat = 1 s
        if pedal_position > 0.0:
            sustain += [(start + 2, pedal_position), (start + 15, 0.0)]
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 60, "beatsPerBar": 4, "stepsPerBeat": 4, "swing": 0.0,
        "volume": loudness("modelled_instruments/half_pedal_demo", 0.35), "limiter": False,  # LV1 a
        "tags": {"title": "Half pedal demo", "artist": "LumiViz", "genre": "Classical"},
        "patterns": [{
            "name": "Piano", "kind": "instrument", "bars": 2 * len(PEDAL_POSITIONS), "instrument": "grand_piano",
            "volume": 0.8, "pan": 0.0, "mute": False, "notes": notes, "voices": [], "lanes": lane_list([list(p) for p in sustain]),
        }],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}], "gain": 0.0}],
    }


# --- Nocturne Op. 9 No. 2 (31d-9, CH1 a; data in nocturne_op9_2.py) ------------------------------------------------

NOCTURNE_BAR = 48  # 12/8: twelve eighths of four steps each (thirty-second notes)
NOCTURNE_PICKUP_BAR = 44  # step of the pickup in bar 0 — in the loop it lies at 0 (N7 a)
# N2 a: the table in dB of the velocity level (level 0 = 5 m/s hammer, HK2 a). Since S160 (DY2 a) spread to 21 dB:
# measured hammer speeds of played tones range from 0.37 to 4.07 m/s (Goebl, Bresin & Galembo 2004,
# ISMA Nara, §2.2 "Stimuli"; OFAI TR-2004-02, p. 2), the table sets ppp 0.45 m/s ... ff 5 m/s; the model spreads 0.9-1.4
# dB at the output per dB of level (S160, `spreizung_messen.py`), the old table (ppp -30 ... ff 0, S157) gave 26-41 dB.
# An accent 4 dB above its surroundings.
NOCTURNE_STEPS = {"ppp": -21, "pp": -18, "p": -14, "mp": -11, "mf": -8, "f": -4, "ff": 0}
NOCTURNE_ACCENT_DB = 4
NOCTURNE_GABEL_DB = 4  # a hairpin without letters at its end leads this far (DY1 a)
NOCTURNE_DEFAULT = "p"  # before the first mark (the edition: espress. dolce, without letters)
# Fader of the channel (9.5, S158, NP1 a): the peak of the computed nocturne (the cadenza in ff) at −1 dBFS; with +10 dB
# it was at 2.40 (+7.6 dB) and the soft passages as loud as grand_piano_demo. S160: with +1.4 dB it was at 0.866
# (−1.25 dBFS), hence +1.65 dB (LUMIVIZ_LOOP_WAV measures it: "largest magnitude"); with the soundboard according to
# HU4-1 a and the new level of the grand piano (4.2418) it was at 0.938 (−0.55 dBFS), hence +1.2 dB. NP2 a (S161,
# Patrik's listening verdict: +5 dB with limiter still a little soft): +7 dB, the limiter of the loop catches the
# cadenza (around 0.7 s above 0 dBFS, up to 4 dB).
NOCTURNE_GAIN_DB = 7.0
NOCTURNE_LIMITER = True
RIGHT_HAND, LEFT_HAND = 1, 2  # voices by staff (N5 a)
# The writer has been in whole_piece.py since S255 (GS-2); the nocturne stays byte for byte the same.
NOCTURNE_SET = PieceSet(
    bar=NOCTURNE_BAR, pickup_bar=NOCTURNE_PICKUP_BAR, levels=NOCTURNE_STEPS, default_value=NOCTURNE_DEFAULT,
    voices={"rh": RIGHT_HAND, "lh": LEFT_HAND}, accent_db=NOCTURNE_ACCENT_DB, gabel_db=NOCTURNE_GABEL_DB,
    # down on every beat, up after the second eighth (N3 a)
    pedal_rules={"schlag": [(s, 1) for s in (0, 12, 24, 36)] + [(s + 8, 0) for s in (0, 12, 24, 36)]},
)


def nocturne_demo():
    piece = Piece(nocturne_op9_2.BARS, NOCTURNE_SET)
    notes = piece.notes()
    bars = math.ceil(max(n[0] + n[1] for n in notes) / NOCTURNE_BAR)
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": bars, "instrument": "grand_piano", "volume": 0.8, "pan": 0.0,
        "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 132, "beatsPerBar": 12, "stepsPerBeat": 4, "swing": 0.0,
        "tempo": piece.tempo(132),  # SPT-6b: agogics according to report 53 (AG3 a, AG6 a), the cadenza free instead of
                                    # N8 a
        "volume": 0.35, "limiter": NOCTURNE_LIMITER,
        "tags": {"title": "Nocturne Op. 9 No. 2", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": NOCTURNE_GAIN_DB}],
    }


# S182 (IL3 a): the loops of the grand piano live with the instruments with a core, whole pieces under full/
LOOPS = {"modelled_instruments/grand_piano_demo": grand_piano_demo, "modelled_instruments/half_pedal_demo": half_pedal_demo,
         "modelled_instruments/full/nocturne_demo": nocturne_demo}


def main():
    for name, build in LOOPS.items():
        target_path = HERE / (name + ".lvloop")
        target_path.parent.mkdir(parents=True, exist_ok=True)
        target_path.write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(LOOPS), "grand piano loop(s)")


if __name__ == "__main__":
    main()
