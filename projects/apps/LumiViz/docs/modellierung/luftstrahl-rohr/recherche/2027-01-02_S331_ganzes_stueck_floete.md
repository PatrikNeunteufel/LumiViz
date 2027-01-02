# Ganzes Stück mit Begleitung für die Flöte: Kandidaten (38-10)

> **Sitzung:** S331 (2027-01-02), Opus 5.6; Stufe 38-10 ([Konzept §6b](../../../audio/Instrumente_IC_Konzept.md)).  
> **Stand:** erledigt: FL44 a, Mozart KV 285 (Patrik, 2027-01-02), liegt als drei Loops vor (letzte Abschnitte). Vorher sind die kurzen Töne behoben (FL45 a, [38-9a](../2027-01-02_S331_tonbeginn.md)).

Gesucht ist ein ganzes Werk mit allen Sätzen, dessen Begleitung wir mit gerechneten Instrumenten spielen. Umfang der Querflöte: C4–C7. Kurze gestoßene Töne waren an der Flöte bei der Auswahl noch sehr leise
([Befund, §5](../2027-01-01_S331_instrumente_hoerliste.md)); deshalb zählt, wie viele Noten kurz und ungebunden sind.

## Kandidaten

| | Mozart, Quartett D-Dur KV 285 | Debussy, Sonate für Flöte, Viola und Harfe | Bach, Sonate h-Moll BWV 1030 | Fauré, Fantaisie op. 79 |
|---|---|---|---|---|
| Sätze | 3: Allegro, Adagio, Rondeau | 3: Pastorale, Interlude, Final | 4 (Andante, Largo e dolce, Presto, Gigue; im Satz drei Teile) | 1 Satz, 2 Teile: Andantino, Allegro |
| Dauer | rund 15 min (Aufnahme auf IMSLP 14:55) | 17 bis 18 min | nicht gemessen | 5 min |
| Begleitung | Violine, Viola, Cello | Viola, Harfe | Cembalo | Klavier |
| Alle Instrumente gerechnet | ja | ja | ja | ja |
| Ausgabe | Breitkopf & Härtel 1882, Platte W.A.M. 285, IMSLP #64154, 12 S., 2,12 MB, gemeinfrei | Durand 1916, Platte D. & F. 9427, IMSLP #917804, 40 S., 3,16 MB, gemeinfrei | LilyPond-Satz von Mutopia (Nr. 645) nach dem Autograph, gemeinfrei | Hamelle 1898, Platte J. 4283 H., IMSLP #904947 (17 S., 1,45 MB) und #904948 (Flöte), gemeinfrei |
| Lesbarer Satz der Noten | keiner gefunden | keiner gefunden | ja, vollständig | keiner gefunden |
| Umfang der Flöte | nicht am Druck geprüft | nicht am Druck geprüft | E4–G6, passt (Cembalo B1–C♯6, passt) | nicht am Druck geprüft |
| Tempo | Breidenstein ordnet jeden Satz ein (S. 154, 172 und Liste auf PDF-Seite 103), keine Zahl | Satzüberschriften, keine Zahl gefunden | nur die Angaben des Setzers | nicht geprüft |

## Kurze Noten bei Bach, gezählt

Tempo wie im Satz von Mutopia. „Gebunden“ heißt: unter einem Bogen an die vorige Note, aus dem LilyPond-Text der Flötenstimme gezählt.

| Teil | Tempo | Sechzehntel dauern | Sechzehntel, davon gebunden | Anteil aller Töne unter 300 ms |
|---|---|---|---|---|
| Andante | ♩ = 68 | 221 ms | 645, davon 29 | 66 % |
| Largo e dolce | Achtel = 60 | 500 ms | 55, keine; Zweiunddreißigstel (250 ms) 91, davon 6 | 60 % |
| Presto und Gigue | ♩ = 208 bis 176 | 72 bis 85 ms | 419, keine; Achtel (144 bis 170 ms) 315, davon 3 | 97 % |

Die Flöte stößt bei Bach also fast jeden kurzen Ton. Mit dem heutigen Ansatz wäre das Presto kaum zu hören.

## Was für die übrigen offen ist

Umfang, Takte und Bögen von Mozart, Debussy und Fauré stehen erst fest, wenn der Druck vorliegt. Zu Mozart: Das Rondeau trägt im Autograph „Allegretto“ (Breidenstein, S. 154), ist also langsamer, als es meist
gespielt wird; das Adagio hat durchgehendes Pizzicato der Streicher in Sechzehnteln (S. 172).

## KV 285 am Druck gezählt (S331)

Druck: Mozarts Werke, Serie 14 Nr. 28, Breitkopf & Härtel 1882, aus der
[Digitalen Bibliothek der Universität Łódź](https://bcul.lib.uni.lodz.pl/dlibra/publication/1454/edition/1140); liegt unter `…\cmake\quellen\ganze-stuecke\`.
IMSLP gab die Datei nicht ohne Bezahlung heraus.

Erste Lesung der Flötenstimme, nur für die Wahl des Stücks (die gültigen Noten stehen in `asset/loop/mozart_kv285_1.py` bis `_3.py`): [`2027-01-02_S331_kv285_floete_lesung.py`](../proben/2027-01-02_S331_kv285_floete_lesung.py). Jeder Takt geht in der Summe auf. Vorschläge
fehlen, und in einigen gebundenen Takten des Rondos stehen Platzhalter für die Tonhöhe. Für die Zählung genügt das.

| | Satz 1, Allegro | Rondo |
|---|---|---|
| Takte ohne Wiederholungen | 154 | 251 |
| Umfang der Flöte | D4–F6, passt | D4–E6, passt |
| Töne / Zungenstöße | 819 / 665 | 737 / 501 |
| angenommenes Tempo (kein Druckwert) | ♩ = 132 bis 144 | ♩ = 92 bis 104 |
| Sechzehntel dauern | 104 bis 114 ms | 144 bis 163 ms |
| Stöße, die kürzer als 120 ms klingen | 384 (58 %) | 39 (8 %) |
| Stöße, die kürzer als 200 ms klingen | 400 (60 %) | 242 (48 %) |

Gebundene Gruppen zählen als ein Stoß mit ihrer ganzen Länge, Staccato als halber Wert. Das Adagio ist nur angesehen, nicht gezählt: Es ist fast ganz gebunden oder lang.

Zum Vergleich der gemessene Flötenton ([Bericht §5](../2027-01-01_S331_instrumente_hoerliste.md)): mit 120 ms ist er an C5 55 LU und an C6 11 LU leiser als mit 1 s.

## Übertragung (S331)

Alle 440 Takte sind in allen vier Stimmen von Hand aus dem Druck gelesen. Jeder Takt geht in der Summe auf. Dagegen steht eine zweite Lesung mit
Audiveris 5.11.0: Jeder Takt, in dem beide Lesungen verschiedene Tonhöhen haben, ist noch einmal am Druck nachgesehen. Dabei war einmal die Lesung von Hand falsch (Satz 1, Takt 27,
Violine: a′ statt h′ als zweiter Ton), in allen übrigen Fällen die Erkennung, meist bei Vorzeichen und Vorschlägen.

**Grenze dieser Prüfung:** Verglichen sind nur die Tonhöhen. Bögen, Punkte und Dynamik sind einmal gelesen. Hat die Erkennung denselben Fehler gemacht wie die Lesung von Hand, fällt er nicht auf.

| | Takte | Töne im Loop | Flöte, Umfang | Flöte, angestoßene Töne | davon klingen kürzer als 120 ms / 80 ms |
|---|---|---|---|---|---|
| 1 Allegro | 154 | 3628 | D4–F6 | 661 | 434 / 23 |
| 2 Adagio | 35 | 822 | A4–E6 | 101 | 1 / 0 |
| 3 Rondeau | 251 | 3817 | D4–E6 | 502 | 45 / 6 |

Alle 2314 gebundenen Noten binden, keine Note liegt außerhalb ihres Instruments (Fall „Modelled loops 38-10“). Im Adagio spielen die Streicher *Pizzicato* mit dem Kern `bowedString`.

## Tempo

Gedruckt sind nur Wörter: *Allegro*, *Adagio*, *Rondeau*. Die Zahlen folgen den Spieldauern im Verzeichnis von iTunes (Feld `trackTimeMillis`, abgefragt 2027-01-02, fünf Länder), wie bei KV 498 (RO33 a).
Gleich lange Spuren zählen einmal. Die Dauern enthalten Stille am Rand.

| Satz | Spuren | Dauer, Median | Viertel | Tempo daraus | gesetzt |
|---|---|---|---|---|---|
| 1 Allegro, ohne Wiederholung | 7 (259 bis 326 s) | 292 s | 616 | 127 | |
| 1 Allegro, nur der erste Teil wiederholt | 36 (391 bis 445 s) | 415 s | 876 | 127 | |
| 1 Allegro, beide Teile wiederholt | 11 (542 bis 635 s) | 586 s | 1232 | 126 | ♩ = 126 |
| 2 Adagio | 52 | 164 s | 105 | 38 | ♩ = 38 |
| 3 Rondeau | 55 | 266 s | 550 | 124 | ♩ = 124 |

Im ersten Satz zerfallen die Dauern in drei Gruppen, die genau zu den drei Formen passen; die Zuordnung ist daraus geschlossen, nicht angegeben. Beim Rondeau sind die gedruckten Wiederholungen angenommen; ohne sie
wären es ♩ = 113. Breidenstein ordnet das Rondeau langsamer ein (Autograph „Allegretto“), nennt aber keine Zahl.

## Balance und Pegel

Gemessen an den vier einzeln gerechneten Stimmen, Momentary-Lautheit dort, wo beide klingen, Median:

| | Satz 1 | Satz 2 | Satz 3 |
|---|---|---|---|
| ohne Fader: Flöte gegen die drei Streicher | −2,9 dB | +0,5 dB | −3,7 dB |
| gesetzt: Flöte +7 dB (Satz 2: +4), Violine +3, Viola −2, Cello 0 | +3,7 dB | +3,6 dB | +3,0 dB |
| Spanne der Lautheit | 8,9 LU | 4,0 LU | 10,8 LU |
| Spitze bei Lautstärke 0,5, zwei Durchläufe | −4,019 dBFS | −3,949 dBFS | −4,727 dBFS |
| Lautstärke im Repo (LV1 a) | 0,6917 | 0,6862 | 0,7504 |

## Nicht weiter verfolgt

- **Mozart, Konzert für Flöte und Harfe KV 299:** braucht Oboen und Hörner; das Horn kommt erst nach der Stufe (FL7 a).
- **Fauré, Sicilienne op. 78:** im Druck für Cello und Klavier; eine gemeinfreie Fassung für Flöte ist auf IMSLP nicht belegt.
- **Debussy, Syrinx, und Bach, Partita BWV 1013:** ohne Begleitung.

## Quellen

- [IMSLP, KV 285](https://imslp.org/wiki/Flute_Quartet_in_D_major%2C_K.285_(Mozart%2C_Wolfgang_Amadeus)),
  [IMSLP, Debussy](https://imslp.org/wiki/Sonata_for_Flute%2C_Viola_and_Harp%2C_CD_145_(Debussy%2C_Claude)),
  [IMSLP, Fauré op. 79](https://imslp.org/wiki/Fantaisie%2C_Op.79_(Faur%C3%A9%2C_Gabriel)),
  [Mutopia, BWV 1030](https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=645); abgerufen 2027-01-02. Angaben aus den Feldern der Seiten.
- Dauer Debussy: [Wikipedia](https://en.wikipedia.org/wiki/Six_sonatas_for_various_instruments), nur aus der Zusammenfassung der Suche.
- Breidenstein 2019, *Mozart's Tempo-System*: `…\cmake\quellen\ganze-stuecke\`.
