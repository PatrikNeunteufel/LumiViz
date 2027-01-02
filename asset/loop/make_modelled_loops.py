"""The loops of the instruments with a core (S182; decisions Patrik IL1 a, IL2 a, IL3 a).

    python asset/loop/make_modelled_loops.py [--root <copy of asset/loop>] [--local]
    python asset/loop/instrument_levels.py --loops [--root <copy>]
    python asset/loop/instrument_catalog.py

Writes under `asset/loop/modelled_instruments/`:

- **one loop of nuances per instrument** (IL1 a), `<instrument>.lvloop`, for every instrument that computes a
  core (`grand_piano`, the mallet instruments from 34g, the drums from 34h, the keyboards from 34i, the reeds from 34j). No
  instrument there is named
  like an example (`*_demo`). The same structure throughout, so that
  the loops can be compared; 90 bpm, sixteenths:
  - pattern *Notes* (four bars, only instruments with more than one pitch): bar 1 **register** (eight eighths from the lower
    to the upper end of the key range, on C major), bar 2 **strength** (the middle in eight levels, 0.12 … 1), bar 3 **length**
    (sixteenth, eighth, quarter, half), bar 4 **pedal and expression** (an arpeggio in sixteenths with Sustain,
    then a chord that swells and fades on the lane Expression; on a reed the expression is the wind, ZV3 a).
    The accordion also plays on the bass side in bar 1 (below F3).
  - pattern *Strength* (one bar, only drums with one pitch): the strength in eight levels as a drum track.
  - pattern *Techniques*: the **articulations of the core** as drum tracks with fixed `coreTracks` (IL2 a; TM2 a — values
    over time on the pattern come with 31g). Every track one strike per half bar, the first one *Normal* without a core track
    for comparison. Which articulation an instrument shows is given below in `ARTICULATIONS`; each is proven by the case
    `*Modelled loops*` in `test_LoopModelled.cpp`: it changes the tone. **On guitar, lute, oud** (34k-10, ZL1 a)
    *Techniques* is an instrument pattern: per articulation a note or a pair of notes on half a bar, the same
    string (`string_techniques`) — Normal, Up, Palm mute, flageolet and tapping at the 12th fret, hammer-on, pull-off, slide,
    bend, vibrato (lane); the case measures each against *Normal* through planning and core. **On the harpsichord** (S304, RG1 a,
    RG2 a) *Techniques* shows the registrations (`cembalo_register`): switch lanes and one note on the upper
    manual. Harp without (its articulations have no effect without a string set), its *laissez vibrer* is Sustain in bar 4; the plucked instruments without
    expression (EX1 a).
  **On trombone and trumpet** (34m-10, AL1 a) *Techniques* is an instrument pattern as well (`brass_techniques`): Normal,
  Fall, Doit, Growl, Legato, vibrato (lane), on the trombone also the mutes Straight, Cup, Harmon and the wah through the
  switch lanes `mute` and `wah` (BW3 a, SR2 a). If the core names its playable keys (`keys`, NT1 a), all
  notes lie on them (the gap of the trombone 35–40, on the alphorn the natural tones 2–18, BF2 a).
  **On the bowed instruments** (36-10e) *Techniques* is an instrument pattern as well (`bow_techniques`): Arco, Legato,
  Slide, Spiccato, Tremolo, Col legno, Pizzicato, *Tasto*, *Ponticello* and the mute through the switch lanes `contact` and
  `mute`, vibrato (lane), and a double stop — on a section a chord shared among the players. No note carries a string or a
  direction. In bar 4 of *Notes* an arpeggio across the strings and a double stop (section: three notes) that swells.
  The double bass and its section are only on this computer (36-10d): `--local` writes their two loops to
  `local/loops/` and nothing else.
  **On the reed instruments with a tube** (37-9) *Techniques* is an instrument pattern as well (`reed_techniques`): Normal,
  Legato, *Soft tongue*, Slide, Staccato, *Slap*, *Flutter tongue*, Growl, *Subtone*, a trill, Fall, Doit, vibrato (lane), the
  soft attack (switch lane `softAttack`), and the lines `breath` and `lip`. In bar 4 of *Notes* one note swells, no chord.
  **On the flutes and the organ** (38-9) *Techniques* is an instrument pattern too (`pipe_techniques`): the flutes play Normal,
  Legato, *Soft tongue*, Slide, Staccato, *Flutter tongue*, a trill, Fall, Doit, vibrato, `breath` and `lip` (the shakuhachi
  `head` instead); the organ Normal, the swell, the tremulant and a chord. In bar 4 of its *Notes* the organ swells with the
  shutters, it has no expression.
  The loops of nuances carry no genre (they do not count in the catalog).
- **the ensemble** `modelled_ensemble.lvloop` (IL1 a): eight bars, 100 bpm, Am – F – C – G twice; the instruments up to
  34i together (the reeds from 34j play in `free_reeds_demo`), the drums through the kit `modelled_drums` (roles as in `make_membrane_loops.py`), genre *Fusion*.

The examples per family (`grand_piano_demo`, `bars_demo`, `membrane_demo`, `keys_demo`, `free_reeds_demo`,
`plucked_strings_demo` from `make_pluck_loops.py`, `bowed_strings_demo` from `make_bow_loops.py`,
`woodwinds_demo` from `make_woodwind_loops.py`, `flutes_demo` from `make_flute_loops.py`) and the whole piece
`full/nocturne_demo` are written by their own scripts into the same folder. The key range of every instrument comes from its
file (`coreParams` `noteMin`/`noteMax`), not from a list here. The volumes of the patterns are set for the level
of the instruments at the reference (`instrument_levels.LEVELS`: old = new); the volume of every loop comes from the
measured table `loop_volume.VOLUMES` (LV1 a: peak up to −1 dBFS, at most 1; `LOOP_VOLUME` only for a loop
that is not in there yet). Our own composition, no third-party work. No randomness:
two runs give the same files.
"""

import argparse
import json
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, as_text, loop
from make_membrane_loops import kit_roles, lane, row

HERE = Path(__file__).resolve().parent

# Instruments with a core, in the order of the stages
GRAND_PIANOS = ["grand_piano", "upright_piano", "honky_tonk_piano", "electric_grand_piano"]
TONE_BARS = ["marimba", "vibraphone", "xylophone", "glockenspiel", "tubular_bells", "celesta", "kalimba",
          "tine_electric_piano", "reed_electric_piano"]
DRUMS = ["bass_drum", "snare_drum", "low_tom", "conga", "bongo", "tabla", "timpani"]
KEYS = ["clavinet_modal"]
REEDS = ["accordion", "harmonium", "melodica", "harmonica"]
PLUCK = ["harpsichord", "concert_harp", "classical_guitar", "lute", "oud"]
BRASS = ["trombone", "trumpet", "alphorn"]  # 34m-10 (AL1 a); the alphorn since S274 (LR11-2 a)
BOWED = ["violin", "viola", "cello", "violin_section", "viola_section", "cello_section"]  # 36-10e
BOWED_LOCAL = ["double_bass", "double_bass_section"]  # only with --local (36-10d)
REED_PIPES = ["clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"]  # 37-9
JET_PIPES = ["flute", "alto_flute", "shakuhachi", "pipe_organ"]  # 38-9
ALL = GRAND_PIANOS + TONE_BARS + DRUMS + KEYS + REEDS + PLUCK + BRASS + BOWED + REED_PIPES + JET_PIPES

# the role in the kit `modelled_drums` per drum (the volume comes from there)
ROLE = {"bass_drum": "kick", "snare_drum": "snare", "low_tom": "tom 1", "conga": "perc 1", "bongo": "perc 2",
         "tabla": "perc 3"}

# Articulations per instrument: (name of the track, coreTracks, length in ms). The values of the tracks follow the cores:
# hammerString soft/practice (pressed), struckString damperSlider 0…1, pickupSelection 0…3 (both, bridge, middle,
# out of phase), keyPressure cent; bar motor rev/s, bowed 0/1, malletOffset x/L, damperPressure 0…1; membrane stroke 0…5
# (normal, center, rim, rimshot, hoop, damped), roll 0/1, snaresOff 0/1, pitch cent; freeReed vibrato cent (the
# pressure fluctuates by ±0.2 % per cent, 5 Hz), pitch cent (through the pallet, only accordion and melodica: `palletBend`,
# ZV7 a, ZV9 a — no effect on harmonium and harmonica).
#
# Only articulations that have an effect on the instrument (the case `*Modelled loops*` measures it). Not included
# because the values from IC switch them off today (measured S182, −∞ dB difference): `soft` on all three pianos with
# hammers (`softFactor` 1), `bowed` on the glockenspiel (`bow` off), `malletOffset` on the kalimba (plucked),
# `keyPressure` on the clavinet (`keyPressureLimit` 0 until a measurement, IC K1 F-4-1 a). If IC sets one of these
# values, the track belongs in here.
NORMAL = ("Normal", {}, 1000)
HAMMER = [NORMAL, ("Practice pedal", {"practice": 1}, 1000)]
# damperPressure is the pressure of the damper: 1 = full (as without the track), 0 = lifted
DAMPER = [("Normal, short", {}, 300), ("Half damper", {"damperPressure": 0.5}, 300),
            ("Damper off", {"damperPressure": 0}, 300)]
MALLET = [("Mallet off centre", {"malletOffset": 0.15}, 1000), ("Mallet near the end", {"malletOffset": 0.3}, 1000)]
STOCK = [NORMAL, ("Centre", {"stroke": 1}, 1000), ("Edge", {"stroke": 2}, 1000), ("Rimshot", {"stroke": 3}, 1000),
         ("Cross-stick", {"stroke": 4}, 1000), ("Muted", {"stroke": 5}, 1000), ("Roll", {"roll": 1}, 1500),
         ("Pitch down", {"pitch": -300}, 1000), ("Pitch up", {"pitch": 300}, 1000)]
HAND = [NORMAL, ("Centre", {"stroke": 1}, 1000), ("Edge", {"stroke": 2}, 1000), ("Muted", {"stroke": 5}, 1000),
        ("Pitch down", {"pitch": -300}, 1000), ("Pitch up", {"pitch": 300}, 1000)]
REED = [NORMAL, ("Vibrato", {"vibrato": 20}, 1000)]
REED_VALVE = REED + [("Pallet half closed", {"pitch": -20}, 1000)]
ARTICULATIONS = {
    # only what the instrument has: the upright and the honky-tonk the practice pedal; the grand piano only una corda
    # (without effect today, see above) and the CP-70 neither — both without the pattern *Techniques* (bar 4 shows Sustain)
    "upright_piano": HAMMER,
    "honky_tonk_piano": HAMMER,
    "marimba": [NORMAL] + MALLET,
    "vibraphone": [NORMAL, ("Motor slow", {"motor": 2.5}, 2000), ("Motor fast", {"motor": 6}, 2000),
                   ("Bowed", {"bowed": 1}, 2000)] + DAMPER[1:] + MALLET[:1],
    "xylophone": [NORMAL] + MALLET,
    "glockenspiel": [NORMAL] + MALLET[:1],
    "tubular_bells": DAMPER + MALLET[:1],
    "celesta": DAMPER,
    "tine_electric_piano": DAMPER + MALLET[:1],
    "reed_electric_piano": DAMPER + MALLET[:1],
    "bass_drum": [s for s in STOCK if s[0] not in ("Rimshot", "Cross-stick")],
    "snare_drum": STOCK + [("Snares off", {"snaresOff": 1}, 1000)],
    "low_tom": STOCK,
    "conga": HAND,
    "bongo": HAND,
    "tabla": HAND,
    "timpani": [NORMAL, ("Centre", {"stroke": 1}, 1500), ("Edge", {"stroke": 2}, 1500), ("Muted", {"stroke": 5}, 1500),
                ("Roll", {"roll": 1}, 2000), ("Pedal down", {"pitch": -200}, 1500), ("Pedal up", {"pitch": 200}, 1500)],
    "clavinet_modal": [("Normal", {}, 400), ("Damper slider half", {"damperSlider": 0.5}, 400),
                       ("Damper slider full", {"damperSlider": 1}, 400), ("Bridge pickup", {"pickupSelection": 1}, 400),
                       ("Middle pickup", {"pickupSelection": 2}, 400), ("Out of phase", {"pickupSelection": 3}, 400)],
    # 34j-9: bellows change and bend as a contour need values over time (31g); fixed values work for the wind with
    # vibrato and the half-closed pallet
    "accordion": REED_VALVE,
    "harmonium": REED,
    "melodica": REED_VALVE,
    "harmonica": REED,
}
# no Sustain without a damper: the drums. On the plucked instruments Sustain is *laissez vibrer* (34k-10).
WITH_PEDAL = set(GRAND_PIANOS + TONE_BARS + KEYS + PLUCK)
# The expression has no effect on the core pluckedString (EX1 a: as on a string without a pickup) — bar 4 without it.
WITHOUT_EXPRESSION = set(PLUCK) | {"pipe_organ"}

# 34k-10 (ZL1 a): on guitar, lute, oud *Techniques* is a note pattern — the articulations belong to the note,
# the core has no lanes except bend and vibrato. Half a bar per articulation on the same string: the open string and
# its index (from the lowest, like `Note::stringIndex`) from the string set of the core
# (`InstrumentModels/src/pluck/Strings.cpp`). Harp and harpsichord without *Techniques*: articulations act only on an
# instrument with a string set (`Note::articulations`), their *laissez vibrer* is shown by Sustain in bar 4.
STRING_OF_ARTICULATIONS = {"classical_guitar": (3, 55), "lute": (5, 57), "oud": (4, 55)}  # G3, A3, G3
PALM_MUTE, LET_RING, TAPPING, HARMONIC, LEGATO, SLIDE = 1, 2, 4, 8, 16, 32  # `Articulation` (Articulation.hpp)
FRET_OF_ARTICULATIONS = 5

DUR = (0, 2, 4, 5, 7, 9, 11)
VOLUMES = 0.7          # Volume of the patterns (the level is set at the instrument)
LOOP_VOLUME = 0.3
BPM = 90
HALF = BAR // 2    # one strike of the articulations per half bar


def file(name):
    folder = HERE / "local" / "instruments" if name in BOWED_LOCAL else HERE / "instruments"
    return json.loads((folder / (name + ".lvinst")).read_text(encoding="utf-8"))


def key_range(name):
    """(noteMin, noteMax) from the table of the file — the key range is a value of the core (KL4 a)."""
    for layer in file(name).get("layers", []):
        value_list = layer.get("coreParams")
        if value_list:
            def number_value(k):
                v = value_list[k]
                return int(v["value"] if isinstance(v, dict) else v)
            return number_value("noteMin"), number_value("noteMax")
    raise SystemExit(f"{name}: no core layer")


def title(name):
    return file(name)["title"]


def playable(name):
    """NT1 a (34m-9): the keys the core names (`keys`), otherwise None (every key of the range)."""
    for layer in file(name).get("layers", []):
        keys = layer.get("coreParams", {}).get("keys")
        if keys:
            return {int(t["key"]) for t in keys}
    return None


def to_major(h, lo, hi, allowed=None):
    """The nearest note in C major within [lo, hi] (the lower one on a tie), only on playable keys."""
    candidates = [n for n in range(lo, hi + 1) if n % 12 in DUR and (allowed is None or n in allowed)]
    return min(candidates, key=lambda n: (abs(n - h), n))


def chord(reason, lo, hi, allowed=None):
    """Triad on C major above `reason`; if it exceeds the key range, an octave lower."""
    while reason + 7 > hi and reason - 12 >= lo:
        reason -= 12
    return sorted({to_major(reason + d, lo, hi, allowed) for d in (0, 4, 7)})


def pattern_free(name, inst, notes, loudness, pan, bars, lane_list=None):
    """Like `make_examples.pattern`, but with the whole note range A0–C8 (21–108)."""
    for step, length, rise, strength in notes:
        assert 0 <= step and step + length <= BAR * bars, (name, step, length)
        assert 21 <= rise <= 108 and 0 < strength <= 1, (name, rise, strength)
    m = {"name": name, "kind": "instrument", "bars": bars, "instrument": inst, "volume": loudness, "pan": pan,
         "mute": False, "notes": [list(n) for n in sorted(notes)]}
    if lane_list:
        m["lanes"] = {k: [list(p) for p in lane_list.get(k, [])] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
        m["lanes"]["switches"] = {}
    return m


def instrument_track(name, inst, note, length_ms, core, loudness, pan=0.0, role=None):
    """A drum track that plays an instrument with fixed tracks of the core (TM2 a)."""
    s = {"name": name, "sound": "", "volume": loudness, "pan": pan, "mute": False, "instrument": inst, "note": note,
         "length": length_ms, "coreTracks": dict(sorted(core.items()))}
    if role:
        s["role"] = role
    return s


def note_pattern(name):
    lo, hi = key_range(name)
    allowed = playable(name)
    center = to_major((lo + hi) // 2, lo, hi, allowed)
    notes = []
    # bar 1: position
    for i in range(8):
        notes.append((2 * i, 2, to_major(lo + round(i * (hi - lo) / 7), lo, hi, allowed), 0.7))
    # bar 2: strength
    for i in range(8):
        notes.append((BAR + 2 * i, 2, center, round((i + 1) / 8, 2)))
    # bar 3: length
    for step, length in ((0, 1), (2, 2), (4, 4), (8, 8)):
        notes.append((2 * BAR + step, length, center, 0.7))
    # bar 4: arpeggio with Sustain, then a chord with expression
    three = chord(center, lo, hi, allowed)
    top = three[0] + 12
    arpeggio = (three + [top if top <= hi and (allowed is None or top in allowed) else three[-1]])[:4]
    if name in BOWED + BOWED_LOCAL:  # one note per string; a bow holds two of them, a section shares three
        arpeggio = [s + d for s, d in zip(bow_strings(name), BOW_CHORD[bow_interval(name)])]
        three = arpeggio[1:] if name.endswith("_section") else arpeggio[1:3]
    if name in REED_PIPES + JET_PIPES and name != "pipe_organ":  # one player, one note
        three = three[:1]
    for i, h in enumerate(arpeggio):
        notes.append((3 * BAR + 2 * i, 1, h, 0.7))
    for h in three:
        notes.append((3 * BAR + HALF, HALF, h, 0.8))
    lane_list = {}
    if name not in WITHOUT_EXPRESSION:
        lane_list["expression"] = [(0, 1.0), (3 * BAR + HALF - 0.5, 1.0), (3 * BAR + HALF, 0.2), (3 * BAR + 12, 1.0),
                                (3 * BAR + 15, 0.4)]
    if name in WITH_PEDAL:
        lane_list["sustain"] = [(3 * BAR + 0.25, 1.0), (3 * BAR + HALF - 0.25, 0.0)]
    if name == "pipe_organ":  # the shutters of the swell box instead of an expression
        m = pattern_free("Notes", name, notes, VOLUMES, 0.0, 4, {"expression": []})
        m["lanes"]["lines"] = {"swell": [[0, 1], [3 * BAR + HALF, 1], [3 * BAR + HALF, 0], [3 * BAR + 14, 1]]}
        return m
    return pattern_free("Notes", name, notes, VOLUMES, 0.0, 4, lane_list)


def note_of_articulations(name):
    lo, hi = key_range(name)
    return lo if lo == hi else to_major((lo + hi) // 2, lo, hi, playable(name))


def track_volume(name, kit):
    role = ROLE.get(name)
    return kit[role]["volume"] if role else VOLUMES


def strength_pattern(name, kit):
    note = note_of_articulations(name)
    lane_list = [instrument_track("Strength", name, note, 1000, {}, track_volume(name, kit), role=ROLE.get(name))]
    rows = [row({2 * i: round((i + 1) / 8, 2) for i in range(8)}, 1)]
    return {"name": "Strength", "kind": "drumkit", "bars": 1, "tracks": lane_list, "rows": rows}


# HS3-1 a (S187): the articulations of the celesta at key 72 — at the middle (84) the damper has hardly any effect since the
# hammer after Kartofelev & Stulov 2014 (Half damper −42.6 dB against the normal tone, at 72 −34.2 dB; `LUMIVIZ_IL2_PROBE`)
NOTE_OF_ARTICULATIONS = {"celesta": 72}


def articulations_pattern(name, kit):
    articulation_count = ARTICULATIONS[name]
    note = NOTE_OF_ARTICULATIONS.get(name) or note_of_articulations(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    lane_list, rows = [], []
    for i, (title_, core, length) in enumerate(articulation_count):
        lane_list.append(instrument_track(title_, name, note, length, core, track_volume(name, kit)))
        z = [0] * (BAR * bars)
        z[i * HALF] = 0.8
        rows.append(z)
    return {"name": "Techniques", "kind": "drumkit", "bars": bars, "tracks": lane_list, "rows": rows}


def string_techniques(name):
    """34k-10 (ZL1 a): the articulations of guitar, lute, oud as notes, each on half a bar, *Normal* first.
    Entries (title, notes as (step, length, pitch, strength, articulations, bend), Up)."""
    _, empty = STRING_OF_ARTICULATIONS[name]
    b = empty + FRET_OF_ARTICULATIONS
    return [
        ("Normal", [(0, 6, b, 0.8, 0, None)], False),
        ("Up", [(0, 6, b, 0.8, 0, None)], True),
        ("Palm mute", [(0, 6, b, 0.8, PALM_MUTE, None)], False),
        ("Harmonic (12th fret)", [(0, 6, empty + 12, 0.8, HARMONIC, None)], False),
        ("Tapping (12th fret)", [(0, 6, empty + 12, 0.8, TAPPING, None)], False),
        ("Hammer-on", [(0, 3, b, 0.8, 0, None), (3, 4, b + 2, 0.8, LEGATO, None)], False),
        ("Pull-off", [(0, 3, b + 2, 0.8, 0, None), (3, 4, b, 0.8, LEGATO, None)], False),
        ("Slide", [(0, 3, b, 0.8, 0, None), (3, 4, b + 2, 0.8, SLIDE, None)], False),
        ("Bend", [(0, 6, b, 0.8, 0, [[0.0, 0.0], [0.3, 1.0]])], False),  # the template *Bend* of the editor, one semitone
        ("Vibrato", [(0, 6, b, 0.8, 0, None)], False),
    ]


VIBRATO_CENT = 30


def string_techniques_pattern(name):
    """The pattern *Techniques* as an instrument pattern (ZL1 a): the articulations side by side, vibrato as a lane."""
    string_index, _ = STRING_OF_ARTICULATIONS[name]
    articulation_count = string_techniques(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    notes, strokes, vibrato = [], [], [(0, 0)]
    for i, (title_, sequence, high) in enumerate(articulation_count):
        beginning = i * HALF
        for step, length, rise, strength, kind, bend in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            row = [beginning + step, length, rise, strength, string_index, kind]
            if bend:
                row.append(bend)
            notes.append(row)
        strokes.append({"step": beginning, "stroke": "up" if high else "down"})
        if title_ == "Vibrato":
            vibrato += [(beginning, 0), (beginning + 1, VIBRATO_CENT), (beginning + 6, VIBRATO_CENT), (beginning + 7, 0)]
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes), "stringChoice": "perChord", "strokes": strokes}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["vibrato"] = [list(p) for p in vibrato]
    m["lanes"]["switches"] = {}
    return m


# 34m-10 (AL1 a): the articulations of the brass as a note pattern — Fall, Doit, Growl are articulations of the note
# (BW1 a, BW2 a), the mutes and the wah are switch lanes over time (BW3 a, BW5 a; since SR2 a they keep their values in
# the file)
FALL, DOIT, GROWL = 64, 128, 256  # `Articulation` (Articulation.hpp)
BRASS_MUTES = {"trombone": [("Straight mute", 1), ("Cup mute", 2), ("Harmon mute", 3)]}


def brass_techniques(name):
    """Entries (title, notes as (step, length, pitch, strength, articulations)) per half bar, *Normal* first."""
    b = note_of_articulations(name)
    two = to_major(b + 2, *key_range(name), playable(name))
    articulation_count = [
        ("Normal", [(0, 6, b, 0.8, 0)]),
        ("Fall", [(0, 6, b, 0.8, FALL)]),
        ("Doit", [(0, 6, b, 0.8, DOIT)]),
        ("Growl", [(0, 6, b, 0.8, GROWL)]),
        ("Legato", [(0, 3, b, 0.8, 0), (3, 4, two, 0.8, LEGATO)]),
        ("Vibrato", [(0, 6, b, 0.8, 0)]),
    ]
    articulation_count += [(title_, [(0, 6, b, 0.8, 0)]) for title_, _ in BRASS_MUTES.get(name, [])]
    if name in BRASS_MUTES:
        articulation_count.append(("Wah (harmon)", [(0, 6, b, 0.8, 0)]))
    return articulation_count


def brass_techniques_pattern(name):
    articulation_count = brass_techniques(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    notes, vibrato, mute, wah = [], [(0, 0)], [], []
    for i, (title_, sequence) in enumerate(articulation_count):
        beginning = i * HALF
        for step, length, rise, strength, kind in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            notes.append([beginning + step, length, rise, strength, -1, kind])
        if title_ == "Vibrato":
            vibrato += [(beginning, 0), (beginning + 1, VIBRATO_CENT), (beginning + 6, VIBRATO_CENT), (beginning + 7, 0)]
        for mute_title, velocity_level in BRASS_MUTES.get(name, []):
            if title_ == mute_title:
                mute.append((beginning, velocity_level))
        if title_ == "Wah (harmon)":
            # with the harmon the hand closed, open after a quarter (the value without a lane is open)
            wah += [(beginning, 0), (beginning + 3, 1)]
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes)}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["vibrato"] = [list(p) for p in vibrato]
    m["lanes"]["switches"] = {}
    if mute:
        m["lanes"]["switches"]["mute"] = [list(p) for p in mute]
    if wah:
        m["lanes"]["switches"]["wah"] = [list(p) for p in wah]
    return m


# 36-10e: the ways of the bow as a note pattern — the way of bowing is an articulation of the note (BO26 a), *Tasto*,
# *Ponticello* and the mute are switch lanes. The strings from the lowest as in the presets of the core
# (`InstrumentModels/src/bow/BowCore.cpp`).
SPICCATO, TREMOLO, COL_LEGNO, PIZZICATO = 2048, 4096, 8192, 16384  # `Articulation` (Articulation.hpp)
BOW_STRINGS = {"violin": (55, 62, 69, 76), "viola": (48, 55, 62, 69), "cello": (36, 43, 50, 57), "double_bass": (28, 33, 38, 43)}
BOW_CHORD = {7: (0, 0, 2, 3), 5: (0, 2, 2, 1)}  # a major chord over the lowest string, semitones above every string
CONTACT = {"Tasto": 0, "Ponticello": 2}  # 1 = ordinary


def bow_strings(name):
    return BOW_STRINGS[name.removesuffix("_section")]


def bow_interval(name):
    return bow_strings(name)[1] - bow_strings(name)[0]


def bow_techniques(name):
    """Entries (title, notes as (step, length, pitch, strength, articulations)) per half bar, *Arco* first; the note lies on
    the third string, three semitones above it."""
    b = bow_strings(name)[2] + 3
    fifths = bow_interval(name) == 7
    together = [b, b - 8 if fifths else b - 5]  # a sixth, on the double bass a fourth
    if name.endswith("_section"):
        together.append(b + (7 if fifths else 4))
    short = lambda kind: [(s, 1, b, 0.8, kind) for s in (0, 2, 4, 6)]
    return [
        ("Arco", [(0, 6, b, 0.8, 0)]),
        ("Legato", [(0, 3, b, 0.8, 0), (3, 4, b + 2, 0.8, LEGATO)]),
        ("Slide", [(0, 3, b, 0.8, 0), (3, 4, b + 2, 0.8, SLIDE)]),
        ("Spiccato", short(SPICCATO)),
        ("Tremolo", [(0, 6, b, 0.8, TREMOLO)]),
        ("Col legno", short(COL_LEGNO)),
        ("Pizzicato", short(PIZZICATO)),
        ("Tasto", [(0, 6, b, 0.8, 0)]),
        ("Ponticello", [(0, 6, b, 0.8, 0)]),
        ("Mute", [(0, 6, b, 0.8, 0)]),
        ("Vibrato", [(0, 6, b, 0.8, 0)]),
        ("Double stop", [(0, 6, h, 0.8, 0) for h in together]),
    ]


def bow_techniques_pattern(name):
    articulation_count = bow_techniques(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    notes, vibrato, contact, mute = [], [(0, 0)], [(0, 1)], [(0, 0)]
    for i, (title_, sequence) in enumerate(articulation_count):
        beginning = i * HALF
        for step, length, rise, strength, kind in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            notes.append([beginning + step, length, rise, strength, -1, kind])
        if title_ == "Vibrato":
            vibrato += [(beginning, 0), (beginning + 1, VIBRATO_CENT), (beginning + 6, VIBRATO_CENT), (beginning + 7, 0)]
        if CONTACT.get(title_, 1) != contact[-1][1]:
            contact.append((beginning, CONTACT.get(title_, 1)))
        if int(title_ == "Mute") != mute[-1][1]:
            mute.append((beginning, int(title_ == "Mute")))
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes)}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["vibrato"] = [list(p) for p in vibrato]
    m["lanes"]["switches"] = {"contact": [list(p) for p in contact], "mute": [list(p) for p in mute]}
    return m


# 37-9: tongue, sound and trill of the reed instruments are at the note (37-8e), the soft attack is a switch lane, breath and
# lip are lines of the core
SOFT_TONGUE, STACCATO, SLAP, FLUTTER_TONGUE, SUBTONE = 512, 131072, 262144, 524288, 1048576  # `Articulation` (Articulation.hpp)
TRILL = [2, 6.0, 0.1]  # semitones, pairs of notes per second, start in s


def reed_techniques(name):
    """Entries (title, notes as (step, length, pitch, strength, articulations)) per half bar, *Normal* first."""
    b = note_of_articulations(name)
    held = lambda kind=0: [(0, 6, b, 0.8, kind)]
    bound = lambda kind: [(0, 3, b, 0.8, 0), (3, 4, b + 2, 0.8, kind)]
    short = lambda kind: [(s, 2, b, 0.8, kind) for s in (0, 2, 4, 6)]
    return [
        ("Normal", held()), ("Legato", bound(LEGATO)), ("Soft tongue", bound(SOFT_TONGUE)), ("Slide", bound(SLIDE)),
        ("Staccato", short(STACCATO)), ("Slap", short(SLAP)), ("Flutter tongue", held(FLUTTER_TONGUE)), ("Growl", held(GROWL)),
        ("Subtone", held(SUBTONE)), ("Trill", held()), ("Fall", held(FALL)), ("Doit", held(DOIT)),
        ("Vibrato", held()), ("Soft attack", held()), ("Breath", held()), ("Lip", held()),
    ]


def reed_techniques_pattern(name):
    articulation_count = reed_techniques(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    notes, vibrato, soft, breath, lip = [], [(0, 0)], [(0, 0)], [(0, 1)], [(0, 0)]
    for i, (title_, sequence) in enumerate(articulation_count):
        beginning = i * HALF
        for step, length, rise, strength, kind in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            row_ = [beginning + step, length, rise, strength, -1, kind]
            notes.append(row_ + [[], 0, 0.0, 0.0, TRILL] if title_ == "Trill" else row_)
        if title_ == "Vibrato":
            vibrato += [(beginning, 0), (beginning + 1, VIBRATO_CENT), (beginning + 6, VIBRATO_CENT), (beginning + 7, 0)]
        if title_ == "Soft attack":
            soft += [(beginning, 1), (beginning + HALF, 0)]
        if title_ == "Breath":  # soft, swelling to more than the note says
            breath += [(beginning, 1), (beginning, 0.4), (beginning + 5, 1.5), (beginning + 7, 1.5), (beginning + 7, 1)]
        if title_ == "Lip":  # loose, then firm
            lip += [(beginning, 0), (beginning, -1), (beginning + 5, 1), (beginning + 7, 1), (beginning + 7, 0)]
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes, key=lambda n: n[:3])}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["vibrato"] = [list(p) for p in vibrato]
    m["lanes"]["switches"] = {"softAttack": [list(p) for p in soft]}
    m["lanes"]["lines"] = {"breath": [list(p) for p in breath], "lip": [list(p) for p in lip]}
    return m


def pipe_techniques(name):
    """38-9: entries as in `reed_techniques`, *Normal* first."""
    b = note_of_articulations(name)
    held = lambda kind=0: [(0, 6, b, 0.8, kind)]
    bound = lambda kind: [(0, 3, b, 0.8, 0), (3, 4, b + 2, 0.8, kind)]
    if name == "pipe_organ":
        return [("Normal", held()), ("Swell", held()), ("Tremulant", held()), ("Chord", [(0, 6, b + d, 0.8, 0) for d in (-12, 0, 4, 7)])]
    return [
        ("Normal", held()), ("Legato", bound(LEGATO)), ("Soft tongue", bound(SOFT_TONGUE)), ("Slide", bound(SLIDE)),
        ("Staccato", [(s, 2, b, 0.8, STACCATO) for s in (0, 2, 4, 6)]), ("Flutter tongue", held(FLUTTER_TONGUE)), ("Trill", held()),
        ("Fall", held(FALL)), ("Doit", held(DOIT)), ("Vibrato", held()), ("Breath", held()), ("Head" if name == "shakuhachi" else "Lip", held()),
    ]


def pipe_techniques_pattern(name):
    ways = pipe_techniques(name)
    bars = (len(ways) * HALF + BAR - 1) // BAR
    # per lane its points (step within the half bar, value), for the way it belongs to; outside it rests
    moves = {
        "Vibrato": ("vibrato", 0, [(1, VIBRATO_CENT), (6, VIBRATO_CENT), (7, 0)]),
        "Breath": ("breath", 1, [(0, 0.4), (5, 1.5), (7, 1.5), (7, 1)]),  # soft, swelling to more than the note says
        "Lip": ("lip", 0, [(0, -1), (5, 1), (7, 1), (7, 0)]),  # loose, then firm
        "Head": ("head", 0, [(0, -2), (2, -2), (4, 0), (5, 0.5), (7, 0.5), (7, 0)]),  # meri, back, kari
        "Swell": ("swell", 1, [(0, 0), (6, 1)]),
    }
    notes, lanes = [], {}
    for i, (title_, sequence) in enumerate(ways):
        beginning = i * HALF
        for step, length, rise, strength, kind in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            row_ = [beginning + step, length, rise, strength, -1, kind]
            notes.append(row_ + [[], 0, 0.0, 0.0, TRILL] if title_ == "Trill" else row_)
        if title_ in moves:
            lane_name, rest, points = moves[title_]
            lanes[lane_name] = [[0, rest], [beginning, rest]] + [[beginning + s, v] for s, v in points]
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes, key=lambda n: n[:3])}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["vibrato"] = lanes.pop("vibrato", [])
    m["lanes"]["switches"] = {"tremulant": [[0, 0], [2 * HALF, 1], [3 * HALF, 0]]} if name == "pipe_organ" else {}
    m["lanes"]["lines"] = lanes
    return m


# S304 (RG1 a, RG2 a): the registrations of the harpsichord, half a bar each, the default first (8' back, coupled).
# Entries (title, drawn registers, upper manual)
UPPER_MANUAL = 1024  # `Articulation` (Articulation.hpp)
REGISTER_DEFAULTS = {"eightBack": 1, "eightFront": 0, "fourFoot": 0, "coupler": 1, "buffStop": 0}
HARPSICHORD_REGISTER = [
    ("8' back", {}, False),
    ("8' front", {"eightBack": 0, "eightFront": 1}, False),
    ("8' + 8'", {"eightFront": 1}, False),
    ("8' + 4'", {"fourFoot": 1}, False),
    ("Full", {"eightFront": 1, "fourFoot": 1}, False),
    ("Buff stop", {"buffStop": 1}, False),
    ("Upper manual", {"eightFront": 1, "fourFoot": 1}, True),
    ("Uncoupled", {"eightFront": 1, "fourFoot": 1, "coupler": 0}, False),
]


def harpsichord_register(name):
    """The pattern *Techniques* of the harpsichord: one triad per registration, the registers as switch lanes."""
    lo, hi = key_range(name)
    three = chord(note_of_articulations(name), lo, hi)
    bars = (len(HARPSICHORD_REGISTER) * HALF + BAR - 1) // BAR
    notes, status = [], {}
    lane_list = {k: [] for k in REGISTER_DEFAULTS}
    for i, (_, tension, top) in enumerate(HARPSICHORD_REGISTER):
        notes += [[i * HALF, 6, h, 0.8, -1, UPPER_MANUAL if top else 0] for h in three]
        for k, default_value in REGISTER_DEFAULTS.items():
            number_value = tension.get(k, default_value)
            if number_value != status.get(k):
                lane_list[k].append([i * HALF, number_value])
                status[k] = number_value
    m = {"name": "Techniques", "kind": "instrument", "bars": bars, "instrument": name, "volume": VOLUMES, "pan": 0.0,
         "mute": False, "notes": sorted(notes)}
    m["lanes"] = {k: [] for k in ("sustain", "sostenuto", "expression", "vibrato", "pitch")}
    m["lanes"]["switches"] = {k: p for k, p in lane_list.items() if len(p) > 1}
    return m


def nuances(name, kit):
    lo, hi = key_range(name)
    if lo < hi:
        first_one = note_pattern(name)
    else:
        first_one = strength_pattern(name, kit)
    patterns = [first_one]
    channels = [(first_one["name"], [(first_one["name"], 0, 1)])]
    if name in ARTICULATIONS:
        patterns.append(articulations_pattern(name, kit))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in STRING_OF_ARTICULATIONS:
        patterns.append(string_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name == "harpsichord":
        patterns.append(harpsichord_register(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in BRASS:
        patterns.append(brass_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in BOWED + BOWED_LOCAL:
        patterns.append(bow_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in REED_PIPES:
        patterns.append(reed_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in JET_PIPES:
        patterns.append(pipe_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    data = loop(title(name) + " nuances", "", BPM, loudness("modelled_instruments/" + name, 1.0 if name in BOWED_LOCAL else LOOP_VOLUME), patterns, channels)
    if name in REED_PIPES + JET_PIPES:
        data["version"] = 28  # the trill at the note; `instrument_levels.py --loops` has nothing left to do
        for k in data["channels"]:
            k["gain"] = 0.0
    return data


# --- the ensemble -------------------------------------------------------------

# Am – F – C – G
CHORDS = [(57, 60, 64), (53, 57, 60), (48, 52, 55), (55, 59, 62)]
FUNDAMENTALS_TIMPANI = [52, 53, 48, 55]  # E3, F3, C3, G3 — the timpani range from C3 to G3
# (step, length, pitch, velocity) per bar
MELODY = [
    [(0, 4, 76, 0.8), (4, 2, 72, 0.6), (6, 2, 74, 0.65), (8, 6, 76, 0.8), (14, 2, 79, 0.6)],
    [(0, 4, 77, 0.8), (4, 4, 76, 0.65), (8, 4, 72, 0.7), (12, 4, 69, 0.6)],
    [(0, 4, 72, 0.75), (4, 2, 74, 0.6), (6, 2, 76, 0.65), (8, 8, 79, 0.85)],
    [(0, 4, 79, 0.8), (4, 4, 77, 0.65), (8, 4, 74, 0.7), (12, 4, 71, 0.6)],
]


def per_chord(action):
    notes = []
    for bar, a in enumerate(CHORDS):
        for s, l, h, w in action(bar, a):
            notes.append((bar * BAR + s, l, h, w))
    return notes


def melody(offset=0, strength=1.0):
    return [(t * BAR + s, l, h + offset, round(w * strength, 2)) for t, bar in enumerate(MELODY) for s, l, h, w in bar]


def ensemble_kit(kit, filled):
    lane_list = [
        (lane("Bass drum", "kick", kit), {0: 1.0, 7: 0.5, 8: 0.85, (3, 14): 0.7}),
        (lane("Snare", "snare", kit), {4: 1.0, 12: 1.0, (3, 15): 0.6}),
        (lane("Cross-stick", "rim", kit), {2: 0.5, 10: 0.5}),
        (lane("Low tom", "tom 1", kit), {(3, 10): 0.8, (3, 12): 0.9}),
    ]
    if filled:
        lane_list += [
            (lane("Conga", "perc 1", kit), {3: 0.7, 6: 0.85, 11: 0.7, 14: 0.85}),
            (lane("Bongo", "perc 2", kit), {1: 0.5, 5: 0.45, 9: 0.5, 13: 0.45}),
            (lane("Tabla", "perc 3", kit), {s: (0.7 if s % 4 == 0 else 0.4) for s in range(0, 16, 2)}),
        ]
    bars = 4
    return {"name": "Drums full" if filled else "Drums", "kind": "drumkit", "bars": bars,
            "tracks": [s for s, _ in lane_list], "rows": [row(z, bars) for _, z in lane_list], "kit": "modelled_drums"}


def ensemble(kit):
    p = []

    def m(name, inst, notes, loudness, pan, lane_list=None):
        p.append(pattern_free(name, inst, notes, loudness, pan, 4, lane_list))

    pedal_per_bar = {"sustain": [pt for t in range(4) for pt in ((t * BAR + 0.25, 1.0), (t * BAR + 15.5, 0.0))]}
    m("Timpani", "timpani", [(t * BAR, 4, FUNDAMENTALS_TIMPANI[t], 0.85) for t in range(4)] + [(3 * BAR + 12, 2, 55, 0.6), (3 * BAR + 14, 2, 55, 0.75)],
      0.55, -0.35)
    m("Marimba", "marimba", per_chord(lambda t, a: [(s, 2, (a[0] - 12, a[0], a[2] - 12, a[0])[i % 4], 0.8 if i % 4 == 0 else 0.55)
                                                    for i, s in enumerate(range(0, 16, 2))]), 0.5, -0.15)
    m("Upright", "upright_piano", per_chord(lambda t, a: [(s, 2, h, 0.55) for s in (2, 6, 10, 14) for h in a]), 0.4, -0.25)
    m("Vibraphone", "vibraphone", per_chord(lambda t, a: [(0, 16, h + 12, 0.5) for h in a]), 0.4, 0.3, pedal_per_bar)
    m("Xylophone", "xylophone", melody(), 0.45, 0.2)
    m("Kalimba", "kalimba", per_chord(lambda t, a: [(s, 1, (a[0] + 12, a[1] + 12, a[2] + 12, a[1] + 24)[i % 4], 0.5)
                                                    for i, s in enumerate(range(0, 16, 2))]), 0.4, 0.4)
    m("Reed EP", "reed_electric_piano", per_chord(lambda t, a: [(0, 6, a[0] - 12, 0.65), (8, 4, a[0] - 12, 0.55), (12, 4, a[2] - 12, 0.5)]), 0.45, -0.1)
    m("Tubular bells", "tubular_bells", [(0, 16, 57, 0.8), (2 * BAR, 16, 60, 0.7)], 0.35, 0.1)
    m("Clavinet", "clavinet_modal", per_chord(lambda t, a: [(s, 1, (a[0], a[0] + 12, a[1], a[0] + 12)[i % 4], 0.75 if i % 4 == 0 else 0.5)
                                                            for i, s in enumerate((0, 2, 3, 6, 8, 10, 11, 14))]), 0.4, -0.4)
    # second half
    m("Grand piano", "grand_piano", melody(0, 0.9) + per_chord(lambda t, a: [(0, 16, a[0] - 24, 0.6)]), 0.45, 0.0, pedal_per_bar)
    m("Glockenspiel", "glockenspiel", melody(12, 0.8), 0.3, 0.35)
    m("Celesta", "celesta", per_chord(lambda t, a: [(0, 8, a[2] + 12, 0.55), (8, 8, a[1] + 12, 0.5)]), 0.4, -0.3)
    m("Tine EP", "tine_electric_piano", per_chord(lambda t, a: [(s, 2, h, 0.55) for s in (0, 6, 12) for h in a]), 0.45, 0.25,
      pedal_per_bar)
    m("Electric grand", "electric_grand_piano", per_chord(lambda t, a: [(4, 1, h, 0.6) for h in a] + [(12, 1, h, 0.6) for h in a]),
      0.4, -0.2)
    m("Honky-tonk", "honky_tonk_piano", [(3 * BAR + s, 1, h, 0.6) for s, h in ((8, 79), (9, 77), (10, 76), (11, 74), (12, 72),
                                                                             (13, 71), (14, 67), (15, 62))], 0.4, 0.3)
    p.append(ensemble_kit(kit, False))
    p.append(ensemble_kit(kit, True))
    first = ["Timpani", "Marimba", "Upright", "Vibraphone", "Xylophone", "Kalimba", "Reed EP", "Tubular bells", "Clavinet"]
    second = ["Grand piano", "Glockenspiel", "Celesta", "Tine EP", "Electric grand", "Honky-tonk"]
    continuous = {"Timpani", "Marimba", "Vibraphone", "Clavinet"}
    channels = [("Drums", [("Drums", 0, 1), ("Drums full", 4, 1)])]
    for name in first:
        channels.append((name, [(name, 0, 2 if name in continuous else 1)]))
    for name in second:
        channels.append((name, [(name, 4, 1)]))
    return loop("Modelled ensemble", "Fusion", 100, loudness("modelled_instruments/modelled_ensemble", 0.25), p, channels)


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--root", default=str(HERE), help="folder asset/loop (or a copy)")
    parts.add_argument("--local", action="store_true", help="only the double bass and its section, to local/loops (not in the repo)")
    arguments = parts.parse_args()
    root = Path(arguments.root)
    if arguments.local:
        target_path = root / "local" / "loops"
        target_path.mkdir(parents=True, exist_ok=True)
        for name in BOWED_LOCAL:
            (target_path / (name + ".lvloop")).write_text(as_text(nuances(name, {})), encoding="utf-8", newline="\n")
        print(len(BOWED_LOCAL), "loops of the nuances, only on this computer")
        return
    target_path = root / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    kit = kit_roles()
    for name in ALL:
        (target_path / (name + ".lvloop")).write_text(as_text(nuances(name, kit)), encoding="utf-8", newline="\n")
    (target_path / "modelled_ensemble.lvloop").write_text(as_text(ensemble(kit)), encoding="utf-8", newline="\n")
    print(len(ALL), "loops of the nuances and the ensemble")


if __name__ == "__main__":
    main()
