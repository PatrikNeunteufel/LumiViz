# asset/loop — Kit, Instrumente und Beispiele für den Loop

Konzept: `projects/apps/LumiViz/docs/audio/Loop_Konzept.md` (Entscheid L5 a:
das mitgelieferte Kit wird gerechnet, nicht bezogen).

## kit/

Sechs Klänge, 44100 Hz, 16 Bit, Mono. Der Dateiname ist der Name im Loop:
`kick.wav` ist `kit:kick`.

| Datei | Im Loop | Länge | Wie gerechnet |
|---|---|---|---|
| `kick.wav` | `kit:kick` | 500 ms | Sinus, der von 160 auf 45 Hz fällt, kurzer Klick, leicht gesättigt |
| `snare.wav` | `kit:snare` | 300 ms | zwei Töne (185 und 330 Hz) und Rauschen über 1800 Hz |
| `hat_closed.wav` | `kit:hat_closed` | 90 ms | sechs Rechteck-Töne in unharmonischem Abstand und Rauschen, nur über 7 kHz |
| `hat_open.wav` | `kit:hat_open` | 500 ms | wie die geschlossene, klingt länger aus |
| `clap.wav` | `kit:clap` | 350 ms | Rauschen um 1200 Hz, drei kurze Schläge, dann der Ausklang |
| `tom.wav` | `kit:tom` | 450 ms | Sinus, der von 200 auf 110 Hz fällt |

Erzeugt mit `kit/make_kit.py` (Python 3 mit numpy):

```
python asset/loop/kit/make_kit.py
```

Das Skript nimmt keinen Zufall von außen; zwei Läufe ergaben bytegleiche
Dateien (S108, Python 3.12.0, numpy 2.5.0). Auf einer anderen Fassung von
numpy kann die letzte Stelle einer Rechnung abweichen — maßgebend sind die
Dateien im Repo, nicht ein neuer Lauf.

An den Klängen gibt es keine fremden Rechte: sie sind gerechnet, nicht
aufgenommen.

## instruments/

Die neunzig mitgelieferten Instrumente (bis S122 fünfundfünfzig; die fünfunddreißig
aus S123 stehen im Abschnitt S123 unten), je eine Datei `.lvinst` (JSON). Der
Dateiname ist der Name im Loop: `piano.lvinst` ist das Instrument `piano`.
Im Programm steht kein Instrument — maßgebend sind diese Dateien (Entscheide
Patrik S110, I2 b und I3 a). Die Felder beschreibt das Konzept §4f.

**Sechs davon sind Drums** (`drum_kick`, `drum_tom`, `drum_snare`, `drum_clap`,
`drum_hat_closed`, `drum_hat_open`; S117, Stufe 11f): gerechnete Schläge neben
dem Kit, erzeugt mit `make_drums.py`, Fassung 6 — **Kick und Clap seit S118
(Stufe 16e) in Fassung 7**: sie nutzen die Reihe einer Schicht (Signal path),
der Kick mit Drive hinter der Envelope, der Clap mit Hochpass und Bandpass
hintereinander. Ein LumiViz vor S118 liest diese beiden nicht. Sie sind **für die Note C2
gebaut** — eine andere Note verschiebt den ganzen Schlag — und leiser als ein
Klang des Kits. Gegen das Kit gemessen, nicht gehört (Konzept §4h).

Seit S114 stehen die übrigen neunundvierzig in **Fassung 3**, und alle tragen `category`
(eine von neun Arten), `genres` und `description` — für das Fenster
„Instruments" (Konzept §4h, Entscheid F3 b). Die drei Angaben pflegt
**`instrument_catalog.py`**: Art und Beschreibung stehen dort in einer Tabelle
(nach Titel und Aufbau gesetzt, nicht nach Gehör), die Genres zählt es aus den
mitgelieferten Loops — ein Instrument trägt das Genre jedes Loops, in dem es
steht (Guitar und Violin stehen in keinem). Wer ein Instrument dazulegt, trägt
es dort ein und ruft `python asset/loop/instrument_catalog.py`;
`make_examples.py`, `make_genres.py` und `make_drums.py` rufen es von selbst. Eigene
Instrumente gehören nicht hierher: sie liegen im Benutzerordner der App unter
`instruments` und heißen im Loop `user:<name>` (Entscheid P2 a).

**Quellen der Werte (S177, Stufe 34f, IK2-12 a, WZ1 a, WZ2 a):** jede Kurve einer
Kern-Schicht nennt in `sources` die Schlüssel ihrer Quellen (`.lvinst` seit Fassung 22);
das Register ist **`instrument_quellen.json`** (Schlüssel, Nennung, Lizenz, ob die
Nennung Pflicht ist, ob Werte daraus ausgeliefert werden dürfen; die Einträge aus
InstrumentsCalculation `UEBERNAHME_LUMIVIZ.md` §3 und die des Flügels; `lumiviz` für
eigene Vorgaben). Es geht nicht mit. Die Nennungen schreibt
`python asset/loop/make_instrument_credits.py` ab der Marke in
**`instruments/CREDITS.md`** (die geht mit); `--pruefe` meldet nur. Der Unit-Test
`*Instrument Quellen*` wird rot, wenn ein Wert eine Quelle nennt, die nicht im
Register steht oder aus der nichts ausgeliefert werden darf (etwa CC BY-ND), oder
wenn eine Pflichtquelle in `CREDITS.md` fehlt.

Seit S180 (QM1 a, `.lvinst` Fassung 23) tragen auch die Werte ohne Kurve ihre Quellen,
im Block `coreSources` neben `coreParams` (je Name die Schlüssel, immer geschrieben).
Die Quellen je mitgeliefertem Instrument stehen im Code bei den Vorlagen
(`InstrumentModels`, `sourcesOfDrum`, `sourcesOfToneBar`; der Flügel aus der Tafel).
Ändern sie sich, ohne dass ein Wert sich ändert — **ohne neu zu stimmen**:

    LUMIVIZ_CORE_SOURCES_WRITE=1 LumiViz.UnitTests --test-case="Instrument sources QM1 a: the*"
    python asset/loop/instrument_katalog.py
    python asset/loop/make_instrument_credits.py

**Gestimmte Werte und Bezug (S177, Stufe 34f, IK2-10 a, IK2-11 a):** ein Kern kann
Kurven tragen, die ein Werkzeug aus anderen Werten rechnet (gestimmt, mit dem Abdruck
ihrer Eingaben unter `tuned`), und einen Bezug des Ausgangs. Neu rechnet sie

    out\build\windows-ninja-release-clang\exec\InstrumentTuneTool\bin\Release\InstrumentTuneTool.exe asset\loop\instruments\<name>.lvinst --reference
    python asset/loop/instrument_katalog.py

(`--all` stimmt jeden gestimmten Wert, `--check` schreibt nichts und meldet). Der
Unit-Test `*Instrument Stimmen*` wird rot, wenn ein Abdruck nicht mehr zu den
Eingaben passt oder der Bezug vom neu gerechneten abweicht. Seit S178 (Stufe 34g)
tragen die neun Stabspiele des Kerns `bar` beides (der Pegel des Partners, die
Fenster des Bogens, der Bezug) — Abschnitt „S178, Stufe 34g“ unten.

**Pegel (S139, Stufe 27c):** jedes mitgelieferte Instrument außer den Drums misst mit der
Standardprobe gleich laut (−13,4 LUFS, Loop_Konzept §4n). Das `level` dafür steht in
**`instrument_levels.py`** (`LEVELS`, je Instrument alt und neu); `instrument_catalog.ergaenze`
setzt es, auch wenn ein Skript das Instrument neu schreibt; die Datei behält ihre Fassung. Wer ein
Instrument im Klang ändert: messen (`LUMIVIZ_LEVEL_FILE=<datei.tsv>`, Fall „Loop Pegel:
Messung“ in `test_LoopLevel.cpp`), dann `python asset/loop/instrument_levels.py --messung
<datei.tsv>`. Ein Loop-Skript, das neu läuft, schreibt seine Loops mit den alten
Muster-Lautstärken (Fassung unter 11) — danach `python asset/loop/instrument_levels.py --loops`:
es zieht sie nach (Muster mal alt/neu, der Überschuss in den Fader des Kanals) und setzt
Fassung 11.

**Lautstärke der Loops mit Kern (S185, LV1 a):** kein mitgelieferter Loop kommt über −1 dBFS
(Wächter `Loop Peak LV1 a` in `test_LoopValues.cpp`, über zwei Durchläufe; Ausnahme
`full/nocturne_demo` nach NP2 a; `full/impromptu_op86_demo` setzt seine Lautstärke im Schreiber) — der Begrenzer am Ausgang arbeitet bei keinem. Die Loops unter
`modelled_instruments/` (ohne `full/`) bekommen die höchste Lautstärke bis 1, bei der das gilt; sie
steht als gemessene Tafel in **`loop_volume.py`** (`VOLUMES`), die fünf Skripte der Loops mit Kern
lesen sie. Nach einer Klangänderung an einem Instrument mit Kern: messen
(`LUMIVIZ_LOOP_PEAKS_FILE=<datei.tsv>`, Fall `Loop Peak LV1 a*`), dann
`python asset/loop/loop_volume.py --measurement <datei.tsv>` (setzt nur das Feld `volume` der
Loops), dann `loop_werte.txt` nur in den geänderten Zeilen.

| Datei | Titel | Wie gerechnet |
|---|---|---|
| `bass.lvinst` | Bass | Säge mit Tiefpass, den die Hüllkurve kurz öffnet |
| `guitar.lvinst` | Guitar | die gezupfte Saite |
| `lead.lvinst` | Lead | Rechteck mit Vibrato |
| `organ.lvinst` | Organ | Sinus mit Obertönen, steht, solange die Note dauert |
| `piano.lvinst` | Piano | Sinus mit fünf Obertönen, harter Einsatz, klingt ab — wie ein E-Piano |
| `strings.lvinst` | Strings | drei verstimmte Sägen, weicher Einsatz, leichtes Vibrato |
| `violin.lvinst` | Violin | eine Säge, heller, mit deutlichem Vibrato |

Dazu sieben für **House** (Wunsch Patrik S110) — wie alle nach Rechnung
eingestellt, nicht nach Gehör:

| Datei | Titel | Wie gerechnet | Wofür |
|---|---|---|---|
| `house_piano.lvinst` | House Piano | Sinus mit sieben Obertönen, harter Einsatz, klingt in gut einer halben Sekunde aus | Akkord-Stabs |
| `house_organ.lvinst` | House Organ | Sinus mit Oktave und Quinte, perkussiv | Basslinien, kurze Akkorde |
| `chord_stab.lvinst` | Chord Stab | drei verstimmte Sägen, der Filter schnappt mit dem Anschlag auf und zu | Akkord-Stabs |
| `warm_pad.lvinst` | Warm Pad | drei verstimmte Sägen, sehr weicher Einsatz, langer Ausklang | Flächen |
| `sub_bass.lvinst` | Sub Bass | fast reiner Sinus | der Bass unter allem |
| `acid_bass.lvinst` | Acid Bass | Säge, deren Filter mit jeder Note zugeht — ohne Resonanz, die kann der Filter nicht | Basslinien in Sechzehnteln |
| `pluck.lvinst` | Pluck | Rechteck, kurz und spitz | Arpeggios |

Dazu sechzehn aus **mehreren Schichten** (S111, Fassung 2 der Datei; Wunsch
Patrik: weitere Instrumente, auch ganz ungewöhnliche) — erzeugt mit
`make_examples.py`, nach Rechnung eingestellt, nicht nach Gehör:

| Datei | Titel | Schichten | Wie gerechnet |
|---|---|---|---|
| `bell.lvinst` | Bell | Strike, Partial, Ping | Sinus, der lange ausklingt; darüber Oktave plus Quinte mit Schwebung und ein kurzer Ton zwei Oktaven höher |
| `tine_piano.lvinst` | Tine Piano | Body, Tine | Sinus mit Obertönen, leicht verzerrt; dazu ein kurzer Ton zwei Oktaven höher |
| `brass.lvinst` | Brass | Section, Edge | zwei verstimmte Sägen, deren Filter mit dem Anschlag aufgeht; ein Rechteck setzt 20 ms später ein |
| `synth_flute.lvinst` | Synth Flute | Tone, Air, Chiff | Dreieck mit Vibrato, ein leiser Sinus eine Oktave höher, eine sehr kurze Saite als Anblasgeräusch |
| `super_saw.lvinst` | Super Saw | Wide, Tight, Top | neun Sägen: dreimal drei, verschieden weit verstimmt, eine Gruppe eine Oktave höher |
| `fifth_pad.lvinst` | Fifth Pad | Root, Fifth, Low | Fläche aus Sägen, die Quinte setzt 120 ms später ein, darunter ein Sinus eine Oktave tiefer |
| `overdrive_guitar.lvinst` | Overdrive Guitar | String, Fifth, Octave | drei gezupfte Saiten — Grundton, Quinte, Oktave — durch den Verzerrer: jede Note ist ein Power-Chord |
| `synth_kalimba.lvinst` | Synth Kalimba | Tine, Knock, Ring | kurzer Sinus, eine sehr kurze Saite als Anschlag, ein Schimmer zwei Oktaven höher |
| `synth_marimba.lvinst` | Synth Marimba | Bar, Mallet | Sinus mit dem vierten Teilton, dazu ein Dreieck von 40 ms als Schlägel |

Sieben davon sind **ungewöhnlich**:

| Datei | Titel | Schichten | Was sie tun |
|---|---|---|---|
| `cascade.lvinst` | Cascade | One bis Four | jede Note spielt vier Töne nacheinander: Grundton, Oktave, Oktave plus Quinte, zwei Oktaven — je 90 ms später |
| `siren.lvinst` | Siren | Wail, Shadow | Rechteck, dessen Tonhöhe langsam um einen Halbton auf und ab geht; eine zweite Stimme folgt 150 ms später |
| `alien_choir.lvinst` | Alien Choir | Vowel, Whisper, Throat | Sinus nur mit ungeraden Teiltönen, weit verstimmt, drei verschiedene Vibrati gegeneinander |
| `broken_radio.lvinst` | Broken Radio | Carrier, Static, Hum | Rechteck mit dem schnellsten und tiefsten Vibrato, voll verzerrt; dazu eine verzerrte Saite zwei Oktaven höher |
| `ghost.lvinst` | Ghost | Wail, Breath | setzt in knapp einer Sekunde ein, schwankt langsam und weit, klingt anderthalb Sekunden nach |
| `growl_bass.lvinst` | Growl Bass | Growl, Grit, Sub | verzerrte Säge mit schnellem Vibrato, ein verzerrtes Rechteck darüber, ein Sinus darunter |
| `reverse_swell.lvinst` | Reverse Swell | Swell, Shine | schwillt in 0,8 s an, der Filter geht dabei auf, und bricht mit dem Ende der Note ab — wie rückwärts gespielt |

Neunzehn weitere kamen mit den **Genre-Beispielen** (S111, Wunsch Patrik:
fehlende Instrumente dazu) — erzeugt mit `make_genres.py`, nach Rechnung
eingestellt, nicht nach Gehör:

| Datei | Titel | Schichten | Wie gerechnet |
|---|---|---|---|
| `trance_lead.lvinst` | Trance Lead | Main, Octave, Bite | sechs verstimmte Sägen über zwei Oktaven, dazu ein kurzes verzerrtes Rechteck |
| `trance_pluck.lvinst` | Trance Pluck | Pluck, Shine, Body | Sägen, deren Filter mit dem Anschlag zuschnappt; ein Sinus darunter |
| `rolling_bass.lvinst` | Rolling Bass | Roll, Sub | sehr kurze, leicht verzerrte Säge über einem Sinus |
| `hoover.lvinst` | Hoover | Howl, High, Edge | weit verstimmte, verzerrte Sägen mit Vibrato, eine Oktave darüber, ein Rechteck |
| `clavinet.lvinst` | Clavinet | String, Bark | kurze, verzerrte Saite und ein Rechteck, dessen Filter zuschnappt |
| `slap_bass.lvinst` | Slap Bass | String, Thump, Pop | Saite, Sinus darunter, ein Knall eine Oktave höher |
| `clean_guitar.lvinst` | Clean Guitar | String, Shimmer | zwei Saiten, die zweite eine Oktave höher und 10 ms später |
| `muted_guitar.lvinst` | Muted Guitar | Mute, Thud | stark gedämpfte Saite und ein Dreieck von 50 ms |
| `round_bass.lvinst` | Round Bass | Round, Finger | Sinus mit zwei Obertönen, ein kurzes Dreieck als Anschlag |
| `bass_808.lvinst` | 808 Bass | Boom, Click | verzerrter Sinus, der fast eine Sekunde ausklingt |
| `reese_bass.lvinst` | Reese Bass | Reese, Sub | drei weit verstimmte Sägen mit tiefem Filter über einem Sinus |
| `upright_bass.lvinst` | Upright Bass | String, Wood | Saite und ein Sinus, der mitschwingt |
| `nylon_guitar.lvinst` | Nylon Guitar | String, Warmth | Saite und ein gefiltertes Dreieck |
| `synth_sax.lvinst` | Synth Sax | Reed, Breath | leicht verzerrtes Rechteck und eine Säge, gefiltert, mit spätem Vibrato |
| `synth_vibraphone.lvinst` | Synth Vibraphone | Bar, Strike | Sinus mit dem vierten Teilton, klingt lange aus, leichtes Vibrato |
| `steel_drum.lvinst` | Steel Drum | Pan, Ring, Hit | Sinus mit Oktave und viertem Teilton, eine Schwebung darüber |
| `cowbell.lvinst` | Cowbell | Low, High | zwei kurze Rechtecke im Abstand einer Quinte — Schlagwerk: die Tonhöhe der Note ist die des Schlags |
| `synth_conga.lvinst` | Synth Conga | Skin, Slap | kurzer Sinus und eine sehr kurze Saite — Schlagwerk |
| `clave.lvinst` | Clave | Wood, Tick | Sinus von 45 ms — Schlagwerk |

Ein eigenes Instrument ist eine solche Datei an beliebigem Ort; ein Muster
nennt sie beim Pfad statt beim Namen. `test_LoopInstrument.cpp` liest den
Ordner, rechnet je Instrument einen Ton und prüft Tonhöhe und Länge.

## midi/ — ein Beispiel für den MIDI-Import (S301, Stufe 35e)

`band_demo.mid`: sechzehn Takte für E-Piano, Bass, Saxophon, Streicher und Schlagzeug, 96 BPM mit
Ritardando am Ende. Eine **eigene Komposition**, für LumiViz geschrieben — keine fremde Melodie,
Aufnahme oder Datei, also keine fremden Rechte. Sie trägt, was der Import zeigen soll: Zeiten neben
dem Raster, Sustain, Pitch Bend, Expression, Volume, Pan, Tempowechsel, einen letzten Takt im 2/4 und
Schlagzeug mit einer Triole. Erzeugt ohne Zufall mit

```
python asset/loop/midi/make_band_demo.py
```

Nach Rechnung gesetzt, der Pegel der Stimmen gemessen, **nicht gehört**. `test_LoopMidiWindow.cpp`
liest die Datei und prüft, was daraus im Loop wird (Konzept §4r).

## drums_demo.lvloop

Ein Beispiel mit allen sechs Klängen des Kits, 120 BPM, 16 Takte (32 s):

- Kanal **Drums:** die Muster Grund, Fill, Grund, Break, je vier Takte.
- Kanal **Percussion:** das Muster Claps (Clap und Tom) ab Takt 9, zweimal.

Lautstärke des Loops 0,35: die Summe erreicht damit höchstens 0,84.
`test_LoopCore.cpp` liest die Datei und prüft, dass jeder ihrer Klänge im
Kit liegt; `test_LoopPlayback.cpp` rechnet einen Durchlauf und prüft, dass
die Summe unter 1 bleibt.

## house_demo.lvloop

Ein Beispiel mit den sieben Instrumenten für House, 124 BPM, 24 Takte
(46,5 s), Akkorde Am – Am – F – G:

- Kanal **Drums:** Kick auf jedem Schlag, Clap auf 2 und 4, Hi-Hat dazwischen.
- Kanal **Bass:** House Organ (Takt 1 bis 12), Sub Bass (13 bis 16), Acid
  Bass (17 bis 24).
- Kanal **Keys:** House Piano (Takt 5 bis 12), Chord Stab (13 bis 24).
- Kanal **Pad:** Warm Pad ab Takt 9.
- Kanal **Lead:** Pluck als Arpeggio ab Takt 17.

Lautstärke des Loops 0,3: die Summe erreicht höchstens 0,52
(`test_LoopInstrument.cpp` rechnet einen Durchlauf).

## effects_demo.lvloop

Das Beispiel `house_demo.lvloop` mit **Effekten an fünf Clips** (S113, Stufe
12b) — Fassung 3 der `.lvloop`. Muster, Instrumente und Lautstärken sind
dieselben; zum Vergleich beide nacheinander laden.

| Kanal | Clip | Effekt |
|---|---|---|
| Drums | Beat, Takt 1 bis 20 | keiner |
| Drums | Beat, Takt 21 bis 24 (dieselbe Basis) | Reverb: Size 0,4, Decay 1,2 s, Mix 20 % |
| Bass | Acid, Takt 17 bis 24 | Distortion: Drive 0,5, Tone 0,6, Mix 70 % |
| Keys | Piano stabs, Takt 5 bis 12 | Echo: punktierte Achtel, Feedback 0,45, Mix 30 % |
| Keys | Stabs, Takt 13 bis 24 | Reverb: Size 0,7, Decay 2,5 s, Mix 30 % |
| Lead | Arp, Takt 17 bis 24 | Echo: Achtel, Feedback 0,5, Mix 30 %; Reverb: Decay 1,8 s, Mix 20 % |

Von Hand aus `house_demo.lvloop` abgeleitet, nicht aus einem der
Erzeuger-Skripte. Die Werte sind **nach Rechnung gesetzt, nicht gehört**. Die
Summe erreicht höchstens 0,52 (`test_LoopInstrument.cpp` rechnet einen
Durchlauf durch den Klangerzeuger; die ersten vier Takte sind auf den Wert
gleich wie ohne Effekte). `LUMIVIZ_INSTRUMENT_WAV=<Folder>` legt
`effects_demo.wav` ab.

## Fünf Beispiele mit den Instrumenten aus Schichten (S111)

Erzeugt mit `make_examples.py` (Python 3, ohne weitere Pakete); je 16 Takte.
`test_LoopInstrument.cpp` lädt jede Datei, rechnet einen Durchlauf, prüft,
dass die Summe unter 1 bleibt, und dass jedes der sechzehn Instrumente in
einem der Beispiele vorkommt. Mit `LUMIVIZ_INSTRUMENT_WAV=<Folder>` legt der
Fall je Beispiel eine Hörprobe ab.

| Datei | Titel | BPM | Was spielt |
|---|---|---|---|
| `bells_demo.lvloop` | Bell garden | 92 | Fifth Pad, Kalimba, Marimba, Bell, Sub Bass, leichtes Schlagzeug; C – Am – F – G |
| `synthwave_demo.lvloop` | Night drive | 108 | Super Saw, Bass, Tine Piano, Brass, Schlagzeug; Am – F – C – G |
| `rock_demo.lvloop` | Garage | 132 | Overdrive Guitar, Growl Bass, Organ, Lead, Schlagzeug; E – G – A – E |
| `strange_demo.lvloop` | Strange machines | 100 | Broken Radio, Alien Choir, Cascade, Siren, Growl Bass, Schlagzeug mit Swing; d-Moll |
| `ambient_demo.lvloop` | Slow tide | 72 | ohne Schlagzeug: Fifth Pad, Reverse Swell, Ghost, Synth Flute, Bell, Cascade; Dm – B – F – C |

Gerechnet erreicht die Summe 0,49 / 0,44 / 0,50 / 0,41 / 0,36.

```
python asset/loop/make_examples.py
```

Maßgebend sind die Dateien im Repo, nicht ein neuer Lauf des Skripts: wer ein
Instrument im Creator nachstellt und speichert, ändert die Datei.

## genres/ — neunzehn Beispiele nach Genre (S111)

Wunsch Patrik: Loops für Trance, Funk, Reggaeton, Reggae und viele mehr.
Erzeugt mit `make_genres.py`. Rhythmus, Tonart und Besetzung folgen dem, was
das Genre üblicherweise ausmacht — **gerechnet, nicht gehört**: ob es so
klingt, muss ein Mensch hören. Das Kit hat nur sechs Klänge; Cowbell, Congas
und Clave sind deshalb Instrumente.

| Datei | Titel | Genre | BPM | Was spielt |
|---|---|---|---|---|
| `trance_uplifting.lvloop` | Sunrise | Trance | 138 | 32 Takte mit Breakdown und Wirbel: Rolling Bass auf den Offbeats, Trance Pluck in Sechzehnteln, gegatete Super-Saw-Akkorde, Warm Pad, Trance Lead |
| `trance_acid.lvloop` | Acid line | Acid Trance | 140 | Acid Bass in Sechzehnteln, Rolling Bass, Hoover, Siren als Steigerung |
| `trance_psy.lvloop` | Full on | Psytrance | 145 | Bass auf den drei Sechzehnteln nach jeder Kick, phrygische Linie, Broken Radio, Alien Choir, Cascade |
| `funk.lvloop` | Pocket | Funk | 104 | Slap Bass, Clavinet, Muted Guitar, Bläser-Einwürfe; leichter Swing |
| `disco.lvloop` | Mirror ball | Disco | 120 | Oktav-Bass, Clean Guitar, Tine Piano, Strings, Bläser-Melodie |
| `reggae.lvloop` | One drop | Reggae | 76 | Kick und Rim nur auf der Drei, Round Bass, Gitarre auf Zwei und Vier, Orgel dazwischen, Bläser, eine Dub-Sirene |
| `ska.lvloop` | Rude step | Ska | 152 | Gitarre und Piano auf jedem Offbeat, laufender Kontrabass, Bläser, Sax |
| `reggaeton.lvloop` | Dembow | Reggaeton | 94 | der Dembow-Rhythmus, 808 Bass, Nylon Guitar, Steel Drum, Warm Pad, Cowbell |
| `hiphop.lvloop` | Boom bap | Hip-Hop | 90 | Kontrabass, Tine Piano mit Septakkorden, Vibraphone; starker Swing |
| `trap.lvloop` | Half time | Trap | 140 | Snare nur auf der Drei, Hi-Hat-Wirbel, 808 Bass, Bell, Kalimba, Ghost |
| `dnb.lvloop` | Roller | Drum and Bass | 174 | Breakbeat, Reese Bass, Warm Pad, Tine Piano, Vibraphone |
| `techno.lvloop` | Warehouse | Techno | 130 | Rolling Bass, Chord Stab, Broken Radio, Hoover, Toms |
| `bossa.lvloop` | Praia | Bossa Nova | 132 | Clave über zwei Takte, Kontrabass, Nylon Guitar, Synth Flute |
| `blues.lvloop` | Twelve bars | Blues | 96 | zwölf Takte in A im Dreier-Raster (drei Schritte je Schlag): Boogie auf Bass und Gitarre, Orgel, Sax |
| `waltz.lvloop` | Three steps | Jazz Waltz | 138 | drei Schläge je Takt: Kontrabass auf der Eins, Nylon Guitar auf Zwei und Drei, Vibraphone, Synth Flute |
| `lofi.lvloop` | Rainy window | Lo-Fi | 78 | Tine Piano mit Septakkorden, Round Bass, Vibraphone, Kalimba; Swing |
| `synthpop.lvloop` | Neon heart | Synth-Pop | 118 | Bass in Achteln, Super Saw, Pluck-Arpeggio, Lead, Bläser-Motiv |
| `afrobeat.lvloop` | Lagos night | Afrobeat | 108 | Cowbell und Congas als Instrumente, Round Bass, Clean Guitar, Orgel, Bläser |
| `metal.lvloop` | Iron road | Metal | 160 | Doppel-Kick in Sechzehnteln, Overdrive Guitar, Growl Bass, Strings, Solo in harmonisch Moll |

Je 16 Takte, außer Sunrise (32) und dem Blues (12). `test_LoopInstrument.cpp`
lädt jede `.lvloop` des Ordners, rechnet einen Durchlauf und prüft, dass die
Summe zwischen 0,3 und 0,9 bleibt (gerechnet: 0,35 bis 0,58); mit
`LUMIVIZ_INSTRUMENT_WAV=<Folder>` legt der Fall je Beispiel eine Hörprobe
unter `<Folder>/genres` ab.

```
python asset/loop/make_genres.py
```

## instrument_demo.lvloop

Ein Beispiel mit Instrument-Mustern (Konzept §4f, seit S110), 100 BPM,
16 Takte (38,4 s), Akkorde Am – F – C – G:

- Kanal **Chords:** Strings, über alle 16 Takte.
- Kanal **Drums** und Kanal **Bass:** ab Takt 5.
- Kanal **Lead:** nacheinander Piano (Melody), Guitar (Pluck), Violin (Solo),
  je vier Takte ab Takt 5.

Die Töne sind gerechnet (`loop/Instrument.hpp`), in der Datei stehen nur die
Noten. `test_LoopInstrument.cpp` lädt die Datei, rechnet einen Durchlauf und
prüft, dass die Summe unter 1 bleibt; mit `LUMIVIZ_INSTRUMENT_WAV=<Folder>`
legt der Fall Hörproben ab — das Beispiel und je Instrument eine Tonleiter
mit Akkord.

## kits/ — die mitgelieferten Kits (S123, Stufe 21a)

Zehn Dateien `.lvkit` (Konzept §4l, Entscheide K1 a bis K9 a): Classic, 808,
909 House, Electro, Hand drums, Beatbox, Lo-fi, Reggae, Reggaeton, Strange.
Der Dateiname ist der Name im Loop: `909_house.lvkit` ist das Kit
`909_house`. Je Rolle ein Klang (`kit:`, `lib:` oder ein Instrument `drum_*`
auf C2) mit Volume und Pan; was in welchem Kit steckt, steht im Konzept §4l.
Erzeugt mit `kits/make_kits.py`; **Volume ist gemessen** — der Pegel jedes
Klangs steht im Skript (`LEVELS_DB`), gemessen mit `LUMIVIZ_KIT_PEGEL=1` in
`test_LoopKits.cpp`. Wer einen Klang tauscht, misst neu. Die Rock-Kits und
Jazz Brushes kommen in Stufe 21d.

## S123: mitgelieferte Samples, Instrumente aus Formen und Samples, neue Drums, neun Loops

Wunsch Patrik S123: mehr Vorlagen für Shape, Samples, Kits und Loops.
Entscheide 1 a (mitgelieferte Samples unter `samples/`, im Loop `lib:<name>`),
2 a (nur CC0, CC BY oder gemeinfrei, mit Nennung) und 3 a (Kits als eigene
Einheit — die Kits selbst kommen nach der Skizze).

### samples/

**Achtunddreißig Aufnahmen** aus der OLPC-Sammlung (One Laptop per Child,
archive.org, **CC BY 3.0**): Stimmen (Frauen: ha, hum, uh, aah, oo, ah,
gliss; Männer: aah, oo, la, hey), Beatbox (kick, snare, zwei Hi-Hats),
Drum-Maschinen und Schlagwerk (909, 808, 707, Tambourine, Djembe, Conga,
Darbuka, Kick, Snap, Rim) und Instrumente mit Ton (Harfe, Koto, Shakuhachi,
Hackbrett, Daumenklavier, Altsaxophon, Altflöte). Der Dateiname ist der Name
im Loop: `harp.wav` ist `lib:harp`. Mono, 16 Bit, 44100 Hz, Stille an den
Rändern weg, Spitze 0,89.

- **`samples/CREDITS.md`** nennt je Datei Urheber, Eintrag und Datei im ZIP —
  sie geht mit neben die Exe (`asset/Asset.cmake`), die Lizenz verlangt es.
  `THIRD_PARTY_NOTICES.md` führt die Samples.
- **`samples/make_samples.py <Folder der Originale> <Clave_son_2-3.wav>`**
  schreibt alle neu und gibt die gemessene Tonhöhe aus. Die Originale liegen
  **nicht** im Repo (seit S155 auf der Wechselplatte unter `E:\samples\OLPC` und
  `E:\samples\CommonsClave`, vorher `…\Visuals_Project\cmake\…`); ihre Adressen
  stehen im Skript.
- **S128 (Entscheid Patrik C1 a):** dazu `cowbell` und `cowbell_tip` aus
  TamTam Drum Kits (OLPC, CC BY 3.0) und `clave` — ein Schlag aus *Clave son
  2-3* der ESMUC auf Wikimedia Commons (**CC0**; in OLPC gibt es keine Clave,
  gesucht in allen 78 Einträgen). Achtundsiebzig Samples insgesamt.
- **Gemessen, nicht gehört:** `voice_male_aah` und `voice_male_oo` gleiten in
  1,5 s um rund fünfzehn Halbtöne nach unten, `voice_male_la` schwankt um
  ±0,7 — für gehaltene Töne taugen sie nicht, es gibt deshalb keinen
  Männerchor. Harfe und Hackbrett lassen Saiten mitklingen; ihre Tonhöhe steht
  im Dateinamen und ist am Spektrum bestätigt.

### Instrumente

| Skript | Was | Fassung |
|---|---|---|
| `make_shapes.py` | elf aus Formen (`shape_*`): Heart Pad, Rings Choir, Infinity Drone, Gear Bass, Moon Bass, Star Lead, Bolt Pluck, Flower Flute, Smiley Keys, Atom Bell, Cat | 9 |
| `make_sample_instruments.py` | dreizehn aus Samples: Female Choir, Hum Pad, Vocal Lead, Vocal Chop, Harp, Koto, Dulcimer, Thumb Piano, Sampled Shakuhachi, Sampled Alto Sax, Sampled Alto Flute, Angel Harp, Wind Voices — und fünf geschichtete Drums (Punch Kick, Fat Snare, Clap Stack, Hat Shake, Beatbox Kick) | 8 |
| `make_drums.py` | sechs weitere gerechnete Drums: 808 Kick, Low Tom, High Tom, Shaker, Ride, Crash | 6 und 7 |

Neunzig mitgelieferte Instrumente. Grundton und Fine tune der Samples sind
gemessen; die Schleifen gehaltener Klänge liegen auf aufsteigenden
Nulldurchgängen. Wo eine Stimme in den Ton schleift (Hum 300 ms, Ha 250 ms
Atem, Shakuhachi überbläst die ersten 150 ms), beginnt sie später (Sample
start). Smiley Keys und Atom Bell spielen je Kontur eine Schicht, mit Pan;
Rings Choir und Infinity Drone spielen Stereo XY — sie sind die ersten
mitgelieferten Instrumente, die nicht auf beiden Seiten gleich klingen.

### genres/ — neun Loops (`make_showcase.py`)

| Datei | Genre | BPM | Was zeigt er |
|---|---|---|---|
| `vocal_house.lvloop` | House | 124 | Vocal Chop, Female Choir, Vocal Lead über 909, 808 und 707 aus `samples/` |
| `angel_steps.lvloop` | Chillout | 90 | Angel Harp, Hum Pad, Kick, Rim, Snap, Shaker |
| `beatbox_groove.lvloop` | Hip-Hop | 92 | Beatbox-Samples, Beatbox Kick, „hey", Moon Bass, Smiley Keys |
| `desert_caravan.lvloop` | World | 100 | Darbuka, Djembe, Tambourine; Hackbrett, Koto, Sampled Shakuhachi in D-Hijaz |
| `zen_garden.lvloop` | Ambient | 70 | Koto, Wind Voices, Thumb Piano, Sampled Shakuhachi |
| `flute_tropics.lvloop` | Afrobeat | 108 | Djembe, Conga, Shaker; Thumb Piano, Sampled Alto Flute, Steel Drum |
| `sax_after_dark.lvloop` | Jazz | 84 | Sampled Alto Sax, Harp, Upright Bass, Ride, Rim |
| `shape_synthwave.lvloop` | Synthwave | 110 | Gear Bass, Heart Pad, Bolt Pluck, Star Lead; 808 Kick, Fat Snare, Crash |
| `geometry.lvloop` | Electronica | 122 | Atom Bell, Smiley Keys, Rings Choir, Infinity Drone, Cat; Punch Kick, Clap Stack, Ride, Toms |

Drum-Spuren nennen ein Sample (`lib:`), einen Klang des Kits oder ein
Instrument der Art Drums (Note C2). Nach Rechnung gesetzt, nicht gehört.
Hörproben: `LUMIVIZ_LOOP_WAV=<datei.lvloop oder Folder>` mit
`LUMIVIZ_LOOP_WAV_TARGET=<Folder>` (`test_LoopValues.cpp`).

## S124, Stufe 21d: akustische Drums, Besen, vier Kits, Brush Swing

### samples/noises/ — die Mechanik eines Flügels aus Salamander (CC BY 3.0)

`samples/make_noises.py <Folder von SalamanderGrandPianoV3_48khz24bit>` schreibt 92 Geräusche: das Loslassen jeder Taste
(`grand_rel_021` … `108`), Treten und Loslassen des Sustain-Pedals (je zwei). Im Programm heißen sie `noise:<name>`, stehen
in keiner Auswahl und klingen an Instrumenten mit `"noises": "grand"` im Block `keyboard`. Die Originale liegen **nicht** im
Repo (`docs/archiv/Index_samples.md`). Nennung in `samples/CREDITS.md`, Abschnitt *Salamander Grand Piano*.

### samples/ — siebenunddreißig Anschläge aus DrumGizmo (CC BY 4.0)

`samples/make_drumgizmo.py <ordner>` in drei Schritten: `directory` liest das
Inhaltsverzeichnis der beiden ZIPs (DRSKit 2.1, 2,80 GB; CrocellKit 1.1,
5,65 GB) über Teil-Abrufe, dazu die XMLs der Instrumente; `fetch_job` lädt nur die
gewählten Anschläge (`SELECTION`, 310,5 MB, Entscheide D1 a, D1b, D4 a); `write`
mischt sie zu Stereo (D2 a) und lässt sie ganz — nur die Stille vorn fällt weg (D6 a). Die Originale liegen
nicht im Repo (S124: `…\Visuals_Project\cmake\DrumGizmo`, seit S155
`E:\samples\DrumGizmo`). Nennung in
`samples/CREDITS.md`, Abschnitt *Acoustic drums — DrumGizmo*.

| Präfix | Kit | Was |
|---|---|---|
| `drs_*` (22) | DRSKit | Kick leise/mittel/voll, Snare mittel/voll, Rim, Hat mittel/voll/Fuß, offene Hat mittel/voll, Toms 1–3 mittel/voll, Ride leise/mittel, Crash links mittel/voll, Crash rechts mit dem Schaft voll |
| `crocell_*` (15) | CrocellKit | Kick links/rechts (Doppelpedal), Snare, Hat, offene Hat, Toms 1–4, Ride, Crash 1–3, China, Splash — alle voll |

### Instrumente

Drei gerechnete Besen (`make_drums.py`): `drum_brush_tap`, `drum_brush_slap`,
`drum_brush_sweep` — Rauschen durch Filter, nach Rechnung, nicht gehört.

### kits/ — vier Kits mehr (vierzehn)

Rock'n'Roll und Hardrock aus dem DRSKit (mittel bzw. voll), Heavy Metal aus dem
CrocellKit, Jazz Brushes mit den Besen und leisem DRSKit. Volume gemessen wie
in S123 (`make_kits.py`, `LEVELS_DB`); Hats und Becken der Stereo-Samples auf
Pan 0 — sie tragen ihr Bild aus den Overheads.

### genres/brush_swing.lvloop

Jazz, 132 BPM, Swing in Triolen (zwölf Schritte je Takt), Kit `jazz_brushes`
mit Rollen an den Spuren; Upright Bass als Walking Bass über Dm7 G7 Cmaj7 A7.

## S157, Stufe 31d-8: der Flügel spielbar

### instruments/grand_piano.lvinst

Die Hammer-Saite (modal, Stufe 31) als mitgeliefertes Instrument, Titel *Grand
Piano*, Art `keys`, Fassung 19: eine Schicht „Hammer string“ mit allen Kurven
der Vorgabe aus `buildGrandPiano()` (`InstrumentModels/hammer/HammerString.cpp`), dem Boden
`lib:steinway_d` und der Tastatur der Vorgabe (A0–C8, `undampedFrom` 89,
Pedale Una corda, Sostenuto, Sustain). **Geschrieben vom Programm, nicht von
Hand und nicht von einem Skript:** aus dem Projekt-Root
`LUMIVIZ_GRAND_PIANO_WRITE=1 LumiViz.UnitTests --test-case="*31d-8 grand_piano*"`,
danach `python asset/loop/instrument_catalog.py` (Art, Genres, Beschreibung,
Pegel). Der Fall ohne die Variable ist der Wächter: weicht die Datei von der
Vorgabe ab, meldet er „veraltet“ — nach jeder neuen Vorgabe neu schreiben.
Pegel gemessen wie die anderen (`instrument_levels.py`, Level 4,1788, rund
+12,4 dB). Gerechnet und an *Salamander* (Yamaha C5, CC BY 3.0) gemessen,
nichts davon mitgeliefert: an fremden Rechten hängt nur die Messung.

### modelled_instruments/grand_piano_demo.lvloop (bis S181 im Ordner `loop/`)

Klassik, 72 BPM, acht Takte, selbst gesetzt: linke Hand gebrochene Akkorde
(C, Am, F, G, C, Am, G, zum Schluss C gehalten), rechte Hand eine Melodie aus
Vierteln und Halben — beide Hände in **einem** Muster *Piano*, ein Kanal, Pan 0
(ein Flügel hat ein Pedal für alle Saiten, HD1 a). Erzeugt mit
`make_grand_piano_loops.py`, danach `instrument_levels.py --loops`. Kein Pedal
(Mitschwingen kommt mit 31e).

### modelled_instruments/half_pedal_demo.lvloop (S306)

Das halbe Pedal am Flügel (HP7-2 a, HP7-3 a), 60 BPM, zehn Takte: fünfmal G3, dann fünfmal
der Dreiklang C3 G3 E4, je eine Sekunde gehalten, mit *Sustain* 0, 0,25, 0,5, 0,75 und 1.
Erzeugt mit `make_grand_piano_loops.py` (Fassung 14).

## S158, Stufe 31d-9: Nocturne Op. 9 Nr. 2

### modelled_instruments/full/nocturne_demo.lvloop (bis S181 im Ordner `loop/`)

Frédéric Chopin, Nocturne Es-Dur Op. 9 Nr. 2, ganz: Auftakt und 34 Takte, 12/8,
♪ = 132 (die Metronomangabe der Ausgabe), 3:38. Von Hand übertragen aus der
**Gesamtausgabe Breitkopf & Härtel 1880** (Bargiel, *Friedrich Chopin's Werke*
Band IV, Plate C. IV. 2; IMSLP #113996), Takt für Takt, jede unsichere Stelle
gegen die **Erstausgabe Kistner 1833** (Plate 995; IMSLP #86550) geprüft. Beide
gemeinfrei; Nennung in `CREDITS.md`. Die Daten stehen in `nocturne_op9_2.py`
(je Takt mit `unsicher` und `anm`), `make_grand_piano_loops.py` schreibt daraus den
Loop (Fassung 14). Ein Muster *Piano* mit beiden Händen, Stimmen *Right hand*
und *Left hand* nach dem System der Partitur (N5 a), ein Kanal, Pan 0.

**Taktzahlen.** Der Loop beginnt mit dem Auftakt: alle Noten liegen ein Achtel
früher als in der Partitur, die Taktstriche des Loops ein Achtel vor denen der
Partitur (N7 a) — Loop-Takt *n* enthält Partiturtakt *n*. Ab der Kadenz weichen
sie ab (N8 a): Partiturtakt 32 = Loop-Takte 32–36, 33 = 37, 34 = 38–39, Takt 40
klingt aus.

**Stärke (N2 a, DY1 a, DY2 a).** Die Zeichen der Ausgabe nach einer festen Tafel
in dB der Anschlagstufe (Stufe 0 = 5 m/s Hammer): ppp −21, pp −18, p −14, mp −11,
mf −8, f −4, ff 0; ein Akzent 4 dB über der Umgebung; *sfp* f auf dem Schlag,
danach p. Vor dem ersten Zeichen p (*espress. dolce*). Gabeln und *cresc.* führen
gleichmäßig zum nächsten Zeichen, höchstens bis zum Ende ihres Takts; steht dort
ein Buchstabe, zu seiner Stufe, sonst um 4 dB hin. Was kein Buchstabe ist (*con
forza*, Takt 30), ändert die Stufe nicht. Die Tafel spannt 21 dB (S160, DY2 a):
gemessene Hammergeschwindigkeiten gespielter Töne reichen von 0,37 bis 4,07 m/s
(Goebl, Bresin & Galembo 2004, *Once again: The perception of piano touch and
tone*, ISMA 2004 Nara, §2.2; OFAI TR-2004-02, S. 2), also 21 dB; die Tafel setzt
ppp 0,45 m/s … ff 5 m/s. Die alte Tafel (S157: ppp −30 … ff 0) gab am Ausgang
26–41 dB, weil das Modell spreizt (Stulov-Hammer): 0,9–1,4 dB je dB Stufe, im
Bass 1,0, im Diskant 1,3–1,4 (gemessen S160 an A0 … A7, Stufen −30 … 0).

**Pedal (N3 a).** Sustain genau nach *Ped.* und ✱ der Gesamtausgabe; wo sie nichts
zeigt (Takte 14–24, Teile von 30), kein Pedal. Die Kadenz liegt ganz im Pedal, der
Schluss ab Takt 33 bis nach der Fermate.

**Tempo (N4 a).** Fest ♪ = 132. Die Stellen für die Tempo-Spur (TP1 a): *poco
ritard.* 10, *Tempo I* 11, 13, 21, 33, *poco rallent.* 12, 20, *poco rubato* 26,
*sempre pp* und *dolcissimo* 27, *con forza* und *stretto* 30, *senza Tempo* und
*rallent. smorz.* in der Kadenz (32), Fermaten in 32 (zweimal) und 34.

**Verzierungen (N6 a, VZ1 a, VZ2 a).** Es gilt der Notentext der Gesamtausgabe,
Varianten aus Schülerexemplaren nicht. Triller ohne Vorschlag beginnen auf der
oberen Nebennote, auf dem Schlag; Triller mit Vorschlag (Takte 7, 15, 23: e♮²)
mit dem Vorschlag auf dem Schlag. Vorschläge auf dem Schlag, zulasten der
Hauptnote. Pralltriller (*w*, auch *tr* auf einem Sechzehntel): Hauptnote –
obere Nebennote – Hauptnote auf dem Schlag. Fiorituren und unregelmäßige Gruppen
(Takt 16: 13 in 12; Takt 29: 8 in 6) gleichmäßig über die Zeit ihrer
Melodienote, die linke Hand im Takt. Quelle: Mikuli 1879 (Chopins Unterricht),
für die Stellen dieser Nocturne übereinstimmend die Wydanie Narodowe. Der
Doppelschlag (Takte 2, 27) nach der Lage des Zeichens: obere Nebennote –
Hauptnote – untere Nebennote – Hauptnote auf dem Schlag — **nach allgemeinem
Brauch, für Chopin nicht belegt.** Die Kadenz (Takt 32, *senza Tempo*) bekommt so
viele ganze Takte, wie ihre notierten Werte im Tempo brauchen (216 Schritte, also
5 Takte); alles ist gleichmäßig darauf gestreckt, die Fermate zählt doppelt.

**Abweichungen der Erstausgabe** (die Gesamtausgabe gilt): Takt 13 verziert
Kistner anders; Takt 20, linke Hand Schlag 2: Kistner F3 E♭4 (wie Takt 12), die
Gesamtausgabe F3 C4; Takt 22, drittes Achtel von Schlag 3 anders gesetzt;
Takt 24 Schlag 1–2 anders balkt (gleiche Töne); Takt 26 ein Doppelschlag vor
E♭6; Takt 30 ein *tr* in Schlag 1. Unsicher Gelesenes steht je Takt in
`nocturne_op9_2.py` unter `unsicher`.

**Nicht umgesetzt:** Legato und Bögen, Staccato (das Modell kennt keine
Artikulation am Flügel), die Tempo-Angaben (bis zur Tempo-Spur).

Pegel: der Fader des Kanals hebt um `NOCTURNE_GAIN_DB` (9.5); `instrument_levels.py
--loops` lässt Fassung 14 unberührt.

## S259, Teilplan GS-5: Impromptu op. 86 auf der Harfe

### modelled_instruments/full/impromptu_op86_demo.lvloop

Gabriel Fauré, *Impromptu* op. 86 für Harfe, ganz: 207 Takte (3/4, ab Takt 186 4/4), 3755
Noten (3753 nach dem Richten), auf `concert_harp`. Übertragen aus **Durand & Fils 1904**
(Plate D. & F. 6428; Scan Internet Archive `impromptupourlah01faur`), gemeinfrei; Nennung in
`CREDITS.md`. Gelesen mit Audiveris 5.11.0 (`musicxml_bars.py`), Takt für Takt am Scan
berichtigt und mit `check_image_bars.py` gegen das Notenbild geprüft (GS11 a); unsicher Gelesenes
steht je Takt in `faure_impromptu_op86.py` unter `anm`. Geschrieben von
`make_whole_pieces.py` mit dem Schreiber `whole_piece.py`:

    python asset/loop/make_ganze_stuecke.py

Ein Muster *Harp* mit beiden Händen, Stimmen *Right hand* und *Left hand* nach dem System der
Partitur, ein Kanal, Pan 0. **12 Schläge je Loop-Takt** (vier 3/4-Takte, 54 Loop-Takte), weil
ein Muster höchstens 64 Takte hat (`kBarsMax`); die 4/4-Takte ab 186 tragen 16 Schritte.

**Pedale (GS12 a, GS12-1 a).** Sieben Schalter-Spuren `pedalC` … `pedalB`: am Anfang Des-Dur,
die 78 gedruckten Wechsel der Ausgabe und 111 ergänzte (in 74 Takten), die sie nicht druckt,
die aber die Noten verlangen — in den Daten unter `ADDED` mit Vermerk. Der Schreiber prüft,
dass jede Note unter der Spur spielbar ist.

**Klingdauer (GS14 a).** Die Ausgabe trägt kein Dämpfzeichen (GS-5-6): jede Note trägt *Let
ring* und klingt, bis dieselbe Saite wieder gezupft wird oder ihr Pedal wechselt.

**Flageoletts (GS13 a).** Geschrieben eine Oktave unter dem Klang, im Loop klingend notiert
mit *Harmonic*.

**Stärke (GS18-1 a, GS18-2 a).** Mit der Tafel der Harfe: die Tafel des Flügels nach DY2 a,
zwischen mf und f um die an der VCSL-Konzertharfe gemessene Lautheit berichtigt (höchste
Momentan-Lautheit f gegen mf, Median über 18 Paare 6,2 LU) — ppp −24,2, pp −21,2, p −17,2,
mp −14,2, mf −10,2, f −4, ff 0 dB der Anschlagstufe; pp–ff 21,2 dB unter der Obergrenze 34 dB
(Spielgrenzen nach Weinzierl u. a. 2018, Bericht 47 der Werkbank). Gabeln über mehrere Takte
als *cresc.* je Takt.

**Tempo (GS17 a, wie N4 a).** Fest ♩ = 76. Die Stellen für die Tempo-Spur (TP1 a): *Poco rit.*
23 (Schlag 3), *a Tempo* 25, 34, 64, 111, 156, 174, *Meno mosso, a piacere* 38, *espressivo* 71,
*Allegro con moto* 95, *Poco rall.* 124 mit *a Tempo* 125 (ab Schlag 2), *rall.* 154,
*Molto slargando* 186; Fermaten in 33 und 49 (Schlag 2, *a Tempo* ab Schlag 3), 44 (Schlag 3),
63 (Achtelpause), 87 und 91 (Schlusston des Laufs), 94.

**Nicht umgesetzt:** die Tempoangaben (bis zur Tempo-Spur), Bögen, *espressivo*.

Pegel nach LV1 a: Lautstärke `FAURE_VOLUME` 0,44 (Spitze −1,17 dBFS über zwei
Durchläufe), Fader 0 dB, Begrenzer an, aber ohne Arbeit. `loop_volume.py` lässt `full/`
aus.

### modelled_instruments/full/touchiat_remel_maia_demo.lvloop

*Touchiat Remel Maïa* (Ouverture der Nouba im Modus Raml al-Māya), Yafil / Rouanet, *Répertoire
de musique arabe et maure* Nr. 23 (Algier, ohne Jahr), gemeinfrei; Nennung in `CREDITS.md`. Auf
`oud`: die rechte Hand (GS7-2 a) eine Oktave tiefer (geschrieben E4–D6, gespielt E3–D5; die Oud
reicht seit GS7-3-1 a bis E5), der Bass entfällt; 165 Takte 4/8, mit den Wiederholungen nach
`SEQUENCE` 221 Takte, 1491 Töne. Gelesen am Scan, gegen die Köpfe der Erkennung (Audiveris 5.11.0,
aus der `.omr`) abgeglichen; Lesungen nach der Taktsumme stehen je Takt unter `anm` in
`touchiat_remel_maia.py`. Geschrieben von `make_whole_pieces.py`. **8 Schläge je Loop-Takt**
(vier 4/8-Takte, 57 Loop-Takte); der freie Schlusstakt (*rall. e senza tempo*, 25 Achtel) trägt
50 Schritte.

**Trommel (GS5 a, GS5-1 a).** Der „Rythme d'accompagnement“ der Ausgabe in jedem Takt mit Maß:
tief (Doum, Conga in der Mitte) auf dem 1., 3. und 4. Achtel, hoch (Tek, Bongo am Rand) auf dem
2. und 6. Sechzehntel — nach Gehör gewählt aus fünf Proben (S260).

**Stärke (GS7-4 a, GS7-4-1 a).** Tafel der Oud nach der Iowa-Gitarre (höchste
Momentan-Lautheit ff−mf 5,2, mf−pp 9,1 LU), geweitet um 1 / 0,736, weil das Modell der Oud je
dB Stufe 0,74 LU gibt: ppp −22,8, pp −19,2, p −14,3, mp −10,6, mf −7,1, f −3,5, ff 0 dB;
Akzent und Gabel 5,4 dB. Vorschläge auf dem Schlag zulasten der Hauptnote (sinngemäß VZ1 a).

**Tempo.** Fest ♪ = 160 (♩ = 80) nach der Ausgabe. Für die Tempo-Spur (TP1 a): *più vivo* ab
Takt 157, *rall. e senza tempo* im Schlusstakt.

**Nicht umgesetzt:** die Tempoangaben (bis zur Tempo-Spur), die Risha (die Oud zupft mit dem
Finger), Bögen.

Pegel nach LV1 a: Lautstärke `TOUCHIA_VOLUME` 0,41 (bei 0,5 Spitze 1,064, also −1,18 dBFS),
Fader 0 dB, Begrenzer an.

### modelled_instruments/full/nihavend_pesrev_demo.lvloop

Tanburi Büyük Osmân Bey, *Nihâvend Peşrev*, Usûl Devr-i kebîr, nach der Transkription von Semih Pelen im Corpus Musicae
Ottomanicae (CMO1-I/11.54) — **unter CC BY-SA 4.0 wie die Vorlage** (GS8 a); Nennung in `CREDITS.md` und
`THIRD_PARTY_NOTICES.md`. Auf `oud`, eine Oktave tiefer als geschrieben (die Ausgabe notiert eine Oktave über dem
Klang). Gelesen aus den Zeichen der Notenschrift im PDF (Tonhöhen exakt aus der Lage), die Dauern am Seitenbild
(S263); 68 Takte in eigener Zählung, mit den Wiederholungen nach `SEQUENCE` (vier Hâne zu drei Umläufen und dem Teslîm,
je wiederholt mit erstem und zweitem Schluss) 128 Partiturtakte, 1118 Töne. Daten `nihavend_pesrev.py`, geschrieben von
`make_whole_pieces.py`. **Ein Loop-Takt = ein Umlauf des Usûl:** 14 Halbe, 8 Sechzehntel je Halbe, 32 Loop-Takte.

**Vorzeichen (GS7 a).** Die Zeichen der Ausgabe für Kommas werden gleichstufig gelesen (Kreuz mit einem oder zwei
Strichen ♯, Be ♭, Be mit Schrägstrich vor B = B, Segâh, einzig in Takt 44); ein Zeichen gilt bis zum Taktende.

**Trommel (PS2 a, PS2-1 a).** Der Usûl nach der Zeile der Ausgabe (`USUL`) in jedem Umlauf: Düm auf der Conga (Mitte),
Tek auf dem Bongo (Rand) — nach Gehör gewählt aus fünf Proben (S263 / S264), wie die Touchia.

**Stärke.** Tafel der Oud wie die Touchia (GS7-4-1 a), Vorgabe f; die Ausgabe hat keine Dynamik.

**Tempo (PS1-1 a).** Fest ♩ = 80 (𝅗𝅥 = 40, Umlauf 21 s): die Metronomzahl, die Rauf Yekta 1922 (Lavignac,
*Encyclopédie* I/5, S. 3049) für einen Peşrev im Devr-i kebîr in derselben Notierung (14/2) druckt; für dieses Stück
selbst ist keine Zahl gefunden (Bericht 51 der Werkbank). Die Usûl-Zeile Yektas deckt sich in den Grundschlägen mit
der der Ausgabe.

**Nicht umgesetzt:** die Kommas der Vorzeichen (gleichstufig), die Risha, Verzierungen über die Ausgabe hinaus.

Pegel nach LV1 a: Lautstärke `PESREV_VOLUME` 0,5069 (bei 0,5 Spitze −1,170 dBFS), Fader 0 dB, Begrenzer an.

### modelled_instruments/full/maple_leaf_rag_demo.lvloop, entertainer_demo.lvloop

Scott Joplin, *Maple Leaf Rag* (1899) und *The Entertainer* (1902), gemeinfrei; Nennung in `CREDITS.md`. Auf
`honky_tonk_piano` (GS1 a / b), rechte und linke Hand als zwei Stimmen. Tonhöhen und Dauern aus den MIDIs der
Mutopia-Sätze (`midi_bars.py`), Takt für Takt gegen die Erstausgaben (Stark 1899 / 1902, IMSLP #270188 / #02607)
geprüft: es weichen nur Schreibweisen ab (Befund GS-3 im Spielweisen-Konzept). Daten `maple_leaf_rag.py`
(145 Takte mit Achtel-Auftakt, 2566 Töne) und `the_entertainer.py` (152 Takte ohne Auftakt, 2621 Töne),
Wiederholungen ausgeschrieben; geschrieben von `make_whole_pieces.py` (`rag_demo`). **8 Schläge je Loop-Takt**
(vier 2/4-Takte, 36 und 38 Loop-Takte).

**Dynamik.** Aus den Erstausgaben nach der Tafel des Flügels (DY2 a): Gabeln nach DY1 a, Akzente der Ausgabe (^, v,
*fz*) mit 4 dB. *Maple Leaf*: f, p, mf mit Gabel in A, *f stacc.* in B; Trio und D tragen kein Zeichen und
spielen mf. *Entertainer*: f im Intro, in A und B der Wechsel p / f mit Gabeln, *fz* in C.

***Repeat 8va*** (*Entertainer*): die Wiederholung von B (Takte 53–67) rechts eine Oktave höher; die 1. Klammer
steht im Druck unter 8va, die 2. Klammer nicht.

**Pedal (GS10 a).** Die Ausgaben tragen kein *Ped.*: nieder ein Zweiunddreißigstel nach jedem Bass des Grundschlags,
hoch einen Viertelschritt vor dem nächsten; im Schlusstakt bleibt es unten.

**Tempo (GS9-2 a).** Fest ♩ = 122 und ♩ = 106 nach den Rollen; die Werte je Strain des *Maple Leaf* stehen als
`tempo=` in den Daten für die Tempo-Spur (TP1 a).

**Nicht umgesetzt:** *stacc.* (B des *Maple Leaf*), Bögen.

Pegel nach LV1 a: Lautstärke 0,33 und 0,23 (bei 0,35 Spitze −0,774 und +2,394 dBFS; danach −1,285 und
−1,252 dBFS), Fader 0 dB, Begrenzer an.

### modelled_instruments/full/capricho_arabe_demo.lvloop

Francisco Tárrega, *Capricho árabe*, gemeinfrei; Nennung in `CREDITS.md`. Auf `classical_guitar_6d` (die sechste
Saite in D, „6.ª en ré“, GS-4-1 a); Stimmen Melodie, Mittelstimme, Bass. Von Hand am Scan der Erstausgabe (Antich y
Tena, A. y T. 357; vier Notenseiten) gelesen, die Lage der Köpfe gegen die Erkennung (Audiveris 5.11.0, aus der
`.omr`) Zeile für Zeile abgeglichen; Lesungen und Unsicheres stehen je Takt unter `anm` in `capricho_arabe.py`.
73 Takte ohne Wiederholung, 1066 Töne, geschrieben von `make_whole_pieces.py` (`capricho_arabe_demo`).
**8 Schläge je Loop-Takt, 16 Schritte je Schlag** (zwei 4/4-Takte, 36 Loop-Takte): Vorschläge liegen auf eigenen
Schritten, sonst fasst die Planung sie mit der Hauptnote zu einem Anschlag zusammen und die Bindung fällt weg. Die
Einleitung (Takte 1–12) im 3/4, der freie Lauf in Takt 11 über vier Viertel.

**Gitarre.** Saite je Ton, wo die Ausgabe sie mit Kreis nennt (`s1` … `s6`); sonst in Takten mit Barré (`barre`
in den Daten) die Saite, die den Ton in der Lage greift (Bund n … n + 4, CA1 a); ohne beides wählt das Programm.
Bögen als *Legato* an der Zielnote (Hammer-on, Pull-off), Glissando-Striche als *Slide*; „ar.“ (armónico) mit
Bundzahl als Flageolett an der leeren Saite (7. Bund: der dritte Teilton, 12. Bund: der zweite). Vorschläge auf dem
Schlag zulasten der Hauptnote in Zweiunddreißigsteln, Doppelvorschläge in Vierundsechzigsteln (sinngemäß VZ1 a).

**Stärke (CA3 a).** Tafel nach der Iowa-Gitarre (GS7-4 a), geweitet um den Faktor des Modells der Gitarre in D
(0,705 LU je dB): ppp −23,8, pp −20,0, p −14,9, mp −11,1, mf −7,4, f −3,7, ff 0 dB; Vorgabe mf, Akzent und Gabel
5,7 dB.

**Tempo (CA2-1 a).** Fest ♩ = 72 (die Ausgabe nennt nur „Andantino“; Mitte der Aufnahmen der Schüler Fortea und
Robledo nach Bericht 50 der Werkbank).

**Nicht umgesetzt:** die Tempoangaben (acel., rit., a tempo, Fermaten; bis zur Tempo-Spur TP1 a), Fingersätze
(stehen unter `anm`).

### modelled_instruments/full/etude_op10_4_demo.lvloop

Frédéric Chopin, Étude cis-Moll Op. 10 Nr. 4, gemeinfrei; Nennung in `CREDITS.md`. Auf `grand_piano`; Stimmen
rechte und linke Hand. Gelesen am Scan der Gesamtausgabe (Breitkopf & Härtel 1880, IMSLP #113278, Seiten 12–15) bei
600 dpi, die Köpfe der Notenerkennung (Audiveris 5.11.0) als Lesehilfe je Takt; Takte 0–6 in S263, die übrigen je
Seite von einem Agenten (ET1 a, S264), zusammengeführt und gegengelesen in der Hauptsitzung (Reprise Takte 51–56
gegen 1–6, strittige Akkorde am Bild). Lesungen und Unsicheres stehen je Takt unter `anm` / `unsicher` in
`etude_op10_4.py` (50 Takte mit Vermerk). 82 Takte und ein Viertel Auftakt, 2218 Töne, geschrieben von
`make_whole_pieces.py` (`etude_op10_4_demo`). 8 Schläge je Loop-Takt (zwei 4/4-Takte).

**Tempo (CH2 a).** Presto, 𝅗𝅥 = 88 nach der Ausgabe, also ♩ = 176; kein Tempowechsel.

**Stärke.** Tafel des Flügels (DY2 a) wie die Nocturne, Vorgabe f; *fff* wie *ff* (0 dB ist die Obergrenze),
*sf* als Akzent (4 dB), *sfp* f auf dem Schlag, danach p; Gabeln nach DY1 a.

**Pedal.** Nur, wo die Ausgabe es setzt: *Ped.* in Takt 79 bis zum Stern nach dem Schlussakkord.

Pegel nach LV1 a: Lautstärke 0,2133 (bei 0,35 Spitze +3,248 dBFS), Fader 0 dB, Begrenzer an.

**Nicht umgesetzt:** Bögen, Staccato und Keile, *con fuoco* / *con forza* / *con più fuoco possibile* (stehen unter
`anm`), die Fermate des Schlusses.

### modelled_instruments/full/prelude_op28_4_demo.lvloop, prelude_op28_15_demo.lvloop

Frédéric Chopin, Préludes Op. 28 Nr. 4 (e-Moll, Largo) und Nr. 15 (Des-Dur, Sostenuto), gemeinfrei; Nennung in
`CREDITS.md`. Auf `grand_piano`; Stimmen rechte und linke Hand. Gelesen am Scan der Gesamtausgabe (Breitkopf & Härtel
[1878–80], Band VI, IMSLP #254000) bei 300 dpi, die Köpfe der Notenerkennung (Audiveris 5.11.0) als Lesehilfe, je
Stück ein Agent (ZA1 a, S264), jeden Takt gegen die Erstausgabe Breitkopf & Härtel 1839 (IMSLP #85374) gehalten;
Abweichungen der Erstausgabe stehen als „EA:“ unter `anm`, es gilt die Gesamtausgabe. Lesungen und Unsicheres je Takt
unter `anm` / `unsicher` in `chopin_preludes.py`. Nr. 4: 25 Takte und ein Viertel Auftakt, 601 Töne; Nr. 15: 89 Takte,
1524 Töne. Geschrieben von `make_whole_pieces.py`; 8 Schläge je Loop-Takt (zwei Takte).

**Auswahl (CH5 a).** Beide gehen im Tempo durch: *stretto* (Nr. 4, Takt 16), *smorz.*, *slentando*, *ritenuto* und
die Fermaten stehen unter `anm` für die Tempo-Spur (TP1 a). Das Nocturne cis-Moll op. posth. (sechs Tempowechsel,
4/4 – 3/4 – 4/4) kam nach der Tempo-Spur dazu (S268, BA1 a, unten).

**Tempo (CH6 a, CH6-1 a, CH6-2 a).** Keine Ausgabe trägt eine Metronomzahl (Klindworth 1880, Mikuli 1890, Joseffy
1915 nachgesehen); das Tempo folgt Cortots Aufnahmen 1926–1933 (Auftrag 52 der Werkbank): Nr. 4 ♩ = 59 (Viertel im
Alla breve, Mittel dreier Aufnahmen im Kern), Nr. 15 ♩ = 75 (Teil A); den Mittelteil spielt Cortot mit ♩ = 87 — er steht
als Tempoangabe ab Takt 28 in den Daten und kommt mit der Tempo-Spur.

**Stärke.** Tafel des Flügels (DY2 a) wie die Nocturne, Vorgabe p; *sf* als Akzent (4 dB), Gabeln nach DY1 a.
**Pedal** nach den Zeichen der Ausgabe (N3 a), in Nr. 15 fast in jedem Takt.

Pegel nach LV1 a: Lautstärke 0,8894 (Nr. 4) und 0,6565 (Nr. 15), bei 0,35 Spitze −9,151 und −6,514 dBFS; Fader 0 dB,
Begrenzer an.

**Nicht umgesetzt:** Bögen, Staccato, der Doppelschlag der Erstausgabe in Nr. 4 Takt 16 (die Gesamtausgabe hat ihn
nicht), die Fermaten.

### modelled_instruments/full/nocturne_cis_moll_demo.lvloop

Frédéric Chopin, Nocturne cis-Moll op. posth. (Lento con gran espressione, KK IVa/16, Brown 49), gemeinfrei;
Nennung in `CREDITS.md`. Auf `grand_piano`; Stimmen rechte und linke Hand. Gelesen am Scan der Ausgabe Benicke,
Leipzig 1875 (IMSLP #1005676, S. 9–11), Takt für Takt in der Hauptsitzung (BA2 a, S268), die Köpfe der Notenerkennung
(Audiveris 5.11.0) als Lesehilfe, danach mit `check_image_bars.py` Lage für Lage gegen die Erkennung abgeglichen. Eine
zweite Ausgabe liegt nicht vor. 64 Takte (33–43 im 3/4), 931 Töne mit ausgeschriebenen Trillern; 8va klingend
eingetragen; die freien Gruppen zu 18, 35, 11 und 13 Noten gleich verteilt (N1 a). Lesungen und Unsicheres je Takt unter
`anm` / `unsicher` in `nocturne_cis_moll.py`. Geschrieben von `make_whole_pieces.py`; 8 Schläge je Loop-Takt.

**Tempo vorläufig (BA4 a).** ♩ = 60 **ohne Quelle**: die Ausgabe trägt nur „Lento con gran espressione“. Belegt
werden Tempo und Agogik über Auftrag 54 der Werkbank (frühe Ausgaben, Aufnahmen bis etwa 1940), gestartet nach dem
19.12.2026. Die Tempoworte (*poco più mosso*, *rallent.*, *Adagio*, *a tempo*, *rall.*) und Fermaten stehen unter
`tempo` in den Daten für die Tempo-Spur.

**Stärke.** Tafel des Flügels (DY2 a) wie die Nocturne Op. 9 Nr. 2, Vorgabe p; Akzente, Gabeln nach DY1 a.
**Pedal** nur, wo die Ausgabe es setzt (Takte 5, 6, 21; N3 a). **Verzierungen** nach VZ1 a: Vorschläge auf dem Schlag,
Triller in Zweiunddreißigsteln.

Pegel nach LV1 a: Lautstärke 0,7984 (bei 0,6 Spitze −3,531 dBFS), Fader 0 dB, Begrenzer an.

**Nicht umgesetzt:** Bögen, die Fermaten (bis zur Tempo-Spur), die Fußnoten 1) bis 4) der Ausgabe.

### modelled_instruments/full/ballade_op23_demo.lvloop

Frédéric Chopin, Ballade Nr. 1 g-Moll Op. 23, gemeinfrei; Nennung in `CREDITS.md`. Auf `grand_piano`; Stimmen rechte
und linke Hand. Gelesen am Scan der Gesamtausgabe (Breitkopf & Härtel 1878, Band I, IMSLP #113137), wo der Scan grob
ist an der deutschen Erstausgabe Breitkopf & Härtel 1836 (IMSLP #979572); Abweichungen der Erstausgabe stehen als „EA:“
unter `anm`, es gilt die Gesamtausgabe. Seite für Seite von Agenten nach dem Verfahren von ET1 a (BA2 a, BA3 a), in der
Hauptsitzung zusammengeführt (Nähte der Seiten, Stichproben am Bild). 264 Takte: 1–7 Largo im 4/4, 8–207 im 6/4,
208–264 Presto con fuoco alla breve; 5032 Töne; 8va klingend eingetragen. Lesungen und Unsicheres je Takt unter
`anm` / `unsicher` in `ballade_op23.py`. Geschrieben von `make_whole_pieces.py`; 12 Schläge je Loop-Takt.

**Tempo vorläufig (BA4 a).** ♩ = 120 **ohne Quelle** für das ganze Stück. Belegt werden Tempo und Agogik über Auftrag
54 der Werkbank, gestartet nach dem 19.12.2026; die Tempoworte (*Largo*, *Moderato*, *meno mosso*, *sempre più
animato*, *Presto con fuoco* u. a.) stehen unter `tempo` in den Daten für die Tempo-Spur.

**Stärke.** Tafel des Flügels (DY2 a), Vorgabe p, *fff* wie *ff*; Akzente, Gabeln nach DY1 a. **Pedal** nach den
Zeichen der Ausgabe (N3 a). **Verzierungen** nach VZ1 a; Pralltriller und Doppelschläge, die die Ausgabe nicht
ausschreibt, stehen unter `anm` und klingen nicht.

Pegel nach LV1 a: Lautstärke 0,1924 (bei 0,5 Spitze +7,244 dBFS), Fader 0 dB, Begrenzer an.

**Nicht umgesetzt:** Bögen, Staccato, Fermaten, die nicht ausgeschriebenen Verzierungen, die Tempowechsel (bis zur
Tempo-Spur).

### modelled_instruments/full/mozart_kv525_1_demo.lvloop bis mozart_kv525_4_demo.lvloop

Wolfgang Amadeus Mozart, *Eine kleine Nachtmusik* KV 525, alle vier Sätze, gemeinfrei; Nennung in `CREDITS.md`. Auf
`violin_section` (Violinen 1 und 2), `viola_section` und `cello_section` (BO49 a bis BO51 a, S323). Töne, Bögen und
Dynamik aus dem LilyPond-Satz von Mutopia (`lily_bars.py`), Takt für Takt an der Partitur Eulenburg Nr. 218 und, wo
beide abweichen, an den Stimmen von André geprüft; die berichtigten Takte stehen im Kopf von `mozart_kv525_1.py`
bis `mozart_kv525_4.py`. Geschrieben von `make_whole_pieces.py --only mozart`; ein Loop-Takt = ein Takt der Partitur,
ein Auftakt liegt auf dem Anfang des Loops.

| Satz | Takte | Töne | im Loop mit Wiederholungen | Dauer | Lautstärke (LV1 a) |
|---|---|---|---|---|---|
| 1 Allegro | 137 | 3868 | 274 | 7:37 | 0,9432 |
| 2 Romanze | 73 | 1781 | 98 | 4:54 | 0,6452 |
| 3 Menuetto | 36 | 608 | 88 | 2:00 | 1,0000 |
| 4 Rondo | 164 | 3528 | 300 | 6:49 | 0,7241 |

**Wiederholungen.** Romanze: Takte 20–38 nur einmal (Eulenburg wiederholt sie, André und Mutopia nicht). Menuett: nach dem
Trio ohne Wiederholungen. Rondo: auch Takte 1–56 zweimal (Eulenburg und André; bei Mutopia fehlt das Zeichen).

**Tempo** (BO52 a): ♩ = 144 / 80 / 132 / 176. Gedruckt sind nur Wörter. 1. Satz nach Breidenstein, *Mozart's Tempo-System*
(2019, S. 114: Halbe = 72 bis 80), die übrigen nach Aufnahmen mit alten Instrumenten, bei Romanze und Rondo in der
Richtung, die Breidenstein nennt.

**Stärke.** Je Instrument der gemessene Umfang von pp bis ff (18,0 / 17,3 / 16,7 dB, S311), gleichmäßig in dB geteilt;
*cresc.* führt bis zum nächsten Zeichen. **Bögen** als *Legato*. **Staccato** klingt den halben Wert, Vorschläge ein
Sechzehntel auf dem Schlag, Triller in Zweiunddreißigsteln ab der oberen Note. Doppelschläge: drei Zweiunddreißigstel auf dem Schlag
(oben, Haupt-, untere Note), dann die Hauptnote. Der halbe Wert und die Doppelschläge sind gesetzt, ohne Quelle.

**Balance.** Fader +6 / +3 / 0 / +1 dB. Gerechnet für 8, 6, 4 und 4 Spieler; diese Zahlen sind gesetzt, ohne Quelle.

Pegel nach LV1 a: bei Lautstärke 0,5 Spitze −6,713 / −3,414 / −7,396 / −4,416 dBFS, Begrenzer an.

**Kontrabass:** `--local` schreibt dieselbe Musik mit Kontrabässen nach `asset/loop/local/loops/` (nicht im Repo, BO16 a):
eine Oktave unter dem Cello, wo das unter E1 fiele in der Lage des Cellos.

### modelled_instruments/full/mozart_kv285_1_demo.lvloop bis mozart_kv285_3_demo.lvloop

Wolfgang Amadeus Mozart, Flötenquartett D-Dur KV 285, alle drei Sätze, gemeinfrei; Nennung in `CREDITS.md`. Auf `flute`, `violin`,
`viola` und `cello` (FL44 a, S331). Von Hand gelesen aus Breitkopf & Härtel 1882 (Platte W.A.M. 285) und Takt für Takt mit einer
zweiten Lesung durch Audiveris verglichen. Geschrieben von `make_whole_pieces.py --only kv285`; ein Loop-Takt = ein Takt der Partitur.

| Satz | Takte | Töne | im Loop mit Wiederholungen | Dauer | Lautstärke (LV1 a) |
|---|---|---|---|---|---|
| 1 Allegro | 154 | 3628 | 308 | 9:47 | 0,6917 |
| 2 Adagio | 35 | 822 | 35 | 2:46 | 0,6862 |
| 3 Rondeau | 251 | 3817 | 275 | 4:26 | 0,7504 |

**Tempo:** ♩ = 126, 38 und 124, nach dem Median der Spieldauern von Aufnahmen; gedruckt sind nur Wörter. Die Fermate in Takt 148 des
ersten Satzes ist 1,28-mal so lang (AG4 a).

**Stärke.** Die Flöte mit ihrem gemessenen Umfang von pp bis ff (11,5 LU), die Streicher wie bei KV 525, gleichmäßig in dB geteilt.
**Bögen** als *Legato*. **Staccato** klingt den halben Wert, ein Sechzehntel mit Punkt 0,8 davon. Vorschläge beginnen auf dem Schlag,
Triller mit der oberen Note (in den Ecksätzen Zweiunddreißigstel, im Adagio Vierundsechzigstel). Diese Werte sind gesetzt, ohne Quelle.
Im Adagio spielen die Streicher *Pizzicato*, wie gedruckt.

**Balance.** Fader +7 / +3 / −2 / 0 dB, im Adagio die Flöte +4 dB: Die Flöte liegt im Median 3,0 bis 3,7 dB über den drei Streichern.

Pegel nach LV1 a: bei Lautstärke 0,5 Spitze −4,019 / −3,949 / −4,727 dBFS, Begrenzer an.

### modelled_instruments/full/mozart_kv498_1_demo.lvloop bis mozart_kv498_3_demo.lvloop

Wolfgang Amadeus Mozart, Trio Es-Dur KV 498 „Kegelstatt“, alle drei Sätze, gemeinfrei; Nennung in `CREDITS.md`. Auf `clarinet`,
`viola` und `grand_piano` (RO31 a, S326). Töne, Bögen und Dynamik aus dem LilyPond-Satz von Mutopia (`lily_score.py`), Takt für
Takt an der Ausgabe Breitkopf & Härtel 1879 geprüft; die berichtigten Takte stehen im Kopf von `mozart_kv498_1.py` bis
`mozart_kv498_3.py`. Geschrieben von `make_whole_pieces.py --only kv498`; ein Loop-Takt = ein Takt der Partitur.

| Satz | Takte | Töne | im Loop mit Wiederholungen | Dauer | Lautstärke (LV1 a) |
|---|---|---|---|---|---|
| 1 Andante | 129 | 2682 | 129 | 5:52 | 0,9430 |
| 2 Menuetto | 158 | 1947 | 252 | 5:36 | 0,5635 |
| 3 Rondo | 223 | 4985 | 268 | 8:26 | 0,7799 |

Beim Rondo zählen die Töne der Takte 132 bis 152 doppelt, weil sie wegen der zwei Klammern in zwei Mustern stehen.

**Tempo** (RO33 a): ♪ = 132, ♩ = 135, ♩ = 127, nach dem Median der Spieldauern von Aufnahmen; gedruckt sind nur Wörter. Die
Fermate in Takt 54 des ersten Satzes ist 1,28-mal so lang (AG4 a).

**Stärke.** Klarinette und Bratsche mit dem gemessenen Umfang von pp bis ff (21,3 LU und 17,3 dB), gleichmäßig in dB geteilt, das
Klavier mit seiner Tafel (DY2 a). **Bögen** als *Legato*, auch an der Klarinette. **Staccato** klingt den halben Wert. Triller,
Pralltriller, Doppelschläge und Vorschläge sind ausgeschrieben, die Regeln stehen in `lily_score.py`; Vorschläge und Triller beginnen
auf dem Schlag, der Triller mit der oberen Note. Der halbe Wert und diese Regeln sind gesetzt, ohne Quelle.

**Balance.** Fader +7 / +1 / 0 dB: Klarinette und Bratsche liegen im Mittel der Sätze 3 bis 4 dB über dem Klavier.

**Nicht umgesetzt:** das gedruckte Wort *legato* im Klavier des Rondos.

## S178, Stufe 34g: die Stabspiele aus InstrumentsCalculation (Kern `bar`)

### instruments/ — neun Instrumente der Klasse 4

`marimba`, `xylophone`, `vibraphone`, `glockenspiel`, `tubular_bells`, `celesta`,
`kalimba`, `tine_electric_piano`, `reed_electric_piano` — eine Kern-Schicht `bar`
mit den Vorgaben aus IC (Herkunft und Quellen je Wert, alle ungemessen; Übersicht
in `docs/modellierung/platte-stab/README.md`). Die Steeldrum der Klasse geht nicht
mit (KS4 a). Die bisherigen Nachbildungen heißen **`synth_marimba`,
`synth_vibraphone`, `synth_kalimba`** (Titel „Synth …“, IK2-8 a); die
mitgelieferten Loops spielen sie unverändert weiter.

Geschrieben vom Programm, dann gestimmt und auf den Bezug gesetzt (die Fenster des
Vibraphon-Bogens rechnen rund 2½ Minuten):

    LUMIVIZ_TONE_BAR_INSTRUMENTS_WRITE=1 LumiViz.ReferenceTests --test-case="Loop tone bar*"
    InstrumentTuneTool.exe asset\loop\instruments\<name>.lvinst --all --reference   (je Datei)
    python asset/loop/instrument_katalog.py
    python asset/loop/make_instrument_credits.py

Der Pegel steht in `instrument_levels.py` (alt = neu: `bars_demo` ist für den Bezug
geschrieben). Ein neuer `--measurement`-Lauf rundet jeden gemessenen Pegel neu — für ein
neues Instrument nur dessen Zeile übernehmen.

### modelled_instruments/bars_demo.lvloop (bis S181 im Ordner `loop/`)

`make_tonebar_loops.py`, danach `instrument_levels.py --loops` und
`instrument_catalog.py`. Acht Takte, 96 bpm, zweimal C – Am – F – G: die ersten vier
die Stabspiele mit Schlägel (Marimba, Vibraphon, Xylophon, Glockenspiel,
Röhrenglocken), die letzten vier Celesta, Kalimba und die beiden elektrischen
Klaviere; keine Spuren (Motor, Bogen und Pedale kommen mit 31g in den Editor). Selbst
gesetzt.

## S182: modelled_instruments/ — die Loops der Instrumente mit Kern (IL1 a–IL3 a)

Ein eigener Ordner für alles, was die Instrumente mit Kern spielt (der Flügel, die Stabspiele aus 34g, die
Trommeln aus 34h, die Tasten aus 34i). Dorthin umgezogen sind `grand_piano_demo`, `bars_demo`, `membrane_demo`,
`keys_demo` und — als ganzes Stück — `full/nocturne_demo`; ihre Skripte schreiben sie jetzt dort.

    python asset/loop/make_modelled_loops.py
    python asset/loop/instrument_pegel.py --loops
    python asset/loop/instrument_katalog.py

`make_modelled_loops.py` schreibt **je Instrument einen Loop der Nuancen** `<instrument>.lvloop` (21 Stück, 90 bpm,
gleicher Aufbau): Muster *Notes* mit Lage, Stärke, Länge, Pedal und Expression je Takt (Trommeln mit einer
Tonhöhe statt dessen *Strength*), dann Muster *Techniques* mit den Spielweisen des Kerns als Drum-Spuren mit festem
`coreTracks` (IL2 a) — je Spur ein Schlag auf einen halben Takt, die erste ohne Spielweise. Am Cembalo
zeigt *Techniques* acht Registrierungen (S304: Schalter-Spuren, eine auf dem oberen Manual). Dazu das Ensemble
`modelled_ensemble.lvloop` (acht Takte, 100 bpm, Genre *Fusion*). Die Loops der Nuancen tragen kein Genre.

Welche Spielweise ein Instrument zeigt, steht in `ARTICULATIONS`; der Fall `*Modelled loops*` (`test_LoopModelled.cpp`)
misst je Spur, dass sie den Ton hörbar ändert. Nicht dabei, weil die Werte aus IC sie heute abschalten: una corda an
den drei Hammer-Klavieren (`softFactor` 1), Bogen am Glockenspiel, Schlägelstelle an der Kalimba, Tastendruck am
Clavinet (`keyPressureLimit` 0).

`classical_guitar_melody_demo.lvloop` (S254 in der App gespeichert, S260 als Beispiel benannt): der Loop der Nuancen
der Gitarre mit einer Melodie über den gehaltenen Tönen im Muster *Notes*; von Hand, kein Skript schreibt ihn.

**Streichinstrumente (S323, 36-10e):** an Violine, Viola, Cello und ihren Gruppen ist *Techniques* ein Notenmuster mit zwölf Spielweisen, je ein halber Takt: Arco, Legato, Slide, Spiccato, Tremolo, Col legno, Pizzicato, Tasto, Ponticello, Dämpfer, Vibrato, Doppelgriff (an der Gruppe ein geteilter Akkord). `bowed_strings_demo.lvloop` schreibt `make_bow_loops.py` (acht Takte, 84 bpm, d-Moll, *Classical*: erst solo, dann die Gruppen). Selbst gesetzt.

**Flöten und Pfeifenorgel (S331, 38-9):** an Querflöte, Altflöte und Shakuhachi ist *Techniques* ein Notenmuster mit zwölf Spielweisen, je ein halber Takt; an der Orgel vier (Ton, *swell* zu, Tremulant, Akkord). `flutes_demo.lvloop` schreibt `make_flute_loops.py` (acht Takte, 72 bpm, d-Moll, *Ambient*: erst Quer- und Altflöte, dann die Shakuhachi, darunter die Orgel). Selbst gesetzt.

**Rohrblattinstrumente (S326, 37-9):** an Klarinette, den drei Saxophonen, Oboe und Fagott ist *Techniques* ein Notenmuster mit 16 Spielweisen, je ein halber Takt. `woodwinds_demo.lvloop` schreibt `make_woodwind_loops.py` (acht Takte, 88 bpm, F-Dur, *Classical*: erst Oboe, Klarinette und Fagott, dann die Saxophone). Selbst gesetzt.

Neue Zeilen in `werte/loop_werte.txt` und `werte/klangfassung.txt`: nur die der neuen Loops; die Schlüssel der
umgezogenen tragen den Pfad (`loop:modelled_instruments/…`). Ganze Stücke, die später unter `full/` dazukommen
können: `projects/apps/LumiViz/docs/audio/Ganze_Stuecke_Kandidaten.md`.
