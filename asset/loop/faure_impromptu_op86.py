"""Impromptu op. 86 (Gabriel Fauré, 1904) fuer Harfe als Daten (Teilplan GS-5, S255; Spielweisen_Konzept §5, GS3 a,
GS11 a). Quelle: Durand & Fils 1904, Plate D. & F. 6428 (spaeterer Abzug Durand & Cie), Scan archive.org
`impromptupourlah01faur`, abgelegt unter `…\\cmake\\quellen\\ganze-stuecke\\` (SHA256SUMS). Gemeinfrei.

Gelesen nach GS11 a: Notenerkennung mit Audiveris 5.11.0 (`musicxml_takte.py`), Takt fuer Takt am Scan berichtigt und
mit der Rueckprojektion `pruefbild_takte.py` gegen das Notenbild geprueft (Abgleich Lage fuer Lage mit den erkannten
Koepfen). **Stand: Seiten 1–4 (Takte 1–76) gelesen und geprueft (Seite 4 in S256); Seiten 5–13 (Takte 77–210 nach
den Takten der Erkennung) offen.** Unsicher (in `anm`): Zeit der Triolen in den Takten 43 und 48; Takt 53 Arpeggio als
Zweiunddreissigstel ab beat 2 (kleine Koepfe, gebunden in den Schlussakkord). Ueber den Taktstrich gebundene Toene
(Takte 54/55, 56/57) stehen als eine laengere Note im ersten Takt. `8va` = {Feld: Oktaven} fuer Stellen unter 8va (Takte 26–29 rechts); Zeichen "^" = marcato.
Dynamik vorlaeufig (Gabeln ueber
mehrere Takte als „cresc.“ je Takt), Pedalwechsel der Harfe noch nicht eingetragen.

Einheiten: Schritte zu je einem Sechzehntel; ein 3/4-Takt hat 12 Schritte. Je Takt `rh` (oberes System), `lh`
(unteres) = Liste (Anfang, Dauer, [Tonnamen geschrieben, mit Vorzeichen wie gemeint], Zeichen, System): Zeichen ist ein
Text aus ">" (Akzent) und "o" (Flageolett: geschrieben, klingt eine Oktave hoeher); System "oben" / "unten", wo eine
Hand im anderen System steht. `ped` = Pedalwechsel der Harfe nach der Ausgabe (Liste (Anfang, "Ré♭ Fa♮" ...)),
`dyn` wie in `nocturne_op9_2.py`, `anm` = Bemerkungen zur Lesung.
"""

TAKTE = {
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
TAKTE[29]["rh"][3] = (3.5, 0.5, ["Db6"])
TAKTE[29]["rh"].insert(4, (4, 0.5, ["C6"]))

TAKTE.update({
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
_LAUF32 = (["Ab2", "Bb2", "Db3", "Db3", "Eb3", "F3", "Ab3", "Ab3", "Bb3"],  # links
           ["Db4", "Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5"],  # rechts
           ["F3", "Ab3", "Ab3", "Bb3"],  # links
           ["Db4", "Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5", "Db5", "Eb5", "F5", "Ab5", "Ab5"],  # rechts
           ["Db4", "Eb4", "F4", "Ab4", "Ab4", "Bb4", "Db5", "Db5", "Eb5", "F5", "Ab5", "Ab5", "Bb5", "Db6", "Db6", "Eb6",
            "F6"],  # rechts
           ["Ab5", "Ab5", "Bb5", "Db6", "Db6", "Eb6"])  # rechts unter 8va (geschrieben)
_folge = [("lh", t) for t in _LAUF32[0]] + [("rh", t) for t in _LAUF32[1]] + [("lh", t) for t in _LAUF32[2]] \
    + [("rh", t) for t in _LAUF32[3]] + [("rh", t) for t in _LAUF32[4]] + [("rh8", t) for t in _LAUF32[5]]
_schritt = 12 / (len(_folge) + 1)  # die erste Stelle ist die Pause ueber dem Db2
_t32 = dict(lh=[(0, 12, ["Db2"])], rh=[], ped=[(0, "Sol♯ Do♯")], dyn=[(0, "p"), (1, "dim.")],
            anm="perdendosi; Lauf gleichmaessig verteilt (N8 a); die letzten sechs rechts unter 8va")
for _i, (_h, _ton) in enumerate(_folge, 1):
    if _h == "rh8":  # unter 8va: geschrieben, Zeichen "8" hebt beim Schreiben um die Oktave
        _t32["rh"].append((_i * _schritt, 2 * _schritt, [_ton], "8"))
        continue
    _t32[_h].append((_i * _schritt, 2 * _schritt, [_ton]))
TAKTE[32] = _t32

def _triolen(schlag, toene, start=0):
    """Achteltriolen eines Schlags: Toene ab Triolenstelle `start` (0, 1, 2), je 4/3 Schritte."""
    return [(4 * schlag + (start + i) * 4 / 3, 4 / 3, [t]) for i, t in enumerate(toene)]


# Meno mosso: links die Triolen-Figur (Pause, x, y | z, y, x | Pause, y, x), dazu ein tiefer Ton als punktierte Halbe
def _figur(a, b, c):
    return _triolen(0, [a, b], 1) + _triolen(1, [c, b, a]) + _triolen(2, [b, a], 1)


TAKTE[33] = dict(rh=[(0, 4, ["F6"])], lh=[(0, 4, ["Db4", "Ab4", "F5"]), (8, 4, ["F1", "F2", "Bb2", "Db3", "F3", "Bb3"])],
                 **{"8va": {"rh": 1}}, ped=[], dyn=[(0, "pp"), (8, "f")], tempo="Fermate auf beat 2; a Tempo ab beat 3",
                 anm="links beat 1 im Violinschluessel (Db4 Ab4 F5), beat 3 wieder Bassschluessel")

TAKTE.update({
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
    38: dict(rh=[], lh=_figur("Eb3", "A3", "Eb4"), ped=[], dyn=[(0, "p")], tempo="Meno mosso, a piacere"),
    39: dict(rh=[], lh=[(0, 12, ["F2"])] + _figur("Eb3", "A3", "Eb4"), ped=[], dyn=[]),
    40: dict(rh=[(0, 4, ["Eb5"]), (4, 4, ["Db5"]), (8, 4, ["C5"])],
             lh=[(0, 12, ["F2"])] + _figur("Eb3", "A3", "Eb4"), ped=[], dyn=[], anm="dolce"),
    41: dict(rh=[(0, 2, ["Bb4"]), (2, 2, ["Ab4"])] + _triolen(1, ["F4", "Eb4", "F4"]) + [(8, 2, ["Eb4"]), (10, 2, ["Db4"])],
             lh=[(0, 12, ["F2"])] + _figur("F3", "Ab3", "Db4"), ped=[], dyn=[]),
    42: dict(rh=[(2, 4, ["Cb4"]), (6, 4, ["Cb5"]), (10, 2, ["Bb4"])],
             lh=[(0, 12, ["F2"])] + _triolen(0, ["Eb3", "Gb3"], 1) + _triolen(1, ["Eb4", "Gb3", "Eb3"])
             + _triolen(2, ["Db4", "Gb3", "Eb3"]),
             ped=[], dyn=[(0, ">")]),
    43: dict(rh=[(0, 8, ["A4"])] + _triolen(1, ["A3", "Eb4", "Gb4"]),
             lh=_triolen(0, ["F2", "Eb3"], 1) + [(4, 4 / 3, ["A3"]), (8, 2, ["F4"]), (10, 2, ["C5"])],
             ped=[], dyn=[],
             anm="unsicher: Zeit der Triole rechts und des A♮3 links (beat 2); links ab beat 3 Violinschluessel"),
    44: dict(rh=_triolen(1, ["A5", "Eb6", "F6"]), lh=[(0, 2, ["Eb5"])],
             ped=[], dyn=[], tempo="Fermate auf beat 3", anm="♮ vor A5; links Violinschluessel, am Ende Bassschluessel"),
})

TAKTE.update({
    45: dict(rh=[(0, 4, ["Gb4", "Gb5"]), (4, 4, ["F4", "F5"]), (8, 4, ["Eb4", "Eb5"]), (8 + 8 / 3, 4 / 3, ["A4"], "", "oben")],
             lh=_triolen(0, ["F2", "Eb3"], 1) + _triolen(1, ["A3", "Eb3", "A3"]) + _triolen(2, ["A3"], 1),
             ped=[(0, "Do♭")], dyn=[],
             anm="die dritte Triole links endet mit A♮4 im oberen System; ♮ vor A3 gilt im Takt"),
    46: dict(rh=_triolen(0, ["Eb5", "Eb5", "Db5"]) + _triolen(1, ["Bb4", "Ab4", "Bb4"]) + [(8, 2, ["Ab4"]), (10, 2, ["Gb4"])],
             lh=[(0, 4, ["Fb2"])] + _triolen(0, ["Gb3", "Bb3"], 1) + _triolen(1, ["Db4", "Bb3", "Gb3"])
             + _triolen(2, ["Db4", "Bb3"], 1),
             ped=[], dyn=[], anm="(♭) ueber dem Ab4 (Hoeflichkeit nach A♮)"),
    47: dict(rh=[(2, 4, ["Gb3", "Gb4"]), (6, 4, ["Gb4", "Gb5"]), (10, 2, ["F4", "F5"])],
             lh=[(0, 4, ["Eb2"]), (2, 2, ["Eb3"])] + _triolen(1, ["Eb4", "Cb4", "Gb3"]) + _triolen(2, ["Db3", "Bb3"]),
             ped=[], dyn=[(4, ">")], anm="(♮) ueber F5"),
    48: dict(rh=[(0, 8, ["E4", "E5"])] + _triolen(2, ["E4", "Bb4", "Db5"]),
             lh=_triolen(0, ["C3", "Bb3", "G4"], 0) + [(4, 4, []), (8, 2, ["C5"]), (10, 2, ["G5"])],
             ped=[(0, "Fa♭")], dyn=[],
             anm="E♮ = Fb nach dem Pedal; links ab beat 3 Violinschluessel; unsicher: Zeit der Triole links"),
    49: dict(rh=_triolen(1, ["E5", "Bb5", "C6"], 0) + [(8, 4, ["C4", "F4"])],
             lh=[(0, 2, ["Bb5"]), (8, 4, ["C2", "C3", "F3", "Ab3"])],
             ped=[(0, "Fa♭"), (12, "♮")], dyn=[(8, "f")], tempo="Fermate auf beat 2; a Tempo ab beat 3",
             anm="Triole rechts unter 8va (Zeichen 8); Akkorde beat 3 von Hand (Erkennung sah sie nicht)"),
})
TAKTE[48]["lh"] = [e for e in TAKTE[48]["lh"] if e[2]]
TAKTE[49]["rh"][:3] = [(a, d, t, "8") for a, d, t in TAKTE[49]["rh"][:3]]

# --- Seite 4 (PDF-Seite 8, S256) ---
# Takt 53: nach dem Akkord ein Arpeggio in Zweiunddreissigsteln (kleine Koepfe) durch beide Systeme, jeder Ton mit
# Haltebogen in den hohlen Schlussakkord (Halbe ab beat 2) — als Lauf ab beat 2, jeder Ton klingt bis zum Taktende.
_ARP53 = [("lh", t) for t in ("C2", "G2", "C3", "E3", "G3", "C4")] + [("rh", t) for t in ("E4", "G4", "C5", "E5")]
_t53 = dict(rh=[(0, 4, ["D4", "F4", "Ab4", "D5"])], lh=[(0, 4, ["F2", "F3"])],
            ped=[(12, "Sol♭ Ré♭")], dyn=[],
            anm="Arpeggio C-Dur (E♮ und G♮ wie gemeint; G2, G3 ohne Zeichen, das G♮ des Pedals gilt) als "
                "Zweiunddreissigstel ab beat 2, alle Toene gebunden bis Taktende; E5 nur im Schlussakkord")
for _i, (_h, _ton) in enumerate(_ARP53):
    _t53[_h].append((4 + _i / 2, 12 - (4 + _i / 2), [_ton]))

TAKTE.update({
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
             + _triolen(1, ["Fb4", "Ab4", "Fb4"]) + _triolen(2, ["Eb4"]),
             lh=[(0, 4 / 3, ["Ab2"]), (8 / 3, 4 / 3, ["Ab3"]), (8 + 4 / 3, 4 / 3, ["Bb3"]), (8 + 8 / 3, 4 / 3, ["Gb3"])],
             ped=[(8, "Fa♮")], dyn=[(0, "cresc."), (6, "dim.")],
             anm="oben synkopiert (Achtelpause, Viertel, Viertel, Achtel); die Triole in beat 3 beginnt mit Eb4 im "
                 "oberen System und geht links weiter; Gabeln < >"),
    # --- System 3 ---
    59: dict(rh=[(0, 8, ["A4", "A5"]), (2, 2, ["Gb5"])] + _triolen(1, ["Eb5", "Db5", "Eb5"])
             + [(8, 8 / 3, ["Db5"]), (8 + 8 / 3, 4 / 3, ["C5"])],
             lh=[(0, 4 / 3, ["F2"]), (4 / 3, 4 / 3, ["Eb3"]), (8 / 3, 4 / 3, ["A3"]), (6, 2, ["Eb4"]), (10, 2, ["A3"])],
             ped=[(0, "La♮ Do♮")], dyn=[], anm="A4/A5 hohl (Halbe); beat 3 rechts Triole Viertel + Achtel"),
    60: dict(rh=[(0, 12, ["Bbb4", "Bbb5"], ">"), (2, 2, ["Db5"])] + _triolen(1, ["Bbb4", "Gb4", "Bbb4"])
             + [(8, 8 / 3, ["Cb5"]), (8 + 8 / 3, 4 / 3, ["Bbb4"])],
             lh=[(0, 4 / 3, ["Eb2"]), (4 / 3, 4 / 3, ["Db3"]), (8 / 3, 4 / 3, ["Gb3"]), (6, 2, ["Db4"]), (10, 2, ["Gb3"])],
             ped=[(0, "Do♭")], dyn=[(8, "dim.")], anm="punktierte Halbe Bbb4/Bbb5 mit Akzent"),
    61: dict(rh=[(0, 12, ["Bbb4", "Bbb5"], ">"), (2, 2, ["Bbb4"])] + _triolen(1, ["Gb4", "F4", "Gb4"])
             + [(8, 8 / 3, ["F4"]), (8 + 8 / 3, 4 / 3, ["Eb4"])],
             lh=[(0, 4 / 3, ["Cb3"]), (4 / 3, 4 / 3, ["Gb3"]), (8 / 3, 4 / 3, ["Eb4"]), (6, 2, ["Bbb3"]), (10, 2, ["Cb3"])],
             ped=[], dyn=[], anm="Achtel Bbb4 in beat 1 von Hand (Erkennung sah sie nicht)"),
    62: dict(rh=_triolen(1, ["Eb4", "F4", "A4"]) + _triolen(2, ["Eb5", "F5", "A5"]),
             lh=_triolen(0, ["F2", "Eb3", "A3"]), ped=[], dyn=[],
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
             + _triolen(2, ["C4", "F4", "Ab4"]),
             ped=[], dyn=[], tempo="espressivo",
             anm="Klammern G / D: linke / rechte Hand; die Triolen enden auf dem Schlag mit marcato"),
    72: dict(rh=[(0, 2, ["Db5", "Db6"]), (2, 2, ["F5"])] + _triolen(1, ["Db5", "C5", "Db5"])
             + [(8, 2, ["C5"]), (10, 2, ["Bb4"])],
             lh=_triolen(0, ["Eb3", "Bb3", "G4"]) + _triolen(1, ["F4", "Ab3"], 1) + _triolen(2, ["G3", "Eb4"], 1),
             ped=[], dyn=[]),
    # --- System 6 ---
    73: dict(rh=[(16 / 3, 4 / 3, ["Eb4"]), (20 / 3, 4 / 3, ["Ab4"]), (8, 4, ["Cb5"], "^")],
             lh=[(0, 4, ["Ab1", "Ab2"]), (4 / 3, 4 / 3, ["Eb3"]), (8 / 3, 4 / 3, ["Ab3"]), (4, 4, ["Cb4"], "^")]
             + _triolen(2, ["Bb3", "Eb4", "Gb4"]),
             ped=[], dyn=[], anm="wie Takt 71 einen Ton tiefer; (♭) unter Gb4"),
    74: dict(rh=[(0, 2, ["Cb5", "Cb6"]), (2, 2, ["Eb5"])] + _triolen(1, ["Cb5", "Bb4", "Cb5"])
             + [(8, 2, ["Bb4"]), (10, 2, ["Ab4"])],
             lh=_triolen(0, ["Db3", "Ab3", "F4"]) + _triolen(1, ["Eb4", "Gb3"], 1) + _triolen(2, ["F3", "Db4"], 1),
             ped=[], dyn=[]),
    75: dict(rh=[(4, 4, ["Db5", "Db6"]), (8, 4, ["Bb4", "Bb5"])],
             lh=_triolen(0, ["Gb2", "Db3", "Bb3"]) + _triolen(1, ["Gb4", "Db4"], 1) + _triolen(2, ["Db4", "Gb3"], 1),
             ped=[(0, "Mi♮ Do♮")], dyn=[(4, "dim.")]),
    76: dict(rh=[(4, 4, ["E5", "E6"]), (8, 4, ["Bb4", "Bb5"])],
             lh=_triolen(0, ["C3", "G3", "Bb3"]) + _triolen(1, ["G4", "Db4"], 1) + _triolen(2, ["G3", "C3"], 1),
             ped=[(0, "Sol♮")], dyn=[(4, "dim.")]),
})
