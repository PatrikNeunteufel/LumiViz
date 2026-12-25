# Klasse 11 Tonrad — Bestandsaufnahme der IC-Vorlage vor einem Teilplan

> **Sitzung:** LumiViz S274 (Agent, Bestandsaufnahme vor einem Teilplan)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Gelesen: `harvest/instruments-calculation/rechnung/klassen/11_tonrad/` (`Orgel.hpp`, 97 Zeilen; `Orgel.cpp`, 376;
`test_orgel.cpp`, 181), die IC-Doku unter `ic/` (README, modell, modell-entwurf, offen, offene-fragen, quellen,
aufnahmen, messplan; die drei Agentenberichte unter `ic/recherche/` nur in den Abschnitten 1–8 bzw. per Suche),
Schnittstellen in `projects/libs/InstrumentCore`, Effekte in `projects/apps/LumiViz/include/loop/Loop.hpp`, die Indizes
unter `docs/archiv/`. **Nichts gebaut, nichts ausgeführt, kein Ton gemessen.** Pfade unten ohne Präfix:
`V/` = `harvest/instruments-calculation/rechnung/klassen/11_tonrad/`, `D/` = `projects/apps/LumiViz/docs/modellierung/tonrad/`.
Wo eine Zahl unten „aus dem Code abgeleitet“ heißt, ist sie Kopfrechnung aus den Konstanten, nicht am Ton gemessen.

## 1. Instrumente der Klasse in der Vorlage

- **Ein Instrument, zwei Vorgaben:** `baueVorgabeOrgel()` → Name „Tonewheel Organ“, Registrierung 888000000, Scanner
  aus, Rotary an (`V/Orgel.cpp:350-360`); `baueVorgabeHausorgel()` → „Tonewheel Organ (house)“, 008800000, Perkussion
  2⅔′ schnell, Scanner C3 (`V/Orgel.cpp:362-374`). Nach F-5 a sollen sie `organ` und `house_organ` ersetzen
  (`D/ic/offene-fragen.md:123-146`). Beide tragen `kennzeichen = "ungemessen …"`.
- **Manuale:** nur das **Obermanual**, 61 Tasten, Taste 1 = C2 (MIDI 36) … 61 = C7 (MIDI 96) (`V/Orgel.hpp:65-72`,
  `V/Orgel.cpp:258`). Unter- und Pedalmanual nicht gebaut (`D/ic/offen.md:19`).
- **Zugriegel:** neun, 16′ 5⅓′ 8′ 4′ 2⅔′ 2′ 1⅗′ 1⅓′ 1′, je 0 … 8 (`V/Orgel.hpp:33`), Versatz −12, +7, 0, +12, +19,
  +24, +28, +31, +36 Halbtöne (`V/Orgel.cpp:35`).
- **Generator:** 91 Räder, Netz 60 Hz (`V/Orgel.hpp:28-29`, `V/Orgel.cpp:31`). Kein 50-Hz-Fall.
- **Ausstattung:** Perkussion (an/aus, 2⅔′/4′, fast/slow, soft), Scanner Aus/V1–V3/C1–C3, Rotary an/aus
  (`V/Orgel.hpp:35-63`).
- **Markennamen:** in LumiViz „Tonewheel Organ“ / „Rotary speaker“ (F-7 a, `D/ic/offene-fragen.md:176-194`).

## 2. Rechengesetz der Vorlage

Rechenweg: **die Orgel als Ganzes über einen Clip** (F-1 a), eine Funktion `rechneOrgel(spiel, noten, spur, mono,
frames, rate)` (`V/Orgel.hpp:89-90`, `V/Orgel.cpp:148-331`), Output mono `float`.

### 2.1 Tonräder

| Teil | Gesetz im Code | Stelle | Quelle / Belegkraft |
|---|---|---|---|
| Frequenz | F = 20 U/s × Zähne × Übersetzung; Zähne 2·2^o (o = 0 … 6), oberste sieben 192 Zähne auf Getrieben F … B | `V/Orgel.cpp:33-34`, `132-138` | Übersetzungen Q8 (b3world, „Werkzeug“), Formel Q8/Wijnen — **nur Bericht** (`D/ic/recherche/2026-10-26_tonradgenerator.md:118-130`) |
| Phase | ein Zeiger je Rad, Schritt als komplexe Multiplikation, alle 4096 Takte aus der absoluten Zeit neu verankert → zwei Tasten auf einem Rad addieren sich phasengleich | `V/Orgel.cpp:155-160`, `227-228`, `240` | Einschätzung des Berichts (`…tonradgenerator.md:302`) |
| Welle | Räder 1–12 „rechteckähnlich“: Grundton + ⅓ der 3. + ⅕ der 5. Harmonischen; übrige reine Sinus | `V/Orgel.cpp:229-239` | „roughly square-wave“ Q4 (Werner/Abel-Patent, nur Bericht) |
| Filter der Räder | **nicht gebaut** (Drosseln ab Rad 44, Drossel + Kondensator ab 49) | — | Handbuch Q7 (nur Bericht), `D/ic/offen.md:10` |
| Pegel je Rad | Tabelle V (Spannungen 9,8 V … 0,2 V) in dB linear zwischen sieben Stützpunkten, /16 | `V/Orgel.cpp:38-49` | Handbuch Tab. V, **nur Bericht**; enthält Vorverstärker und Mischung, Toleranz „30 percent“ (`…tonradgenerator.md:155-159`) |
| Unwucht, Kennlinie des Abnehmers | **nicht gebaut** | — | Pekonen (Quelle), Q4 a = 0,3 (nur Bericht); `D/ic/offen.md:11` |
| Übersprechen (Leckage) | nur das Partnerrad auf derselben Welle (2/32, 4/64, 8/128, 16/192 Zähne), Faktor 0,01 = −40 dB, nur auf den gerade geschalteten Kontakt | `V/Orgel.cpp:52-59`, `265-267`, `V/Orgel.hpp:52` | setBfree-Vorgabe, **offen** (`D/ic/offen.md:8`); Übersprechen über Klemmleiste, Trafos, Verdrahtung (setBfree) nicht gebaut |

**Befund aus dem Code (nicht am Ton geprüft):** Die Rückfaltung `radFuer` hebt jedes Rad unter 13 eine Oktave
(`V/Orgel.cpp:140-146`); da nur das Obermanual gebaut ist, werden die **Räder 1–12 nie gespielt** — die
rechteckähnliche Welle (`V/Orgel.cpp:234-238`) ist ohne Pedal toter Code. Der Test bestätigt das indirekt
(`V/test_orgel.cpp:67`, 16′ beginnt an Rad 13).

### 2.2 Zugriegel und Mischung

- Pegel je Stufe 10^(−3·(8 − s)/20), Stufe 0 stumm (`V/Orgel.cpp:125-128`) — 3 dB je Stufe nach Werner & Abel (**nur
  Bericht**, `D/ic/modell.md:33`). Kein Herstellerwert gefunden (`…tonradgenerator.md:317`).
- Rückfaltung oben: über Rad 91 eine Oktave tiefer (`V/Orgel.cpp:144`).
- **Nicht gebaut:** Taper je Taste/Busbar (setBfree kennt ihn, `…tonradgenerator.md:289`), Abweichung des Pegels je
  Rad innerhalb der 30-%-Toleranz.
- Mischung: Summe Riegelpegel × Radwelle je geschlossenem Kontakt (`V/Orgel.cpp:255-270`).

### 2.3 Tastenklick

- Neun Kontakte je Note schließen versetzt um bis zu 1,5 mm ÷ Tastengeschwindigkeit (Vorgabe 0,7 m/s → bis 2,1 ms),
  prellen 1–3-mal mit Teilstücken von 0,05–0,3 × `klickMs` (4 ms), Zufall je Note aus MIDI und Startzeit
  (deterministisch) (`V/Orgel.cpp:162-188`). Der Kontakt schaltet die Welle hart zu — der Klick entsteht aus der
  Unstetigkeit (`V/Orgel.cpp:263-264`).
- Loslassen: alle neun Kontakte öffnen innerhalb 0,5 ms, **ohne Prellen** (`V/Orgel.cpp:185-186`).
- Quelle: Moro et al. 2017 (CC BY 4.0, Lizenzfeld nachgelesen; die Zahlen 1,5 mm, < 5 ms, 10–60 ms **nur Bericht**,
  `D/ic/quellen.md:15`, `…tonradgenerator.md:209-215`). Die Tastengeschwindigkeit `tempo` hat in LumiViz keine
  Entsprechung (vermutlich aus der Anschlagstufe abzuleiten — offen).

### 2.4 Perkussion

- 2⅔′ (Riegel 4) oder 4′ (Riegel 3), Einzeltrigger: Start nur, wenn im vorigen Takt keine Taste gehalten war
  (`V/Orgel.cpp:196-200`, `277-287`); Hülle exponentiell auf −60 dB in 0,25 s (fast) bzw. 0,9 s (slow); soft = ×0,5;
  bei Perkussion ist der 1′ stumm (`V/Orgel.cpp:194`, `247`).
- Die Perkussion nimmt das Rad **mit Pegel 1,0 unabhängig vom Riegel** (`V/Orgel.cpp:269`, `285`).
- Quelle: Bonedo „ca. 250 ms / ca. 900 ms“ (**nur Bericht**, Bedeutung offen — als −60 dB gelesen). **Widerspruch:**
  setBfree setzt fast 1,0 s, slow 4,0 s auf −60 dB (`…tonradgenerator.md:236`) — Faktor 4 gegen die Vorlage.
- **Nicht gebaut:** Absenkung des Obermanuals über R1 (`D/ic/offen.md:13`), „Fast increases output signal about 50%“
  (`…tonradgenerator.md:229`), Kopplung an die B-Preset-Taste.

### 2.5 Scanner-Vibrato/Chorus

- Veränderliche Verzögerung mit **Dreieck** 6,87 Hz über 0,85 ms × (⅓, ½, 1), Ausgang Tiefpass 1. Ordnung 7075 Hz,
  Chorus = 0,5 trocken + 0,5 verzögert (`V/Orgel.cpp:201-208`, `288-297`).
- Quelle: 412 U/min Handbuch (nur Bericht); 0,85 ms und 7075 Hz Werner et al. 2016 (**Quelle**, PDF-S. 6,
  `D/ic/modell-entwurf.md:39-42`).
- **Vereinfacht gegen den Entwurf:** keine LC-Kette als WDF, keine Abgriffe v1–v19, keine Welligkeit „many around
  6 dB“ (`…tonradgenerator.md:263`), Mischanteil des Chorus nicht belegt (`D/ic/modell.md:24-25`).
- Tiefe aus dem Code abgeleitet: Steigung der Verzögerung 0,85 ms · 2 · 6,87 Hz ≈ 1,17 % → **±1,17 %** (≈ ±20 Cent),
  also 2,3 % Spitze–Spitze; das Handbuch nennt „about 1-1/2 percent decrease“ (≈ 26 Cent) für V3. Welche Lesart stimmt
  (±1,5 % oder 1,5 % insgesamt), ist offen; der Test lässt 1 … 2,5 % Spitze–Spitze zu (`V/test_orgel.cpp:135-136`).

### 2.6 Vorverstärker, Schweller, Verzerrung

- y = tanh(1,2 · schweller · y) / 1,2 mit schweller = 10^(−36 (1 − e)/20) (`V/Orgel.cpp:219`, `298-299`) — Kennlinie
  und Bereich −36 dB **nicht belegt** (`D/ic/offen.md:15`). Der Schweller sitzt **im** tanh, die Sättigung hängt also an
  der Stellung des Pedals. Kein Frequenzgang des Schwellers, obwohl F-3 a „Pegel und Frequenzgang“ nennt
  (`D/ic/offene-fragen.md:84-85`).
- Verstärker des Leslie (Röhre, „growl“, Smith et al. 2002, Quelle) **nicht gebaut**; nur der Vorverstärker.

### 2.7 Rotary (Leslie)

- Weiche 800 Hz als Butterworth-Biquad 2. Ordnung, Tief- und Hochpass (`V/Orgel.cpp:73-103`, `210-212`). 800 Hz,
  12 dB/Okt. belegt (Q5, Q11, Schaltplan, `…leslie.md:120-123`).
- Horn: Doppler über Verzögerung R(1 − cos θ)/c mit R = 0,18 m, Amplitude 0,55 + 0,45 cos θ (`V/Orgel.cpp:313-315`);
  Trommel: Verzögerung mit 0,1 m, Amplitude 0,75 + 0,25 cos θ (`V/Orgel.cpp:316-317`). Radius 0,18 m aus CLM-Code
  „Herkunft unbekannt“, Smith setzt 0,2 m „geschätzt“ (`…leslie.md:126-129`); Richtwirkung, AM-Tiefe, 0,1 m der
  Trommel **ohne Quelle**.
- Drehzahl: erste Ordnung je Rotor mit getrennten Zeitkonstanten Hoch/Aus — Horn 0,8 / 1,0 s, Trommel 4 / 5 s
  (`V/Orgel.hpp:56-59`, `V/Orgel.cpp:304-307`). Endwerte 48/400 und 40/342 U/min aus einer **Nutzermessung**
  (HammondWiki, nur Bericht); Zeitkonstanten **offen** (Herrera 2009: Form belegt, Werte nicht gefunden).
- **Nicht gebaut:** Stereo / zwei Mikrofone, Gehäusereflexionen (Kammfilter auch bei stehendem Rotor,
  `…leslie.md:184-188`), Richtwirkung über der Frequenz, Raum. Hall gibt es in der Vorlage nicht.
- **Befund aus dem Code (Herleitung, nicht am Ton gemessen):** Tief- und Hochpass 2. Ordnung Butterworth an derselben
  Grenze werden gleichphasig addiert (`V/Orgel.cpp:310`, `318`). Bei s = jω₀ gilt TP = 1/(j√2), HP = −1/(j√2) — die
  Summe hat bei 800 Hz eine **Nullstelle**. Im Original sind Horn und Trommel getrennte Lautsprecher in einem Gehäuse;
  ob und wie tief die Kerbe dort hörbar ist, ist offen. Die Drehung verschmiert die Kerbe; ihre Tiefe am Ton ist nicht
  gemessen.
- Ende des Clips: 5 ms Ausblende (`V/Orgel.cpp:323-330`); der Rotor startet je Aufruf mit Winkel 0 / π/3 und der
  Startdrehzahl aus der Spur (`V/Orgel.cpp:214-218`) — **keine Übergabe des Zustands** zwischen Clips (F-2 a verlangt
  sie, `D/ic/offen.md:18`).

### 2.8 Pegel des Ausgangs

`normalize` setzt die Spitze eines C-Dur-Akkords bei Schweller 1 auf 0,5 (`V/Orgel.cpp:336-346`); keine Lautheit, kein
Bezug zur Standardprobe von LumiViz (−13,4 LUFS). Die Spur-Vorgabe ist Schweller 0,7 (`V/Orgel.hpp:79`) → ohne Spur
spielt die Orgel −10,8 dB unter dem Bezug (aus dem Code abgeleitet).

### 2.9 Weitere Befunde aus dem Code (nicht am Ton geprüft)

- **Noten außerhalb des Umfangs werden still auf den Rand geklemmt**, statt stumm zu sein: `taste =
  clamp(midi − 35, 1, 61)` (`V/Orgel.cpp:258`) — MIDI 30 klingt als C2, MIDI 100 als C7.
- Je Takt läuft eine Schleife über **alle Noten** des Clips (`V/Orgel.cpp:255-257`) — Rechenzeit wächst mit der Zahl
  der Noten im Clip, nicht mit der Zahl der klingenden (Vermutung: in langen Clips spürbar; nicht gemessen).
- Die Verzögerungsleitungen haben feste 4096 Werte (`V/Orgel.cpp:108`); bei 96 kHz reicht das für Horn (≈ 103 Werte)
  und Scanner (≈ 82) — aus dem Code abgeleitet; geprüft hat die Vorlage nur 48 kHz.
- `label` nennt „Iowa/Freesound-Aufnahmen lokal“ (`V/Orgel.cpp:357`), aber die Suche fand in Iowa keine Orgel
  (`D/ic/aufnahmen.md:11`) — Widerspruch in der Vorlage.
- Abdruck `tonrad_Orgel_C-Dur` gleich unter gcc, clang, MSVC
  (`harvest/instruments-calculation/rechnung/werte/abdruck_{gcc,clang,msvc}.txt:37`).

## 3. Was die Tests der Vorlage prüfen — und was nicht

`V/test_orgel.cpp`, sechs Fälle (die IC-Doku nennt sieben, `D/ic/modell.md:4`):

| Fall | prüft | Stelle |
|---|---|---|
| Räder | Rad 46 = 440 Hz, Cent-Abweichungen an vier Rädern, alle |Δ| < 2 Cent | `:50-63` |
| Rückfaltung | Radbereiche je Riegel für Taste 1 und 61 | `:65-77` |
| gemeinsames Rad, Stufe | +6 dB phasengleich, −3 dB je Stufe (linear, ohne Rotary, Übersprechen, Sättigung) | `:79-100` |
| Perkussion | zwei Starts bei drei Noten; 2⅔′ früh > 3 × spät | `:102-114` |
| Scanner V3 | Tonhöhenhub 1 … 2,5 % Spitze–Spitze an A4 | `:116-137` |
| Rotary, Klick | Horn 48 U/min am Anfang, 250–400 nach 1 s; Energie 3–8 kHz im Einsatz > 3 × gehalten | `:139-163` |
| Determinismus | Gleichheit über Threads, Abdruck, Rechenzeit (2,5–2,9 % laut Doku) | `:165-181` |

**Nicht geprüft** (aus dem Lesen der Tests): Lautheit über den Umfang (keine Taste außer C3–A4 wird gerechnet),
NaN/Stille an irgendeiner Taste, Noten außerhalb 36–96, Rate ≠ 48 kHz, Pegel des Übersprechens am Ton, Abklingzeit der
Perkussion in Zahlen, Scanner V1/V2/C1–C3, Chorus-Mischung, Doppler-Tiefe und AM-Tiefe des Rotary, Auslauf,
Trommel-Hochlauf, Weiche/Kerbe, Schweller-Kennlinie, Sättigung bei vollen Registrierungen, Registerwechsel über die
Spur, Vergleich mit irgendeiner Aufnahme. Alle Vorgaben heißen „ungemessen“; die acht Hörproben (`Index_hoerproben.md:45`,
`IC/11_tonrad`, Stand „offen“) sind laut IC „noch nicht“ gehört (`D/ic/modell.md:57-60`).

**Was die IC-Doku selbst als offen, angenommen oder vereinfacht nennt** (`D/ic/offen.md:6-20`, `D/ic/modell.md:27-41`):
Übersprechen −40 dB (offen), Radpegel enthalten den Vorverstärker (Näherung), Filter der Räder 44–91 (nicht gebaut),
Unwucht und Abnehmer-Kennlinie (nicht gebaut), Bedeutung der Perkussionszeiten (offen), Absenkung R1 (nicht gebaut),
Scanner als Verzögerung (vereinfacht), Vorverstärker und Schweller (offen), Rotary-Zeitkonstanten, Hornradius,
Richtwirkung, Gehäuse, Mikrofone (offen), Rotary stereo und Reflexionen (nicht gebaut), Zustand über Clips
(Schnittstelle offen), Unter- und Pedalmanual (nicht gebaut), Registrierungen der Vorgaben (Vorgabe, Hörprobe). Fehler
nennt die Doku keine; die Befunde in 2.1, 2.7, 2.9 (Räder 1–12 ungenutzt, Kerbe der Weiche, Klemmen am Rand) stehen
dort nicht.

## 4. Laufende Steuerung über die Zeit

**Was die Vorlage trägt** (`V/Orgel.hpp:74-81`):
- Rotary schnell/langsam als Liste (Zeit, bool) mit Hochlauf erster Ordnung — trägt.
- Registerwechsel als Liste (Zeit, neun Stufen), Riegelpegel gleiten linear mit höchstens 1/50 ms je Sekunde
  (`V/Orgel.cpp:243-251`) — trägt, aber als Sprung der Ziele, nicht als gezogener Riegel (keine Zwischenstufen).
- **Expression/Schweller: ein fester Wert je Aufruf** (`double schweller`, `V/Orgel.hpp:79`, `V/Orgel.cpp:219`) — trägt
  **keine** Kurve über die Zeit.
- Perkussion und Scanner: fest am `OrgelSpiel`, **nicht** auf der Spur — F-4 a verlangt sie als Schalter derselben
  Spur (`D/ic/offene-fragen.md:110-112`).
- Zustand des Rotors über Clips: nicht übergeben (2.7).

**Was LumiViz hat** (kurz nachgesehen):
- `core_models::ComputePath::Clip` ist **deklariert** (`projects/libs/InstrumentCore/include/InstrumentCore/ToneCore.hpp:34-39`),
  aber kein Kern setzt ihn und die App wertet ihn nirgends aus (Suche nach `ComputePath::` in `projects/`: nur `Note` und
  `Chain`, `projects/apps/LumiViz/src/loop/Instrument.cpp:2188`). Der Clip-Weg (31e) ist im Konzept als offen geführt
  (`docs/audio/Instrumente_IC_Konzept.md:88-91`, `:1215`).
- `ToneJob` trägt Noten, Stufe, Spuren `Track{name, punkte}` in Frames, linear zwischen Punkten
  (`…/InstrumentCore/Tonauftrag.hpp:91-136`); feste Namen `expression`, `pitch`, `vibrato`, `bend`; weitere nennt der Kern
  (`register`, `rotary` sind im Kommentar ausdrücklich vorgesehen, `:109-110`).
- `CoreInfo::lanes`, `continuousExcitation` (Expression als Stärke statt Pegel hinter dem Ton, `ToneCore.hpp:47-60`),
  `stepNames` für ganzzahlige Schalter (`ToneCore.hpp:172-174`).
- Schalter-Spuren der App: `SwitchLane`, Wertebereich −16 … 16, ganzzahlig nach `CoreSwitch`
  (`projects/apps/LumiViz/include/loop/TimeLane.hpp:84-106`, `include/loop/Info.hpp:28-73`), über die ganze Dauer
  bei `switchesOverTime` (`Info.hpp:72-73`). Damit wären neun Riegel (0 … 8), Scanner (0 … 6), Perkussion
  und Rotary als Schalter-Spuren darstellbar (Vermutung; nicht durchgespielt).
- Expression am Pegel hinter dem Ton gibt es für alle Kerne ohne `continuousExcitation`; für die Orgel müsste sie vor
  Sättigung und Rotary wirken (F-3 a) — also im Kern, wie bei `continuousExcitation` (Vermutung).
- Freeze je Clip (`FrozenState frozenState(loop, ClipPlace, …)`, `include/loop/Freeze.hpp:151`) — ein Zustand aus
  dem vorigen Clip (Rotor) gehört bisher nicht zum Abdruck (nicht geprüft, wie weit `frozenState` Nachbarn sieht).
- F-3 a sollte SF10 a um den Satz „Schwinger ohne Anregung haben Expression, wenn sie einen Schweller haben“ ergänzen;
  der heutige Wortlaut von SF10 a enthält ihn nicht (`docs/audio/Spielweisen_Konzept.md:211-221`).

## 5. Was LumiViz schon hat, das die Klasse nutzen kann

- **Messkette** `projects/libs/InstrumentMeasure/include/InstrumentMeasure/BuildingBlocks.hpp:11-18`: B1 Teiltöne
  (Spektrum je Registrierung, Übersprechen schmalbandig), B2 Tonhöhe YIN (Radfrequenzen M1), B3 Vibrato Rate/Tiefe/AM
  (Scanner M6, Rotor M7), B5 Einschwingen (Klick M4), B6 Modalfit, B7 Bänder über der Zeit (Perkussion M5, Horn/Trommel
  getrennt um 800 Hz). Dazu `PartialMeasurement.hpp`, `CurveDistance.hpp`, `Fitting.hpp`, `LevenbergMarquardt.hpp`,
  `HearingThresholds.hpp`, `Dynamics.hpp`.
- **Lautheit** `projects/libs/AudioCore/include/AudioCore/Loudness.hpp` (EBU R128) — für Lautheit über den Umfang
  (Wächter LP3 a) und den Pegel gegen die Standardprobe.
- **Gemeinsame Bausteine** `projects/libs/InstrumentModels/src/gemeinsam/`: `Avx`, `Skalarprodukt`, `PoleBank`,
  `Dynamics`, `RoundTrip` u. a. — für die Orgel direkt nutzbar vermutlich nur `Dynamics` (Kurve Stufe → Stärke) und `Avx`
  (Vermutung; ein Verzögerungsglied mit Interpolation gibt es dort nicht, `WaveLoop` ist für Rohre).
  `InstrumentCore`: `Pool.hpp`, `Checksum.hpp`, `Resampler.hpp`, `Curve.hpp`, `ParameterTable.hpp`.
- **Effekte am Clip** (`projects/apps/LumiViz/include/loop/Loop.hpp:495-580`): `ClipFilter`, `ClipDistortion`
  (drive, ton, mix), `ClipEcho`, `ClipHall`, `ClipSidechain`. **Kein** Drehlautsprecher, kein Chorus/Vibrato als
  Effekt. Der Hall der App könnte den Raum nach dem Rotary geben (Vermutung). F-2 a wünscht den Rotary zusätzlich als
  Baustein der Clip-Effekte für andere Instrumente.
- **Nachgebildete Orgeln:** `asset/loop/instruments/organ.lvinst` („A sine with five overtones …“, Teiltöne 0,8 / 0,5
  / 0,3 / 0 / 0,2, `level` 0,539) und `house_organ.lvinst` (vier Obertöne, Sustain 0,6, Decay 120 ms, `level` 0,802);
  beide Dateifassung 3. Gelesen von `DDdemo`, `effects_demo`, `effects_demo2`, `house_demo`, `rock_demo`,
  `genres/afrobeat|blues|reggae`, `vergleich/rock_old_new` und den Skripten `make_examples.py`, `make_genres.py`,
  `instrument_catalog.py`, `instrument_levels.py` (Suche nach „organ“ unter `asset/loop`). Wird `organ` nach F-5 a
  ersetzt, ändern sich Klang, Pegel und `loop_werte.txt` dieser Loops. Nach `hammond`, `tonewheel`, `rotary`, `leslie`
  gibt es keine Datei.

## 6. Quellen

**Unter `D/`:** `README.md` (Verweise), `ic/` (README, modell, modell-entwurf, offen, offene-fragen F-1 … F-7 alle
mit Entscheid a, quellen, aufnahmen, messplan M1–M8), `ic/recherche/2026-10-26_tonradgenerator.md`, `…_leslie.md`,
`…_aufnahmen.md` (Agentenberichte). Kein Ordner `recherche/` außerhalb von `ic/`, keine Proben, keine Herleitung.

**Externe Ablagen:** `Index_quellen.md` hat **keinen Abschnitt `tonrad`** (Systemplatte und Wechselplatte; Treffer zu
Smith betreffen andere Klassen; Hergert 2023 ist Pfeifenorgel/Akkordeon). Die Verweise in `D/README.md:12`
(`…\cmake\quellen\tonrad\`) zeigen also ins Leere. Laut `D/ic/quellen.md:3-5`, `38-41` wurden die PDFs (Pekonen 2011,
Werner 2016, Smith 2002 u. a.) nur im Cache der IC-Sitzung gelesen, nie abgelegt. `Index_samples.md` hat **keine
Klasse 11**: weder Freesound 136652/136653, Commons, Zenodo 3562442 noch die M100-Drones wurden geladen
(`D/ic/aufnahmen.md:3`, „Nichts heruntergeladen“). `Index_hoerproben.md:45`: `IC/11_tonrad`, 8 Klänge, offen.

**Belegkraft der tragenden Größen:**

| Größe | Belegkraft |
|---|---|
| Übersetzungen, Zähne, 1200 U/min | nur Bericht (Abschrift b3world, Electric Druid) — Handbuch selbst nicht gelesen |
| Radpegel Tab. V | nur Bericht, ±30 %, enthält Vorverstärker |
| 3 dB je Riegelstufe | nur Bericht (Werner & Abel, Artikel gesperrt) |
| Klick | Moro et al. (Lizenz nachgelesen, Zahlen nur Bericht) |
| Scanner 0,85 ms, 7075 Hz | **Quelle** (Werner et al. 2016, selbst gelesen) |
| Scanner 6,87 Hz, V1–V3 | nur Bericht (Handbuch) |
| Weiche 800 Hz, 12 dB/Okt. | mehrfach belegt (Bericht und Schaltplan) |
| Rotor-Drehzahlen | Nutzermessung (Wiki), nur Bericht |

**Lücken — Größen ohne Quelle:** Übersprechen in dB (nicht gefunden); Perkussionszeiten (Bonedo „ca.“ gegen setBfree
×4; Hersteller nicht gefunden); Pegel soft/normal und das „+50 %“ von fast; Absenkung R1; Kennlinie und Frequenzgang
von Vorverstärker und Schweller (nicht gefunden); Bereich −36 dB; Sättigung 1,2; Rotor-Zeitkonstanten Hoch/Aus (Herrera
ohne Werte); Hornradius (0,18 / 0,2 m geschätzt), Trommel-Weg 0,1 m, Richtwirkung 0,45, AM-Tiefe 0,25; Gehäuse,
Mikrofone; Chorus-Mischung 50 %; Filter der Räder in Zahlen (Bauteile bekannt, Frequenzgang nicht gerechnet);
Klangfarbe je Zugriegel einzeln (keine freie Aufnahme, HamOrg ohne Lizenz); Verstärker des Leslie.

## 7. Risiken und offene Fragen für einen Teilplan (nach Gewicht)

1. **Rechenweg Clip fehlt in LumiViz** (Gewicht: Architektur). Die Vorlage rechnet die Orgel nur über den ganzen
   Clip; `ComputePath::Clip` ist nur ein Name (4.). Ohne ihn kann weder die Phasengleichheit noch die Einzeltrigger-
   Perkussion noch der Rotary über die Passage entstehen. Dazu: Zustand des Rotors über Clips (F-2 a) gegen Freeze je
   Clip, Vorhören einzelner Töne im Editor, Tonspeicher je Clip statt je Note. Offene Frage: gehört der Clip-Weg (31e)
   vor die Klasse 11 als eigene Stufe?
2. **Lautheit über den Umfang vermutlich weit über 15 LU** (Gewicht: wie bei den bisherigen Klassen). Aus Tab. V im
   Code (`V/Orgel.cpp:40`) abgeleitet: 8′ an C2 liegt auf Rad 13 (≈ 14,7 V), an C7 auf Rad 73 (≈ 0,9 V) — rund 24 dB
   Amplitude ohne Taper und ohne Vorverstärker-Ausgleich. Wie viele LU das am Ton sind (Gehörkurve, Registrierung,
   Rotary), ist **nicht gemessen**. Dazu die geklemmten Tasten außerhalb 36–96 (2.9).
3. **Fast alle klangprägenden Größen ohne Quelle oder Messung** (6.): Rotary-Zeitkonstanten, Radius, Richtwirkung,
   AM, Übersprechen, Perkussionszeiten (Faktor 4 strittig), Schweller und Sättigung. Freie Daten gibt es nur für den
   Rotor (CC0-Hochläufe, Zenodo 3562442) und Dauerklänge (M100); für den Generator je Zugriegel nichts.
4. **Weiche mit Kerbe bei 800 Hz** (2.7, Herleitung aus dem Code) — am Ton prüfen; ggf. Pegel der Zweige
   physikalisch getrennt (zwei Quellen mit Weg) statt gleichphasiger Summe.
5. **Expression und Schalter nicht auf der Spur** (4.): Schweller als Kurve im Kern vor Sättigung und Rotary,
   Perkussion/Scanner als Schalter (F-4 a), Registerwechsel als gezogener Riegel statt Sprung.
6. **Ersatz von `organ` / `house_organ`** ändert neun mitgelieferte Loops und zwei Skripte (5.); ob `house_organ` das
   Vorbild trifft, hängt laut F-5 a an einer Hörprobe.
7. **Vereinfachungen mit hörbarer Folge (Vermutung):** Scanner ohne LC-Kette (Welligkeit, Lesart der Tiefe 2.5),
   Rotary mono ohne Gehäuse, keine Radfilter (Oberwellen der Räder 44–91), kein Unter- und Pedalmanual (Räder 1–12
   ungenutzt), Loslassen ohne Prellen.
8. **Rechte:** Handbuch-Zahlen nur als Fakten, setBfree GPL (kein Code), Werner/Abel-Patent US10199024B1 (Modalidee,
   von der Vorlage nicht benutzt), Markennamen (F-7 a).

**Zuerst am Ton messen** (an der Vorlage, so wie sie ist, vor dem Teilplan; Reihenfolge nach Gewicht):
1. Jede Taste 36–96 einzeln mit `organ` und `house_organ` (ohne/mit Rotary): Lautheit je Taste (Spanne, größter
   Sprung), Stille, NaN, Spitze; dazu MIDI 30 und 100 (Klemmen).
2. Tonhöhe je Taste gegen die Cent-Tabelle (B2) — der einzige gut belegte Prüfstein (M1).
3. Spektrum am Ausgang mit Rotary langsam, stehend und ohne: Tiefe der Kerbe um 800 Hz.
4. Perkussion: Abklingen der 2⅔′ in Zahlen (−60-dB-Zeit) gegen 250/900 ms und 1/4 s.
5. Scanner V1–V3/C1–C3: Rate und Tiefe mit B3 (Lesart ±1,5 % gegen 1,5 % insgesamt).
6. Rotor: Hochlauf und Auslauf beider Rotoren mit B3/B7 über Bandpässe um 800 Hz; später gegen die CC0-Hochläufe (M7,
   Download nach Freigabe).
7. Sättigung: Spitze und Lautheit eines vollen Akkords mit 888888888 bei Schweller 1 gegen 0,5.
8. Rechenzeit gegen die Zahl der Noten im Clip (2.9), unter Release-clang mit Taktprobe.
