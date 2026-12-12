"""Francisco Tárrega, *Capricho árabe*, Serenata para guitarra, fuer die Gitarre in D als Daten (Teilplan GS,
Spielweisen_Konzept §5, GS2 a, GS-4, GS11 a). Quelle: Antich y Tena, Valencia, Platte A. y T. 357 (Erstausgabe,
IMSLP #44647, Sammlung Boije); Scan unter `…\\cmake\\quellen\\ganze-stuecke\\Tarrega_Capricho_arabe_AntichyTena_AyT357_
IMSLP44647.pdf` (SHA256SUMS). Gemeinfrei. „6.ª en ré“: die sechste Saite auf D2 (`classical_guitar_6d`, GS-4-1 a).

Gelesen am Scan (300 dpi, je System vergroessert), die Koepfe mit ihrer Lage aus der Erkennung mit Audiveris 5.11.0
als Lesehilfe ueber den Hilfslinien (GS11 a); der Rhythmus von Hand (der Export zerliest Stimmen und Einleitung).

Einheiten: Schritte zu je einem Sechzehntel. Tonnamen **geschrieben** (Violinschluessel, die Gitarre klingt eine Oktave
tiefer; der Schreiber setzt um). Stimmen je Takt: `o` Melodie (Hals nach oben), `m` Mittelstimme, `u` Bass. Je
Eintrag (Anfang, Dauer, [Tonnamen], Zeichen); Zeichen als Text, durch Leerzeichen getrennt:
  `s1` … `s6`  Saite wie gedruckt (Kreis), 1 = die hoechste; in einem Akkord je Ton der Reihe nach
  `L`          gebunden von der vorigen Note derselben Saite (Bogen, Hammer-on oder Pull-off)
  `G`          gleitet von der vorigen Note derselben Saite her (Glissando-Strich)
  `o7`, `o12`  Flageolett am Bund (geschrieben die leere Saite; die Ausgabe schreibt „ar.“ = armónico und die Bundzahl)
  `>`          Akzent
  `v`          Vorschlag (auf dem Schlag zulasten der Hauptnote, in Zweiunddreissigsteln, sinngemaess VZ1 a)
`dyn` = Liste (Schritt, Zeichen), `anm` = Bemerkungen zur Lesung (Fingersaetze, Barré „C.“), `takte` = so viele
Loop-Takte belegt ein Takt (freie Laeufe). Takte in der Zaehlung der Ausgabe.
"""

# Einleitung, Andantino, 3/4 (12 Schritte)
TAKT_EINLEITUNG = 12
# Thema, C (16 Schritte)
TAKT_THEMA = 16

TAKTE = {
    # --- Seite 1 (Notenseite), System 1 -----------------------------------------------------------------------------
    1: dict(o=[(0, 12, ["D3", "A3", "D4"], "o7")], dyn=[],
            anm="„ar.“ (armónico): Flageoletts am 7. Bund der drei tiefen leeren Saiten (6 in D, 5, 4)"),
    2: dict(o=[(0, 1, ["G6"]), (1, 1, ["E6"], "L"), (2, 1, ["D6"]), (3, 1, ["C#6"], "L"),
               (4, 1, ["E6"]), (5, 1, ["D6"], "L"), (6, 1, ["Bb5"]), (7, 1, ["A5"], "L"),
               (8, 1, ["C6"]), (9, 1, ["Bb5"], "L"), (10, 1, ["G5"], "s2"), (11, 1, ["E5"])], dyn=[],
            anm="Finger 4 1 2 1 | 4 2 2 1 | 4 2 4 0; Boegen je Paar; C6 mit Auflösungszeichen (nach C#6)"),
    3: dict(o=[(0, 8, ["E5"], "s1 >"), (8, 3, ["G4", "Bb4", "D5"]), (11, 1, ["E5"])], barre=[(8, 3)], dyn=[], anm="C.3ª"),
    4: dict(o=[(0, 8, ["A3", "E4", "A4", "C#5"])], dyn=[],
            anm="vor A4 ein Höflichkeits-♮; zwei Stimmen (A4 C#5 oben, A3 E4 unten), danach Viertelpausen"),
    # System 2: Wiederholung der Takte 1–3, dann der Aufgang
    5: dict(o=[(0, 12, ["D3", "A3", "D4"], "o7")], dyn=[]),
    6: dict(o=[(0, 1, ["G6"]), (1, 1, ["E6"], "L"), (2, 1, ["D6"]), (3, 1, ["C#6"], "L"),
               (4, 1, ["E6"]), (5, 1, ["D6"], "L"), (6, 1, ["Bb5"]), (7, 1, ["A5"], "L"),
               (8, 1, ["C6"]), (9, 1, ["Bb5"], "L"), (10, 1, ["G5"], "s2"), (11, 1, ["E5"])], dyn=[]),
    7: dict(o=[(0, 8, ["E5"], "s1 >"), (8, 3, ["G4", "Bb4", "D5"]), (11, 1, ["E5"])], barre=[(8, 3)], dyn=[], anm="C.3ª"),
    8: dict(o=[(0, 8, ["A3", "E4", "A4", "C#5"])], dyn=[]),
    9: dict(o=[(0, 6, ["A3"]), (6, 2, ["C#4"]), (8, 2, ["E4"]), (10, 2, ["G4"], "s4")], dyn=[],
            anm="A3 punktiert (leere Saite, Kreis 0), dann C#4 E4 G4 unter einem gefächerten Balken, Finger 3 1 4; "
                "die Dauern frei (sinngemaess Achtel)"),
    # System 3
    10: dict(o=[(0, 2, ["Bb4"], "s4"), (2, 2, ["A4"], "s4"), (4, 6, ["E5"], "s4 G"), (10, 2, ["D5"], "s4")], dyn=[],
             anm="Strich A4 → Vorschlag E5 (Finger 4) → E5, gelesen als Glissando auf der 4. Saite (gestrichelte "
                 "Linie ④ ueber den Takt); E5 punktierte Viertel (Punkt tief gedruckt)"),
    11: dict(o=[(0, 1, ["C#5"], "s4"), (1, 1, ["D5"], "s4"), (2, 1, ["E5"], "s4"), (3, 1, ["D5"], "s4"),
                (4, 1, ["C5"], "s4"), (5, 1, ["Bb4"], "s4"),
                (6, 1, ["A4"]), (7, 1, ["C5"]), (8, 1, ["Bb4"]), (9, 1, ["A4"]), (10, 1, ["G4"]), (11, 1, ["F4"]),
                (12, 0.5, ["E4"]), (12.5, 0.5, ["D4"]), (13, 0.5, ["C#4"]), (13.5, 0.5, ["Bb3"]),
                (14, 0.5, ["A3"]), (14.5, 0.5, ["G3"]), (15, 0.5, ["F3"]), (15.5, 0.5, ["E3"], "s6")],
             dyn=[], takte=4 / 3,
             anm="freier Lauf: 6 + 6 Sechzehntel, 8 Zweiunddreissigstel (zusammen vier Viertel im 3/4); Finger "
                 "1 2 4 2 1, ④ gestrichelt bis zum ersten Drittel; C5 der zweiten Gruppe mit ♮"),
    12: dict(o=[(0, 8, ["Bb3"], "s6 G"), (8, 4, ["A3"], "s6")], dyn=[],
             anm="Strich von E3 zum Vorschlag B3 (Finger 2, ⑥): Glissando auf der 6. Saite; B3 halbe mit Fermate"),
    # --- System 4: Thema, C -------------------------------------------------------------------------------------------
    13: dict(u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "A4", "D5"]), (6, 2, ["A4", "D5"]), (10, 2, ["A4", "C#5"]), (14, 2, ["G4", "C#5"], "s4")],
             dyn=[], anm="Bass in Vierteln, die Akkorde je auf der zweiten Achtel; G4 auf ④"),
    14: dict(u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "A4", "E5"]), (6, 2, ["A4", "D5"]), (10, 2, ["A4", "C#5"]), (14, 2, ["A4"])],
             dyn=[]),
    # nach dem Doppelstrich
    15: dict(o=[(0, 0.5, ["F5"], "v"), (0.5, 3.5, ["A5"]), (4, 6, ["A5"], ">"), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"], "s4 s2"), (6, 2, ["A4", "F5"], "s4 s2")],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])],
             dyn=[], anm="A5 auf Schlag 2 mit Akzent, uebergebunden zur Achtel auf Schlag 3; Vorschlag C6 (32stel) "
                         "von A5 her gebunden"),
    # --- System 5 ----------------------------------------------------------------------------------------------------
    16: dict(o=[(0, 4, ["A5"]), (4, 6, ["A5"], ">"), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"]), (12, 4, ["A3"])], dyn=[]),
    17: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 3.5, ["A5"], "L"), (4, 4, ["A5"]),
                (10, 1, ["G#5"], "s2"), (11, 1, ["A5"], "s2"),
                (12, 1, ["B5"]), (13, 1, ["C#6"]), (14, 1, ["D6"]), (15, 1, ["E6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"], "s5")], barre=[(10, 7)], dyn=[],
             anm="Vorschlag C6 zum A5 gebunden; Schlag 3 Achtelpause; C.7ª ab G#5; B5 mit ♮ (B♮5), Finger 3 4 3 "
                 "ueber C#6 D6 E6; A3 leer (Kreis 0)"),
    18: dict(o=[(0, 2, ["F6"]), (2, 1, ["F6"]), (3, 1, ["E6"], "L"), (4, 4, ["D6"]),
                (9, 1, ["C#6"]), (10, 1, ["E6"], "L"), (11, 1, ["C#6"]),
                (12, 1, ["Bb5"], "s2"), (13, 1, ["G5"]), (14, 1, ["E5"], "s3"), (15, 1, ["C#5"], "s4")],
             m=[(2, 2, ["F5", "A5"]), (6, 2, ["F5", "A5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["A3"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(0, 10)], dyn=[],
             anm="C.10ª; Schlag 3 mit Sechzehntelpause, Finger 2 4 ueber C#6 E6, Bogen C#6–E6 (in Takt 28 "
                 "deutlicher); Schlag 4 Finger 4 1 2 4"),
    # --- System 6 ----------------------------------------------------------------------------------------------------
    19: dict(o=[(0, 4, ["A5"], "s2"), (4, 4, ["A5"], ">"), (10, 1, ["G5"]), (11, 1, ["F5"], "s2 L"),
                (12, 1, ["E5"], "s2"), (13, 1, ["F5"], "L"), (14, 1, ["G5"], "s2"), (15, 1, ["E5"], "L")],
             m=[(2, 2, ["A4"], "s4"), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"], "s5")], barre=[(0, 7), (8, 0)], dyn=[],
             anm="C.7ª bis Schlag 2; Finger 3, 4 | 4 2 | 1; Boegen G5–F5, E5–F5, G5–E5; A3 leer (Kreis 0)"),
    20: dict(o=[(0, 0.5, ["D#5"], "v"), (0.5, 3.5, ["E5"], "s2"), (4, 4, ["F#5"], "s2"),
                (8, 1, ["D4"]), (9, 1, ["A4"]), (10, 1, ["C5"]), (11, 1, ["F#5"]),
                (12, 1, ["A5"]), (13, 1, ["C6"]), (14, 1.5, ["Eb6"]), (15.5, 0.5, ["D6"])],
             m=[(2, 2, ["A4", "D5"], "s4 s2"), (6, 2, ["A4", "C5"], "s4 s3")],
             u=[(0, 8, ["D3"])], barre=[(8, 5)], dyn=[(8, "cresc.")],
             anm="Vorschlag (Finger 2) auf D5, das ♯ zwischen Vorschlag und E5 gelesen als D#5 (ein E#5 passt nicht "
                 "zu D7 mit E♭6; ebenso Takt 30); ein "
                 "Strich ueber Schlag 1–2; F#5 Finger 4; ab Schlag 3 C.5ª, „poco cresc.“, Fermate ueber Eb6 "
                 "(Dauer nicht verlaengert); D4 auch mit Hals nach unten"),
    # --- Seite 2 (Notenseite), System 1 --------------------------------------------------------------------------------
    21: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 0.5, ["D6"], "v L"), (1, 1, ["C6"], "L"), (2, 2, ["G5", "Bb5"]),
                (4, 2, ["A5"]), (6, 2, ["E5", "G5"]),
                (8, 1, ["Bb5"]), (9, 1, ["A5"], "L"), (10, 1, ["D6"]), (11, 1, ["C#6"], "L"),
                (12, 1, ["E6"]), (13, 1, ["D6"], "L"), (14, 1, ["F6"]), (15, 1, ["E6"], "L")],
             u=[(0, 4, ["G4"]), (4, 4, ["Bb4"]), (8, 8, ["A3"])], barre=[(4, 3)], dyn=[],
             anm="Schlag 1: zwei Vorschlaege C6 D6 (Sechzehntel, gebunden) vor der Achtel C6; C.3ª ab Schlag 2; "
                 "Finger 2 1 2 1 | 2 2 1; „acel.“ ab Schlag 3 (Tempo nicht umgesetzt)"),
    22: dict(o=[(0, 1, ["G6"]), (1, 1, ["E6"], "L"), (2, 1, ["D6"]), (3, 1, ["C#6"], "L"),
                (4, 1, ["E6"]), (5, 1, ["D6"], "L"), (6, 1, ["Bb5"]), (7, 1, ["A5"], "L"),
                (8, 1, ["C6"]), (9, 1, ["Bb5"], "L"), (10, 1, ["G5"], "s2"), (11, 1, ["E5"]),
                (12, 1, ["D5"]), (13, 1, ["Bb4"]), (14, 1, ["C#5"]), (15, 1, ["A4"])],
             u=[(0, 14, ["A3"]), (14, 2, ["A3"])], dyn=[],
             anm="wie Takt 2; Schlag 4 „ten.“, Finger 2 1 2 1; A3 doppelt punktierte Halbe, dann A3 als Achtel"),
    # System 2, a tempo
    23: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             dyn=[], anm="„a tempo“; vor E4 ein Höflichkeits-♮"),
    24: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             dyn=[(0, "p")]),
    25: dict(o=[(0, 0.5, ["F5"], "v"), (0.5, 3.5, ["A5"]), (4, 6, ["A5"]), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"], "s4 s2"), (6, 2, ["A4", "F5"], "s4 s2")],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])],
             dyn=[], anm="wie Takt 15 (ohne Akzent); Finger 4, 3 am Bass"),
    # System 3
    26: dict(o=[(0, 4, ["A5"]), (4, 4, ["Bb5"]), (8, 2, ["A5"], "L"), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"]), (12, 4, ["A3"])], dyn=[],
             anm="Schlag 2 Bb5, Bogen zur Achtel A5 auf Schlag 3 (gebunden, nicht uebergebunden)"),
    27: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 3.5, ["A5"], "L"), (4, 4, ["A5"]),
                (10, 1, ["G#5"], "s2"), (11, 1, ["A5"], "s2"),
                (12, 1, ["B5"]), (13, 1, ["C#6"]), (14, 1, ["D6"]), (15, 1, ["E6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(10, 7)], dyn=[],
             anm="wie Takt 17; C.7ª ab G#5, B5 mit ♮"),
    # System 4
    28: dict(o=[(0, 2, ["F6"]), (2, 1, ["F6"]), (3, 1, ["E6"], "L"), (4, 4, ["D6"]),
                (9, 1, ["C#6"]), (10, 1, ["E6"], "L"), (11, 1, ["C#6"]),
                (12, 1, ["Bb5"], "s2"), (13, 1, ["G5"]), (14, 1, ["E5"], "s3"), (15, 1, ["C#5"], "s4")],
             m=[(2, 2, ["F5", "A5"]), (6, 2, ["F5", "A5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["A3"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(0, 10)], dyn=[],
             anm="wie Takt 18 (C.10ª)"),
    29: dict(o=[(0, 4, ["A5"], "s2"), (4, 4, ["A5"]), (10, 1, ["G5"]), (11, 1, ["F5"], "s2 L"),
                (12, 1, ["E5"], "s2"), (13, 1, ["F5"], "L"), (14, 1, ["G5"], "s2"), (15, 1, ["E5"], "L")],
             m=[(2, 2, ["A4"], "s4"), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"], "s5")], barre=[(0, 7), (8, 0)], dyn=[],
             anm="wie Takt 19 ohne Akzent (C.7ª)"),
    # System 5
    30: dict(o=[(0, 0.5, ["D#5"], "v"), (0.5, 3.5, ["E5"], "s2"), (4, 4, ["F#5"], "s2"),
                (8, 1, ["D4"]), (9, 1, ["A4"]), (10, 1, ["C5"]), (11, 1, ["F#5"]),
                (12, 1, ["A5"]), (13, 1, ["C6"]), (14, 1.5, ["Eb6"]), (15.5, 0.5, ["D6"])],
             m=[(2, 2, ["A4", "D5"], "s4 s3"), (6, 2, ["A4", "C5"], "s4 s3")],
             u=[(0, 8, ["D3"])], barre=[(8, 5)], dyn=[],
             anm="wie Takt 20 (D5 hier auf ③); C.5ª, Fermate ueber Eb6"),
    31: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 0.5, ["D6"], "v L"), (1, 1, ["C6"], "L"), (2, 2, ["G5", "Bb5"]),
                (4, 2, ["A5"]), (6, 2, ["E5", "G5"]),
                (8, 1, ["Bb5"]), (9, 1, ["A5"], "L"), (10, 1, ["D6"]), (11, 1, ["C#6"], "L"),
                (12, 1, ["E6"]), (13, 1, ["D6"], "L"), (14, 1, ["F6"]), (15, 1, ["E6"], "L")],
             u=[(0, 4, ["G4"]), (4, 4, ["Bb4"]), (8, 8, ["A3"])], barre=[(4, 3)], dyn=[],
             anm="wie Takt 21 (C.3ª, acel.)"),
    # System 6
    32: dict(o=[(0, 1, ["G6"]), (1, 1, ["E6"], "L"), (2, 1, ["D6"]), (3, 1, ["C#6"], "L"),
                (4, 1, ["E6"]), (5, 1, ["D6"], "L"), (6, 1, ["Bb5"]), (7, 1, ["A5"], "L"),
                (8, 1, ["C6"]), (9, 1, ["Bb5"], "L"), (10, 1, ["G5"], "s2"), (11, 1, ["E5"]),
                (12, 1, ["D5"]), (13, 1, ["Bb4"]), (14, 1, ["C#5"]), (15, 1, ["A4"])],
             u=[(0, 14, ["A3"]), (14, 2, ["A3"])], barre=[(0, 3)], dyn=[], anm="wie Takt 22 (C.3ª, ten.)"),
    33: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             barre=[(0, 5)], dyn=[], anm="wie Takt 23; C.5ª"),
    34: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["G3"]), (12, 4, ["C4"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["Bb4", "D5"]), (14, 2, ["G4", "Bb4", "E5"])],
             barre=[(0, 5)], dyn=[(0, ">")], anm="C.5ª; „ritar.“ ab Schlag 3 (Tempo nicht umgesetzt); eine Gabel ueber den Takt"),
    # System 7, a tempo — das Thema in F
    35: dict(o=[(0, 4, ["C5"]), (4, 5, ["C5"]), (9, 1, ["D5"]), (10, 1, ["E5"]), (11, 1, ["F5"]),
                (12, 0.25, ["E5"], "v"), (12.25, 0.25, ["F5"], "v L"), (12.5, 0.5, ["E5"], "L >"),
                (13, 1, ["C5"]), (14, 1, ["D5"]), (15, 1, ["E5"])],
             m=[(2, 2, ["F5", "A5"]), (6, 2, ["F5", "A5"])],
             u=[(0, 4, ["F3"]), (4, 4, ["C4"]), (8, 4, ["G4"]), (12, 4, ["C4"])], barre=[(0, 3)], dyn=[],
             anm="„a tempo“, C.3ª; C5 auf Schlag 2 uebergebunden zur ersten Sechzehntel von Schlag 3; vor Schlag 4 "
                 "zwei Vorschlaege E5 F5 zum E5 mit Akzent"),
    36: dict(o=[(0, 0.5, ["D5"], "v"), (0.5, 1.5, ["D5"], "L"),
                (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L >"), (12.5, 1.5, ["Bb5"], "L"), (14, 1, ["A5"]), (15, 1, ["G5"])],
             m=[(2, 4, ["A4", "C5"]), (6, 2, ["A4", "C5"])],
             u=[(0, 4, ["F3"]), (4, 4, ["C4"]), (8, 4, ["G4"]), (12, 4, ["C5"])], dyn=[],
             anm="Schlag 1 Vorschlag (32stel, Lage wie D5) zur Achtel D5; der erste Akkord A4 C5 als Viertel "
                 "(Hals ohne Faehnchen); Schlag 4 Vorschlag C6 von A5 gebunden, Bb5 Achtel, Akzent"),
    37: dict(o=[(0, 0.5, ["A5"], "v"), (0.5, 3.5, ["C6"]), (4, 4, ["F5"], ">"),
                (8, 2, ["F5"]), (10, 1, ["D5"]), (11, 1, ["E5"]),
                (12, 0.5, ["G5"], "v"), (12.5, 1.5, ["F5"], "L >"), (14, 1, ["E5"]), (15, 1, ["D5"])],
             m=[(2, 2, ["A4", "C5"], "s4 s3"), (6, 2, ["A4", "C5"])],
             u=[(0, 8, ["A3"]), (8, 4, ["D4"]), (12, 4, ["G3"])], barre=[(0, 5)], dyn=[],
             anm="C.5ª; Vorschlag mit Strich (wie Takt 15) vor C6, Lage A5/Bb5 unsicher, gelesen A5; Vorschlag vor "
                 "Schlag 4 gelesen G5; kein ritar. (S267 an der Ausgabe S. 2 geprueft — der Vermerk bis S266 war "
                 "ein Lesefehler)"),
    # --- Seite 3 (Notenseite), System 1 --------------------------------------------------------------------------------
    38: dict(o=[(0, 4, ["G5"]), (4, 4, ["C5"], "s2 >"),
                (9, 1, ["Bb4"], "s3"), (10, 1, ["D5"]), (11, 1, ["E5"]),
                (12, 1, ["D5"]), (13, 1, ["C5"], "L"), (14, 1, ["Bb4"])],
             m=[(2, 2, ["C5"], "s3"), (6, 2, ["E4", "Bb4"])],
             u=[(0, 4, ["C4"]), (8, 7, ["C4"]), (15, 1, ["C4"])], barre=[(0, 3), (8, 0)], dyn=[],
             anm="C.3ª; vor G5 ein Vorschlag in derselben Lage (gebunden, wie ein Anschleifen gelesen, nicht als "
                 "Ton); Schlag 2 Viertelpause im Bass; C4 auf Schlag 3 doppelt punktiert und erste Sechzehntel der "
                 "Figur, die letzte Sechzehntel C4 ebenso; neben Bb4 auf Schlag 2 ein Kreis (6?), nicht uebernommen"),
    39: dict(o=[(0, 4, ["C5"]), (4, 5, ["C5"]), (9, 1, ["D5"]), (10, 1, ["E5"]), (11, 1, ["F5"]),
                (12, 0.25, ["E5"], "v"), (12.25, 0.25, ["F5"], "v L"), (12.5, 0.5, ["E5"], "L"),
                (13, 1, ["C5"]), (14, 1, ["D5"]), (15, 1, ["E5"])],
             m=[(2, 2, ["F5", "A5"]), (6, 2, ["F5", "A5"])],
             u=[(0, 4, ["F3"]), (4, 4, ["C4"]), (8, 4, ["G4"]), (12, 4, ["C4"])], dyn=[], anm="wie Takt 35"),
    40: dict(o=[(0, 0.25, ["D5"], "v"), (0.25, 0.25, ["E5"], "v L"), (0.5, 1.5, ["D5"], "L"),
                (9, 1, ["Bb4"]), (10, 1, ["C5"]), (11, 1, ["D5"], "L"),
                (12, 1, ["E5"]), (13, 1, ["F5"]), (14, 1, ["G5"]), (15, 1, ["Bb5"])],
             m=[(2, 4, ["A4", "C5"], ">"), (6, 2, ["A4", "C5"])],
             u=[(0, 4, ["F3"]), (4, 4, ["C4"]), (8, 4, ["G3"]), (12, 4, ["G4"])], barre=[(0, 3), (8, 5)], dyn=[],
             anm="C.3ª, ab Schlag 3 C.5ª; zwei Vorschlaege D5 E5 zur Achtel D5; Akzent ueber dem ersten Akkord; "
                 "Schlag 3 Sechzehntelpause, Bogen C5–D5"),
    # System 2
    41: dict(o=[(0, 0.25, ["A5"], "v"), (0.25, 0.25, ["Bb5"], "v L"), (0.5, 7.5, ["A5"], "L"),
                (9, 1, ["D6"]), (10, 1, ["Bb5"], "L"), (11, 1, ["G5"], "s2"),
                (12, 1, ["E5"]), (13, 1, ["D5"]), (14, 1, ["Bb4"]), (15, 1, ["G4"], "L")],
             m=[(2, 2, ["C#5", "E5"]), (6, 2, ["C#5", "E5"])],
             u=[(0, 4, ["A3"]), (4, 4, ["D4"], "o7"), (8, 8, ["A3"])], barre=[(0, 5), (8, 0)], dyn=[],
             anm="C.5ª; drei Vorschlaege (A5 Bb5 A5) vor A5, A5 uebergebunden ueber Schlag 2; D4 mit „7“ und „ar.“: "
                 "Flageolett am 7. Bund; A3 auf Schlag 3 halbe; Schlag 3 Sechzehntelpause"),
    42: dict(o=[(1, 1, ["E4"]), (2, 1, ["A4"]), (3, 1, ["C#5"]), (4, 1, ["E5"]), (5, 1, ["A5"]),
                (6, 1, ["C#6"]), (7, 1, ["E6"]),
                (9, 1, ["Bb5"]), (10, 1, ["G5"], "L"), (11, 1, ["E5"], "s2"),
                (12, 1, ["D5"]), (13, 1, ["Bb4"]), (14, 1, ["G4"], "L"), (15, 1, ["E4"])],
             u=[(0, 8, ["A3"]), (8, 8, ["A3"])], dyn=[],
             anm="A3 halbe und erste Sechzehntel des Aufgangs; Schlag 3 Sechzehntelpause; Finger 3 an E5 und Bb4 mit "
                 "einem Strich dazwischen (Lagenwechsel, nicht als Glissando gelesen); Finger 2, 1 an D5, E4"),
    # System 3
    43: dict(o=[(1, 1, ["E4"]), (2, 1, ["A4"]), (3, 1, ["C#5"]),
                (4, 1, ["E5"]), (5, 1, ["A5"]), (6, 1, ["A5"]), (7, 1, ["A5"]), (8, 1, ["A5"])],
             u=[(0, 4, ["A3"]), (9, 1, ["A3"]), (10, 1, ["A#3"]), (11, 1, ["B3"]),
                (12, 1, ["C4"]), (13, 1, ["C#4"]), (14, 1, ["D4"]), (15, 1, ["D#4"])],
             barre=[(0, 7)], dyn=[(11, "cresc.")],
             anm="Schlag 2: E5 und dreimal A5; Schlag 3 beginnt mit A5, dann steigt der Bass chromatisch (B3 mit ♮); "
                 "Viertelpause im Bass auf Schlag 2; „molto cresc.“; C.7ª darunter"),
    44: dict(o=[(0, 1, ["E4"]), (1, 1, ["F4"]), (2, 1, ["F#4"]), (3, 1, ["G4"]),
                (4, 1, ["G#4"]), (5, 1, ["A4"]), (6, 1, ["Bb4"]), (7, 1, ["B4"]),
                (8, 1, ["C5"]), (9, 1, ["C#5"]), (10, 1, ["D5"]), (11, 1, ["D#5"]),
                (12, 0.8, ["E5"], "s2"), (12.8, 0.8, ["F5"], "s2"), (13.6, 0.8, ["F#5"], "s2"),
                (14.4, 0.8, ["G5"], "s2"), (15.2, 0.8, ["G#5"], "s2")],
             barre=[(0, 7)], dyn=[(0, "<")],
             anm="chromatischer Lauf (B4 mit ♮), Schlag 4 Quintole unter Bogen auf ② (gestrichelt); Gabel ueber den "
                 "Takt; C.7ª, unter Schlag 4 eine weitere Barré-Angabe; Doppelstrich"),
    # System 4 — a tempo, D-Dur (zwei Kreuze)
    45: dict(o=[(0, 4, ["A5"]), (4, 4, ["B5"]), (8, 1, ["A5"], "L"), (9, 1, ["B5"]), (10, 1, ["C#6"]),
                (11, 1, ["D6"]), (12, 0.5, ["D6"], "v"), (12.5, 0.5, ["C#6"], "L"), (13, 1, ["A5"]),
                (14, 1, ["B5"]), (15, 1, ["C#6"])],
             m=[(2, 2, ["A4", "D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"]), (12, 4, ["A4"])], barre=[(0, 7)], dyn=[],
             anm="„a tempo“, C.7ª, neue Vorzeichnung (D-Dur); Bogen B5–A5; vor Schlag 4 ein Vorschlag in der Lage "
                 "von D6 (gebunden), dann C#6 A5 B5 C#6"),
    46: dict(o=[(0, 0.5, ["A5"], "v"), (0.5, 1.5, ["B5"], "L"), (2, 6, ["A5"]),
                (10, 1, ["E5"], "s2"), (11, 1, ["F#5"], "s2"),
                (12, 0.5, ["A5"], "v L"), (12.5, 1.5, ["G5"], "L"), (14, 1, ["F#5"]), (15, 1, ["E5"])],
             m=[(2, 2, ["A4", "D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(0, 7)], dyn=[],
             anm="C.7ª; Vorschlag zur Achtel B5, dann A5 bis Schlag 2; Schlag 3 Achtelpause, ② gestrichelt; "
                 "Vorschlag vor G5 von F#5 gebunden"),
    47: dict(o=[(0, 0.5, ["F#5"], "v s2"), (0.5, 3.5, ["A5"], "s2 G"), (4, 4, ["D5"]),
                (10, 1, ["B4"]), (11, 1, ["C#5"]),
                (12, 0.5, ["E5"], "v L"), (12.5, 1.5, ["D5"], "L"), (14, 1, ["C#5"]), (15, 1, ["B4"])],
             m=[(2, 2, ["A4"]), (6, 2, ["A4"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E3"]), (12, 4, ["E4"])], barre=[(0, 7), (8, 2)], dyn=[],
             anm="C.7ª, ab Schlag 3 C.2ª; Vorschlag F#5 mit Strich zu A5 auf ② (Glissando); Schlag 2 D5 (Lage "
                 "zwischen D5 und E5, gelesen D5); Schlag 3 Achtelpause; Vorschlag E5 von C#5 gebunden; E3 "
                 "mit offenem Kopf gedruckt"),
    # System 5
    48: dict(o=[(0, 0.5, ["C#5"], "v s2"), (0.5, 3.5, ["E5"], "s2 G"), (4, 4, ["A4"]),
                (10, 1, ["G#5"]), (11, 1, ["A5"], "G"),
                (12, 1, ["C#6"]), (13, 1, ["B5"], "L"), (14, 1, ["G5"], "s2"), (15, 1, ["E5"], "s1")],
             m=[(2, 2, ["E4"]), (6, 2, ["E4"])],
             u=[(0, 4, ["A3"]), (4, 4, ["C#4"]), (8, 8, ["A3"])], barre=[(0, 2), (8, 0)], dyn=[],
             anm="C.2ª; Vorschlag C#5 mit Strich zu E5 auf ②; Schlag 3 Achtelpause, Strich unter G#5–A5 "
                 "(Glissando); G5 mit ♮ auf ②, E5 leer (Kreis 0); A3 halbe auf Schlag 3"),
    49: dict(o=[(0, 0.5, ["F#5"], "v s2"), (0.5, 3.5, ["A5"], "s2 G"), (4, 5, ["A5"]), (9, 1, ["B5"]),
                (10, 1, ["C#6"]), (11, 1, ["D6"]), (12, 0.5, ["D6"], "v"), (12.5, 0.5, ["C#6"], "L"),
                (13, 1, ["A5"]), (14, 1, ["B5"]), (15, 1, ["C#6"])],
             m=[(2, 2, ["A4"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"]), (12, 4, ["A4"])], barre=[(0, 7)], dyn=[],
             anm="C.7ª; wie Takt 45, Schlag 2 A5 uebergebunden zur ersten Sechzehntel von Schlag 3"),
    50: dict(o=[(0, 0.25, ["A5"], "v"), (0.25, 0.25, ["C#6"], "v"), (0.5, 1.5, ["B5"], "L"), (2, 6, ["A5"]),
                (8, 1, ["D4"], "s5"), (9, 1, ["F#4"]), (10, 1, ["A4"], "s4"), (11, 1, ["B#4"], "s4 L"),
                (12, 1, ["D5"], "s3"), (13, 1, ["F#5"], "s2"), (14, 1, ["A5"], "s2"), (15, 1, ["B#5"])],
             m=[(2, 2, ["D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"])], barre=[(0, 7)], dyn=[],
             anm="C.7ª; zwei Vorschlaege zur Achtel B5, dann A5 punktierte Viertel; D5 der Mittelstimme punktiert "
                 "gedruckt (mit Achtelpause darunter, gelesen als Achtel); vor den beiden B ein ♯ (B#4, B#5 — "
                 "chromatisch zu C#; unsicher), Bogen A4–B#4"),
    # System 6
    51: dict(o=[(0, 4, ["C#6"]), (4, 4, ["C#6"]), (9, 1, ["F#6"]), (10, 1, ["E6"], "L"), (11, 1, ["D6"]),
                (12, 1, ["B5"]), (13, 1, ["G#5"]), (14, 1, ["E5"], "s2"), (15, 1, ["D5"], "s4")],
             m=[(2, 2, ["E5"]), (6, 2, ["E5"])],
             u=[(0, 4, ["E4"]), (4, 4, ["A4"]), (8, 8, ["A3"], "o7")], barre=[(0, 7), (8, 0)], dyn=[],
             anm="C.7ª; A3 auf Schlag 3 mit „7“ und „ar.“ (Flageolett); Schlag 3 Sechzehntelpause, Finger 4 3 1 | "
                 "3 1 2; D5 leer (Kreis 0)"),
    52: dict(o=[(0.0, 0.6667, ["D5"]), (0.6667, 0.6667, ["C#5"], "L"), (1.3333, 0.6667, ["C#5"], "s2"),
                (2.0, 0.6667, ["B5"], "s2 G"), (2.6667, 0.6667, ["B5"]), (3.3333, 0.6667, ["A5"], "L"),
                (4.0, 0.6667, ["A5"]), (4.6667, 0.6667, ["G5"], "L"), (5.3333, 0.6667, ["G5"]),
                (6.0, 0.6667, ["F#5"], "L"), (6.6667, 0.6667, ["F#5"]), (7.3333, 0.6667, ["E5"], "L"),
                (8.0, 0.6667, ["E5"]), (8.6667, 0.6667, ["D5"], "L"), (9.3333, 0.6667, ["D5"]),
                (10.0, 0.6667, ["C#5"], "L"), (10.6667, 0.6667, ["C#5"]), (11.3333, 0.6667, ["B4"], "L"),
                (12.0, 0.6667, ["B4"]), (12.6667, 0.6667, ["Bb4"], "L"), (13.3333, 0.6667, ["Bb4"]),
                (14.0, 0.6667, ["A4"], "L"), (14.6667, 0.6667, ["A4"]), (15.3333, 0.6667, ["A5"], "s2")],
             dyn=[], takte=1,
             anm="vier Sextolen: die Tonleiter von B5 abwaerts, jeder Ton zweimal, der zweite mit Bogen zum naechsten "
                 "(Abzug); C#5 → B5 mit Strich auf ② (Glissando), ②③④ gestrichelt; B4 mit ♭; „rit.“"),
    # System 7, a tempo
    53: dict(o=[(0, 4, ["A5"]), (4, 5, ["A5"]), (9, 1, ["B5"]),
                (10, 1, ["C#6"]), (11, 1, ["D6"]), (12, 0.5, ["D6"], "v"), (12.5, 0.5, ["C#6"], "L"),
                (13, 1, ["A5"]), (14, 1, ["B5"]), (15, 1, ["C#6"])],
             m=[(2, 2, ["A4", "D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"]), (12, 4, ["A4"])], barre=[(0, 7)], dyn=[],
             anm="„a tempo“, C.7ª; wie Takt 49 ohne den Vorschlag am Anfang"),
    54: dict(o=[(0, 0.5, ["A5"], "v"), (0.5, 1.5, ["B5"], "L"), (2, 6, ["A5"]),
                (10, 1, ["E5"], "s2"), (11, 1, ["F#5"], "s2"),
                (12, 0.5, ["A5"], "v L"), (12.5, 1.5, ["G5"], "L"), (14, 1, ["F#5"]), (15, 1, ["E5"])],
             m=[(2, 2, ["A4", "D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], dyn=[],
             anm="wie Takt 46"),
    55: dict(o=[(0, 0.5, ["F#5"], "v s2"), (0.5, 3.5, ["A5"], "s2 G"), (4, 4, ["D5"]),
                (10, 1, ["B4"]), (11, 1, ["C#5"]),
                (12, 0.5, ["E5"], "v L"), (12.5, 1.5, ["D5"], "L"), (14, 1, ["C#5"]), (15, 1, ["B4"])],
             m=[(2, 2, ["A4"]), (6, 2, ["A4"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E3"]), (12, 4, ["E4"])], barre=[(0, 7), (8, 2)], dyn=[],
             anm="wie Takt 47 (C.7ª, C.2ª)"),
    # --- Seite 4 (Notenseite), System 1 --------------------------------------------------------------------------------
    56: dict(o=[(0, 0.5, ["C#5"], "v s2"), (0.5, 3.5, ["E5"], "s2 G"), (4, 4, ["A4"]),
                (10, 1, ["G#5"]), (11, 1, ["A5"], "G"),
                (12, 1, ["C#6"]), (13, 1, ["B5"], "L"), (14, 1, ["G5"], "s2"), (15, 1, ["E5"], "s1")],
             m=[(2, 2, ["E4"]), (6, 2, ["E4"])],
             u=[(0, 4, ["A3"]), (4, 4, ["C#4"]), (8, 8, ["A3"])], barre=[(0, 2), (8, 0)], dyn=[], anm="wie Takt 48 (C.2ª)"),
    57: dict(o=[(0, 0.5, ["F#5"], "v s2"), (0.5, 3.5, ["A5"], "s2 G"), (4, 5, ["A5"]), (9, 1, ["B5"]),
                (10, 1, ["C#6"]), (11, 1, ["D6"]), (12, 0.5, ["D6"], "v"), (12.5, 0.5, ["C#6"], "L"),
                (13, 1, ["A5"]), (14, 1, ["B5"]), (15, 1, ["C#6"])],
             m=[(2, 2, ["A4"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"]), (8, 4, ["E4"]), (12, 4, ["A4"])], barre=[(0, 7)], dyn=[], anm="wie Takt 49 (C.7ª)"),
    58: dict(o=[(0, 0.25, ["A5"], "v"), (0.25, 0.25, ["C#6"], "v"), (0.5, 1.5, ["B5"], "L"), (2, 6, ["A5"]),
                (8, 1, ["D4"]), (9, 1, ["F#4"], "L"), (10, 1, ["A4"]), (11, 1, ["D5"]),
                (12, 1, ["F#5"]), (13, 1, ["A5"]), (14, 1.5, ["E6"]), (15.5, 0.5, ["D6"])],
             m=[(2, 2, ["D5"]), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F#4"])], barre=[(0, 7)], dyn=[],
             anm="C.7ª; Anfang wie Takt 50; Schlag 3–4 der Aufgang wie Takt 20 in D, Fermate ueber E6 (Dauer "
                 "nicht verlaengert); Bogen D4–F#4"),
    # System 2
    59: dict(o=[(0, 0.25, ["D6"], "v"), (0.25, 0.25, ["E6"], "v L"), (0.5, 1.5, ["D6"], "L"),
                (9, 1, ["B4"]), (10, 1, ["C#5"]), (11, 1, ["D5"], "s2"), (12, 3, ["A5"], "s2 G"),
                (15, 1, ["B4", "G5"], "s4 s2")],
             m=[(2, 4, ["B4", "E5"]), (6, 2, ["B4", "E5"])],
             u=[(0, 4, ["G4"]), (4, 4, ["G3"]), (8, 4, ["E3"])], dyn=[],
             anm="zwei Vorschlaege zur Achtel D6; der erste Akkord B4 E5 als Viertel; Schlag 3 Sechzehntelpause; "
                 "Strich von D5 zu A5 auf ② (Glissando), A5 punktierte Achtel mit Fermate "
                 " (Dauer nicht verlaengert); Viertelpause im Bass auf Schlag 4"),
    60: dict(o=[(0, 2, ["G5"], "s2"), (2, 2, ["A5"], "L"), (4, 2, ["G5"], "s2 L"), (6, 8, ["A4", "F#5"], "s4 s2"),
                (14, 2, ["G4", "C#5", "E5"], "s4 s3 s2")],
             m=[(0, 4, ["B4"], "s4")],
             u=[(0, 8, ["A3"]), (8, 8, ["A3"])], dyn=[],
             anm="„molto rit.“ (Tempo nicht umgesetzt); G5 A5 G5 Achteln unter einem Bogen, A4 F#5 halbe von der "
                 "zweiten Achtel von Schlag 2 an (frei gedruckt), der Schlussakkord als Achtel gelesen; Doppelstrich, "
                 "danach wieder die Vorzeichnung von d-Moll"),
    61: dict(o=[(0, 4, ["D5"])],
             m=[(2, 2, ["F#4", "A4"]), (6, 2, ["F#4", "D5"]), (10, 2, ["G4", "B4", "E5"]), (14, 2, ["G4", "C#5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["B3"]), (8, 4, ["G3"]), (12, 4, ["A3"])], dyn=[],
             anm="Vorzeichnung d-Moll (Auflösungszeichen, ein ♭); F#4 mit ♯, B3 und B4 mit ♮"),
    # System 3
    62: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             dyn=[], anm="wie Takt 23; Doppelstrich"),
    63: dict(o=[(0, 0.5, ["F5"], "v"), (0.5, 3.5, ["A5"]), (4, 6, ["A5"]), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"], "s4 s2"), (6, 2, ["A4", "F5"], "s4 s2")],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])],
             dyn=[], anm="wie Takt 25"),
    64: dict(o=[(0, 4, ["A5"]), (4, 6, ["A5"]), (10, 1, ["G5"]), (11, 1, ["A5"]),
                (12, 0.5, ["C6"], "v L"), (12.5, 0.5, ["Bb5"], "L"), (13, 1, ["A5"]), (14, 1, ["Bb5"]), (15, 1, ["C6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"]), (12, 4, ["A3"])], dyn=[], anm="wie Takt 16"),
    # System 4
    65: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 3.5, ["A5"], "L"), (4, 4, ["A5"]),
                (10, 1, ["G#5"], "s3"), (11, 1, ["A5"], "s2"),
                (12, 1, ["B5"]), (13, 1, ["C#6"]), (14, 1, ["D6"]), (15, 1, ["E6"])],
             m=[(2, 2, ["A4", "F5"]), (6, 2, ["A4", "F5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"], "s5"), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(10, 7)], dyn=[],
             anm="wie Takt 17, G#5 hier auf ③; C.7ª"),
    66: dict(o=[(0, 2, ["F6"]), (2, 1, ["F6"]), (3, 1, ["E6"], "L"), (4, 4, ["D6"]),
                (9, 1, ["C#6"]), (10, 1, ["E6"], "L"), (11, 1, ["C#6"]),
                (12, 1, ["Bb5"], "s2"), (13, 1, ["G5"]), (14, 1, ["E5"], "s3"), (15, 1, ["C#5"], "s4")],
             m=[(2, 2, ["F5", "A5"]), (6, 2, ["F5", "A5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["A3"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"])], barre=[(0, 10)], dyn=[],
             anm="wie Takt 28 (C.10ª)"),
    # System 5
    67: dict(o=[(0, 4, ["A5"], "s2"), (4, 4, ["A5"]), (10, 1, ["G5"]), (11, 1, ["F5"], "s2 L"),
                (12, 1, ["E5"], "s2"), (13, 1, ["F5"], "L"), (14, 1, ["G5"], "s2"), (15, 1, ["E5"], "L")],
             m=[(2, 2, ["A4"], "s4"), (6, 2, ["A4", "D5"])],
             u=[(0, 4, ["D3"]), (4, 4, ["F4"]), (8, 4, ["E4"], "s5"), (12, 4, ["A3"], "s5")], barre=[(0, 7), (8, 0)], dyn=[],
             anm="wie Takt 29 (C.7ª)"),
    68: dict(o=[(0, 0.5, ["D#5"], "v"), (0.5, 3.5, ["E5"], "s2"), (4, 4, ["F#5"], "s2"),
                (8, 1, ["D4"]), (9, 1, ["A4"]), (10, 1, ["C5"]), (11, 1, ["F#5"]),
                (12, 1, ["A5"]), (13, 1, ["C6"]), (14, 1.5, ["Eb6"]), (15.5, 0.5, ["D6"])],
             m=[(2, 2, ["A4", "D5"], "s4 s2"), (6, 2, ["A4", "C5"], "s4 s3")],
             u=[(0, 8, ["D3"])], barre=[(8, 5)], dyn=[], anm="wie Takt 30 (C.5ª, Fermate ueber Eb6)"),
    # System 6
    69: dict(o=[(0, 0.5, ["C6"], "v"), (0.5, 0.5, ["D6"], "v L"), (1, 1, ["C6"], "L"), (2, 2, ["G5", "Bb5"]),
                (4, 2, ["A5"]), (6, 2, ["E5", "G5"]),
                (8, 1, ["Bb5"]), (9, 1, ["A5"], "L"), (10, 1, ["D6"]), (11, 1, ["C#6"], "L"),
                (12, 1, ["E6"]), (13, 1, ["D6"], "L"), (14, 1, ["F6"]), (15, 1, ["E6"], "L")],
             u=[(0, 4, ["G4"]), (4, 4, ["Bb4"]), (8, 8, ["A3"])], barre=[(4, 3)], dyn=[], anm="wie Takt 21 (C.3ª, acel.)"),
    70: dict(o=[(0, 1, ["G6"]), (1, 1, ["E6"], "L"), (2, 1, ["D6"]), (3, 1, ["C#6"], "L"),
                (4, 1, ["E6"]), (5, 1, ["D6"], "L"), (6, 1, ["Bb5"]), (7, 1, ["A5"], "L"),
                (8, 1, ["C6"]), (9, 1, ["Bb5"], "L"), (10, 1, ["G5"], "s2"), (11, 1, ["E5"], "L"),
                (12, 1, ["D5"]), (13, 1, ["Bb4"]), (14, 1, ["C#5"]), (15, 1, ["A4"])],
             u=[(0, 12, ["A3"]), (14, 2, ["A3"])], dyn=[],
             anm="wie Takt 22 (ten.), hier Bogen G5–E5; A3 punktierte Halbe, Achtelpause, A3 Achtel"),
    # System 7
    71: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             dyn=[], anm="wie Takt 23 (vor F4 ein Höflichkeits-♮)"),
    72: dict(u=[(0, 4, ["D3"]), (4, 4, ["Bb3"]), (8, 4, ["Eb3"]), (12, 4, ["A3"])],
             m=[(2, 2, ["F4", "D5"]), (6, 2, ["F4", "D5"]), (10, 2, ["G4", "Eb5"]), (14, 2, ["E4", "A4", "C#5"])],
             dyn=[], anm="wie Takt 24; „rit.“, Fermate ueber dem letzten Akkord (Dauer nicht verlaengert)"),
    73: dict(o=[(0, 8, ["D3", "A3", "D4"], "o12"), (8, 8, ["D4", "F5", "A5", "D6"], "s4")], dyn=[],
             anm="„ar.“ mit „12“: Flageoletts am 12. Bund der drei tiefen leeren Saiten (halbe); dann D4 (leer, "
                 "Kreis 0) mit F5 A5 D6 als halbe mit Fermaten oben und unten; Schlussstrich"),
}


# --- Agogik (SPT-6b, S267): keine frei liegende Aufnahme (Bericht 53); Tafel nach AG4 a / AG6 a, Faktoren zum Grundtempo
# ♩ = 72: acel. Rampe auf 1,29; ritar. / rit. Rampe auf 0,60 des Tempos davor; molto rit. und das Schluss-rit. 0,43;
# Fermate ueber einer Note: die Note dauert x 1,28, die Zeit dazu liegt bis zum naechsten Einsatz (hier immer das Ende
# der Note: Faktor 1 / 1,28 = 0,781). Gegen die Ausgabe (Seiten 2-4) gelesen in S267: nach acel. Takt 31 kein a tempo
# (das ritar. Takt 34 fuehrt zurueck, a tempo Takt 35), nach acel. Takt 69 kein a tempo (rit. Takt 72, Schluss); Takt 37
# traegt kein ritar. (Vermerk in `anm` berichtigt); nach molto rit. Takt 60 beginnt Takt 61 die Reprise ohne gedrucktes
# a tempo — von Claude als a tempo gesetzt; rit. Takt 52 unter Schlag 4, ritar. Takt 34 ab Schlag 3, molto rit. Takt 60
# ab dem Takt, rit. Takt 72 ab Schlag 3.
TAKTE[12]["agogik"] = [(0, 0.781), (8, 1.0)]
TAKTE[20]["agogik"] = [(14, 0.781), (15.5, 1.0)]
TAKTE[21]["agogik"] = [(8, 1.0)]
TAKTE[23]["agogik"] = [(0, 1.29, 3), (0, 1.0)]
TAKTE[30]["agogik"] = [(14, 0.781), (15.5, 1.0)]
TAKTE[31]["agogik"] = [(8, 1.0)]
TAKTE[33]["agogik"] = [(0, 1.29, 3)]
TAKTE[34]["agogik"] = [(8, 1.29)]
TAKTE[35]["agogik"] = [(0, 0.774, 3), (0, 1.0)]
TAKTE[52]["agogik"] = [(12, 1.0)]
TAKTE[53]["agogik"] = [(0, 0.60, 3), (0, 1.0)]
TAKTE[58]["agogik"] = [(14, 0.781), (15.5, 1.0)]
TAKTE[59]["agogik"] = [(12, 0.781), (15, 1.0)]
TAKTE[60]["agogik"] = [(0, 1.0)]
TAKTE[61]["agogik"] = [(0, 0.43, 3), (0, 1.0)]
TAKTE[68]["agogik"] = [(14, 0.781), (15.5, 1.0)]
TAKTE[69]["agogik"] = [(8, 1.0)]
TAKTE[71]["agogik"] = [(0, 1.29, 3)]
TAKTE[72]["agogik"] = [(8, 1.29), (14, 0.555, 3), (14, 0.433)]
TAKTE[73]["agogik"] = [(0, 0.555), (8, 0.433)]
