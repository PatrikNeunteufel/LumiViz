"""An example loop for the lanes over time from stage 28 (S141, stage 28f;
docs/audio/Spielweisen_Konzept.md SF5 d, SK1 a to SK13 a).

    python asset/loop/make_lane_loops.py

Writes `asset/loop/lanes_demo.lvloop` — "Slow Swell", a quiet piece in C in which every
lane has something to do:

- **Keys** (piano): short, broken chords; the **Sustain** pedal holds them, pressed once per
  bar and changed shortly before the next one.
- **Pad** (Warm Pad): sustained chords with an **Expression** lane (two arcs per pass)
  and with it a **curve on the clip**: the clip fades in over the first two bars (SK8 a).
- **Lead** (Lead): a melody; **Vibrato** grows in the long tones, **Pitch** draws the
  first tone up from below and lets the last one fall.
- **Guitar** (Clean Guitar, pickup): volume swells — **Expression** rises from 0 in every
  tone, through the pickup (stage 28c-2b).
- **Bass** (Round Bass): root notes, at the end a fall through **Pitch** (clamped to *Pitch range*).

Version 12 with all fields the program writes (version 11: `limiter`, `gain` per channel;
12: `lanes` per instrument pattern, `expression` per clip) — a version number is a promise
about the whole file. Mixed against the levels of the instruments since S139 (all at the reference):
`instrument_levels.py --loops` leaves the file as it is. Two runs give the same file.
Everything is set by calculation, not by ear.
"""

from make_examples import HERE, als_text
from make_genres import Build
from make_articulation_loops import string_pattern

BAR = 16  # Steps per bar (4/4, sixteenths)
LANES = ("sustain", "sostenuto", "expression", "vibrato", "pitch")


def set_lanes(b, pattern, **lane_list):
    """Set the lanes of a pattern: per name `[[position, value], …]`, positions in steps."""
    for m in b.patterns:
        if m["name"] == pattern:
            assert set(lane_list) <= set(LANES), lane_list
            for name, points in lane_list.items():
                # a point at the end of the pattern would be dropped when sanitizing (model 28a)
                assert all(0 <= s < m["bars"] * BAR for s, _ in points), (pattern, name)
            m["lanes"] = {name: [list(p) for p in lane_list.get(name, [])] for name in LANES}
            m["lanes"]["switches"] = {}
            return
    raise KeyError(pattern)


def done(b, curves):
    """Version 12 with all fields; `curves`: per pattern the curve of its clip (in bars)."""
    loop = b.done()
    loop["version"] = 12
    loop["limiter"] = True
    for m in loop["patterns"]:
        if m["kind"] == "instrument":
            m.setdefault("lanes", dict({name: [] for name in LANES}, switches={}))
    for k in loop["channels"]:
        k["gain"] = 0.0
        for c in k["clips"]:
            c["expression"] = [list(p) for p in curves.get(c["pattern"], [])]
    return loop


def lanes():
    b = Build("Slow Swell", "Ambient", 84, 0.45)
    # the chords: Cmaj7, Am7, Fmaj7, G — one bar each
    chord_list = [(48, (52, 55, 59)), (45, (52, 55, 60)), (41, (57, 60, 64)), (43, (55, 59, 62))]

    # Keys: broken, short — the pedal holds them; pressed once per bar, changed shortly before the next one
    keys = [(BAR * t + s, 2, h, 0.6) for t, (_, tones) in enumerate(chord_list)
            for s, h in zip((0, 2, 4, 6), (tones[0], tones[1], tones[2], tones[1] + 12))]
    b.notes("Keys", "piano", keys, 0.7, -0.15)
    set_lanes(b, "Keys", sustain=[p for t in range(4) for p in ((BAR * t + 0.5, 1.0), (BAR * t + 15.0, 0.0))])

    # Pad: sustained, two arcs of Expression per pass; the clip fades in over two bars
    pad = [(BAR * t, BAR, h, 0.6) for t, (_, tones) in enumerate(chord_list) for h in tones]
    b.notes("Pad", "warm_pad", pad, 0.6, 0.2)
    set_lanes(b, "Pad", expression=[(0, 0.35), (24, 1.0), (32, 0.5), (56, 1.0), (63, 0.7)])

    # Lead: Vibrato grows in the long tones, Pitch draws the first one up and lets the last one fall
    melody = [(0, 8, 67, 0.75), (8, 4, 64, 0.7), (12, 4, 62, 0.7), (16, 12, 64, 0.8), (28, 4, 60, 0.7),
               (32, 8, 65, 0.75), (40, 8, 64, 0.7), (48, 12, 62, 0.8), (60, 3, 59, 0.6)]
    b.notes("Lead", "lead", melody, 0.55, 0.0)
    set_lanes(b, "Lead",
                 vibrato=[(0, 0), (4, 35), (8, 0), (16, 0), (22, 45), (28, 0), (48, 0), (54, 50), (60, 0)],
                 pitch=[(0, -1.0), (1.5, 0.0), (60, 0.0), (62.5, -2.0)])

    # Guitar: volume swells through the pickup — from 0 in every tone
    guitar = [(BAR * t + s, 8, h, 0.7) for t, (_, tones) in enumerate(chord_list)
               for s, h in ((0, tones[2] + 12), (8, tones[1] + 12))]
    string_pattern(b, "Guitar", "clean_guitar", guitar, 0.6, -0.3)
    set_lanes(b, "Guitar", expression=[p for s in range(0, 4 * BAR, 8) for p in ((s, 0.0), (s + 5, 1.0), (s + 7.5, 0.0))])

    # Bass: root notes, at the end a fall (the lane wants 5 semitones, the bass has 2)
    bass = [(BAR * t + s, 6, g, 0.8) for t, (g, _) in enumerate(chord_list) for s in (0, 8)]
    b.notes("Bass", "round_bass", bass, 0.75, 0.0)
    set_lanes(b, "Bass", pitch=[(56, 0.0), (62, -5.0)])

    beat = b.drums("Brush", [("Kick", "kit:kick", 0.35, 0.0, "x.........x....."),
                             ("Snare", "kit:snare", 0.25, 0.0, "....x.......x..."),
                             ("Hat", "kit:hat_closed", 0.2, 0.3, "x.x.x.x.x.x.x.xx")])
    for channel, pattern in (("Drums", beat), ("Keys", "Keys"), ("Pad", "Pad"), ("Lead", "Lead"), ("Guitar", "Guitar"),
                          ("Bass", "Bass")):
        b.channel(channel, (pattern, 0, 2))
    return done(b, {"Pad": [(0.0, 0.2), (2.0, 1.0)]})


EXAMPLES = {"lanes_demo": lanes}


def main():
    for name, build in EXAMPLES.items():
        (HERE / (name + ".lvloop")).write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(EXAMPLES), "example(s) for the lanes")


if __name__ == "__main__":
    main()
