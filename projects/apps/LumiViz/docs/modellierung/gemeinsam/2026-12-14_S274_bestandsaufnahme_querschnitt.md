# Bestandsaufnahme im Querschnitt — gemeinsame Bausteine vor den Klassen 3, 6, 8, 9, 11

> **Sitzung:** LumiViz S274 (Agent, Querschnitt vor den nächsten Klassen)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Pfade relativ zum Repo-Root. „Aufrufer“ heißt: Dateien, die den Kopf einbinden (Suche nach `#include "…/<Name>.hpp"` über
`projects/`, Proben unter `docs/modellierung/**/proben/` nur am Rand genannt). Was mit **(ungeprüft)** markiert ist, steht
nur auf einem Kopfkommentar oder einer Vermutung, nicht auf gelesenem Code. Die Vorlagen unter
`harvest/instruments-calculation/rechnung/klassen/<NN>/` sind nur am Kopf und an ihren `#include` gelesen (Abschnitt 3).

---

## 1. Gemeinsame Bausteine und Dienste

### 1.1 `InstrumentModels/gemeinsam/` (Bibliothek 0.44.0, `InstrumentModels.md:3`)

Die Modul-Doku führt keine eigene Fassung je Baustein; Fassung = die Bibliotheksfassung, in der er kam (Changelog
`InstrumentModels.md:190 ff.`). Eine Belegkraft je Baustein steht dort nicht — Belegkraft tragen die Werte und Kurven der
Kerne, nicht die Bausteine (`InstrumentModels.md:89–91`).

| Baustein (Kopf unter `projects/libs/InstrumentModels/include/InstrumentModels/gemeinsam/`) | Zweck | heutige Aufrufer (Bibliothek) | Herkunft / seit |
|---|---|---|---|
| `Beam.hpp` | Biegemoden eines Balkens mit veränderlichem Querschnitt aus finiten Elementen (Stab, Zunge, Kragbalken) (`Beam.hpp:3–4`) | `src/tonebar/ToneBar.cpp`, `src/tonebar/Defaults.cpp`; Test `test_InstrumentModelsToneBar.cpp`. Die Zunge nutzt ihn **nicht** (keine Einbindung unter `zunge/` gefunden), obwohl der Kopf „Klassen 4 und 10“ nennt | aus IC wortgleich, 34g (`InstrumentModels.md:51`) |
| `Friction.hpp` | Reibung Bogen–Schwinger nach Galluzzo mit Haften und Hysterese (`Friction.hpp:3–5`, `friction` `:28`) | `src/tonebar/ToneBar.cpp` (gestrichener Stab); Test `test_InstrumentModelsToneBar.cpp` | aus IC wortgleich, 34g; ausdrücklich „später Klasse 3“ (`Friction.hpp:3–5`, `InstrumentModels.md:68`) |
| `Membrane.hpp` | Moden kreisrunder Felle mit Luftlast und Kessel (`Membrane.hpp:3–4`; `membraneModes` `:70`, `besselNull` `:77`) | `include/…/trommel/Trommel.hpp`; Test `test_InstrumentModelsMembrane.cpp` | aus IC wortgleich, 34h (`InstrumentModels.md:48`) |
| `RoundTrip.hpp` | Umlauf der Saite im Takt: Ziel exp(−2ikL) und Filter z^−N·Thiran·Kette·Verlust, Tafel einer Saite (`RoundTrip.hpp:3–18`) | `pluck/Flageolet.hpp`, `pluck/Strings.hpp`, `pluck/Loop.hpp`, `pluck/RoundTripTable.hpp`; `InstrumentMeasure/RoundTripDesign.hpp`; Test `test_InstrumentMeasureRoundTrip.cpp` | eigen (34k-7c, UL1 a–UL3-1 a), seit 0.9.0 mit Laufzeitteilen (`InstrumentModels.md:52`) |
| `Tube.hpp` | Bohrung als Kegelstümpfe, Ein-/Abschlussimpedanz mit Wandverlusten, Moden der Impedanz, `TubeCore` im Zeitbereich mit Durchgriff; Kopf nennt „Klassen 7, 8, 9 und den Resonator der Klasse 4“ (`Tube.hpp:3–6`; `Bore` `:81`, `impedanceModes` `:131`, `TubeCore` `:143`) | `brass/Brass.hpp` (heute `TubeCore` nur für den Vokaltrakt, `src/brass/Brass.cpp:163`), `common/ModalResonator.hpp`, `common/TubeLoop.hpp`, `InstrumentMeasure/src/BlowingThreshold.cpp`; Tests `test_InstrumentModelsBlech*.cpp`, `test_InstrumentMeasureBlowingThreshold.cpp`. Klasse 4 nutzt ihn **nicht** (keine Einbindung unter `stab/`) | aus IC, 34m-2; `Termination::Unflanged` seit 34m-7a (`Tube.hpp:77`, `InstrumentModels.md:60`) |
| `TubeLoop.hpp` | lineare Teile der Blechschleife: Reflexion und Abstrahlung des Rests als FIR fester Länge, `Contour` (`TubeLoop.hpp:3–5`) | `common/WaveLoop.hpp`, `common/ModalResonator.hpp`, `InstrumentMeasure/src/BlowingThreshold.cpp` | 34m-7a/7b; Rechenfassung 1 entfernt (LR28 a, `InstrumentModels.md:61`) |
| `WaveLoop.hpp` | Schleife der Rechenfassung 2 der Klasse 7: Mundstück als Eingangsglied, Zylinder als Verzögerung mit Schmettern, Rest fester Länge, Sätze nach Zug/Griff gemischt (`WaveLoop.hpp:3–6`) | `brass/Brass.hpp`, `brass/Bores.hpp`, `InstrumentMeasure/src/BlowingThreshold.cpp`; Test `test_InstrumentModelsBrassParts.cpp` | 34m-7a/7b, gemischte Filter seit 34m-7c (`InstrumentModels.md:62`) |
| `ModalResonator.hpp` | modaler Resonator: Pole aus 1/(C·Z_L+D), komplexe Residuen, `ModalCore`, Ausgang aus Bank und FIR (`ModalResonator.hpp:3–5`) | `brass/Brass.hpp` (Alphorn); Tests `test_InstrumentModelsBlech*.cpp` | 34m-7a/7b, LR23 a / LR24 a / LR27 a (`InstrumentModels.md:63`) |
| `Polbank.hpp` | Bank komplexer Pole im Zeitschritt, skalar oder AVX, Bit für Bit gleich (`Polbank.hpp:3`) | `common/ModalResonator.hpp`; Test `test_InstrumentModelsBrass.cpp` | 34m-7c (`InstrumentModels.md:67`) |
| `DotProduct.hpp` | Skalarprodukt der FIR fester Länge in 16 Teilsummen, skalar oder AVX; `mixLinear` (`DotProduct.hpp:3–8`) | `common/TubeLoop.hpp` (und darüber Wellenschleife/Modalresonator); Test `test_InstrumentModelsBrass.cpp` | 34m-7c (`InstrumentModels.md:65`) |
| `Avx.hpp` | einmalige Prüfung auf AVX (CPUID/XGETBV), `LUMI_AVX`, Wahl des Takts der Klasse 7 (`Avx.hpp:3–8`) | `common/Polbank.hpp`, `common/DotProduct.hpp`, `pluck/ModeStep.hpp`/`.cpp` | 34m-7c, aus `zupf/ModenSchritt` herausgezogen (`InstrumentModels.md:64`) |
| `Dynamics.hpp` | Anschlagstufe an Kernen mit dauernder Anregung: Stufe → Stärke je Taste, Rest als Pegel (`Dynamics.hpp:3–8`; `atLevel` `:46`, `levelName` `:33`) | `brass/Brass.hpp`, `reed/Reed.hpp`, `InstrumentMeasure/src/Dynamics.cpp` | 34m-8, S272 (BD1 a, BD3 a; `InstrumentModels.md:66`) |

Nicht aus IC übernommen (dort unter `harvest/…/rechnung/gemeinsam/`): `Body` (`bodyImpulseResponse`, abgelöst durch KB1 a —
Körper aus `InstrumentBody`, `Instrumente_IC_Konzept.md:425`), `Json`, `Tool` (IC-Testhilfe). `Curve`, `Modal`, `Fft`,
`EigenDecomposition` liegen in LumiViz im Core (1.2). **(ungeprüft:** ob `harvest/…/gemeinsam/Rohr.cpp` und die LumiViz-Fassung
außer `Unflanged` übereinstimmen; das Journal J-Einträge zu 34m-2 nennen es.)

**Doku-Befund:** `InstrumentModels.md:40` führt `cores()` noch mit sechs Kernen („die übrigen Klassen folgen“) —
`src/Cores.cpp:38` registriert seit 34m auch `lipReed`. Die Zeile ist veraltet.

### 1.2 `InstrumentCore` (0.14.0, `InstrumentCore.md:3`)

| Kopf (`projects/libs/InstrumentCore/include/InstrumentCore/`) | Zweck | Aufrufer (Bibliotheken und App) |
|---|---|---|
| `ToneCore.hpp` | `ToneCore`, `CoreType`, `CoreInfo`, `Factory`, `normalize`, `referenceProbe`, `normalizeByTable` (`InstrumentCore.md:40`); `ComputePath` Note/Kette/Clip (`ToneCore.hpp:34–39`); Auskunftsfelder `continuousExcitation` (`:60`), `fixedRate` (`:67`), `stepNames` (`:174`), `playableKeysFrom` (`:177`) | alle sieben `*Kern.hpp`, `Cores.hpp`; `InstrumentMeasure/Tuning.hpp`, `ToneBarTuning.cpp`; App `loop/Instrument.hpp`, `InstrumentEditor.hpp`, `BridgeTone.hpp` |
| `ToneJob.hpp` | `ChainNote` (Bindung, Saite, Bund, Richtung, Teilton, Endgeste, Growl), `Track`, `ToneJob` mit `bridge`, `checkJob` (`InstrumentCore.md:41`) | `brass/Brass.hpp`, `drum/Drum.hpp`, `reed/Reed.hpp`, `pluck/Pluck.hpp` |
| `ParameterTable.hpp` | `Value`, `Values` mit Quellen, `ParameterSpec` (Belegkraft, Herkunft, gestimmt), `ParameterTable`, `sanitizeValues`, `keyRangeFrom/Bis` (`InstrumentCore.md:45`) | `pluck/RoundTripTable.hpp`, `InstrumentMeasure/Tuning.hpp`, App `loop/CoreFile.hpp` (indirekt alle Kerne über `ToneCore.hpp`) |
| `Curve.hpp` | Kurve über den Tonumfang mit Belegkraft, Herkunft, Quellen; `valueAtNote`, `sanitizeCurve` (`InstrumentCore.md:48`) | `brass/Brass.hpp`, `common/Dynamics.hpp`, `hammer/HammerString.hpp`, `struckstring/StruckString.hpp`, `tonebar/ToneBar.hpp`, `reed/Reed.hpp`, `pluck/Pluck.hpp`, `InstrumentMeasure/Tuning.hpp`, App `loop/CoreView.hpp` |
| `Modal.hpp` | Moden als komplexe Pole, `ModalBank`, Stoßanreger (`InstrumentCore.md:49`) | `common/Polbank.hpp`, `common/Tube.hpp`, `struckstring/StruckString.hpp`, `tonebar/ToneBar.hpp`, `drum/Drum.hpp` |
| `EigenDecomposition.hpp` | `decomposeSmall` (bis 32×32), `decomposeSymmetric` (Jacobi) (`InstrumentCore.md:50`) | `common/Beam.cpp`, `common/Membrane.cpp`, `hammer/HammerTone.cpp`, `InstrumentBody/AirCavity.hpp`, `InstrumentMeasure` `Bausteine.cpp`, `RoundTripDesign.cpp` |
| `Fft.hpp` | pocketfft hinter Schnittstelle, `convolve` (`InstrumentCore.md:51`) | `common/TubeLoop.cpp`, `common/RoundTrip.cpp`, `pluck/Flageolet.cpp`, `pluck/Loop.cpp`, sechs Dateien in `InstrumentMeasure`, App `Soundboard.hpp`, `PYin.cpp`, `BridgeTone.cpp` |
| `Pool.hpp` | `parallelPer` (≤ 11 Threads), Prozessgrenze (`InstrumentCore.md:52`) | `common/ModalResonator.cpp`, `common/TubeLoop.cpp`, alle Stimmer und `Fitting.cpp` in `InstrumentMeasure` |
| `Strike.hpp` | Anschlagstufe −40…0 dB (`InstrumentCore.md:47`) | `hammer/HammerString.cpp`, `drum/DrumCore.cpp`, App `PedalPlan.cpp`, `ComputeCore.cpp` |
| `Bridge.hpp` | Körper am Steg: Moden, Stegpunkte, Dichte (`InstrumentCore.md:43`) | `pluck/Flageolet.hpp`, `pluck/Loop.hpp`, `pluck/Pluck.hpp`, `InstrumentBody/BodyAtBridge.hpp`, App `Soundboard.hpp` |
| `HandPath.hpp` | Weg der greifenden Hand (Legato, Slide, Bend, Vibrato) (`InstrumentCore.md:42`) | `pluck/Loop.hpp`, App `loop/Instrument.hpp` |
| `LeastSquares.hpp` | Matrix, QR, kleinste Quadrate, NNLS (`InstrumentCore.md:46`) | `pluck/Loop.cpp`, `InstrumentMeasure/LevenbergMarquardt.hpp` |
| `Resampler.hpp` | Umsetzen der Rate (Kaiser-Sinc) (`InstrumentCore.md:54`) | App `loop/Instrument.cpp` (für Kerne mit `fixedRate`) |
| `Checksum.hpp` | SHA-256, `fingerprint` (`InstrumentCore.md:53`) | App `loop/Instrument.cpp`, `InstrumentMeasure/Samples.cpp`, Tests |

Spielbare Tasten (34m-9, NT1 a): `CoreType::playableKeysFrom` (`ToneCore.hpp:177`) und `core_models::playableKeys`
(`ToneCore.hpp:180`); App `loop/Instrument.cpp:2165–2166`, `loop/CoreView.cpp:288`. Heute liefert sie nur `lipReed`
(`InstrumentModels.md:194`).

### 1.3 `InstrumentMeasure` (0.22.0, `InstrumentMeasure.md:3`)

Allgemein (klassenunabhängig): `Teiltonmessung`, `Fundamental`, `Bausteine` (B1–B8 aus IC: Teiltöne, YIN, Vibrato, Rest,
Einschwingen, ESPRIT, Bänder, Gleiten; `InstrumentMeasure.md:49`), `Set` (LM je Block, `:59`), `LevenbergMarquardt`,
`NelderMead`, `Kurvenabstand`, `Zielsumme`, `HearingThresholds`, `Probe`, `Samples`, `Dynamics` (Messung Stufe → Stärke für
`gemeinsam/Dynamik`). Flügel-spezifisch: `Fluegelmessung`, `Strukturmessung`.

Je Klasse: `StabStimmen` (`:51`), `ZungeStimmen` (`:52`), `ZupfStimmen` + `UmlaufEntwurf` (`:56–57`), `BlechMessung`,
`BlechStimmen`, `Anblasschwelle` (`:53–55`). Die Registrierung ist eine **feste Liste**:
`src/Tuning.cpp:21` — `{toneBarTuner(), reedTuner(), pluckTuner(), brassTuner()}`; `tuneAndNormalize` meldet
„no tuner for core“, wenn ein Kern gestimmte Werte hat, aber keinen Stimmer (`Stimmen.cpp:64`).

### 1.4 `InstrumentBody` (0.29.0, `InstrumentBody.md:3`)

Header-only; Bauplan → Netz (CDT) → Platte → Eigenlöser (Spectra/Eigen) → Auswertung → Statistik → Körper; Luftraum
(Hohlraum, Öffnungen, Rohr längs; `InstrumentBody.md:376 ff.`), `KoerperAmSteg` (Steg für Kerne mit `bridgeInJob`).
**Kein Kern bindet ihn ein**: Aufrufer sind nur App `loop/Soundboard.hpp`/`.cpp`, `loop/Body.hpp`, `loop/BodyBuildPlan.hpp`,
das Werkzeug `InstrumentBodyTool` und Tests. Die Zupfkerne bekommen den Körper als `core_models::Bridge` im Auftrag (Core), die
Hammer-Instrumente als Faltung an der Schicht (FU1 a, `InstrumentModels.md:82–83`).
**Doku-Befund:** der Kopf `InstrumentBody.md:6` sagt noch „im Bau (Stufe 31c …)“ — gebaut ist er seither für Gitarre,
Laute, Oud, Cembalo, Harfe (Konzept 34k-5, `Instrumente_IC_Konzept.md:1080`).

### 1.5 `AudioCore` (nicht im Einzelnen gelesen)

`Loudness` (EBU R128) und `WavFormat`; Abhängigkeit von `InstrumentMeasure` (`InstrumentMeasure.md:8–9`). Die Wächter der
Lautheit über den Umfang messen damit. **(Fassung ungeprüft.)**

---

## 2. Kette einer neuen Klasse bis zur Auslieferung (aus 34j, 34k, 34m)

Grundlage: Teilplan 34j (`Instrumente_IC_Konzept.md:775–786`), 34k (`:1076–1086`), 34m (`:2403–2415`); Zielgrößen je
Klasse in der Stufentabelle (`:424–426`). Die Nummern sind in allen drei Plänen gleich geschnitten; 34k hat zusätzlich den
Körper (34k-5) und eine Spielweisen-Stufe (34k-8).

| # | Schritt (Vorbild) | Werkzeuge, Dateien, Tests | fertig, wenn |
|---|---|---|---|
| 0 | **Befund an der Vorlage am Ton** vor dem Teilplan (S188 Zunge, S193 Zupf, S245/S246 Blech; Memory „Vorlage am Ton messen“) | Probe in `docs/modellierung/<klasse>/proben/`, Bericht `…/<datum>_befund_ic_vorlage.md` | Lautheit über den Umfang, stumme Tasten, NaN benannt (`:760–773`, `:2390–2401`) |
| 1 | **Beleg Bit für Bit aus IC** (34j-1, 34k-1, 34m-1) | `docs/modellierung/anbindung-ic/abdruck_<klasse>.bat`/`.cpp` (Muster `abdruck_zunge.bat`, MSVC `/MD`), Ausgabe `tests/unit/UnitTests/werte/<klasse>_ic.txt` | IC-Abdrücke gleich `abdruck_msvc.txt` (`:777`, `:2405`) |
| 2 | **Kern** unter `InstrumentModels/<klasse>/`, Tafel, Bezug über `normalize`, Adapter, in `cores()` (34j-2, 34k-2, 34m-2) | `src/Cores.cpp`, `src/<klasse>/Source.cmake`; Test `test_InstrumentModels<FieldClass>.cpp` | alle Abdrücke Bit für Bit unter Release-clang und Testing-MSVC; IC-Fälle grün (`:778`, `:2406`) |
| 3 | **Stimmer** in `InstrumentMeasure/<FieldClass>Stimmen` + Eintrag in `src/Tuning.cpp:21` (34j-3, 34k-3, 34m-3) | Test `test_InstrumentTuning.cpp`, Fälle in `test_InstrumentModels<FieldClass>.cpp`; ggf. zweiter Beleg `abdruck_<klasse>_stimme` | Kurven gleich `Tuning.inc`; Wächter Stimmung rot bei veralteten Werten (`:779`, `:2407`) |
| 4 | (nur Blech) **Prüfstand** unabhängig vom Zeitschritt (34m-4) | `InstrumentMeasure/Anblasschwelle`, `test_InstrumentMeasureBlowingThreshold.cpp` | Schwelle, Ton gegen Analyse (`:2408`) |
| 5 | **Recherche und Quellen** (34j-4, 34k-4, 34m-5) | `…\cmake\quellen\<thema>\`, `tools/archive_index.py`, Werkbank `…\cmake\LumiViz_Research`, Bericht `docs/modellierung/<klasse>/recherche/` | Fundstelle je Größe; Haltepunkt je Instrument (`:780`, `:2409`) |
| 6 | **Herleitung** am Kern ohne App, jede Option gegen alle Zielgrößen (34j-5, 34k-6, 34m-6); bei Saiten vorher **Körper** (34k-5: `InstrumentBody`, `.lvinstbodyplan`, `InstrumentBodyTool`) | Dokument `docs/modellierung/<klasse>/<datum>_herleitung.md`, Proben | Entscheide je Instrument, was nicht trägt, wird nicht ausgeliefert (`:781`, `:2410`) |
| 7 | **Rechenfassung 2**: Kurven mit Quelle und Belegkraft, Stimmer neu, Wächter („jede Taste spricht an“), `<klasse>_ic.txt` mit Vermerk neu (Journal), Messfall `LUMIVIZ_<stufe>_MESSUNG=<datei.md>` (34j-6, 34k-7, 34m-7) | `Defaults.cpp`, `Uebernahme_Journal.md`, Messfall im Kern-Test | Zielgrößen am Kern wie am Prüfstand (`:782`, `:2411`) |
| 8 | **Laufende Anregung / Spielweisen** (34j-7, 34k-8, 34m-8): Spuren im Auftrag, `CoreInfo::continuousExcitation`, Stufe → Stärke über `gemeinsam/Dynamik`, `tail` | Core-Fassung hochzählen, App-Weg (`loop/Instrument.cpp:3131–3253`), `test_Loop<FieldClass>.cpp` | konstante Spur Bit für Bit wie vorher; `Loop Values`, `Klangfassung`, Flügel-Bezug unverändert (`:783`, `:2412`) |
| 9 | **`.lvinst`** (34j-8, 34k-9, 34m-9): Schreiber `LUMIVIZ_<FAMILY>_INSTRUMENTE_SCHREIBEN=1` im `test_Loop<FieldClass>.cpp`; `projects/exec/InstrumentTuneTool <datei> --all --reference`; `asset/loop/instrument_catalog.py`; Register `asset/loop/instrument_quellen.json` und `asset/loop/make_instrument_credits.py` → `asset/loop/instruments/CREDITS.md`; Pegel `asset/loop/instrument_levels.py --measurement` (nur neue Zeilen); `werte/loop_werte.txt` nur neue Zeilen; `werte/klangfassung.txt`; feste Zahlen in Tests (`test_InstrumentSources.cpp:379`); spielbare Tasten in Creator/Editor (Skizze vor dem Bau) | Wächter `test_LoopLevel.cpp` „Loop Pegel LP3 a“, `test_InstrumentSources.cpp`, `test_InstrumentTuning.cpp`, `test_LoopValues.cpp` | LP3 a ohne Ausnahme oder mit eigener Grenze (`test_LoopLevel.cpp:218–220`); Quellen-Wächter grün (`:784`, `:2413`) |
| 10 | **Loops, Demo, Hörliste, Creator, Rechenzeit** (34j-9, 34k-10, 34m-10): `asset/loop/make_modelled_loops.py` (Listen `:58–65`), `asset/loop/make_<klasse>_loops.py`, Lautstärke `asset/loop/loop_volume.py` (LV1 a, Eintrag in `VOLUMES` von Hand, `:76`), Hörliste `LUMIVIZ_<stufe>_WAV` (Ablage `HoerlisteStore.hpp`), `Hoertest.exe --liste-pruefen`; Creator-Fall in `test_LoopInstrumentEditor.cpp` bzw. `test_Loop<FieldClass>.cpp` (Bild); Rechenzeitfall `*<stufe> ComputeTime*` mit Taktprobe | `test_LoopModelled.cpp` (Aufbau-Liste), `*Loop Peak LV1 a*` in `test_LoopValues.cpp`, `test_Hoerlisten.cpp` | `--liste-pruefen` 0 / 0; Rechenzeit ≤ 4,6 % (RZ1-1 a) (`:785`, `:2414`) |
| 11 | **Abschluss** (34j-10, 34k-11, 34m-11): Modul-Doku aller berührten Bibliotheken, Journal, Konzept, Bericht `docs/modellierung/<klasse>/README.md`, Pakete `instrumentcore`/`instrumentmodels`, Steckbrief; `harvest/…/klassen/<NN>` und Stimmwerkzeug löschen | — | voller Lauf unter beiden Compilern (neuer Kern; UF17-1 a) (`:786`, `:2415`) |

Für Schlaginstrumente zusätzlich (34h-Vorbild, Tabelle nicht im Einzelnen gelesen, `:620 ff.`): Kit-Rolle und Drum-Spur
mit `coreTracks` (`asset/loop/make_modelled_loops.py:69` `ROLE`), Kit `modelled_drums` (`asset/loop/kits/make_kits.py`,
`test_LoopKits.cpp`).

---

## 3. Matrix: nächste Klassen gegen die gemeinsamen Bausteine (Vermutung nach Kopf der Vorlage)

Gelesen: Kopfkommentar und `#include` je Vorlage; Zählung von `TubeCore`, `measure::`, `parallelPer`, `Curve` in den
Dateien. Legende: **d** direkt nutzbar · **e** mit Erweiterung · **–** nicht gebraucht · **?** offen.

| Baustein | 03 Bogen-Saite | 06 Becken/Gong | 08 Rohrblatt | 09 Luftstrahl | 11 Tonrad |
|---|---|---|---|---|---|
| `gemeinsam/Reibung` | **d** (`Bogen.hpp:13–15` Galluzzo, wortgleich in IC; Vorlage bindet `common/Friction.hpp` ein) | – | – | – | – |
| `gemeinsam/Rohr` (`TubeCore`, `impedanceModes`) | **e** — die Vorlage nimmt `TubeCore` für die Admittanzmoden des Korpus am Steg (`Bogen.hpp:18–20`); in LumiViz steht der Körper nach KB1 a in `InstrumentBody`/`Bridge` (Entscheid nötig) | – | **d/e** — Rohr modal je Griff über `TubeCore` mit Durchgriff (`Rohrblatt.hpp:3–5`); Tonlöcher nicht gebaut, „wirksame Länge“ (`Rohrblatt.hpp:16–20`) → Erweiterung `Bore` um Tonlöcher (Keefe) wahrscheinlich | **d/e** — Resonator modal über die Admittanz (`impedanceModes(…, admittanz=true)`, `Tube.hpp:131`; `Luftstrahl.hpp:20–23`) | – |
| `gemeinsam/Wellenschleife`, `Rohrschleife`, `Skalarprodukt` | – | – | **?** — wenn 34m die Schleife statt Moden wählt, wäre der Weg der Klasse 7 (Eingangsglied, FIR) die Vorlage (ungeprüft) | **?** wie 08 | – |
| `gemeinsam/Modalresonator`, `PoleBank` | **e?** (Korpusmoden als Polbank) | **e?** lineare Teile modal; die von-Kármán-Kopplung ist neu (`Becken.hpp:7–15`) | **d?** — die modale Fassung des Rohrs mit komplexen Residuen (LR23 a) trifft die Impedanz genauer als `TubeCore` (ungeprüft für Kegel mit Tonlöchern) | **d?** | – |
| `gemeinsam/Umlauf` (Saitenumlauf) | **e** — die Vorlage hat zwei Verzögerungen mit Lagrange 3 und Verlust 1. Ordnung, ohne Steife (`Bogen.hpp:8–11`); `RoundTrip` bringt Steife und Tafel | – | – | – | – |
| `gemeinsam/Membran` | – | **e?** — `besselNull` (`Membrane.hpp:77`) nur J_m; die Platte braucht J_m + C·I_m und Airy-Funktionen (`Becken.hpp:7–9`) | – | – | – |
| `gemeinsam/Balken` | – | – | – (Blatt mit einem Freiheitsgrad, `Rohrblatt.hpp:9–12`) | – | – |
| `gemeinsam/Dynamik` | **d** (Bogen = dauernde Anregung, Expression als Weg, `Bogen.hpp:22–23`) | – (Anschlag) | **d** (Blasdruck) | **d** (Blasdruck) | **?** (Schweller ist kein Anregungsdruck) |
| `gemeinsam/Avx` | **d** bei Bedarf | **d** bei Bedarf (SAV, Rang-1) | **d** | **d** | **d** |
| Core `ToneJob`/`ChainNote` (Kette, Bindung) | **d** (Legato, Bogenwechsel ?) | **d** (Note) | **d** (Legato „Überblenden der Moden“, `Rohrblatt.hpp:4–5`) | **d** | **e** — die Vorlage rechnet die Orgel als Ganzes über einen Clip (`Orgel.hpp:3`); `ComputePath::Clip` existiert (`ToneCore.hpp:38`), aber **kein Kern und keine Stelle der App liest ihn** (Suche nach `computePath` in `apps/LumiViz/src`, `include`: nur `Instrument.cpp:2188`, dort `Chain`) |
| Core `Bridge` + `bridgeInJob` + App `BridgeTone` | **e** (Korpus am Steg mit Rückwirkung = Wolfton, `Bogen.hpp:3–5`; wie Zupf, aber anderer Körper) | – | – | – | – |
| Core `Modal`, `Curve`, `Fft`, `Pool`, `ParameterTable` | **d** | **d** (`parallelPer` in der Vorlage) | **d** | **d** | **d** |
| `InstrumentBody` (Bauplan, Luftraum) | **e** — Geige/Cello: kein Bauplan vorhanden (Ordner `asset/loop/instrument_bodies/` nicht auf Streicher geprüft) | **?** Platte frei, dünn — `Plate` rechnet linear (ungeprüft, ob ein Kreis ohne Rand geht) | – | – | – |
| `InstrumentMeasure`: Stimmer | **neu** (Vorlage mit `Tuning.inc`; Schelleng-Fenster je Note, `Bogen.hpp:23–24`); `StabStimmen::toneBarBowWindow` ist das nächste Vorbild (`InstrumentMeasure.md:51`) | **?** (keine `Tuning.inc`) | **neu** (`voice`, `Rohrblatt.hpp:138–140`); `BlechStimmen`/`Anblasschwelle` als Vorbild | **neu** (`Tuning.inc`); wie 08 | **?** (keine `Tuning.inc`; Räder sind Zahlen) |
| `InstrumentMeasure`: `Bausteine` (B1–B8) | **d** (die Vorlage ruft `measure::` im Kern, 2 Stellen in `Bogen.cpp` — nach IK2-2 a in den Stimmer ziehen) | – | **d** (1 Stelle in `Rohrblatt.cpp`) | **d** (2 Stellen in `Luftstrahl.cpp`) | – (nur im Test) |

Eigene Ordner für die Doku der fünf Klassen gibt es schon: `docs/modellierung/bogen-saite`, `becken-gong`,
`rohrblatt-rohr`, `luftstrahl-rohr`, `tonrad`, dazu `tube` (nicht gelesen).

---

## 4. Querschnittliche Risiken

### 4.1 Feste Listen von Kernen, Klassen oder Instrumenten

| Stelle | was fest ist | Folge für eine neue Klasse |
|---|---|---|
| `projects/libs/InstrumentModels/src/Cores.cpp:22–39` | `cores()` registriert sieben Kerne einzeln | neuer `registerType`-Aufruf; Reihenfolge ist Teil der Tests (unten) |
| `tests/…/test_InstrumentModels.cpp:56`, `test_InstrumentModelsToneBar.cpp:304` | `cores().namen()` gegen eine wörtliche Liste | beide rot, bis nachgezogen (CLAUDE.md, Steckbrief S247: „ein neuer Kern in `cores()` ändert die Kernlisten“) |
| `test_InstrumentModelsBrass.cpp:233`, `test_InstrumentModelsFamily1.cpp:189` | lesen `cores().namen()` (nicht im Einzelnen geprüft, ob als feste Liste) | prüfen |
| `projects/libs/InstrumentMeasure/src/Tuning.cpp:21` | feste Liste der Stimmer | ohne Eintrag „no tuner for core“ (`:64`) |
| `tests/…/test_InstrumentQuellen.cpp:379` | `withCore == 33` | jede neue `.lvinst` mit Kern zählt hoch |
| `tests/…/test_LoopPegel.cpp:201–220` | Ausnahmen und eigene Grenzen **je Instrumentname** (`concert_harp` ab 38, `trombone`/`trumpet` 22 LU) | eine Klasse mit eigener Grenze (LR21 a-artig) braucht je Instrument einen Eintrag; die Grenze ist nicht an die Klasse gebunden |
| `asset/loop/make_modelled_loops.py:58–65` | Listen `GRAND_PIANOS`, `TONE_BARS`, `DRUMS`, `KEYS`, `REEDS`, `PLUCK`, `BRASS`, Spielweisen je Klasse (`:84–94`), Kit-Rollen `ROLE` (`:69`) | neue Liste und Spielweisen je Klasse |
| `asset/loop/instrument_catalog.py`, `instrument_levels.py`, `loop_volume.py` | Einträge je Instrument (z. B. `instrument_catalog.py:240`, `instrument_levels.py:157`, `loop_volume.py:76`) | je Instrument von Hand; `loop_volume.py --measurement` trägt neue Loops **nicht** in `VOLUMES` ein (Steckbrief S273) |
| `tests/…/test_LoopModelled.cpp` (Aufbau-Liste, Steckbrief S264) | Liste der Loops | nachziehen |
| App, klassengebundene Stellen | `loop/Soundboard.cpp:63,168,180` und `BridgeTone.cpp:82` rechnen mit `core_models::hammer::kHammerForceReference` / `kSoundPressureReference`; `PedalPlan.cpp:325–358`, `InstrumentEditorLanes.cpp:782–789` rufen `core_models::pluck::` direkt; `Instrument.cpp:2188` verbindet Saitensatz mit `ComputePath::Chain` | 03 mit Körper am Steg erbt die Kraftskala des Flügels (prüfen, ob gewollt); kein allgemeiner Weg für Pedale/Register (Orgel 11) |
| `ComputePath::Clip` (`ToneCore.hpp:38`) | in der App ohne Leser (Suche oben) | 11 (Orgel als Clip) und jede Klasse mit Zustand über Noten braucht den App-Weg neu oder eine Kette |
| Kit/Drum-Weg | Kit-Rollen `ride`, `crash` u. a. vorhanden (`asset/loop/kits/make_kits.py:54`), Spielweise über `coreTracks` an Kit-Rolle und Drum-Spur (34h, `InstrumentModels.md:117`) | 06: Hi-Hat offen/geschlossen und Choke als Spur oder Spielweise — Weg der Membran nachnutzbar (ungeprüft, ob `coreTracks` Längen/Choke ab Notenende trägt) |
| `.lvinst`-Fassung, `kLoopFormatVersion` | Fassungsliterale in Tests (Steckbrief S141, S176: „Fassungs-Literale breit suchen“) | bei neuer Dateifassung (Tafel-Feld, neue Spurart) breit suchen |

### 4.2 Lehren aus den Changelogs und dem Steckbrief, die für jede neue Klasse gelten

Quelle: Steckbrief „Tests“ in `CLAUDE.md` (die dort mit Sitzung genannten Lehren) und `docs/sessions/Changelog_Session273.md:16–21`;
die Changelogs S240–S272 nur überflogen.

1. **Rate:** ein Kern-Test bei 48 kHz sieht Fehler der Rate nicht — die App rechnet bei der Rate der Ausgabe, LP3 a misst
   bei 44,1 kHz (`test_LoopLevel.cpp:66`). Die Blechbläser waren bei 44,1 kHz falsch, die Trompete unter A4 stumm
   (`Changelog_Session273.md:18–19`, RT1 a). Für jede Klasse mit vorab entworfenen Filtern: entweder `fixedRate` +
   Umsetzer (Zupf, `Instrument.cpp:3006`) oder Entwurf je Rate (Blech, `InstrumentModels.md:194`), und ein Fall bei 44,1/96 kHz.
2. **Spuren durch Datei und `sanitize()`:** Dämpfer und Wah gingen beim Speichern/Laden verloren
   (`Changelog_Session273.md:20–21`, SR2 a) — Tests über Schalter-Spuren nicht am `sanitize()` vorbei bauen.
3. **Bezug teilt die Quelle:** Kern und Prüfstand mit derselben Tabelle sehen gemeinsame Fehler nicht (S230, Memory) —
   je Klasse eine Größe gegen außen messen (unabhängige Tonhöhe, ±10 Cent).
4. **Vorlage am Ton messen vor dem Teilplan** (S188, S245): IC-Tests waren grün trotz 15–53 LU Gefälle und stummer Tasten
   (`Instrumente_IC_Konzept.md:760–766`, `:2393–2399`).
5. **Rechenzeit:** schon im Kern Zählung/Anteile messen, bevor eine Ersparnis geschätzt wird; Schwankung mit der Wärme
   (Taktprobe, CCD2); ≤ 4,6 % (RZ1-1 a). Kurven je Note statt je Frame lesen (S272: 10 % → 2,6 %, `InstrumentModels.md:195`).
6. **Bau:** eine neue Datei in `Source.cmake` kann den Cache von Release-clang löschen (`tools\build_clang.bat --neu`, S271);
   mit `Copy-Item` zurückgelegte Quellen baut ninja nicht neu (S272); neue Köpfe in `Source.cmake` nennen, sonst fehlen sie
   im Paket (`InstrumentModels.md:31–32`); gerechnet wird in `.cpp` wegen der PRIVATEN Fließkomma-Schalter
   (`InstrumentCore.md:24–28`); `clang-cl` braucht `/clang:-ffp-contract=off` für Bit-Gleichheit (S189).
7. **Beleg-Reihenfolge:** nach einer Kernänderung erst `<klasse>_ic.txt` neu schreiben und den Diff prüfen, dann den engen
   Satz (S270); nach Stufe/Dynamik die abhängigen `.lvinst` neu stimmen (S272).
8. **Neue mitgelieferte Dateien** nehmen die Tests über alle Dateien mit (`*Loop Saiten*`, `*Instrument Quellen*`, LP3 a);
   eine ungestimmte Kern-Datei ist unlesbar (S262).
9. **Testumfang:** Aufrufer suchen, eng unter Release-clang je Teilschritt; voller Lauf nur am Stufenende (Schritt 11) oder
   mit benannter Stelle (globale Regel, MT1 a).

### 4.3 Nicht geprüft

- Die Teilpläne 34g, 34h, 34i (`Instrumente_IC_Konzept.md:567–758`) nur an der Stufentabelle gelesen.
- `AudioCore`, `InstrumentBody` im Einzelnen; ob `Plate` eine freie Kreisplatte trägt (06).
- Ob `harvest/…/gemeinsam/Rohr` und die LumiViz-Fassung außer `Unflanged` gleich sind (für 08/09 Bit-Beleg wichtig: die
  Vorlagen 08/09 binden IC `common/Tube.hpp` ein).
- Wie die App eine Kette für `lipReed` bildet, wenn `ComputePath::Chain` nur an `Instrument.cpp:2188` gelesen wird
  (vermutlich über `Slur` im Tonnamen; nicht nachgelesen).
- Die Changelogs S240–S272 nur überflogen; die Lehren stammen überwiegend aus dem Steckbrief.
