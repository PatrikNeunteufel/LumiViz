"""Beispiel-Loops zu den Spielweisen aus Stufe 24 (S136, Entscheid Patrik S-W22 a;
docs/audio/Saiten_Konzept.md §3).

    python asset/loop/make_articulation_loops.py

Schreibt vier `asset/loop/*_demo.lvloop`, je einer mit klarem Schwerpunkt:

- `strum_demo` — Folk, Guitar: G D Em C, die Hand in Achteln (D D U U D U ergibt
  sich aus der abwechselnden Hand, weil die Ups auf den Achteln dazwischen liegen;
  ein Up trifft nur die oberen Saiten), im vierten Takt *Together* auf der Eins
  und ein langsam gebrochener Schlussakkord (Spread 40 ms je Saite).
- `palm_mute_demo` — Rock, Drop D Guitar und Finger Bass: Powerchords in
  gedaempften Achteln, nur Downstrokes (Muster der Hand `DDDDDDDD`), die Eins
  jedes Takts offen; der Schlussakkord mit *Let ring*.
- `harmonics_demo` — Ambient, Clean Guitar: natuerliche Flageoletts am 12., 7.
  und 5. Bund mit *Let ring*, darunter die Nylon Guitar mit einem Arpeggio und
  *Let ring*.
- `tapping_demo` — Rock, Overdrive Guitar: derselbe Lauf auf der hohen E-Saite,
  zwei Takte getippt, zwei gezupft — zum Vergleich.

Jedes Muster mit Saiteninstrument traegt das Strum seines Instruments
(`SPREAD_MS` aus `make_string_instruments.py`), wo noetig mit eigenem Muster der
Hand. `make_saiten_instrumente.strum_in_loops` laesst diese Loops aus
(`EIGENES_STRUM`).

**Reihenfolge:** `make_string_loops.py`, dieses Skript, dann
`make_string_instruments.py` (es zaehlt die Genres auch aus diesen Beispielen).
Zwei Laeufe ergeben dieselben Dateien. Alles nach Rechnung gesetzt, nicht nach
Gehoer.
"""

from make_examples import HERE, als_text
from make_genres import Build
from make_string_instruments import OWN_STRUM, SPREAD_MS

# die Bits von `Note::artikulationen` (include/loop/Spielweise.hpp)
PALM_MUTE, LET_RING, TAPPING, HARMONIC = 1, 2, 4, 8
NO_STRING = -1


def string_pattern(b, name, inst, notes, loudness=0.8, pan=0.0, hand=None, strokes=()):
    """Ein Muster mit Saiteninstrument. `noten`: (Schritt, Laenge, Tonhoehe, Staerke[, Saite[,
    Artikulationen[, Bend]]]) — der Bend als `[[zeit, halbtoene], …]` (`.lvloop` Fassung 10, seit S138 fuer
    `make_tab_loops.py`); `hand`: das Muster der Hand als Text (`D`/`U` je Stelle) oder None (Alternate);
    `anschlaege`: (Schritt, Art, Spread oder None) — Art `hand`, `down`, `up`, `together`."""
    rows = []
    for n in notes:
        step, length, rise, strength = n[:4]
        string_index = n[4] if len(n) > 4 else NO_STRING
        art = n[5] if len(n) > 5 else 0
        bend = n[6] if len(n) > 6 else None
        assert 0 <= step and length >= 1 and step + length <= b.steps * 4, (name, step, length)
        assert 21 <= rise <= 108 and 0 < strength <= 1, (name, rise, strength)
        assert not bend or all(0 <= z <= 1 and 0 <= h <= 4 for z, h in bend), (name, bend)
        row = [step, length, rise, strength]
        if string_index >= 0 or art or bend:
            row.append(string_index)
        if art or bend:
            row.append(art)
        if bend:
            row.append(bend)
        rows.append(row)
    strum = {"spread": SPREAD_MS[inst], "hand": "halfBeat"}
    if hand:
        strum["pattern"] = hand
    pattern = {"name": name, "kind": "instrument", "bars": 4, "instrument": inst, "volume": loudness, "pan": pan,
              "mute": False, "notes": sorted(rows), "stringChoice": "perChord", "strum": strum}
    if strokes:
        pattern["strokes"] = [dict({"step": s, "stroke": art}, **({"spread": sp} if sp is not None else {}))
                             for s, art, sp in strokes]
    b.patterns.append(pattern)
    return name


def done(b):
    loop = b.done()
    loop["version"] = 9  # Strum, Anschlaege und Artikulationen gibt es seit Fassung 9
    return loop


# --- strum_demo ---------------------------------------------------------------------------

def strum():
    b = Build("Porch Swing", "Folk", 92, 0.4)
    # je Takt der Akkord fuer Down (alle Saiten) und Up (die oberen) — G D Em C in offenen Lagen
    akk = [((43, 47, 50, 55, 59, 67), (55, 59, 67)), ((50, 57, 62, 66), (57, 62, 66)),
           ((40, 47, 52, 55, 59, 64), (55, 59, 64)), ((48, 52, 55, 60, 64), (55, 60, 64))]
    notes = []
    for bar, (ab, is_open) in enumerate(akk):
        t = 16 * bar
        if bar < 3:
            beats = ((0, 4, ab, 0.8), (4, 2, ab, 0.75), (6, 4, is_open, 0.6), (10, 2, is_open, 0.6), (12, 2, ab, 0.75),
                        (14, 2, is_open, 0.6))
        else:
            # die Eins zugleich (Together), dann ein Down, ein Up und der langsam gebrochene Schluss
            beats = ((0, 4, ab, 0.85), (4, 2, ab, 0.7), (6, 6, is_open, 0.6), (12, 4, ab, 0.8))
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
    reason = [38, 41, 43, 38]  # der Bass auf den Grundtoenen der tiefen Saite (D2 ist seine leere D-Saite)
    guitar, bass = [], []
    for bar, (a, g) in enumerate(zip(akk, reason)):
        t = 16 * bar
        if bar < 3:
            guitar += [(t, 2, h, 0.9) for h in a]                                         # die Eins offen
            guitar += [(t + s, 2, h, 0.75, NO_STRING, PALM_MUTE) for s in range(2, 16, 2) for h in a[:2]]
            bass += [(t, 2, g, 0.9)] + [(t + s, 2, g, 0.75, NO_STRING, PALM_MUTE) for s in range(2, 16, 2)]
        else:
            guitar += [(t, 16, h, 0.9, NO_STRING, LET_RING) for h in a]                 # klingt aus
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
    # klingende Toene natuerlicher Flageoletts (S-W7 a: die Piano-Roll zeigt den Klang): 12., 7., 5. Bund
    bells = [(52, 59, 64, 67), (62, 69, 74, 76), (52, 59, 64, 67), (64, 71, 76, 79)]
    # je Note ein Schlag: nacheinander, nicht ueberlappend — sonst waere die Saite belegt und die
    # Saitenwahl nahm ein kuenstliches Flageolett; Let ring laesst jede klingen bis zur naechsten Note
    # auf ihrer Saite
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

HIGH_E = 5  # die hohe E-Saite (die Stelle in `strings.open`)


def tapping():
    b = Build("Tap Dance", "Rock", 112, 0.35)
    # auf der hohen E-Saite je Schlag: oben getippt, dann zwei Lagen der linken Hand — Am, F, Am, F
    run_name = {"Am": (81, 69, 72, 69), "F": (77, 65, 69, 65)}
    sequence = ["Am", "F", "Am", "F"]
    notes = []
    for bar, chord in enumerate(sequence):
        art = TAPPING if bar < 2 else 0  # zwei Takte getippt, zwei gezupft
        notes += [(16 * bar + 4 * strike + i, 1, h, 0.85 if i == 0 else 0.7, HIGH_E, art)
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
        (HERE / (name + ".lvloop")).write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(EXAMPLES), "examples of the articulations")


if __name__ == "__main__":
    main()
