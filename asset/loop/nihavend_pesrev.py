"""Nihâvend Peşrev (usûl Devr-i kebîr) by Tanburi Büyük Osmân Bey (1816–1885) for the oud as data (subplan GS,
Spielweisen_Konzept §5, GS7 a, GS-6).

Source: Corpus Musicae Ottomanicae, CMO1-I/11.54, "Nihâvend ʿOsmān Beğ devr-i kebīr", transcription and critical
report by Semih Pelen, DOI 10.60670/CMO.00000851 (manuscript TR-Iüne 214-12, Hampartsum notation; work no. CMOi0561).
Files at `…\\cmake\\quellen\\ganze-stuecke\\CMO1-I_11.54_Nihavend_OsmanBey_Pesrev_*.pdf` (SHA256SUMS).

Licence: the edition is under Creative Commons Attribution-ShareAlike 4.0 International
(https://creativecommons.org/licenses/by-sa/4.0/). This file and the loop written from it,
`modelled_instruments/full/nihavend_pesrev_demo.lvloop`, are an adaptation of the transcription (transfer into the
format of LumiViz) and are under the same licence, CC BY-SA 4.0 (GS8 a). Adaptation: LumiViz (2026).

Read (S263): the tones from the characters of the music font in the PDF (font Opus: head, flag, dot, rest with
position; step = distance to the G clef / 2.3 pt), the durations on the page image (300 dpi, beams are graphics); the
sequence of the pitches matched against the heads of the PDF (equal except for the ties). Every bar adds up.

Units: steps of one sixteenth each; a score bar has 32 steps (8 quarters), the fourth of every cycle 16
(`bars` = 0.5). One cycle of the usûl = 4 score bars = 112 steps = 28 quarters (edition: "14", "1 = half note"). Per
bar `rh` = list (start, duration, [tone name as sounding according to the reading, written an octave higher than played]);
`dyn` empty (the edition has no dynamics). Bars in our own numbering 1–68 without repeats (the edition counts 62 sections
of the manuscript); the sequence played is in `SEQUENCE`.

Readings (S263, finding GS-6 in Spielweisen_Konzept):
- Key signature B♭, E♭. The accidentals of the edition (font TSM: `a` sharp with one stroke, `s` sharp with two
  strokes, `e` flat, `w` flat with a slash) lie at most one comma off the equal-tempered tone and are read as
  equal-tempered according to GS7 a: `a`, `s` = ♯; `e` = ♭ (A♭); `w` before B = B (segâh, against the B♭ of the key
  signature a higher tone of its own; only in bar 44).
- An accidental applies to the end of the bar (engraving convention; the editorial guidelines of the CMO have not been
  read). The score speaks for this: bar 13 has "F♯5" with the sign and right after it "F5." without — by the bar rule a
  repeated F♯ in D–E♭–F♯–G (hicaz tetrachord on D in nihâvend), by the rule per tone a chromatic step.
"""

# The usûl Devr-i kebîr as in the line of the edition (düm above, tek below), steps in one cycle (112): per stroke
# the start; long values ring out.
USUL = dict(
    duem=[0, 8, 24, 32, 36, 64, 72, 80, 96, 104],
    tek=[16, 28, 34, 40, 56, 80, 100, 108],
)
CYCLE = 112

BARS = {
    1: dict(rh=[(0, 4, ["C5"]), (4, 6, ["D5"]), (10, 2, ["C5"]), (12, 2, ["Bb4"]), (14, 2, ["C5"]), (16, 8, ["Bb4"]),
                (24, 3, ["F5"]), (27, 1, ["G5"]), (28, 2, ["F5"]), (30, 2, ["Eb5"])], dyn=[]),
    2: dict(rh=[(0, 3, ["Eb5"]), (3, 1, ["F#5"]), (4, 2, ["Eb5"]), (6, 2, ["D5"]), (8, 6, ["D5"]), (14, 2, ["C5"]),
                (16, 2, ["C5"]), (18, 2, ["Eb5"]), (20, 2, ["D5"]), (22, 2, ["C5"]), (24, 2, ["Bb4"]), (26, 2, ["A4"]),
                (28, 2, ["Bb4"])], dyn=[]),
    3: dict(rh=[(4, 2, ["C5"]), (6, 2, ["Eb5"]), (8, 4, ["D5"]), (12, 4, ["C5"]), (16, 2, ["C5"]), (18, 2, ["Bb4"]),
                (20, 2, ["Bb4"]), (22, 2, ["A4"]), (24, 2, ["A4"]), (26, 1, ["G4"]), (27, 1, ["A4"]), (28, 2, ["G4"]),
                (30, 2, ["F#4"])], dyn=[]),
    4: dict(rh=[(0, 12, ["G4"])], dyn=[], takte=0.5),
    5: dict(rh=[(0, 6, ["G4"]), (6, 2, ["F#4"]), (8, 2, ["G4"]), (10, 2, ["F#4"]), (12, 2, ["G4"]), (14, 2, ["A4"]),
                (16, 3, ["Bb4"]), (19, 1, ["A4"]), (20, 4, ["G4"]), (24, 4, ["G4"]), (28, 4, ["F#4"])], dyn=[]),
    6: dict(rh=[(0, 6, ["Bb4"]), (6, 2, ["A4"]), (8, 2, ["Bb4"]), (10, 2, ["A4"]), (12, 2, ["Bb4"]), (14, 2, ["C#5"]),
                (16, 6, ["D5"]), (22, 1, ["C5"]), (23, 1, ["Bb4"]), (24, 3, ["Bb4"]), (27, 1, ["A4"]),
                (28, 4, ["G4"])], dyn=[]),
    7: dict(rh=[(4, 2, ["D5"]), (6, 2, ["Eb5"]), (8, 4, ["D5"]), (12, 4, ["C5"]), (16, 2, ["C5"]), (18, 2, ["Bb4"]),
                (20, 2, ["Bb4"]), (22, 2, ["A4"]), (24, 2, ["A4"]), (26, 1, ["G4"]), (27, 1, ["A4"]), (28, 2, ["G4"]),
                (30, 2, ["F4"])], dyn=[]),
    8: dict(rh=[(0, 12, ["G4"])], dyn=[], takte=0.5),
    9: dict(rh=[(0, 8, ["G4"]), (8, 2, ["D5"]), (10, 1, ["Eb5"]), (11, 1, ["F#5"]), (12, 2, ["Eb5"]), (14, 2, ["D5"]),
                (16, 8, ["D5"]), (24, 8, ["C#5"])], dyn=[]),
    10: dict(rh=[(0, 2, ["D5"]), (2, 2, ["Eb5"]), (4, 2, ["D5"]), (6, 2, ["Eb5"]), (8, 2, ["F#5"]), (10, 2, ["G5"]),
                 (12, 2, ["F#5"]), (14, 2, ["Eb5"]), (16, 6, ["D5"]), (22, 2, ["G5"]), (24, 4, ["F#5"]),
                 (28, 4, ["G5"])], dyn=[]),
    11: dict(rh=[(4, 2, ["F#5"]), (6, 2, ["G5"]), (8, 2, ["A5"]), (10, 4, ["Bb5"]), (14, 1, ["A5"]), (15, 1, ["G5"]),
                 (18, 4, ["G5"]), (22, 1, ["F#5"]), (23, 1, ["Eb5"]), (24, 2, ["F#5"]), (26, 2, ["Eb5"]),
                 (28, 2, ["D5"]), (30, 2, ["C#5"])], dyn=[]),
    12: dict(rh=[(0, 6, ["D5"]), (6, 2, ["F#5"]), (8, 8, ["G5"])], dyn=[], takte=0.5),
    13: dict(rh=[(0, 2, ["G5"]), (2, 2, ["A5"]), (4, 2, ["G5"]), (6, 2, ["F#5"]), (8, 3, ["F#5"]), (11, 1, ["G5"]),
                 (12, 2, ["F#5"]), (14, 2, ["Eb5"]), (16, 6, ["Eb5"]), (22, 2, ["D5"]), (24, 3, ["D5"]),
                 (27, 1, ["C5"]), (28, 4, ["Bb4"])], dyn=[]),
    14: dict(rh=[(4, 2, ["C5"]), (6, 2, ["Bb4"]), (8, 2, ["C5"]), (12, 2, ["F5"]), (14, 2, ["Eb5"]), (16, 2, ["D5"]),
                 (18, 2, ["Eb5"]), (20, 2, ["D5"]), (22, 2, ["C5"]), (24, 4, ["Bb4"]), (28, 4, ["A4"])], dyn=[]),
    15: dict(rh=[(4, 2, ["G4"]), (6, 2, ["A4"]), (8, 2, ["A4"]), (12, 2, ["D5"]), (14, 2, ["C5"]), (18, 2, ["Bb4"]),
                 (20, 2, ["A4"]), (22, 2, ["G4"]), (24, 2, ["Bb4"]), (26, 2, ["A4"]), (28, 2, ["G4"]),
                 (30, 2, ["F#4"])], dyn=[]),
    16: dict(rh=[(0, 6, ["G4"]), (6, 2, ["C5"]), (8, 8, ["D5"])], dyn=[], takte=0.5),
    17: dict(rh=[(0, 6, ["G4"]), (6, 2, ["C5"]), (8, 8, ["Bb4"])], dyn=[], takte=0.5),
    18: dict(rh=[(0, 8, ["Bb4"]), (8, 8, ["F4"]), (16, 2, ["G4"]), (18, 1, ["F4"]), (19, 1, ["G4"]), (20, 2, ["A4"]),
                 (22, 1, ["G4"]), (23, 1, ["A4"]), (24, 8, ["Bb4"])], dyn=[]),
    19: dict(rh=[(4, 2, ["A4"]), (6, 2, ["Bb4"]), (8, 4, ["A4"]), (12, 4, ["G4"]), (16, 8, ["F#4"]),
                 (24, 8, ["D4"])], dyn=[]),
    20: dict(rh=[(4, 2, ["A4"]), (6, 2, ["Bb4"]), (8, 2, ["A4"]), (10, 2, ["Bb4"]), (12, 2, ["A4"]), (14, 2, ["G4"]),
                 (16, 4, ["C5"]), (20, 2, ["Bb4"]), (22, 2, ["A4"]), (24, 2, ["A4"]), (26, 1, ["G4"]), (27, 1, ["A4"]),
                 (28, 2, ["G4"]), (30, 2, ["F#4"])], dyn=[]),
    21: dict(rh=[(0, 12, ["G4"])], dyn=[], takte=0.5),
    22: dict(rh=[(0, 8, ["A4"]), (8, 8, ["F#4"]), (16, 4, ["Bb4"]), (20, 2, ["A4"]), (22, 2, ["G4"]), (24, 2, ["F#4"]),
                 (26, 2, ["Eb4"]), (28, 4, ["D4"])], dyn=[]),
    23: dict(rh=[(4, 2, ["D4"]), (6, 2, ["Eb4"]), (8, 4, ["F4"]), (12, 4, ["G4"]), (16, 4, ["A4"]), (20, 4, ["Bb4"]),
                 (24, 4, ["C#5"]), (28, 4, ["D5"])], dyn=[]),
    24: dict(rh=[(4, 2, ["D5"]), (6, 2, ["Eb5"]), (8, 4, ["D5"]), (12, 4, ["C5"]), (16, 2, ["C5"]), (18, 1, ["Bb4"]),
                 (19, 1, ["C5"]), (20, 2, ["Bb4"]), (22, 2, ["A4"]), (24, 2, ["A4"]), (26, 1, ["G4"]), (27, 1, ["A4"]),
                 (28, 2, ["G4"]), (30, 2, ["F#4"])], dyn=[]),
    25: dict(rh=[(0, 8, ["G4"]), (8, 8, ["C5"])], dyn=[], takte=0.5),
    26: dict(rh=[(0, 2, ["C5"]), (2, 2, ["Eb5"]), (4, 2, ["D5"]), (6, 2, ["C5"]), (8, 2, ["C5"]), (10, 2, ["Bb4"]),
                 (12, 2, ["A4"]), (14, 2, ["Bb4"]), (16, 2, ["C5"]), (18, 4, ["D5"]), (22, 2, ["C5"]), (24, 3, ["Bb4"]),
                 (27, 1, ["A4"]), (28, 4, ["G4"])], dyn=[]),
    27: dict(rh=[(0, 2, ["D5"]), (2, 4, ["Eb5"]), (6, 2, ["D5"]), (8, 3, ["D5"]), (11, 1, ["C5"]), (12, 2, ["Bb4"]),
                 (14, 2, ["C5"]), (16, 6, ["D5"]), (22, 2, ["C5"]), (24, 2, ["C5"]), (26, 1, ["Bb4"]), (27, 1, ["C5"]),
                 (28, 4, ["Bb4"])], dyn=[]),
    28: dict(rh=[(4, 4, ["Bb5"]), (8, 4, ["A5"]), (12, 4, ["G5"]), (16, 6, ["F#5"]), (22, 2, ["Eb5"]), (24, 4, ["Eb5"]),
                 (28, 2, ["D5"]), (30, 2, ["C#5"])], dyn=[]),
    33: dict(rh=[(0, 6, ["G4"]), (6, 2, ["C5"]), (8, 8, ["Bb4"])], dyn=[], takte=0.5),
    34: dict(rh=[(0, 6, ["G4"]), (6, 2, ["F#5"]), (8, 8, ["G5"])], dyn=[], takte=0.5),
    35: dict(rh=[(0, 2, ["G5"]), (2, 2, ["F#5"]), (4, 2, ["G5"]), (6, 2, ["A5"]), (8, 4, ["G5"]), (12, 4, ["F#5"]),
                 (16, 4, ["G5"]), (20, 4, ["A5"]), (24, 8, ["Bb5"])], dyn=[]),
    36: dict(rh=[(0, 3, ["A5"]), (3, 1, ["C6"]), (4, 2, ["Bb5"]), (6, 2, ["A5"]), (8, 2, ["A5"]), (10, 2, ["G5"]),
                 (12, 2, ["G5"]), (14, 2, ["F#5"]), (16, 6, ["G5"]), (22, 2, ["D6"]), (24, 4, ["C6"]),
                 (28, 4, ["D6"])], dyn=[]),
    37: dict(rh=[(4, 2, ["D6"]), (6, 2, ["Eb6"]), (8, 4, ["D6"]), (12, 4, ["C6"]), (16, 2, ["C6"]), (18, 1, ["Bb5"]),
                 (19, 1, ["C6"]), (20, 2, ["Bb5"]), (22, 2, ["A5"]), (24, 2, ["A5"]), (26, 2, ["G5"]), (28, 2, ["G5"]),
                 (30, 2, ["F#5"])], dyn=[]),
    38: dict(rh=[(0, 12, ["G5"])], dyn=[], takte=0.5),
    39: dict(rh=[(0, 3, ["G5"]), (3, 1, ["A5"]), (4, 2, ["G5"]), (6, 2, ["F5"]), (8, 3, ["F5"]), (11, 1, ["G5"]),
                 (12, 2, ["F5"]), (14, 2, ["Eb5"]), (16, 6, ["Eb5"]), (22, 2, ["F5"]), (24, 6, ["G5"]),
                 (30, 2, ["Ab5"])], dyn=[]),
    40: dict(rh=[(0, 6, ["Bb5"]), (6, 2, ["Ab5"]), (8, 6, ["G5"]), (14, 2, ["F5"]), (16, 2, ["F5"]), (18, 2, ["Ab5"]),
                 (20, 2, ["G5"]), (22, 2, ["F5"]), (24, 3, ["Eb5"]), (27, 1, ["D5"]), (28, 4, ["C5"])], dyn=[]),
    41: dict(rh=[(4, 8, ["Bb4"]), (12, 4, ["D5"]), (16, 4, ["C5"]), (20, 2, ["Bb4"]), (22, 2, ["A4"]), (24, 2, ["A4"]),
                 (26, 1, ["G4"]), (27, 1, ["A4"]), (28, 2, ["G4"]), (30, 2, ["F#4"])], dyn=[]),
    42: dict(rh=[(0, 12, ["G4"])], dyn=[], takte=0.5),
    43: dict(rh=[(0, 6, ["A4"]), (6, 2, ["Bb4"]), (8, 2, ["A4"]), (10, 2, ["G4"]), (12, 2, ["F#4"]), (14, 2, ["G4"]),
                 (16, 8, ["A4"]), (24, 8, ["Bb4"])], dyn=[]),
    44: dict(rh=[(0, 6, ["D5"]), (6, 2, ["C#5"]), (8, 2, ["B4"]), (10, 2, ["C#5"]), (12, 2, ["D5"]), (14, 2, ["Eb5"]),
                 (16, 6, ["D5"]), (22, 2, ["G5"]), (24, 4, ["F5"]), (28, 4, ["G5"])], dyn=[]),
    45: dict(rh=[(4, 2, ["F#5"]), (6, 2, ["G5"]), (8, 2, ["A5"]), (10, 4, ["Bb5"]), (14, 1, ["A5"]), (15, 1, ["G5"]),
                 (16, 4, ["G5"]), (20, 2, ["F#5"]), (22, 2, ["Eb5"]), (24, 2, ["F#5"]), (26, 2, ["Eb5"]),
                 (28, 2, ["D5"]), (30, 2, ["C#5"])], dyn=[]),
    50: dict(rh=[(0, 6, ["G4"]), (6, 2, ["F#5"]), (8, 8, ["G5"])], dyn=[], takte=0.5),
    51: dict(rh=[(0, 6, ["G4"]), (6, 2, ["C#5"]), (8, 8, ["D5"])], dyn=[], takte=0.5),
    52: dict(rh=[(0, 4, ["C#5"]), (4, 8, ["D5"]), (12, 4, ["F#5"]), (16, 2, ["D5"]), (18, 1, ["Eb5"]), (19, 1, ["F#5"]),
                 (20, 2, ["Eb5"]), (22, 2, ["D5"]), (24, 3, ["D5"]), (27, 1, ["C#5"]), (28, 4, ["Bb4"])], dyn=[]),
    53: dict(rh=[(0, 4, ["Bb4"]), (4, 2, ["A4"]), (6, 2, ["Bb4"]), (8, 4, ["C#5"]), (12, 2, ["Bb4"]), (14, 2, ["C#5"]),
                 (16, 6, ["D5"]), (22, 2, ["C#5"]), (24, 4, ["Bb4"]), (28, 4, ["A4"])], dyn=[]),
    54: dict(rh=[(4, 2, ["A4"]), (6, 2, ["Bb4"]), (8, 4, ["C#5"]), (12, 4, ["D5"]), (16, 2, ["C#5"]), (18, 2, ["Bb4"]),
                 (20, 2, ["A4"]), (22, 2, ["G4"]), (24, 2, ["Bb4"]), (26, 2, ["A4"]), (28, 2, ["G4"]),
                 (30, 2, ["F#4"])], dyn=[]),
    55: dict(rh=[(0, 12, ["G4"])], dyn=[], takte=0.5),
    56: dict(rh=[(0, 6, ["A4"]), (6, 2, ["Bb4"]), (8, 2, ["A4"]), (10, 2, ["G4"]), (12, 2, ["F#4"]), (14, 2, ["G4"]),
                 (16, 8, ["A4"]), (24, 3, ["Bb4"]), (27, 1, ["A4"]), (28, 4, ["G4"])], dyn=[]),
    57: dict(rh=[(0, 8, ["C5"]), (8, 6, ["D5"]), (14, 2, ["C5"]), (16, 4, ["Bb4"]), (20, 4, ["A4"]), (24, 4, ["G4"]),
                 (28, 4, ["F#4"])], dyn=[]),
    58: dict(rh=[(4, 2, ["D4"]), (6, 6, ["D4"]), (12, 2, ["A4"]), (14, 2, ["G4"]), (16, 2, ["G4"]), (18, 4, ["F#4"]),
                 (22, 2, ["D4"]), (24, 4, ["D4"]), (28, 1, ["Eb4"]), (29, 1, ["F#4"]), (30, 1, ["Eb4"]),
                 (31, 1, ["D4"])], dyn=[]),
    59: dict(rh=[(0, 12, ["D4"])], dyn=[], takte=0.5),
    60: dict(rh=[(0, 8, ["D4"]), (8, 4, ["Eb4"]), (12, 4, ["F#4"]), (16, 16, ["G4"])], dyn=[]),
    61: dict(rh=[(0, 8, ["A4"]), (8, 4, ["Bb4"]), (12, 4, ["C#5"]), (16, 6, ["D5"]), (22, 2, ["Eb5"]), (24, 4, ["F#5"]),
                 (28, 4, ["G5"])], dyn=[]),
    67: dict(rh=[(0, 6, ["G4"]), (6, 2, ["C#5"]), (8, 8, ["D5"])], dyn=[], takte=0.5),
    68: dict(rh=[(0, 12, ["G5"])], dyn=[], takte=0.5),
}

# The teslîm (bars 12–15) is tone for tone the same in every hâne; so is the third section of the cycles in bar 62.
SAME = {29: 12, 30: 13, 31: 14, 32: 15, 46: 12, 47: 13, 48: 14, 49: 15, 62: 11, 63: 12, 64: 13, 65: 14, 66: 15}
BARS.update({t: BARS[v] for t, v in SAME.items()})

# Remarks on the reading per bar
ANM = {
    1: "Hâne 1; D5 auf 4 uebergebunden (Viertel und Achtel)",
    10: "F♯5 bis Taktende (Zeichen auf Schritt 8)",
    11: "F♯5 bis Taktende (Zeichen auf Schritt 4)",
    13: "Teslîm; F♯5 bis Taktende — „F♯5“ mit Zeichen, gleich danach „F5.“ ohne (Lesart im Kopf); der Stern der "
        "Ausgabe auf Schritt 8 verweist auf Bericht 13.2.1 (Tintenfleck)",
    16: "1. Schluss der Hâne 1", 17: "2. Schluss der Hâne 1",
    18: "Hâne 2", 22: "F♯4 bis Taktende (Zeichen auf Schritt 8)",
    33: "1. Schluss der Hâne 2", 34: "2. Schluss der Hâne 2",
    35: "Hâne 3; F♯5 bis Taktende",
    39: "A♭5 auf Schritt 30 (Zeichen TSM `e`)", 40: "A♭5 bis Taktende (Zeichen auf Schritt 6)",
    44: "B4 = Segâh (Zeichen TSM `w`, Be mit Schraegstrich, gegen das vorgezeichnete B♭); C♯5 bis Taktende",
    50: "1. Schluss der Hâne 3", 51: "2. Schluss der Hâne 3",
    52: "Hâne 4; C♯5 bis Taktende (auch Schritt 27), F♯5 bis Taktende",
    53: "C♯5 bis Taktende", 54: "C♯5 bis Taktende",
    58: "D4 auf 6 uebergebunden; Bericht 54.1.2: wiederholte Achtel; F♯4 bis Taktende",
    67: "1. Schluss der Hâne 4", 68: "2. Schluss der Hâne 4, Ende („tamām“)",
}
for t, text in ANM.items():
    BARS[t] = dict(BARS[t], anm=text)

# Report "Structure": per hâne "|: 3 | 1(T) :|" — three cycles and the teslîm (one cycle), repeated, with first and
# second ending.
HAENE = [(1, 15, 16, 17), (18, 32, 33, 34), (35, 49, 50, 51), (52, 66, 67, 68)]
SEQUENCE = [t for beginning, end, first, second in HAENE
         for t in [*range(beginning, end + 1), first, *range(beginning, end + 1), second]]
