# InstrumentMeasure — Messkette und Setzen

> **Version:** 0.42.0  
> **Datum:** 2026-12-31  
> **Typ:** CppModuleDoc  
> **Status:** gebaut (Stufe 34e; 34f Stimmen; 34g der Stimmer der Klasse 4; 34j der Stimmer der Klasse 10; 34k der Stimmer der Klasse 2, Rechenfassung 2; 34m das Messen, der Stimmer und der Prüfstand Anblasschwelle der Klasse 7; 36 der Stimmer der Klasse 3; 37 der Stimmer der Klasse 8)  
> **Modul:** InstrumentMeasure (STATIC, `projects/libs/InstrumentMeasure`)  
> **Namespace:** `lumi::measure`, das Setzen in `lumi::measure::fitting`, der Entwurf des Umlauf-Filters in `lumi::measure::umlauf`  
> **Abhängigkeiten:** InstrumentCore, InstrumentModels (seit 34g: der Stimmer rechnet den Stab unmittelbar — Richtung
> BK1 a), AudioCore (PUBLIC), Standardbibliothek; kein Qt, kein `windows.h`  
> **Zielgruppe:** Entwickler  
> **Sprache:** Deutsch

---

## 1. Zweck

Messen am Ausgang eines Tons und Setzen der Werte eines Kerns gegen gemessene Ziele. **IK2-2 a** (Patrik S173,
`docs/audio/Instrumente_IC_Konzept.md` §5): je Baustein die reichere Fassung als die eine Quelle — die Messkette ist der
LumiViz-Stand (aus den Unit-Tests gezogen), dazu die Bausteine B1–B8 und `fitting` aus IC; Richtung App → Messung →
Kern. Der Name nach **KN1 a**. In 34e hängt die Bibliothek nur an `InstrumentCore` und `AudioCore` (ME1 a), nicht an
`InstrumentModels`: was ein bestimmtes Instrument misst (die Flügel-Suche), bleibt beim Aufrufer und liefert dem
Setzen sein `Model` (ME3 a). Seit 34g hängt sie auch an `InstrumentModels`: die Stimmer rechnen die Kerne unmittelbar. Jede Übernahme steht im
[Übernahme-Journal](../../../../apps/LumiViz/docs/modellierung/anbindung-ic/Uebernahme_Journal.md) (J19 ff.).

## 2. Bau

- `Solution.json`: STATIC, `compile_options` nach E1 a (IK2-5 a) wie die Schwestern — MSVC `/fp:precise`, clang/gcc
  `-ffp-contract=off -fno-fast-math`, **PRIVATE**. Deshalb wird in den `.cpp`-Dateien gerechnet; in den Köpfen stehen
  nur Deklarationen, Vorgabewerte, kleine Zugriffe und Konstanten (34e-1: 98 Funktionen und zwei Klassen aus den
  Köpfen der Tests in die `.cpp` gezogen, die Rümpfe wortgleich).
- `src/Source.cmake` nennt Quellen **und** Köpfe (sonst fehlen sie im Paket).
- Paket `package_instrumentmeasure` → `out/package/instrumentmeasure-v<ver>.zip`: verlangt die Ziele `InstrumentCore`,
  `InstrumentModels` und `AudioCore` (deren Pakete zuerst einbinden).

## 3. Schnittstellen

| Kopf | Inhalt |
|---|---|
| `PartialMeasurement.hpp` | ein Ton ohne Qt: Teiltöne, Inharmonie B, Abklingen (zwei Stufen, Schroeder), Schwebung, Hüllkurve vorwärts, Terzpegel, Phantome; `miss` gegen `lumi::core_models::Fft` |
| `GrandPianoMeasurement.hpp` | die Aufnahme *Salamander* (Tasten, Ebenen, Dateien), Messung je Ton und Kanal, Verdichten, die Dateien `salamander_*.txt`, Ziele und Toleranzen (ZF4 a) |
| `StructureMeasurement.hpp` | ein Teilton an der Struktur des Ziels (zwei Geraden mit Knick, Schwebung bei der Frequenz der Struktur) |
| `CurveDistance.hpp` | Abstand zweier Abklingkurven und ihrer Schwebung (RV1 a) |
| `TargetSum.hpp` | Vergleich je Größe mit Untergrenze der Toleranz (UG1 a), Residuen, Summe je Taste, Berichte |
| `HearingThresholds.hpp` | die Hörschwellen je Größe aus `werte/hoerschwellen.txt` (HW1 a), hörbar getroffen (HW2 a) |
| `Probe.hpp` | Berichte lesen, eindeutig über Startpunkte, Vorzeichentest mit Holm, Ausreißer (HW2 a–HW4 a; bis S176 `Probe7512`) |
| `LevenbergMarquardt.hpp` | `Matrix` und `solve` seit 0.8.0 aus `InstrumentCore/Ausgleich` (per `using`); LM mit Grenzen, einfach und je Block (7.5.10, 7.5.12 A2/A3); Endregel nach ME4 a: auch der letzte kleine Schritt wird ausgewertet und genommen, wenn er senkt |
| `NelderMead.hpp` | Nelder–Mead (Werkzeug) |
| `Bausteine.hpp` | aus IC: B1 Teiltonverfolgung, B2 Tonhöhe (YIN), B3 Vibrato, B4 Rest, B5 Einschwingen, B6 Modalfit (ESPRIT), B7 Bänder über der Zeit, B8 Gleiten; `amplitudesAt` (Messung an der Struktur des Bezugs, L4) |
| `Samples.hpp` | aus IC, allgemein: die Wurzel lokaler Aufnahmen aus einer Umgebungsvariable (Name vom Aufrufer), `SHA256SUMS` lesen, Dateien prüfen |
| `Cancellation.hpp` | 31g: das Abbruchsignal der Stimmer (`CancelScope`, `checkCancel`, `parallelCancellable`) — geprüft je gerechnetem Ton, beim Umlauf-Filter je Schritt des Optimierers; ohne Signal rechnet alles wie bisher |
| `ToneBarTuning.hpp` | 34g (KS2 a, KS3 a), aus IC: der Stimmer des Kerns `bar` — `toneBarPartnerLevel` (IC `setzePartnerAbstrahl`), `toneBarBowWindow` (IC `stimmeBogen`), `toneBarPlayingHz` (die Tonhöhe des gestrichenen Tons, YIN; in IC im Kern gemessen) |
| `ReedTuning.hpp` | 34j: der Stimmer des Kerns `freeReed` — je Taste f₀ am mittleren Druck an den Nulldurchgängen der Auslenkung (`measureReedKey`, `tuneReed`, ZV5 a), der Bend über das Ventil (`measureBend`, ZV8 a), der Windbereich als Prüfgröße (`measureWindRange`), die Stärke je Stufe (`toneLoudness`, `measureDynamics`; auf 0,05 LU eingegabelt, ZV10 a) und der Nachklang (`measureTail` über `kTailHold` × `kTailStrengths`, ZV13 a), in einer zweiten Runde mit der gestimmten f₀ aller Noten; `reedTuning`, `reedTuner()` (in `tuners()`) |
| `BrassMeasurement.hpp` | seit 0.18.0 (34m-7e): die Messkette am Kern `lipReed` — seit 0.19.0 (34m-7f) `measureRun` (`BrassRun`: endlich, steht, Grundton, Hub, Kessel, Einschwingen, Pegel in den letzten 0,6 s; geteilt von Stimmer, Wächter und Messfall); `fundamentalAtEnd` (FFT 2^14, ueber die Phase nachgeschaerft, Teiler 2 / 3), `brassSoundPressure` (Pegel in 1 m am Ausgang des Kerns nach LR26 a: unbewertet, A, K, Schwerpunkt), `thresholdAtTone` (Wachstum am erwarteten Ton, Kessel ohne Mittelwert, Hann; Raster in ln P und Halbierung; am Alphorn 12 s nach §10.2); aus den Proben S252 und dem Test 34m-7b gezogen, der Stimmer misst damit |
| `BrassTuning.hpp` | seit 0.17.0 (34m-7d) der Stimmer der Rechenfassung 2: je spielbare Taste Register und Zug bzw. Griff aus der Analyse an der Impedanz im Kern, die Lippe je Staerke im Kennfeld, die Schwelle an der gestimmten mf-Lippe (BS2 a), das Ende der Kennlinie als erster Abfall (`blowingEnd`); `brassTuning(spiel, onlyKeys, bericht)` mit `BrassKeyReport`, `BrassStrengthReport` (der Stimmer aus IC entfaellt); 34m-2, aus IC: das Messen am Kern `lipReed` (`BrassTone`: Tonhoehe der letzten Note mit YIN 25 … 2000 Hz, schwingt, Schwankung des Kessels ueber dem Blasdruck) aus den inneren Groessen `BrassInner` (`measureBrassTone`), mit Rechnen (`measureBrass`, `measureBrassControlled`); seit 0.14.0 (34m-3) der Stimmer: `brassTuning` (IC `voice` wortgleich, die Noten auf dem Pool, aus dem ungestimmten Spiel), `BrassTuning`, `brassTuner` in `tuners()` |
| `BlowingThreshold.hpp` | seit 0.16.0 (34m-7b, LR28 a) an der Rechenfassung 2: die Impedanz im Kern aus der Schleife bzw. dem modalen Resonator ohne Takt der Kopplung, der Lauf mit festem Druck ueber `BrassController::pressurePa`, die Lippe mit dem Gesetz des Ruhespalts (`LipLinear::gapExponent`); seit 0.15.0 (34m-4): der Prüfstand Anblasschwelle am Kern `lipReed` — die lineare Stabilitätsanalyse aus der Probe S246 (`thresholdAt`, `thresholdPerPeak` auf einem `AdmittanceGrid`; erweitert um den Gleichanteil Z(0)), das Raster der genauen Bohrung mit Kessel (`gridOfBore`), die Impedanz, die die Lippe im Kern sieht (`loopImpedance`: Antwort der Schleife auf einen Flussimpuls, mit und ohne den Takt der Kopplung), die Schwelle des Kerns im Zeitbereich (`coreThreshold`: Wachstum im Kessel zwischen 0,30–0,60 und 1,20–1,50 s, Raster und Halbierung in ln P), nach dem Mass des Stimmers (`tunerThreshold`), ein Lauf bei festem Druck (`coreRun`) und der Verlauf des Kessels (`cupContour`) |
| `PluckTuning.hpp` | 34k-7d-3, 34k-7d-4: der Stimmer des Kerns `pluckedString` (`pluckTuner`, stimmt `loopFilterTable` — je Taste `designRoundTripPerKey`, je Saite `designRoundTripPerString`, seit 0.12.0 an der Harfe dazu je Saite und Pedal `designRoundTripPedals`, PD4 a); der Teil nach IC (`delayFactor`, `messeZupfSumme`, `zupfLaufzeit`) ging mit Rechenfassung 1 (ZB1 a, S224) |
| `BowTuning.hpp` | seit 0.36.0 (36-7): der Stimmer des Kerns `bowedString` — `measureBowing` (ein Ton am Steg: eine Gleitphase je Periode, Pegel gegen die ideale Helmholtzbewegung, Zeit bis zur Tonhöhe, Lautheit), `tuneBowKey` (größte Stärke, die hält und anspricht, und der Weg bis pp ohne Lücke: lauter nie weiter vom Steg, die Mitte zwischen zwei Stärken spricht auch an), `tuneBowKeys`, `pathsFrom`, `bowTuner`; `BowWay` wählt seit 0.37.0 den Weg (*Tasto*, mit Dämpfer, beides); seit 0.38.0 `measureSpiccato`, `tuneSpiccatoKey`, `tuneSpiccatoKeys`, `spiccatoFrom`; `oneSlipPerPeriod`, `timeToPitch`, `longestAttack` (BO4 a) |
| `ReedPipeTuning.hpp` | seit 0.39.0 (37-7f): der Stimmer des Kerns `reedPipe` — `measurePipeTone` (ein Ton: Register, Tonhöhe, Lautheit, Teiltöne, Unruhe, Einschwingen), `measureAirFlow` (seit 0.41.0: der mittlere Fluss durch den Spalt am gehaltenen Ton), `measurePipeSlur` (seit 0.40.0: zwei gebundene Noten, die zweite wie ein Ton, dazu Ankunft und Pegeleinbruch), `searchReedPipe` (Lippe und Blasdruck je Taste, gegen die Ziele in der Tafel; am Ende jede Spielweise, die unsicheren Tasten suchen allein weiter), `settleReedPipe` (Stimmkorrektur, Stärke je Stufe, Dynamik, Ausklang), `reedPipeTuner`. 4 bis 18 min je Instrument, unabhängig von der Zahl der Threads |
| `RoundTripDesign.hpp` | 34k-7c (UL1 a–UL3-1 a, ZK1 a): der Entwurf des Umlauf-Filters — `designPerKey` (Harfe, Cembalo: Glieder Thiran 5, 3, 1, Biquads der Reihe nach, bis UL2 a hält) und `designPerString` (Gitarre, Laute, Oud: Kette als Legendre-Reihe 3. Grades in der Lage, Stützstellen an Bünden und auf halbem Weg, vier Starts, Prüfung an fremden Stellen), `rate`, `filterAt`. Verlust nach Bank & Välimäki (Cepstrum, Gleichungsfehler, Zähler über LSI → LDP → NNLS mit Betrag ≤ 1, Spektralfaktor), Kette nach Abel & Smith, angepasst wie scipy `least_squares` (trf, `x_scale="jac"`). Übertragen aus den Proben S204 / S205; Abweichungen: eigene SVD (einseitiges Jacobi-Verfahren), die Nebenbedingung |H| ≤ 1 auch zwischen den 4097 Stellen (Austausch auf 65 537 Stellen; eine doppelte Nullstelle am Einheitskreis im Spektralfaktor zusammengelegt), im LDP Spalten auf Länge 1 und die Schwelle je Nebenbedingung in Einheiten von |H|² (an Polen nahe am Einheitskreis sonst |H| 1,0028 bis 17), eigener Zufall statt numpy; bei Rangverlust (ein Logit-Parameter an der Grenze) der Schritt kleinster Norm mit α = 0 und die Logit-Parameter auf ±40 gehalten (TK2 a; scipy rechnet dort α < 0, S220 Cembalo T73). RZ2 a (S221): `DesignOptions::rankLoss` (`SmallestNorm` = TK2 a, Vorgabe; `LikeScipy` nur für die Gegenprobe), je Entwurf ein `ComputeEffort` (Läufe, angenommene und verworfene Schritte, Auswertungen, Ableitungen, SVD, Rangverluste, Zeiten je Teil). Seit 0.7.0 (34k-7d-3) erbt `TableString` die Tafel von `core_models::umlauf::StringTable`; das Glied am Grundton, Raster, `sigmoid`, `legendre` kommen aus `InstrumentModels/gemeinsam/Umlauf` (der Kern rechnet zur Laufzeit dasselbe) |
| `Fundamental.hpp` | 34k-3: der Grundton aus den Teiltönen als zweite, von YIN unabhängige Tonhöhenmessung (`fundamentalFromPartials`: Spitzen je Teilton an der gemessenen Tonhöhe, das Gesetz der steifen Saite f_k = k·f₀·√(1 + B·k²) als gewichtete Gerade, zwei Durchgänge) |
| `Dynamics.hpp` | seit 0.21.0 (34m-8, BD1 a–BD3 a): `measureDynamics` — aus dem Pegel einer Taste über der Stärke die Kurve, die Dynamik und die Stärke je Stufe −2 … −20 dB; gemeinsam für Zunge und Blech |
| `Stimmen.hpp` | 34f-3 (IK2-10 a, IK2-11 a): `Tuner` je Kern (seit 34g mit den Namen der zu stimmenden Werte, in Reihenfolge — KS2 a), `tuners()` (die eingebauten; seit 34g `bar`), `tuneAndNormalize` (die veralteten gestimmten Werte neu, Abdrücke merken, Bezug über `normalizeByTable`), `staleValues` (ohne Rechnen), `referenceStale`; das Programm `InstrumentTuneTool` schreibt die Datei; `TunedValues` trägt seit 0.6.0 je Name einen `core_models::Value` (Kurve oder Liste, ZK1 a) |
| `Slur.hpp` | seit 0.31.0 (34m-10h-1): der Übergang zwischen zwei gebundenen Noten — `measureSlur` (Mulde, Zeit unter −10 / −20 dB und `breaksOff()`, Ankunft der zweiten Tonhöhe, Spitze, größter Schritt von Takt zu Takt, beide Dauertöne) und `measureEnd` (die Note allein zum Vergleich); Pegel am abgestrahlten Schall, Tonhöhe am Kesseldruck; aus der Probe `2026-12-20_S294_bindung_auswertung.py` |
| `SustainedTone.hpp` | seit 0.23.0 (34m-10d-3): ein gehaltener Ton wie im Messbericht S279 — das gehaltene Fenster und der Boden (`heldWindow`), Schwankung von Tonhoehe (B2, Cent, Baender 0–2 / 2–8 / 8–20 / 20–100 Hz) und Pegel (50-ms-Rahmen, Huelle in Baendern), das Geraeusch zwischen den Teiltoenen als Kamm gegen den ganzen Ton in Baendern und Oktaven, wahlweise gegen den Boden (`measureSustainedTone`, `noiseInComb`, `floorPerBin`, `effectivePerBand`); aus der Probe `2026-12-16_S279_at1_messung.cpp` uebernommen |
| `Fitting.hpp` | aus IC: `fitting::set` (Gruppen, Messgrößen, `Model`; L7–L18), `cut`, `waviness`, `smoothness`, `fitMultiStart`, `unique`, `probe`, `asKeys`; innen das LM je Block; Schritt und Ende je Parameter, Beobachter je Iteration und Startzustand (ME3 a) |

### 3.1 Das Setzen

Gesucht wird im normierten Raum u ∈ [0, 1] je Parameter (linear oder logarithmisch). Eine Gruppe (eine Note, eine
Taste) ist ein Block des LM: eigenes λ, eigene Annahme, eigenes Ende; alle Auswertungen einer Runde laufen auf einem
Pool (`core_models::parallelPer`). Das `Model` des Aufrufers rechnet deshalb **ohne eigenen Pool** — `parallelPer` verschachtelt
sich nicht. Vor dem Lauf: L9 (wirkungslose Parameter fest), L11 (verrauschte Spalten melden), L12 (wellige zuerst
eindimensional, außer zwei Träger derselben Wahrnehmung, L16); im Lauf A3 (kein Schritt ohne Wirkung, je Iteration neu).
Das Ergebnis ist ein Vorschlag (L18).

## 4. Tests

- `test_PartialMeasurement.cpp`, `test_CurveDistance.cpp`, die Salamander-Fälle (`test_LoopSalamander*.cpp`) — die
  Messkette; **Wächter:** `LUMIVIZ_SALAMANDER=<Folder>` misst die Aufnahme neu, `salamander_*.txt` ohne Diff.
- `test_InstrumentMeasure.cpp` — `*InstrumentMeasure 34e*`: die Bausteine B1–B8, `amplitudesAt`, Zielformat, Samples
  (Fälle aus IC `test_messung.cpp`, mit deren Grenzen); seit 34g auch „B6 Modalfit am Modell“ am Xylophon.
- `test_InstrumentMeasureFitting.cpp` — `*InstrumentMeasure 34e Set*`: die zehn Fälle aus IC `test_setzen.cpp`.
- `test_InstrumentTuning.cpp` — `*Instrument Stimmen*`: am Prüfkern `testTuned` Stimmen, Abdruck, Bezug, rot bei veralteter
  Stimmung und verstelltem Bezug; die Reihenfolge gestimmter Werte (34g, KS2 a); der Wächter über die mitgelieferten
  `.lvinst` (seit 34g neun Stabspiele mit gestimmten Werten und Bezug). Der Stimmer `bar` selbst: `test_InstrumentModelsToneBar.cpp`.
- `test_InstrumentModelsBrass.cpp` — `*34m-7d*`: der Stimmer an je zwei Tasten je Instrument (pp, mf, ff auf ±10 Cent,
  der Ton ueber den Kern im mf); der Messfall ueber den ganzen Umfang `LUMIVIZ_34M7D_MEASUREMENT=<datei.md>`
  (`LUMIVIZ_34M7D_ONLY=trombone,trumpet,alphorn`, alle drei rund 2½ min); `*34m-7e*`: der Waechter „jede Taste des Umfangs
  spricht an“ (WB1 a: stimmt jedes Instrument durch `brassTuner`, spielt jede Taste bei pp, mf, ff ueber den Kern, die
  bekannten Abweichungen mit Wert, rot bei verstimmter Lippe; rund 3 min; vergleicht die Stimmung Bit fuer Bit mit
  `werte/blech_ic.txt`); `*34m-7f*`: die Abdruecke aus `werte/blech_ic.txt` Bit fuer Bit (neu schreiben mit
  `LUMIVIZ_BRASS_REFERENCE_WRITE=1`, rund 3 min) und der Messfall der Zielgroessen `LUMIVIZ_34M_MEASUREMENT=<datei.md>` (43 s).
- `test_InstrumentMeasureBlowingThreshold.cpp` — `*34m-7b*`: Analyse und modaler Resonator gegen die Probe S252 am Alphorn, die Impedanz im Zeitschritt gleich der des Kerns (der Kern gegen die Analyse steht in `test_InstrumentModelsBrass.cpp`).
- `test_InstrumentMeasureRoundTrip.cpp` — `*34k-7c*`: der Entwurf des Umlauf-Filters (`RoundTripDesign`), Rechenaufwand und Schalter Rangverlust (RZ2 a); Messfall `LUMIVIZ_34K7C_MEASUREMENT`.
- `test_InstrumentModelsPluck.cpp` (der Grundton aus den Teiltönen), `test_InstrumentModelsPluckReference.cpp` (`PluckTuning`, Schreiber der Tafel `LUMIVIZ_PLUCK_ROUND_TRIP_WRITE`), `test_InstrumentModelsReed.cpp` (`ReedTuning`, alle vier mit `LUMIVIZ_34J_TUNE=1`), `test_InstrumentModelsBrassSlur.cpp` (`Slur`), in `test_InstrumentModelsBrass.cpp` der Wächter `*34m-10d-3*` (`SustainedTone`).
- `test_InstrumentModelsBow.cpp` — `*36-7*the tuner*`: `BowTuning` stimmt eine Taste wie in `werte/bow_path.json` und hält auf das Signal an.
- `test_InstrumentMeasureReedPipe.cpp` — `*37-7f*`, `*37-7g*`, die Wächter der Spielweisen `*37-8a*` (gebundene Paare), `*37-8b*` (nach *Slide* und Triller), `*37-8c*` (Zunge und Klang) und `*37-8d*` (Luftfluss je Taste): `ReedPipeTuning` zweimal gleich, Abbruch auf das Signal, das Nachstellen gegen `werte/reed_pipe.txt`; Wächter „jede Taste spielt ihr Register“; die Schwellen aus 37-1 mit bekannten Abweichungen; Ausgabe je Rate; Abdrücke. Schreiber `LUMIVIZ_REED_PIPE_WRITE=<name>,…|all`, `LUMIVIZ_REED_PIPE_KNOWN_WRITE=1`, `LUMIVIZ_REED_PIPE_FINGERPRINT_WRITE=1`, Messfall `LUMIVIZ_37_7F_MEASUREMENT=<datei.md>`.
- `test_LoopSalamanderSearch.cpp` — LM einfach und je Block (7.5.10, 7.5.12); die Flügel-Suche über `fitting`
  (`LUMIVIZ_75_SEARCH2`, mit `…_ITERATIONEN` für eine kurze Probe).

## 5. Changelog

| Version | Datum | Änderung |
|---|---|---|
| 0.41.1 | 2026-12-31 | Session 326 (37-8f, nur Doku). §4: die Wächter 37-8b bis 37-8d. |
| 0.42.0 | 2026-12-31 | Session 326 (37-10). `ReedPipeTuning`: `searchReedPipe` stimmt auf Wunsch nur einzelne Tasten (`only`). |
| 0.41.0 | 2026-12-31 | Session 326 (37-8d). `ReedPipeTuning`: `measureAirFlow`; `settleReedPipe` misst die drei Kurven des Luftflusses. |
| 0.40.0 | 2026-12-31 | Session 326 (37-8a). `ReedPipeTuning`: `measurePipeSlur`, `PipeSlur`. |
| 0.39.0 | 2026-12-31 | Session 326 (37-7f). `ReedPipeTuning` neu, eingetragen in `tuners()`. Die übrigen Stimmer unverändert. |
| — | 2026-12-30 | Session 323 (36-12), nur Doku: Kopf mit dem Stimmer der Klasse 3. |
| 0.38.0 | 2026-12-28 | Session 321 (36-8d, BO29 a). `BowTuning`: das Spiccato je Saite und Taste (Kraft, Geschwindigkeit, Vorlauf). Die Wege unverändert. |
| 0.37.0 | 2026-12-28 | Session 321 (36-8c). `BowTuning`: Wege für *Tasto* und Dämpfer (`BowWay`); sie beginnen an der größten Stärke des normalen Wegs derselben Taste. Der normale Weg unverändert. |
| 0.36.0 | 2026-12-28 | Session 319 (36-7). `BowTuning` neu; `Tuning`: ein Stimmer, dessen Werte vom Körper am Steg abhängen, bekommt ihn mit (`Tuner::tuneAtBridge`, letzter Parameter von `tuneAndNormalize`). Die übrigen Stimmer unverändert. |
| 0.35.0 | 2026-12-27 | Session 314 (36-4). `RoundTripDesign`: (1) eine fallende Phase schließt eine Lage nur noch im Bereich der zählenden Teiltöne aus (Cello C, G: Nullstelle des Verlustfilters bei 17 kHz, über 80 dB je Umlauf); (2) nimmt sich die Kette mehr Laufzeit, als der Umlauf hat (Kontrabass A, E), rechnet die erste Stufe noch einmal mit einer Mindestlaufzeit für das Glied; (3) die vier Starts einer gebundenen Tafel laufen nebeneinander, `secondsFitting` zählt sie zusammen. Laute, Oud und Cello D geben dieselben Tafeln wie vorher. |
| 0.34.0 | 2026-12-27 | Session 314 (36-4). `RoundTripDesign`: `DesignOptions::degree` (1 … `kDegreeMax` = 9, Vorgabe 3) — der Grad der Reihen über die Lage in `designPerString`; die Streicher brauchen über 24 Lagen Grad 4. Mit der Vorgabe rechnet der Entwurf wie 0.33.0. |
| 0.33.0 | 2026-12-22 | Session 304. `ZupfStimmen` stimmt auch `fourFootFilterTable` (die Saiten des 4′ am Cembalo) und rechnet nur die gefragten Tafeln. |
| 0.32.0 | 2026-12-21 | Session 302 (31g). `Abbruch`; `stimmeUndNormiere` nimmt ein Abbruchsignal, bei Abbruch bleiben die Werte und `StimmBericht::abgebrochen` ist gesetzt. |
| 0.31.1 | 2026-12-21 | Session 299 (34l-4, Doku; Bibliothek 0.31.0). Abgleich mit dem Code und `Solution.json` zum Abschluss der Stufe 34: §3 `Grundton.hpp` und `Dynamik.hpp`, im Kopf der Namensraum `umlauf`, §1 und §2 mit `InstrumentModels` (seit 34g), §4 die Tests der Stimmer und Messketten der Klassen 2, 7, 10. |
| 0.31.0 | 2026-12-20 | Session 295 (34m-10h-1). Neu `Bindung` (`messeBindung`, `messeEnde`) aus der Probe S294; gleiche Läufe geben dieselben Zahlen wie dort. |
| 0.30.0 | 2026-12-19 | Session 293 (34m-10g-3). `Anblasschwelle` und `BlechStimmen` lesen die Luft über `BlechSpiel::luft()`; mit den Werten der Vorlagen (Rechenfassung 4 des Kerns `lipReed`) wirken Deckel, Zugregel und Register aus 0.29.0. |
| 0.29.0 | 2026-12-19 | Session 292 (34m-10g-2d). `Anblasschwelle`: `LippeLinear::querRundung` (das Gesetz aus `kern::blech::querGesetz`). `BlechStimmen`: Deckel des Blasdrucks (`BlechSpiel::druckHoechstPa`, BF2 a) für mf, ff und das Ende der Kennlinie; Zugregel (`zugZugabe`, `zugLageCent`): der Zug vom Tal der Schwelle aus länger, solange S höchstens um den Anteil steigt. Register mit zwei Schwingungen an der festen Bohrung: die nächste Spitze statt der unter dem Ton. Ohne die Felder und mit einer Schwingung stimmt alles wie vorher. |
| 0.28.0 | 2026-12-18 | Session 291 (34m-10g-2e, LQ1 a). `Anblasschwelle`: `LippeLinear::querBeiHz`, `querExponent`, `querHoechstens` — `schwelleBei` rechnet mit a₂(f_L) wie der Kern; `lippeAus` übernimmt die Werte des Spiels; 0 Hz = fest wie bisher. |
| 0.27.0 | 2026-12-18 | Session 288 (34m-10g-2b, als Probe vor der Vorlage). `Anblasschwelle`: `LippeLinear::masseBeiHz`, `masseExponent` — `schwelleBei` rechnet mit µ(f_L); 0 Hz = fest wie bisher (Bit für Bit). |
| 0.26.0 | 2026-12-18 | Session 287 (34m-10g-2a, LF1 a). `Anblasschwelle`: `LippeLinear::luft` (die Dichte am Spalt; `lippeAus` nimmt die des Spiels), `rasterDerBohrung` und `schleifenImpedanz` rechnen mit `BlechSpiel::luft`; `BlechStimmen`: das Nachstellen des Zugs mit der Schallgeschwindigkeit des Instruments. Mit der Vorgabe (20 °C) Bit für Bit wie vorher. |
| 0.25.0 | 2026-12-18 | Session 286 (34m-10g Stufe 1, LB1-1 a). `Anblasschwelle`: die Analyse mit der zweiten Schwingung der Lippe — `LippeLinear::querStaerke` (0 = ohne), `querVerhaeltnis`, `querGuete`; `schwelleBei` rechnet K = K₁ − a₂·K₂ (A = −Im Y / Im K muss positiv sein: mit zwei Schwingungen auch bei träger Last), das Gleichgewicht mit dem statischen Schließen der zweiten; `lippeAus` reicht die Werte des Spiels durch, der Stimmer nimmt sie darüber mit. Mit Stärke 0 rechnet alles wie 0.24.0. |
| 0.24.0 | 2026-12-17 | Session 282 (34m-10f-5, ST1-2 a). `BlechMessung`: `tonhoeheNahe` (die staerkste Linie ±150 Cent um ein bekanntes Ziel, nachgeschaerft auf 0,05 Cent; `grundtonAmEnde` sprang an tiefen Toenen auf Oktaven und Obertoene). `BlechStimmen`: die dritte Runde `lippenAnteil` / `lippenAnteilKurve` — der Anteil eines Versatzes der Lippe (±10 Cent, `kLippenAnteilMessCent`) am gespielten Ton je Taste bei mf, gestimmte Kurve `lipPitchShare`; allein veraltet misst der Stimmer nur sie, mit den gestimmten Kurven der Werte. |
| 0.23.0 | 2026-12-16 | Session 279 (34m-10d-3). Neu `Dauerton`: die Messkette des Messberichts S279 (Schwankung und Geraeusch im gehaltenen Ton) aus der Probe uebernommen; der Waechter 34m-10d-3 misst damit. |
| 0.22.0 | 2026-12-14 | Session 273. 34m-9: `blechStimmer` gibt den gestimmten Kurven die Quelle `lumiviz` (WZ1 a, wie `ZungeStimmen`; ohne sie brach `make_instrument_credits.py` ab); C4456 in `BlechStimmen.cpp` behoben (`anschlag` statt `a`); `_CRT_SECURE_NO_WARNINGS` fuer `Samples.cpp` (WN1 a). |
| 0.21.0 | 2026-12-14 | Session 272 (Bibliothek 0.21.0, 34m-8, BD1 a–BD3 a). Neu `Dynamik` (`messeDynamik` aus einer Messung des Pegels ueber der Staerke: Kurve, Dynamik, Staerke je Stufe auf 0,05 dB — bis S272 die Messung der Zunge in `ZungeStimmen`). `BlechStimmen`: `dauertonPegel` (BD2 a) und eine zweite Runde mit allen gestimmten Kurven — Staerke je Stufe und `dynamicRange` je Taste. `ZungeStimmen`: `messeDynamik` ueber die gemeinsame Messung (Werte gleich), dazu `dynamicRange`. |
| 0.20.0 | 2026-12-13 | Session 271 (Bibliothek 0.20.0, 34m-8). `BlechStimmen` misst die groesste Oeffnung der Lippe je Staerke (LR16 a), das Ende der Kennlinie mit offenem Beginn und den Nachklang im pp bis −60 dB (BW4 a). |
| 0.19.0 | 2026-12-13 | Session 270 (Bibliothek 0.19.0, 34m-7f). `BlechMessung::messeLauf` (`BlechLauf`): die Messung eines Laufs aus dem Stimmer in die Messkette gezogen; Stimmer, Wächter und der Messfall 34m-7f messen damit (Werte gleich). |
| 0.18.0 | 2026-12-13 | Session 270 (Bibliothek 0.18.0, 34m-7e, WB1 a). Neu `BlechMessung`: Grundton, Pegel in 1 m, Schwelle am Ton als Messkette der Klasse 7 (vorher in den Proben S252, im Stimmer und im Test 34m-7b); `BlechStimmen` misst damit, Werte gleich. |
| 0.17.0 | 2026-12-13 | Session 270 (Bibliothek 0.17.0, 34m-7d, BS2 a). `BlechStimmen`: der Stimmer der Rechenfassung 2 ersetzt den aus IC (Kennfeld statt Sekante, Schwelle an der gestimmten mf-Lippe, Ende der Kennlinie, Bericht je Taste); der ganze Umfang in rund 2½ min auf 11 Threads. |
| 0.16.0 | 2026-12-13 | Session 269 (Bibliothek 0.16.0, 34m-7b, LR28 a). `Anblasschwelle` und `BlechStimmen` an der Rechenfassung 2 des Kerns `lipReed`; `LippeLinear::spaltExponent`. |
| 0.15.0 | 2026-12-07 | Session 248 (Bibliothek 0.15.0). 34m-4: `Anblasschwelle` — der Prüfstand Anblasschwelle am Kern `lipReed` (Analyse aus der Probe S246, Impedanz der Schleife, Schwelle im Kern). |
| 0.14.0 | 2026-12-06 | Session 247 (Bibliothek 0.14.0). 34m-3: der Stimmer des Kerns `lipReed` (`blechStimmung`, `blechStimmer`), Bit für Bit wie IC `stimme` unter MSVC (BS1 a, Journal J93). |
| 0.13.0 | 2026-12-06 | Session 247 (Bibliothek 0.13.0). 34m-2: `BlechStimmen` — der Messteil von IC `simuliere` wortgleich an den inneren Groessen des Kerns (IK2-2 a, Journal J92). |
| 0.12.0 | 2026-11-30 | Session 228 (Bibliothek 0.12.0). 34k-7d-6, PD4 a: `entwirfUmlaufPedale` (die Stellungen der Harfensaiten, die nicht die Saite ihrer Taste sind), der Stimmer hängt sie an. |
| 0.11.0 | 2026-11-29 | Session 225 (Bibliothek 0.11.0). VF1 a, CE1 a (Instrumente_IC_Konzept.md §6): `UmlaufEntwurf` passt den Verlust direkt an ln\|H\| / ln\|E\| an (je Taste und je Saite gebunden, ohne verstecktes Paar aus Pol und Nullstelle) und sucht die Kette je Taste bis 0,3 Cent (`kCentZiel`, `kKetteZiel`). |
| 0.10.0 | 2026-11-28 | Session 225 (Bibliothek 0.10.0). SU1 a (Instrumente_IC_Konzept.md §6): `UmlaufEntwurf` entwirft in jedem Takt — `EntwurfOptionen::rate` (Vorgabe `kern::umlauf::kRate`, 96 kHz; die Vergleiche mit den Proben S205 bei 48 kHz), der Takt reist mit der Stelle, die Filter und Tafeln tragen ihn (`Umlauffilter::rate`, `Saitentafel::rate`), das Cepstrum der Vorgabe des Verlusts mit derselben Auflösung in Hz; `ZupfStimmen` übernimmt den Takt in die Einträge. `kRate` steht nicht mehr in `messung::umlauf`. |
| 0.9.0 | 2026-11-27 | Session 224 (Bibliothek 0.9.0). 34k-7d-4 (e), ZB1 a: `ZupfStimmen` stimmt nur noch `loopFilterTable` aus den Saiten der Werte (`tastensaiteAus` bzw. der Saitensatz); der IC-Teil (`delayFactor`, `messeZupfSumme`, `messeZupfTon`, `zupfLaufzeit`, `ZupfTon`) entfernt (Journal J81). Schliesst die Luecke der Doku zu `ZupfStimmen` (0.5.0). |
| 0.8.0 | 2026-11-27 | Session 224 (Bibliothek 0.8.0). 34k-7d-4 (a): `Matrix`, `loese` (`LevenbergMarquardt`) und `Qr`, `kleinsteQuadrate`, `nnls` (bisher anonym im Entwurf des Umlauf-Filters) wortgleich nach `InstrumentCore/Ausgleich` (Core 0.10.0); hier per `using` in `lumi::messung` bzw. im Entwurf. Bit für Bit: der Schreiber der Tafel entwarf Cembalo T60, T84, Harfe T60 und Laute Chor 1 neu, `werte/zupf_umlauf.json` blieb unverändert; `*InstrumentMeasure*,*InstrumentCore*,*34k-7d*,*Setzen*` 71 / 71 unter Release-clang. |
| 0.7.0 | 2026-11-26 | Session 222 (Bibliothek 0.7.0). 34k-7d-3: der Entwurf rechnet das Glied am Grundton und die gebundene Tafel mit `InstrumentModels` 0.9.0 (`TafelSaite` erbt `Saitentafel`), Bit für Bit wie vorher; `ZupfStimmen`: `entwirfUmlaufJeTaste`, `entwirfUmlaufJeSaite` (`UmlaufTafelEntwurf`: die Tafel eines Instruments mit der Bewertung je Stelle). |
| 0.6.0 | 2026-11-26 | Session 222 (Bibliothek 0.6.0). 34k-7d-2 (ZK1 a): `GestimmteWerte` je Name ein `kern::Wert` statt einer Kurve — ein Stimmer darf eine Liste stimmen (die Tafel des Umlauf-Filters); die Stimmer von `bar`, `freeReed`, `pluckedString` geben weiter Kurven, Bit für Bit wie vorher. Neuer Fall „Instrument Stimmen 34k-7d: eine gestimmte Liste“ (stimmen, Abdruck, Wächter, durch `coreParams` und zurück). |
| 0.5.1 | 2026-11-25 | Session 221 (Bibliothek 0.5.1). RZ2 a: `UmlaufEntwurf` mit `EntwurfOptionen` (Schalter Rangverlust für die Gegenprobe ohne TK2 a) und `Rechenaufwand` je Entwurf; die Vorgabe rechnet wie 0.5.0. Neuer Fall „Rechenaufwand und Schalter Rangverlust (RZ2 a)“, Messfall mit `LUMIVIZ_34K7C_TASTEN` und `LUMIVIZ_34K7C_RANGVERLUST`. |
| 0.5.0 | 2026-11-24 | Session 220 (Bibliothek 0.5.0). 34k-7c: `UmlaufEntwurf` (Journal J80); getestet in `test_InstrumentMeasureUmlauf.cpp`. **Lücke der Doku:** `ZupfStimmen` und `Grundton` (34k-3) stehen hier noch nicht — kommen mit dem Abschluss der Stufe. Dazu der Eintrag aus S203 darunter. |
| 0.5.0 (S203) | 2026-11-17 | Session 203. KQ32 a: `Teiltonmessung` — zwei Stufen aus zwei abklingenden Komponenten mit Boden an der Kurve nach Schroeder (die Geraden mit Knick nur als Startwert); bei flachem Knick vorher +10 … +20 % auf T60 früh. Fälle „flacher Knick“ in `test_PartialMeasurement.cpp`. Fassungsnummer mit dem Ende von 34k. |
| 0.4.0 | 2026-11-12 | Session 192. 34j: `ZungeStimmen` — S189 aus IC (J69), S191 neu für Rechenfassung 2 (J70), S192 Stärke je Stufe und Nachklang (J72); S183: `StabStimmen` stimmt den Partner auch bei Abnahme `bridge` (J61). Getestet in `test_InstrumentModelsZunge.cpp`. |
| 0.3.0 | 2026-11-08 | Session 178. 34g: `StabStimmen` (der Stimmer `bar`, KS2 a, KS3 a), `Stimmer` mit den Namen der zu stimmenden Werte und Ketten in Reihenfolge (KS2 a), Abhängigkeit von `InstrumentModels`; B6 am Modell (Journal J34, J38, J41). |
| 0.2.0 | 2026-11-08 | Session 177. 34f-3: `Stimmen` (IK2-10 a, IK2-11 a). |
| 0.1.0 | 2026-11-08 | Session 177. Angelegt mit 34e (KN1 a, IK2-2 a, ME1 a–ME4 a). |
