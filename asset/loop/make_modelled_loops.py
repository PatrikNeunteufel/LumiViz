"""Die Loops der Instrumente mit Kern (S182; Entscheide Patrik IL1 a, IL2 a, IL3 a).

    python asset/loop/make_modelled_loops.py [--wurzel <kopie von asset/loop>]
    python asset/loop/instrument_levels.py --loops [--wurzel <kopie>]
    python asset/loop/instrument_catalog.py

Schreibt unter `asset/loop/modelled_instruments/`:

- **je Instrument ein Loop der Nuancen** (IL1 a), `<instrument>.lvloop`, fuer jedes Instrument, das einen Kern
  rechnet (`grand_piano`, die Stabspiele aus 34g, die Trommeln aus 34h, die Tasten aus 34i, die Zungen aus 34j). Kein
  Instrument dort heisst
  wie ein Beispiel (`*_demo`). Gleicher Aufbau, damit sich
  die Loops vergleichen lassen; 90 bpm, Sechzehntel:
  - Muster *Notes* (vier Takte, nur Instrumente mit mehr als einer Tonhoehe): Takt 1 **Lage** (acht Achtel vom unteren
    zum oberen Ende des Umfangs, auf C-Dur), Takt 2 **Staerke** (die Mitte in acht Stufen, 0,12 … 1), Takt 3 **Laenge**
    (Sechzehntel, Achtel, Viertel, Halbe), Takt 4 **Pedal und Expression** (ein Arpeggio in Sechzehnteln mit Sustain,
    dann ein Akkord, der auf der Spur Expression an- und abschwillt; an einer Zunge ist die Expression der Wind, ZV3 a).
    Das Akkordeon spielt in Takt 1 auch auf der Bass-Seite (unter F3).
  - Muster *Strength* (ein Takt, nur Trommeln mit einer Tonhoehe): die Staerke in acht Stufen als Drum-Spur.
  - Muster *Techniques*: die **Spielweisen des Kerns** als Drum-Spuren mit festem `coreTracks` (IL2 a; TM2 a — Werte
    ueber der Zeit am Muster kommen mit 31g). Jede Spur ein Schlag auf einen halben Takt, die erste *Normal* ohne Spur
    zum Vergleich. Welche Spielweise ein Instrument zeigt, steht unten in `SPIELWEISEN`; jede ist durch den Fall
    `*Modelled loops*` in `test_LoopModelled.cpp` belegt: sie aendert den Ton. **An Gitarre, Laute, Oud** (34k-10, ZL1 a)
    ist *Techniques* ein Instrument-Muster: je Spielweise eine Note oder ein Notenpaar auf einem halben Takt, dieselbe
    Saite (`saiten_techniken`) — Normal, Up, Palm mute, Flageolett und Tapping am 12. Bund, Hammer-on, Pull-off, Slide,
    Bend, Vibrato (Spur); der Fall misst jede gegen *Normal* ueber Planung und Rechenkern. **Am Cembalo** (S304, RG1 a,
    RG2 a) zeigt *Techniques* die Registrierungen (`cembalo_register`): Schalter-Spuren und eine Note auf dem oberen
    Manual. Harfe ohne (ihre Artikulationen wirken nicht, ohne Saitensatz), ihr *laissez vibrer* ist Sustain in Takt 4; die Zupfinstrumente ohne
    Expression (EX1 a).
  **An Posaune und Trompete** (34m-10, AL1 a) ist *Techniques* ebenso ein Instrument-Muster (`blech_techniken`): Normal,
  Fall, Doit, Growl, Legato, Vibrato (Spur), an der Posaune dazu die Daempfer Straight, Cup, Harmon und Wah ueber die
  Schalter-Spuren `mute` und `wah` (BW3 a, SR2 a). Nennt der Kern seine spielbaren Tasten (`keys`, NT1 a), liegen alle
  Noten darauf (die Luecke der Posaune 35–40, am Alphorn die Naturtoene 2–18, BF2 a).
  Die Loops der Nuancen tragen kein Genre (sie zaehlen im Katalog nicht).
- **das Ensemble** `modelled_ensemble.lvloop` (IL1 a): acht Takte, 100 bpm, Am – F – C – G zweimal; die Instrumente bis
  34i zusammen (die Zungen aus 34j spielen in `free_reeds_demo`), die Trommeln ueber das Kit `modelled_drums` (Rollen wie `make_membrane_loops.py`), Genre *Fusion*.

Die Beispiele je Klasse (`grand_piano_demo`, `bars_demo`, `membrane_demo`, `keys_demo`, `free_reeds_demo`,
`plucked_strings_demo` aus `make_pluck_loops.py`) und das ganze Stueck
`full/nocturne_demo` schreiben ihre eigenen Skripte in denselben Ordner. Der Umfang jedes Instruments kommt aus seiner
Datei (`coreParams` `noteMin`/`noteMax`), nicht aus einer Liste hier. Die Lautstaerken der Muster sind fuer den Pegel
der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt = neu); die Lautstaerke jedes Loops kommt aus der
gemessenen Tafel `loop_lautstaerke.LAUT` (LV1 a: Spitze bis −1 dBFS, hoechstens 1; `LOOP_LAUT` nur fuer einen Loop,
der dort noch nicht steht). Selbst gesetzt, kein fremdes Werk. Kein Zufall:
zwei Laeufe ergeben dieselben Dateien.
"""

import argparse
import json
from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, loop
from make_membrane_loops import kit_roles, lane, row

HERE = Path(__file__).resolve().parent

# Instrumente mit Kern, in der Reihenfolge der Stufen
GRAND_PIANOS = ["grand_piano", "upright_piano", "honky_tonk_piano", "electric_grand_piano"]
TONE_BARS = ["marimba", "vibraphone", "xylophone", "glockenspiel", "tubular_bells", "celesta", "kalimba",
          "tine_electric_piano", "reed_electric_piano"]
DRUMS = ["bass_drum", "snare_drum", "low_tom", "conga", "bongo", "tabla", "timpani"]
KEYS = ["clavinet_modal"]
REEDS = ["accordion", "harmonium", "melodica", "harmonica"]
PLUCK = ["harpsichord", "concert_harp", "classical_guitar", "lute", "oud"]
BRASS = ["trombone", "trumpet", "alphorn"]  # 34m-10 (AL1 a); das Alphorn seit S274 (LR11-2 a)
ALL = GRAND_PIANOS + TONE_BARS + DRUMS + KEYS + REEDS + PLUCK + BRASS

# die Rolle im Kit `modelled_drums` je Trommel (die Lautstaerke kommt von dort)
ROLE = {"bass_drum": "kick", "snare_drum": "snare", "low_tom": "tom 1", "conga": "perc 1", "bongo": "perc 2",
         "tabla": "perc 3"}

# Spielweisen je Instrument: (Name der Spur, coreTracks, Laenge in ms). Die Werte der Spuren nach den Kernen:
# hammerString soft/practice (getreten), struckString damperSlider 0…1, pickupSelection 0…3 (Beide, Steg, Mitte,
# Gegenphase), keyPressure Cent; bar motor U/s, bowed 0/1, malletOffset x/L, damperPressure 0…1; membrane stroke 0…5
# (Normal, Mitte, Rand, Randschlag, Reifen, Gedaempft), roll 0/1, snaresOff 0/1, pitch Cent; freeReed vibrato Cent (der
# Druck schwankt um ±0,2 % je Cent, 5 Hz), pitch Cent (ueber das Ventil, nur Akkordeon und Melodica: `palletBend`,
# ZV7 a, ZV9 a — an Harmonium und Mundharmonika ohne Wirkung).
#
# Nur Spielweisen, die am Instrument wirken (der Fall `*Modelled loops*` misst es). Nicht dabei, weil die Werte aus IC
# sie heute abschalten (S182 gemessen, −∞ dB Unterschied): `soft` an allen drei Hammer-Klavieren (`softFactor` 1),
# `bowed` am Glockenspiel (`bow` aus), `malletOffset` an der Kalimba (gezupft), `keyPressure` am Clavinet
# (`keyPressureLimit` 0 bis zu einer Messung, IC K1 F-4-1 a). Setzt IC einen dieser Werte, gehoert die Spur hier dazu.
NORMAL = ("Normal", {}, 1000)
HAMMER = [NORMAL, ("Practice pedal", {"practice": 1}, 1000)]
# damperPressure ist der Andruck des Daempfers: 1 = voll (wie ohne Spur), 0 = abgehoben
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
    # nur, was das Instrument hat: das Upright und das Honky-tonk den Moderator; der Fluegel nur una corda (heute ohne
    # Wirkung, s. oben) und der CP-70 keins von beiden — beide ohne Muster *Techniques* (Sustain zeigt Takt 4)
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
    # 34j-9: Balgwechsel und Bend als Verlauf brauchen Werte ueber der Zeit (31g); fest geht der Wind mit Vibrato und
    # das halb geschlossene Ventil
    "accordion": REED_VALVE,
    "harmonium": REED,
    "melodica": REED_VALVE,
    "harmonica": REED,
}
# ohne Daempfer kein Sustain: die Trommeln. An den Zupfinstrumenten ist Sustain *laissez vibrer* (34k-10).
WITH_PEDAL = set(GRAND_PIANOS + TONE_BARS + KEYS + PLUCK)
# Die Expression wirkt am Kern pluckedString nicht (EX1 a: wie an einer Saite ohne Tonabnehmer) — Takt 4 ohne sie.
WITHOUT_EXPRESSION = set(PLUCK)

# 34k-10 (ZL1 a): an Gitarre, Laute, Oud ist *Techniques* ein Notenmuster — die Spielweisen sind Artikulationen der Note,
# der Kern hat ausser Bend und Vibrato keine Spuren. Je Spielweise ein halber Takt auf derselben Saite: die leere Saite und
# ihr Index (ab der tiefsten, wie `Note::saite`) aus dem Saitensatz des Kerns (`InstrumentModels/src/zupf/Saiten.cpp`).
# Harfe und Cembalo ohne *Techniques*: Artikulationen wirken nur an einem Instrument mit Saitensatz (`Note::artikulationen`),
# ihr *laissez vibrer* zeigt Sustain in Takt 4.
STRING_OF_ARTICULATIONS = {"classical_guitar": (3, 55), "lute": (5, 57), "oud": (4, 55)}  # G3, A3, G3
PALM_MUTE, LET_RING, TAPPING, HARMONIC, LEGATO, SLIDE = 1, 2, 4, 8, 16, 32  # `Artikulation` (Spielweise.hpp)
FRET_OF_ARTICULATIONS = 5

DUR = (0, 2, 4, 5, 7, 9, 11)
VOLUMES = 0.7          # Lautstaerke der Muster (der Pegel steht am Instrument)
LOOP_VOLUME = 0.3
BPM = 90
HALF = BAR // 2    # ein Schlag der Spielweisen je halben Takt


def file(name):
    return json.loads((HERE / "instruments" / (name + ".lvinst")).read_text(encoding="utf-8"))


def key_range(name):
    """(noteMin, noteMax) aus der Tafel der Datei — der Umfang ist ein Wert des Kerns (KL4 a)."""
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
    """NT1 a (34m-9): die Tasten, die der Kern nennt (`keys`), sonst None (jede Taste des Umfangs)."""
    for layer in file(name).get("layers", []):
        keys = layer.get("coreParams", {}).get("keys")
        if keys:
            return {int(t["key"]) for t in keys}
    return None


def to_major(h, lo, hi, allowed=None):
    """Die naechste Note in C-Dur innerhalb [lo, hi] (bei Gleichstand die tiefere), nur auf spielbaren Tasten."""
    candidates = [n for n in range(lo, hi + 1) if n % 12 in DUR and (allowed is None or n in allowed)]
    return min(candidates, key=lambda n: (abs(n - h), n))


def chord(reason, lo, hi, allowed=None):
    """Dreiklang auf C-Dur ueber `grund`; reicht er ueber den Umfang, eine Oktave tiefer."""
    while reason + 7 > hi and reason - 12 >= lo:
        reason -= 12
    return sorted({to_major(reason + d, lo, hi, allowed) for d in (0, 4, 7)})


def pattern_free(name, inst, notes, loudness, pan, bars, lane_list=None):
    """Wie `make_examples.muster`, aber mit dem ganzen Notenbereich A0–C8 (21–108)."""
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
    """Eine Drum-Spur, die ein Instrument mit festen Spuren des Kerns spielt (TM2 a)."""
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
    # Takt 1: Lage
    for i in range(8):
        notes.append((2 * i, 2, to_major(lo + round(i * (hi - lo) / 7), lo, hi, allowed), 0.7))
    # Takt 2: Staerke
    for i in range(8):
        notes.append((BAR + 2 * i, 2, center, round((i + 1) / 8, 2)))
    # Takt 3: Laenge
    for step, length in ((0, 1), (2, 2), (4, 4), (8, 8)):
        notes.append((2 * BAR + step, length, center, 0.7))
    # Takt 4: Arpeggio mit Sustain, dann ein Akkord mit Expression
    three = chord(center, lo, hi, allowed)
    top = three[0] + 12
    arpeggio = (three + [top if top <= hi and (allowed is None or top in allowed) else three[-1]])[:4]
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


# HS3-1 a (S187): die Spielweisen der Celesta an Taste 72 — an der Mitte (84) wirkt der Daempfer seit dem Hammer nach
# Kartofelev & Stulov 2014 kaum noch (Half damper −42,6 dB gegen den normalen Ton, an 72 −34,2 dB; `LUMIVIZ_IL2_PROBE`)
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
    """34k-10 (ZL1 a): die Spielweisen von Gitarre, Laute, Oud als Noten, je eine auf einem halben Takt, zuerst *Normal*.
    Eintraege (Titel, Noten als (Schritt, Laenge, Hoehe, Staerke, Artikulationen, Bend), Up)."""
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
        ("Bend", [(0, 6, b, 0.8, 0, [[0.0, 0.0], [0.3, 1.0]])], False),  # die Vorlage *Bend* des Editors, ein Halbton
        ("Vibrato", [(0, 6, b, 0.8, 0, None)], False),
    ]


VIBRATO_CENT = 30


def string_techniques_pattern(name):
    """Das Muster *Techniques* als Instrument-Muster (ZL1 a): die Spielweisen nebeneinander, Vibrato als Spur."""
    string_index, _ = STRING_OF_ARTICULATIONS[name]
    articulation_count = string_techniques(name)
    bars = (len(articulation_count) * HALF + BAR - 1) // BAR
    notes, strokes, vibrato = [], [], [(0, 0)]
    for i, (title_, sequence, high) in enumerate(articulation_count):
        beginning = i * HALF
        for step, length, rise, strength, art, bend in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            row = [beginning + step, length, rise, strength, string_index, art]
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


# 34m-10 (AL1 a): die Spielweisen des Blechs als Notenmuster — Fall, Doit, Growl sind Artikulationen der Note (BW1 a, BW2 a),
# die Daempfer und das Wah Schalter-Spuren ueber der Zeit (BW3 a, BW5 a; seit SR2 a behalten sie ihre Werte in der Datei)
FALL, DOIT, GROWL = 64, 128, 256  # `Artikulation` (Spielweise.hpp)
BRASS_MUTES = {"trombone": [("Straight mute", 1), ("Cup mute", 2), ("Harmon mute", 3)]}


def brass_techniques(name):
    """Eintraege (Titel, Noten als (Schritt, Laenge, Hoehe, Staerke, Artikulationen)) je halbem Takt, zuerst *Normal*."""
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
        for step, length, rise, strength, art in sequence:
            assert 21 <= rise <= 108 and beginning + step + length <= BAR * bars, (name, title_)
            notes.append([beginning + step, length, rise, strength, -1, art])
        if title_ == "Vibrato":
            vibrato += [(beginning, 0), (beginning + 1, VIBRATO_CENT), (beginning + 6, VIBRATO_CENT), (beginning + 7, 0)]
        for mute_title, velocity_level in BRASS_MUTES.get(name, []):
            if title_ == mute_title:
                mute.append((beginning, velocity_level))
        if title_ == "Wah (harmon)":
            # mit dem Harmon die Hand zu, nach einem Viertel auf (der Wert ohne Spur ist offen)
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


# S304 (RG1 a, RG2 a): die Registrierungen des Cembalos, je ein halber Takt, zuerst die Vorgabe (8' back, gekoppelt).
# Eintraege (Titel, gezogene Register, oberes Manual)
UPPER_MANUAL = 1024  # `Artikulation` (Spielweise.hpp)
REGISTER_DEFAULTS = {"eightBack": 1, "eightFront": 0, "fourFoot": 0, "coupler": 1, "buffStop": 0}
CEMBALO_REGISTER = [
    ("8' back", {}, False),
    ("8' front", {"eightBack": 0, "eightFront": 1}, False),
    ("8' + 8'", {"eightFront": 1}, False),
    ("8' + 4'", {"fourFoot": 1}, False),
    ("Full", {"eightFront": 1, "fourFoot": 1}, False),
    ("Buff stop", {"buffStop": 1}, False),
    ("Upper manual", {"eightFront": 1, "fourFoot": 1}, True),
    ("Uncoupled", {"eightFront": 1, "fourFoot": 1, "coupler": 0}, False),
]


def cembalo_register(name):
    """Das Muster *Techniques* des Cembalos: ein Dreiklang je Registrierung, die Register als Schalter-Spuren."""
    lo, hi = key_range(name)
    three = chord(note_of_articulations(name), lo, hi)
    bars = (len(CEMBALO_REGISTER) * HALF + BAR - 1) // BAR
    notes, status = [], {}
    lane_list = {k: [] for k in REGISTER_DEFAULTS}
    for i, (_, tension, top) in enumerate(CEMBALO_REGISTER):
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
        patterns.append(cembalo_register(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    elif name in BRASS:
        patterns.append(brass_techniques_pattern(name))
        channels.append(("Techniques", [("Techniques", first_one["bars"], 1)]))
    return loop(title(name) + " nuances", "", BPM, loudness("modelled_instruments/" + name, LOOP_VOLUME), patterns, channels)


# --- das Ensemble -------------------------------------------------------------

# Am – F – C – G
CHORDS = [(57, 60, 64), (53, 57, 60), (48, 52, 55), (55, 59, 62)]
FUNDAMENTALS_TIMPANI = [52, 53, 48, 55]  # E3, F3, C3, G3 — die Pauke reicht C3–G3
# (Schritt, Laenge, Hoehe, Anschlag) je Takt
MELODY = [
    [(0, 4, 76, 0.8), (4, 2, 72, 0.6), (6, 2, 74, 0.65), (8, 6, 76, 0.8), (14, 2, 79, 0.6)],
    [(0, 4, 77, 0.8), (4, 4, 76, 0.65), (8, 4, 72, 0.7), (12, 4, 69, 0.6)],
    [(0, 4, 72, 0.75), (4, 2, 74, 0.6), (6, 2, 76, 0.65), (8, 8, 79, 0.85)],
    [(0, 4, 79, 0.8), (4, 4, 77, 0.65), (8, 4, 74, 0.7), (12, 4, 71, 0.6)],
]


def per_chord(tu):
    notes = []
    for bar, a in enumerate(CHORDS):
        for s, l, h, w in tu(bar, a):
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
    # zweite Haelfte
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
    parts.add_argument("--wurzel", default=str(HERE), help="folder asset/loop (or a copy)")
    wurzel = Path(parts.parse_args().wurzel)
    target_path = wurzel / "modelled_instruments"
    target_path.mkdir(parents=True, exist_ok=True)
    kit = kit_roles()
    for name in ALL:
        (target_path / (name + ".lvloop")).write_text(als_text(nuances(name, kit)), encoding="utf-8", newline="\n")
    (target_path / "modelled_ensemble.lvloop").write_text(als_text(ensemble(kit)), encoding="utf-8", newline="\n")
    print(len(ALL), "loops of the nuances and the ensemble")


if __name__ == "__main__":
    main()
