"""Write the bundled chords (S137, stage 26b; Patrik's decisions S-T3 a, S-T4 a, S-T6 a,
docs/audio/Saiten_Konzept.md §1).

    python -I asset/loop/chords/make_chords.py <folder with guitar.json and ukulele.json>

The folder is the npm package `@tombatossals/chords-db` 0.5.1 (`lib/guitar.json`, `lib/ukulele.json`,
`LICENSE`), downloaded S137 to `...\\cmake\\ChordsDb\\0.5.1`, since S155 on the removable disk under
`E:\\samples\\ChordsDb\\0.5.1` — outside the repo, like the originals of the
samples. Writes one file `<collection>.lvchords` per collection next to this script (format
`lumiviz-chord-collection` version 1, `loop/Chord.hpp`; since S167, AK1 a): in the header the tuning
`open` of the chord diagrams (missing for `voicings`), under `chords` one line per chord — `name` and
the object of an `.lvchord` (version 1). One file instead of thousands: Windows checks every file when it is
first opened, 6373 single ones took 25.6 s that way, six collections 34 ms (measured S167).

- `guitar`, `ukulele`: every placement from chords-db (MIT, D. Rubert; `CREDITS.md`). The frets are given
  there from `baseFret` (1 = the fret `baseFret`); they are converted to frets from the nut and checked against
  `midi` of the source — a deviation aborts.
- `drop_d`, `bass`, `violin`: computed by the rule from S-T4 a (`computed`), `origin`
  `computed`: the chord tones across the strings, a span of at most four frets, open strings
  preferred, the fundamental in the bass, at most four fingers (a barre counts as one), the
  sounding strings without a gap.
- `lute`, `oud` (since S240, 34k-8f, GR1 a): likewise, on the tuning of the core `pluckedString` (a course
  is one string) and only up to the limit of its frets (`COMPUTED_FRETS`, ZG2 a); whether the tuning
  is still that of the core is checked by `test_LoopPluckCore.cpp` (guard 34k-8f-2).
- `voicings`: per fundamental and kind the root position, inversions and a wide position (textbook knowledge,
  `INTERVALS`).

It reads the kinds (`INTERVALS`) from `types.json` next to it — the program reads the same file
(`chordKinds()`, S-T13 a); it is not an output of this script.

Collection and `name` make up the sound ref in the program (`guitar/c_major_1`). No randomness: two runs
yield the same files, the chords ordered by name. Beforehand the collections and the
folders with single `.lvchord` from the time before S167 are deleted (everything here is generated). At the
end: the number per collection — `test_LoopChord.cpp` carries it.
"""
import itertools
import json
import pathlib
import sys

FOLDER = pathlib.Path(__file__).parent

# the names of the fundamentals as in `rootNoteNames()` (Chord.cpp)
ROOT_NOTES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
SCALE_STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# the distances of the kinds in semitones above the fundamental — from `types.json` next to it, which
# the program reads too (S-T13 a; textbook knowledge, the names as in chords-db)
INTERVALS = {t["name"]: t["steps"]
             for t in json.loads((FOLDER / "types.json").read_text(encoding="utf-8"))["types"]}
# computed chord diagrams: these kinds (S-T4 a; chosen by Claude — the common ones of up to four tones)
COMPUTED_KINDS = ["major", "minor", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug", "m7b5", "6", "m6", "add9"]
# Tunings without a source (the bundled instruments, `make_string_instruments.py`)
COMPUTED_TUNINGS = {
    "drop_d": [38, 45, 50, 55, 59, 64],
    "bass": [28, 33, 38, 43],
    "violin": [55, 62, 69, 76],
    # since S240 (34k-8f, GR1 a): lute and oud as the core `pluckedString` tunes them
    # (InstrumentModels/src/pluck/Strings.cpp: lute after Woodhouse & Lynch-Aird 2019, oud D'Addario EJ95A)
    "lute": [38, 41, 43, 48, 53, 57, 62, 67],
    "oud": [36, 41, 45, 50, 55, 60],
}
# the limit of the frets of an instrument of the core (`CoreStringSet::frets`); without an entry the rule searches up to
# `PLACEMENT_TO` as before
COMPUTED_FRETS = {"lute": 12, "oud": 16}  # Oud GS7-3-1 a (S260)
PLACEMENTS_MAX = 3      # at most this many computed placements per chord
SPAN = 3         # at most four frets: the highest fretted one at most three above the lowest
PLACEMENT_TO = 12      # the search goes up to the placement at the 12th fret
# Voicings: these kinds (the triads and four-note chords; chosen by Claude)
VOICING_KINDS = ["major", "minor", "dim", "aug", "sus2", "sus4", "6", "m6", "7", "maj7", "m7", "m7b5",
                 "dim7", "7sus4", "mmaj7", "add9", "9", "maj9", "m9"]


def root_note(name):
    tone = SCALE_STEP[name[0].upper()]
    if name[1:] == "#":
        tone += 1
    elif name[1:] == "b":
        tone -= 1
    return tone % 12


def spelling(tone):
    """`C#` -> `cs`, `Eb` -> `eb` (for file names)."""
    return ROOT_NOTES[tone].lower().replace("#", "s")


def kind_name(kind):
    """`7#9` -> `7s9`, `m/C#` -> `m_over_cs` — as `ownName` accepts it."""
    parts = kind.split("/")
    name = parts[0].replace("#", "s")
    if len(parts) > 1:
        name = (name + "_" if name else "") + "over_" + spelling(root_note(parts[1]))
    return name.lower()


def symbol(entry_key, kind):
    """The title: `C`, `Cm`, `C7`, `C/E` — the way chord symbols are written."""
    if kind == "major":
        return entry_key
    if kind == "minor":
        return entry_key + "m"
    return entry_key + kind


def chord_json(title, tone, kind, description_text, origin=None, strings=None, voicing=None):
    o = {"format": "lumiviz-chord", "version": 1, "title": title, "root": ROOT_NOTES[tone], "type": kind}
    if origin:
        o["origin"] = origin
    o["description"] = description_text
    if strings is not None:
        o["strings"] = strings
    else:
        o["voicing"] = voicing
    return o


# the chords per collection (name, object of an `.lvchord`); `write_collections` stores them
COLLECTIONS = {}

DESCRIPTION = {
    "guitar": "Guitar, standard tuning: every position from chords-db 0.5.1 (MIT, D. Rubert).",
    "ukulele": "Ukulele, standard tuning: every position from chords-db 0.5.1 (MIT, D. Rubert).",
    "drop_d": "Guitar, drop D: computed by rule (no source for this tuning).",
    "bass": "Bass, four strings: computed by rule (no source for this tuning).",
    "violin": "Violin: computed by rule (no source for this tuning).",
    "lute": "Lute, eight courses (tuning of the core pluckedString): computed by rule up to fret 12 (no source for this tuning).",
    "oud": "Oud, six courses (tuning of the core pluckedString): computed by rule up to fret 12 (no source for this tuning).",
    "voicings": "Voicings without strings: root position, inversions and an open position per chord type.",
}


def collect(collection, name, data):
    COLLECTIONS.setdefault(collection, []).append((name, data))


def write_collections():
    """One `.lvchords` per collection: the header on several lines, one line per chord (readable diffs)."""
    for collection, chord_list in COLLECTIONS.items():
        chord_list = sorted(chord_list)
        if len({n for n, _ in chord_list}) != len(chord_list):
            sys.exit(f"{collection}: a name occurs twice")
        tunings = {tuple(d["strings"]["open"]) if "strings" in d else None for _, d in chord_list}
        if len(tunings) != 1:
            sys.exit(f"{collection}: more than one tuning")
        tuning = tunings.pop()
        header = [f'    "format": "lumiviz-chord-collection"', f'    "version": 1',
                f'    "description": {json.dumps(DESCRIPTION[collection], ensure_ascii=False)}']
        if tuning is not None:
            header.append(f'    "open": {json.dumps(list(tuning))}')
        rows = ["        " + json.dumps({"name": n, **d}, ensure_ascii=False) for n, d in chord_list]
        text = "{\n" + ",\n".join(header) + ',\n    "chords": [\n' + ",\n".join(rows) + "\n    ]\n}\n"
        (FOLDER / f"{collection}.lvchords").write_text(text, encoding="utf-8", newline="\n")


def placement_text(number, frets):
    """`Position 1, open` (an open string sounds) or `Position 2, from fret 3` (the lowest fretted one)."""
    if 0 in frets:
        return f"Position {number}, open"
    return f"Position {number}, from fret {min(b for b in frets if b > 0)}"


def name_valid(name):
    allowed = set("abcdefghijklmnopqrstuvwxyz0123456789_")
    return 0 < len(name) <= 64 and set(name) <= allowed and not name.startswith("_") and not name.endswith("_") \
        and "__" not in name


# --- from chords-db ------------------------------------------------------------------------------

def from_source(source, instrument):
    data = json.loads((source / f"{instrument}.json").read_text(encoding="utf-8"))
    names = {"E2": 40, "A2": 45, "D3": 50, "G3": 55, "B3": 59, "E4": 64, "G4": 67, "C4": 60, "A4": 69}
    empty = [names[n] for n in data["tunings"]["standard"]]
    count = 0
    for list_ in data["chords"].values():
        for chord in list_:
            entry_key, kind = chord["key"], chord["suffix"]
            tone = root_note(entry_key)
            for number, placement in enumerate(chord["positions"], start=1):
                basis = placement["baseFret"]
                frets = [f if f <= 0 else basis + f - 1 for f in placement["frets"]]
                # against the source: the sounding tones in the order of the strings
                is_playing = [empty[s] + b for s, b in enumerate(frets) if b >= 0]
                if is_playing != placement["midi"]:
                    sys.exit(f"{instrument} {entry_key}{kind} placement {number}: {is_playing} against midi {placement['midi']}")
                barre = sorted({basis + b - 1 for b in placement.get("barres", [])})
                name = f"{spelling(tone)}_{kind_name(kind)}_{number}"
                if not name_valid(name):
                    sys.exit(f"not a valid name: {name}")
                description_text = placement_text(number, frets)
                strings = {"open": empty, "frets": frets, "fingers": placement["fingers"], "barres": barre}
                collect(instrument, name, chord_json(symbol(entry_key, kind), tone, kind, description_text, strings=strings))
                count += 1
    return count


# --- computed (S-T4 a) ----------------------------------------------------------------------------

def fingers_for(frets):
    """The fingers: a barre (the lowest fretted fret on at least two strings) with the
    index finger, the other fretted ones by fret and string with 2, 3, 4. More than four: None."""
    fretted = [(b, s) for s, b in enumerate(frets) if b > 0]
    finger = [0] * len(frets)
    if not fretted:
        return finger, []
    low = min(b for b, _ in fretted)
    at_lowest = [s for b, s in fretted if b == low]
    barre = [low] if len(at_lowest) >= 2 else []
    next_ = 1
    if barre:
        for s in at_lowest:
            finger[s] = 1
        next_ = 2
        rest = sorted((b, s) for b, s in fretted if b != low)
    else:
        rest = sorted(fretted)
    for _, s in rest:
        if next_ > 4:
            return None, []
        finger[s] = next_
        next_ += 1
    return finger, barre


def computed(empty, tone, kind, limit=None):
    """The placements of a chord on these strings by the rule; the best per placement, distinct. With `limit` (since
    S240) only placements whose highest fret is within this limit."""
    placement_to = PLACEMENT_TO if limit is None else limit - SPAN
    levels = {(tone + a) % 12 for a in INTERVALS[kind]}
    required = set(levels)
    if len(INTERVALS[kind]) >= 4:
        required.discard((tone + 7) % 12)  # with four tones the fifth may be missing
    at_least = 3 if len(empty) >= 4 else len(empty)
    best = {}
    for placement in range(0, placement_to + 1):
        selection = []
        for s, l in enumerate(empty):
            possible = [-1]
            if l % 12 in levels:
                possible.append(0)
            for b in range(max(1, placement), placement + SPAN + 1):
                if (l + b) % 12 in levels:
                    possible.append(b)
            selection.append(possible)
        for frets in itertools.product(*selection):
            plays = [s for s, b in enumerate(frets) if b >= 0]
            if len(plays) < at_least or plays != list(range(plays[0], plays[-1] + 1)):
                continue
            is_playing = [empty[s] + frets[s] for s in plays]
            if is_playing[0] != min(is_playing) or is_playing[0] % 12 != tone:
                continue  # the fundamental in the bass
            if not required <= {k % 12 for k in is_playing}:
                continue
            fretted = [b for b in frets if b > 0]
            if fretted and max(fretted) - min(fretted) > SPAN:
                continue
            if limit is not None and max(fretted, default=0) > limit:
                continue
            finger, barre = fingers_for(list(frets))
            if finger is None:
                continue
            low = min(fretted, default=0)
            score = (-len(plays), -sum(1 for b in frets if b == 0), low, sum(fretted))
            entry_key = min(fretted, default=0) // 1
            previous = best.get(entry_key)
            if previous is None or score < previous[0]:
                best[entry_key] = (score, list(frets), finger, barre)
    # distinct placements, the lowest first
    placements = [best[k] for k in sorted(best)]
    seen, result = set(), []
    for _, frets, finger, barre in placements:
        if tuple(frets) in seen:
            continue
        seen.add(tuple(frets))
        result.append((frets, finger, barre))
        if len(result) == PLACEMENTS_MAX:
            break
    return result


def computed_chords():
    numbers = {}
    for folder, empty in COMPUTED_TUNINGS.items():
        count = 0
        for tone in range(12):
            for kind in COMPUTED_KINDS:
                for number, (frets, finger, barre) in enumerate(computed(empty, tone, kind, COMPUTED_FRETS.get(folder)), start=1):
                    name = f"{spelling(tone)}_{kind_name(kind)}_{number}"
                    description_text = placement_text(number, frets) + " — computed by rule (no source for this tuning)"
                    strings = {"open": empty, "frets": frets, "fingers": finger, "barres": barre}
                    collect(folder, name,
                           chord_json(symbol(ROOT_NOTES[tone], kind), tone, kind, description_text, "computed", strings))
                    count += 1
        numbers[folder] = count
    return numbers


# --- Voicings (S-T6 a) -----------------------------------------------------------------------------

def voicings_of_kind(kind):
    """Root position, the inversions, a wide position: (name, description, distances from the lowest)."""
    a = INTERVALS[kind]
    result = [("root", "Root position", a)]
    tones = sorted(x % 12 for x in a) if max(a) < 12 else None
    if tones is not None:
        series = list(a)
        for n in range(1, len(a)):
            series = series[1:] + [series[0] + 12]
            result.append((f"inv{n}", ["", "First", "Second", "Third"][n] + " inversion",
                             [x - series[0] for x in series]))
    if len(a) == 3:
        far_end = [a[0], a[2], a[1] + 12]  # Fundamental, fifth, third an octave higher
        result.append(("open", "Open position", far_end))
    elif len(a) == 4 and max(a) < 12:
        drop2 = sorted([a[0], a[1], a[3], a[2] - 12])  # Drop 2: the second highest an octave lower
        result.append(("drop2", "Drop 2", [x - drop2[0] for x in drop2]))
    return result


def voicings():
    count = 0
    for tone in range(12):
        for kind in VOICING_KINDS:
            for id_, description_text, distances in voicings_of_kind(kind):
                name = f"{spelling(tone)}_{kind_name(kind)}_{id_}"
                collect("voicings", name,
                       chord_json(symbol(ROOT_NOTES[tone], kind), tone, kind, description_text, voicing=distances))
                count += 1
    return count


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    source = pathlib.Path(sys.argv[1])
    for collection in ["guitar", "ukulele", "voicings", *COMPUTED_TUNINGS]:
        (FOLDER / f"{collection}.lvchords").unlink(missing_ok=True)
        old = FOLDER / collection  # the single `.lvchord` from before S167
        if old.is_dir():
            for file in old.glob("*.lvchord"):
                file.unlink()
            old.rmdir()
    numbers = {"guitar": from_source(source, "guitar"), "ukulele": from_source(source, "ukulele")}
    numbers.update(computed_chords())
    numbers["voicings"] = voicings()
    write_collections()
    for folder, count in numbers.items():
        print(f"{folder}: {count}")
    print("total:", sum(numbers.values()))


if __name__ == "__main__":
    main()
