"""Alexandre Guilmant (1837–1911), *Morceau symphonique* op. 88 for trombone and piano — the trombone part as data
(substage 34m-10b, GSB3 a; docs/audio/Instrumente_IC_Konzept.md §6, Spielweisen_Konzept §5), plus the piano of the
score (G1 a, S276) for `grand_piano`.

Source: Paris, A. Durand & Fils, [1902], plate A.G. 132 ("Concours du Conservatoire National de Musique de Paris,
Année 1902"). Trombone part IMSLP #944994 (3 pp.), score IMSLP #486161 (9 pp.), both under
`…\\cmake\\sources\\ganze-stuecke\\Guilmant_1902_Morceau_symphonique_op88_Durand_{Posaune,Partitur}_*.pdf` (SHA256SUMS).
Public domain (Guilmant † 1911; IMSLP "Public Domain"). Transcribed by LumiViz (S276).

Read (S276) from the part at 600 dpi with guide lines per position along the measured staff lines; Audiveris 5.11.0 only
as a preselection of the heads (the lines are slanted, the clefs change between tenor and bass). Doubts checked in the
score. Every bar adds up (`check()`).

Units: steps of one sixteenth each; a 4/4 bar has 16 steps, a 3/4 bar 12 (`bars` = 0.75), triplets in
thirds. Bars counted by the part, piano passages as empty bars (the part counts them with numbers). Per bar
`tb` = list (start, duration, [tone name sounding, with spelling], optional ">" accent); tied notes stand as
one in the bar of their start. `dyn` as printed (hairpins as "<" / ">"), `anm` for tempo, fermatas and articulations.

Parts:
- Bars 1–38 Andante sostenuto ♩ = 63, C, E-flat minor (6 flats); bars 1–2 piano; bar 36 fermata and *Cadenza ad lib.*
  (written values, length 79 steps), bar 38 pedal B♭1 (key 34) with a fermata.
- Bars 39–109 Allegro moderato ♩ = 104, 3/4, E-flat major (3 flats); bars 39–42 piano.
- Bars 110–119 *And.te sost.to*, C, E-flat major; bars 114–116 without a key signature (cancelled in the part).
- Bars 120–159 *All.o mod.to*, 3/4, E-flat major; bar 130 *Più mosso*.

Readings (S276):
- Bar 4, last eighth: Gb4 (head on the first ledger line like the Gb4 in bar 3; the Ab4 at the start of bar 5 stands
  above it; parallel passage bars 111/112). S276 had read Ab4, corrected in S297 from part and score.
- Bar 51: Eb4 dotted quarter after the score (the dot is missing in the part, the bar would not add up).
- Bar 112: double flat before the B (Bbb3), resolved in bar 113 with ♮♭ — part and score agree.
- Bar 115 (*ff Marcato*): the part has two voices; the upper one is taken (C#5 dotted quarter, A4, then the
  shared descent E4 C#4 A3 E3), the lower would be E4 half note, C#4 quarter, A3 E3. C#5 is key 73, playable (34, 41–74).
- Bar 126: Ab3 A3 Bb3 B3 after the score (in the part the fourth accidental reads like ♭).
- Bar 147: Eb4 D4 Eb4 | D4 C#4 D4 | Db4 C4 Db4 like bar 134 — the first accidental is a ♮ after the score.
- Bar 154: trill on D4 with termination C4 D4; the trill is a held tone here (a trill articulation does not exist
  for the brass yet).
- Bar 110: tempo as at the start (♩ = 63); only the marking is printed, no number.

Piano (`PIANO`, S276, G1 a): read from the score at 600 dpi, per page (PDF 3–9) with a head detection that
measures the staff lines next to every head; every head decided under the magnifier against the counted lines and
ledger lines, rhythm and accidentals from the image. Page 3 (bars 1–18) by LumiViz, pages 4–9 by one agent each
with the same method, then checked independently: every bar adds up in every voice (`check()`), spot checks per
page on the image without errors, harmony compared with the trombone (the deviations on the beat are passing tones,
suspensions, parallel thirds and sixths — bar 19 — and the imitation bar 151 → 152). Fields per bar: `rh`, `lh` and,
where one hand has two rhythms at once, `rh2` / `lh2` — every voice without gaps, rest = empty tone list;
tied notes with their whole duration in the bar of their start (in the next bar the voice begins where the
note ends). `ped` = (step, "Ped.") / (step, "*") as printed; accidentals hold to the end of the bar in their
octave; tremolos written out as thirty-seconds (bars 115–117, 140, 141, 153, 154); arpeggios, accents,
staccatos in `anm`.

Readings of the piano (S276), taken as read:
- Bar 15: first chord Ab3 Cb4 Eb4 (three hollow heads; a fourth cannot be ruled out).
- Bar 17: Bbb2 / Bbb1 in the bass and Bbb3 in the rh (double ♭ printed).
- Bar 24 rh second chord only Cb4 Eb4; bar 29 rh three voices (Bb3 shortened in `rh2`); bar 30 first chord
  A3 C4 F4 (a Bb3 possible); bar 32 second chord A3 Bb3 D4 F4; bar 33 stacked hollow heads F3 Bb3 D4 F4 /
  Gb3 Bb3 Db4 Gb4; bar 38 lh Ab3 without an accidental.
- Bars 49/50 rh C4 D4 tied (in 50 also B3 D4 conceivable); bar 57 lh G3 Bb3 E♮4 (C7 before F7); bars 63/64 G without
  an accidental after the ♭ in the bar as Gb4.
- Bar 66 middle voice Gb4 → F4; bar 86 rh lowest tone Gb3 (F3 possible).
- Bar 96 `rh2` A♮3 C4 (F major above the pedal point; G3 B♮3 D4 possible); bar 108 Bbb3 / Fb4 as printed.
- Bar 110 rh Bbb3 C4; bar 112 rh G3 without an accidental (the ♭ stands only before G4); bar 119 lh "8a" as Bb0 + Bb2;
  bar 130 dominant ninth chord D4 F4 Ab4 C5 Eb5 above the E-flat pedal point; bar 132 B♮4 as printed.
- Bar 139 rh Bb3 Eb4 G4 Bb4 (after the dots); bar 159 final chord G3 Bb3 Eb4 (after the dots).
- Pedal signs that stand between two beats are placed by their position in the image (rounded to a quarter, before the
  bar line to the last eighth beat): bars 27, 34, 38, 39, 42, 116, 117, 119, 139, 141, 152–154.
"""

# Steps per score bar by time signature
FOUR, THREE = 16, 12
T = 4 / 3  # Triplet eighths in sixteenths

ANDANTE = {
    1: dict(tb=[], dyn=[], anm="Klavier"),
    2: dict(tb=[], dyn=[], anm="Klavier"),
    3: dict(tb=[(0, 4, ["Bb3"]), (4, 10, ["Gb4"]), (14, 2, ["F4"])], dyn=[(0, "p")]),
    4: dict(tb=[(0, 4, ["D4"]), (4, 6, ["Eb4"]), (10, 2, ["Eb4"]), (12, 2, ["F4"]), (14, 2, ["Gb4"])], dyn=[]),
    5: dict(tb=[(0, 4, ["Ab4"]), (4, 2, ["Ab3"]), (6, 2, ["Bb3"]), (8, 6, ["Cb4"]), (14, 2, ["Cb4"])], dyn=[]),
    6: dict(tb=[(0, 8, ["Cb4"]), (8, 4, ["Bb3"]), (12, 4, ["Ab3"])], dyn=[]),
    7: dict(tb=[(0, 3, ["Gb3"]), (3, 1, ["Bb3"]), (4, 3, ["Eb4"]), (7, 1, ["F4"]), (8, 6, ["Gb4"]), (14, 2, ["Gb4"])],
            dyn=[(0, "cresc.")]),
    8: dict(tb=[(0, 2, ["E4"]), (2, 2, ["F4"]), (4, 2, ["C4"]), (6, 2, ["Db4"]), (8, 6, ["Eb4"]), (14, 2, ["F4"])],
            dyn=[]),
    9: dict(tb=[(0, 4, ["Db4"]), (4, 2, ["C4"]), (6, 2, ["Bb3"]), (8, 4, ["Db4"]), (12, 4, ["C4"])],
            dyn=[(4, "dim.")]),
    10: dict(tb=[(0, 8, ["C4"]), (8, 4, ["Bb3"])], dyn=[(0, "p")]),
    11: dict(tb=[(0, 4, ["Eb4"]), (4, 8, ["Bb3"]), (12, 2, ["Cb4"]), (14, 2, ["Db4"])], dyn=[]),
    12: dict(tb=[(0, 2, ["Cb4"]), (2, 2, ["Bb3"]), (4, 6, ["G3"]), (10, 2, ["Ab3"]), (12, 2, ["Bb3"]), (14, 2, ["Cb4"])],
             dyn=[(0, "<")]),
    13: dict(tb=[(0, 12, ["Bb3"]), (12, 4, ["Ab3"])], dyn=[(0, "<"), (8, ">")]),
    14: dict(tb=[(0, 2, ["Gb3"]), (2, 2, ["F3"]), (4, 6, ["Eb3"]), (10, 2, ["Db3"]), (12, 2, ["Cb3"]), (14, 2, ["Bb2"])],
             dyn=[]),
    15: dict(tb=[(0, 8, ["Ab2"]), (8, 8, ["Bb2"])], dyn=[(0, "p")]),
    16: dict(tb=[(0, 4, ["Eb3"])], dyn=[]),
    17: dict(tb=[], dyn=[]),
    18: dict(tb=[(0, 10, ["Gb4"]), (10, 2, ["F4"]), (12, 2, ["Gb4"]), (14, 2, ["F4"])], dyn=[(0, "f")],
             anm="Con anima"),
    19: dict(tb=[(0, 2, ["Eb4"]), (2, 2, ["Db4"]), (4, 2, ["Eb4"]), (6, 2, ["Db4"]), (8, 2, ["Cb4"]), (10, 2, ["Bb3"]),
                 (12, 2, ["Ab3"]), (14, 2, ["Gb3"])], dyn=[], anm="Marcato"),
    20: dict(tb=[(0, 3, ["Cb4"]), (3, 1, ["Db4"]), (4, 6, ["D4"]), (10, 2, ["Eb4"]), (12, 2, ["F4"]), (14, 2, ["Gb4"])],
             dyn=[(0, "<")]),
    21: dict(tb=[(0, 6, ["Ab3"]), (6, 1, ["Bb3"]), (7, 1, ["Cb4"]), (8, 2, ["C4"]), (10, 4, ["Db4"]), (14, 2, ["Ab3"])],
             dyn=[]),
    22: dict(tb=[(0, 4, ["A3"], ">"), (4, 6, ["Bb3"]), (10, 1, ["Cb4"]), (11, 1, ["Db4"]), (12, 1, ["Eb4"]),
                 (13, 1, ["F4"]), (14, 1, ["Gb4"]), (15, 1, ["Ab4"])], dyn=[]),
    23: dict(tb=[(0, 8, ["Bb4"]), (8, 4, ["Bb3"]), (12, 2, ["Cb4"]), (14, 2, ["Db4"])], dyn=[]),
    24: dict(tb=[(0, 1, ["D4"], ">"), (1, 1, ["F4"]), (2, 4, ["Eb4"]), (6, 3, ["Bb3"]), (9, 1, ["Db4"]), (10, 4, ["Cb4"]),
                 (14, 2, ["Gb3"])], dyn=[]),
    25: dict(tb=[(0, 3, ["F3"]), (3, 1, ["Gb3"]), (4, 3, ["Ab3"]), (7, 1, ["Bb3"]), (8, 3, ["Cb4"]), (11, 1, ["Db4"]),
                 (12, 3, ["Eb4"]), (15, 1, ["F4"])], dyn=[(0, "<")]),
    26: dict(tb=[(0, 14, ["Gb4"])], dyn=[(0, "ff"), (2, ">")]),
    27: dict(tb=[], dyn=[]),
    28: dict(tb=[(10, 4, ["Ab3"]), (14, 2, ["Ab3"])], dyn=[(10, "p")]),
    29: dict(tb=[(0, 10, ["Gb4"]), (10, 2, ["Eb4"]), (12, 2, ["Db4"]), (14, 2, ["C4"])], dyn=[(0, "<")]),
    30: dict(tb=[(0, 12, ["F4"])], dyn=[]),
    31: dict(tb=[(0, 4, ["F4"]), (4, 2, ["D4"]), (6, 2, ["Bb3"]), (8, 4, ["Gb3"]), (12, 2, ["Ab3"]), (14, 2, ["Bb3"])],
             dyn=[], anm="Tranquillamente, Dolce"),
    32: dict(tb=[(0, 10, ["F4"])], dyn=[]),
    33: dict(tb=[(0, 4, ["F4"]), (4, 2, ["D4"]), (6, 2, ["Bb3"]), (8, 4, ["Gb3"]), (12, 2, ["Ab3"]), (14, 2, ["Bb3"])],
             dyn=[(0, "<"), (8, ">")]),
    34: dict(tb=[(0, 10, ["Gb4"]), (10, 2, ["Eb4"]), (12, 2, ["Cb4"]), (14, 2, ["Bb3"])], dyn=[(0, "p")]),
    35: dict(tb=[(0, 8, ["Bb3"]), (8, 6, ["A3"]), (14, 2, ["Bb3"])], dyn=[]),
}

# Bar 36: fermata on Bb3 (half note), then *Cadenza ad lib.*: three groups of sixteenths (B-flat major from Bb2 to Bb4),
# Bb4 half note, eighth rest, eighths downward, *Rall.* in quarters down to D3. Written values; the timing of the
# cadenza is free.
CADENCE = (["Bb2", "C3", "D3", "Eb3", "F3", "G3", "A3"]
          + ["Bb3", "F3", "G3", "A3", "Bb3", "C4", "D4", "Eb4"]
          + ["F4", "Bb3", "C4", "D4", "Eb4", "F4", "G4", "A4"])
CADENCE_ENDING = [("Bb4", 8), (None, 2), ("F4", 2), ("G4", 2), ("Ab4", 2), ("D4", 2), ("Eb4", 2), ("F4", 2),
                  ("Bb3", 2), ("C4", 2), ("D4", 2), ("F3", 2), ("G3", 2), ("Bb3", 4), ("Ab3", 4), ("F3", 4),
                  ("D3", 4)]


def cadence():
    notes, place = [(0, 8, ["Bb3"])], 8
    for tone in CADENCE:
        notes.append((place, 1, [tone]))
        place += 1
    for tone, duration in CADENCE_ENDING:
        if tone:
            notes.append((place, duration, [tone]))
        place += duration
    return notes, place


_CADENCE, CADENCE_LENGTH = cadence()
ANDANTE[36] = dict(tb=_CADENCE, dyn=[], takte=CADENCE_LENGTH / FOUR, anm="Fermate auf B3; Cadenza ad lib.; Rall.")
ANDANTE[37] = dict(tb=[(0, 8, ["Bb2"])], dyn=[])
ANDANTE[38] = dict(tb=[(0, 12, ["Bb1"])], dyn=[(0, "p")], anm="Fermate auf dem Ton und auf der Pause")

ALLEGRO = {
    39: dict(tb=[], dyn=[], anm="Allegro moderato ♩ = 104; Klavier"),
    40: dict(tb=[], dyn=[], anm="Klavier"),
    41: dict(tb=[], dyn=[], anm="Klavier"),
    42: dict(tb=[], dyn=[], anm="Klavier"),
    43: dict(tb=[(0, 2, ["Eb3"]), (2, 1, ["F3"]), (3, 1, ["G3"]), (4, 1, ["Ab3"]), (5, 1, ["Bb3"]), (6, 1, ["C4"]),
                 (7, 1, ["D4"]), (8, 6, ["Eb4"])], dyn=[(0, "f")]),
    44: dict(tb=[(2, 2, ["D4"]), (4, 2, ["F4"]), (6, 4, ["Bb3"], ">"), (10, 2, ["Ab3"])], dyn=[]),
    45: dict(tb=[(0, 6, ["G3"]), (6, 2, ["Ab3"]), (8, 2, ["Bb3"]), (10, 2, ["C4"])], dyn=[]),
    46: dict(tb=[(0, 4, ["Eb3"], ">"), (4, 4, ["D3"])], dyn=[]),
    47: dict(tb=[(0, 6, ["Eb3"]), (6, 2, ["E3"]), (8, 2, ["F3"]), (10, 2, ["F#3"])], dyn=[(0, "mf")]),
    48: dict(tb=[(0, 4, ["F#3"], ">"), (4, 8, ["G3"])], dyn=[]),
    49: dict(tb=[(0, 6, ["G3"]), (6, 2, ["G#3"]), (8, 2, ["A3"]), (10, 2, ["A#3"])], dyn=[(0, "cresc.")]),
    50: dict(tb=[(0, 4, ["A#3"], ">"), (4, 8, ["B3"])], dyn=[]),
    51: dict(tb=[(0, 3, ["C4"]), (3, 1, ["D4"]), (4, 6, ["Eb4"]), (10, 2, ["A3"])], dyn=[(0, "f")]),
    52: dict(tb=[(0, 2, ["F4"]), (2, 2, ["Bb3"]), (4, 6, ["B3"]), (10, 1, ["C4"]), (11, 1, ["D4"])], dyn=[]),
    53: dict(tb=[(0, 4, ["Eb4"]), (4, 6, ["G3"]), (10, 2, ["A3"])], dyn=[]),
    54: dict(tb=[(0, 4, ["A3"], ">"), (4, 4, ["Bb3"])], dyn=[]),
    55: dict(tb=[(0, 2, ["Bb2"]), (2, 1, ["C3"]), (3, 1, ["D3"]), (4, 1, ["Eb3"]), (5, 1, ["F3"]), (6, 1, ["G3"]),
                 (7, 1, ["A3"]), (8, 6, ["Bb3"])], dyn=[(0, "f")]),
    56: dict(tb=[(2, 2, ["A3"]), (4, 2, ["C4"], ">"), (6, 4, ["F3"]), (10, 2, ["Eb3"])], dyn=[]),
    57: dict(tb=[(0, 4, ["D3"]), (4, 2, ["C3"]), (6, 2, ["Bb2"]), (8, 2, ["A2"]), (10, 2, ["G2"])], dyn=[(0, "dim.")]),
    58: dict(tb=[(0, 4, ["F2"])], dyn=[(0, "p")]),
    59: dict(tb=[], dyn=[]),
    60: dict(tb=[], dyn=[]),
    61: dict(tb=[(0, 6, ["D4"]), (6, 2, ["A3"]), (8, 2, ["Bb3"]), (10, 2, ["G3"])], dyn=[(0, "p")]),
    62: dict(tb=[(0, 6, ["F4"]), (6, 2, ["C4"]), (8, 2, ["D4"]), (10, 2, ["Bb3"])], dyn=[]),
    63: dict(tb=[(0, 8, ["Cb4"]), (8, 4, ["Bb3"])], dyn=[(0, "p"), (0, "<"), (6, ">")]),
    64: dict(tb=[(0, 4, ["Bb3"]), (4, 4, ["A3"])], dyn=[(8, "cresc.")]),
    65: dict(tb=[(0, 4, ["Db4"]), (4, 4, ["Cb4"]), (8, 4, ["Bb3"])], dyn=[(0, "<")]),
    66: dict(tb=[(0, 4, ["Bb3"]), (4, 8, ["A3"])], dyn=[(0, ">")]),
    67: dict(tb=[(0, 8, ["Bb3"]), (8, 2, ["C4"]), (10, 2, ["D4"])], dyn=[], anm="Dolce"),
    68: dict(tb=[(0, 6, ["F3"]), (6, 2, ["G3"]), (8, 2, ["A3"]), (10, 2, ["Eb4"])], dyn=[]),
    69: dict(tb=[(0, 6, ["D4"]), (6, 2, ["C4"]), (8, 4, ["Bb3"])], dyn=[]),
    70: dict(tb=[], dyn=[]),
    71: dict(tb=[(0, 4, ["G4"]), (4, 6, ["A3"], ">"), (10, 2, ["Bb3"])], dyn=[]),
    72: dict(tb=[(0, 6, ["D4"]), (6, 2, ["C4"]), (8, 2, ["D4"]), (10, 2, ["Bb3"])], dyn=[]),
    73: dict(tb=[(0, 4, ["A3"]), (4, 4, ["F3"])], dyn=[]),
    74: dict(tb=[(0, 8, ["Bb3"]), (8, 2, ["C4"]), (10, 2, ["D4"])], dyn=[]),
    75: dict(tb=[(0, 6, ["F3"]), (6, 2, ["G3"]), (8, 2, ["A3"]), (10, 2, ["Eb4"])], dyn=[(0, "<")]),
    76: dict(tb=[(0, 12, ["D4"])], dyn=[(0, ">")]),
    77: dict(tb=[(0, 2, ["D4"]), (2, 2, ["C4"]), (4, 2, ["Bb3"]), (6, 2, ["A3"]), (8, 2, ["G3"]), (10, 2, ["F3"])],
             dyn=[]),
    78: dict(tb=[(0, 2, ["Eb3"]), (2, 2, ["D3"]), (4, 2, ["C3"]), (6, 2, ["Bb2"]), (8, 2, ["A2"]), (10, 2, ["G2"])],
             dyn=[(8, "dim.")]),
    79: dict(tb=[(0, 16, ["F2"])], dyn=[]),
    80: dict(tb=[], dyn=[(0, "pp")]),
    81: dict(tb=[], dyn=[]),
    82: dict(tb=[], dyn=[]),
    83: dict(tb=[(0, 8, ["Bb3"]), (8, 4, ["A3"])], dyn=[(0, "pp")], anm="Con calma"),
    84: dict(tb=[(0, 4, ["G3"]), (4, 2, ["A3"]), (6, 2, ["C4"]), (8, 4, ["F3"])], dyn=[]),
    85: dict(tb=[], dyn=[]),
    86: dict(tb=[], dyn=[]),
    87: dict(tb=[(0, 8, ["Gb3"]), (8, 4, ["F3"])], dyn=[(0, "p")]),
    88: dict(tb=[(0, 4, ["Eb3"]), (4, 2, ["F3"]), (6, 2, ["Ab3"]), (8, 4, ["Db3"])], dyn=[]),
    89: dict(tb=[(0, 4, ["D3"])], dyn=[(0, "f")]),
    90: dict(tb=[], dyn=[]),
    91: dict(tb=[(0, 2, ["D3"]), (2, 1, ["E3"]), (3, 1, ["F#3"]), (4, 1, ["G3"]), (5, 1, ["A3"]), (6, 1, ["B3"]),
                 (7, 1, ["C#4"]), (8, 6, ["D4"])], dyn=[(0, "f")], anm="Con fuoco"),
    92: dict(tb=[(2, 2, ["C#4"]), (4, 2, ["E4"]), (6, 4, ["A3"], ">"), (10, 2, ["G3"])], dyn=[]),
    93: dict(tb=[(0, 2, ["G3"]), (2, 2, ["F#3"])], dyn=[]),
    94: dict(tb=[(2, 2, ["B3"]), (4, 2, ["D4"]), (6, 4, ["G3"], ">"), (10, 2, ["F3"])], dyn=[]),
    95: dict(tb=[(0, 2, ["F3"]), (2, 2, ["E3"])], dyn=[]),
    96: dict(tb=[(0, 2, ["F3"]), (2, 1, ["G3"]), (3, 1, ["A3"]), (4, 1, ["Bb3"]), (5, 1, ["C4"]), (6, 1, ["D4"]),
                 (7, 1, ["E4"]), (8, 4, ["F4"])], dyn=[(0, "cresc.")]),
    97: dict(tb=[(0, 2, ["F4"]), (2, 2, ["E4"]), (4, 2, ["G4"]), (6, 4, ["C4"]), (10, 2, ["Bb3"])], dyn=[],
             anm="Calmato"),
    98: dict(tb=[(0, 6, ["A3"]), (6, 2, ["Bb3"]), (8, 2, ["C4"]), (10, 2, ["D4"])], dyn=[]),
    99: dict(tb=[(0, 4, ["F3"]), (4, 4, ["E3"])], dyn=[]),
    100: dict(tb=[(0, 6, ["F3"]), (6, 2, ["F#3"]), (8, 2, ["G3"]), (10, 2, ["G#3"])], dyn=[(0, "p")]),
    101: dict(tb=[(0, 4, ["G#3"], ">"), (4, 4, ["A3"])], dyn=[]),
    102: dict(tb=[(0, 6, ["A3"]), (6, 2, ["A#3"]), (8, 2, ["B3"]), (10, 2, ["B#3"])], dyn=[(0, "cresc.")]),
    103: dict(tb=[(0, 4, ["B#3"], ">"), (4, 4, ["C#4"])], dyn=[]),
    104: dict(tb=[(0, 8, ["Db4"]), (8, 4, ["C4"])], dyn=[(0, "pp")], anm="Calmato"),
    105: dict(tb=[(0, 4, ["Bb3"]), (4, 2, ["C4"]), (6, 2, ["Eb4"]), (8, 6, ["Ab3"])], dyn=[]),
    106: dict(tb=[], dyn=[]),
    107: dict(tb=[], dyn=[], anm="Rall."),
    108: dict(tb=[], dyn=[]),
    109: dict(tb=[], dyn=[], anm="Pause mit Fermate"),
}

ANDANTE_2 = {
    110: dict(tb=[(0, 4, ["Ab3"]), (4, 10, ["F4"]), (14, 2, ["Eb4"])], dyn=[(0, "p")], anm="And.te sost.to"),
    111: dict(tb=[(0, 4, ["C4"]), (4, 6, ["Db4"]), (10, 2, ["Db4"]), (12, 2, ["Eb4"]), (14, 2, ["F4"])], dyn=[]),
    112: dict(tb=[(0, 4, ["Gb4"]), (4, 2, ["Gb3"]), (6, 2, ["Ab3"]), (8, 6, ["Bbb3"]), (14, 2, ["Bbb3"])], dyn=[]),
    113: dict(tb=[(0, 4, ["Bb3"]), (4, 8, ["Ab3"]), (12, 4, ["Gb3"])], dyn=[(0, "cresc.")]),
    114: dict(tb=[(0, 3, ["E3"]), (3, 1, ["G#3"]), (4, 3, ["C#4"]), (7, 1, ["D#4"]), (8, 4, ["E4"]), (12, 4, ["E4"])],
              dyn=[(0, "f"), (0, "<")]),
    115: dict(tb=[(0, 6, ["C#5"]), (6, 2, ["A4"]), (8, 2, ["E4"]), (10, 2, ["C#4"]), (12, 2, ["A3"]), (14, 2, ["E3"])],
              dyn=[(0, "ff")], anm="Marcato; obere der zwei Stimmen"),
    116: dict(tb=[(0, 4, ["C#3"], ">"), (4, 4, ["B2"], ">"), (8, 4, ["A2"], ">"), (12, 4, ["G#2"], ">")], dyn=[]),
    117: dict(tb=[(0, 8, ["G2"]), (8, 8, ["Ab2"])], dyn=[(0, "dim.")]),
    118: dict(tb=[(0, 8, ["Bb2"])], dyn=[(0, "p")]),
    119: dict(tb=[], dyn=[], anm="Pause mit Fermate"),
}

ALLEGRO_2 = {
    120: dict(ALLEGRO[43], anm="All.o mod.to"),
    121: dict(ALLEGRO[44]),
    122: dict(ALLEGRO[45]),
    123: dict(ALLEGRO[46]),
    124: dict(tb=[(0, 6, ["Eb3"]), (6, 2, ["E3"]), (8, 2, ["F3"]), (10, 2, ["F#3"])], dyn=[]),
    125: dict(tb=[(0, 4, ["F#3"], ">"), (4, 4, ["G3"])], dyn=[]),
    126: dict(tb=[(0, 6, ["Ab3"]), (6, 2, ["A3"]), (8, 2, ["Bb3"]), (10, 2, ["B3"])], dyn=[]),
    127: dict(tb=[(0, 4, ["B3"], ">"), (4, 4, ["C4"]), (8, 2, ["D4"]), (10, 2, ["Eb4"])], dyn=[]),
    128: dict(tb=[(0, 4, ["F4"]), (4, 8, ["F3"], ">")], dyn=[]),
    129: dict(tb=[(0, 4, ["Bb3"]), (4, 8, ["Bb2"], ">")], dyn=[]),
    130: dict(tb=[(0, 4, ["Eb3"])], dyn=[], anm="Più mosso"),
    131: dict(tb=[], dyn=[]),
    132: dict(tb=[(0, 8, ["Eb4"]), (8, 4, ["D4"])], dyn=[(0, "ff")], anm="Con fuoco"),
    133: dict(tb=[(0, 4, ["C4"]), (4, 2, ["D4"]), (6, 2, ["F4"]), (8, 4, ["Bb3"])], dyn=[]),
    134: dict(tb=[(i * T, T, [t]) for i, t in enumerate(
        ["Eb4", "D4", "Eb4", "D4", "C#4", "D4", "Db4", "C4", "Db4"])], dyn=[]),
    135: dict(tb=[(i * T, T, [t]) for i, t in enumerate(
        ["C4", "B3", "C4", "Cb4", "Bb3", "Cb4", "Bb3", "A3", "Bb3"])], dyn=[]),
    136: dict(tb=[(0, 6, ["A3"]), (6, 2, ["Bb3"]), (8, 2, ["C4"]), (10, 2, ["D4"])], dyn=[]),
    137: dict(tb=[(0, 8, ["Eb4"]), (8, 4 + T, ["Eb4"])], dyn=[]),
    # the first triplet eighth is the tied Eb4 from bar 137
    138: dict(tb=[(i * T, T, [t]) for i, t in enumerate(
        ["Eb4", "G4", "Eb4", "Bb3", "Eb4", "Bb3", "G3", "Bb3", "G3"]) if i > 0], dyn=[]),
    139: dict(tb=[(0, 2, ["Eb3"]), (2, 1, ["F3"]), (3, 1, ["G3"]), (4, 1, ["Ab3"]), (5, 1, ["Bb3"]), (6, 1, ["C4"]),
                  (7, 1, ["D4"]), (8, 1, ["Eb4"]), (9, 1, ["F4"]), (10, 1, ["G4"]), (11, 1, ["Ab4"])], dyn=[]),
    140: dict(tb=[(0, 12, ["Bb4"])], dyn=[]),
    141: dict(tb=[(0, 8, ["Bb3"]), (8, 4, ["Bb2"])], dyn=[]),
    142: dict(tb=[(0, 8, ["Eb3"])], dyn=[]),
    143: dict(tb=[], dyn=[]),
    144: dict(tb=[(0, 8, ["Gb4"]), (8, 4, ["F4"])], dyn=[(0, "ff")]),
    145: dict(tb=[(0, 4, ["Eb4"]), (4, 2, ["F4"]), (6, 2, ["Ab4"]), (8, 4, ["Db4"])], dyn=[]),
    146: dict(tb=[(i * T, T, [t]) for i, t in enumerate(
        ["Gb4", "F4", "Gb4", "F4", "E4", "F4", "Fb4", "Eb4", "Fb4"])], dyn=[]),
    147: dict(tb=[(i * T, T, [t]) for i, t in enumerate(
        ["Eb4", "D4", "Eb4", "D4", "C#4", "D4", "Db4", "C4", "Db4"])], dyn=[]),
    148: dict(tb=[(2 * i, 2, [t]) for i, t in enumerate(["Cb4", "Bb3", "Ab3", "Gb3", "F3", "Eb3"])], dyn=[]),
    149: dict(tb=[(0, 4, ["D3"]), (4, 8, ["Bb3"], ">")], dyn=[(4, "sfz")]),
    150: dict(tb=[(0, 4, ["Eb3"]), (4, 10, ["Eb4"], ">")], dyn=[(4, "sfz")]),
    151: dict(tb=[(2, 2, ["F4"], ">"), (4, 2, ["G4"], ">"), (6, 2, ["Ab4"], ">"), (8, 2, ["Bb4"], ">"),
                  (11, 1, ["Bb3"])], dyn=[]),
    152: dict(tb=[(0, 4, ["F4"], ">"), (4, 4, ["Eb4"])], dyn=[]),
    153: dict(tb=[(0, 12, ["C4"])], dyn=[(0, "ff")]),
    154: dict(tb=[(0, 11, ["D4"]), (11, 0.5, ["C4"]), (11.5, 0.5, ["D4"])], dyn=[], anm="tr. auf D4"),
    155: dict(tb=[(0, 14, ["Eb4"])], dyn=[]),
    156: dict(tb=[], dyn=[]),
    157: dict(tb=[(11, 1, ["Eb4"])], dyn=[]),
    158: dict(tb=[(0, 8, ["Eb4"]), (11, 1, ["Eb3"])], dyn=[]),
    159: dict(tb=[(0, 12, ["Eb3"])], dyn=[], anm="Fermate"),
}

# Slurs of the trombone part (34m-10h-5, S297; IMSLP #944994 pp. 2–3 from excerpts at 300 dpi, checked against the
# score): per bar (start, end[, so many bars later]) — from the start of the first to the start of the last note under
# the arc. Ties (same tone) are not listed here, the notes above already carry their whole duration. An arc with
# dashes or dots does not occur. Bars 5/6 (Cb4) and 28 (Ab3): the tone repeats under the arc — `bind`
# tongues it softly. Bar 88: in the score the arc reaches to D3 in bar 89, in the part it ends with bar 88 —
# the part is taken.
SLURS = {
    3: [(0, 4, 1)], 4: [(10, 0, 1)], 5: [(4, 8, 1)], 6: [(12, 0, 1)], 8: [(0, 8), (14, 12, 1)], 10: [(0, 8)],
    11: [(0, 14, 1)], 13: [(0, 4, 1)], 14: [(10, 0, 2)], 21: [(6, 7), (8, 10)], 22: [(0, 4)], 24: [(0, 1), (6, 9)],
    28: [(10, 0, 1)], 29: [(0, 0, 1)], 31: [(0, 0, 1)], 33: [(0, 0, 1)], 34: [(0, 14)], 35: [(0, 14)],
    44: [(6, 10)], 45: [(0, 10)], 46: [(0, 4)], 47: [(0, 10)], 48: [(0, 4)], 49: [(0, 10)], 50: [(0, 4)],
    52: [(10, 11)], 53: [(4, 10)], 54: [(0, 4)], 61: [(0, 10)], 62: [(0, 10)], 63: [(0, 8)], 64: [(0, 4)],
    65: [(0, 8)], 66: [(0, 4)], 67: [(0, 8, 2)], 71: [(0, 4, 2)], 74: [(0, 0, 2)], 83: [(0, 8, 1)], 87: [(0, 8, 1)],
    93: [(0, 2)], 95: [(0, 2)], 97: [(6, 0, 2)], 99: [(0, 4)], 100: [(0, 10)], 101: [(0, 4)], 102: [(0, 10)],
    103: [(0, 4)], 104: [(0, 8, 1)], 110: [(0, 4, 1)], 111: [(10, 0, 1)], 112: [(4, 8)], 113: [(0, 4)],
    117: [(0, 0, 1)], 121: [(6, 10)], 122: [(0, 10)], 123: [(0, 4)], 124: [(0, 10)], 125: [(0, 4)], 126: [(0, 10)],
    127: [(0, 4)], 152: [(0, 4)], 154: [(0, 11.5)],
}

BARS = {}
for part, length in ((ANDANTE, FOUR), (ALLEGRO, THREE), (ANDANTE_2, FOUR), (ALLEGRO_2, THREE)):
    for t, v in part.items():
        bar = dict(v)
        bar.setdefault("takte", length / FOUR)
        bar.setdefault("anm", "")
        bar["bogen"] = SLURS.get(t, [])
        BARS[t] = bar

# Tempo (♩) per part after the edition; bar 110 by its marking like the start (reading above)
TEMPO = {1: 63, 39: 104, 110: 63, 120: 104}

# The piano of the score (G1 a), bars as for the trombone; reading and method in the header of the file
PIANO = {
    1: dict(rh=[(0, 4, ['Cb4']), (4, 8, ['A3']), (12, 4, ['Bb3'])],
            lh=[(0, 4, ['Cb3']), (4, 8, ['A2']), (12, 4, ['Bb2'])], dyn=[(0, 'p')],
            anm='Sostenuto; rh im Bassschluessel'),
    2: dict(rh=[(0, 4, ['Gb3']), (4, 6, ['F3']), (10, 4, ['Fb3']), (14, 2, ['Eb3'])],
            lh=[(0, 4, ['Gb2']), (4, 6, ['F2']), (10, 4, ['Fb2']), (14, 2, ['Eb2'])], dyn=[]),
    3: dict(rh=[(0, 8, ['Eb3', 'Gb3', 'Bb3']), (8, 8, ['D3', 'Cb4'])], lh=[(0, 8, ['Eb2', 'Bb2']), (8, 8, ['Ab2'])],
            dyn=[(0, 'p')]),
    4: dict(rh=[(0, 16, ['Bb3'])], rh2=[(0, 6, ['Bb3']), (6, 2, ['Ab3']), (8, 4, ['Gb3']), (12, 4, ['F3'])],
            lh=[(0, 6, ['Gb2']), (6, 2, ['F2']), (8, 4, ['Eb2']), (12, 4, ['Db2'])], dyn=[],
            anm='am Ende Violinschluessel fuer die rh'),
    5: dict(rh=[(0, 8, ['Eb4']), (8, 8, ['Db4'])], rh2=[(0, 6, ['Ab3']), (6, 2, ['Bb3']), (8, 8, ['Bb3'])],
            lh=[(0, 6, ['Cb2']), (6, 2, ['Bb1']), (8, 2, ['Ab1']), (10, 2, ['Gb2']), (12, 2, ['F2']),
             (14, 2, ['Eb2'])], dyn=[]),
    6: dict(rh=[(0, 8, ['Gb3', 'Bb3', 'Db4', 'Fb4']), (8, 4, ['Ab3', 'Bb3', 'F4']), (12, 4, ['Ab3', 'Bb3', 'D4'])],
            lh=[(0, 4, ['D2']), (4, 8, ['D3']), (12, 4, ['F3'])], dyn=[]),
    7: dict(rh=[(0, 8, ['Gb3', 'Bb3', 'Eb4']), (8, 8, ['F3', 'F4'])],
            rh2=[(0, 8, []), (8, 4, ['Eb4']), (12, 4, ['Db4'])],
            lh=[(0, 4, ['Eb3']), (4, 4, ['Db3']), (8, 4, ['Cb3']), (12, 4, ['Bb2'])], dyn=[(0, 'cresc.')]),
    8: dict(rh=[(0, 10, ['C4']), (10, 2, ['Bb3']), (12, 4, ['G3', 'C4'])],
            lh=[(0, 10, ['A2']), (10, 2, ['G2']), (12, 4, ['F2'])], dyn=[]),
    9: dict(rh=[(0, 4, ['Bb3', 'Db4']), (4, 4, ['F3']), (8, 4, ['G3']), (12, 4, ['A3'])],
            lh=[(0, 4, ['Bb2']), (4, 4, ['Db2']), (8, 4, ['Eb2']), (12, 4, ['F2', 'Eb3'])], dyn=[(0, 'dim.')]),
    10: dict(rh=[(0, 2, []), (2, 2, ['F4']), (4, 2, ['G4']), (6, 2, ['A4']), (8, 4, ['Bb3', 'Bb4']),
              (12, 2, ['C4', 'C5']), (14, 2, ['Db4', 'Db5'])], rh2=[(0, 4, ['G3']), (4, 4, ['C4']), (8, 8, [])],
             lh=[(0, 8, ['Eb3']), (8, 2, ['Db3']), (10, 2, ['C3']), (12, 2, ['Bb2']), (14, 2, ['Ab2'])],
             lh2=[(0, 8, ['Bb1', 'F2']), (8, 4, ['Bb1', 'F2']), (12, 4, [])], dyn=[(0, 'p')],
             ped=[(0, 'Ped.'), (10, '*')], anm='lh beide Akkorde arpeggiert'),
    11: dict(rh=[(0, 4, ['Bb4', 'Eb5']), (4, 12, ['Eb4'])],
             rh2=[(0, 4, ['Eb4']), (4, 2, ['Bb3']), (6, 2, ['Ab3']), (8, 8, ['G3'])],
             lh=[(0, 4, ['G2']), (4, 2, ['G2']), (6, 2, ['F2']), (8, 8, ['Eb2'])], dyn=[]),
    12: dict(rh=[(0, 4, ['Eb4']), (4, 6, ['G4']), (10, 2, ['Ab4']), (12, 4, ['Eb4'])],
             rh2=[(0, 2, ['Ab3']), (2, 2, ['Bb3']), (4, 2, ['Db4']), (6, 2, ['Fb4']), (8, 4, ['Eb4']), (12, 4, [])],
             lh=[(0, 4, ['Ab1', 'Ab2']), (4, 4, ['Bb1', 'Bb2']), (8, 4, ['Cb2', 'Cb3']), (12, 4, ['Ab1', 'Ab2'])],
             dyn=[(0, '<')]),
    13: dict(rh=[(0, 16, ['Bb3', 'Bb4'])], rh2=[(0, 4, ['F4']), (4, 4, ['D4']), (8, 4, ['Eb4']), (12, 4, ['F4'])],
             lh=[(0, 4, ['D2']), (4, 4, ['Bb1']), (8, 4, ['C2']), (12, 4, ['D2'])], dyn=[(0, '>')]),
    14: dict(rh=[(0, 12, ['Eb4']), (12, 4, [])], rh2=[(0, 4, ['Bb3']), (4, 4, ['Gb3']), (8, 4, ['Bb3']), (12, 4, [])],
             lh=[(0, 4, ['Eb2']), (4, 4, ['F2']), (8, 4, ['Gb2']), (12, 4, [])], dyn=[(0, '>|')]),
    15: dict(rh=[(0, 8, ['Ab3', 'Cb4', 'Eb4']), (8, 8, ['Bb3', 'D4'])],
             rh2=[(0, 4, ['Ab3']), (4, 4, ['Gb3']), (8, 8, ['F3'])],
             lh=[(0, 4, []), (4, 4, ['Ab1', 'Ab2']), (8, 4, []), (12, 4, ['Bb1', 'Bb2'])], dyn=[(0, 'p')],
             anm=('unsicher: erster Akkord rh drei oder vier hohle Koepfe (Ab3 Cb4 Eb4 genommen)')),
    16: dict(rh=[(0, 3, ['Eb4']), (3, 1, ['Eb4']), (4, 3, ['F4']), (7, 1, ['Gb4']), (8, 3, ['G4']),
              (11, 1, ['Ab4']), (12, 3, ['Bb4']), (15, 1, ['Cb5'])],
             rh2=[(0, 4, ['Gb3', 'Bb3']), (4, 4, ['Gb3', 'Bb3']), (8, 4, ['Cb4', 'Db4', 'F4']),
              (12, 4, ['Db4', 'F4'])],
             lh=[(0, 4, ['Eb1', 'Eb2']), (4, 4, ['Eb2', 'Eb3']), (8, 4, ['Db2', 'Db3']), (12, 4, ['Cb2', 'Cb3'])],
             dyn=[(0, 'f'), (4, 'cresc.')], anm='Con anima'),
    17: dict(rh=[(0, 2, ['C5']), (2, 2, ['Db5']), (4, 2, ['D5']), (6, 2, ['Eb5']), (8, 4, ['D4', 'F4']),
              (12, 2, ['Eb4', 'Gb4']), (14, 2, ['F4', 'Ab4'])],
             rh2=[(0, 4, ['Db4', 'Gb4']), (4, 2, ['D4', 'Gb4']), (6, 2, ['Eb4', 'Gb4']), (8, 4, ['Bbb3']),
              (12, 4, ['Cb4'])],
             lh=[(0, 4, ['Bb1', 'Bb2']), (4, 4, ['Bbb1', 'Bbb2']), (8, 4, ['Ab1', 'Ab2']), (12, 4, ['Db1', 'Db2'])],
             dyn=[(0, 'ff')], anm='Akzente auf allen Achteln und dem dritten Viertel'),
    18: dict(rh=[(0, 2, ['Bb3', 'Gb4', 'Bb4']), (2, 1, ['Bb3']), (3, 1, ['Cb4']), (4, 3, ['Db4']), (7, 1, ['Gb4']),
              (8, 4, ['Bb4']), (12, 4, ['Gb4', 'Gb5'])],
             lh=[(0, 2, ['Gb1', 'Gb2']), (2, 1, ['Gb1', 'Gb2']), (3, 1, ['Ab1', 'Ab2']), (4, 3, ['Bb1', 'Bb2']),
              (7, 1, ['Db2', 'Db3']), (8, 4, ['Gb2', 'Gb3']), (12, 4, [])], dyn=[(12, 'sfz')]),
    19: dict(rh=[(0, 2, ['Gb4', 'Gb5']), (2, 2, ['F4', 'F5']), (4, 2, ['Gb4', 'Gb5']), (6, 2, ['F4', 'F5']),
              (8, 2, ['Eb4', 'Eb5']), (10, 2, ['Db4', 'Db5']), (12, 2, ['Cb4', 'Cb5']), (14, 2, ['Bb3', 'Bb4'])],
             lh=[(0, 16, [])], dyn=[], anm='Marcato (Klavier und Posaune)'),
    20: dict(rh=[(0, 8, ['Cb4', 'Ab4', 'Cb5']), (8, 4, ['Cb4', 'Ab4', 'Cb5']), (12, 4, ['Cb4', 'Eb4', 'Cb5'])],
             lh=[(0, 6, ['Ab2', 'Ab3']), (6, 2, ['Eb2', 'Eb3']), (8, 4, ['Ab1', 'Ab2']), (12, 4, ['Gb1', 'Gb2'])],
             dyn=[]),
    21: dict(rh=[(0, 4, ['Ab4']), (4, 4, ['Gb4']), (8, 8, ['F4'])], rh2=[(0, 8, ['Cb4']), (8, 8, ['Cb4'])],
             lh=[(0, 4, ['F1', 'F2']), (4, 4, ['Eb1', 'Eb2']), (8, 4, ['Db1', 'Db2']), (12, 4, ['Db2', 'Db3'])],
             dyn=[], anm='rh2 Cb4 gegen C4 der Posaune auf Schritt 8 (wie gedruckt)'),
    22: dict(rh=[(0, 4, ['Cb4', 'Db4', 'F4']), (4, 8, ['Bb3', 'Db4', 'Gb4']), (12, 4, ['Bb3', 'Db4'])],
             lh=[(0, 6, ['Gb1', 'Gb2']), (6, 2, ['Db2', 'Db3']), (8, 8, ['Gb2', 'Gb3'])], dyn=[]),
    23: dict(rh=[(0, 3, ['Bb4', 'Bb5']), (3, 1, ['Ab4', 'Ab5']), (4, 3, ['Gb4', 'Gb5']), (7, 1, ['F4', 'F5']),
              (8, 3, ['Gb4', 'Gb5']), (11, 1, ['F4', 'F5']), (12, 3, ['Eb4', 'Eb5']), (15, 1, ['Db4', 'Db5'])],
             lh=[(0, 3, ['Gb3']), (3, 1, ['F3']), (4, 3, ['Eb3']), (7, 1, ['Db3']), (8, 3, ['Eb3']),
              (11, 1, ['Db3']), (12, 3, ['Cb3']), (15, 1, ['Bb2'])], dyn=[(0, 'ff')], anm='Marcato'),
    24: dict(rh=[(0, 4, ['Cb4', 'Ab4', 'Cb5']), (4, 4, ['Cb4', 'Eb4']), (8, 4, ['Ab3', 'Eb4', 'Ab4']),
              (12, 4, ['Cb4', 'Eb4', 'Gb4'])],
             lh=[(0, 3, ['Ab2']), (3, 1, ['Eb2']), (4, 3, ['Ab1', 'Ab2']), (7, 1, ['Gb1', 'Gb2']),
              (8, 4, ['F1', 'F2']), (12, 4, ['Ab1', 'Ab2'])], dyn=[]),
    25: dict(rh=[(0, 4, ['Cb4', 'Db4', 'F4']), (4, 4, []), (8, 4, ['F4', 'Cb5', 'Db5']), (12, 4, [])],
             lh=[(0, 4, ['Db2', 'Db3']), (4, 4, []), (8, 4, ['Ab2', 'Db3']), (12, 4, [])], dyn=[(0, '<')]),
    26: dict(rh=[(0, 2, ['F#4', 'A4', 'D5', 'F#5']), (2, 4, ['D4', 'F#4', 'A4', 'D5']), (6, 2, ['D4', 'F#4', 'A4']),
              (8, 2, ['D4', 'F#4', 'A4', 'D5']), (10, 4, ['D4', 'F#4', 'A4']), (14, 2, ['D4', 'F#4'])],
             lh=[(0, 2, ['D2', 'A2', 'D3']), (2, 4, ['F#2', 'A2', 'D3', 'F#3']), (6, 2, ['A2', 'D3', 'F#3', 'A3']),
              (8, 2, ['F#2', 'A2', 'D3', 'F#3']), (10, 4, ['A2', 'D3', 'F#3', 'A3']), (14, 2, ['D3', 'F#3', 'A3'])],
             dyn=[(0, 'ff')], ped=[(0, 'Ped.'), (14, '*')],
             anm='D-Dur mit Auflösungszeichen (♮D, ♮A, ♯F); Posaune Gb4 = F#4'),
    27: dict(rh=[(0, 10, ['Gb5']), (10, 2, ['Eb5']), (12, 2, ['Db5']), (14, 2, ['C5'])],
             rh2=[(0, 2, ['Gb4', 'Ab4']), (2, 2, []), (4, 4, ['Gb4', 'Ab4']), (8, 4, []), (12, 4, ['Eb4'])],
             lh=[(0, 2, ['C3', 'Ab3', 'Eb4']), (2, 2, []), (4, 4, ['C4', 'Eb4']), (8, 4, []),
              (12, 4, ['Gb3', 'Ab3'])], dyn=[(0, 'p')], ped=[(0, 'Ped.'), (4, '*')],
             anm=('Cantando; Gb5 mit Akzent, Halbe übergebunden in die Achtel; erster Akkord beider Hände '
                  'arpeggiert; ♭ vor Gb5/Ab4/Gb4 und ♮ vor C3/C4/C5 gedruckt')),
    28: dict(rh=[(0, 2, ['Bb4']), (2, 4, ['Ab4']), (6, 6, ['Ab4']), (12, 4, ['F4'])],
             rh2=[(0, 4, ['Db4']), (4, 4, ['C4', 'Gb4']), (8, 4, ['Db4', 'F4']), (12, 4, ['B3'])],
             lh=[(0, 4, ['F3', 'Ab3']), (4, 4, ['Eb3', 'Ab3']), (8, 4, ['Db3', 'Ab3']), (12, 4, ['D3', 'Ab3'])],
             dyn=[(0, '<')], anm=('Ab4 Achtel auf Schritt 6 übergebunden in den Akkord auf 8; ♮ vor C4, B3, D3')),
    29: dict(rh=[(0, 12, ['Gb4']), (12, 4, ['Eb4'])],
             rh2=[(0, 4, ['C4']), (4, 2, ['Bb3', 'Db4']), (6, 2, ['D4']), (8, 4, ['Ab3', 'Eb4']), (12, 4, ['Ab3'])],
             lh=[(0, 4, ['Eb3', 'Ab3']), (4, 4, ['Db2', 'Db3']), (8, 4, ['C2', 'C3']), (12, 4, ['Gb2', 'Gb3'])],
             dyn=[],
             anm=('drei Stimmen in der rh: Bb3 ist eine Viertel (4-8) unter Db4-D4 (Achtel, ♮D4); Bogen Gb4 '
                  'Halbe -> Gb4 auf Schritt 8 als Haltebogen gelesen (unsicher)')),
    30: dict(rh=[(0, 8, ['A3', 'C4', 'F4']), (8, 4, ['Bb3', 'F4']), (12, 4, ['Eb4', 'F4'])],
             rh2=[(0, 4, []), (4, 6, ['F3']), (10, 2, ['G3']), (12, 2, ['Ab3']), (14, 2, ['A3'])],
             lh=[(0, 4, ['F2', 'F3']), (4, 4, ['Eb2', 'Eb3']), (8, 4, ['Db2', 'Db3']), (12, 4, ['C2', 'C3'])],
             dyn=[(8, '<'), (14, '<|')],
             anm=('F3 auf 4 übergebunden in die Achtel auf 8; ♮ vor A3, C4, G3, A3, C3, C2')),
    31: dict(rh=[(0, 8, ['Bb3', 'D4', 'F4']), (8, 8, ['Bb3', 'Db4', 'Gb4'])],
             lh=[(0, 8, ['Bb1', 'Bb2']), (8, 8, ['Bb2', 'Gb3'])], dyn=[(0, 'p')], anm='Tranquillamente; ♮ vor D4'),
    32: dict(rh=[(0, 4, ['Bb3', 'D4', 'F4']), (4, 4, ['A3', 'Bb3', 'D4', 'F4']), (8, 2, ['Eb4', 'F4']),
              (10, 2, ['C4']), (12, 2, ['D4']), (14, 2, ['Eb4'])], rh2=[(0, 8, []), (8, 8, ['A3', 'C4'])],
             lh=[(0, 8, ['Bb2', 'F3']), (8, 8, ['Bb2', 'F3'])], dyn=[(0, '<'), (8, '>')],
             anm=('♮ vor D4, A3, C4; F4 von Schritt 4 nach 8 gebunden; rh2 A3 C4 (Hals nach unten) Dauer '
                  'unsicher (Viertel oder Halbe); Akkord auf 4 mit A3 und Bb3 nebeneinander (unsicher)')),
    33: dict(rh=[(0, 8, ['F3', 'Bb3', 'D4', 'F4']), (8, 8, ['Gb3', 'Bb3', 'Db4', 'Gb4'])],
             lh=[(0, 8, ['Bb1', 'Bb2']), (8, 8, ['Fb1', 'Fb2'])], dyn=[(0, '<'), (8, '>')],
             anm=('♮ vor D4, ♭ vor Db4; lh ♭ vor Fb2 und Fb1; gestapelte hohle Köpfe, Zahl unsicher')),
    34: dict(rh=[(0, 4, ['Gb3', 'Cb4', 'Gb4']), (4, 4, ['Cb4', 'Gb4']), (8, 4, ['Cb5', 'Gb5']), (12, 4, [])],
             lh=[(0, 4, []), (4, 4, ['Eb3', 'Gb3']), (8, 4, ['Eb4', 'Gb4']), (12, 4, [])],
             lh2=[(0, 12, ['Eb1', 'Eb2']), (12, 4, [])], dyn=[(0, 'p')], ped=[(0, 'Ped.'), (12, '*')],
             anm=('alle drei Akkorde arpeggiert (Schritt 4 über beide Hände); lh Eb4 Gb4 im Bassschlüssel mit'
                  ' Hilfslinien; lh2 Halbe übergebunden in die Viertel')),
    35: dict(rh=[(0, 16, ['C4', 'Eb4', 'F4'])], lh=[(0, 16, ['F1', 'F2'])], dyn=[], anm='♮ vor C4'),
    36: dict(rh=[(0, 8, ['Bb3', 'D4', 'F4']), (8, 71, [])], lh=[(0, 8, ['Bb1', 'Bb2']), (8, 71, [])], dyn=[],
             anm=('Fermate auf dem Akkord und auf der Halben Pause (Kadenz der Posaune); ♮ vor D4')),
    37: dict(rh=[(0, 8, []), (8, 4, ['F3', 'Ab3', 'D4']), (12, 4, ['Ab3', 'D4', 'F4'])],
             lh=[(0, 4, []), (4, 12, ['Bb2'])], lh2=[(0, 28, ['Bb1'])], dyn=[(0, 'p'), (8, '<')], ped=[(0, 'Ped.')],
             anm='♮ vor D4; lh2 Bb1 Ganze übergebunden in Takt 38'),
    38: dict(rh=[(0, 8, ['C5']), (8, 4, ['Bb4']), (12, 4, [])], rh2=[(0, 12, ['D4', 'F4']), (12, 4, [])],
             lh=[(0, 12, ['Bb2', 'Ab3']), (12, 4, [])], lh2=[(12, 4, [])], dyn=[(0, '>')], ped=[(12, '*')],
             anm=('Akkord arpeggiert; C5 -> Bb4 gebunden (Vorhalt), D4 F4 und lh übergebunden; Fermaten auf '
                  'Schritt 8 und auf der Pause; ♮ vor C5 und D4; Doppelstrich, Vorzeichnung Es-Dur, 3/4')),
    39: dict(rh=[(0, 2, ['Eb4']), (2, 1, ['F4']), (3, 1, ['G4']), (4, 1, ['Ab4']), (5, 1, ['Bb4']), (6, 1, ['C5']),
              (7, 1, ['D5']), (8, 6, ['Eb5'])], rh2=[(0, 10, []), (10, 2, ['Eb4', 'Bb4'])],
             lh=[(0, 4, ['Eb2', 'Bb2', 'G3']), (4, 6, []), (10, 2, ['G2', 'G3'])], dyn=[(0, 'ff')],
             ped=[(0, 'Ped.'), (4, '*')],
             anm=('Allegro moderato (♩ = 104); lh erster Akkord arpeggiert; lh letztes Achtel staccato')),
    40: dict(rh=[(2, 2, ['D5']), (4, 2, ['F5']), (6, 4, ['Bb4']), (10, 2, ['Ab4'])],
             rh2=[(0, 4, ['F4', 'Ab4']), (4, 4, []), (8, 4, ['Bb3', 'F4'])],
             lh=[(0, 4, ['F2', 'F3']), (4, 4, []), (8, 4, ['D2', 'D3'])], dyn=[],
             anm='rh Bb4 mit Akzent; Es5 aus Takt 39 uebergebunden'),
    41: dict(rh=[(0, 4, ['Bb3', 'Eb4', 'G4']), (4, 2, ['C4', 'Eb4', 'Ab4']), (6, 2, ['Db4', 'G4', 'Bb4']),
              (8, 2, ['Eb4', 'Ab4', 'C5']), (10, 2, ['Eb4', 'Ab4', 'C5', 'Eb5'])],
             lh=[(0, 2, ['Eb2', 'Eb3']), (2, 2, ['Db2', 'Db3']), (4, 2, ['C2', 'C3']), (6, 2, ['Bb1', 'Bb2']),
              (8, 2, ['Ab1', 'Ab2']), (10, 2, ['F1', 'F2'])], dyn=[]),
    42: dict(rh=[(0, 4, ['Bb3', 'Eb4', 'F4', 'Bb4']), (4, 4, ['Bb3', 'D4', 'F4', 'Bb4']), (8, 4, [])],
             lh=[(0, 4, ['Bb1', 'Bb2']), (4, 4, ['Bb2', 'F3', 'Ab3']), (8, 4, [])], dyn=[],
             ped=[(0, 'Ped.'), (10, '*')]),
    43: dict(rh=[(0, 4, ['G3', 'Bb3', 'Eb4']), (4, 6, []), (10, 2, ['Bb3', 'Eb4'])],
             lh=[(0, 4, ['Eb2', 'Bb2', 'Eb3']), (4, 6, []), (10, 2, ['G2', 'G3'])], dyn=[],
             anm='letztes Achtel beider Haende staccato'),
    44: dict(rh=[(0, 4, ['Ab3', 'Bb3', 'Ab4']), (4, 4, []), (8, 4, ['Bb3', 'F4', 'Ab4'])],
             lh=[(0, 4, ['F2', 'F3']), (4, 4, []), (8, 4, ['D2', 'D3'])], dyn=[]),
    45: dict(rh=[(0, 4, ['Bb3', 'Eb4', 'G4']), (4, 4, ['Bb3', 'Eb4']), (8, 4, ['Ab3', 'C4', 'F4'])],
             lh=[(0, 4, ['Eb2', 'Eb3']), (4, 4, ['G1', 'G2']), (8, 4, ['Ab1', 'Ab2'])], dyn=[]),
    46: dict(rh=[(0, 4, ['G3', 'Bb3', 'Eb4']), (4, 4, ['F3', 'Bb3', 'D4']), (8, 4, [])],
             lh=[(0, 8, ['Bb1', 'Bb2']), (8, 4, ['Ab2'])], dyn=[(8, 'mf')],
             anm='rh Bogen ueber die zwei Akkorde; lh Ab2 Beginn des Bogens bis Takt 48'),
    47: dict(rh=[(0, 2, ['Bb3']), (2, 2, ['A3']), (4, 4, ['Bb3']), (8, 8, ['Ab3', 'Bb3'])],
             lh=[(0, 2, ['G2']), (2, 2, ['F#2']), (4, 4, ['G2']), (8, 4, ['D2'])], dyn=[],
             anm='rh Ab3+Bb3 in Takt 48 uebergebunden (♭ vor A als Rueckung nach A♮)'),
    48: dict(rh=[(4, 2, ['G3', 'Bb3']), (6, 2, ['Bb3']), (8, 2, ['Eb4']), (10, 2, ['F4'])],
             lh=[(0, 8, ['Eb2']), (8, 4, [])], dyn=[]),
    49: dict(rh=[(0, 2, ['D4']), (2, 2, ['C#4']), (4, 4, ['D4']), (8, 8, ['C4', 'D4'])],
             lh=[(0, 2, ['B2']), (2, 2, ['A#2']), (4, 4, ['B2']), (8, 4, ['F#2'])], dyn=[(0, 'cresc.')],
             anm='rh C4+D4 in Takt 50 uebergebunden (♮ vor C als Rueckung nach C#)'),
    50: dict(rh=[(4, 2, ['B3', 'D4']), (6, 2, ['D4']), (8, 2, ['G4']), (10, 2, ['F4'])],
             lh=[(0, 6, ['G2']), (6, 2, ['F3']), (8, 2, ['Eb3']), (10, 2, ['D3'])], dyn=[(6, 'f')],
             anm='rh Bogen von D4 bis Takt 52'),
    51: dict(rh=[(0, 2, ['Eb4']), (2, 2, ['D4']), (4, 2, ['C4']), (6, 2, ['Bb3']), (8, 2, ['A3']), (10, 2, ['C4'])],
             lh=[(0, 2, ['C3']), (2, 2, ['Bb2']), (4, 2, ['A2']), (6, 2, ['G2']), (8, 2, ['F2']), (10, 2, ['Eb2'])],
             dyn=[]),
    52: dict(rh=[(0, 4, ['Bb3']), (4, 2, []), (6, 2, ['D4']), (8, 2, ['F4', 'Ab4']), (10, 1, ['Eb4', 'G4']),
              (11, 1, ['D4', 'F4'])],
             lh=[(0, 2, ['D2']), (2, 2, ['D3']), (4, 6, ['G2']), (10, 1, ['A2']), (11, 1, ['B2'])], dyn=[],
             anm='rh Bogen D4 bis Takt 54; lh A♮2 und B♮2'),
    53: dict(rh=[(0, 4, ['C4', 'Eb4']), (4, 2, []), (6, 2, ['D4']), (8, 2, ['C4', 'Eb4']), (10, 2, ['A3', 'F4'])],
             lh=[(0, 2, ['C3']), (2, 2, ['D3']), (4, 2, ['Eb3']), (6, 2, ['B2']), (8, 2, ['C3']), (10, 2, ['F2'])],
             dyn=[], anm='rh A♮3, lh B♮2'),
    54: dict(rh=[(0, 4, ['C4', 'Eb4']), (4, 4, ['Bb3', 'D4']), (8, 4, [])],
             lh=[(0, 6, ['Bb2']), (6, 1, ['C3']), (7, 1, ['D3']), (8, 1, ['Eb3']), (9, 1, ['F3']), (10, 1, ['G3']),
              (11, 1, ['A3'])], dyn=[(0, '>'), (6, '<')],
             anm=('rh erster Akkord mit Akzent/Gabel >, Bogen zum zweiten; lh A♮3; Gabel < bis Taktende')),
    55: dict(rh=[(0, 4, ['D4', 'F4', 'Bb4']), (4, 6, []), (10, 2, ['F4'])],
             lh=[(0, 4, ['Bb3']), (4, 6, []), (10, 2, ['D3'])], dyn=[(0, 'f')],
             anm='letztes Achtel beider Haende staccato'),
    56: dict(rh=[(0, 4, ['Eb4', 'F4']), (4, 4, []), (8, 4, ['Eb4', 'F4', 'C5'])],
             lh=[(0, 4, ['C3']), (4, 4, []), (8, 4, ['A2'])], dyn=[], anm='lh A♮2'),
    57: dict(rh=[(0, 2, ['D4', 'F4', 'Bb4']), (2, 1, ['C5']), (3, 1, ['D5']), (4, 1, ['Eb5']), (5, 1, ['F5']),
              (6, 1, ['G5']), (7, 1, ['A5']), (8, 6, ['Bb5'])],
             lh=[(0, 4, ['Bb2']), (4, 6, []), (10, 2, ['G3', 'Bb3', 'E4'])], dyn=[(0, 'dim.')],
             anm=('rh A♮5; Bb5 in Takt 58 uebergebunden; lh letztes Achtel staccato, ♮ vor E4 (C7 ohne '
                  'Grundton)')),
    58: dict(rh=[(2, 2, ['A5']), (4, 2, ['C6']), (6, 4, ['F5']), (10, 2, ['Eb5'])],
             rh2=[(0, 8, []), (8, 4, ['F4', 'C5'])],
             lh=[(0, 4, ['F3', 'C4', 'F4']), (4, 4, []), (8, 4, ['A2', 'F3', 'C4'])], dyn=[(0, 'p')],
             anm='rh A♮5, F5 mit Akzent, Bogen F5-Eb5; lh A♮2, dritter Akkord arpeggiert'),
    59: dict(rh=[(0, 6, ['D5']), (6, 2, ['A4']), (8, 2, ['Bb4']), (10, 2, ['G4'])],
             rh2=[(0, 4, []), (4, 4, ['D4']), (8, 4, ['D4'])],
             lh=[(0, 4, []), (4, 4, ['F#3', 'A3', 'C4']), (8, 4, ['G3', 'Bb3'])], dyn=[(4, 'p')],
             anm='rh A♮4, Bogen ueber den Takt; lh A♮3, Boegen zum Akkord G3 Bb3'),
    60: dict(rh=[(0, 6, ['F5']), (6, 2, ['C5']), (8, 2, ['D5']), (10, 2, ['Bb4'])],
             rh2=[(0, 4, []), (4, 4, ['F4']), (8, 4, ['F4'])],
             lh=[(0, 4, []), (4, 4, ['A3', 'C4', 'Eb4']), (8, 4, ['Bb3', 'D4'])], dyn=[],
             anm='rh Bogen ueber den Takt; lh A♮3, Boegen zum Akkord Bb3 D4'),
    61: dict(rh=[(0, 4, []), (4, 2, ['C4', 'D4', 'A4']), (6, 2, []), (8, 2, ['Bb3', 'D4', 'G4']), (10, 2, [])],
             lh=[(0, 4, []), (4, 2, ['F#2', 'D3']), (6, 2, []), (8, 2, ['G2', 'D3']), (10, 2, [])], dyn=[],
             anm='rh A♮4'),
    62: dict(rh=[(0, 4, []), (4, 2, ['Eb4', 'F4', 'C5']), (6, 2, []), (8, 2, ['D4', 'F4', 'Bb4']), (10, 2, [])],
             lh=[(0, 4, []), (4, 2, ['A2', 'F3']), (6, 2, []), (8, 2, ['Bb2', 'F3']), (10, 2, [])], dyn=[],
             anm='lh A♮2'),
    63: dict(rh=[(0, 4, []), (4, 4, ['Cb4', 'Eb4', 'Gb4', 'Cb5']), (8, 4, ['Bb3', 'Eb4', 'Gb4', 'Bb4'])],
             lh=[(0, 4, []), (4, 4, ['Eb2']), (8, 4, ['Eb3'])], dyn=[(0, 'p'), (2, '<'), (10, '<|')],
             anm=('rh Bogen bis Takt 64; zweiter Akkord G ohne Vorzeichen gedruckt, nach dem Gb4 im ersten '
                  'Akkord Gb4; lh Bogen Eb2 bis Takt 64')),
    64: dict(rh=[(0, 4, ['C4', 'Eb4', 'Gb4', 'Bb4']), (4, 2, ['A4']), (6, 2, ['Gb4']), (8, 2, ['F4']),
              (10, 2, ['A4'])], rh2=[(0, 4, []), (4, 4, ['C4', 'Eb4', 'Gb4']), (8, 4, [])],
             lh=[(0, 8, ['Eb2']), (8, 4, [])], dyn=[(0, '>'), (6, '>|'), (8, 'cresc.')],
             anm=('rh ♮ vor C4, ♭ vor G4, A♮4; Achtel-Lauf G ohne Vorzeichen gedruckt (Gb4 nach der Regel, G4'
                  ' moeglich); zweite Stimme mit eigener Viertelpause ueber dem System an Schritt 8')),
    65: dict(rh=[(0, 8, ['Eb4', 'Gb4']), (8, 4, ['Db4', 'Eb4', 'Gb4', 'Bb4'])],
             lh=[(0, 4, []), (4, 4, ['Eb2']), (8, 4, ['Eb3'])], dyn=[(4, '<'), (12, '<|')],
             anm='Bogen vom Gb4 der Halben zum Akkord'),
    66: dict(rh=[(0, 4, ['C4', 'Eb4', 'Gb4', 'Bb4']), (4, 8, ['C4', 'Eb4', 'A4'])],
             rh2=[(0, 4, []), (4, 4, ['Gb4']), (8, 4, ['F4'])], lh=[(0, 8, ['Eb2']), (8, 4, ['Eb3'])],
             dyn=[(0, 'sfz'), (4, '>'), (12, '>|')],
             anm=('vor C4 des ersten Akkords ein (Warn-)Auflösungszeichen; Gb4 der Mittelstimme gilt aus dem '
                  'b davor')),
    67: dict(rh=[(0, 4, ['F4']), (4, 4, ['Eb4']), (8, 4, ['D4'])],
             lh=[(0, 4, ['D3']), (4, 4, ['C3']), (8, 4, ['Bb2'])], dyn=[(0, 'p')],
             anm='vor D3 ein Auflösungszeichen (Warnung)'),
    68: dict(rh=[(0, 4, ['C4']), (4, 8, ['Eb4'])], rh2=[(0, 4, []), (4, 4, ['Bb3']), (8, 4, ['A3'])],
             lh=[(0, 4, ['A2']), (4, 4, ['G2']), (8, 4, ['F2'])], dyn=[]),
    69: dict(rh=[(0, 4, ['Bb3', 'D4']), (4, 4, ['A3']), (8, 4, ['Bb3'])],
             lh=[(0, 4, ['Bb2']), (4, 4, ['Eb3']), (8, 4, ['D3'])], dyn=[]),
    70: dict(rh=[(0, 4, ['G5']), (4, 6, ['A4']), (10, 2, ['Bb4'])], rh2=[(0, 4, []), (4, 4, ['F4']), (8, 4, ['F4'])],
             lh=[(0, 4, []), (4, 4, ['Eb3', 'C4']), (8, 4, ['D3', 'Bb3'])], dyn=[(0, 'mf')],
             anm='Akzent auf A4; Bogen G5 bis Bb4 (Nachahmung der Posaune Takt 71)'),
    71: dict(rh=[(0, 4, []), (4, 4, ['A3', 'C4', 'G4']), (8, 4, ['Bb3', 'D4', 'F4'])],
             lh=[(0, 4, []), (4, 4, ['Eb2', 'Eb3']), (8, 4, ['D2', 'D3'])], dyn=[]),
    72: dict(rh=[(0, 12, ['Bb3', 'E4', 'Bb4'])], lh=[(0, 12, ['C2', 'C3'])], dyn=[]),
    73: dict(rh=[(0, 4, ['F4', 'A4']), (4, 8, ['Eb4', 'F4'])], rh2=[(0, 4, ['A3']), (4, 4, ['Bb3']), (8, 4, ['C4'])],
             lh=[(0, 4, ['F2']), (4, 4, ['G2']), (8, 4, ['A2'])], dyn=[],
             anm='b vor Eb4 (Rueckung nach E4 in Takt 72)'),
    74: dict(rh=[(0, 4, ['Bb3', 'D4', 'F4']), (4, 4, []), (8, 4, ['Bb3'])],
             lh=[(0, 4, ['D3']), (4, 4, ['C3']), (8, 4, ['Bb2'])], dyn=[]),
    75: dict(rh=[(0, 8, ['F4']), (8, 4, ['Eb4'])], rh2=[(0, 4, ['C4']), (4, 4, ['Bb3']), (8, 4, ['A3', 'C4'])],
             lh=[(0, 4, ['A2']), (4, 4, ['G2']), (8, 4, ['F2'])], dyn=[(0, '<'), (12, '<|')]),
    76: dict(rh=[(0, 4, ['C4', 'D4']), (4, 4, ['Bb3', 'E4']), (8, 4, ['A3', 'C4', 'F#4'])],
             lh=[(0, 4, ['F#2']), (4, 4, ['G2']), (8, 4, ['A2'])], dyn=[(0, '>'), (8, '>|')]),
    77: dict(rh=[(0, 4, ['G3', 'D4', 'G4']), (4, 4, []), (8, 4, [])], lh=[(0, 4, ['Bb2']), (4, 4, []), (8, 4, [])],
             dyn=[]),
    78: dict(rh=[(0, 4, ['C4', 'Eb4', 'G4']), (4, 4, []), (8, 4, [])], lh=[(0, 4, ['C3']), (4, 4, []), (8, 4, [])],
             dyn=[]),
    79: dict(rh=[(0, 4, []), (4, 4, ['A3', 'F4']), (8, 4, ['Bb3', 'F4', 'Gb4'])],
             lh=[(0, 4, []), (4, 4, ['Eb2']), (8, 4, ['D2'])], dyn=[(4, '>')]),
    80: dict(rh=[(0, 4, ['B3', 'F4', 'G4']), (4, 4, ['C4', 'Eb4', 'Ab4']), (8, 4, ['Eb4', 'A4'])],
             lh=[(0, 4, ['Db2']), (4, 4, ['C2']), (8, 4, ['Cb2', 'F2'])], dyn=[(10, '>|')],
             anm=('Schlussakkord lh Cb2+F2 unter Eb4+A4: uebermaessiger Sextakkord nach Bb')),
    81: dict(rh=[(0, 8, ['Bb4']), (8, 4, ['A4'])], rh2=[(0, 12, ['Bb3', 'D4', 'F4'])],
             lh=[(0, 4/3, ['Bb1']), (4/3, 4/3, ['F2']), (8/3, 4/3, ['Bb1']), (4, 4/3, ['F2']), (16/3, 4/3, ['Bb1']),
              (20/3, 4/3, ['F2']), (8, 4/3, ['Bb1']), (28/3, 4/3, ['F2']), (32/3, 4/3, ['Bb1'])], dyn=[(0, 'pp')],
             ped=[(0, 'Ped.')], anm='Con calma; lh Triolenachtel; Pedal ohne Aufhebung auf dieser Seite'),
    82: dict(rh=[(0, 4, ['Bb3', 'Eb4', 'G4']), (4, 2, ['C4', 'Eb4', 'A4']), (6, 2, ['Bb3', 'Eb4', 'C5']),
              (8, 4, ['A3', 'Eb4', 'F4'])],
             lh=[(0, 4/3, ['F2']), (4/3, 4/3, ['Bb1']), (8/3, 4/3, ['F2']), (4, 4/3, ['Bb1']), (16/3, 4/3, ['F2']),
              (20/3, 4/3, ['Bb1']), (8, 4/3, ['F2']), (28/3, 4/3, ['Bb1']), (32/3, 4/3, ['F2'])], dyn=[]),
    83: dict(rh=[(0, 12, ['Bb3', 'D4', 'F4'])],
             lh=[(0, 4/3, ['Bb1']), (4/3, 4/3, ['F2']), (8/3, 4/3, ['Bb1']), (4, 4/3, ['F2']), (16/3, 4/3, ['Bb1']),
              (20/3, 4/3, ['F2']), (8, 4/3, ['Bb1']), (28/3, 4/3, ['F2']), (32/3, 4/3, ['Bb1'])], dyn=[]),
    84: dict(rh=[(0, 8, ['Eb4']), (8, 4, ['Eb4', 'F4'])],
             rh2=[(0, 4, ['Bb3']), (4, 2, ['C4']), (6, 2, ['Bb3']), (8, 4, ['A3'])],
             lh=[(0, 4/3, ['F2']), (4/3, 4/3, ['Bb1']), (8/3, 4/3, ['F2']), (4, 4/3, ['Bb1']), (16/3, 4/3, ['F2']),
              (20/3, 4/3, ['Bb1']), (8, 4/3, ['F2']), (28/3, 4/3, ['Bb1']), (32/3, 4/3, ['F2'])],
             dyn=[(4, '<'), (12, '<|')]),
    85: dict(rh=[(0, 8, ['Gb4']), (8, 4, ['F4'])], rh2=[(0, 12, ['Gb3', 'Bb3', 'Db4'])],
             lh=[(0, 4/3, ['Gb1']), (4/3, 4/3, ['Db2']), (8/3, 4/3, ['Gb1']), (4, 4/3, ['Db2']),
              (16/3, 4/3, ['Gb1']), (20/3, 4/3, ['Db2']), (8, 4/3, ['Gb1']), (28/3, 4/3, ['Db2']),
              (32/3, 4/3, ['Gb1'])], dyn=[(0, 'pp')], anm='Subito (pp Subito)'),
    86: dict(rh=[(0, 4, ['Gb3', 'Cb4', 'Eb4']), (4, 2, ['Ab3', 'Cb4', 'F4']), (6, 2, ['Gb3', 'Cb4', 'Eb4', 'Ab4']),
              (8, 4, ['F3', 'Cb4', 'Db4'])],
             lh=[(0, 4/3, ['Db2']), (4/3, 4/3, ['Gb1']), (8/3, 4/3, ['Db2']), (4, 4/3, ['Gb1']),
              (16/3, 4/3, ['Db2']), (20/3, 4/3, ['Gb1']), (8, 4/3, ['Db2']), (28/3, 4/3, ['Gb1']),
              (32/3, 4/3, ['Db2'])], dyn=[],
             anm=('erster Akkord tiefster Ton Gb3 (Kopf knapp, F3 moeglich, eine Hilfslinie zu wenig dafuer)')),
    87: dict(rh=[(0, 12, ['Gb3', 'Bb3', 'Db4'])],
             lh=[(0, 4/3, ['Gb1']), (4/3, 4/3, ['Db2']), (8/3, 4/3, ['Gb1']), (4, 4/3, ['Db2']),
              (16/3, 4/3, ['Gb1']), (20/3, 4/3, ['Db2']), (8, 4/3, ['Gb1']), (28/3, 4/3, ['Db2']),
              (32/3, 4/3, ['Gb1'])], dyn=[]),
    88: dict(rh=[(0, 8, ['Cb4']), (8, 4, ['Cb4', 'Db4'])],
             rh2=[(0, 4, ['Gb3']), (4, 2, ['Ab3']), (6, 2, ['Gb3']), (8, 4, ['F3'])],
             lh=[(0, 4/3, ['Db2']), (4/3, 4/3, ['Gb1']), (8/3, 4/3, ['Db2']), (4, 4/3, ['Gb1']),
              (16/3, 4/3, ['Db2']), (20/3, 4/3, ['Gb1']), (8, 4/3, ['Db2']), (28/3, 4/3, ['Gb1']),
              (32/3, 4/3, ['Db2'])], dyn=[]),
    89: dict(rh=[(0, 2, ['A3', 'D4']), (2, 1, ['E4']), (3, 1, ['F#4']), (4, 1, ['G4']), (5, 1, ['A4']),
              (6, 1, ['B4']), (7, 1, ['C#5']), (8, 6, ['D5'])], rh2=[(0, 10, []), (10, 2, ['D4', 'A4'])],
             lh=[(0, 4, ['F#1', 'F#2']), (4, 6, []), (10, 2, ['F#2', 'F#3'])], dyn=[(0, 'f')],
             anm=('Con fuoco. D5 uebergebunden in Takt 90. Achtel bei 10 (rh2, lh) staccato. D4 im ersten '
                  'Akkord mit Hinweis-Auflösungszeichen, G4 ebenso.')),
    90: dict(rh=[(2, 2, ['C#5']), (4, 2, ['E5']), (6, 4, ['A4']), (10, 2, ['G4'])],
             rh2=[(0, 4, ['E4', 'G4']), (4, 4, []), (8, 4, ['E4'])],
             lh=[(0, 4, ['E2', 'E3']), (4, 4, []), (8, 4, ['C#3', 'A3'])], dyn=[], anm='Akzent auf A4; Bogen A4-G4.'),
    91: dict(rh=[(0, 4, ['D4', 'F#4']), (4, 6, []), (10, 2, ['A3', 'D4', 'A4'])],
             lh=[(0, 4, ['D3', 'A3']), (4, 6, []), (10, 2, ['F#2', 'F#3'])], dyn=[], anm='Achtel bei 10 staccato.'),
    92: dict(rh=[(0, 4, ['A3', 'G4']), (4, 4, []), (8, 4, ['G3', 'A4'])],
             lh=[(0, 4, ['E2']), (4, 4, []), (8, 4, ['C#2', 'C#3'])], lh2=[(0, 2, ['E3']), (2, 10, [])],
             dyn=[(8, 'sfz')],
             anm=('E3 mit Faehnchen (Achtel), E2 eigener Hals (Viertel); keine Achtelpause gedruckt.')),
    93: dict(rh=[(0, 4, ['A3', 'D4']), (4, 4, []), (8, 4, ['A3', 'D4'])],
             lh=[(0, 2, ['D2', 'D3']), (2, 2, ['F#2', 'F#3']), (4, 2, ['A2', 'A3']), (6, 4, ['D2', 'D3']),
              (10, 2, ['C2', 'C3'])], dyn=[(0, 'sfz'), (8, 'sfz')], anm='lh Akzent (>) und Bogen D-C im Bass.'),
    94: dict(rh=[(0, 4, ['G3', 'D4', 'G4']), (4, 4, []), (8, 4, ['D4', 'G4'])],
             lh=[(0, 2, ['C2', 'C3']), (2, 2, ['B1', 'B2']), (4, 4, []), (8, 4, ['B1', 'B2'])],
             dyn=[(0, 'sfz'), (8, 'sfz')], anm='Bogen C2-B1.'),
    95: dict(rh=[(0, 4, ['G4']), (4, 8, [])],
             rh2=[(0, 2, ['C4']), (2, 2, ['E4']), (4, 2, ['G4']), (6, 4, ['C4']), (10, 2, ['Bb3'])],
             lh=[(0, 4, ['C2', 'C3']), (4, 4, []), (8, 4, ['E2', 'C3', 'G3'])], dyn=[(0, 'sfz'), (4, '>')],
             anm='lh Akkord bei 8 arpeggiert. Bb3 ohne Vorzeichen (Vorzeichnung).'),
    96: dict(rh=[(0, 8, ['F4']), (8, 4, ['E4'])], rh2=[(0, 12, ['A3', 'C4'])],
             lh=[(0, 4/3, ['F2']), (4/3, 4/3, ['C3']), (8/3, 4/3, ['F2']), (4, 4/3, ['C3']), (16/3, 4/3, ['F2']),
              (20/3, 4/3, ['C3']), (8, 4/3, ['F2']), (28/3, 4/3, ['C3']), (32/3, 4/3, ['F2'])], dyn=[],
             ped=[(0, 'Ped.')], anm='Marcato.'),
    97: dict(rh=[(0, 4, ['D4']), (4, 2, ['E4']), (6, 2, ['G4']), (8, 4, ['C4'])], rh2=[(0, 12, ['Bb3'])],
             lh=[(0, 4/3, ['C3']), (4/3, 4/3, ['F2']), (8/3, 4/3, ['C3']), (4, 4/3, ['F2']), (16/3, 4/3, ['C3']),
              (20/3, 4/3, ['F2']), (8, 4/3, ['C3']), (28/3, 4/3, ['F2']), (32/3, 4/3, ['C3'])], dyn=[]),
    98: dict(rh=[(0, 8, ['C5', 'F5']), (8, 4, ['A4', 'E5'])], rh2=[(0, 12, ['F4'])],
             lh=[(0, 4/3, ['F2']), (4/3, 4/3, ['C3']), (8/3, 4/3, ['F2']), (4, 4/3, ['C3']), (16/3, 4/3, ['F2']),
              (20/3, 4/3, ['C3']), (8, 4/3, ['F2']), (28/3, 4/3, ['C3']), (32/3, 4/3, ['F2'])], dyn=[]),
    99: dict(rh=[(0, 4, ['D5']), (4, 2, ['E5']), (6, 2, ['G5']), (8, 8, ['C5'])],
             rh2=[(0, 4, ['F4', 'Bb4']), (4, 4, ['G4', 'Bb4']), (8, 4, ['E4', 'G4'])],
             lh=[(0, 4/3, ['C3']), (4/3, 4/3, ['F2']), (8/3, 4/3, ['C3']), (4, 4/3, ['F2']), (16/3, 4/3, ['C3']),
              (20/3, 4/3, ['F2']), (8, 4/3, ['Bb2']), (28/3, 4/3, ['C3']), (32/3, 4/3, ['Bb2'])], dyn=[],
             anm='C5 uebergebunden in Takt 100.'),
    100: dict(rh=[(4, 4, ['C4']), (8, 8, ['Bb3'])], rh2=[(0, 4, ['F4']), (4, 8, [])],
              lh=[(0, 8, ['A2']), (8, 4, ['E2'])], dyn=[(4, 'p'), (8, '>')],
              anm='Bb3 uebergebunden in Takt 101; Bogen C4-Bb3.'),
    101: dict(rh=[(4, 4, ['A3']), (8, 4, [])], lh=[(0, 6, ['C3']), (6, 2, ['C#3']), (8, 2, ['D3']), (10, 2, ['D#3'])],
              lh2=[(0, 12, ['F2'])], dyn=[(8, 'cresc.')], anm='Bogen Bb3-A3.'),
    102: dict(rh=[(0, 8, ['A4']), (8, 4, ['G#4'])], rh2=[(0, 8, ['C#4']), (8, 4, ['D4'])],
              lh=[(0, 4, ['D#3']), (4, 4, ['E3']), (8, 4, ['F3'])], lh2=[(0, 12, ['E2'])], dyn=[(0, '>')],
              anm='lh: > ueber D#3 (Akzent/Gabel); Bogen D#3-F3. F3 ohne Vorzeichen.'),
    103: dict(rh=[(0, 4, ['D4', 'G#4']), (4, 4, ['C#4', 'A4']), (8, 4, [])],
              lh=[(0, 6, ['E3']), (6, 2, ['F3']), (8, 2, ['F#3']), (10, 2, ['G3'])], lh2=[(0, 8, ['A2']), (8, 4, [])],
              dyn=[],
              anm=('Akzent auf dem ersten Akkord rh. G3 im oberen System notiert (Hilfslinien), mit Hinweis-'
                   'Auflösungszeichen; gehoert zur Linie der linken Hand E3-F3-F#3-G3 (Bogen).')),
    104: dict(rh=[(0, 12, ['Ab3', 'Db4', 'F4'])],
              lh=[(0, 4/3, ['Ab1']), (4/3, 4/3, ['Ab2']), (8/3, 4/3, ['Ab1']), (4, 4/3, ['Ab2']),
               (16/3, 4/3, ['Ab1']), (20/3, 4/3, ['Ab2']), (8, 4/3, ['Ab1']), (28/3, 4/3, ['Ab2']),
               (32/3, 4/3, ['Ab1'])], dyn=[(0, 'pp')], ped=[(0, 'Ped.')], anm='Calmato.'),
    105: dict(rh=[(0, 12, ['Gb4'])], rh2=[(0, 4, ['Bb3', 'Db4']), (4, 8, ['Ab3', 'C4'])],
              lh=[(0, 4/3, ['Ab2']), (4/3, 4/3, ['Ab1']), (8/3, 4/3, ['Ab2']), (4, 4/3, ['Ab1']),
               (16/3, 4/3, ['Ab2']), (20/3, 4/3, ['Ab1']), (8, 4/3, ['Ab2']), (28/3, 4/3, ['Ab1']),
               (32/3, 4/3, ['Ab2'])], dyn=[]),
    106: dict(rh=[(0, 8, ['Db5']), (8, 4, ['C5'])], rh2=[(0, 12, ['Db4', 'F4', 'Ab4'])],
              lh=[(0, 4/3, ['Ab1']), (4/3, 4/3, ['Ab2']), (8/3, 4/3, ['Ab1']), (4, 4/3, ['Ab2']),
               (16/3, 4/3, ['Ab1']), (20/3, 4/3, ['Ab2']), (8, 4/3, ['Ab1']), (28/3, 4/3, ['Ab2']),
               (32/3, 4/3, ['Ab1'])], dyn=[(0, 'p')], anm='Bogen ueber Takt 106-107.'),
    107: dict(rh=[(0, 4, ['Db4', 'Gb4', 'Bb4']), (4, 2, ['Eb4', 'Gb4', 'C5']), (6, 2, ['Db4', 'Gb4', 'Eb5']),
               (8, 4, ['C4', 'Gb4', 'Ab4'])],
              lh=[(0, 4/3, ['Ab2']), (4/3, 4/3, ['Ab1']), (8/3, 4/3, ['Ab2']), (4, 4/3, ['Ab1']),
               (16/3, 4/3, ['Ab2']), (20/3, 4/3, ['Ab1']), (8, 4/3, ['Ab2']), (28/3, 4/3, ['Ab1']),
               (32/3, 4/3, ['Ab2'])], dyn=[],
              anm=('b vor G4 und D4 im ersten Akkord gelten im Takt weiter (Gb4, Db4 in den folgenden '
                   'Akkorden).')),
    108: dict(rh=[(0, 4, ['Fb4', 'Cb5']), (4, 4, ['Fb4']), (8, 2, ['Bbb3', 'Fb4', 'Gb4']),
               (10, 2, ['Ab3', 'Fb4', 'Ab4'])], rh2=[(0, 8, ['Cb4']), (8, 4, [])],
              lh=[(0, 4/3, ['Ab1']), (4/3, 4/3, ['Ab2']), (8/3, 4/3, ['Ab1']), (4, 4/3, ['Ab2']),
               (16/3, 4/3, ['Ab1']), (20/3, 4/3, ['Ab2']), (8, 4/3, ['Ab1']), (28/3, 4/3, ['Ab2']),
               (32/3, 4/3, ['Ab1'])], dyn=[(0, 'cresc.'), (8, 'Rall.')], anm='Rall. (Tempo).'),
    109: dict(rh=[(0, 8, ['Gb3', 'C4', 'Eb4', 'Bbb4']), (8, 4, ['Gb3', 'C4', 'Eb4', 'Ab4'])],
              lh=[(0, 4/3, ['Ab2']), (4/3, 4/3, ['Ab1']), (8/3, 4/3, ['Ab2']), (4, 4/3, ['Ab1']),
               (16/3, 4/3, ['Ab2']), (20/3, 4/3, ['Ab1']), (8, 4, ['Ab1', 'Ab2'])], dyn=[(0, 'dim.'), (8, 'pp')],
              ped=[(0, 'Ped.'), (12, '*')],
              anm=('Beide Akkorde rh arpeggiert; Fermate auf dem letzten Akkord (rh und lh). Ab1 der letzten '
                   'Triole an das Ab1 der Viertel gebunden. Danach Doppelstrich, C (Andante sostenuto).')),
    110: dict(rh=[(0, 8, ['F3', 'Ab3', 'Db4', 'F4']), (8, 8, ['Bbb3', 'C4'])],
              lh=[(0, 8, ['Db2', 'Ab2']), (8, 8, ['Gb2'])], dyn=[(0, 'p')], anm='And.te sost.to'),
    111: dict(rh=[(0, 6, ['Ab4']), (6, 2, ['Gb4']), (8, 4, ['F4']), (12, 4, ['Eb4'])], rh2=[(0, 16, ['Ab3'])],
              lh=[(0, 6, ['F2']), (6, 2, ['Eb2']), (8, 4, ['Db2']), (12, 4, ['C2'])], dyn=[]),
    112: dict(rh=[(0, 8, ['Bb3', 'Db4', 'Gb4']), (8, 8, ['G3', 'Bbb3', 'Db4', 'Gb4'])],
              lh=[(0, 8, ['Bb1', 'Bb2']), (8, 8, ['Eb1', 'Eb2'])], dyn=[],
              anm=('2. Akkord rh: G3 ohne Vorzeichen gedruckt (Gb nur vor G4) - Harmonie spraeche fuer Gb3, '
                   'unsicher')),
    113: dict(rh=[(0, 8, ['Gb3', 'Db4', 'Gb4']), (8, 8, ['Gb3', 'Ab3', 'C4', 'Gb4'])],
              rh2=[(0, 4, ['Bb3']), (4, 4, ['Ab3']), (8, 8, [])], lh=[(0, 8, ['Ab1', 'Ab2']), (8, 8, ['Eb2', 'Eb3'])],
              dyn=[(4, 'cresc.')],
              anm=('Bb3 mit Auflösung ♮♭ nach Bbb in 112; am Taktende Vorzeichnung aufgehoben (C-Dur)')),
    114: dict(rh=[(0, 8, ['E3', 'G#3', 'C#4', 'E4']), (8, 8, ['E3', 'G#3', 'D4', 'E4'])],
              lh=[(0, 8, ['C#2', 'G#2', 'C#3']), (8, 8, ['B1', 'E2', 'B2'])], dyn=[(4, 'cresc.')],
              anm='ohne Vorzeichnung'),
    115: dict(rh=[(0, 1/2, ['C#4', 'E4', 'A4']), (1/2, 1/2, ['C#5']), (1, 1/2, ['C#4', 'E4', 'A4']),
               (3/2, 1/2, ['C#5']), (2, 1/2, ['C#4', 'E4', 'A4']), (5/2, 1/2, ['C#5']),
               (3, 1/2, ['C#4', 'E4', 'A4']), (7/2, 1/2, ['C#5']), (4, 1/2, ['C#4', 'E4', 'A4']),
               (9/2, 1/2, ['C#5']), (5, 1/2, ['C#4', 'E4', 'A4']), (11/2, 1/2, ['C#5']),
               (6, 1/2, ['C#4', 'E4', 'A4']), (13/2, 1/2, ['C#5']), (7, 1/2, ['C#4', 'E4', 'A4']),
               (15/2, 1/2, ['C#5']), (8, 1/2, ['C#4', 'E4', 'A4']), (17/2, 1/2, ['C#5']),
               (9, 1/2, ['C#4', 'E4', 'A4']), (19/2, 1/2, ['C#5']), (10, 1/2, ['C#4', 'E4', 'A4']),
               (21/2, 1/2, ['C#5']), (11, 1/2, ['C#4', 'E4', 'A4']), (23/2, 1/2, ['C#5']),
               (12, 1/2, ['C#4', 'E4', 'A4']), (25/2, 1/2, ['C#5']), (13, 1/2, ['C#4', 'E4', 'A4']),
               (27/2, 1/2, ['C#5']), (14, 1/2, ['C#4', 'E4', 'A4']), (29/2, 1/2, ['C#5']),
               (15, 1/2, ['C#4', 'E4', 'A4']), (31/2, 1/2, ['C#5'])],
              lh=[(0, 1/2, ['A1', 'E2']), (1/2, 1/2, ['A2']), (1, 1/2, ['A1', 'E2']), (3/2, 1/2, ['A2']),
               (2, 1/2, ['A1', 'E2']), (5/2, 1/2, ['A2']), (3, 1/2, ['A1', 'E2']), (7/2, 1/2, ['A2']),
               (4, 1/2, ['A1', 'E2']), (9/2, 1/2, ['A2']), (5, 1/2, ['A1', 'E2']), (11/2, 1/2, ['A2']),
               (6, 1/2, ['A1', 'E2']), (13/2, 1/2, ['A2']), (7, 1/2, ['A1', 'E2']), (15/2, 1/2, ['A2']),
               (8, 1/2, ['A1', 'E2']), (17/2, 1/2, ['A2']), (9, 1/2, ['A1', 'E2']), (19/2, 1/2, ['A2']),
               (10, 1/2, ['A1', 'E2']), (21/2, 1/2, ['A2']), (11, 1/2, ['A1', 'E2']), (23/2, 1/2, ['A2']),
               (12, 1/2, ['A1', 'E2']), (25/2, 1/2, ['A2']), (13, 1/2, ['A1', 'E2']), (27/2, 1/2, ['A2']),
               (14, 1/2, ['A1', 'E2']), (29/2, 1/2, ['A2']), (15, 1/2, ['A1', 'E2']), (31/2, 1/2, ['A2'])],
              dyn=[(0, 'ff')], ped=[(0, 'Ped.')],
              anm=('Tremolo (3 Balken) ganze Noten: rh A-Dur-Akkord <-> C#5, lh A1 E2 <-> A2, in 32teln '
                   'ausgeschrieben')),
    116: dict(rh=[(0, 1/2, ['C#4', 'E4', 'A4']), (1/2, 1/2, ['C#5']), (1, 1/2, ['C#4', 'E4', 'A4']),
               (3/2, 1/2, ['C#5']), (2, 1/2, ['C#4', 'E4', 'A4']), (5/2, 1/2, ['C#5']),
               (3, 1/2, ['C#4', 'E4', 'A4']), (7/2, 1/2, ['C#5']), (4, 1/2, ['C#4', 'E4', 'A4']),
               (9/2, 1/2, ['C#5']), (5, 1/2, ['C#4', 'E4', 'A4']), (11/2, 1/2, ['C#5']),
               (6, 1/2, ['C#4', 'E4', 'A4']), (13/2, 1/2, ['C#5']), (7, 1/2, ['C#4', 'E4', 'A4']),
               (15/2, 1/2, ['C#5']), (8, 1/2, ['C#4', 'E4', 'A4']), (17/2, 1/2, ['C#5']),
               (9, 1/2, ['C#4', 'E4', 'A4']), (19/2, 1/2, ['C#5']), (10, 1/2, ['C#4', 'E4', 'A4']),
               (21/2, 1/2, ['C#5']), (11, 1/2, ['C#4', 'E4', 'A4']), (23/2, 1/2, ['C#5']),
               (12, 1/2, ['C#4', 'E4', 'A4']), (25/2, 1/2, ['C#5']), (13, 1/2, ['C#4', 'E4', 'A4']),
               (27/2, 1/2, ['C#5']), (14, 1/2, ['C#4', 'E4', 'A4']), (29/2, 1/2, ['C#5']),
               (15, 1/2, ['C#4', 'E4', 'A4']), (31/2, 1/2, ['C#5'])],
              lh=[(0, 4, ['A1', 'E2', 'A2']), (4, 4, []), (8, 4, ['A1', 'A2']), (12, 4, ['G#1', 'G#2'])], dyn=[],
              ped=[(4, '*')],
              anm=('rh Tremolo wie 115 (32tel ausgeschrieben); lh 3. und 4. Viertel mit Akzent; Ende des Takts'
                   ' Vorzeichnung wieder Es-Dur')),
    117: dict(rh=[(0, 8, ['Db4', 'Eb4', 'Bb4', 'Db5']), (8, 8, ['Cb4', 'F4', 'Cb5'])],
              rh2=[(0, 8, []), (8, 4, ['Ab4']), (12, 4, ['Gb4'])],
              lh=[(0, 1/2, ['G1']), (1/2, 1/2, ['G2']), (1, 1/2, ['G1']), (3/2, 1/2, ['G2']), (2, 1/2, ['G1']),
               (5/2, 1/2, ['G2']), (3, 1/2, ['G1']), (7/2, 1/2, ['G2']), (4, 1/2, ['G1']), (9/2, 1/2, ['G2']),
               (5, 1/2, ['G1']), (11/2, 1/2, ['G2']), (6, 1/2, ['G1']), (13/2, 1/2, ['G2']), (7, 1/2, ['G1']),
               (15/2, 1/2, ['G2']), (8, 1/2, ['Ab1']), (17/2, 1/2, ['Ab2']), (9, 1/2, ['Ab1']),
               (19/2, 1/2, ['Ab2']), (10, 1/2, ['Ab1']), (21/2, 1/2, ['Ab2']), (11, 1/2, ['Ab1']),
               (23/2, 1/2, ['Ab2']), (12, 1/2, ['Ab1']), (25/2, 1/2, ['Ab2']), (13, 1/2, ['Ab1']),
               (27/2, 1/2, ['Ab2']), (14, 1/2, ['Ab1']), (29/2, 1/2, ['Ab2']), (15, 1/2, ['Ab1']),
               (31/2, 1/2, ['Ab2'])], dyn=[(0, 'dim.')], ped=[(0, 'Ped.'), (8, '*'), (8, 'Ped.'), (16, '*')],
              anm=('lh Tremolo (3 Balken) halbe Noten G1<->G2 (♮ gedruckt), Ab1<->Ab2, in 32teln '
                   'ausgeschrieben; Vorzeichnung wieder 3 b')),
    118: dict(rh=[(0, 10, ['Cb5']), (10, 4, ['A4']), (14, 2, ['Bb4'])], rh2=[(0, 16, ['Ab3', 'D4', 'F4'])],
              lh=[(0, 16, ['Bb1', 'Bb2'])], dyn=[(0, 'p')], ped=[(0, 'Ped.')],
              anm=('rh Cb5 Halbe an Achtel gebunden; Unterstimme Ab3 D4 F4 ganze Note arpeggiert')),
    119: dict(rh=[(0, 16, ['Ab3', 'D4', 'F4', 'Bb4'])], lh=[(0, 16, ['Bb0', 'Bb2'])], dyn=[], ped=[(12, '*')],
              anm=('Fermate beide Hände, Arpeggio über beide Systeme; lh untere Note Bb1 mit 8a (bassa) -> Bb0')),
    120: dict(rh=[(0, 4, ['G3', 'Bb3', 'Eb4']), (4, 4, []), (8, 2, []), (10, 2, ['Bb3', 'Eb4'])],
              lh=[(0, 4, ['Eb2', 'Bb2', 'Eb3']), (4, 4, []), (8, 2, []), (10, 2, ['G2', 'G3'])], dyn=[(0, 'f')],
              anm='All.o mod.to; letztes Achtel staccato'),
    121: dict(rh=[(0, 4, ['Ab3', 'Bb3', 'Ab4']), (4, 2, []), (6, 4, ['Bb3', 'Bb4']), (10, 2, ['F4', 'Ab4'])],
              rh2=[(0, 6, []), (6, 2, ['D4']), (8, 2, ['Eb4']), (10, 2, ['Bb3'])],
              lh=[(0, 4, ['F2', 'Bb2', 'F3']), (4, 2, []), (6, 2, ['Bb1', 'Bb2']), (8, 2, ['C2', 'C3']),
               (10, 2, ['D2', 'D3'])], dyn=[]),
    122: dict(rh=[(0, 6, ['Bb3', 'Eb4', 'G4']), (6, 2, ['C4', 'Eb4', 'Ab4']), (8, 2, ['Bb3', 'Eb4', 'Bb4']),
               (10, 2, ['Ab3', 'C4', 'Eb4'])],
              lh=[(0, 2, ['Eb2', 'Eb3']), (2, 2, ['D2', 'D3']), (4, 2, ['Eb2', 'Eb3']), (6, 2, ['C2', 'C3']),
               (8, 2, ['G1', 'G2']), (10, 2, ['Ab1', 'Ab2'])], dyn=[]),
    123: dict(rh=[(0, 4, ['Eb4']), (4, 2, ['F3', 'Bb3', 'D4']), (6, 2, ['C4']), (8, 2, ['Bb3']),
               (10, 2, ['Ab3', 'Bb3', 'D4', 'Ab4'])], rh2=[(0, 2, ['G3', 'Bb3']), (2, 2, ['Gb3', 'C4']), (4, 8, [])],
              lh=[(0, 2, ['Bb1', 'Bb2']), (2, 2, ['A1', 'A2']), (4, 2, ['Bb1', 'Bb2']), (6, 2, ['Ab1', 'Ab2']),
               (8, 2, ['G1', 'G2']), (10, 2, ['F1', 'F2'])], dyn=[],
              anm='Bogen Eb4 -> Akkord auf Schlag 2; lh A1/A2 mit ♮'),
    124: dict(rh=[(0, 4, ['G3', 'Bb3', 'Eb4', 'G4']), (4, 4, ['G3', 'Bb3']), (8, 4, ['Ab3', 'Bb3'])],
              lh=[(0, 2, ['Eb1', 'Eb2']), (2, 2, ['Bb1', 'Bb2']), (4, 4, ['Eb2', 'Eb3']), (8, 4, ['D2', 'D3'])],
              dyn=[]),
    125: dict(rh=[(0, 4, ['Ab3', 'Bb3', 'D4', 'F#4']), (4, 4, ['G3', 'Bb3', 'Eb4', 'G4']),
               (8, 4, ['Bb3', 'Eb4', 'G4'])],
              lh=[(0, 6, ['Eb2', 'Eb3']), (6, 2, ['Bb1', 'Bb2']), (8, 2, ['Eb2', 'Eb3']), (10, 2, ['Db2', 'Db3'])],
              dyn=[], anm='Akzent auf 1. Akkord, Bogen Ab3 -> G3 (Vorhalt)'),
    126: dict(rh=[(0, 4, ['Ab3', 'Eb4', 'Ab4']), (4, 4, ['Eb4']), (8, 4, ['Db4', 'Eb4'])],
              lh=[(0, 2, ['C2', 'C3']), (2, 2, ['B1', 'B2']), (4, 4, ['C2', 'C3']), (8, 4, ['G1', 'G2'])], dyn=[],
              anm='lh B1/B2 mit ♮'),
    127: dict(rh=[(0, 4, ['Db4', 'Eb4', 'G4', 'B4']), (4, 4, ['C4', 'Eb4', 'Ab4', 'C5']), (8, 4, [])],
              lh=[(0, 8, ['Ab1', 'Ab2']), (8, 4, ['G1', 'G2'])], dyn=[],
              anm='Akzent auf 1. Akkord, Vorhalt gebunden (Boegen oben und unten)'),
    128: dict(rh=[(0, 6, ['A3', 'Eb4', 'F4', 'A4']), (6, 2, ['A4']), (8, 4, ['A4', 'Eb5', 'F5', 'A5'])],
              lh=[(0, 4, ['F1', 'F2']), (4, 6, ['F2', 'F3']), (10, 2, ['F1', 'F2'])], dyn=[(8, 'sfz')],
              anm='A mit ♮ (A3, A4, A5)'),
    129: dict(rh=[(0, 6, ['Ab3', 'D4', 'F4', 'Bb4']), (6, 2, ['Bb4']), (8, 4, ['Ab4', 'D5', 'F5', 'Bb5'])],
              lh=[(0, 4, ['Bb1', 'Bb2']), (4, 6, ['Bb2', 'Bb3']), (10, 2, ['Bb1', 'Bb2'])], dyn=[(8, 'sfz')]),
    130: dict(rh=[(0, 8, ['D4', 'F4', 'Ab4', 'C5', 'Eb5']), (8, 4, ['Eb4', 'G4', 'Bb4', 'D5'])],
              lh=[(0, 4/3, ['Eb2']), (4/3, 4/3, ['Bb2']), (8/3, 4/3, ['Eb2']), (4, 4/3, ['Bb2']),
               (16/3, 4/3, ['Eb2']), (20/3, 4/3, ['Bb2']), (8, 4/3, ['Eb2']), (28/3, 4/3, ['Bb2']),
               (32/3, 4/3, ['Eb2'])], dyn=[(0, 'ff')], ped=[(0, 'Ped.')],
              anm='Più mosso; Con fuoco; lh Triolenachtel'),
    131: dict(rh=[(0, 4, ['Eb4', 'Ab4', 'C5']), (4, 2, ['F4', 'Ab4', 'D5']), (6, 2, ['Eb4', 'F5']),
               (8, 4, ['D4', 'Ab4', 'Bb4'])],
              lh=[(0, 4/3, ['Bb2']), (4/3, 4/3, ['Eb2']), (8/3, 4/3, ['Bb2']), (4, 4/3, ['Eb2']),
               (16/3, 4/3, ['Bb2']), (20/3, 4/3, ['Eb2']), (8, 4/3, ['Bb2']), (28/3, 4/3, ['Eb2']),
               (32/3, 4/3, ['Bb2'])], dyn=[]),
    132: dict(rh=[(0, 8, ['Eb4', 'G4', 'Bb4']), (8, 4, ['Eb4', 'G4', 'B4'])],
              lh=[(0, 4/3, ['Eb2']), (4/3, 4/3, ['Bb2']), (8/3, 4/3, ['Eb2']), (4, 4/3, ['Bb2']),
               (16/3, 4/3, ['Eb2']), (20/3, 4/3, ['Bb2']), (8, 4/3, ['Eb2']), (28/3, 4/3, ['Bb2']),
               (32/3, 4/3, ['Eb2'])], dyn=[], anm='3. Viertel: B4 mit ♮ (Eb übermaessig)'),
    133: dict(rh=[(0, 4, ['Eb4', 'Ab4', 'C5']), (4, 4, ['Ab4', 'Bb4']), (8, 4, ['D4', 'Ab4', 'Bb4'])],
              rh2=[(0, 4, []), (4, 2, ['F4']), (6, 2, ['Eb4']), (8, 4, [])],
              lh=[(0, 4/3, ['Bb2']), (4/3, 4/3, ['Eb2']), (8/3, 4/3, ['Bb2']), (4, 4/3, ['Eb2']),
               (16/3, 4/3, ['Bb2']), (20/3, 4/3, ['Eb2']), (8, 4/3, ['Bb2']), (28/3, 4/3, ['Eb2']),
               (32/3, 4/3, ['Bb2'])], dyn=[]),
    134: dict(rh=[(0, 4, ['G4', 'Bb4', 'Eb5']), (4, 4, ['F4', 'Ab4', 'D5']), (8, 4, ['Eb4', 'Bb4', 'Db5'])],
              lh=[(0, 4, ['Eb2', 'Eb3']), (4, 4, ['F2', 'F3']), (8, 4, ['G2', 'G3'])], dyn=[]),
    135: dict(rh=[(0, 4, ['Eb4', 'Ab4', 'C5']), (4, 4, ['Eb4', 'Gb4', 'Cb5']), (8, 4, ['D4', 'F4', 'Bb4'])],
              lh=[(0, 4, ['Ab2', 'Ab3']), (4, 4, ['A2', 'A3']), (8, 4, ['Bb2', 'Bb3'])], dyn=[]),
    136: dict(rh=[(0, 8, ['Eb4', 'F4', 'A4']), (8, 4, [])],
              lh=[(0, 2, ['C3', 'C4']), (2, 2, ['B2', 'B3']), (4, 4, ['C3', 'C4']), (8, 4, [])], dyn=[]),
    137: dict(rh=[(0, 6, ['Eb4', 'A4', 'C5', 'Eb5']), (6, 2, ['F4', 'F5']), (8, 2, ['G4', 'G5']),
               (10, 2, ['A4', 'A5'])],
              lh=[(0, 2, ['F2', 'F3']), (2, 2, ['E2', 'E3']), (4, 4, ['F2', 'F3']), (8, 4, [])], dyn=[],
              anm=('A4 im letzten Achtel nach dem Auflösungszeichen am Taktanfang (A5 mit eigenem ♮)')),
    138: dict(rh=[(0, 12, ['Bb4', 'Eb5', 'G5', 'Bb5'])], lh=[(0, 12, ['Bb1', 'Bb2'])], dyn=[],
              anm='Quartsextakkord Es/B'),
    139: dict(rh=[(0, 12, ['Bb3', 'Eb4', 'G4', 'Bb4'])], lh=[(0, 12, ['Bb2'])], dyn=[], ped=[(11, '*')],
              anm='G4 nur aus den Punkten geschlossen (gestapelte hohle Köpfe)'),
    140: dict(rh=[(0, 4, ['F4', 'Ab4', 'Bb4', 'Eb5']), (4, 4, ['F4', 'Ab4', 'Bb4', 'D5']),
               (8, 4, ['Eb4', 'G4', 'Bb4', 'Db5'])],
              lh=[(0, 1/2, ['Bb1']), (1/2, 1/2, ['Bb2']), (1, 1/2, ['Bb1']), (3/2, 1/2, ['Bb2']), (2, 1/2, ['Bb1']),
               (5/2, 1/2, ['Bb2']), (3, 1/2, ['Bb1']), (7/2, 1/2, ['Bb2']), (4, 1/2, ['Bb1']), (9/2, 1/2, ['Bb2']),
               (5, 1/2, ['Bb1']), (11/2, 1/2, ['Bb2']), (6, 1/2, ['Bb1']), (13/2, 1/2, ['Bb2']), (7, 1/2, ['Bb1']),
               (15/2, 1/2, ['Bb2']), (8, 1/2, ['Bb1']), (17/2, 1/2, ['Bb2']), (9, 1/2, ['Bb1']),
               (19/2, 1/2, ['Bb2']), (10, 1/2, ['Bb1']), (21/2, 1/2, ['Bb2']), (11, 1/2, ['Bb1']),
               (23/2, 1/2, ['Bb2'])], dyn=[], ped=[(0, 'Ped.')],
              anm=('rh jeder Akkord Akzent; lh Tremolo B1-B2 (punktierte Halbe, drei Balken = '
                   'Zweiunddreissigstel)')),
    141: dict(rh=[(0, 8, ['C5']), (8, 4, ['F5'])],
              rh2=[(0, 4, ['E4', 'G4', 'Bb4']), (4, 4, ['F4', 'Ab4']), (8, 4, ['D4', 'Ab4', 'Bb4'])],
              lh=[(0, 1/2, ['Bb1']), (1/2, 1/2, ['Bb2']), (1, 1/2, ['Bb1']), (3/2, 1/2, ['Bb2']), (2, 1/2, ['Bb1']),
               (5/2, 1/2, ['Bb2']), (3, 1/2, ['Bb1']), (7/2, 1/2, ['Bb2']), (4, 1/2, ['Bb1']), (9/2, 1/2, ['Bb2']),
               (5, 1/2, ['Bb1']), (11/2, 1/2, ['Bb2']), (6, 1/2, ['Bb1']), (13/2, 1/2, ['Bb2']), (7, 1/2, ['Bb1']),
               (15/2, 1/2, ['Bb2']), (8, 1/2, ['Bb1']), (17/2, 1/2, ['Bb2']), (9, 1/2, ['Bb1']),
               (19/2, 1/2, ['Bb2']), (10, 1/2, ['Bb1']), (21/2, 1/2, ['Bb2']), (11, 1/2, ['Bb1']),
               (23/2, 1/2, ['Bb2'])], dyn=[], ped=[(11, '*')],
              anm=('rh C5 Halbe und F5 mit Akzent (Hals oben); dritter Akkord arpeggiert; lh Tremolo wie 140')),
    142: dict(rh=[(0, 8, ['Eb4', 'G4', 'Bb4', 'Eb5']), (8, 4, ['Eb4', 'G4', 'Bb4', 'D5'])],
              lh=[(0, 4/3, ['Eb2']), (4/3, 4/3, ['Bb2']), (8/3, 4/3, ['Eb2']), (4, 4/3, ['Bb2']),
               (16/3, 4/3, ['Eb2']), (20/3, 4/3, ['Bb2']), (8, 4/3, ['Eb2']), (28/3, 4/3, ['Bb2']),
               (32/3, 4/3, ['Eb2'])], dyn=[(0, 'ff')]),
    143: dict(rh=[(0, 4, ['Ab4', 'C5']), (4, 2, ['Ab4', 'D5']), (6, 2, ['F5']), (8, 4, ['Ab4', 'Bb4'])],
              rh2=[(0, 2, ['Eb4']), (2, 2, ['E4']), (4, 2, ['F4']), (6, 2, ['Eb4']), (8, 4, ['D4'])],
              lh=[(0, 4/3, ['Bb2']), (4/3, 4/3, ['Eb2']), (8/3, 4/3, ['Bb2']), (4, 4/3, ['Eb2']),
               (16/3, 4/3, ['Bb2']), (20/3, 4/3, ['Eb2']), (8, 4/3, ['F2']), (28/3, 4/3, ['Bb2']),
               (32/3, 4/3, ['F2'])], dyn=[],
              anm=('F4 im zweiten Achtel zur Unterstimme gezählt (gemeinsamer Kopf mit dem Akkord Ab4/D5)')),
    144: dict(rh=[(0, 8, ['Db4', 'Gb4', 'Bb4']), (8, 4, ['D4', 'Gb4', 'Bb4'])],
              lh=[(0, 4/3, ['Gb2']), (4/3, 4/3, ['Db3']), (8/3, 4/3, ['Gb2']), (4, 4/3, ['Db3']),
               (16/3, 4/3, ['Gb2']), (20/3, 4/3, ['Db3']), (8, 4/3, ['Gb2']), (28/3, 4/3, ['Db3']),
               (32/3, 4/3, ['Gb2'])], dyn=[], anm='dritter Akkord: ♮ vor D4, G4 bleibt Ges nach dem ♭ am Taktanfang'),
    145: dict(rh=[(0, 4, ['Eb4', 'Gb4', 'Cb5']), (4, 4, ['Cb5']), (8, 4, ['Db4', 'F4', 'Cb5'])],
              rh2=[(0, 4, []), (4, 2, ['F4', 'Ab4']), (6, 2, ['Eb4', 'Gb4']), (8, 4, [])],
              lh=[(0, 4/3, ['Db3']), (4/3, 4/3, ['Gb2']), (8/3, 4/3, ['Db3']), (4, 4/3, ['Gb2']),
               (16/3, 4/3, ['Db3']), (20/3, 4/3, ['Gb2']), (8, 4/3, ['Db3']), (28/3, 4/3, ['Gb2']),
               (32/3, 4/3, ['Db3'])], dyn=[], anm='C5 im zweiten und dritten Viertel bleibt Ces (♭ am Taktanfang)'),
    146: dict(rh=[(0, 4, ['Db4', 'Gb4', 'Bb4']), (4, 4, ['Db4', 'Cb5']), (8, 4, ['Db4', 'Gb4', 'Db5'])],
              lh=[(0, 4, ['Gb2']), (4, 4, ['Ab1', 'Ab2']), (8, 4, ['Bb1', 'Bb2'])], dyn=[]),
    147: dict(rh=[(0, 4, ['Eb4', 'Gb4', 'Cb5']), (4, 4, ['Gb4', 'Bbb4', 'Ebb5']), (8, 4, ['F4', 'Ab4', 'Db5'])],
              lh=[(0, 4, ['Cb2', 'Cb3']), (4, 4, ['C2', 'C3']), (8, 4, ['Db2', 'Db3'])], dyn=[],
              anm=('zweiter Akkord mit Doppel-b vor B4 und E5 (am Bild geprüft), wie Takt 135 eine Terz höher')),
    148: dict(rh=[(0, 2, ['F4', 'Ab4', 'Cb5']), (2, 2, ['Gb4', 'Bb4']), (4, 2, ['F4', 'Ab4']),
               (6, 2, ['Eb4', 'Gb4']), (8, 2, ['F4']), (10, 2, ['Eb4'])],
              rh2=[(0, 8, []), (8, 2, ['Cb4']), (10, 2, ['C4'])],
              lh=[(0, 2, ['D2', 'D3']), (2, 2, ['Eb2', 'Eb3']), (4, 2, ['F2', 'F3']), (6, 2, ['Gb2', 'Gb3']),
               (8, 2, ['Ab2', 'Ab3']), (10, 2, ['A2', 'Gb3'])], dyn=[],
              anm='lh D mit ♮, letztes Achtel A2 mit ♮ unter Ges3; rh2 Ces4 dann C4 mit ♮'),
    149: dict(rh=[(0, 2, ['Bb3', 'D4']), (2, 1, ['Bb3']), (3, 1, ['C4']), (4, 1, ['D4']), (5, 1, ['Eb4']),
               (6, 1, ['F4']), (7, 1, ['G4']), (8, 1, ['Ab4']), (9, 1, ['Bb4']), (10, 1, ['C5']), (11, 1, ['D5'])],
              lh=[(0, 4, ['Bb2', 'F3']), (4, 4, []), (8, 4, ['Ab2', 'Bb2', 'Ab3'])], dyn=[],
              anm='♮ vor D4 (Warnung); lh dritter Akkord staccato'),
    150: dict(rh=[(0, 2, ['Eb5']), (2, 1, ['F5']), (3, 1, ['G5']), (4, 1, ['Ab5']), (5, 1, ['Bb5']), (6, 1, ['C6']),
               (7, 1, ['D6']), (8, 1, ['Eb6']), (9, 1, ['F6']), (10, 1, ['G6']), (11, 1, ['A6'])],
              lh=[(0, 4, ['G2', 'Bb2', 'G3']), (4, 4, []), (8, 4, ['C2', 'C3'])], dyn=[],
              anm='A6 mit ♮; lh C2/C3 staccato'),
    151: dict(rh=[(0, 2, ['Eb6', 'G6', 'Bb6']), (2, 2, []), (4, 4, ['Eb4', 'G4', 'Bb4']), (8, 4, [])],
              lh=[(0, 2, ['Bb1', 'Bb2']), (2, 2, []), (4, 4, ['Bb2', 'Eb3', 'G3', 'Bb3']), (8, 4, [])],
              dyn=[(4, 'sfz')], ped=[(0, 'Ped.')]),
    152: dict(rh=[(0, 2, ['G3', 'Bb3']), (2, 2, ['F4']), (4, 2, ['G4']), (6, 2, ['Ab4']), (8, 2, ['Bb4']),
               (10, 1, []), (11, 1, ['Bb3'])],
              lh=[(0, 2, ['Bb1', 'Bb2']), (2, 2, ['F3']), (4, 2, ['G3']), (6, 2, ['Ab3']), (8, 2, ['Bb3']),
               (10, 2, [])], dyn=[(0, 'sfz')], ped=[(11, '*')], anm='Achtel F G As B in beiden Händen mit Akzenten'),
    153: dict(rh=[(0, 12, ['Ab3', 'Eb4', 'F4'])],
              lh=[(0, 1/2, ['Bb1']), (1/2, 1/2, ['Bb2']), (1, 1/2, ['Bb1']), (3/2, 1/2, ['Bb2']), (2, 1/2, ['Bb1']),
               (5/2, 1/2, ['Bb2']), (3, 1/2, ['Bb1']), (7/2, 1/2, ['Bb2']), (4, 1/2, ['Bb1']), (9/2, 1/2, ['Bb2']),
               (5, 1/2, ['Bb1']), (11/2, 1/2, ['Bb2']), (6, 1/2, ['Bb1']), (13/2, 1/2, ['Bb2']), (7, 1/2, ['Bb1']),
               (15/2, 1/2, ['Bb2']), (8, 1/2, ['Bb1']), (17/2, 1/2, ['Bb2']), (9, 1/2, ['Bb1']),
               (19/2, 1/2, ['Bb2']), (10, 1/2, ['Bb1']), (21/2, 1/2, ['Bb2']), (11, 1/2, ['Bb1']),
               (23/2, 1/2, ['Bb2'])], dyn=[(0, 'ff')], ped=[(0, 'Ped.'), (11, '*')],
              anm='lh Tremolo B1-B2 (Zweiunddreissigstel)'),
    154: dict(rh=[(0, 12, ['Ab3', 'Bb3', 'D4', 'F4'])],
              lh=[(0, 1/2, ['Bb1']), (1/2, 1/2, ['Bb2']), (1, 1/2, ['Bb1']), (3/2, 1/2, ['Bb2']), (2, 1/2, ['Bb1']),
               (5/2, 1/2, ['Bb2']), (3, 1/2, ['Bb1']), (7/2, 1/2, ['Bb2']), (4, 1/2, ['Bb1']), (9/2, 1/2, ['Bb2']),
               (5, 1/2, ['Bb1']), (11/2, 1/2, ['Bb2']), (6, 1/2, ['Bb1']), (13/2, 1/2, ['Bb2']), (7, 1/2, ['Bb1']),
               (15/2, 1/2, ['Bb2']), (8, 1/2, ['Bb1']), (17/2, 1/2, ['Bb2']), (9, 1/2, ['Bb1']),
               (19/2, 1/2, ['Bb2']), (10, 1/2, ['Bb1']), (21/2, 1/2, ['Bb2']), (11, 1/2, ['Bb1']),
               (23/2, 1/2, ['Bb2'])], dyn=[], ped=[(0, 'Ped.'), (11, '*')],
              anm='lh Tremolo B1-B2 (Zweiunddreissigstel)'),
    155: dict(rh=[(0, 2, ['G3', 'Bb3', 'Eb4']), (2, 1, ['F4']), (3, 1, ['G4']), (4, 1, ['Ab4']), (5, 1, ['Bb4']),
               (6, 1, ['C5']), (7, 1, ['D5']), (8, 2, ['Eb5']), (10, 2, ['Bb4'])],
              lh=[(0, 2, ['Eb2']), (2, 1, ['F3']), (3, 1, ['G3']), (4, 1, ['Ab3']), (5, 1, ['Bb3']), (6, 1, ['C4']),
               (7, 1, ['D4']), (8, 2, ['Eb4']), (10, 2, ['Bb3'])], dyn=[],
              anm='Bögen; die beiden letzten Achtel staccato'),
    156: dict(rh=[(0, 2, ['Eb5']), (2, 1, ['F5']), (3, 1, ['G5']), (4, 1, ['Ab5']), (5, 1, ['Bb5']), (6, 1, ['C6']),
               (7, 1, ['D6']), (8, 2, ['Eb6']), (10, 2, ['Bb4', 'Bb5'])],
              lh=[(0, 2, ['Eb4']), (2, 1, ['D4']), (3, 1, ['C4']), (4, 1, ['Bb3']), (5, 1, ['Ab3']), (6, 1, ['G3']),
               (7, 1, ['F3']), (8, 2, ['Eb3']), (10, 2, ['Bb2'])], dyn=[],
              anm='Bögen; die beiden letzten Achtel staccato, Gegenbewegung'),
    157: dict(rh=[(0, 8, ['Eb5', 'Eb6']), (8, 3, []), (11, 1, ['G4', 'Bb4', 'Eb5', 'G5'])],
              lh=[(0, 8, ['Eb2', 'Eb3']), (8, 3, []), (11, 1, ['Eb3', 'Bb3', 'Eb4'])], dyn=[]),
    158: dict(rh=[(0, 8, ['G4', 'Bb4', 'Eb5', 'G5']), (8, 3, []), (11, 1, ['G3', 'Bb3', 'Eb4'])],
              lh=[(0, 8, ['Eb3', 'Bb3', 'Eb4']), (8, 3, []), (11, 1, ['Eb2', 'Bb2', 'Eb3'])], dyn=[]),
    159: dict(rh=[(0, 12, ['G3', 'Bb3', 'Eb4'])], lh=[(0, 12, ['Eb2', 'Bb2', 'Eb3'])], dyn=[],
              anm='Fermate in beiden Händen; Schlussstrich'),
}


def check():
    """Every bar adds up: no note beyond the end of the bar except tied ones, no overlap, and the
    bars 1–159 are without gaps. Returns the list of errors (empty = good)."""
    error_text = []
    if sorted(BARS) != list(range(1, 160)):
        error_text.append("Takte nicht 1-159")
    for t, v in sorted(BARS.items()):
        length = v["takte"] * FOUR
        notes = sorted(v["tb"])
        for (a, d, _t, *_), next_ in zip(notes, notes[1:] + [None]):
            if a < -1e-9 or a >= length - 1e-9:
                error_text.append(f"Takt {t}: Anfang {a} ausserhalb")
            if next_ and a + d > next_[0] + 1e-9:
                error_text.append(f"Takt {t}: Ueberlappung bei {a}")
    return error_text + check_piano()


def check_piano():
    """Every voice of the piano (`rh`, `rh2`, `lh`, `lh2`) runs without gaps through every bar, without overlap;
    a tied note may reach beyond the end of the bar, then the same voice begins in the next bar where
    it ends. A voice that is missing in a bar is not checked there."""
    error_text = []
    if sorted(PIANO) != list(range(1, 160)):
        error_text.append("Klavier: Takte nicht 1-159")
    carry_over = dict.fromkeys(("rh", "rh2", "lh", "lh2"), 0.0)
    for t in sorted(PIANO):
        length = BARS[t]["takte"] * FOUR
        for s in carry_over:
            notes = sorted(PIANO[t].get(s, []), key=lambda e: e[0])
            pos = carry_over[s] if notes else 0.0
            for a, d, *_ in notes:
                if abs(a - pos) > 1e-6 or d <= 0:
                    error_text.append(f"Klavier Takt {t} {s}: Luecke oder Ueberlappung bei {a:g}")
                pos = a + d
            if notes and pos < length - 1e-6:
                error_text.append(f"Klavier Takt {t} {s}: endet bei {pos:g}")
            carry_over[s] = max(0.0, pos - length) if notes else 0.0
    return error_text


if __name__ == "__main__":
    f = check()
    notes = sum(len(v['tb']) for v in BARS.values())
    keyboard = sum(len(e[2]) for v in PIANO.values() for s in ("rh", "rh2", "lh", "lh2") for e in v.get(s, []))
    print("\n".join(f) if f else f"good: {len(BARS)} bars, trombone {notes} notes, piano {keyboard} tones")
