"""Example loops for tabs and chords from stage 26 (S138, stage 26h; docs/audio/Saiten_Konzept.md
S-T1 a to S-T14 a, S-L1 a to S-L15 b).

    python asset/loop/make_tab_loops.py

Writes two `asset/loop/*_demo.lvloop`:

- `tabs_demo` — blues in A, Guitar and Overdrive Guitar: the accompaniment plays **chord diagrams from the
  templates** (`chords/guitar/a_7_1`, `d_7_1`, `e_7_1` — read, every note on its string, as the
  window *Chords* sets it), the lead line in the pentatonic at the 5th fret with **hammer-on**,
  **pull-off** (both legato), **slide**, **bend** (full) and **bend and release**; Finger Bass.
- `voicings_demo` — ii-V-I in C on the Tine Piano from **voicing templates** (`chords/voicings/…`) with
  close voice leading: Dm7 in root position, G7 in second inversion, Cmaj7, Am7 — the lowest
  tone of each chord near the previous one; Round Bass on the root notes.

The bend curves like the templates of the editor (`bendTemplate`, Articulation.cpp). The strings of the lead line
are set (S-M2 a), so that the tabs show where it is played. **Order:** after
`make_articulation_loops.py`, before `make_string_instruments.py` (it counts the genres from these examples
too and enters the Strum of the instruments). Two runs give the same files. Everything is set by
calculation, not by ear.
"""

import json
import sys

from make_examples import HERE, als_text
from make_genres import Build
from make_articulation_loops import string_pattern

LEGATO, SLIDE = 16, 32
E_, A_, D_, G_, H_, HE_ = range(6)  # the strings of the guitar, starting from the low E string
CHORDS = HERE / "chords"


def bend(rise):
    """The template *Bend*: rises in the first third, then held (semitones)."""
    return [[0.0, 0.0], [0.3, rise]]


def bend_back(rise):
    """The template *Bend and release*."""
    return [[0.0, 0.0], [0.3, rise], [0.6, rise], [0.9, 0.0]]


def template_value(sound_ref):
    """A chord of the templates by its reference `<collection>/<name>` (since S167 in `<collection>.lvchords`)."""
    collection, name = sound_ref.split("/")
    for chord in json.loads((CHORDS / (collection + ".lvchords")).read_text(encoding="utf-8"))["chords"]:
        if chord["name"] == name:
            return chord
    sys.exit(f"no template: {sound_ref}")


def chord_diagram(sound_ref):
    """The tones of a chord diagram of the templates: (pitch, string) per played string."""
    data = template_value(sound_ref)["strings"]
    return [(empty + fret, s) for s, (empty, fret) in enumerate(zip(data["open"], data["frets"])) if fret >= 0]


def voicing(sound_ref, lowest):
    """The tones of a voicing of the templates with the lowest one on `lowest`."""
    return [lowest + a for a in template_value(sound_ref)["voicing"]]


def done(b):
    loop = b.done()
    loop["version"] = 10  # Legato, slide and bend exist since version 10
    return loop


# --- tabs_demo -----------------------------------------------------------------------------

def tabs():
    b = Build("Bent Blue", "Blues", 92, 0.4, swing=0.15)
    # the accompaniment: per bar the chord diagram on two and four — A7, A7, D7, E7
    sequence = ["guitar/a_7_1", "guitar/a_7_1", "guitar/d_7_1", "guitar/e_7_1"]
    accompaniment = [(16 * t + s, 3, h, v, string_index) for t, n in enumerate(sequence) for s, v in ((4, 0.75), (12, 0.7))
                  for h, string_index in chord_diagram(n)]
    # the lead line: A minor pentatonic at the 5th fret (S-T5 a: the tabs show the frets)
    lead = [
        # bar 1: hammer-on C4 → D4 on the G string, then G4 on the B string bent up to A4
        (8, 2, 60, 0.8, G_), (10, 2, 62, 0.75, G_, LEGATO), (12, 4, 67, 0.85, H_, 0, bend(2.0)),
        # bar 2: A4, C5, pull-off to A4, G4, slide down to E4, D4
        (16, 2, 69, 0.85, HE_), (18, 2, 72, 0.8, HE_), (20, 2, 69, 0.75, HE_, LEGATO),
        (22, 2, 67, 0.8, H_), (24, 4, 64, 0.8, H_, SLIDE), (28, 4, 62, 0.8, G_),
        # bar 3: D4 up a whole tone and back
        (40, 6, 62, 0.85, G_, 0, bend_back(2.0)), (46, 2, 60, 0.75, G_),
        # bar 4: A3, C4, slide up to D4, at the end A3 with a half bend
        (48, 2, 57, 0.8, D_), (50, 2, 60, 0.8, G_), (52, 4, 62, 0.85, G_, SLIDE), (56, 8, 57, 0.85, D_, 0, bend(1.0)),
    ]
    guitar = string_pattern(b, "Rhythm", "guitar", accompaniment, 0.75, -0.25)
    solo = string_pattern(b, "Lead", "overdrive_guitar", lead, 0.7, 0.2)
    bass = string_pattern(b, "Bass", "finger_bass",
                         [(16 * t + s, 4, g + o, 0.85) for t, g in enumerate((33, 33, 38, 40))
                          for s, o in ((0, 0), (4, 7), (8, 12), (12, 7))], 0.85, 0.0)
    beat = b.drums("Shuffle", [("Kick", "kit:kick", 0.7, 0.0, "x.......x......."),
                               ("Snare", "kit:snare", 0.55, 0.0, "....x.......x..."),
                               ("Hi-Hat", "kit:hat_closed", 0.35, 0.3, "x.xxx.xxx.xxx.xx")])
    b.channel("Drums", (beat, 0, 2))
    b.channel("Rhythm", (guitar, 0, 2))
    b.channel("Lead", (solo, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return done(b)


# --- voicings_demo -------------------------------------------------------------------------

def voicings():
    b = Build("Late Changes", "Jazz", 84, 0.4, swing=0.2)
    # ii-V-I-vi: the lowest tone near the previous one (D3, D3, E3, C3)
    sequence = [("voicings/d_m7_root", 50), ("voicings/g_7_inv2", 50), ("voicings/c_maj7_inv1", 52),
             ("voicings/a_m7_inv1", 48)]
    keyboard = []
    for t, (sound_ref, low) in enumerate(sequence):
        tones = voicing(sound_ref, low)
        keyboard += [(16 * t, 6, h, 0.7) for h in tones] + [(16 * t + 10, 4, h, 0.6) for h in tones]
    piano = b.notes("Keys", "tine_piano", keyboard, 0.75, -0.1)
    bass = b.notes("Bass", "round_bass", [(16 * t + s, 4, g, 0.8) for t, g in enumerate((38, 43, 36, 45))
                                          for s in (0, 8)], 0.85, 0.0)
    beat = b.drums("Brush", [("Kick", "kit:kick", 0.4, 0.0, "x.........x....."),
                             ("Snare", "kit:snare", 0.3, 0.0, "....x.......x..."),
                             ("Ride", "kit:hat_closed", 0.3, 0.3, "x..xx..xx..xx..x")])
    b.channel("Drums", (beat, 0, 2))
    b.channel("Keys", (piano, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return done(b)


EXAMPLES = {"tabs_demo": tabs, "voicings_demo": voicings}


def main():
    for name, build in EXAMPLES.items():
        (HERE / (name + ".lvloop")).write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(EXAMPLES), "examples for tabs and chords")


if __name__ == "__main__":
    main()
