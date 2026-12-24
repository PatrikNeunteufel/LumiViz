"""Die mitgelieferten Akkorde schreiben (S137, Stufe 26b; Entscheide Patrik S-T3 a, S-T4 a, S-T6 a,
docs/audio/Saiten_Konzept.md §1).

    python -I asset/loop/chords/make_chords.py <Ordner mit guitar.json und ukulele.json>

Der Ordner ist das npm-Paket `@tombatossals/chords-db` 0.5.1 (`lib/guitar.json`, `lib/ukulele.json`,
`LICENSE`), geladen S137 nach `...\\cmake\\ChordsDb\\0.5.1`, seit S155 auf der Wechselplatte unter
`E:\\samples\\ChordsDb\\0.5.1` — ausserhalb des Repos, wie die Originale der
Samples. Schreibt neben dieses Skript je Sammlung eine Datei `<sammlung>.lvchords` (Format
`lumiviz-chord-collection` Fassung 1, `loop/Akkord.hpp`; seit S167, AK1 a): im Kopf die Stimmung
`open` der Griffbilder (bei `voicings` fehlt sie), unter `chords` je Akkord eine Zeile — `name` und
das Objekt einer `.lvchord` (Fassung 1). Eine Datei statt tausender: Windows prueft jede Datei beim
ersten Oeffnen, 6373 einzelne brauchten so 25,6 s, sechs Sammlungen 34 ms (gemessen S167).

- `guitar`, `ukulele`: jede Lage aus chords-db (MIT, D. Rubert; `CREDITS.md`). Die Buende stehen
  dort ab `baseFret` (1 = der Bund `baseFret`); umgerechnet wird auf Buende ab dem Sattel und gegen
  `midi` der Quelle geprueft — eine Abweichung bricht ab.
- `drop_d`, `bass`, `violin`: gerechnet nach der Regel aus S-T4 a (`gerechnet`), `origin`
  `computed`: die Akkordtoene ueber die Saiten, hoechstens vier Buende Spannweite, leere Saiten
  bevorzugt, der Grundton im Bass, hoechstens vier Finger (ein Barre zaehlt als einer), die
  klingenden Saiten ohne Luecke.
- `lute`, `oud` (seit S240, 34k-8f, GR1 a): ebenso, an der Stimmung des Kerns `pluckedString` (ein Chor
  ist eine Saite) und nur bis zur Grenze seiner Buende (`GERECHNET_BUENDE`, ZG2 a); ob die Stimmung
  noch die des Kerns ist, prueft `test_LoopZupfKern.cpp` (Waechter 34k-8f-2).
- `voicings`: je Grundton und Art Grundstellung, Umkehrungen und eine weite Lage (Lehrbuchwissen,
  `ABSTAENDE`).

Die Arten (`ABSTAENDE`) liest es aus `types.json` daneben — dieselbe Datei liest das Programm
(`akkordArten()`, S-T13 a); sie ist keine Ausgabe dieses Skripts.

Sammlung und `name` ergeben die Nennung im Programm (`guitar/c_major_1`). Kein Zufall: zwei Laeufe
ergeben dieselben Dateien, die Akkorde nach Namen geordnet. Vorher werden die Sammlungen und die
Ordner mit einzelnen `.lvchord` aus der Zeit vor S167 geloescht (alles hier ist erzeugt). Zum
Schluss: die Zahl je Sammlung — `test_LoopAkkord.cpp` traegt sie.
"""
import itertools
import json
import pathlib
import sys

FOLDER = pathlib.Path(__file__).parent

# die Namen der Grundtoene wie in `grundtonNamen()` (Akkord.cpp)
ROOT_NOTES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
SCALE_STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# die Abstaende der Arten in Halbtoenen ueber dem Grundton — aus `types.json` daneben, die auch
# das Programm liest (S-T13 a; Lehrbuchwissen, die Namen wie chords-db)
INTERVALS = {t["name"]: t["steps"]
             for t in json.loads((FOLDER / "types.json").read_text(encoding="utf-8"))["types"]}
# gerechnete Griffbilder: diese Arten (S-T4 a; von Claude gewaehlt — die gaengigen bis zu vier Toenen)
COMPUTED_KINDS = ["major", "minor", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug", "m7b5", "6", "m6", "add9"]
# Stimmungen ohne Quelle (die mitgelieferten Instrumente, `make_string_instruments.py`)
COMPUTED_TUNINGS = {
    "drop_d": [38, 45, 50, 55, 59, 64],
    "bass": [28, 33, 38, 43],
    "violin": [55, 62, 69, 76],
    # seit S240 (34k-8f, GR1 a): Laute und Oud wie der Kern `pluckedString` sie stimmt
    # (InstrumentModels/src/zupf/Saiten.cpp: Laute nach Woodhouse & Lynch-Aird 2019, Oud D'Addario EJ95A)
    "lute": [38, 41, 43, 48, 53, 57, 62, 67],
    "oud": [36, 41, 45, 50, 55, 60],
}
# die Grenze der Buende eines Instruments des Kerns (`KernSaitensatz::buende`); ohne Eintrag sucht die Regel bis
# `LAGE_BIS` wie bisher
COMPUTED_FRETS = {"lute": 12, "oud": 16}  # Oud GS7-3-1 a (S260)
PLACEMENTS_MAX = 3      # je Akkord hoechstens so viele gerechnete Lagen
SPAN = 3         # hoechstens vier Buende: der hoechste gegriffene hoechstens drei ueber dem tiefsten
PLACEMENT_TO = 12      # gesucht wird bis zur Lage am 12. Bund
# Voicings: diese Arten (die Dreiklaenge und Vierklaenge; von Claude gewaehlt)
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
    """`C#` -> `cs`, `Eb` -> `eb` (fuer Dateinamen)."""
    return ROOT_NOTES[tone].lower().replace("#", "s")


def art_name(art):
    """`7#9` -> `7s9`, `m/C#` -> `m_over_cs` — wie `eigenerName` es annimmt."""
    parts = art.split("/")
    name = parts[0].replace("#", "s")
    if len(parts) > 1:
        name = (name + "_" if name else "") + "over_" + spelling(root_note(parts[1]))
    return name.lower()


def symbol(entry_key, art):
    """Der Titel: `C`, `Cm`, `C7`, `C/E` — wie Akkordsymbole geschrieben werden."""
    if art == "major":
        return entry_key
    if art == "minor":
        return entry_key + "m"
    return entry_key + art


def chord_json(title, tone, art, description_text, origin=None, strings=None, voicing=None):
    o = {"format": "lumiviz-chord", "version": 1, "title": title, "root": ROOT_NOTES[tone], "type": art}
    if origin:
        o["origin"] = origin
    o["description"] = description_text
    if strings is not None:
        o["strings"] = strings
    else:
        o["voicing"] = voicing
    return o


# je Sammlung die Akkorde (Name, Objekt einer `.lvchord`); `schreibe_sammlungen` legt sie ab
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
    """Je Sammlung eine `.lvchords`: der Kopf mehrzeilig, je Akkord eine Zeile (lesbare Diffs)."""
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
    """`Position 1, open` (eine leere Saite klingt) oder `Position 2, from fret 3` (der tiefste gegriffene)."""
    if 0 in frets:
        return f"Position {number}, open"
    return f"Position {number}, from fret {min(b for b in frets if b > 0)}"


def name_valid(name):
    allowed = set("abcdefghijklmnopqrstuvwxyz0123456789_")
    return 0 < len(name) <= 64 and set(name) <= allowed and not name.startswith("_") and not name.endswith("_") \
        and "__" not in name


# --- aus chords-db -------------------------------------------------------------------------------

def from_source(source, instrument):
    data = json.loads((source / f"{instrument}.json").read_text(encoding="utf-8"))
    names = {"E2": 40, "A2": 45, "D3": 50, "G3": 55, "B3": 59, "E4": 64, "G4": 67, "C4": 60, "A4": 69}
    empty = [names[n] for n in data["tunings"]["standard"]]
    count = 0
    for list_ in data["chords"].values():
        for chord in list_:
            entry_key, art = chord["key"], chord["suffix"]
            tone = root_note(entry_key)
            for number, placement in enumerate(chord["positions"], start=1):
                basis = placement["baseFret"]
                frets = [f if f <= 0 else basis + f - 1 for f in placement["frets"]]
                # gegen die Quelle: die klingenden Toene in der Reihenfolge der Saiten
                is_playing = [empty[s] + b for s, b in enumerate(frets) if b >= 0]
                if is_playing != placement["midi"]:
                    sys.exit(f"{instrument} {entry_key}{art} placement {number}: {is_playing} against midi {placement['midi']}")
                barre = sorted({basis + b - 1 for b in placement.get("barres", [])})
                name = f"{spelling(tone)}_{art_name(art)}_{number}"
                if not name_valid(name):
                    sys.exit(f"not a valid name: {name}")
                description_text = placement_text(number, frets)
                strings = {"open": empty, "frets": frets, "fingers": placement["fingers"], "barres": barre}
                collect(instrument, name, chord_json(symbol(entry_key, art), tone, art, description_text, strings=strings))
                count += 1
    return count


# --- gerechnet (S-T4 a) ----------------------------------------------------------------------------

def fingers_for(frets):
    """Die Finger: ein Barre (der tiefste gegriffene Bund auf mindestens zwei Saiten) mit dem
    Zeigefinger, die uebrigen gegriffenen nach Bund und Saite mit 2, 3, 4. Mehr als vier: None."""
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


def computed(empty, tone, art, limit=None):
    """Die Lagen eines Akkords auf diesen Saiten nach der Regel; die besten je Lage, verschieden. Mit `grenze` (seit
    S240) nur Lagen, deren hoechster Bund in dieser Grenze liegt."""
    placement_to = PLACEMENT_TO if limit is None else limit - SPAN
    levels = {(tone + a) % 12 for a in INTERVALS[art]}
    required = set(levels)
    if len(INTERVALS[art]) >= 4:
        required.discard((tone + 7) % 12)  # bei vier Toenen darf die Quinte fehlen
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
                continue  # der Grundton im Bass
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
    # verschiedene Lagen, die tiefsten zuerst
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
            for art in COMPUTED_KINDS:
                for number, (frets, finger, barre) in enumerate(computed(empty, tone, art, COMPUTED_FRETS.get(folder)), start=1):
                    name = f"{spelling(tone)}_{art_name(art)}_{number}"
                    description_text = placement_text(number, frets) + " — computed by rule (no source for this tuning)"
                    strings = {"open": empty, "frets": frets, "fingers": finger, "barres": barre}
                    collect(folder, name,
                           chord_json(symbol(ROOT_NOTES[tone], art), tone, art, description_text, "computed", strings))
                    count += 1
        numbers[folder] = count
    return numbers


# --- Voicings (S-T6 a) -----------------------------------------------------------------------------

def voicings_of_kind(art):
    """Grundstellung, die Umkehrungen, eine weite Lage: (Name, Beschreibung, Abstaende ab dem tiefsten)."""
    a = INTERVALS[art]
    result = [("root", "Root position", a)]
    tones = sorted(x % 12 for x in a) if max(a) < 12 else None
    if tones is not None:
        series = list(a)
        for n in range(1, len(a)):
            series = series[1:] + [series[0] + 12]
            result.append((f"inv{n}", ["", "First", "Second", "Third"][n] + " inversion",
                             [x - series[0] for x in series]))
    if len(a) == 3:
        far_end = [a[0], a[2], a[1] + 12]  # Grundton, Quinte, Terz eine Oktave hoeher
        result.append(("open", "Open position", far_end))
    elif len(a) == 4 and max(a) < 12:
        drop2 = sorted([a[0], a[1], a[3], a[2] - 12])  # Drop 2: die zweithoechste eine Oktave tiefer
        result.append(("drop2", "Drop 2", [x - drop2[0] for x in drop2]))
    return result


def voicings():
    count = 0
    for tone in range(12):
        for art in VOICING_KINDS:
            for id_, description_text, distances in voicings_of_kind(art):
                name = f"{spelling(tone)}_{art_name(art)}_{id_}"
                collect("voicings", name,
                       chord_json(symbol(ROOT_NOTES[tone], art), tone, art, description_text, voicing=distances))
                count += 1
    return count


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    source = pathlib.Path(sys.argv[1])
    for collection in ["guitar", "ukulele", "voicings", *COMPUTED_TUNINGS]:
        (FOLDER / f"{collection}.lvchords").unlink(missing_ok=True)
        old = FOLDER / collection  # die einzelnen `.lvchord` vor S167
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
