"""Impromptu op. 86 (Gabriel Fauré, 1904) fuer Harfe als Daten (Teilplan GS-5, S255; Spielweisen_Konzept §5, GS3 a,
GS11 a). Quelle: Durand & Fils 1904, Plate D. & F. 6428 (spaeterer Abzug Durand & Cie), Scan archive.org
`impromptupourlah01faur`, abgelegt unter `…\\cmake\\quellen\\ganze-stuecke\\` (SHA256SUMS). Gemeinfrei.

Gelesen nach GS11 a: Notenerkennung mit Audiveris 5.11.0 (`musicxml_bars.py`), Takt fuer Takt am Scan berichtigt und
mit der Rueckprojektion `check_image_bars.py` gegen das Notenbild geprueft (Abgleich Lage fuer Lage mit den erkannten
Koepfen). **Stand: das ganze Stueck, Seiten 1–13 (Takte 1–207), gelesen und geprueft (Seiten 4–10 in S256, 11–13 in
S257).** Ab Seite 5 zaehlt die Erkennung drei Stummel-Takte in den Kadenzlaeufen mit: echter Takt n = Takt n + 3 der
Erkennung ab Takt 92 (die Rueckprojektion ueberspringt die Stummel selbst). Ab Takt 186 (Molto slargando) steht das
Stueck im 4/4-Takt: diese Takte tragen `takte` = 4/3 (16 Schritte). Unsicher (in `anm`): Zeit der Triolen in den
Takten 43 und 48; Takt 53 Arpeggio als Zweiunddreissigstel ab beat 2; Kadenzlaeufe (86/87, 90/91, 93, 172) nach N8 a
gleichmaessig; die Laeufe 129, 141, 144, 147, 150, 152 (Zeit des Spitzentons, die Erkennung zaehlt diese Takte falsch);
Takt 167 oberster Ton Ab5; die Arpeggien der Takte 188, 190, 192 und die Laeufe 200, 201 (ohne Mass, nach N8 a
gleichmaessig genaehert); Takt 207 die Klammer mit G ueber dem Schlussakkord (wohl *gauche*, S259). Ueber den Taktstrich
gebundene Toene (Takte 54/55, 56/57, links 174/175 und 176/177) stehen als eine laengere Note im ersten Takt.
`8va` = {Feld: Oktaven} fuer Stellen unter 8va (Takte 26–29 rechts, 184, 185); Zeichen "^" = marcato.
Dynamik vorlaeufig (Gabeln ueber
mehrere Takte als „cresc.“ je Takt). Pedale der Harfe: `ped` die gedruckten Wechsel, am Ende `DES_DUR` (Anfang) und
`ERGAENZT` (die nicht gedruckten, nach GS12-1 a, Vermerk „ergaenzt“; S259). Die Ausgabe traegt kein Daempfzeichen
(GS-5-6): jede Note klingt nach GS14 a (*Let ring*).

Einheiten: Schritte zu je einem Sechzehntel; ein 3/4-Takt hat 12 Schritte. Je Takt `rh` (oberes System), `lh`
(unteres) = Liste (Anfang, Dauer, [Tonnamen geschrieben, mit Vorzeichen wie gemeint], Zeichen, System): Zeichen ist ein
Text aus ">" (Akzent) und "o" (Flageolett: geschrieben, klingt eine Oktave hoeher); System "oben" / "unten", wo eine
Hand im anderen System steht. `ped` = Pedalwechsel der Harfe nach der Ausgabe (Liste (Anfang, "Ré♭ Fa♮" ...)),
`dyn` wie in `nocturne_op9_2.py`, `anm` = Bemerkungen zur Lesung.
"""

BARS = {
    1: dict(rh=[(0, 4, ["Db4", "F4", "Ab4"]), (4, 4, ["F4", "Ab4", "Db5", "F5"]), (8, 4, ["Db4", "F4", "Ab4", "Db5"])],
            lh=[(0, 4, ["Db2", "Db3", "F3", "Ab2", "Ab3"]), (4, 4, ["F2", "Ab2", "Db3", "Ab3"]),
                (8, 4, ["Ab2", "Db3", "F3", "Ab3"])],
            ped=[], dyn=[(0, "ff")]),
    2: dict(rh=[(0, 4, ["Eb4", "Gb4", "Bb4", "Eb5"]), (4, 4, ["Db4", "Eb4", "Gb4"]), (8, 4, ["Db4", "Gb4", "Ab4"])],
            lh=[(0, 4, ["Db3", "Gb3", "Bb3", "Db4"]), (4, 4, ["Bb2", "Db3", "Eb3", "Gb3"]),
                (8, 4, ["Ab2", "Db3", "Eb3", "Gb3", "Ab3"])],
            ped=[], dyn=[]),
    3: dict(rh=[(0, 4, ["Db4", "F4", "Ab4"]), (4, 4, ["F4", "Ab4", "Db5", "Ab5"]), (8, 4, ["F4", "Ab4", "Db5", "F5"])],
            lh=[(0, 4, ["Db2", "Db3", "F3", "Ab2", "Ab3"]), (4, 4, ["F2", "Ab2", "Db3", "Ab3"]),
                (8, 4, ["Ab2", "Db3", "F3", "Ab3"])],
            ped=[], dyn=[]),
    4: dict(rh=[(0, 4, ["Gb4", "Bb4", "Eb5", "Gb5"]), (4, 4, ["Eb4", "Gb4", "Bb4", "Eb5"]),
                (8, 4, ["F4", "Ab4", "Eb5", "F5"])],
            lh=[(0, 4, ["Db3", "Gb3", "Bb3", "Db4"]), (4, 4, ["Db3", "Eb3", "Gb3", "Bb3"]),
                (8, 4, ["Cb3", "F3", "Ab3", "Eb4"])],
            ped=[], dyn=[], anm="beat 2 rechts drei Toene von Hand (Erkennung nur Eb5)"),
    5: dict(rh=[(0, 4, ["F4", "Ab4", "D5", "F5"]), (4, 4, ["Gb4", "Bb4", "Eb5", "Gb5"]),
                (8, 4, ["Ab4", "Eb5", "Gb5", "Ab5"])],
            lh=[(0, 4, ["Bb2", "F3", "Bb3", "D4"]), (4, 4, ["Eb3", "Gb3", "Bb3", "Eb4"]),
                (8, 4, ["Cb3", "Gb3", "Ab3", "Eb4"])],
            ped=[], dyn=[], anm="beat 2 rechts drei Toene, beat 3 links Cb3 und Eb4 von Hand"),
    6: dict(rh=[(0, 4, ["Ab4", "Db5", "F5", "Ab5"]), (4, 4, ["Bb4", "Db5", "F5", "Bb5"]),
                (8, 4, ["Eb4", "Ab4", "C5", "Eb5", "Ab5", "C6"])],
            lh=[(0, 4, ["Db3", "Ab3", "Cb4", "F4"]), (4, 4, ["Gb3", "Bb3", "Db4", "F4"]), (8, 4, ["Gb3", "C4"])],
            ped=[], dyn=[(0, ">")], anm="beat 3 rechts C5, Ab5, C6 von Hand"),
    7: dict(rh=[(0, 4, ["Eb4", "A4", "C5", "Eb5", "A5", "C6"]), (4, 4, ["Db4", "Db5", "F5", "Bb5", "Db6"]),
                (8, 4, ["Db4", "F4", "Db5", "F5", "Ab5", "Db6"])],
            lh=[(0, 4, ["F3", "C4"]), (4, 4, ["Bb2", "F3", "Bb3"]), (8, 4, ["Db3", "Ab3"])],
            ped=[], dyn=[]),
    8: dict(rh=[(0, 4, ["Eb4", "Db5", "Eb5", "G5", "Db6"]), (4, 4, ["F4", "C5", "F5", "Ab5", "C6"]),
                (8, 4, ["Db4", "Eb4", "Bb4", "Db5", "Eb5", "Bb5"])],
            lh=[(0, 4, ["C3", "G3", "Bb3"]), (4, 4, ["Db3", "Ab3", "C4"]), (8, 4, ["Eb3", "G3"])],
            ped=[], dyn=[]),
    9: dict(rh=[(0, 4, ["Eb4", "Ab4", "C5", "Ab5"]),
                (5, 1, ["Ab5"]), (6, 1, ["Cb5", "Fb5"]), (7, 1, ["Ab5"]),
                (9, 1, ["Fb5"]), (10, 1, ["Ab4", "Cb5"]), (11, 1, ["Fb5"])],
            lh=[(0, 4, ["Ab2", "Eb3", "Ab3", "C4"]), (4, 4, ["Ab2"], "o"), (8, 4, ["Cb3"], "o")],
            ped=[], dyn=[(4, "p")]),
    10: dict(rh=[(1, 1, ["Gb5"]), (2, 1, ["Bbb4", "Db5"]), (3, 1, ["Gb5"]),
                 (4, 4, ["Db4", "Gb4"]), (8, 4, ["Db4", "Eb4", "Ab4"])],
             lh=[(0, 4, ["Fb3"], "o"), (4, 4, ["Bbb2", "Db3", "Eb3", "Gb3"]), (8, 4, ["Ab2", "Db3", "Eb3", "Gb3", "Ab3"])],
             ped=[], dyn=[(4, "f")], anm="Takte 10 ff. Rhythmus von Hand (Erkennung ohne Sechzehntelpausen)"),
    11: dict(rh=[(0, 4, ["Db4", "F4", "Ab4"]),
                 (5, 1, ["Cb6"]), (6, 1, ["Fb5", "Ab5"]), (7, 1, ["Cb6"]),
                 (9, 1, ["Ab5"]), (10, 1, ["Cb5", "Fb5"]), (11, 1, ["Ab5"])],
             lh=[(0, 4, ["Db2", "Ab2", "Db3", "F3", "Ab3"]), (4, 4, ["Ab3"], "o"), (8, 4, ["Cb3"], "o")],
             ped=[], dyn=[(4, "p")],
             anm="beat 1 wie Takt 1, ♮ vor F4 und F3 hebt das Fb aus Takt 10 auf (Hoeflichkeit); Fb5 ergaenzt"),
    12: dict(rh=[(1, 1, ["Bbb5"]), (2, 1, ["Db5", "Gb5"]), (3, 1, ["Bbb5"]),
                 (4, 4, ["Db4", "Gb4", "Db5", "Gb5"]), (8, 4, ["Db4", "Ab4", "Db5", "Gb5", "Ab5"])],
             lh=[(0, 4, ["Fb3"], "o"), (4, 4, ["Bbb2", "Eb3", "Gb3"]), (8, 4, ["Ab2", "Eb3", "Gb3"])],
             ped=[], dyn=[(4, "f")]),
    13: dict(rh=[(0, 4, ["F4", "Ab4", "Db5", "F5", "Ab5"]),
                 (5, 1, ["Cb6"]), (6, 1, ["Eb5", "Gb5"]), (7, 1, ["Cb6"]),
                 (9, 1, ["Db6"]), (10, 1, ["F5", "Ab5"]), (11, 1, ["Db6"])],
             lh=[(0, 4, ["Db3", "Ab3"]), (4, 4, ["Ab3"], "o"), (8, 4, ["Cb4"], "o")],
             ped=[], dyn=[(4, "p")]),
    14: dict(rh=[(1, 1, ["Db6"]), (2, 1, ["Gb5", "Bb5"]), (3, 1, ["Db6"]),
                 (5, 1, ["Eb6"]), (6, 1, ["Gb5", "Bb5"]), (7, 1, ["Eb6"]),
                 (9, 1, ["F6"]), (10, 1, ["A5", "Eb6"]), (11, 1, ["F6"])],
             lh=[(0, 4, ["Bb3"], "o"), (4, 4, ["Db4"], "o", "oben"), (8, 4, ["C4"], "o", "oben")],
             ped=[], dyn=[(0, "cresc.")], anm="C4 mit ♮ (hebt das Cb4 aus Takt 13 auf)"),
    15: dict(rh=[(1, 1, ["F6"]), (2, 1, ["Ab5", "D6"]), (3, 1, ["F6"]),
                 (5, 1, ["Gb6"]), (6, 1, ["Bb5", "Eb6"]), (7, 1, ["Gb6"]),
                 (9, 1, ["Gb6"]), (10, 1, ["Bb5", "Db6"]), (11, 1, ["Gb6"])],
             lh=[(0, 4, ["Bb3"], "o"), (4, 4, ["Eb3"], "o"), (8, 4, ["Gb3"], "o")],
             ped=[], dyn=[(0, "cresc.")], anm="beat 1 ♮ vor D6, ♭ vor Ab5; beat 3 ♭ vor Db6 (hebt D♮ auf)"),
    16: dict(rh=[(1, 1, ["Gb6"]), (2, 1, ["Ab5", "C6"]), (3, 1, ["Gb6"]),
                 (5, 1, ["F6"]), (6, 1, ["Bb5", "Db6"]), (7, 1, ["F6"]),
                 (9, 1, ["Eb6"]), (10, 1, ["Gb5", "Ab5"]), (11, 1, ["Eb6"])],
             lh=[(0, 4, ["F3"], "o"), (4, 4, ["Gb3"], "o"), (8, 4, ["Ab3"], "o")],
             ped=[], dyn=[(0, "cresc.")], anm="beat 3 Ab5 von Hand (Erkennung nur Gb5)"),
    17: dict(rh=[(0, 4, ["F5", "Db6"]),
                 (4, 4 / 3, ["Ab4", "Ab5"], ">"), (4 + 4 / 3, 4 / 3, ["Db5", "Eb5"]),
                 (8, 4 / 3, ["Ab4"], ">"), (8 + 4 / 3, 4 / 3, ["Db4", "Eb4"])],
             lh=[(0, 4, ["Db4"], "o"), (4 + 8 / 3, 4 / 3, ["Eb2", "Eb3"]),
                 (8, 4 / 3, ["Ab3"], ">"), (8 + 8 / 3, 4 / 3, ["Gb2", "Gb3"])],
             ped=[], dyn=[(4, "f")],
             anm="Triolen-Achtel; die Akzent-Noten Ab4 (rechts) und Ab3 (links) auf einem Hals durch beide Systeme"),
    # --- Seite 2 ---
    18: dict(rh=[(0, 4 / 3, ["Bb4"], ">"), (4 / 3, 4 / 3, ["Db4", "Ab4"]),
                 (4, 4 / 3, ["Ab4", "Ab5"], ">"), (4 + 4 / 3, 4 / 3, ["Db5", "Eb5"]),
                 (8, 4 / 3, ["Ab4"], ">"), (8 + 4 / 3, 4 / 3, ["Db4", "Eb4"])],
             lh=[(0, 4 / 3, ["Bb3"], ">"), (8 / 3, 4 / 3, ["F2", "F3"]),
                 (4 + 8 / 3, 4 / 3, ["Eb2", "Eb3"]),
                 (8, 4 / 3, ["Ab3"], ">"), (8 + 8 / 3, 4 / 3, ["Gb2", "Gb3"])],
             ped=[], dyn=[]),
    19: dict(rh=[(0, 4 / 3, ["Bb3", "Bb4"], ">"), (4 / 3, 4 / 3, ["Db4", "Ab4"]),
                 (4, 4 / 3, ["Ab4", "Ab5"], ">"), (4 + 4 / 3, 4 / 3, ["Db5", "Eb5"]),
                 (8, 4 / 3, ["Ab3", "Ab4"], ">"), (8 + 4 / 3, 4 / 3, ["Db4", "Eb4"])],
             lh=[(8 / 3, 4 / 3, ["F2", "F3"]), (4 + 8 / 3, 4 / 3, ["Eb2", "Eb3"]), (8 + 8 / 3, 4 / 3, ["Gb2", "Gb3"])],
             ped=[], dyn=[], anm="Bb3 und Ab3 jetzt rechts geschrieben (Hilfslinien), klingt wie Takt 18"),
    20: dict(rh=[(0, 4 / 3, ["Bb3", "Bb4"], ">"), (4 / 3, 4 / 3, ["Db4", "Ab4"]),
                 (4, 4 / 3, ["Bb3", "Bb4"], ">"), (4 + 4 / 3, 4 / 3, ["Db4", "F4"]),
                 (8, 4 / 3, ["C4", "C5"], ">"), (8 + 4 / 3, 4 / 3, ["Gb4", "Ab4"])],
             lh=[(8 / 3, 4 / 3, ["F2", "F3"]), (4 + 8 / 3, 4 / 3, ["Ab2", "Ab3"]), (8 + 8 / 3, 4 / 3, ["Ab2", "Ab3"])],
             ped=[], dyn=[]),
    21: dict(rh=[(0, 4 / 3, ["Db4", "Db5"], ">"), (4 / 3, 4 / 3, ["F4", "Ab4"]),
                 (4, 4, ["Ab4"], "^"),
                 (5, 1, ["F5"]), (6, 1, ["F4", "Db5"]), (7, 1, ["F5"]),
                 (9, 1, ["Db5"]), (10, 1, ["Db4", "F4"]), (11, 1, ["Db5"])],
             lh=[(8 / 3, 4 / 3, ["Db2", "Db3"]), (4, 4, ["Ab3"], "^"), (8, 4, ["Ab2", "Ab3"], "^")],
             ped=[], dyn=[(4, "f")],
             anm="ab beat 2 zwei Stimmen rechts: Viertel mit ^ (marcato) und Sechzehntel-Figur; Ab4/Ab3 auf einem Hals"),
    22: dict(rh=[(1, 1, ["Db5"]), (2, 1, ["Db4", "Gb4"]), (3, 1, ["Db5"]),
                 (4, 4, ["Ab4"], "^"),
                 (5, 1, ["C5"]), (6, 1, ["C4", "F4"]), (7, 1, ["C5"]),
                 (9, 1, ["F4"]), (10, 1, ["C4"]), (11, 1, ["F4"])],
             lh=[(0, 4, ["Bb2", "Bb3"], "^"), (4, 4, ["Ab3"], "^"), (8, 4, ["Ab2", "Ab3"], "^"), (10, 1, ["F3"])],
             ped=[], dyn=[], anm="C4 in beat 2 und 3 von Hand (Hilfslinie, nicht erkannt); F3 links im Hals der Figur"),
    23: dict(rh=[(1, 1, ["Eb4"]), (2, 1, ["Db4"]), (3, 1, ["Eb4"]),
                 (4, 4, ["Ab4"], "^"),
                 (5, 1, ["F4"]), (6, 1, ["Db4"]), (7, 1, ["F4"]),
                 (9, 1, ["Gb4"]), (10, 1, ["Db4"]), (11, 1, ["Gb4"])],
             lh=[(0, 4, ["Bb2", "Bb3"], "^"), (2, 1, ["Gb3"]), (4, 4, ["Ab3"], "^"), (6, 1, ["F3"]),
                 (8, 4, ["Ab2", "Ab3"], "^"), (10, 1, ["Gb3"])],
             ped=[], dyn=[], tempo="Poco rit. (beat 3)"),
    24: dict(rh=[(1, 1, ["Ab4"]), (2, 1, ["Db4"]), (3, 1, ["Ab4"]),
                 (5, 1, ["Bb4"]), (6, 1, ["Ab4"]), (7, 1, ["Bb4"]),
                 (9, 1, ["C5"]), (10, 1, ["C4", "Ab4"]), (11, 1, ["C5"])],
             lh=[(0, 4, ["Gb2", "Gb3"], "^"), (2, 1, ["Ab3"]), (4, 4, ["F2", "F3"], "^"), (6, 1, ["Bb3"]),
                 (8, 4, ["Eb2", "Eb3"], "^")],
             ped=[], dyn=[]),
    25: dict(rh=[(0, 4, ["Db4", "Ab4", "Db5"]),
                 (6, 0.5, ["Ab3"]), (6.5, 0.5, ["Db4"]), (7, 0.5, ["Eb4"]), (7.5, 0.5, ["F4"]),
                 (8.5, 0.5, ["Db4"]), (9, 0.5, ["Eb4"]), (9.5, 0.5, ["F4"]),
                 (10, 0.5, ["Ab4"]), (10.5, 0.5, ["Db5"]), (11, 0.5, ["Eb5"]), (11.5, 0.5, ["F5"])],
             lh=[(0, 4, ["Db2", "Ab2", "F3"]),
                 (4, 0.5, ["Ab2"]), (4.5, 0.5, ["Db3"]), (5, 0.5, ["Eb3"]), (5.5, 0.5, ["F3"]),
                 (8, 0.5, ["Ab3"])],
             ped=[], dyn=[(4, "f")], tempo="a Tempo (beat 2)",
             anm="ab beat 2 Zweiunddreissigstel, die Haende wechseln; links ab Taktende Violinschluessel"),
    26: dict(lh=[(0, 4, ["Ab4"]), (0.5, 0.5, ["Db5"]), (1, 0.5, ["Eb5"]), (1.5, 0.5, ["F5"]),
                 (4, 4, ["Bb4"]), (4.5, 0.5, ["Db5"]), (5, 0.5, ["Eb5"]), (5.5, 0.5, ["F5"]),
                 (8, 4, ["Gb4"]), (8.5, 0.5, ["Db5"]), (9, 0.5, ["Eb5"]), (9.5, 0.5, ["F5"])],
             rh=[(2, 2, ["Ab4"]), (2.5, 0.5, ["Db5"]), (3, 0.5, ["Eb5"]), (3.5, 0.5, ["F5"]),
                 (6, 2, ["Gb4"]), (6.5, 0.5, ["Db5"]), (7, 0.5, ["Eb5"]), (7.5, 0.5, ["F5"]),
                 (10, 2, ["Bb4"]), (10.5, 0.5, ["Db5"]), (11, 0.5, ["Eb5"]), (11.5, 0.5, ["F5"])],
             **{"8va": {"rh": 1}}, ped=[], dyn=[],
             anm="beide Systeme Violinschluessel, rechts 8va; der erste Ton jeder Gruppe gehalten (zweite Stimme)"),
    27: dict(lh=[(0, 4, ["Ab4"]), (0.5, 0.5, ["Db5"]), (1, 0.5, ["Eb5"]), (1.5, 0.5, ["F5"]),
                 (4, 4, ["C5"]), (4.5, 0.5, ["Db5"]), (5, 0.5, ["Eb5"]), (5.5, 0.5, ["F5"]),
                 (8, 4, ["Bb4"]), (8.5, 0.5, ["Db5"]), (9, 0.5, ["Eb5"]), (9.5, 0.5, ["F5"])],
             rh=[(2, 2, ["Ab4"]), (2.5, 0.5, ["Db5"]), (3, 0.5, ["Eb5"]), (3.5, 0.5, ["F5"]),
                 (6, 2, ["Ab4"]), (6.5, 0.5, ["Db5"]), (7, 0.5, ["Eb5"]), (7.5, 0.5, ["F5"]),
                 (10, 2, ["Gb4"]), (10.5, 0.5, ["Db5"]), (11, 0.5, ["Eb5"]), (11.5, 0.5, ["F5"])],
             **{"8va": {"rh": 1}}, ped=[], dyn=[]),
    28: dict(lh=[(0, 4, ["Ab4"]), (0.5, 0.5, ["Db5"]), (1, 0.5, ["Eb5"]), (1.5, 0.5, ["F5"]),
                 (4, 4, ["Gb4"]), (4.5, 0.5, ["Db5"]), (5, 0.5, ["Eb5"]), (5.5, 0.5, ["F5"]),
                 (8, 4, ["Bb4"]), (8.5, 0.5, ["Db5"]), (9, 0.5, ["Eb5"]), (9.5, 0.5, ["F5"])],
             rh=[(2, 2, ["C5"]), (2.5, 0.5, ["Db5"]), (3, 0.5, ["Eb5"]), (3.5, 0.5, ["F5"]),
                 (6, 2, ["Bb4"]), (6.5, 0.5, ["Db5"]), (7, 0.5, ["Eb5"]), (7.5, 0.5, ["F5"]),
                 (10, 2, ["Gb4"]), (10.5, 0.5, ["Db5"]), (11, 0.5, ["Eb5"]), (11.5, 0.5, ["F5"])],
             **{"8va": {"rh": 1}}, ped=[], dyn=[(0, "dim.")]),
    29: dict(lh=[(0, 0.5, ["Ab4"]), (0.5, 0.5, ["Db5"]), (1, 0.5, ["F5"]), (1.5, 0.5, ["Ab5"])],
             rh=[(2, 0.5, ["Db5"]), (2.5, 0.5, ["F5"]), (3, 0.5, ["Ab5"]), (3.5, 1, ["C6"]),
                 (4.5, 0.5, ["Bb5"]), (5, 0.5, ["Ab5"]), (5.5, 0.5, ["G5"]),
                 (6, 0.5, ["Eb5"]), (6.5, 0.5, ["Db5"]), (7, 0.5, ["Bb4"]), (7.5, 0.5, ["Eb4"]),
                 (8, 0.5, ["G5"]), (8.5, 0.5, ["F5"]), (9, 0.5, ["Eb5"]), (9.5, 0.5, ["Db5"]),
                 (10, 0.5, ["Ab5"]), (10.5, 0.5, ["F5"]), (11, 0.5, ["Db5"]), (11.5, 0.5, ["Ab4"])],
             **{"8va": {"rh": 1}}, ped=[], dyn=[(0, "mf"), (2, "dim.")],
             anm="Bogen Db6 -> C6 (wie Takte 30, 31); ♮ vor G5 gilt im ganzen Takt; sempre dim."),
}

# Takt 29: der vierte Ton der zweiten Gruppe ist Db6 mit Bogen zum C6 (Erkennung sah ihn nicht; Takte 30 und 31 zeigen
# dieselbe Figur mit Db / C, dort beide erkannt)
BARS[29]["rh"][3] = (3.5, 0.5, ["Db6"])
BARS[29]["rh"].insert(4, (4, 0.5, ["C6"]))

BARS.update({
    # --- Seite 3 ---
    30: dict(lh=[(0, 0.5, ["Ab3"])],
             rh=[(0.5, 0.5, ["Db4"]), (1, 0.5, ["F4"]), (1.5, 0.5, ["Ab4"]),
                 (2, 0.5, ["Db5"]), (2.5, 0.5, ["F5"]), (3, 0.5, ["Ab5"]), (3.5, 0.5, ["Db6"]),
                 (4, 0.5, ["C6"]), (4.5, 0.5, ["Bb5"]), (5, 0.5, ["Ab5"]), (5.5, 0.5, ["G5"]),
                 (6, 0.5, ["Eb5"]), (6.5, 0.5, ["Db5"]), (7, 0.5, ["Bb4"]), (7.5, 0.5, ["Eb4"]),
                 (8, 0.5, ["G5"]), (8.5, 0.5, ["F5"]), (9, 0.5, ["Eb5"]), (9.5, 0.5, ["Db5"]),
                 (10, 0.5, ["Ab5"]), (10.5, 0.5, ["F5"]), (11, 0.5, ["Db5"]), (11.5, 0.5, ["Ab4"])],
             ped=[], dyn=[(0, "dim.")], anm="wie Takt 29 eine Oktave tiefer, ohne 8va; die erste Gruppe beginnt links"),
    31: dict(lh=[(0, 0.5, ["Ab2"]), (0.5, 0.5, ["Db3"]), (1, 0.5, ["F3"]), (1.5, 0.5, ["Ab3"]),
                 (7, 0.5, ["Bb3"]), (7.5, 0.5, ["Eb3"]),
                 (10 + 4 / 3, 1 / 3, ["Ab3"]), (10 + 5 / 3, 1 / 3, ["F3"]), (12 - 1 / 3, 1 / 3, ["Ab2"])],
             rh=[(2, 0.5, ["Db4"]), (2.5, 0.5, ["F4"]), (3, 0.5, ["Ab4"]), (3.5, 0.5, ["Db5"]),
                 (4, 0.5, ["C5"]), (4.5, 0.5, ["Bb4"]), (5, 0.5, ["Ab4"]), (5.5, 0.5, ["G4"]),
                 (6, 0.5, ["Eb4"]), (6.5, 0.5, ["Db4"]),
                 (8, 0.5, ["G4"]), (8.5, 0.5, ["F4"]), (9, 0.5, ["Eb4"]), (9.5, 0.5, ["Db4"]),
                 (10, 1 / 3, ["Ab4"]), (10 + 1 / 3, 1 / 3, ["F4"]), (10 + 2 / 3, 1 / 3, ["Db4"])],
             ped=[], dyn=[(0, "dim.")],
             anm="die letzte Gruppe sechs Toene (Ab4 F4 Db4 | Ab3 F3 Ab2) in der Zeit von vier, gleichmaessig"),
})

# Takt 32 „perdendosi“: Lauf ueber beide Systeme, mit den Pedalen Sol♯ Do♯ (Ges = Fis… : Ab/G♯, Db/C♯ klingen doppelt).
# Die Gruppen tragen 18 / 17 / 23 Stellen — kein Mass im 3/4; nach N8 a gleichmaessig ueber den Takt verteilt.
_RUN32 = (["Ab2", "Bb2", "Db3", "Db3", "Eb3", "F3", "Ab3", "Ab3", "Bb3"],  # links
           ["Db4", "Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5"],  # rechts
           ["F3", "Ab3", "Ab3", "Bb3"],  # links
           ["Db4", "Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5", "Db5", "Eb5", "F5", "Ab5", "Ab5"],  # rechts
           ["Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5", "Db5", "Eb5", "F5", "Ab5", "Ab5", "Bb5", "Db6", "Db6", "Eb6",
            "F6"],  # rechts
           ["Ab5", "Ab5", "Bb5", "Db6", "Db6", "Eb6"])  # rechts unter 8va (geschrieben)
_sequence = [("lh", t) for t in _RUN32[0]] + [("rh", t) for t in _RUN32[1]] + [("lh", t) for t in _RUN32[2]] \
    + [("rh", t) for t in _RUN32[3]] + [("rh", t) for t in _RUN32[4]] + [("rh8", t) for t in _RUN32[5]]
_step = 12 / (len(_sequence) + 1)  # die erste Stelle ist die Pause ueber dem Db2
_t32 = dict(lh=[(0, 12, ["Db2"])], rh=[], ped=[(0, "Sol♯ Do♯")], dyn=[(0, "p"), (1, "dim.")],
            anm="perdendosi; Lauf gleichmaessig verteilt (N8 a); die letzten sechs rechts unter 8va")
for _i, (_h, _tone) in enumerate(_sequence, 1):
    if _h == "rh8":  # unter 8va: geschrieben, Zeichen "8" hebt beim Schreiben um die Oktave
        _t32["rh"].append((_i * _step, 2 * _step, [_tone], "8"))
        continue
    _t32[_h].append((_i * _step, 2 * _step, [_tone]))
BARS[32] = _t32

def _triplets(strike, tones, start=0):
    """Achteltriolen eines Schlags: Toene ab Triolenstelle `start` (0, 1, 2), je 4/3 Schritte."""
    return [(4 * strike + (start + i) * 4 / 3, 4 / 3, [t]) for i, t in enumerate(tones)]


# Meno mosso: links die Triolen-Figur (Pause, x, y | z, y, x | Pause, y, x), dazu ein tiefer Ton als punktierte Halbe
def _figure(a, b, c):
    return _triplets(0, [a, b], 1) + _triplets(1, [c, b, a]) + _triplets(2, [b, a], 1)


BARS[33] = dict(rh=[(0, 4, ["F6"])], lh=[(0, 4, ["Db4", "Ab4", "F5"]), (8, 4, ["F1", "F2", "Bb2", "Db3", "F3", "Bb3"])],
                 **{"8va": {"rh": 1}}, ped=[], dyn=[(0, "pp"), (8, "f")], tempo="Fermate auf beat 2; a Tempo ab beat 3",
                 anm="links beat 1 im Violinschluessel (Db4 Ab4 F5), beat 3 wieder Bassschluessel")

BARS.update({
    34: dict(rh=[],
             lh=[(0, 4, ["C3", "Eb3", "Gb3", "C4"]), (0, 8, ["Eb1", "Eb2"]), (4, 4, ["Bb2", "Bb3"]),
                 (8, 2, ["C3", "Eb3", "Bb3", "C4"]), (8, 4, ["Gb1", "Gb2"]), (10, 2, ["Db3", "Db4"])],
             ped=[], dyn=[(0, "f")], tempo="a Tempo"),
    35: dict(rh=[(0, 4, ["Eb4"]), (4, 2, ["Db4"]), (6, 2, ["C4"])],
             lh=[(0, 4, ["Eb3", "F3", "Bb3"]), (0, 8, ["Bb1", "Bb2"]), (4, 2, ["Db3"]), (6, 2, ["C3"]),
                 (8, 4, ["F1", "F2", "Bb2", "Db3", "F3", "Bb3"])],
             ped=[], dyn=[], anm="beat 3 links Bb2 Db3 F3 von Hand (Erkennung nur Bb3, F1, F2)"),
    36: dict(rh=[(4, 4, ["Eb4"]), (8, 2, ["Db4"]), (10, 2, ["F4"])],
             lh=[(0, 4, ["C3", "Eb3", "Gb3", "C4"]), (0, 8, ["Eb1", "Eb2"]), (4, 4, ["Eb3"]),
                 (8, 2, ["Db3", "F3", "Bb3"]), (8, 4, ["F1", "F2"]), (10, 2, ["F3"])],
             ped=[], dyn=[]),
    37: dict(rh=[(0, 4, ["Db4", "F4", "G4"]), (4, 8, ["C4", "F4", "A4"])],
             lh=[(0, 4, ["Bb1", "Bb2", "G3"]), (4, 8, ["F1", "F2", "A3"])],
             ped=[(12, "Sol♭")], dyn=[], anm="♮ vor G4, G3, A4, A3; A4 von Hand; (Sol♭) am Taktende"),
    38: dict(rh=[], lh=_figure("Eb3", "A3", "Eb4"), ped=[], dyn=[(0, "p")], tempo="Meno mosso, a piacere"),
    39: dict(rh=[], lh=[(0, 12, ["F2"])] + _figure("Eb3", "A3", "Eb4"), ped=[], dyn=[]),
    40: dict(rh=[(0, 4, ["Eb5"]), (4, 4, ["Db5"]), (8, 4, ["C5"])],
             lh=[(0, 12, ["F2"])] + _figure("Eb3", "A3", "Eb4"), ped=[], dyn=[], anm="dolce"),
    41: dict(rh=[(0, 2, ["Bb4"]), (2, 2, ["Ab4"])] + _triplets(1, ["F4", "Eb4", "F4"]) + [(8, 2, ["Eb4"]), (10, 2, ["Db4"])],
             lh=[(0, 12, ["F2"])] + _figure("F3", "Ab3", "Db4"), ped=[], dyn=[]),
    42: dict(rh=[(2, 4, ["Cb4"]), (6, 4, ["Cb5"]), (10, 2, ["Bb4"])],
             lh=[(0, 12, ["F2"])] + _triplets(0, ["Eb3", "Gb3"], 1) + _triplets(1, ["Eb4", "Gb3", "Eb3"])
             + _triplets(2, ["Db4", "Gb3", "Eb3"]),
             ped=[], dyn=[(0, ">")]),
    43: dict(rh=[(0, 8, ["A4"])] + _triplets(1, ["A3", "Eb4", "Gb4"]),
             lh=_triplets(0, ["F2", "Eb3"], 1) + [(4, 4 / 3, ["A3"]), (8, 2, ["F4"]), (10, 2, ["C5"])],
             ped=[], dyn=[],
             anm="unsicher: Zeit der Triole rechts und des A♮3 links (beat 2); links ab beat 3 Violinschluessel"),
    44: dict(rh=_triplets(1, ["A5", "Eb6", "F6"]), lh=[(0, 2, ["Eb5"])],
             ped=[], dyn=[], tempo="Fermate auf beat 3", anm="♮ vor A5; links Violinschluessel, am Ende Bassschluessel"),
})

BARS.update({
    45: dict(rh=[(0, 4, ["Gb4", "Gb5"]), (4, 4, ["F4", "F5"]), (8, 4, ["Eb4", "Eb5"]), (8 + 8 / 3, 4 / 3, ["A4"], "", "oben")],
             lh=_triplets(0, ["F2", "Eb3"], 1) + _triplets(1, ["A3", "Eb3", "A3"]) + _triplets(2, ["A3"], 1),
             ped=[(0, "Do♭")], dyn=[],
             anm="die dritte Triole links endet mit A♮4 im oberen System; ♮ vor A3 gilt im Takt"),
    46: dict(rh=_triplets(0, ["Eb5", "Eb5", "Db5"]) + _triplets(1, ["Bb4", "Ab4", "Bb4"]) + [(8, 2, ["Ab4"]), (10, 2, ["Gb4"])],
             lh=[(0, 4, ["Fb2"])] + _triplets(0, ["Gb3", "Bb3"], 1) + _triplets(1, ["Db4", "Bb3", "Gb3"])
             + _triplets(2, ["Db4", "Bb3"], 1),
             ped=[], dyn=[], anm="(♭) ueber dem Ab4 (Hoeflichkeit nach A♮)"),
    47: dict(rh=[(2, 4, ["Gb3", "Gb4"]), (6, 4, ["Gb4", "Gb5"]), (10, 2, ["F4", "F5"])],
             lh=[(0, 4, ["Eb2"]), (2, 2, ["Eb3"])] + _triplets(1, ["Eb4", "Cb4", "Gb3"]) + _triplets(2, ["Db3", "Bb3"]),
             ped=[], dyn=[(4, ">")], anm="(♮) ueber F5"),
    48: dict(rh=[(0, 8, ["E4", "E5"])] + _triplets(2, ["E4", "Bb4", "Db5"]),
             lh=_triplets(0, ["C3", "Bb3", "G4"], 0) + [(4, 4, []), (8, 2, ["C5"]), (10, 2, ["G5"])],
             ped=[(0, "Fa♭")], dyn=[],
             anm="E♮ = Fb nach dem Pedal; links ab beat 3 Violinschluessel; unsicher: Zeit der Triole links"),
    49: dict(rh=_triplets(1, ["E5", "Bb5", "C6"], 0) + [(8, 4, ["C4", "F4"])],
             lh=[(0, 2, ["Bb5"]), (8, 4, ["C2", "C3", "F3", "Ab3"])],
             ped=[(0, "Fa♭"), (12, "♮")], dyn=[(8, "f")], tempo="Fermate auf beat 2; a Tempo ab beat 3",
             anm="Triole rechts unter 8va (Zeichen 8); Akkorde beat 3 von Hand (Erkennung sah sie nicht)"),
})
BARS[48]["lh"] = [e for e in BARS[48]["lh"] if e[2]]
BARS[49]["rh"][:3] = [(a, d, t, "8") for a, d, t in BARS[49]["rh"][:3]]

# --- Seite 4 (PDF-Seite 8, S256) ---
# Takt 53: nach dem Akkord ein Arpeggio in Zweiunddreissigsteln (kleine Koepfe) durch beide Systeme, jeder Ton mit
# Haltebogen in den hohlen Schlussakkord (Halbe ab beat 2) — als Lauf ab beat 2, jeder Ton klingt bis zum Taktende.
_ARP53 = [("lh", t) for t in ("C2", "G2", "C3", "E3", "G3", "C4")] + [("rh", t) for t in ("E4", "G4", "C5", "E5")]
_t53 = dict(rh=[(0, 4, ["D4", "F4", "Ab4", "D5"])], lh=[(0, 4, ["F2", "F3"])],
            ped=[(12, "Sol♭ Ré♭")], dyn=[],
            anm="Arpeggio C-Dur (E♮ und G♮ wie gemeint; G2, G3 ohne Zeichen, das G♮ des Pedals gilt) als "
                "Zweiunddreissigstel ab beat 2, alle Toene gebunden bis Taktende; E5 nur im Schlussakkord")
for _i, (_h, _tone) in enumerate(_ARP53):
    _t53[_h].append((4 + _i / 2, 12 - (4 + _i / 2), [_tone]))

BARS.update({
    50: dict(rh=[(0, 4, ["Db4", "G4"]), (4, 4, ["F4"]), (8, 2, ["F4", "G4"]), (10, 2, ["Ab4"])],
             lh=[(0, 8, ["Bb1", "Bb2"]), (0, 4, ["G3", "Bb3"]), (4, 4, ["F3"]), (8, 4, ["Db2", "Db3"]),
                 (8, 2, ["G3", "Bb3"]), (10, 2, ["Ab3"])],
             ped=[], dyn=[],
             anm="♮ vor G4 und G3 gilt im Takt; beat 1 rechts Db4 G4 von Hand (Erkennung sah ihn nicht); die Achtel "
                 "in beat 3 auf einem Hals durch beide Systeme"),
    51: dict(rh=[(0, 4, ["F4", "Bb4"]), (4, 2, ["Ab4"]), (6, 2, ["G4"]), (8, 4, ["C4", "F4"])],
             lh=[(0, 8, ["F1", "F2"]), (0, 4, ["Bb3", "C4"]), (4, 2, ["Ab3"]), (6, 2, ["G3"]),
                 (8, 4, ["C2", "C3", "F3", "Ab3"])],
             ped=[], dyn=[], anm="beat 3 links F3 von Hand (Erkennung nur Ab3)"),
    52: dict(rh=[(0, 4, ["Db4", "G4"]), (4, 4, ["Bb4"]), (8, 2, ["C4", "F4", "Ab4"]), (10, 2, ["C4", "C5"])],
             lh=[(0, 8, ["Bb1", "Bb2"]), (0, 4, ["G3", "Bb3"]), (4, 4, ["Bb3"]), (8, 4, ["C2", "C3"]),
                 (8, 2, ["Ab3"])],
             ped=[], dyn=[]),
    53: _t53,
    54: dict(rh=[(0, 4, ["Db5", "Db6"]), (4, 4, ["C5", "C6"]), (8, 4, ["Bb4"]), (8, 6, ["Bb5"]), (10, 2, ["Db5"])],
             lh=[(4 / 3, 4 / 3, ["C3"]), (8 / 3, 4 / 3, ["Bb3"]), (4, 2, ["E4"]), (6, 2, ["Db4"])],
             ped=[(4, "Fa♮")], dyn=[(0, "p")],
             anm="Bb5 mit Haltebogen in Takt 55 (dort nicht neu angeschlagen); links Triole mit Achtelpause, "
                 "E♮4 mit Hilfslinie"),
    55: dict(rh=[(2, 2, ["Ab5"]), (4, 4 / 3, ["F5"]), (4 + 4 / 3, 4 / 3, ["Eb5"]), (4 + 8 / 3, 4 / 3, ["F5"]),
                 (8, 2, ["Eb5"]), (10, 2, ["Db5"])],
             lh=[(0, 4 / 3, ["Cb3"]), (4 / 3, 4 / 3, ["F3"]), (8 / 3, 4 / 3, ["Db4"]), (4, 8, ["Ab4"], "^")],
             ped=[(0, "Do♭ Mi♭")], dyn=[],
             anm="links ab beat 2 Violinschluessel: Ab4 als Halbe mit marcato (Erkennung las es im Bassschluessel)"),
    56: dict(rh=[(0, 4, ["Cb5", "Cb6"]), (4, 4, ["Bb4", "Bb5"]), (8, 4, ["Ab4"]), (8, 6, ["Ab5"]), (10, 2, ["Cb5"])],
             lh=[(4 / 3, 4 / 3, ["Bb2"]), (8 / 3, 4 / 3, ["Ab3"]), (4, 2, ["D4"]), (6, 2, ["Cb4"])],
             ped=[(0, "Ré♮")], dyn=[], anm="Ab5 mit Haltebogen in Takt 57"),
    57: dict(rh=[(2, 2, ["Gb5"]), (4, 4 / 3, ["Eb5"]), (4 + 4 / 3, 4 / 3, ["Db5"]), (4 + 8 / 3, 4 / 3, ["Eb5"]),
                 (8, 2, ["Db5"]), (10, 2, ["Cb5"])],
             lh=[(0, 4 / 3, ["Bbb2"]), (4 / 3, 4 / 3, ["Eb3"]), (8 / 3, 4 / 3, ["Cb4"]), (4, 8, ["Gb4"], "^")],
             ped=[(0, "La♮ Ré♭"), (8, "La♭")], dyn=[],
             anm="Bbb2 = A♮2 (Pedal La♮); links ab beat 2 Violinschluessel"),
    58: dict(rh=[(2, 4, ["Cb4", "Cb5"]), (6, 4, ["Cb5", "Cb6"]), (10, 2, ["Bb4", "Bb5"])]
             + _triplets(1, ["Fb4", "Ab4", "Fb4"]) + _triplets(2, ["Eb4"]),
             lh=[(0, 4 / 3, ["Ab2"]), (8 / 3, 4 / 3, ["Ab3"]), (8 + 4 / 3, 4 / 3, ["Bb3"]), (8 + 8 / 3, 4 / 3, ["Gb3"])],
             ped=[(8, "Fa♮")], dyn=[(0, "cresc."), (6, "dim.")],
             anm="oben synkopiert (Achtelpause, Viertel, Viertel, Achtel); die Triole in beat 3 beginnt mit Eb4 im "
                 "oberen System und geht links weiter; Gabeln < >"),
    # --- System 3 ---
    59: dict(rh=[(0, 8, ["A4", "A5"]), (2, 2, ["Gb5"])] + _triplets(1, ["Eb5", "Db5", "Eb5"])
             + [(8, 8 / 3, ["Db5"]), (8 + 8 / 3, 4 / 3, ["C5"])],
             lh=[(0, 4 / 3, ["F2"]), (4 / 3, 4 / 3, ["Eb3"]), (8 / 3, 4 / 3, ["A3"]), (6, 2, ["Eb4"]), (10, 2, ["A3"])],
             ped=[(0, "La♮ Do♮")], dyn=[], anm="A4/A5 hohl (Halbe); beat 3 rechts Triole Viertel + Achtel"),
    60: dict(rh=[(0, 12, ["Bbb4", "Bbb5"], ">"), (2, 2, ["Db5"])] + _triplets(1, ["Bbb4", "Gb4", "Bbb4"])
             + [(8, 8 / 3, ["Cb5"]), (8 + 8 / 3, 4 / 3, ["Bbb4"])],
             lh=[(0, 4 / 3, ["Eb2"]), (4 / 3, 4 / 3, ["Db3"]), (8 / 3, 4 / 3, ["Gb3"]), (6, 2, ["Db4"]), (10, 2, ["Gb3"])],
             ped=[(0, "Do♭")], dyn=[(8, "dim.")], anm="punktierte Halbe Bbb4/Bbb5 mit Akzent"),
    61: dict(rh=[(0, 12, ["Bbb4", "Bbb5"], ">"), (2, 2, ["Bbb4"])] + _triplets(1, ["Gb4", "F4", "Gb4"])
             + [(8, 8 / 3, ["F4"]), (8 + 8 / 3, 4 / 3, ["Eb4"])],
             lh=[(0, 4 / 3, ["Cb3"]), (4 / 3, 4 / 3, ["Gb3"]), (8 / 3, 4 / 3, ["Eb4"]), (6, 2, ["Bbb3"]), (10, 2, ["Cb3"])],
             ped=[], dyn=[], anm="Achtel Bbb4 in beat 1 von Hand (Erkennung sah sie nicht)"),
    62: dict(rh=_triplets(1, ["Eb4", "F4", "A4"]) + _triplets(2, ["Eb5", "F5", "A5"]),
             lh=_triplets(0, ["F2", "Eb3", "A3"]), ped=[], dyn=[],
             anm="beat 3 ohne Ziffer, nach dem Abstand Triole (Eb5 mit Faehnchen, F5 A5 mit Balken; wie Takt 63)"),
    # --- System 4 ---
    63: dict(rh=[(0, 4 / 3, ["Eb6"]), (4 / 3, 4 / 3, ["F5"], "8"), (8 / 3, 4 / 3, ["A5"], "8"), (4, 2, ["F6"], "8"),
                 (8, 4, ["C4", "F4"])],
             lh=[(8, 4, ["Eb2", "Eb3", "F3", "A3"])],
             ped=[], dyn=[(8, "f")], tempo="Fermate auf der Achtelpause (beat 2)",
             anm="8va ab F5 (Zeichen 8, klingt F6 A6 F7); Akkord beat 3 mit ♮ vor C4 und A3"),
    64: dict(rh=[(0, 4, ["F4", "G4"]), (4, 4, ["F4"]), (8, 2, ["F4", "G4"]), (10, 2, ["A4"])],
             lh=[(0, 8, ["Db2", "Db3"]), (0, 4, ["G3", "Bb3"]), (4, 4, ["F3"]), (8, 4, ["Db2", "Db3"]),
                 (8, 2, ["G3", "Bb3"]), (10, 2, ["A3"])],
             ped=[], dyn=[], tempo="a Tempo",
             anm="wie Takt 50 ueber Db; beat 1 links Bb3 G3 von Hand (Erkennung nur Db2 Db3)"),
    65: dict(rh=[(0, 4, ["Bb3", "E4", "G4", "Bb4"]), (4, 4, ["A3", "A4"]), (8, 4, ["Bb3", "E4", "G4", "Bb4"])],
             lh=[(0, 8, ["C2", "C3"]), (8, 4, ["C2", "C3"])],
             ped=[], dyn=[(4, "cresc.")], anm="♮ vor E4 und G4 (die Erkennung las das ♮ vor E4 als Kopf)"),
    66: dict(rh=[(0, 4, ["C4", "E4", "G4", "C5"]), (4, 4, ["Bb3", "Bb4"]), (8, 2, ["C4", "E4", "G4", "C5"]),
                 (10, 2, ["Db4", "Db5"])],
             lh=[(0, 8, ["Bb1", "Bb2"]), (8, 4, ["Bb2", "E3", "G3", "Bb3"])],
             ped=[(4, "La♭")], dyn=[], anm="beat 1 rechts C5 von Hand (Erkennung nur C4 E4 G4)"),
    67: dict(rh=[(0, 4, ["Eb4", "F4", "Cb5", "Eb5"]), (4, 4, ["Db4", "Db5"]), (8, 4, ["Eb4", "F4", "Cb5", "Eb5"])],
             lh=[(0, 8, ["Ab2", "Db3", "F3", "Cb4"]), (8, 4, ["Ab2", "Db3", "F3", "Cb4"])],
             ped=[], dyn=[(0, "cresc."), (6, "dim.")], anm="Gabeln < >"),
    # --- System 5 ---
    68: dict(rh=[(0, 4, ["F4", "Bb4", "Db5", "F5"]), (4, 4, ["Eb4", "Eb5"]), (8, 4, ["Db4", "Gb4", "Bb4", "Db5"])],
             lh=[(0, 8, ["Gb2", "Db3", "Gb3", "Bb3"]), (8, 4, ["Ab2", "Eb3", "Gb3", "Bb3"])],
             ped=[], dyn=[(0, "f")], anm="sempre f; (♭) unter Gb2"),
    69: dict(rh=[(0, 4, ["C4", "F4", "Ab4", "C5"]), (4, 4, ["Bb3", "Bb4"]), (8, 4, ["Ab3", "Db4", "Gb4", "Ab4"])],
             lh=[(0, 8, ["Db2", "Ab2", "Db3", "F3"]), (8, 4, ["Eb2", "Eb3"])],
             ped=[], dyn=[(4, "dim.")],
             anm="beat 2 rechts Bb4, beat 3 Gb4 und Ab4 von Hand (Erkennung nur Bb3 bzw. Ab3 Db4)"),
    70: dict(rh=[(0, 2, ["Db4", "F4", "Ab4"]), (2, 2, ["Gb4"]), (4, 4, ["F4"]), (8, 4, ["Eb4", "F4"])],
             lh=[(0, 8, ["F2", "F3"]), (0, 2, ["Ab3"]), (2, 2, ["Gb3"]), (4, 4, ["F3"]), (8, 4, ["C2", "C3", "F3", "Bb3"])],
             ped=[], dyn=[], anm="Achtel und Viertel auf einem Hals durch beide Systeme (wie Takt 50)"),
    71: dict(rh=[(16 / 3, 4 / 3, ["F4"]), (20 / 3, 4 / 3, ["Bb4"]), (8, 4, ["Db5"], "^")],
             lh=[(0, 4, ["Bb1", "Bb2"]), (4 / 3, 4 / 3, ["F3"]), (8 / 3, 4 / 3, ["Bb3"]), (4, 4, ["Db4"], "^")]
             + _triplets(2, ["C4", "F4", "Ab4"]),
             ped=[], dyn=[], tempo="espressivo",
             anm="Klammern G / D: linke / rechte Hand; die Triolen enden auf dem Schlag mit marcato"),
    72: dict(rh=[(0, 2, ["Db5", "Db6"]), (2, 2, ["F5"])] + _triplets(1, ["Db5", "C5", "Db5"])
             + [(8, 2, ["C5"]), (10, 2, ["Bb4"])],
             lh=_triplets(0, ["Eb3", "Bb3", "G4"]) + _triplets(1, ["F4", "Ab3"], 1) + _triplets(2, ["G3", "Eb4"], 1),
             ped=[], dyn=[]),
    # --- System 6 ---
    73: dict(rh=[(16 / 3, 4 / 3, ["Eb4"]), (20 / 3, 4 / 3, ["Ab4"]), (8, 4, ["Cb5"], "^")],
             lh=[(0, 4, ["Ab1", "Ab2"]), (4 / 3, 4 / 3, ["Eb3"]), (8 / 3, 4 / 3, ["Ab3"]), (4, 4, ["Cb4"], "^")]
             + _triplets(2, ["Bb3", "Eb4", "Gb4"]),
             ped=[], dyn=[], anm="wie Takt 71 einen Ton tiefer; (♭) unter Gb4"),
    74: dict(rh=[(0, 2, ["Cb5", "Cb6"]), (2, 2, ["Eb5"])] + _triplets(1, ["Cb5", "Bb4", "Cb5"])
             + [(8, 2, ["Bb4"]), (10, 2, ["Ab4"])],
             lh=_triplets(0, ["Db3", "Ab3", "F4"]) + _triplets(1, ["Eb4", "Gb3"], 1) + _triplets(2, ["F3", "Db4"], 1),
             ped=[], dyn=[]),
    75: dict(rh=[(4, 4, ["Db5", "Db6"]), (8, 4, ["Bb4", "Bb5"])],
             lh=_triplets(0, ["Gb2", "Db3", "Bb3"]) + _triplets(1, ["Gb4", "Db4"], 1) + _triplets(2, ["Db4", "Gb3"], 1),
             ped=[(0, "Mi♮ Do♮")], dyn=[(4, "dim.")]),
    76: dict(rh=[(4, 4, ["E5", "E6"]), (8, 4, ["Bb4", "Bb5"])],
             lh=_triplets(0, ["C3", "G3", "Bb3"]) + _triplets(1, ["G4", "Db4"], 1) + _triplets(2, ["G3", "C3"], 1),
             ped=[(0, "Sol♮")], dyn=[(4, "dim.")]),
})

# --- Seite 5 (PDF-Seite 9, S256) ---
# Die Erkennung zaehlt hier drei Stummel-Takte mit (Hilfslinien und Haelse in den Laeufen): echter Takt 91 = Takt 92
# der Erkennung, 92 = 93, 93 = 94, 94 = 97; ab Seite 6 echter Takt n = Takt n + 3 der Erkennung.


def _pair(strike, tones, start=0, character=""):
    """Wie `_triolen`, aber je Stelle ein Akkord (Liste von Tonnamen)."""
    return [(4 * strike + (start + i) * 4 / 3, 4 / 3, t, character) for i, t in enumerate(tones)]


def _run(sequence, beginning, end):
    """Kadenzlauf ohne Mass (N8 a): die Toene der Folge (Feld, Ton, Zeichen) gleichmaessig von `anfang` bis `ende`,
    jeder klingt zwei Stellen lang. Gibt {Feld: [Eintraege]} zurueck."""
    step = (end - beginning) / len(sequence)
    parts = {"rh": [], "lh": []}
    for i, (field, tone, character) in enumerate(sequence):
        parts[field].append((beginning + i * step, 2 * step, [tone], character))
    return parts


def _sequence(field, tones, character=""):
    return [(field, t, character) for t in tones.split()]


# Takt 86 / 87: Ges-Dur, Lauf abwaerts und aufwaerts in der Folge Des Des B B Ges Ges Es (Paare auf der Harfe)
_L86 = (_sequence("rh", "Db6 Db6 Bb5 Bb5 Gb5 Gb5 Eb5 Db5 Db5 Bb4 Bb4 Gb4 Gb4 Eb4", "8")
        + _sequence("rh", "Db5 Db5 Bb4 Bb4 Gb4 Gb4 Eb4 Db4 Db4") + _sequence("lh", "Bb3 Bb3 Gb3 Gb3 Eb3 Db3 Db3"))
_L87 = (_sequence("lh", "Bb2 Db3 Db3 Eb3 Gb3 Gb3 Bb3 Bb3")
        + _sequence("rh", "Db4 Db4 Eb4 Gb4 Gb4 Bb4 Bb4 Db5 Db5 Eb5 Gb5 Gb5")
        + _sequence("rh", "Bb4 Bb4 Db5 Db5 Eb5 Gb5 Gb5 Bb5 Bb5 Db6 Db6", "8"))
# Takt 90 / 91: Fes-Dur mit As-Moll (Pedale Sol♯ Ré♯ Si♮ — geschrieben mit ♭), Folge Es Es Ces Ces As As Fes
_L90 = (_sequence("rh", "Eb6 Eb6 Cb6 Cb6 Ab5 Ab5 Fb5 Eb5 Eb5 Cb5 Cb5", "8")
        + _sequence("rh", "Ab5 Ab5 Fb5 Eb5 Eb5 Cb5 Cb5 Ab4 Ab4 Fb4 Eb4 Eb4 Cb4 Cb4")
        + _sequence("lh", "Ab3 Ab3 Fb3 Eb3 Eb3 Cb3 Cb3"))
_L91 = (_sequence("lh", "Ab2 Cb3 Cb3 Eb3 Eb3 Fb3 Ab3 Ab3")
        + _sequence("rh", "Cb4 Cb4 Eb4 Eb4 Fb4 Ab4 Ab4 Cb5 Cb5 Eb5 Eb5 Fb5 Ab5 Ab5")
        + _sequence("rh", "Cb5 Cb5 Eb5 Eb5 Fb5 Fb5 Ab5 Ab5 Cb6 Cb6", "8"))
# Takt 93: F7 mit Ges (Pedale Do♮ La♮ Fa♮, Sol♭ Si♯), Folge Es Es C C A Ges F
_L93 = (_sequence("rh", "Eb6 Eb6 C6 C6 A5 Gb5 F5 Eb5 Eb5", "8")
        + _sequence("rh", "C6 C6 A5 Gb5 F5 Eb5 Eb5 C5 C5 A4 Gb4 F4 Eb4 Eb4 C4 C4")
        + _sequence("lh", "A3 Gb3 F3 Eb3 Eb3 C3 C3 A2 Gb2"))


def _cadence(chord_rh, chord_lh, sequence, at_end=True):
    """Akkord auf 1 (rechts unter 8va), dann der Lauf bis zum Taktende."""
    run_name = _run(sequence, 12 / (len(sequence) + 1), 12)
    return dict(rh=[(0, 12, chord_rh, "8")] + run_name["rh"], lh=[(0, 12, chord_lh)] + run_name["lh"])


def _upward(sequence, ending):
    """Lauf aufwaerts ueber 10 Schritte, dann der Schlusston unter 8va mit Fermate (klingt bis ueber den Takt)."""
    run_name = _run(sequence, 0, 10)
    return dict(rh=run_name["rh"] + [(10, 8, [ending], "8")], lh=run_name["lh"])


BARS.update({
    # --- System 1 ---
    77: dict(rh=[(4, 4, ["F4", "F5"]), (8, 4, ["F4"])],
             lh=_triplets(0, ["F2", "Db3", "Ab3"]) + _triplets(1, ["Db4", "Ab3"], 1) + [(8, 4, ["F3"])]
             + _triplets(2, ["A3", "Eb3"], 1),
             ped=[(0, "Mi♭")], dyn=[(4, "dim.")],
             anm="beat 3: F4 (oben) und F3 auf einem Hals, dazu Triole Pause A♮3 Eb3"),
    78: dict(rh=[(4, 4, ["Bb3"]), (8, 4, ["Bb4"])],
             lh=[(0, 4, ["Bb1", "Bb2"])] + _triplets(0, ["D3", "F3"], 1) + _triplets(1, ["D4", "F3", "D3"])
             + _triplets(2, ["D4", "F3", "D3"]),
             ped=[(0, "Sol♭"), (4, "Mi♮")], dyn=[(4, "cresc.")], anm="♮ vor D3 und D4 gilt im Takt"),
    79: dict(rh=[(0, 2, ["Gb4", "Gb5"]), (2, 2, ["Fb5"])] + _triplets(1, ["Bb4", "Ab4", "Bb4"])
             + [(8, 2, ["Ab4"]), (10, 2, ["Gb4"])],
             lh=[(0, 4, ["Gb1", "Gb2"])] + _triplets(0, ["Fb3", "Gb3"], 1) + _triplets(1, ["Fb4", "Gb3", "Fb3"])
             + _triplets(2, ["Fb4", "Gb3", "Fb3"]),
             ped=[(0, "(Mi♮)")], dyn=[], anm="(♭) ueber der Triole: Ab4 (Hoeflichkeit)"),
    80: dict(rh=[(2, 2, ["Bb3"]), (4, 2, ["Bb4"]), (6, 2, ["Bb4"]), (8, 2, ["Bb5"]), (10, 2, ["Bb4"])],
             lh=[(0, 4, ["Bb1", "Bb2"])] + _triplets(0, ["D3", "F3"], 1) + _triplets(1, ["D4", "F3", "D3"])
             + _triplets(2, ["D4", "F3", "D3"]),
             ped=[], dyn=[(2, "cresc.")], anm="♮ vor D3 und F3 gilt im Takt"),
    # --- System 2 ---
    81: dict(rh=_pair(0, [["Ab4", "Ab5"], ["Gb4", "Gb5"], ["Fb4", "Fb5"]]) + _triplets(1, ["Bb4", "Ab4", "Bb4"])
             + [(8, 2, ["Ab4"]), (10, 2, ["Gb4"])],
             lh=[(0, 4, ["Gb1", "Gb2"])] + _triplets(0, ["Fb3", "Gb3"], 1) + _triplets(1, ["Fb4", "Gb3", "Fb3"])
             + _triplets(2, ["Fb4", "Gb3", "Fb3"]),
             ped=[(0, "Fa♭")], dyn=[(0, "cresc.")], anm="am Ende oben Bassschluessel"),
    82: dict(rh=_triplets(0, ["Db3", "F3"], 1) + _triplets(1, ["Db4", "F3", "Db3"]),
             lh=[(0, 4, ["Bb1", "Bb2"]), (4, 4, ["Bb2"], "o"), (8, 4, ["Bb3"], "o")],
             ped=[], dyn=[(0, "p")], anm="oben Bassschluessel; (♭) ueber Db3, ♮ vor F3"),
    83: dict(rh=_triplets(0, ["F3", "Bb3"], 1) + _triplets(1, ["F4", "Bb3", "F3"]),
             lh=[(4, 4, ["Db3"], "o"), (8, 4, ["Db4"], "o")],
             ped=[(0, "Mi♭"), (12, "(La♯ Do♯)")], dyn=[]),
    84: dict(rh=[(4, 4, ["F2"], "o")], lh=[(8, 4, ["Bb3"], "o")], ped=[(12, "(Fa♯)")], dyn=[]),
    85: dict(rh=[(0, 4, ["F3"], "o"), (4, 4, ["Db3"], "o"), (8, 4, ["F3", "F4"], "8")], lh=[],
             ped=[], dyn=[], anm="beat 3 unter 8va (bis Takt 86); links ganze Pause, am Ende Violinschluessel"),
    # --- System 3: Kadenz ---
    86: dict(**_cadence(["Bb4", "Db5", "Gb5", "Bb5"], ["Eb4", "Bb4", "Db5", "Gb5"], _L86), ped=[], dyn=[(0, "pp")],
             anm="Akkord rechts unter 8va, links Violinschluessel; Lauf in Zweiunddreissigsteln ohne Mass, nach N8 a "
                 "gleichmaessig (30 Toene, die ersten 14 unter 8va)"),
    87: dict(**_upward(_L87, "Eb6"), ped=[(12, "Do♭ La♭")], dyn=[], tempo="Fermate auf dem Schlusston",
             anm="Lauf aufwaerts (31 Toene, die letzten 11 unter 8va), Schlusston Eb7 mit Fermate"),
    88: dict(rh=[(4, 4, ["Cb4"], "o")], lh=[(8, 4, ["Ab3"], "o")], ped=[(0, "Fa♭")], dyn=[]),
    # --- System 4 ---
    89: dict(rh=[(0, 4, ["Cb5"], "o"), (4, 4, ["Ab4"], "o"), (8, 4, ["Cb5", "Cb6"], "8")], lh=[],
             ped=[(4, "Sol♯ Ré♯"), (8, "Si♮")], dyn=[], anm="beat 3 unter 8va (bis Takt 90)"),
    90: dict(**_cadence(["Ab4", "Cb5", "Eb5", "Ab5"], ["Fb4", "Ab4", "Cb5", "Eb5"], _L90), ped=[], dyn=[(0, "pp")],
             anm="links Violinschluessel; Lauf wie Takt 86 (32 Toene, die ersten 11 unter 8va)"),
    91: dict(**_upward(_L91, "Eb6"), ped=[], dyn=[], tempo="Fermate auf dem Schlusston",
             anm="= Takt 92 der Erkennung; F5 F5 unter 8va ohne Zeichen, ♭ aus dem Takt gelesen (Fb5)"),
    # --- System 5 ---
    92: dict(rh=_triplets(1, ["C4", "A4", "Eb5"]) + _triplets(2, ["C5", "A5", "Eb6"]),
             lh=_triplets(0, ["F2", "Eb3", "A3"]),
             ped=[(0, "Do♮ La♮ Fa♮"), (8, "Sol♭ Si♯")], dyn=[(0, "p")],
             anm="= Takt 93 der Erkennung; wie Takt 62; links am Ende Violinschluessel"),
    93: dict(**_cadence(["F5", "A5", "Eb6", "F6"], ["F5", "A5", "C6", "Eb6"], _L93), ped=[], dyn=[(0, "pp")],
             anm="= Takte 94-96 der Erkennung; links Violinschluessel; Lauf 34 Toene, die ersten 9 unter 8va"),
    94: dict(rh=[], lh=[(0, 12, ["F1", "F2"])], ped=[(12, "La♭ Ré♭")], dyn=[], tempo="Fermate",
             anm="= Takt 97 der Erkennung; punktierte Halbe mit Fermate"),
})

# --- Seite 6 (PDF-Seite 10, S256): Allegro con moto ---
# Sechzehntel-Sextolen ohne Ziffer: je Schlag sechs Stellen zu 2/3 Schritt (18 im Takt, nach den Abstaenden im Bild).
_S = 2 / 3


def _sext(strike, position, tones, duration=_S, character="", place=None):
    e = (4 * strike + position * _S, duration, tones, character)
    return e + (place,) if place else e


def _figure6(strike, top, bottom, melody=True):
    """Ein Schlag: drei Sextolen-Sechzehntel rechts (der erste mit Hals nach oben klingt eine Viertel), dann drei links.
    oben / unten: Listen von Tonnamen oder Akkorden (Listen)."""
    rh = [_sext(strike, i, t if isinstance(t, list) else [t], 4 if (i == 0 and melody) else _S)
          for i, t in enumerate(top)]
    lh = [_sext(strike, 3 + i, t if isinstance(t, list) else [t]) for i, t in enumerate(bottom)]
    return rh, lh


def _bar6(*beats, **rest):
    """schlaege: je Schlag (oben, unten) oder None; rest: weitere Felder des Takts."""
    rh, lh = [], []
    for s, pair in enumerate(beats):
        if pair:
            r, l = _figure6(s, *pair)
            rh += r
            lh += l
    return dict(rh=rh, lh=lh, **rest)


BARS.update({
    # --- System 1 ---
    95: dict(rh=[(0, 2, ["Db4", "Ab4"])] + _figure6(1, ["F5", "Db5", "Ab4"], [])[0] + _figure6(2, ["Db5", "Ab4", "F4"], [])[0],
             lh=[(0, 2, ["Ab1", "Ab2", "F3", "Ab3"])] + _figure6(1, [], ["F4", "Db4", "Ab3"])[1]
             + _figure6(2, [], ["Db4", "Ab3", "F3"])[1],
             ped=[(8, "Si♭")], dyn=[(0, "f"), (4, "p")], tempo="Allegro con moto",
             anm="= Takt 98 der Erkennung; Achtelakkord f, dann p die Sextolen-Figur (rechts drei, links drei)"),
    96: _bar6((["Eb5", "Bb4", "Gb4"], ["Eb4", "Db4", "Bb3"]), (["Gb4", "Eb4", "Db4"], ["Bb3", "Gb3", "Eb3"]),
               (["Ab4", "Gb4", "Db4"], ["Ab3", "Db3", "Ab2"]), ped=[], dyn=[]),
    97: _bar6((["Ab4", "F4", "Db4"], ["Ab3", "F3", "Db3"]), (["Ab5", "F5", "Db5"], ["Ab4", "F4", "Db4"]),
               (["F5", "Db5", "Ab4"], ["F4", "Db4", "Ab3"]), ped=[], dyn=[],
               anm="links ab beat 2 Violinschluessel (die Erkennung las ihn nicht)"),
    # --- System 2 (links Violinschluessel) ---
    98: _bar6((["Gb5", "Db5", "Bb4"], ["Gb4", "Eb4", "Db4"]), (["Eb5", "Bb4", "Gb4"], ["Eb4", "Db4", "Bb3"]),
               (["F5", "Eb5", "Ab4"], ["Cb5", "Eb4", "Ab3"]), ped=[], dyn=[]),
    99: _bar6((["F5", "D5", "Ab4"], ["Bb4", "F4", "Bb3"]), (["Gb5", "Eb5", "Bb4"], ["Gb4", "Bb3", "Eb3"]),
               (["Ab5", "Eb5", "Cb5"], ["Gb4", "Eb4", "Cb4"]), ped=[], dyn=[],
               anm="♮ vor D5; links beat 2 Bassschluessel (Gb4 mit drei Hilfslinien), beat 3 Violinschluessel"),
    100: _bar6((["Ab5", "F5", "Cb5"], ["Ab4", "F4", "Db4"]), (["Bb5", "Gb5", "Db5"], ["Bb4", "Db4", "Gb3"]),
                (["C6", "Gb5", "Eb5"], ["Bb4", "Gb4", "Eb4"]), ped=[], dyn=[], anm="♮ vor C6"),
    # --- System 3 ---
    101: _bar6((["C6", "A5", "Eb5"], ["C5", "A4", "F4"]), (["Db6", "Bb5", "Db5"], ["Bb4", "F4", "Bb3"]),
                (["Db6", "Ab5", "F5"], ["Db5", "Ab4", "F4"]), ped=[], dyn=[(0, "cresc."), (8, "dim.")],
                anm="♮ vor C6, A5, C5, A4; beat 3 (♭) vor Ab5, links Ab4 (das ♮ aus beat 1 aufgehoben wie rechts)"),
    102: _bar6((["Db6", "G5", "Db5"], ["G4", "Eb4", "Db4"]), (["C6", "F5", "C5"], ["Ab4", "F4", "Db4"]),
                (["Bb5", "G5", "Eb5"], ["Db5", "G4", "Eb4"]), ped=[], dyn=[(0, "cresc."), (8, "dim.")],
                anm="♮ vor G5 und G4 gilt im Takt"),
    103: dict(rh=[_sext(0, 0, ["Ab5"], 4), _sext(0, 1, ["Eb5"]), _sext(0, 2, ["C5"]), (2, 2, ["Ab4"]),
                  _sext(1, 3, ["Ab4"]), _sext(1, 4, ["Cb5"]), _sext(1, 5, ["Fb5"]),
                  _sext(2, 3, ["Fb4"]), _sext(2, 4, ["Ab4"]), _sext(2, 5, ["Cb5"])],
              lh=[_sext(0, 4, ["Eb4"]), _sext(0, 5, ["C4"]),
                  _sext(1, 0, ["Ab3"], 4, ">"), _sext(1, 1, ["Cb4"]), _sext(1, 2, ["Fb4"]),
                  _sext(2, 0, ["Fb3"], 4, ">"), _sext(2, 1, ["Ab3"]), _sext(2, 2, ["Cb4"])],
              ped=[(0, "(Sol♭)")], dyn=[],
              anm="ab hier die Figur mit Akzent-Bass (v); links nach der Achtelpause Bassschluessel; Ab4 rechts "
                  "als Achtel in beat 1"),
    # --- System 4 ---
    104: dict(rh=[_sext(0, 3, ["Fb5"]), _sext(0, 4, ["Db5"]), _sext(0, 5, ["Bbb4"]),
                  _sext(1, 0, ["Gb4"], 4, ">"), _sext(1, 1, ["Db5"]), _sext(1, 2, ["Gb5"]),
                  _sext(2, 0, ["Ab4"], 4, ">"), _sext(2, 1, ["Db5"]), _sext(2, 2, ["Ab5"])],
              lh=[_sext(0, 0, ["Gb3"], 4, ">"), _sext(0, 1, ["Bbb3"]), _sext(0, 2, ["Db4"]),
                  _sext(1, 3, ["Db4"]), _sext(1, 4, ["Gb3"]), _sext(1, 5, ["Eb3"]),
                  _sext(2, 3, ["Gb4"]), _sext(2, 4, ["Db4"]), _sext(2, 5, ["Ab3"])],
              ped=[], dyn=[], anm="(♭) ueber Ab5 in beat 3"),
    105: dict(rh=[_sext(0, 0, ["Ab4"], 4, ">"), _sext(0, 1, ["Db5"]), _sext(0, 2, ["Ab5"]),
                  _sext(1, 3, ["Cb5"]), _sext(1, 4, ["Fb5"]), _sext(1, 5, ["Ab5"]),
                  _sext(2, 3, ["Ab4"]), _sext(2, 4, ["Cb5"]), _sext(2, 5, ["Fb5"])],
              lh=[_sext(0, 3, ["Ab4"]), _sext(0, 4, ["F4"]), _sext(0, 5, ["Db4"]),
                  _sext(1, 0, ["Cb4"], 4, ">"), _sext(1, 1, ["Fb4"]), _sext(1, 2, ["Ab4"]),
                  _sext(2, 0, ["Ab3"], 4, ">"), _sext(2, 1, ["Cb4"]), _sext(2, 2, ["Fb4"])],
              ped=[], dyn=[], anm="links Violinschluessel; ♮ vor F4 in beat 1, ♭ vor F4 in beat 2 gilt bis Taktende"),
    106: dict(rh=[_sext(0, 3, ["Fb5"]), _sext(0, 4, ["Db5"]), _sext(0, 5, ["Bbb4"]),
                  _sext(1, 0, ["Gb4"], 4, ">"), _sext(1, 1, ["Db5"]), _sext(1, 2, ["Gb5"]),
                  _sext(2, 0, ["Ab4"], 4, ">"), _sext(2, 1, ["Db5"]), _sext(2, 2, ["Ab5"])],
              lh=[_sext(0, 0, ["Bbb3"], 4, ">"), _sext(0, 1, ["Db4"]), _sext(0, 2, ["Fb4"]),
                  _sext(1, 3, ["Db4"]), _sext(1, 4, ["Gb3"]), _sext(1, 5, ["Eb3"]),
                  _sext(2, 3, ["Gb4"]), _sext(2, 4, ["Db4"]), _sext(2, 5, ["Ab3"])],
              ped=[], dyn=[], anm="wie Takt 104; beat 1 links (Violinschluessel) Bbb3 Db4 Fb4, dann Bassschluessel"),
    # --- System 5: beide Haende im oberen System ---
    107: dict(rh=[_sext(0, 0, ["Ab4"], 4, ">"), _sext(0, 1, ["Db5"]), _sext(0, 2, ["Ab5"]),
                  _sext(1, 0, ["Cb5"], 4, ">"), _sext(1, 1, ["Gb5"]), _sext(1, 2, ["Eb5", "Cb6"]),
                  _sext(2, 0, ["Db5"], 4, ">"), _sext(2, 1, ["Ab5"]), _sext(2, 2, ["F5", "Db6"])],
              lh=[_sext(0, 3, ["F4"]), _sext(0, 4, ["Ab3"]), _sext(0, 5, ["Db3"]),
                  _sext(1, 3, ["Ab3"]), _sext(1, 4, ["Eb4"], place="oben"), _sext(1, 5, ["Cb4", "Gb4"], place="oben"),
                  _sext(2, 3, ["Cb4"], place="oben"), _sext(2, 4, ["F4"], place="oben"),
                  _sext(2, 5, ["Db4", "Ab4"], place="oben")],
              ped=[], dyn=[], anm="(♮) ueber F4 links; links ab beat 2 im oberen System"),
    108: dict(rh=[_sext(0, 0, ["Db5"], 4, ">"), _sext(0, 1, ["Bb5"]), _sext(0, 2, ["Gb5", "Db6"]),
                  _sext(1, 0, ["Eb5"], 4, ">"), _sext(1, 1, ["Bb5"]), _sext(1, 2, ["Gb5", "Eb6"]),
                  _sext(2, 0, ["F5"], 4, ">"), _sext(2, 1, ["Eb6"]), _sext(2, 2, ["A5", "F6"])],
              lh=[_sext(0, 3, ["Bb3"], place="oben"), _sext(0, 4, ["Gb4"], place="oben"),
                  _sext(0, 5, ["Db4", "Bb4"], place="oben"),
                  _sext(1, 3, ["Db4"], place="oben"), _sext(1, 4, ["Bb4"], place="oben"),
                  _sext(1, 5, ["Gb4", "Db5"], place="oben"),
                  _sext(2, 3, ["C4"], place="oben"), _sext(2, 4, ["A4"], place="oben"),
                  _sext(2, 5, ["F4", "Eb5"], place="oben")],
              ped=[], dyn=[], anm="beat 3 ♮ vor A5 und A4, (♮) unter C4"),
    109: dict(rh=[_sext(0, 0, ["F5"], 4, ">"), _sext(0, 1, ["D6"]), _sext(0, 2, ["Bb5", "F6"]),
                  _sext(1, 0, ["Gb5"], 4, ">"), _sext(1, 1, ["Eb6"]), _sext(1, 2, ["Bb5", "Gb6"]),
                  _sext(2, 0, ["Gb5"], 4, ">"), _sext(2, 1, ["Cb6"]), _sext(2, 2, ["Bb5", "Gb6"])],
              lh=[_sext(0, 3, ["Bb3"], place="oben"), _sext(0, 4, ["Ab4"], place="oben"),
                  _sext(0, 5, ["F4", "D5"], place="oben"),
                  _sext(1, 3, ["Eb4"], place="oben"), _sext(1, 4, ["Bb4"], place="oben"),
                  _sext(1, 5, ["Gb4", "Eb5"], place="oben"),
                  _sext(2, 3, ["Gb3"], place="oben"), _sext(2, 4, ["Gb4"], place="oben"),
                  _sext(2, 5, ["Db4", "Bb4"], place="oben")],
              ped=[], dyn=[(0, "cresc.")], anm="♮ vor D6 rechts und D5 links, ♭ vor C6 in beat 3 (vergroessert "
                                                "gelesen; die Erkennung las Db6 und G6)"),
})

# --- Seite 7 (PDF-Seite 11, S256) ---


def _beat7(strike, x, a, b, y, c, d, c_on_top=False):
    """Figur ab Takt 111: sechs Sextolen-Sechzehntel, die 1. und 4. zugleich betonte Achtel der Oberstimme (x, y);
    x a b y rechts, c d links (c im oberen System, wo `c_oben`)."""
    rh = [_sext(strike, 0, [x], 2, ">"), _sext(strike, 1, [a]), _sext(strike, 2, [b]), _sext(strike, 3, [y], 2, ">")]
    lh = [_sext(strike, 4, [c], place="oben" if c_on_top else None), _sext(strike, 5, [d])]
    return rh, lh


def _bar7(*beats, **rest):
    rh, lh = [], []
    for s, args in enumerate(beats):
        if args:
            r, l = _beat7(s, *args)
            rh += r
            lh += l
    return dict(rh=rh, lh=lh, **rest)


def _arp32(strike, half_size, tones, character=""):
    """Vier Zweiunddreissigstel ab Schlag `schlag`, Haelfte 0 / 1."""
    return [(4 * strike + 2 * half_size + i / 2, 1 / 2, [t], character) for i, t in enumerate(tones)]


_t111 = _bar7(None, ("Ab4", "Gb5", "Db5", "Ab5", "Eb4", "Eb3", True), ("Ab3", "Eb4", "Db4", "Ab4", "Gb3", "Gb2"),
               ped=[], dyn=[(4, "f")], tempo="a Tempo",
               anm="beat 1 Ende der Figur von Takt 107 (links Db3, Db4, Ab3 mit F4 im oberen System); ab beat 2 die "
                   "neue Figur: betonte Achtel oben, dazu Sextolen bis in den Bass")
_t111["rh"] = [_sext(0, 0, ["Db5"], 4, ">"), _sext(0, 1, ["Ab5"]), _sext(0, 2, ["F5", "Db6"])] + _t111["rh"]
_t111["lh"] = [_sext(0, 3, ["Db3"]), _sext(0, 4, ["Db4"], place="oben"), _sext(0, 5, ["Ab3"]),
               _sext(0, 5, ["F4"], place="oben")] + _t111["lh"]

BARS.update({
    110: dict(rh=[_sext(0, 0, ["Gb5"], 4, ">"), _sext(0, 1, ["C6"]), _sext(0, 2, ["Ab5", "Gb6"]),
                  _sext(1, 0, ["F5"], 4, ">"), _sext(1, 1, ["Db6"]), _sext(1, 2, ["Bb5", "F6"]),
                  _sext(2, 0, ["Eb5"], 4, ">"), _sext(2, 1, ["Ab5"]), _sext(2, 2, ["Gb5", "Eb6"])],
              lh=[_sext(0, 3, ["F3"], place="oben"), _sext(0, 4, ["Eb4"], place="oben"),
                  _sext(0, 5, ["C4", "Ab4"], place="oben"),
                  _sext(1, 3, ["Gb3"], place="oben"), _sext(1, 4, ["F4"], place="oben"),
                  _sext(1, 5, ["Db4", "Bb4"], place="oben"),
                  _sext(2, 3, ["Ab3"], place="oben"), _sext(2, 4, ["Gb4"], place="oben"),
                  _sext(2, 5, ["Eb4", "C5"], place="oben")],
              ped=[], dyn=[(0, "cresc.")],
              anm="wie Takt 107-109, beide Haende oben; links F3, Gb3, Ab3 mit Hilfslinien (die Erkennung sah C4 und "
                  "Gb3 nicht)"),
    111: _t111,
    112: _bar7(("Bb3", "Ab4", "Db4", "Bb4", "F3", "F2"), ("Bb4", "Ab5", "Db5", "Bb5", "F4", "F3"),
                ("Bb3", "F4", "Db4", "Bb4", "Ab3", "Ab2"), ped=[], dyn=[]),
    # --- System 2 ---
    113: _bar7(("C4", "Ab4", "Eb4", "C5", "Gb3", "Gb2"), ("C5", "Ab5", "Eb5", "C6", "Gb4", "Gb3"),
                ("C4", "Gb4", "Eb4", "C5", "Bb3", "Bb2"), ped=[], dyn=[]),
    114: _bar7(("Db4", "Bb4", "F4", "Db5", "Ab3", "Ab2"), ("Db4", "Ab4", "F4", "Db5", "C4", "C3"),
                ("Eb4", "Db5", "G4", "Eb5", "Bb3", "Bb2"), ped=[], dyn=[], anm="♮ vor G4 in beat 3"),
    115: _bar7(("Eb4", "C5", "Ab4", "Eb5", "Ab3", "Ab2"), ("Eb5", "Db6", "Ab5", "Eb6", "Bb4", "Bb3"),
                ("Eb4", "Bb4", "Ab4", "Eb5", "Db4", "Db3"), ped=[], dyn=[],
                anm="links beat 2 im Violinschluessel (Bb4, Bb3), beat 3 wieder Bassschluessel"),
    # --- System 3 ---
    116: _bar7(("F4", "Eb5", "Ab4", "F5", "C4", "C3"), ("F5", "Eb6", "Ab5", "F6", "C5", "C4"),
                ("F4", "C5", "Ab4", "F5", "Eb4", "Eb3"), ped=[], dyn=[], anm="links beat 2 im Violinschluessel"),
    117: _bar7(("Gb4", "Eb5", "Bb4", "Gb5", "Db4", "Db3"), ("Gb5", "Eb6", "Bb5", "Gb6", "Db5", "Db4"),
                ("Gb4", "Db5", "Bb4", "Gb5", "F4", "F3"), ped=[], dyn=[],
                anm="(♭) ueber Gb4; links beat 2 im Violinschluessel"),
    118: _bar7(("Ab4", "F5", "C5", "Ab5", "Eb4", "Eb3"), ("Ab4", "Eb5", "C5", "Ab5", "Gb4", "Gb3"),
                ("Bb4", "Ab5", "D5", "Bb5", "F4", "F3"), ped=[], dyn=[], anm="♮ vor D5 in beat 3"),
    # --- System 4 ---
    119: dict(rh=[(0, 4, ["Bb4", "Eb5", "Bb5"])] + _arp32(1, 1, ["Bb3", "Eb4", "Gb4", "Bb4"])
              + _arp32(2, 1, ["Eb4", "Gb4", "Bb4", "Eb5"]),
              lh=[(0, 4, ["Gb3", "Bb3", "Eb4", "Gb4"])] + _arp32(1, 0, ["Gb2", "Bb2", "Eb3", "Gb3"])
              + _arp32(2, 0, ["Bb2", "Eb3", "Gb3", "Bb3"]),
              ped=[], dyn=[(0, "ff")], anm="Akkord es-Moll ff, dann Arpeggien in Zweiunddreissigsteln (links, rechts)"),
    120: dict(rh=_arp32(0, 1, ["Gb4", "Bb4", "Eb5", "Gb5"]) + _arp32(1, 1, ["Bb4", "Eb5", "Gb5", "Bb5"])
              + _arp32(2, 1, ["Eb5", "Gb5", "Bb5", "Eb6"]),
              lh=_arp32(0, 0, ["Eb3", "Gb3", "Bb3", "Eb4"]) + _arp32(1, 0, ["Gb3", "Bb3", "Eb4", "Gb4"])
              + _arp32(2, 0, ["Bb3", "Eb4", "Gb4", "Bb4"]),
              ped=[], dyn=[], anm="links ab beat 2 Violinschluessel (die Erkennung las ihn nicht)"),
    # --- System 5: rechts unter 8va ---
    121: dict(rh=_arp32(0, 1, ["Gb4", "Bb4", "Eb5", "Gb5"], "8") + _arp32(1, 1, ["Bb4", "Eb5", "Gb5", "Bb5"], "8")
              + _arp32(2, 1, ["Bb4", "Eb5", "Gb5", "Bb5"], "8"),
              lh=_arp32(0, 0, ["Eb4", "Gb4", "Bb4", "Eb5"]) + _arp32(1, 0, ["Gb4", "Bb4", "Eb5", "Gb5"])
              + _arp32(2, 0, ["Gb4", "Bb4", "Eb5", "Gb5"]),
              ped=[], dyn=[], anm="rechts unter 8va, links Violinschluessel; links beat 3 Gb4 von Hand"),
    122: dict(rh=_arp32(0, 1, ["Bb4", "Eb5", "Gb5", "Bb5"], "8") + _arp32(1, 1, ["Cb5", "Eb5", "Gb5", "Cb6"], "8")
              + _arp32(2, 1, ["Ab4", "Eb5", "Gb5", "Ab5"], "8"),
              lh=_arp32(0, 0, ["Gb4", "Bb4", "Eb5", "Gb5"]) + _arp32(1, 0, ["Gb4", "Ab4", "Eb5", "Gb5"])
              + _arp32(2, 0, ["Gb4", "Cb5", "Eb5", "Gb5"]),
              ped=[], dyn=[], anm="rechts unter 8va"),
})

# --- Seite 8 (PDF-Seite 12, S256) ---


def _arp_bar(groups, acht=False, top_left=()):
    """Drei Schlaege Zweiunddreissigstel: je Schlag (links 4 Toene, rechts 4 Toene). `acht`: rechts unter 8va;
    `oben_links`: (schlag, index) der linken Toene, die im oberen System stehen."""
    rh, lh = [], []
    for s, (left, right) in enumerate(groups):
        for i, t in enumerate(left):
            e = (4 * s + i / 2, 1 / 2, [t], "")
            lh.append(e + ("oben",) if (s, i) in top_left else e)
        rh += _arp32(s, 1, right, "8" if acht else "")
    return dict(rh=rh, lh=lh)


_G121 = [(["Eb4", "Gb4", "Bb4", "Eb5"], ["Gb4", "Bb4", "Eb5", "Gb5"]),
         (["Gb4", "Bb4", "Eb5", "Gb5"], ["Bb4", "Eb5", "Gb5", "Bb5"]),
         (["Gb4", "Bb4", "Eb5", "Gb5"], ["Bb4", "Eb5", "Gb5", "Bb5"])]
_G122 = [(["Gb4", "Bb4", "Eb5", "Gb5"], ["Bb4", "Eb5", "Gb5", "Bb5"]),
         (["Gb4", "Ab4", "Eb5", "Gb5"], ["Cb5", "Eb5", "Gb5", "Cb6"]),
         (["Gb4", "Cb5", "Eb5", "Gb5"], ["Ab4", "Eb5", "Gb5", "Ab5"])]
_G135 = [(["Db4", "F4", "Bb4", "Db5"], ["F5", "Bb5", "Db6", "F6"]),
         (["Db4", "Eb4", "Bb4", "Db5"], ["Gb5", "Bb5", "Db6", "Gb6"]),
         (["Db4", "Gb4", "Bb4", "Db5"], ["Eb5", "Bb5", "Db6", "Eb6"])]

BARS.update({
    # --- System 1: wie Takte 121 / 122, rechts unter 8va ---
    123: dict(**_arp_bar([(["Gb4", "Bb4", "Eb5", "Gb5"], ["Bb4", "Eb5", "Gb5", "Bb5"])] * 3, acht=True), ped=[],
              dyn=[(0, "dim.")], anm="wie Takt 121, aber schon beat 1 Gb4 Bb4 Eb5 Gb5 / Bb4 Eb5 Gb5 Bb5"),
    124: dict(**_arp_bar(_G122, acht=True), ped=[], dyn=[], tempo="Poco rall.", anm="wie Takt 122"),
    # --- System 2 ---
    125: dict(rh=_arp32(0, 1, ["Bb4", "Eb5", "Gb5", "Bb5"], "8") + [(8, 4, ["Eb4"])],
              lh=_arp32(0, 0, ["Gb4", "Bb4", "Eb5", "Gb5"]) + [(8, 4, ["Eb3"])],
              ped=[], dyn=[(0, "pp"), (8, "f")], tempo="a Tempo (ab beat 2)",
              anm="Arpeggio wie Takt 121 (rechts 8va), Viertelpause, dann Eb4 / Eb3 (links wieder Bassschluessel)"),
    126: dict(rh=[(0, 4, ["Cb4", "Eb4", "F4"]), (4, 4, ["Eb4"]), (8, 2, ["F4"]), (10, 2, ["Gb4"])],
              lh=[(0, 12, ["Ab1", "Ab2"], ">"), (0, 4, ["F3"]), (4, 4, ["Eb3"]), (8, 2, ["F3"]), (10, 2, ["Gb3"])],
              ped=[], dyn=[], anm="rechts und links auf einem Hals (Oktaven); Ab1/Ab2 punktierte Halbe mit Akzent"),
    127: dict(rh=[(0, 4, ["Eb4", "Ab4"]), (4, 2, ["Gb4"]), (6, 2, ["F4"]), (11, 1, ["Eb4"])],
              lh=[(0, 4, ["Eb1", "Eb2"], ">"), (0, 4, ["Ab3", "Bb3"]), (4, 4, ["Bb2"], ">"), (4, 2, ["Gb3", "Bb3"]),
                  (6, 2, ["F3"]), (8, 4, ["Bb1", "Bb2"], "^"), (9, 1, ["Bb3"]), (10, 1, ["Eb3"])],
              ped=[], dyn=[], anm="beat 3 Sechzehntelpause, dann Bb3 Eb3 (links) Eb4 (rechts)"),
    128: dict(rh=[(2, 2, ["Eb4"]), (5, 1, ["Eb4"]), (6, 1, ["Bb3"]), (7, 1, ["Bb4"]), (10, 2, ["Bb3", "Eb4", "Bb4"])],
              lh=[(0, 4, ["Ab1", "Ab2"], "^"), (2, 2, ["Eb3", "Bb3"]), (4, 4, ["Ab2", "Ab3"], "^"),
                  (8, 4, ["Ab1", "Ab2"], "^")],
              ped=[], dyn=[]),
    # --- System 3 ---
    129: dict(rh=[(2.5 + i / 2, 1 / 2, [t]) for i, t in enumerate(["Eb4", "Gb4", "Bb4", "Eb5", "Gb5", "Bb5", "Eb6"])]
              + [(6, 2, ["Bb6"]), (8, 4, ["Eb4"])],
              lh=[(0, 8, ["Gb1", "Gb2"])] + [(0.5 + i / 2, 1 / 2, [t]) for i, t in enumerate(["Bb2", "Eb3", "Gb3", "Bb3"])]
              + [(8, 4, ["Eb3"])],
              ped=[], dyn=[(8, "f")],
              anm="Zweiunddreissigstelpause, Arpeggio Bb2 bis Eb6 in Zweiunddreissigsteln, Bb6 (Viertelhals) ab 6 "
                  "bis beat 3"),
    130: dict(rh=[(0, 4, ["Eb4", "F4"]), (4, 4, ["Ab4"]), (8, 2, ["Eb4", "Gb4"]), (10, 2, ["Bb4"])],
              lh=[(0, 8, ["Cb2", "Cb3"]), (0, 4, ["F3", "Ab3"]), (4, 4, ["Ab3"]), (8, 4, ["Eb2", "Bb2"]),
                  (8, 2, ["Eb3", "Gb3", "Bb3"]), (10, 2, ["Bb3"])],
              ped=[], dyn=[]),
    131: dict(rh=[(0, 4, ["C4", "C5"]), (4, 4, ["F4"], "^"), (5, 1, ["Bb4"]), (6, 1, ["Db4"]), (7, 1, ["Db5"]),
                  (10, 2, ["Db4", "Bb4", "Db5"])],
              lh=[(4, 4, ["F3"]), (8, 4, ["F2", "F3"], "^")],
              ped=[], dyn=[], anm="♮ vor C5 und C4 (die Erkennung sah den Akkord nicht)"),
    132: dict(rh=[(1, 1, ["Bb4"]), (2, 1, ["F4"]), (3, 1, ["F5"]), (4, 4, ["Eb4"], "^"), (6, 2, ["F4", "Bb4", "F5"]),
                  (10, 2, ["Bb4", "F5", "Bb5"])],
              lh=[(0, 4, ["Eb2", "Eb3"], "^"), (4, 4, ["Eb3"]), (8, 4, ["Eb2", "Eb3"], "^")],
              ped=[], dyn=[]),
    # --- System 4 ---
    133: dict(**_arp_bar([(["Db2", "F2", "Bb2", "Db3"], ["F3", "Bb3", "Db4", "F4"]),
                           (["F2", "Bb2", "Db3", "F3"], ["Bb3", "Db4", "F4", "Bb4"]),
                           (["Bb2", "Db3", "F3", "Bb3"], ["Db4", "F4", "Bb4", "Db5"])]),
              ped=[], dyn=[], anm="beat 1: Db2 von Hand (die Erkennung sah ihn nicht); F3 Bb3 der zweiten Gruppe stehen "
                                  "im unteren System"),
    134: dict(**_arp_bar([(["Db3", "F3", "Bb3", "Db4"], ["F4", "Bb4", "Db5", "F5"]),
                           (["F3", "Bb3", "Db4", "F4"], ["Bb4", "Db5", "F5", "Bb5"]),
                           (["Bb3", "Db4", "F4", "Bb4"], ["Db5", "F5", "Bb5", "Db6"])],
                          top_left={(1, 2), (1, 3), (2, 1), (2, 2), (2, 3)}),
              ped=[], dyn=[], anm="links am Ende Violinschluessel"),
    # --- System 5 (links Violinschluessel) ---
    135: dict(**_arp_bar(_G135), ped=[], dyn=[], anm="rechts beat 1 Db6 F6 nach Takt 136 (die Erkennung sah sie nicht)"),
    136: dict(**_arp_bar(_G135), ped=[], dyn=[(0, "dim.")], anm="wie Takt 135"),
})
# --- Seite 9 (PDF-Seite 13, S256) ---


def _pairs16(tones, left=()):
    """Zwoelf Sechzehntel (Oktavpaare); `links`: Stellen, die im unteren System stehen."""
    rh, lh = [], []
    for i, t in enumerate(tones.split()):
        (lh if i in left else rh).append((i, 1, [t]))
    return dict(rh=rh, lh=lh)


def _run8(left, right, top, acht_ab=99):
    """Zweiunddreissigstelpause, dann 8 Toene (links, dann rechts) ab 0.5, dann der Spitzenton (Achtel) ab 4.5;
    rechts ab Index `acht_ab` unter 8va, der Spitzenton auch."""
    lh = [(0.5 + i / 2, 1 / 2, [t]) for i, t in enumerate(left)]
    rh = [(0.5 + (len(left) + i) / 2, 1 / 2, [t], "8" if i >= acht_ab else "") for i, t in enumerate(right)]
    rh.append((4.5, 2, [top], "8" if acht_ab < 99 else ""))
    return lh, rh


_l144, _r144 = _run8(["Ab3", "Bb3"], ["Eb4", "Ab4", "Bb4", "Eb5", "Ab5", "Bb5"], "Bb6")
_l147, _r147 = _run8([], ["Cb4", "Db4", "Gb4", "Cb5", "Db5", "Gb5", "Cb5", "Db5"], "Db6", acht_ab=6)
_l150, _r150 = _run8([], ["Eb4", "F4", "Bb4", "Eb5", "F5", "Bb5", "Eb5", "F5"], "F6", acht_ab=6)
_l152, _r152 = _run8(["Gb3", "Ab3"], ["Db4", "Gb4", "Ab4", "Db5", "Gb5", "Ab5"], "Ab6")
_RUN_REMARK = ("Zweiunddreissigstelpause, acht Zweiunddreissigstel, Spitzenton als Achtel; die Erkennung zaehlt den Takt "
             "falsch (5/8) — Lauf ab 0.5, links der gebundene Bass bis 6, dann die Sechzehntel ab beat 3")

BARS.update({
    # --- System 1 ---
    137: dict(rh=_arp32(0, 1, ["F5", "Bb5", "Db6", "F6"]) + [(8, 4, ["Bb3", "Bb4"])],
              lh=_arp32(0, 0, ["Db4", "F4", "Bb4", "Db5"]),
              ped=[], dyn=[(0, "pp"), (8, "f")], anm="wie Takt 125 eine Quarte hoeher, ohne 8va; links am Ende "
                                                       "Bassschluessel"),
    138: dict(rh=[(0, 4, ["C4", "Eb4", "Gb4", "C5"]), (4, 4, ["Bb3", "Bb4"]), (8, 2, ["C4", "C5"]), (10, 2, ["Db4", "Db5"])],
              lh=[(0, 4, ["Eb2", "Bb2", "Eb3", "Gb3"])], ped=[], dyn=[]),
    139: dict(rh=[(0, 4, ["Eb4", "F4", "Bb4", "Eb5"]), (4, 2, ["Db4", "F4", "Db5"]), (6, 2, ["C4", "C5"]),
                  (9, 1, ["F4"]), (10, 1, ["Bb3"]), (11, 1, ["Bb4"])],
              lh=[(0, 4, ["Bb1", "Bb2"]), (4, 4, ["F3"], ">"), (8, 4, ["F2", "F3"], "^")], ped=[], dyn=[]),
    140: dict(rh=[(2, 2, ["Bb3", "F4", "Bb4"]), (4, 4, ["Eb4"], "^"), (5, 1, ["Bb4"]), (6, 1, ["F4"]), (7, 1, ["F5"]),
                  (10, 2, ["F4", "Bb4", "F5"])],
              lh=[(0, 4, ["Eb2", "Eb3"], "^"), (4, 4, ["Eb3"]), (8, 4, ["Eb2", "Eb3"], "^")], ped=[], dyn=[]),
    # --- System 2 ---
    141: dict(rh=[(0.5 + i / 2, 1 / 2, [t], "8" if i >= 9 else "") for i, t in
                  enumerate(["F3", "Bb3", "Db4", "F4", "Bb4", "Db5", "F5", "Bb5", "Db5", "F5", "Bb5"]) if i >= 2]
              + [(6, 2, ["F6"], "8"), (10, 2, ["Bb3", "Bb4"])],
              lh=[(0, 8, ["Db2", "Db3"], "^"), (0.5, 1 / 2, ["F3"]), (1, 1 / 2, ["Bb3"])],
              ped=[], dyn=[],
              anm="Lauf F3 bis Bb5, dann unter 8va Db6 F6 Bb6 und F7 (Achtel); die Unterstimme Bb4 Db5 F5 Bb5 "
                  "(Sechzehntel) doppelt die Lauftoene; Bb3/Bb4 nach der Achtelpause ab 10"),
    142: dict(rh=[(0, 4, ["C4", "Eb4", "Bb4", "C5"]), (4, 4, ["Eb4", "Eb5"]), (8, 2, ["Db4", "F4", "Bb4", "Db5"]),
                  (10, 2, ["F4", "F5"])],
              lh=[(0, 8, ["Gb2", "Bb2", "Eb3", "Gb3"]), (8, 4, ["Bb2", "F3", "Bb3"])],
              ped=[], dyn=[], anm="(♮) ueber C5"),
    143: dict(rh=[(0, 4, ["Gb4", "Gb5"]), (4, 4, ["Gb4"], "^"), (5, 1, ["Db5"]), (6, 1, ["Ab4"]), (7, 1, ["Ab5"]),
                  (10, 2, ["Ab4", "Db5", "Ab5"])],
              lh=[(4, 4, ["Gb3"]), (8, 4, ["Gb2", "Gb3"], "^")], ped=[], dyn=[]),
    144: dict(rh=_r144 + [(10, 1, ["Ab3"]), (11, 1, ["Ab4"])],
              lh=[(0, 6, ["F2", "F3"], "^")] + _l144 + [(8, 1, ["F3"]), (9, 1, ["F4"])],
              ped=[], dyn=[], anm=_RUN_REMARK),
    # --- System 3 ---
    145: dict(**_pairs16("Bb3 Bb4 Eb4 Eb5 Ab3 Ab4 Bb3 Bb4 Eb4 Eb5 Ab4 Ab5"), ped=[], dyn=[],
              anm="Oktaven in Sechzehnteln; Ab3 von Hand (die Erkennung sah ihn nicht)"),
    146: dict(rh=[(0, 4, ["Bb4", "Bb5"]), (4, 4, ["Bb4"], "^"), (5, 1, ["Fb5"]), (6, 1, ["Cb5"]), (7, 1, ["Cb6"]),
                  (10, 2, ["Cb5", "Fb5", "Cb6"])],
              lh=[(4, 4, ["Bb3"]), (8, 4, ["Bb2", "Bb3"], "^")], ped=[], dyn=[]),
    147: dict(rh=_r147 + [(10, 1, ["Cb4"]), (11, 1, ["Cb5"])],
              lh=[(0, 6, ["Ab2", "Ab3"], "^"), (8, 1, ["Ab3"]), (9, 1, ["Ab4"], "", "oben")],
              ped=[], dyn=[], anm=_RUN_REMARK + "; Lauf Cb4 bis Gb5, unter 8va Cb6 Db6 und Db7"),
    # --- System 4 ---
    148: dict(**_pairs16("Db4 Db5 Gb4 Gb5 Cb4 Cb5 Db4 Db5 Gb4 Gb5 Cb5 Cb6"), ped=[], dyn=[]),
    149: dict(rh=[(0, 4, ["Db5", "Db6"]), (4, 4, ["Db5"], "^"), (5, 1, ["Ab5"]), (6, 1, ["Eb5"]), (7, 1, ["Eb6"]),
                  (10, 2, ["Eb5", "Ab5", "Eb6"])],
              lh=[(4, 4, ["Db4"], "", "oben"), (8, 4, ["Db3"], "^"), (8, 4, ["Db4"], "^", "oben")], ped=[], dyn=[]),
    150: dict(rh=_r150 + [(9, 1, ["Cb5", "Cb6"]), (11, 1, ["Eb5", "Eb6"])],
              lh=[(0, 6, ["C3", "C4"], ">"), (8, 1, ["Cb4"]), (10, 1, ["Eb4"])],
              ped=[], dyn=[], anm=_RUN_REMARK + "; (♮) vor C4; Lauf Eb4 bis Bb5, unter 8va Eb6 F6 und F7"),
    # --- System 5 ---
    151: dict(rh=[(0, 2, ["F5", "F6"]), (4, 4, ["F4", "F5"], "^"), (5, 1, ["Cb6"]), (6, 1, ["Gb5"]), (7, 1, ["Gb6"]),
                  (8, 4, ["F4"], "^"), (10, 2, ["Gb5", "Cb6", "Gb6"])],
              lh=[(0, 2, ["F4"], "^"), (8, 4, ["F3"])], ped=[], dyn=[]),
    152: dict(rh=_r152 + [(10, 1, ["Gb3"]), (11, 1, ["Gb4"])],
              lh=[(0, 6, ["Eb3"], ">"), (0, 6, ["Eb4"], ">", "oben")] + _l152 + [(8, 1, ["Eb3"]), (9, 1, ["Eb4"])],
              ped=[], dyn=[], anm=_RUN_REMARK),
    # --- System 6 ---
    153: dict(**_pairs16("Ab3 Ab4 Db4 Db5 Gb4 Gb5 Ab4 Ab5 Eb3 Eb4 Gb3 Gb4", left=(0, 8, 10)), ped=[], dyn=[]),
    154: dict(**_pairs16("Ab3 Ab4 Eb4 Eb5 F4 F5 Ab4 Ab5 Ab3 Ab4 Eb4 Eb5", left=(0, 8)), ped=[], dyn=[],
              tempo="rall."),
    155: dict(**_pairs16("F4 F5 Ab4 Ab5 Cb5 Cb6 Db5 Db6 Fb5 Fb6 Ab5 Ab6"), ped=[], dyn=[(2, "dim.")],
              anm="(♮) vor F4; letztes Paar Ab5 Ab6 (die Erkennung las B5); links am Ende Violinschluessel"),
})

# --- Seite 10 (PDF-Seite 14, S256) ---
# Takte 156-167: rechts unter 8va das Ostinato Cb6 Cb5 Cb5 Cb6 je Schlag (Pedal Si♮: klingt als B♮), links Akkorde.
_OST = [(4 * s + i, 1, [t], "8") for s in range(3) for i, t in enumerate(["Cb6", "Cb5", "Cb5", "Cb6"])]


def _ost(left, **rest):
    return dict(rh=list(_OST), lh=left, **rest)


# Takt 172: Lauf abwaerts in der Folge Ces Ces As Ges Fes Fes Des, die ersten zehn unter 8va, gleichmaessig (N8 a)
_L172 = (_sequence("rh", "Fb6 Fb6 Db6 Cb6 Cb6 Ab5 Gb5 Fb5 Fb5 Db5", "8")
         + _sequence("rh", "Cb6 Cb6 Ab5 Gb5 Fb5 Fb5 Db5 Cb5 Cb5 Ab4 Gb4 Fb4 Fb4 Db4 Cb4 Cb4")
         + _sequence("lh", "Ab3 Gb3 Fb3 Fb3 Db3 Cb3 Cb3 Ab2 Gb2"))

BARS.update({
    # --- System 1 ---
    156: dict(rh=_OST[1:], lh=[(0, 2, ["Cb5"])], ped=[(0, "(Si♮)")], dyn=[(0, "p"), (1, "dim.")], tempo="a Tempo",
              anm="rechts Sechzehntelpause, dann das Ostinato; links Violinschluessel"),
    157: _ost([(0, 4, ["Cb4", "Fb4", "Ab4", "Cb5"])], ped=[], dyn=[(0, "p")]),
    158: _ost([(0, 4, ["Cb3", "Fb3", "Ab3", "Cb4"])], ped=[], dyn=[(0, "p")],
              anm="links Bassschluessel, am Ende Violinschluessel"),
    # --- System 2 ---
    159: _ost([(4, 4, ["Ab4"]), (8, 4, ["Fb4"])], ped=[], dyn=[]),
    160: _ost([(0, 4, ["Bbb3", "Cb4", "Fb4", "Gb4"]), (4, 4, ["Bb3"]), (8, 4, ["Cb4"])], ped=[], dyn=[],
              anm="Fingersatz 3 und 2 links"),
    161: _ost([(0, 4, ["Cb3", "Fb3", "Ab3", "Cb4"]), (4, 4, ["Cb5"]), (8, 4, ["Ab4"])], ped=[], dyn=[],
              anm="links Akkord im Bassschluessel (Cb4 oben von Hand), dann Violinschluessel"),
    # --- System 3 ---
    162: _ost([(0, 4, ["Cb4", "Db4", "Fb4", "Bbb4"]), (4, 4, ["Fb4"]), (8, 4, ["Gb4"])], ped=[], dyn=[]),
    163: _ost([(0, 4, ["Fb3", "Bbb3", "Eb4", "Gb4"]), (4, 4, ["Bbb4"]), (8, 4, ["Cb5"])], ped=[], dyn=[(0, "cresc.")]),
    164: _ost([(0, 4, ["Bbb3", "Db4", "Fb4", "Cb5"]), (4, 4, ["Db5"]), (8, 4, ["Fb5"])], ped=[], dyn=[]),
    # --- System 4 ---
    165: _ost([(0, 4, ["Db4", "Gb4", "Bbb4", "Fb5"]), (4, 4, ["Bbb4", "Bbb5"]), (8, 4, ["Ab4", "Ab5"])], ped=[], dyn=[],
              anm="(♭) unter Ab4"),
    166: _ost([(0, 4, ["Fb4", "Bb4", "Cbb5", "Fb5"]), (4, 8, ["Gb4", "Gb5"]), (8, 4, ["Cb4", "Eb4", "Bb4"])],
              ped=[], dyn=[],
              anm="beat 1: ♭♭ vor C5 (Cbb5 = Bb4 enharmonisch, wie die Doppelpaare der Laeufe); beat 2 Halbe"),
    167: _ost([(0, 4, ["Ab4", "Cb5", "Fb5", "Ab5"])], ped=[], dyn=[]),
    # --- System 5 ---
    168: dict(rh=[(i, 1, [t], "8" if i == 0 else "") for i, t in
                  enumerate("Cb6 Cb5 Cb5 Fb5 Fb5 Cb6 Cb6 Fb6 Cb7 Cb4 Cb4 Fb4".split())],
              lh=[], ped=[(0, "(Mi♮)")], dyn=[(0, "pp")],
              anm="zwei Stimmen im oberen System als eine Folge von Sechzehnteln gelesen; der erste Ton unter 8va"),
    169: dict(rh=[(i, 1, [t]) for i, t in enumerate("Fb4 Cb5 Cb5 Fb5 Cb6 Cb4 Cb4 Fb4 Fb4 Cb5 Cb5 Fb5".split())],
              lh=[], ped=[], dyn=[], anm="links am Ende Bassschluessel"),
    170: dict(rh=[(0, 1, ["Cb6"])] + [(5 + i, 1, [t]) for i, t in enumerate(["Cb4", "Cb4", "Fb4", "Fb4"])],
              lh=[(1 + i, 1, [t]) for i, t in enumerate(["Cb3", "Cb3", "Fb3", "Fb3"])]
              + [(9 + i, 1, [t]) for i, t in enumerate(["Fb3", "Fb3", "Cb4"])],
              ped=[], dyn=[], anm="links Bassschluessel (die Erkennung las Violinschluessel)"),
    # --- System 6 ---
    171: dict(rh=[(1 + i, 1, [t]) for i, t in
                  enumerate("Fb4 Fb4 Cb5 Cb5 Fb5 Fb5 Cb6 Cb6 Fb6 Fb6 Cb7".split())],
              lh=[(0, 1, ["Cb4"])], ped=[], dyn=[],
              anm="links Cb4 (Bassschluessel, Hilfslinie), rechts Sechzehntel bis Cb7"),
    172: dict(**_run(_L172, 0, 12), ped=[], dyn=[],
              anm="Lauf abwaerts ohne Mass (35 Toene, die ersten zehn unter 8va) nach N8 a gleichmaessig; die "
                  "hohen Toene des Anfangs nach der Erkennung und dem Muster (das Raster schwankt in den Hilfslinien); "
                  "der Lauf endet auf Gb2, Takt 173 (Seite 11) setzt links mit Fb1/Fb2 ein"),
})

# --- Seite 11 (PDF-Seite 15, S257) ---
# Takte 174-185 (a Tempo): je Schlag ein Viertel als Melodie, dessen Kopf zugleich die erste von vier Sechzehnteln
# ist; auf dem zweiten Schlag Sechzehntelpause und drei Sechzehntel (im oberen oder unteren System). Ab Takt 186
# 4/4 (Molto slargando): `takte` = 4/3 Partiturtakte zu 12 Schritten, also 16 Schritte.


def _three(strike, tones, character="", place=None):
    """Drei Sechzehntel auf den Stellen 2-4 eines Schlags (nach gemeinsamem Kopf oder Sechzehntelpause)."""
    return [(4 * strike + 1 + i, 1, [t], character) + ((place,) if place else ()) for i, t in enumerate(tones.split())]


def _four(strike, header, tones, character=""):
    """Viertel `kopf` und drei Sechzehntel danach (der Kopf ist die erste Sechzehntel der Gruppe)."""
    return [(4 * strike, 4, header.split(), character)] + _three(strike, tones, character)


def _z32(beginning, tones, character="", place=None):
    """Zweiunddreissigstel ab `anfang`, je eine halbe Stelle."""
    return [(beginning + i / 2, 1 / 2, [t], character) + ((place,) if place else ()) for i, t in enumerate(tones.split())]


_T = 4 / 3  # Achteltriole

BARS.update({
    # --- System 1 ---
    173: dict(rh=[(4, 4, ["Cb4"], "^"), (8, 4, ["Bb3"], "^")],
              lh=[(0, 4, ["Fb1", "Fb2"]), (4, 4, ["Cb2", "Cb3"], "^"), (8, 4, ["Bb1", "Bb2"], "^")],
              ped=[(0, "Mi♭ Si♭"), (12, "Fa♮ Do♮")], dyn=[(4, "f")],
              anm="rechts Viertelpause; links Fb1/Fb2 ohne marcato; Bb3 rechts von Hand (die Erkennung sah ihn nicht)"),
    174: dict(rh=[(0, 4, ["Ab3"])] + _four(1, "F5", "Db6 Ab5 F6") + _four(2, "Db5", "Ab4 F4 Db4"),
              lh=[(0, 24, ["Ab1", "Ab2"])], ped=[], dyn=[(4, "p")], tempo="a Tempo",
              anm="beat 3: Db5 Viertel, Sechzehntelpause, Ab4 F4 Db4; links Ab1/Ab2 in Takt 175 gebunden"),
    175: dict(rh=_four(0, "Eb5", "Db6 Gb5 Eb6") + [(4, 4, ["Gb4"])] + _three(1, "Eb4 Db4 Bb3")
              + _four(2, "Ab4", "Gb5 Db5 Ab5"),
              lh=[], ped=[], dyn=[], anm="links Ab1/Ab2 aus Takt 174 gehalten"),
    176: dict(rh=_four(0, "Ab4", "F5 Db5 Ab5") + [(4, 4, ["Ab4"])] + _three(1, "F4 Db4 Ab3")
              + _four(2, "F4", "Db5 Ab4 F5"),
              lh=[(0, 24, ["Ab1", "Ab2"])], ped=[], dyn=[], anm="links Ab1/Ab2 in Takt 177 gebunden"),
    # --- System 2 ---
    177: dict(rh=_four(0, "Gb4", "Db5 Bb4 Gb5") + [(4, 4, ["Db4"])] + _four(2, "Eb4", "Db5 Gb4 Eb5"),
              lh=_three(1, "Bb3 Gb3 Db3"), ped=[], dyn=[],
              anm="die drei Sechzehntel auf beat 2 im unteren System; Ab1/Ab2 aus Takt 176 gehalten"),
    178: dict(rh=_four(0, "Eb4", "Cb5 Gb4 Eb5") + [(4, 4, ["Gb4"])] + _four(2, "Ab4", "Eb5 Cb5 Ab5"),
              lh=[(0, 12, ["Db2", "Db3"])] + _three(1, "Eb4 Cb4 Gb3"), ped=[], dyn=[(4, "poco a poco cresc.")],
              anm="♭ vor C5 gilt im Takt (beat 3 Cb5); links auf beat 2 Eb4 Cb4 Gb3 ueber dem System"),
    179: dict(rh=_four(0, "Ab4", "Db5 Bb4 Ab5") + _four(1, "Bb4", "Gb4 Db4 Bb3") + _four(2, "Db5", "Bb5 Gb5 Db6"),
              lh=[(0, 12, ["Gb2", "Gb3"])], ped=[], dyn=[],
              anm="beat 2: Bb4 Viertel, Sechzehntelpause, dann Gb4 Db4 Bb3 (Hals nach unten)"),
    180: dict(rh=_four(0, "Db5", "Bb5 Gb5 Db6") + _four(1, "Gb5", "Db5 Bb4 Gb4") + _four(2, "F5", "Db6 Bb5 F6"),
              lh=[(0, 12, ["Eb2", "Eb3"])], ped=[], dyn=[]),
    # --- System 3 ---
    181: dict(rh=_four(0, "Db5", "Bb5 Gb5 Db6") + _four(1, "Db5", "Bb4 Gb4 Db4") + _four(2, "Eb5", "Db6 Gb5 Eb6"),
              lh=[(0, 12, ["Ab2", "Ab3"])], ped=[], dyn=[]),
    182: dict(rh=_four(0, "Eb5", "C6 F5 Eb6") + _four(1, "F5", "C5 Ab4 F4") + _four(2, "Ab5", "F6 C6 C7"),
              lh=[(0, 12, ["Ab1", "Ab2"])], ped=[], dyn=[(0, "sempre cresc.")], anm="(♮) ueber C6"),
    183: dict(rh=_four(0, "F5", "Bb5 G5 F6") + _four(1, "G5", "Db5 Bb4 F4") + _four(2, "Bb4", "G5 F5 Bb5", "8"),
              lh=[(0, 12, ["Ab2", "Ab3"])], ped=[], dyn=[],
              anm="♮ vor G5 (beat 1 und 3); beat 3 unter 8va (die Linie beginnt dort und reicht bis Takt 184)"),
    184: dict(rh=_four(0, "G4", "C5 Ab4 G5") + [(4, 4, ["Ab4"])] + _four(2, "C5", "Ab5 F5 C6"),
              lh=[(0, 12, ["Ab2", "Ab3"])] + _three(1, "C5 Ab4 F4"), **{"8va": {"rh": 1}}, ped=[], dyn=[],
              anm="rechts unter 8va, ♮ vor G4 und G5; links nach der Halben Violinschluessel fuer C5 Ab4 F4 (die "
                  "Erkennung las Bassschluessel), am Ende Bassschluessel"),
    # --- System 4 ---
    185: dict(rh=_four(0, "Bb4", "Ab5 F5 Bb5") + [(4, 4, ["C5"])] + _four(2, "C5", "Ab5 Gb5 C6"),
              lh=[(0, 8, ["Ab2", "Ab3"])] + _three(1, "Ab4 F4 C4") + [(8, 4, ["Ab3", "Eb4", "Gb4"])],
              **{"8va": {"rh": 1}}, ped=[], dyn=[],
              anm="rechts unter 8va; links Halbe, dann Violinschluessel: Sechzehntelpause, Ab4 F4 C4 und auf beat 3 "
                  "Ab3 Eb4 Gb4 (die Erkennung las Bassschluessel), am Ende Bassschluessel; Doppelstrich"),
    186: dict(rh=_z32(2, "Ab4 Db5 F5 Db6") + _z32(6, "Ab4 Db5 F5 Db6", "8") + [(12, 4, ["F5", "F6"])],
              lh=_z32(0, "Db3 Ab3") + _z32(1, "Db4 F4", place="oben") + _z32(4, "Db4 Ab4 Db5 F5", place="oben")
              + [(8, 4, ["Db2"]), (12, 4, ["F4"], "", "oben")],
              takte=4 / 3, ped=[], dyn=[(0, "f"), (12, "sempre f")], tempo="Molto slargando (4/4)",
              anm="je Schlag acht Zweiunddreissigstel, der untere Balken links, der obere rechts; die zweite obere "
                  "Gruppe unter 8va; beat 3 Viertelpause rechts, links Db2; beat 4 F5 F6 (F6 von Hand) ueber F4"),
    187: dict(rh=[(0, 4, ["Eb5", "Eb6"]), (4, 4, ["Db5", "Db6"]), (8, 2, ["Cb5", "Cb6"]),
                  (10, 2 + _T, ["Ab4", "Ab5"], ">"), (12 + _T, _T, ["Gb4", "Gb5"]), (12 + 2 * _T, _T, ["Ab4", "Ab5"])],
              lh=[(0, 4, ["Eb4"], "", "oben"), (4, 4, ["Db4"], "", "oben"), (8, 2, ["Cb4"], "", "oben"),
                  (10, 2 + _T, ["Ab3"], ">", "oben"), (12 + _T, _T, ["Gb3"], "", "oben"),
                  (12 + 2 * _T, _T, ["Ab3"], "", "oben")],
              takte=4 / 3, ped=[], dyn=[],
              anm="alles im oberen System, das untere leer; die Unterstimme (Bogen darunter) links; die Achtel auf "
                  "beat 3.5 mit Akzent oben und unten, an die erste Achtel der Triole gebunden"),
    # --- System 5 ---
    188: dict(rh=[(0, 4, ["Gb4", "Gb5"]), (4, 4, ["Fb4", "Fb5"])]
              + [(6.5 + i / 2, 3.5 - i / 2, [t]) for i, t in enumerate(["Ab3", "Cb4", "Fb4"])]
              + [(8, 2, ["Ab4"]), (10, 2, ["Cb4", "Cb5"]), (12, 2, ["Fb4", "Fb5"]), (14, 2, ["Gb4", "Gb5"])],
              lh=[(0, 4, ["Gb3"], "", "oben"), (4, 4, ["Fb3"])]
              + [(5 + i / 2, 5 - i / 2, [t]) for i, t in enumerate(["Db2", "Cb3", "Fb3"])]
              + [(10, 2, ["Cb3"]), (12, 2, ["Fb3"]), (14, 2, ["Gb3"])],
              takte=4 / 3, ped=[], dyn=[],
              anm="nach beat 2 ein Arpeggio in Zweiunddreissigsteln Db2 Cb3 Fb3 Ab3 Cb4 Fb4, jeder Ton an den Akkord "
                  "auf beat 3 gebunden (nur Ab4 neu angeschlagen; Zeit des Arpeggios genaehert: endet auf beat 3, "
                  "klingt bis 10); ♭ vor F und C gelten im Takt; beat 1 links Gb3 im oberen System"),
    189: dict(rh=_z32(2, "Ab3 Gb4 Db4 Ab4") + _z32(6, "Ab4 Gb5 Db5 Ab5") + _z32(10, "Ab5 Gb6 Db6 Ab6")
              + _z32(14, "Ab4 Gb5 Db5 Ab5"),
              lh=_z32(0, "Db2 Db3 Ab2 Gb3") + _z32(4, "Ab3") + _z32(4.5, "Eb4 Db4 Gb4", place="oben")
              + _z32(8, "Ab4 Eb5 Db5 Gb5", place="oben") + _z32(12, "Ab3") + _z32(12.5, "Eb4 Db4 Gb4", place="oben"),
              takte=4 / 3, ped=[(0, "Fa♯ Do♯")], dyn=[(0, "f")],
              anm="vier Gruppen zu acht Zweiunddreissigsteln, je vier am unteren Balken (links) und vier am oberen "
                  "(rechts); die dritte untere Gruppe ganz im oberen System"),
})

# --- Seite 12 (PDF-Seite 16, S257), alle Takte 4/4 ---


def _g32(beginning, tones, place=None):
    """Achtel und drei Zweiunddreissigstel danach (der Kopf der Achtel ist die erste Zweiunddreissigstel)."""
    t = tones.split()
    return [(beginning, 2, [t[0]], "") + ((place,) if place else ())] + _z32(beginning + 1 / 2, " ".join(t[1:]), place=place)


# Takt 190: Arpeggio Db2 bis Ab6 (die letzten zwei unter 8va) ohne Mass ueber die erste Haelfte (N8 a)
_A190 = _run(_sequence("lh", "Db2 Ab2 Db3 F3 Ab3") + _sequence("rh", "Db4 F4 Ab4 Db5 F5 Ab5 Db6")
              + _sequence("rh", "F5 Ab5", "8"), 0, 8)
_t192 = dict(BARS[188], lh=[(0, 4, ["Gb3"])] + BARS[188]["lh"][1:],
             anm="wie Takt 188, links Gb3 im unteren System; Zeit des Arpeggios genaehert wie dort")

BARS.update({
    # --- System 1 ---
    190: dict(rh=_A190["rh"] + [(8, 2, ["F6"], "8"), (10, 2, ["Ab5", "Ab6"]), (12, 2, ["Gb5", "Gb6"]),
                                (14, 2, ["F5", "F6"])],
              lh=_A190["lh"] + [(10, 2, ["Ab4"], "", "oben"), (12, 2, ["Gb4"], "", "oben"),
                                (14, 2, ["F4"], "", "oben")],
              takte=4 / 3, ped=[(0, "(Fa♮) (Do♮)")], dyn=[(8, "f")],
              anm="Arpeggio in Zweiunddreissigsteln (14 Toene, Db2 Ab2 Db3 doppelt gehalst) nach N8 a gleichmaessig "
                  "bis beat 3; 8va ab den letzten zwei Toenen bis zur ersten Achtel (F7); Db6 und die letzte "
                  "Arpeggio-Note von Hand (die Erkennung sah sie nicht); dann Achtel Ab Gb F ueber der Unterstimme"),
    191: dict(rh=[(0, 2, ["Eb5", "Eb6"]), (2, 4, ["Db5", "Db6"], ">"), (6, 4, ["Cb5", "Cb6"], ">"),
                  (10, 2 + _T, ["Ab4", "Ab5"], ">"), (12 + _T, _T, ["Gb4", "Gb5"]), (12 + 2 * _T, _T, ["Ab4", "Ab5"])],
              lh=[(0, 2, ["Eb4"], "", "oben"), (2, 4, ["Db4"], ">", "oben"), (6, 4, ["Cb4"], ">", "oben"),
                  (10, 2 + _T, ["Ab3"], ">"), (12 + _T, _T, ["Gb3"]), (12 + 2 * _T, _T, ["Ab3"])],
              takte=4 / 3, ped=[], dyn=[],
              anm="Achtel, Viertel, Viertel, Achtel, Triole; die Unterstimme im oberen System links bis beat 3, "
                  "dann links im unteren System; die Achtel auf beat 3.5 an die erste Triolenachtel gebunden"),
    192: dict(_t192),
    # --- System 2 ---
    193: dict(rh=_g32(2, "Ab4 Eb5 C5 Ab5") + _g32(6, "Bb4 F5 Db5 Bb5") + _g32(10, "C5 Ab5 Eb5 C6")
              + _g32(14, "Db5 Bb5 F5 Db6"),
              lh=_g32(0, "Gb3 C4 Ab3 Eb4") + _g32(4, "Gb3 Db4 Bb3 F4") + _g32(8, "Gb3 Eb4 C4 Ab4")
              + _g32(12, "Gb3 F4 Db4 Bb4"),
              takte=4 / 3, ped=[(0, "Do♮ Fa♮"), (12, "Do♭")], dyn=[(0, "mf")],
              anm="je Schlag links Achtel mit drei Zweiunddreissigsteln und Achtelpause, rechts Achtelpause und "
                  "dasselbe; ♮ vor C4, C5, C6; links in der vierten Gruppe Violinschluessel (die Erkennung las "
                  "Bassschluessel)"),
    # --- System 3 ---
    194: dict(rh=_g32(2, "Bb4 F5 D5 Bb5") + _g32(6, "Cb5 Gb5 Eb5 Cb6") + _g32(10, "D5 Bb5 F5 D6")
              + _g32(14, "Eb5 Cb6 Gb5 Eb6"),
              lh=_g32(0, "Ab3 D4 Bb3 F4") + _g32(4, "Ab3 Eb4 Cb4 Gb4") + _g32(8, "Ab3 F4 D4 Bb4")
              + _g32(12, "Ab3 Gb4 Eb4 Cb5"),
              takte=4 / 3, ped=[(12, "Fa♭ Ré♭")], dyn=[(0, "cresc."), (14, "sempre cresc.")],
              anm="links Violinschluessel; ♮ vor D4, D5, D6 und ♭ vor C gelten im Takt"),
    # --- System 4 ---
    195: dict(rh=_g32(2, "C5 G5 E5 C6") + _g32(6, "Db5 Ab5 F5 Db6") + _g32(10, "E5 C6 G5 E6")
              + _g32(14, "F5 Db6 Ab5 F6"),
              lh=_z32(0, "Bb3 E4 C4 G4", place="oben") + _z32(4, "Bb3 F4 Db4 Ab4", place="oben")
              + _z32(8, "Bb3 G4 E4 C5", place="oben") + _z32(12, "Bb3 Ab4 F4 Db5", place="oben"),
              takte=4 / 3, ped=[(0, "Do♮ Sol♮"), (1, "Fa♭"), (4, "(Fa♮)"), (8, "(Mi♮)")], dyn=[],
              anm="alles im oberen System (das untere leer, am Ende Bassschluessel); links je vier "
                  "Zweiunddreissigstel ohne Achtel; ♮ vor E, G, C wie gedruckt (Fa♭: E♮ der ersten Gruppe auf der "
                  "F-Saite); C♮4 der ersten Gruppe von Hand (die Erkennung sah ihn nicht)"),
    # --- System 5 ---
    196: dict(rh=_g32(2, "F5 Db6 Ab5 F6") + _g32(6, "Gb5 Db6 Ab5 Ab6") + _g32(10, "Ab5 F6 Db6 Ab6")
              + _g32(14, "Ab5 Gb6 Db6 Ab6"),
              lh=[(0, 2, ["Ab3"])] + _z32(1 / 2, "F4 Db4 Ab4", place="oben") + [(4, 2, ["Gb3"])]
              + _z32(4.5, "Db4 Ab3 Ab4", place="oben") + [(8, 2, ["F3"])] + _z32(8.5, "Db4 Ab3 Ab4", place="oben")
              + [(12, 2, ["Eb3"])] + _z32(12.5, "Db4 Ab3 Gb4", place="oben"),
              takte=4 / 3, ped=[], dyn=[],
              anm="links die Achtel im unteren System, die Zweiunddreissigstel im oberen; (♭) unter Gb3 und Eb3; "
                  "Toene in den Hilfslinien nach Zahl der Hilfslinien (Db6 in Gruppe 2, F6 in Gruppe 3 und Ab3 links "
                  "in Gruppe 2 von Hand)"),
})

# --- Seite 13 (PDF-Seite 17, S257), alle Takte 4/4, Ende des Stuecks ---


def _g3(beginning, tones, place=None):
    """Achtel und zwei Sechzehnteltriolen danach (der Kopf der Achtel ist die erste der Triole)."""
    t = tones.split()
    return [(beginning, 2, [t[0]], "") + ((place,) if place else ())] + [
        (beginning + (i + 1) * 2 / 3, 2 / 3, [x], "") + ((place,) if place else ()) for i, x in enumerate(t[1:])]


def _six(beginning, field_list):
    """Sechs Sechzehntel auf einen Schlag (Sextole ohne Ziffer): `felder` = Liste (Feld, Ton[, Ort])."""
    parts = {"rh": [], "lh": []}
    for i, (field, tone, *place) in enumerate(field_list):
        parts[field].append((beginning + i * 2 / 3, 2 / 3, [tone], "") + tuple(place))
    return parts


def _run200(c):
    """Takt 200 / 201: 22 Akkorde in Zweiunddreissigsteln ohne Mass (N8 a) von beat 2 bis 11, die letzten sieben
    unter 8va, dann der Schlussakkord bis beat 4; `c` = Schreibweise des C (Cb in 200, C in 201)."""
    batch = [f"{c}4", "Eb4", f"{c}4 Eb4", f"{c}4 Gb4", f"{c}4 Eb4 Gb4", f"{c}4 Eb4 Ab4", f"Eb4 Gb4 {c}5",
              f"Eb4 Gb4 {c}5", "Gb4 Ab4 Eb5", f"Gb4 {c}5 Eb5", f"Ab4 {c}5 Gb5", f"{c}5 Eb5 Gb5", f"{c}5 Eb5 Ab5",
              "Eb5 Gb5", f"Eb5 Gb5 {c}6"]
    stack8 = ["Gb4 Ab4 Eb5", f"Gb4 {c}5 Eb5", f"Ab4 {c}5 Gb5", f"{c}5 Eb5 Gb5", f"{c}5 Eb5 Ab5", f"Eb5 Gb5 {c}6",
               f"Eb5 Gb5 {c}6"]
    step = 7 / 22
    rh = [(4 + i * step, 2 * step, s.split(), "") for i, s in enumerate(batch)]
    rh += [(4 + (15 + i) * step, 2 * step, s.split(), "8") for i, s in enumerate(stack8)]
    rh += [(11, 1, ["Gb5", "Ab5", "Eb6"], "8")]
    lh = [(4, 2 * step, ["Eb3", "Gb3"]), (4 + step, 2 * step, ["Gb3", "Ab3"]),
          (4 + 2 * step, 2 * step, ["Gb3"]), (4 + 3 * step, 2 * step, ["Ab3"])]
    return rh, lh


_r200, _l200 = _run200("Cb")
_r201, _l201 = _run200("C")
_A207 = "Db2 Ab2 Db3 F3 Ab3 Db4 F4 Db5 Db5 Db6".split()

BARS.update({
    # --- System 1 ---
    197: dict(rh=[(0, 4, ["Ab4", "Bb4", "F5", "Bb5"], "8")] + _z32(6, "F4 Bb4") + _z32(10, "Ab4 Bb4 F5 Bb5")
              + _z32(14, "Ab4 Bb4 F5 Bb5"),
              lh=[(0, 4, ["D3", "Ab3", "Bb3", "F4"])] + _z32(4, "D2 Ab2 Bb2 F3 Ab3 Bb3") + _z32(8, "D3 Ab3 Bb3 F4")
              + _z32(12, "D3 Ab3 Bb3 F4"),
              takte=4 / 3, ped=[(4, "Do♭")], dyn=[(0, "ff")],
              anm="beat 1 Akkord (rechts unter 8va), dann je Schlag acht Zweiunddreissigstel aufwaerts, vier links "
                  "und vier rechts (die erste Gruppe sechs links); ♮ vor D2 und D3 (Bb7); links Akkord D3 Ab3 Bb3 F4 "
                  "von Hand (die Erkennung las ihn unvollstaendig)"),
    198: dict(rh=_z32(2, "Ab5 Bb5 F6 Bb6") + _z32(6, "Ab5 Cb6 F6 Ab6") + _z32(10, "Ab5 Bb5 F6 Bb6")
              + _z32(14, "Ab5 Cb6 F6 Ab6"),
              lh=_z32(0, "D4 Ab4 Bb4 F5", place="oben") + _z32(4, "Ab4 Cb5 Eb5 F5", place="oben")
              + _z32(8, "D4 Ab4 Bb4 F5", place="oben") + _z32(12, "Ab4 Cb5 Eb5 F5", place="oben"),
              takte=4 / 3, ped=[], dyn=[],
              anm="alles im oberen System, unterer Balken links; ♮ vor D4, ♭ vor C5 und C6 gelten im Takt; Bb6 auf der "
                  "fuenften Hilfslinie (Gruppen 1 und 3) von Hand gezaehlt"),
    # --- System 2 ---
    199: dict(rh=_z32(2, "Ab5 Bb5 F6 Bb6") + _z32(6, "Ab5 Cb6 F6 Ab6")
              + [(8, 4, ["D4", "Ab4", "Bb4", "F5", "Ab5", "Bb5", "F6", "Bb6"])],
              lh=_z32(0, "D4 Ab4 Bb4 F5", place="oben") + _z32(4, "Ab4 Cb5 Eb5 F5", place="oben"),
              takte=4 / 3, ped=[(8, "Fa♯ Ré♯ Si♮")], dyn=[],
              anm="wie Takt 198 erste Haelfte, dann auf beat 3 der Akkord D4 Ab4 Bb4 F5 Ab5 Bb5 F6 Bb6 (Bb7, die "
                  "Erkennung las dazu ein A6) und Viertelpausen; die Pedale bereiten Takt 200 vor (Fa♯ = Gb, "
                  "Ré♯ = Eb, Si♮ = Cb)"),
    200: dict(rh=[(0, 4, ["Ab4", "Cb5", "Eb5", "Cb6"])] + _r200,
              lh=[(0, 4, ["Eb3", "Ab3", "Cb4", "Gb4"])] + _l200,
              takte=4 / 3, ped=[(12, "Do♮ Si♯")], dyn=[(0, "sempre ff")],
              anm="Akkord, dann 22 Akkorde in Zweiunddreissigsteln ohne Mass (N8 a gleichmaessig, genaehert bis 11), "
                  "die letzten sieben und der Schlussakkord Gb5 Ab5 Eb6 unter 8va, Viertelpause auf beat 4; links die "
                  "ersten vier Stellen im unteren System; alle C als Ces (♭ gelten im Takt, Pedal Si♮)"),
    # --- System 3 ---
    201: dict(rh=[(0, 4, ["C5", "Eb5", "Gb5", "C6"])] + _r201,
              lh=[(0, 4, ["Ab3", "C4", "Eb4", "Gb4"])] + _l201,
              takte=4 / 3, ped=[(12, "Ré♭ Fa♮")], dyn=[],
              anm="wie Takt 200 mit C statt Ces (♮ vor C4, C5, C6; Pedal Do♮ Si♯)"),
    202: dict(rh=_six(0, [("lh", "Db2"), ("lh", "Ab2"), ("lh", "F3"), ("rh", "Ab3"), ("rh", "Db4"),
                            ("rh", "Ab4")])["rh"]
              + _six(4, [("lh", "Ab2"), ("lh", "Db3"), ("lh", "Ab3"), ("rh", "F3", "unten"), ("rh", "Db4"),
                           ("rh", "F4")])["rh"]
              + [(8 + _T, _T, ["Ab3", "C4", "F4", "Ab4"]), (12, _T, ["C4", "F4", "Ab4", "C5"]),
                 (12 + 2 * _T, _T, ["F4", "Ab4", "C5", "F5"])],
              lh=_six(0, [("lh", "Db2"), ("lh", "Ab2"), ("lh", "F3"), ("rh", "Ab3"), ("rh", "Db4"),
                            ("rh", "Ab4")])["lh"]
              + _six(4, [("lh", "Ab2"), ("lh", "Db3"), ("lh", "Ab3"), ("rh", "F3", "unten"), ("rh", "Db4"),
                           ("rh", "F4")])["lh"]
              + [(8, _T, ["C2", "F2", "Ab2", "C3"]), (8 + 2 * _T, _T, ["F2", "Ab2", "C3", "F3"]),
                 (12 + _T, _T, ["Ab2", "C3", "F3", "Ab3"])],
              takte=4 / 3, ped=[], dyn=[(0, "f")],
              anm="beats 1-2 je sechs Sechzehntel (ohne Ziffer) aufwaerts, links und rechts (die zweite rechte Gruppe "
                  "beginnt auf F3 im unteren System); beats 3-4 Achteltriolen "
                  "aus Akkorden, im Wechsel links und rechts (f-Moll); C2 F2 von Hand (die Erkennung sah nur Ab2 C3)"),
    # --- System 4 ---
    203: dict(rh=_six(0, [("lh", "Db3"), ("lh", "Ab3"), ("rh", "F4"), ("rh", "Ab4"), ("rh", "Db5"),
                            ("rh", "Ab5")])["rh"]
              + _six(4, [("lh", "Ab3"), ("lh", "Db4", "oben"), ("lh", "Ab4", "oben"), ("rh", "F4"), ("rh", "Db5"),
                           ("rh", "F5")])["rh"]
              + [(8 + _T, _T, ["Ab4", "C5", "F5", "Ab5"]), (12, _T, ["C5", "F5", "Ab5", "C6"]),
                 (12 + 2 * _T, _T, ["F5", "Ab5", "C6", "F6"])],
              lh=_six(0, [("lh", "Db3"), ("lh", "Ab3"), ("rh", "F4"), ("rh", "Ab4"), ("rh", "Db5"),
                            ("rh", "Ab5")])["lh"]
              + _six(4, [("lh", "Ab3"), ("lh", "Db4", "oben"), ("lh", "Ab4", "oben"), ("rh", "F4"), ("rh", "Db5"),
                           ("rh", "F5")])["lh"]
              + [(8, _T, ["C3", "F3", "Ab3", "C4"]), (8 + 2 * _T, _T, ["F3", "Ab3", "C4", "F4"]),
                 (12 + _T, _T, ["Ab3", "C4", "F4", "Ab4"])],
              takte=4 / 3, ped=[(0, "Si♭")], dyn=[],
              anm="wie Takt 202 eine Oktave hoeher; links der letzte Akkord im Violinschluessel (Ab3 C4 F4 Ab4, die "
                  "Erkennung las Bassschluessel)"),
    204: dict(rh=_g3(2, "Ab5 Db6 Ab6") + _g3(6, "F5 Db6 F6") + _g3(10, "Ab4 Db5 Ab5") + _g3(14, "F4 Db5 F5"),
              lh=_g3(0, "Ab4 Db5 F5") + _g3(4, "Bb4 Db5 Ab5") + _g3(8, "Ab3 Db4 F4") + _g3(12, "Bb3 Db4 Ab4"),
              takte=4 / 3, ped=[], dyn=[],
              anm="je Schlag links Achtel mit zwei Sechzehnteltriolen und Achtelpause, rechts Achtelpause und dasselbe; "
                  "links erst Violinschluessel (die Erkennung las Bassschluessel), ab beat 3 Bassschluessel"),
    # --- System 5 ---
    205: dict(rh=_g3(2, "Ab3 Db4 Ab4") + [(6, 2, ["F3"], "", "unten")] + [(6 + 2 / 3, 2 / 3, ["Db4"]),
                                                                      (6 + 4 / 3, 2 / 3, ["F4"])]
              + _g3(10, "Ab3 Db4 Ab4") + _g3(14, "Db6 F6 Ab6"),
              lh=_g3(0, "Ab2 Db3 F3") + _g3(4, "Bb2 Db3 Ab3") + _g3(8, "Db2 Ab2 F3") + _g3(12, "Db5 F5 Ab5", "oben"),
              takte=4 / 3, ped=[], dyn=[],
              anm="wie Takt 204 abwaerts; die zweite rechte Gruppe beginnt auf F3 im unteren System; beat 4 im oberen "
                  "System zwei Stimmen (unten Db5 F5 Ab5 links, oben nach der Achtelpause Db6 F6 Ab6); am Ende links "
                  "Violinschluessel"),
    206: dict(rh=[(0, 4, ["F6"], "8"), (12, 4, ["F4"], ">")],
              lh=[(0, 4, ["Db5"]), (4, 4, ["Db2", "Db3"], ">"), (8, 4, ["Ab2", "Ab3"], ">"), (12, 4, ["F3"])],
              takte=4 / 3, ped=[], dyn=[(4, "ff")],
              anm="rechts F6 unter 8va, Viertelpausen, F4 mit Akzent am selben Hals wie links F3; links Db5 im "
                  "Violinschluessel, dann Bassschluessel (die Erkennung las beides im Violinschluessel)"),
    207: dict(rh=[(i / 2, 16 - i / 2, [t]) for i, t in enumerate(_A207) if i >= 4],
              lh=[(i / 2, 16 - i / 2, [t]) for i, t in enumerate(_A207) if i < 4],
              takte=4 / 3, ped=[(0, "(Do♯)")], dyn=[], tempo="FIN",
              anm="Arpeggio in Zweiunddreissigsteln Db2 bis Db6, jeder Ton an den ganzen Schlussakkord gebunden (nicht "
                  "neu angeschlagen); Db5 doppelt (Pedal Do♯: einmal auf der C-Saite, wie gedruckt beide als Db5); "
                  "ueber Db6 eine Klammer mit G (wohl *gauche*: Seite 4 traegt dasselbe Zeichen als Paar D / G ueber den "
                  "Haenden, S259); die Erkennung las hier den Balken als Koepfe"),
})

# Takt 133 beat 1: F3 Bb3 (zweite Gruppe) stehen im unteren System
BARS[133]["lh"] += [e for e in BARS[133]["rh"] if e[0] < 3 and e[2][0] in ("F3", "Bb3")]
BARS[133]["rh"] = [e for e in BARS[133]["rh"] if not (e[0] < 3 and e[2][0] in ("F3", "Bb3"))]

# --- Pedale der Harfe (GS12 a, GS12-1 a, GS15-1 a; S259, GS-5-7) ---
# Das Diagramm beginnt in Des-Dur nach der Vorzeichnung (C D E F G A H: ♮ ♭ ♭ ♮ ♭ ♭ ♭); die gedruckten Wechsel in `ped`
# gelten an ihrer Stelle. Wo eine Note unter dem Diagramm nicht spielbar ist, steht hier der Wechsel nach ihrer
# Schreibweise am Anfang dieser Note: **Vermerk „ergaenzt“** — die Ausgabe druckt ihn nicht (GS15-1 a: der Vermerk steht
# nur hier, im Loop sehen alle Wechsel gleich aus). Je Takt (Anfang im Takt, Pedal wie in `ped`); im Kommentar die
# geschriebenen Toene, die den Wechsel brauchen. Doppelte Vorzeichen spielen auf der Saite ihrer Tonklasse (Bbb auf A♮).
# Erweist sich eine Stelle am Scan als gedruckt, wandert sie nach `ped`. Gerechnet mit dem Verfahren von
# `docs/modellierung/gezupfte-saite/proben/2026-12-08_S258_gs5_diagramm_druck.py` (111 in 74 Takten).
D_FLAT_MAJOR = (0, -1, -1, 0, -1, -1, -1)
ADDED = {
    4: [(8, "Do♭")],  # Cb3
    5: [(0, "Ré♮")],  # D5
    6: [(0, "Ré♭"), (8, "Do♮")],  # Db5, C5
    7: [(0, "La♮"), (8, "La♭")],  # A4, Ab5
    8: [(0, "Sol♮")],  # G5
    9: [(6, "Do♭"), (6, "Fa♭")],  # Cb5, Fb5
    10: [(1, "Sol♭"), (2, "La♮"), (8, "La♭")],  # Gb5, Bbb4, Ab4
    11: [(0, "Fa♮"), (6, "Fa♭")],  # F4, Fb5
    12: [(1, "La♮"), (8, "La♭")],  # Bbb5, Ab4
    13: [(0, "Fa♮")],  # F4
    14: [(8, "Do♮"), (10, "La♮")],  # C4, A5
    15: [(2, "La♭"), (2, "Ré♮"), (10, "Ré♭")],  # Ab5, D6, Db6
    29: [(5.5, "Sol♮")],  # G5
    34: [(0, "Do♮"), (0, "Sol♭")],  # C3, Gb3
    37: [(0, "Sol♮"), (4, "La♮")],  # G4, A4
    41: [(2, "La♭")],  # Ab4
    42: [(2, "Do♭")],  # Cb4
    43: [(0, "La♮"), (10, "Do♮")],  # A4, C5
    46: [(0, "Fa♭"), (5.333333333333333, "La♭")],  # Fb2, Ab4
    47: [(10, "Fa♮")],  # F4
    48: [(0.0, "Do♮"), (2.6666666666666665, "Sol♮")],  # C3, G4
    49: [(8, "Fa♮")],  # F4
    53: [(0, "Ré♮"), (5.5, "Mi♮")],  # D4, E3
    58: [(4.0, "Fa♭")],  # Fb4
    63: [(8, "Do♮")],  # C4
    64: [(0, "Sol♮")],  # G4
    65: [(0, "Mi♮")],  # E4
    67: [(0, "Mi♭"), (0, "Do♭")],  # Eb4, Cb5
    68: [(0, "Sol♭")],  # Gb2
    69: [(0, "Do♮")],  # C4
    72: [(2.6666666666666665, "Sol♮")],  # G4
    73: [(4, "Do♭"), (10.666666666666666, "Sol♭")],  # Cb4, Gb4
    77: [(9.333333333333334, "La♮")],  # A3
    78: [(1.3333333333333333, "Ré♮")],  # D3
    79: [(5.333333333333333, "La♭")],  # Ab4
    82: [(1.3333333333333333, "Ré♭"), (2.6666666666666665, "Fa♮")],  # Db3, F3
    85: [(0, "Fa♮")],  # F3
    98: [(10.0, "Do♭")],  # Cb5
    99: [(0.6666666666666666, "Ré♮")],  # D5
    100: [(3.333333333333333, "Ré♭"), (8.0, "Do♮")],  # Db4, C6
    101: [(0.6666666666666666, "La♮"), (8.666666666666666, "La♭")],  # A5, Ab5
    102: [(0.6666666666666666, "Sol♮")],  # G5
    103: [(4.666666666666667, "Do♭"), (5.333333333333333, "Fa♭")],  # Cb4, Fb4
    104: [(0.6666666666666666, "La♮"), (8.0, "La♭")],  # Bbb3, Ab4
    105: [(2.6666666666666665, "Fa♮"), (4.666666666666667, "Fa♭")],  # F4, Fb4
    106: [(0.0, "La♮"), (8.0, "La♭")],  # Bbb3, Ab4
    107: [(2.0, "Fa♮")],  # F4
    108: [(9.333333333333334, "La♮"), (10.0, "Do♮")],  # A5, C4
    109: [(0.6666666666666666, "Ré♮"), (2.6666666666666665, "La♭"), (8.666666666666666, "Do♭"),
          (11.333333333333332, "Ré♭")],  # D6, Ab4, Cb6, Db4
    110: [(0.6666666666666666, "Do♮")],  # C6
    114: [(9.333333333333334, "Sol♮")],  # G4
    117: [(0.0, "Sol♭")],  # Gb4
    118: [(9.333333333333334, "Ré♮")],  # D5
    122: [(6.0, "Do♭")],  # Cb5
    131: [(0, "Do♮"), (6, "Ré♭")],  # C4, Db4
    146: [(5, "Fa♭"), (6, "Do♭")],  # Fb5, Cb5
    150: [(0, "Do♮"), (1.0, "Fa♮"), (8, "Do♭")],  # C3, F4, Cb4
    155: [(8, "Fa♭")],  # Fb5
    160: [(0, "La♮"), (4, "Si♭")],  # Bbb3, Bb3
    161: [(0, "La♭")],  # Ab3
    162: [(0, "La♮")],  # Bbb4
    165: [(8, "La♭")],  # Ab4
    178: [(1, "Do♭")],  # Cb5
    182: [(1, "Do♮")],  # C6
    183: [(2, "Sol♮")],  # G5
    185: [(8, "Sol♭")],  # Gb4
    187: [(8, "Do♭")],  # Cb5
    188: [(4, "Fa♭")],  # Fb4
    191: [(6, "Do♭")],  # Cb5
    192: [(4, "Fa♭")],  # Fb4
    194: [(0.5, "Ré♮")],  # D4
    196: [(4, "Sol♭"), (12, "Mi♭")],  # Gb3, Eb3
    197: [(0, "Ré♮")],  # D3
    199: [(8, "Ré♮"), (8, "Si♭"), (8, "Fa♮")],  # D4, Bb4, F5
}


# --- Agogik (SPT-6b, S267): keine frei liegende Aufnahme (Bericht 53); Tafel nach AG4 a / AG6 a, Faktoren zum Grundtempo
# ♩ = 76: Poco rit. / Poco rall. / rall. Rampe auf 0,60 bis zum a Tempo; Fermate ueber einer Pause ohne Dehnung (Takte 33,
# 44, 63: beat 2 / 3 leer bzw. Achtelpause), ueber einer Note x 1,28, die Zeit dazu bis zum naechsten Einsatz: Takt 49
# (Triole auf beat 2, 4 Schritte, Einsatz bei 8) 0,781; Takt 87 (Schlusston Eb6 ab 10, 8 Schritte, naechster Einsatz
# Takt 88 Schritt 4: 6 / (6 + 0,28 * 8)) 0,728; Takt 91 (Eb6 ab 10, naechster Einsatz Takt 92 bei 0: 2 / (2 + 2,24))
# 0,472; Takt 94 (punktierte Halbe) 0,781. Meno mosso (Takt 38), Allegro con moto (Takt 95) und Molto slargando
# (Takt 186 mit dem Wechsel auf 4/4 — nach der Ausgabe S. 11 das Tempo eines Abschnitts, keine Rampe) bleiben im
# Grundtempo bis SPT-6c (AG5 a).
BARS[23]["agogik"] = [(8, 1.0)]
BARS[25]["agogik"] = [(4, 0.60, 3), (4, 1.0)]
BARS[49]["agogik"] = [(4, 0.781), (8, 1.0)]
BARS[87]["agogik"] = [(10, 0.728)]
BARS[88]["agogik"] = [(4, 1.0)]
BARS[91]["agogik"] = [(10, 0.472)]
BARS[92]["agogik"] = [(0, 1.0)]
BARS[94]["agogik"] = [(0, 0.781)]
BARS[95]["agogik"] = [(0, 1.0)]
BARS[124]["agogik"] = [(0, 1.0)]
BARS[125]["agogik"] = [(4, 0.60, 3), (4, 1.0)]
BARS[154]["agogik"] = [(0, 1.0)]
BARS[156]["agogik"] = [(0, 0.60, 3), (0, 1.0)]
