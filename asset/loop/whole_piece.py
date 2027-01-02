"""Shared writer of the whole pieces under `modelled_instruments/full/` (partial plan GS-2, S255;
docs/audio/Spielweisen_Konzept.md §5). Extracted from `make_grand_piano_loops.py` (Nocturne, 31d-9): converts
score bars into steps of the loop and handles dynamics and pedal after N2 a, N3 a, DY1 a; fractions of steps
as an offset after N1 a. No randomness: two runs yield the same file.

A piece is a dict bar -> dict with the fields described in `nocturne_op9_2.py`: per voice a list
(start, duration, [tone names], optional ">" for an accent), `ped` (list (start, 1|0) or a name from
`PieceSet.pedal_rules`), `dyn` (list (start, sign)), optional `bars` (how many loop bars the score bar occupies).

Since SPT-6a (S267) the tempo lane: `bpm` = list (start, BPM) — a jump to this tempo — or (start, BPM, q) —
a ramp from the previous point to here after Friberg & Sundberg with this q (TP1-1 a). Every value must be sourced
(AG1 a); words like *rit.* stay under `tempo`. `Piece.tempo` turns this into the points of the `.lvloop` (`tempo`).
Since SPT-6b `agogik` = the same entries with a factor instead of BPM: factor times base tempo (the BPM field of the loop),
after AG3 a (ratios to the base tempo) and AG6 a; within a bar first `bpm`, then `agogik`, each in list order. A
jump to the tempo that already applies places only one point (the start of a ramp).

Since GS-5-7 (S259) for the harp (Faure): there `ped` are the pedal changes of the edition as text ("Ré♭ Fa♮"), which
`harp_pedals` turns into the pedal lane (switch lanes `pedalC` … `pedalB`) with the diagram at the start and the added
changes of the data file; `unplayable` checks that every note has a string. A note with the sign "o" (flageolet,
written is the string) carries *Harmonic* at sounding pitch; `PieceSet.let_ring` sets *Let ring* on every note.

Since 34m-10h-5 (S297) for the brass: `bow` = list (start, end[, so many bars later[, "t"]]) per bar — the notes
after the first up to the last under the arc are slurred without the tongue (*Legato*), a repeat of the same tone is
tongued softly (*Soft tongue*): without tonguing it would not exist. "t" (arc with dashes or dots) tongues each one softly. The
arcs apply to the voice `PieceSet.slur_at`.

Since 36-11 (S323) for the bowed strings (`lily_bars.py`): the sign "L" at a note slurs it to the one before it (*Legato*),
"." is a staccato and shortens the note to `PieceSet.staccato` of its value; with `PieceSet.long_hairpins` a *cresc.* reaches to
the next sign also beyond its bar.
"""

import math
import re
from dataclasses import dataclass, field

TONE_NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# Hairpins: direction per sign (DY1 a)
HAIRPINS = {"<": 1, "cresc.": 1, ">": -1, "dim.": -1}

# Articulations of a note (`Articulation.hpp`): Let ring, Harmonic (GS-5-7); Legato, Slide (GS-4, guitar)
LET_RING, HARMONIC, LEGATO, SLIDE = 2, 8, 16, 32
# 34m-10h (BH1 a, brass): slurred with soft tonguing
SOFT_TONGUE = 512

# Flageolet at the fret (GS-4): how many semitones above the open string the partial sounds (fret 12: 2nd, 7: 3rd, 5: 4th)
FLAGEOLET_FRET = {12: 12, 7: 19, 19: 19, 5: 24, 4: 28}

# Pedals of the harp (GS12 a): the switch lanes C D E F G A B, each −1 ♭ / 0 ♮ / +1 ♯; a change is named as in the
# edition ("Ré♭ Fa♮", a "♮" alone applies to the pedal named last)
HARP_PEDALS = ("pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB")
_SYLLABLES = {"Do": 0, "Ré": 1, "Mi": 2, "Fa": 3, "Sol": 4, "La": 5, "Si": 6}
_PEDAL_POSITION = {"♭": -1, "♮": 0, "♯": 1}
_NATURALS = (0, 2, 4, 5, 7, 9, 11)


def pedal_change(text, last=None):
    """"Ré♭ Fa♮" → [(1, −1), (3, 0)] (pedal 0 … 6, setting); "♮" alone applies to `last`."""
    parts = [(_SYLLABLES[s], _PEDAL_POSITION[z]) for s, z in re.findall(r"(Do|Ré|Mi|Fa|Sol|La|Si)([♭♮♯])", text)]
    if not parts and text.strip() == "♮" and last is not None:
        parts = [(last, 0)]
    return parts


def playable_below(rise, diagram):
    """Does a string give the pitch (pitch class) under the diagram?"""
    return any((_NATURALS[i] + diagram[i]) % 12 == rise % 12 for i in range(7))


def pitch(name):
    """„Eb5“, „C#6“, „Bbb5“ → MIDI (C4 = 60)."""
    tone, rest, sign = name[0], name[1:], 0
    while rest and rest[0] in "b#":
        sign += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + TONE_NAMES[tone] + sign


def barre_at(list_, step):
    """The fret of the barré at `step` in the bar (list (step, fret), fret 0 = end); 0 = none."""
    fret = 0
    for s, b in list_:
        if s <= step + 1e-9:
            fret = b
    return fret


def string_in_placement(rise, open_, fret, occupied=()):
    """CA1 a: the string (position counted from the lowest) on which `height` (as written) lies within fret `fret` … `fret`+4;
    `open_` the open strings as written, from the highest on, `occupied` the strings of the other tones of the chord.
    Two possible: the lower fret. −1 = none (the program chooses)."""
    candidates = [(rise - o, len(open_) - 1 - i) for i, o in enumerate(open_)
                  if fret <= rise - o <= fret + 4 and len(open_) - 1 - i not in occupied]
    return min(candidates)[1] if candidates else -1


def note_with_offset(place, duration, rise, db, voice, string_index=-1, kind=0, bend=None):
    """One line of version 14: fractions as step + offset of the start, length + offset of the end (N1 a);
    the strength as a factor of the velocity level (N2 a)."""
    step = math.floor(place + 1e-9)
    length = max(1, math.ceil(duration - 1e-9))
    return [step, length, rise, round(10 ** (db / 20), 4), string_index, kind, bend or [], voice,
            round(place - step, 6), round(duration - length, 6)]


@dataclass
class PieceSet:
    """What a piece needs besides its bars."""
    bar: int  # Steps per score bar
    pickup_bar: int  # Step of the pickup in bar 0, in the loop it lies at 0 (N7 a); 0 without a pickup
    levels: dict  # Sign -> dB of the velocity level (N2 a)
    default_value: str  # Level before the first sign
    voices: dict  # Field in the bar -> number of the voice (N5 a)
    accent_db: float = 4.0
    gabel_db: float = 4.0  # a hairpin without a letter at its end leads this far (DY1 a)
    pedal_rules: dict = field(default_factory=dict)  # Name -> list (start, 1|0) in the bar
    # GS-5-7 (GS14 a): every note with *Let ring* (the harp: sounds until the next pluck of its string)
    let_ring: bool = False
    # GS-4 (guitar): the open strings at written pitch, from the highest (string 1) on. If the list is set,
    # the signs of the guitar apply (`capricho_arabe.py`): `s1` … string per tone, `L` Legato, `G` Slide, `o<fret>`
    # flageolet on the open string of the written pitch; otherwise those of the harp ("o" = octave flageolet).
    strings_written: tuple = ()
    # how many octaves below the notation the piece sounds (guitar: 1)
    octaves_lower: int = 0
    # Steps of the loop per step of the data (the data in sixteenths, the loop finer, so that grace notes have a
    # step of their own — the planning merges notes of one step into one stroke)
    fineness: int = 1
    # CA1 a (S262): without a circle, within a barré (`barre` = list (step, fret) per bar, fret 0 = end) the string that
    # frets the tone in fret n … n+4; without a barré or without a fitting string the program chooses
    string_from_barre: bool = False
    # DT2 a (S276, brass): one table per key (MIDI -> sign -> dB); a note takes the table of its key, keys
    # without an entry the fixed `steps`. Empty = as before, bit for bit.
    steps_per_key: dict = field(default_factory=dict)
    # 34m-10h-5 (S297, brass): the field of the voice the arcs (`bow`) apply to; empty = no arcs
    slur_at: str = ""
    # 36-11 (S323, bowed strings): how much of its value a note with a dot sounds
    staccato: float = 1.0
    # 36-11 (S323): a hairpin reaches to the next sign, however many bars later
    long_hairpins: bool = False
    # 38-10 (S331): the same for notes shorter than an eighth (0 = as `staccato`): on a wind instrument half of a fast sixteenth ends
    # before the tone has grown
    staccato_short: float = 0.0
    # 38-10 (S331): articulation every note of the piece carries besides its own (the Adagio of K. 285: *Pizzicato*)
    kind: int = 0


class Piece:
    """Converts the score bars into steps of the loop and handles dynamics and pedal after N2 a, N3 a, DY1 a."""

    def __init__(self, bars, set_):
        self.bars = bars
        self.set_ = set_
        self.beginning, place = {}, 0
        for t in sorted(bars):
            self.beginning[t] = place
            place += bars[t].get("bars", 1) * set_.bar
        self.end = place - set_.pickup_bar
        self.markers = [(self.position(t, s), z) for t in sorted(bars) for s, z in bars[t]["dyn"]]

    def position(self, bar, step):
        return self.beginning[bar] + step - self.set_.pickup_bar

    def bar_end(self, position):
        for t in sorted(self.bars):
            end = self.position(t, 0) + self.bars[t].get("bars", 1) * self.set_.bar
            if end > position:
                return end
        return self.end

    def tempo(self, bpm):
        """The tempo lane from the fields `bpm` (SPT-6a): list of dicts like `tempoAlsJson` (position in steps of the
        loop, BPM, q). Before the first point `bpm` applies (the BPM field of the loop). A jump places two points at one
        position: the tempo before (it applies up to here, a straight line of equal height) and the new one. A tempo at the first
        bar after the pickup applies including the pickup (it belongs to the phrase), i.e. from 0."""
        points, now = [], bpm
        for t in sorted(self.bars):
            entries = [(e, 1.0) for e in self.bars[t].get("bpm", [])]
            entries += [(e, bpm) for e in self.bars[t].get("agogik", [])]
            for entry, times in entries:
                beginning, number_value = entry[0], round(float(entry[1]) * times, 4)
                position = max(0, self.position(t, beginning)) * self.set_.fineness
                if self.set_.pickup_bar and t == 1 and beginning == 0 and not points:
                    position = 0
                if len(entry) > 2:  # Ramp: ends here, begins at the previous point (whose q carries the shape)
                    if not points:
                        raise ValueError(f"Bar {t}: a ramp needs a point before it")
                    points[-1]["q"] = int(entry[2])
                    points.append({"position": position, "bpm": number_value, "q": 3})
                elif number_value == now:  # only one point: a ramp begins here
                    if not (points and points[-1]["position"] == position and points[-1]["bpm"] == number_value):
                        points.append({"position": position, "bpm": number_value, "q": 3})
                else:
                    if position > 0 or points:
                        points.append({"position": position, "bpm": now, "q": 3})
                    points.append({"position": position, "bpm": number_value, "q": 3})
                now = number_value
        return points

    def parameter_table(self, rise=None):
        """The table of the key `height` (DT2 a), otherwise the fixed one."""
        return self.set_.steps_per_key.get(rise, self.set_.levels)

    def base_step(self, position, rise=None):
        """Level from the letters up to `position`; sfp = f on the beat including grace notes before it, then p."""
        levels = self.parameter_table(rise)
        db = levels[self.set_.default_value]
        for place, character in self.markers:
            if place > position:
                break
            if character in levels:
                db = levels[character]
            elif character == "sfp":
                db = levels["f"] if position - place < 2 else levels["p"]
        return db

    def velocity_level(self, position, rise=None):
        """With hairpins (DY1 a): a hairpin reaches to the next sign, at most to the end of its bar;
        if a letter stands there, it leads evenly to its level, otherwise by `gabel_db`. sfz (S276): a
        note that begins at the sign sounds at least f and one accent above its surroundings; after that the
        level before applies again."""
        levels = self.parameter_table(rise)
        db = self.base_step(position, rise)
        for i, (place, character) in enumerate(self.markers):
            if character not in HAIRPINS or place > position:
                continue
            next_ = self.markers[i + 1] if i + 1 < len(self.markers) else None
            end = min(next_[0], self.bar_end(place)) if next_ else self.bar_end(place)
            if next_ and self.set_.long_hairpins:
                end = next_[0]
            if not place <= position < end:
                continue
            start = self.base_step(place, rise)
            target_path = start + HAIRPINS[character] * self.set_.gabel_db
            if next_ and next_[0] == end and next_[1] in levels:
                target_path = levels[next_[1]]
            elif next_ and next_[0] == end and next_[1] == "sfp" and self.set_.long_hairpins:
                target_path = levels["f"]
            db = start + (target_path - start) * (position - place) / (end - place)
        if any(z == "sfz" and abs(position - place) < 0.5 for place, z in self.markers):
            db = max(levels["f"], db + self.set_.accent_db)
        return db

    def notes(self):
        if self.set_.strings_written:
            return self.guitar_notes()
        notes = []
        for t in sorted(self.bars):
            for field_, voice in self.set_.voices.items():
                # `8va` = {field: octaves}: how many octaves higher the written notes sound (Faure, GS-5)
                octaves = self.bars[t].get("8va", {}).get(field_, 0)
                for entry in self.bars[t].get(field_, []):
                    beginning, duration, tones = entry[:3]
                    place = self.position(t, beginning)
                    # fourth field: signs as text — ">" accent (Nocturne), "o" flageolet (Faure, GS-5)
                    character = entry[3] if len(entry) > 3 else ""
                    # "8" in the sign: this note stands under 8va (8va in the middle of the bar); "o": written is the
                    # string, the note carries *Harmonic* at sounding pitch, an octave higher (GS13 a, GS-5-7)
                    flageolet = "o" in character
                    high = 12 * (octaves + (1 if "8" in character else 0) + (1 if flageolet else 0))
                    kind = (LET_RING if self.set_.let_ring else 0) | (HARMONIC if flageolet else 0)
                    kind |= (LEGATO if "L" in character else 0) | self.set_.kind
                    if "." in character:
                        duration *= self.set_.staccato_short if self.set_.staccato_short and duration < 2 else self.set_.staccato
                    for tone in tones:
                        rise = pitch(tone) + high
                        # the level per note at its key (DT2 a); without a table per key the same for all tones
                        db = min(0.0, self.velocity_level(place, rise) + (self.set_.accent_db if ">" in character else 0))
                        notes.append(note_with_offset(place, duration, rise, db, voice, kind=kind))
        notes.sort(key=lambda n: (n[0], n[8], n[2]))
        if self.set_.slur_at:
            self.bind(notes, self.set_.voices[self.set_.slur_at])
        return notes

    def bind(self, notes, voice):
        """The arcs applied to the notes of the monophonic `voice` (34m-10h-5). An arc whose end hits no note or under
        which a rest lies is a reading error and aborts."""
        series = sorted((n for n in notes if n[7] == voice), key=lambda n: n[0] + n[8])
        for t in sorted(self.bars):
            for bow in self.bars[t].get("bogen", []):
                from_ = self.position(t, bow[0])
                to = self.position(t + (bow[2] if len(bow) > 2 else 0), bow[1])
                soft = len(bow) > 3 and bow[3] == "t"
                slurred = [i for i, n in enumerate(series) if from_ + 1e-3 < n[0] + n[8] < to + 1e-3]
                if not slurred or slurred[0] == 0 or abs(series[slurred[-1]][0] + series[slurred[-1]][8] - to) > 1e-3:
                    raise ValueError(f"Bar {t}: slur {bow} does not end on a note")
                for i in slurred:
                    previous, note = series[i - 1], series[i]
                    if abs(previous[0] + previous[8] + previous[1] + previous[9] - note[0] - note[8]) > 1e-3:
                        raise ValueError(f"Bar {t}: under the slur {bow} there is a rest before step {note[0]}")
                    note[5] |= SOFT_TONGUE if soft or note[2] == previous[2] else LEGATO

    def guitar_notes(self):
        """The signs of the guitar (GS-4): string per tone (`s1` … in the order of the tones), `L` / `G` on the note
        that is slurred / glides from the previous one of the same string, `o<fret>` flageolet — written is the open
        string, sounding its partial, the string from the written pitch. String 1 is the highest; in the loop the
        string counts from the lowest (position in `StringSet::empty`). Without a sign the program chooses the string."""
        open_ = [pitch(t) for t in self.set_.strings_written]
        count, lower, fine = len(open_), 12 * self.set_.octaves_lower, self.set_.fineness
        notes = []
        for t in sorted(self.bars):
            for field_, voice in self.set_.voices.items():
                for entry in self.bars[t].get(field_, []):
                    beginning, duration, tones = entry[:3]
                    character = (entry[3] if len(entry) > 3 else "").split()
                    place = self.position(t, beginning)
                    db = min(0.0, self.velocity_level(place) + (self.set_.accent_db if ">" in character else 0))
                    strings = [int(z[1:]) for z in character if re.fullmatch(r"s\d", z)]
                    fret = next((int(z[1:]) for z in character if re.fullmatch(r"o\d+", z)), None)
                    kind = (LEGATO if "L" in character else 0) | (SLIDE if "G" in character else 0)
                    placement = barre_at(self.bars[t].get("barre", []), beginning) if self.set_.string_from_barre else 0
                    occupied = [count - s for s in strings]
                    for k, tone in enumerate(tones):
                        rise, string_index, tone_kind = pitch(tone), -1, kind
                        if k < len(strings):
                            string_index = count - strings[k]
                        elif placement > 0 and not kind and fret is None:
                            string_index = string_in_placement(rise, open_, placement, occupied)
                            if string_index >= 0:
                                occupied.append(string_index)
                        if fret is not None:
                            string_index = count - 1 - open_.index(rise)  # written is the open string
                            rise += FLAGEOLET_FRET[fret]
                            tone_kind |= HARMONIC
                        notes.append(note_with_offset(place * fine, duration * fine, rise - lower, db, voice, string_index=string_index,
                                                      kind=tone_kind))
        notes.sort(key=lambda n: (n[0], n[8], n[2]))
        return notes

    def pedal(self):
        points = []
        for t in sorted(self.bars):
            ped = self.bars[t].get("ped", [])
            if isinstance(ped, str):
                ped = self.set_.pedal_rules[ped]
            points += [(self.position(t, s), w) for s, w in ped]
        return [[float(place), float(w)] for place, w in sorted(p for p in points if p[0] >= 0)]

    def harp_pedals(self, start, added=None):
        """The pedal lane of the harp (GS12 a, GS12-1 a): at the start the diagram `start` (C … B), then the changes from
        `ped` (printed) and `added` (bar -> list (start, pedal); the data file carries the remark, GS15-1 a)
        at their position. Returns the switch lanes {name: [[position, setting], ...]}; several changes of one pedal at
        the same position: the last one."""
        changes = []
        for t in sorted(self.bars):
            last = None
            for s, text in self.bars[t].get("ped", []):
                for pedal, pedal_position in pedal_change(text, last):
                    changes.append((self.position(t, s), pedal, pedal_position))
                    last = pedal
            for s, text in (added or {}).get(t, []):
                changes += [(self.position(t, s), p, w) for p, w in pedal_change(text)]
        lanes_ = {name: [[0.0, float(start[i])]] for i, name in enumerate(HARP_PEDALS)}
        for position, pedal, pedal_position in sorted(changes, key=lambda w: w[0]):  # stable: printed before added
            points = lanes_[HARP_PEDALS[pedal]]
            if abs(points[-1][0] - position) < 1e-9:
                points[-1][1] = float(pedal_position)
            else:
                points.append([float(position), float(pedal_position)])
        return lanes_

    def unplayable(self, pedals):
        """The notes (bar, tone as written) that have no string under the pedal lane at their start — empty if
        every one is playable (a flageolet counts with its string, the written pitch)."""
        missing = []
        for t in sorted(self.bars):
            for field_ in self.set_.voices:
                for entry in self.bars[t].get(field_, []):
                    place = self.position(t, entry[0])
                    diagram = [next(w for s, w in reversed(pedals[n]) if s <= place + 1e-9) for n in HARP_PEDALS]
                    missing += [(t, tone) for tone in entry[2] if not playable_below(pitch(tone), diagram)]
        return missing


def lane_list(sustain=None, switches=None):
    """The lanes of a pattern, always all fields (version 14)."""
    return {"sustain": sustain or [], "sostenuto": [], "expression": [], "vibrato": [], "pitch": [],
            "switches": switches or {}}
