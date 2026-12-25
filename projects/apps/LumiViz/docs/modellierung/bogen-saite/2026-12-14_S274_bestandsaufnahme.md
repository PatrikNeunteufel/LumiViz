# Bestandsaufnahme Klasse 3 (Bogen-Saite) vor einem Teilplan

> **Sitzung:** LumiViz S274 (Agent, Bestandsaufnahme vor einem Teilplan)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Kürzel der Pfade: `H/` = `harvest/instruments-calculation/rechnung/klassen/03_bogen_saite/`, `IC/` =
`projects/apps/LumiViz/docs/modellierung/bogen-saite/ic/`, `L/` = `projects/libs/`. Zahlen aus Tests und Doku der
Vorlage sind **Angaben der Vorlage** (IC Session 4, 2026-10-30, unter Linux/gcc/clang) — in LumiViz ist davon nichts
nachgerechnet. Die Vorlage ist in LumiViz **nicht gebaut** (`bogen-saite/README.md:10`).

## 1. Instrumente der Vorlage

| Instrument | Umfang (MIDI) | Saiten (leer) | Mensur | Kennzeichen | Ort |
|---|---|---|---|---|---|
| Cello | 36–81 (C2–A5; „offen: die Höhe der Daumenlage“) | 36, 43, 50, 57 | 0,69 m | „ungemessen (Korpus ausser der Wolfton-Mode offen)“ | `H/Vorgaben.cpp:56–86` |
| Violine | 55–96 (G3–C7, „offen“) | 55, 62, 69, 76 | 0,327 m | „ungemessen (Staerken des Korpus offen)“ | `H/Vorgaben.cpp:88–116` |
| Viola | 48–88 (C3–E6, „offen“) | 48, 55, 62, 69 | 0,375 m | „ungemessen (Saiten Haendler, Korpus verschoben, Staerken offen)“ | `H/Vorgaben.cpp:122–153` |
| Kontrabass | 28–67 (E1–G4, „offen“) | 28, 33, 38, 43 | 1,06 m | „ungemessen (Saiten Haendler, Guete und Staerke des Korpus offen)“ | `H/Vorgaben.cpp:155–183` |
| Streicher-Ensemble | wie das Instrument | N Stimmen gestreut | — | gesetzt (F-8 a) | `H/Bogen.cpp:396–433` |

**Wie gespielt** (`H/Bogen.hpp:51–115`): Rechenweg einer Note bzw. einer Kette (`StreichAnschlag::kette`, Legato als
Gleiten der gegriffenen Länge in 15 ms, `H/Bogen.cpp:184`). Je Ton fest: `expression` (0 … 1), `holdS`, `art`
(Arco, Pizzicato, Spiccato, Tremolo, ColLegno), `placement` (Normal, Ponticello ×0,5, Tasto ×2 Abstand), `damper`,
`vibratoCent`/`vibratoHz` (Vorgabe 5,5 Hz), `springHz` (12 Hz), `pitchCent`, `forceN` (nur für den Stimmer). Die Saite
wählt die Vorlage selbst: die höchste leere Saite ≤ Note (`H/Bogen.cpp:103–105`, `115–121`) — keine Saitenwahl, kein
Flageolett, kein Doppelgriff. Die IC-Doku nennt für das Ensemble „Streicher-Ensemble“ als Instrument (`IC/README.md:11`).

## 2. Rechengesetz der Vorlage

**Aufbau** (Entscheid F-2 b in IC, `IC/offene-fragen.md:39`): Waveguide-Saite mit Reibstelle am Bogenpunkt, Korpus als
Moden der Admittanz am Steg mit Rückwirkung (`H/Bogen.hpp:1–29`, `IC/modell.md:10–31`).

| Teil | Gesetz | Ort | Belegkraft laut Code/Doku |
|---|---|---|---|
| Rechenrate | doppelt abgetastet (96 kHz bei 48 kHz), zurück durch Mittel je zwei Takte | `H/Bogen.cpp:23`, `244–250` | Rechnung; das Mittel zweier Takte ist ein schwaches Tiefpass (Vermutung: Spiegelung 24–48 kHz nur rund −3 dB bei 24 kHz gedämpft — nicht geprüft) |
| Saite | Schnellewellen, zwei Strecken je Richtung (Bogen–Sattel, Bogen–Steg), Ring 2¹⁴ mit Lagrange 3. Ordnung, Mindestverzug 2 Takte | `H/Bogen.cpp:33–56`, `147`, `189–190` | v = v_h + f/(2 Z0) nach Woodhouse 2014 Gl. 2 „nur Bericht“ (`H/Bogen.hpp:8`) |
| Länge, Stimmung | c = 2·Mensur·f_leer, gegriffene Länge = Mensur·f_leer/f · Korrektur je Note | `H/Bogen.cpp:100–113` | Korrektur `laengeJeNote` vom Stimmer (Rechnung), 1,008 … **1,046** (Violine Taste 96, `H/Stimmung.inc:12`) — ungestimmt spielt das Modell nach oben hin bis rund 78 Cent zu hoch (Rechnung aus dem Faktor; Ursache in der Doku nicht genannt) |
| Verlust | Filter 1. Ordnung je Umlauf nur am Sattel, gesetzt auf konstante Güte Q (Teilton k verliert e^(−πk/Q)); Phasenlaufzeit von der Länge abgezogen | `H/Bogen.cpp:59–90`, `233` | Q 500 Cello (Serafin 1999, „nur Bericht“), 410 Violine (Schoonderwaldt 2008 S. 618, „nur Bericht“), je Instrument für alle Saiten übertragen (`IC/modell.md:39`, `IC/offen.md:17`) |
| Steifigkeit, Torsion, 2. Polarisation, Bogenbreite | **nicht gebaut** | `H/Bogen.hpp:11–12`, `IC/offen.md:18` | „Deluxe“; Biegesteife Cello D3 3,0·10⁻⁴ N·m² bekannt (Galluzzo Tab. 1, nur Bericht, `IC/modell-entwurf.md:77`) |
| Wellenwiderstand Z0 | je Saite fest; Cello D 0,55 kg/s (Galluzzo 2017 Tab. 1), Violine D/E 0,25/0,18 (Schoonderwaldt 2008 S. 607), sonst Z0 = T/(2 L f) aus Händlerspannungen (Larsen, Dominant, Spirocore) | `H/Vorgaben.cpp:33–37`, `66–69`, `97–100`, `132–135`, `164–167` | alle „nur Bericht“ bzw. „Händler“ |
| Reibung | μ(Δv) = 0,4·e^(−\|Δv\|/0,01) + 0,45·e^(−\|Δv\|/0,1) + 0,35; Haften bis μ_s = 1,2; Schnitt mit der Geraden nach Friedlander mit Hysterese | `H/Bogen.hpp:14–16`, `H/Bogen.cpp:215`; Baustein `gemeinsam/Reibung` | Galluzzo, Woodhouse & Mansour 2017 Gl. 1 „nachgelesen S. 5“ (**Quelle**); die zweite Kurve derselben Arbeit (Gl. 2) weicht stark ab — „die Kurve ist unsicher“ (`IC/modell-entwurf.md:44`, `109`). Thermisches Modell nicht gebaut (`IC/offen.md:19`) |
| Bogengeschwindigkeit | v_B = vbPp·(vbFf/vbPp)^e, 0,08 … 0,4 m/s für alle vier Instrumente | `H/Bogen.cpp:149`, `H/Vorgaben.cpp:71–72` u. a. | „offen“; Cello-Legato 0,166 m/s im Mittel (Chudy, „nachgelesen“) (`H/Bogen.hpp:82`) |
| Bogenkraft | geometrische Mitte des Schelleng-Fensters je Note, Fenster bei pp und ff vom Stimmer **am Modell** gesucht, dazwischen geometrisch | `H/Bogen.cpp:150–159`, `283–394` | Begründung Schoonderwaldt 2008 S. 604 („minimum bow force … independent of bow velocity“, Quelle); die Fenster selbst nur Rechnung |
| Bogenort | Abstand zum Steg fest je Instrument (Cello 55 mm, Violine 25 mm, Viola 29 mm, Kb 85 mm), höchstens 0,4·Länge; nur `placement` ändert ihn | `H/Bogen.cpp:160`, `188` | Cello β = 0,08 (Galluzzo, nur Bericht), Spieler 4,5–9,2 cm (Chudy Tab. 1, Quelle); Violine, Viola, Kb „offen“ bzw. Rechnung |
| Ansatz, Absetzen, Bogenwechsel | v_B rampt 50 ms hoch/runter; Bogenwechsel nach 0,65 m Haar mit 40 ms Durchgang durch null | `H/Bogen.cpp:192–206`, `H/Bogen.hpp:77–78` | „offen“ (`IC/offen.md:23`) |
| Steg/Korpus | Moden der Admittanz Y (Kraft → Schnelle) im `TubeCore`, geschlossen gelöst: u = (u_vorher + 2 D Z0 v⁺)/(1 + D Z0), F = Z0(2v⁺ − u), v⁻ = u − v⁺ | `H/Bogen.cpp:141–142`, `235–239` | Cello Wolfton-Mode 174,1 Hz, Q 13,4, 0,0525 s/kg (Zhang & Woodhouse 2014 Tab. II, **Quelle**); A0 104 Hz und Steghügel 1 kHz nur Frequenz (Bericht), Güte und Stärke gesetzt; Violine fünf Moden Q 50, je 0,05 s/kg — **Stärken offen**; Viola = Violine × 0,77/0,69/0,65 (Pätynen & Lokki, Rechnung); Kb zwei Moden mit Güte und Stärke vom Cello (`H/Vorgaben.cpp:76`, `106`, `142–143`, `173`) |
| Dämpfer | Moden über 600 Hz ×0,75 in Frequenz, ×0,5 in Stärke | `H/Bogen.cpp:133–140`, `H/Bogen.hpp:80–81` | Richtung nach Woodhouse 2014 S. 34; Werte offen; am Modell −1,9 dB statt Elie −5 … −13 dB (`IC/modell.md:75`, `IC/offen.md:24`) |
| Abstrahlung | **keine** — Ausgang du/dt am Steg ×10⁻³, normiert auf die Spitze der mittleren Note bei ff (Spitze 0,5) | `H/Bogen.cpp:240`, `276`, `H/Vorgaben.cpp:39–52` | „Abstrahlung des Korpus genähert, offen“ (`H/Bogen.hpp:19–20`) |
| Pizzicato, Col legno | Kraftstoß cos² 3 ms bzw. 1 ms am Bogenpunkt, Höhe (0,5 + 1,5 e)·8 bzw. ·4 N·0,5, keine Reibung | `H/Bogen.cpp:216–223` | „offen“; Melka nach Guettler (nur Bericht). Der Kommentar nennt „doppelter Abstand“ für Pizzicato — der Code verdoppelt den Abstand **nicht** (`H/Bogen.cpp:160`, `218`) |
| Spiccato, Tremolo | Kraft ×max(0, sin)·1,5 bzw. Richtung tanh(4 sin) mit `springHz` | `H/Bogen.cpp:195–208` | „ungemessen“ (F-6 a); Rate 6–35 Hz Guettler 2002 (nachgelesen) |
| Ensemble | je Stimme Stimmung ±6 Cent, Einsatz 0–40 ms, Vibratorate ±0,4 Hz, Korpus über 1 kHz ±3 %, Summe /√N | `H/Bogen.cpp:396–433` | „gesetzt“ (F-8 a); Rasch 1979 nur Bericht |

**Stimmer** (`H/Bogen.cpp:283–394`): je Note (1) Länge bei 0,1 N vorstimmen, (2) Fenster bei e = 0 auf dem Raster
2^(1/4) von 5 mN bis 8 N — „spielt“ heißt ±50 Cent und Haften > 50 % der Takte —, der längste Lauf ohne Randschritte,
(3) Länge in der Mitte nachstimmen, (4) Fenster bei e = 1. Ohne Fenster kein Punkt — „die Nachbarn tragen“
(`H/Bogen.cpp:377`). Ergebnis als erzeugte Datei `H/Stimmung.inc` (10¾ min für alle vier, `IC/modell.md:79–80`).

**Befund an der Stimmung (gelesen, nicht gerechnet):** die Fenster springen von Taste zu Taste stark, z. B. Cello pp
unten 0,38 N an Taste 44 gegen 0,08 / 0,11 N an den Nachbarn, oben 0,19 N an Taste 47 gegen 1,28 / 1,08 N
(`H/Stimmung.inc:5–6`); Cello ff oben 0,64 N an 56 gegen 0,54 / 3,62 N; Viola pp oben 0,048 N an 62 und 0,017 N an 87
(`H/Stimmung.inc:22`); Kontrabass pp unten 2,15 N an 39 gegen 0,27 / 0,19 N (`H/Stimmung.inc:29`). Die Mitte bei e = 0,5
ist u_pp^0,5·u_ff^0,5 und o entsprechend (`H/Bogen.cpp:154–158`); wo das ff-Fenster ganz über dem pp-Fenster liegt (Cello
36: pp 0,23–1,08 N, ff 1,28–3,04 N), ist **nicht geprüft**, ob die Mitte bei mittlerer Stärke in einem Fenster liegt.

## 3. Was die Tests prüfen — und was nicht

Tests `H/test_bogen.cpp` (acht `TEST_CASE`, wie `IC/modell.md:5`), Ergebnisse laut
`IC/modell.md:64–77`:

| Fall | prüft | Schwelle | Ergebnis laut Doku |
|---|---|---|---|
| Pizzicato Cello D3 (`:73–96`) | Teiltöne 1–4 bei k·f | ±0,6 % | grün |
| Helmholtz Cello D3 mf (`:98–123`) | Haften gegen 1 − β; Fenster ordnet sich (o > u, ff oben > pp oben, 0,1 < o < 10 N); 8-fache Kraft „kratzt“ | \|Haften − (1 − β)\| < 0,25 | 0,82 statt 0,92 |
| Jede dritte Note (`:125–152`) | Tonhöhe bei pp/mf/ff, ff lauter als pp | ≥ 90 % auf ±10 Cent | Cello 48/48, Violine 42/42, Viola 40/42 (C3 pp stumm, mf Oktave), Kb 42/42 |
| Einschwingen (`:154–165`) | Cello G2/D3/A3 mf | < 90 ms | 25–55 ms |
| Wolfton (`:167–175`) | kleinste Kraft F3 > C3 | nur Richtung | 0,226 gegen 0,057 N |
| Vibrato, Dämpfer (`:177–227`) | Hülle eines Teiltons mit 25 Cent Vibrato +1 dB; Dämpfer senkt 1–2,5 kHz | nur Richtung | 1,9 dB; −1,9 dB (Elie: −5 … −13) |
| Spielweisen, Ensemble (`:229–264`) | Signale verschieden, nicht null, deterministisch | — | grün |
| Determinismus, Abdruck, Rechenzeit (`:266–291`) | vier Abdrücke, parallel = seriell; Cello C2 ff | Grenze „hier“ | 1,9 % der Echtzeit (Linux) |

**Nicht geprüft** (aus dem Code der Tests gelesen):

- **Lautheit über den Umfang** — keine Schwelle; nur „ff lauter als pp“ je dritter Note (`:144–146`). Bei Zunge und
  Blech war genau das die große Lücke (15–53 LU). Ausgang ohne Abstrahlung und mit Korpusmoden fester Stärke lässt ein
  ähnliches Gefälle erwarten (Vermutung).
- **Dynamik** je Taste (Abstand pp–ff in dB); v_B 0,08 … 0,4 gibt bei Pegel ∝ v_B/β höchstens rund 14 dB (Rechnung aus der
  Vorgabe; F-3 a verlangt dazu β mit der Stärke zu ändern — der Code tut es nicht, siehe §7).
- Tonhöhe **jeder** Taste (nur jede dritte); Tonhöhe unter Vibrato, Legato, Bogenwechsel.
- Helligkeit / Teiltonverlauf gegen eine Aufnahme (M3 im Messplan, nie gelaufen).
- Abklingen (Q) gegen Iowa-Pizzicato (M1, nie gelaufen).
- Schelleng-Fenster gegen Lampis (M2, „Prüfstein vor dem Setzen“, `IC/messplan.md:30–31`) — nie gelaufen; der Test
  vergleicht nur die Größenordnung mit Galluzzo (`:108–117`).
- Einschwingen nach dem Kriterium der Quelle: `attackTransient` misst „bis der Effektivwert 3 dB unter dem gehaltenen Teil
  und f0 stimmhaft“ (`L/InstrumentMeasure/include/InstrumentMeasure/Bausteine.hpp:15`), nicht den Beginn der
  Helmholtzbewegung (ein Schlupf je Periode) wie Guettler & Askenfelt 1997 — die 90-ms-Schwelle steht damit auf einer
  anderen Größe (Vermutung, an der Quelle nicht nachgelesen).
- NaN / Stabilität bei Extremwerten, stumme Tasten außer den gezählten, Rechenzeit unter MSVC/clang-cl.
- Hörproben: 76 WAVs, „Gehört: noch nicht“ (`IC/modell.md:84–85`; Index `docs/archiv/Index_hoerproben.md:37`
  `IC/03_bogen_saite`, Stand „offen“).

**Was die IC-Doku selbst als offen, angenommen oder fehlerhaft nennt** (`IC/offen.md:6–28`): alle vier Instrumente
„ungemessen“; Korpusstärken Violine, Viola, Kb offen; Cello A0 und Steghügel offen; **Violine A4: Grundton rund 30 dB
unter dem zweiten Teilton** („auffällig“, `IC/offen.md:15`); Viola C3 stumm/Oktave; Haften 0,82 statt 0,92; Q je Saite
übertragen; Abstand Bogen–Steg außer Cello offen; Weg v_B offen; Ansatz/Bogenwechsel offen; Dämpfer zu schwach;
Pizzicato, Spiccato, Tremolo, Col legno ungemessen; Ensemble gesetzt; Ausgang du/dt vereinfacht; Steifigkeit, Torsion,
zwei Polarisationen, Bogenbreite, thermische Reibung nicht gebaut. Determinismus als Risiko in chaotischen Bereichen
(Serafin 1999, nur Bericht; `IC/modell-entwurf.md:106–108`).

## 4. Laufende Anregung

**Vorlage:** keine Spur über die Zeit. `expression`, `vibratoCent`, `vibratoHz`, `pitchCent`, `placement`, `damper` sind je
Anschlag fest (`H/Bogen.hpp:101–115`); v_B und F_B werden einmal je Note bestimmt (`H/Bogen.cpp:149–159`, `194`). Das
Vibrato ist ein fester Sinus ohne Einsatz (`H/Bogen.cpp:185–186`), das Glissando ein fester Versatz. Was die Vorlage
mitbringt, das eine Spur tragen kann: v_B und F_B werden je Takt neu in die Reibung gegeben (`H/Bogen.cpp:193–215`), die
Länge je Takt geglättet (`H/Bogen.cpp:184–187`) — ein Lesen von Spuren je Takt wäre im Gesetz ohne Umbau möglich
(Vermutung); die Kraft je Takt müsste aber die gestimmten Fenster je Stärke lesen (heute `kraftZiel` je Note).

**LumiViz (kurz nachgesehen):**

- `CoreInfo::continuousExcitation` (`L/InstrumentCore/include/InstrumentCore/Tonkern.hpp:56–60`): „Wind, Bogen, Atem —
  SK4 a, ZV3 a: die Expression ist die Stärke der Anregung, nicht ein Pegel“; die App gibt die Spuren von Muster und Clip
  in den Auftrag.
- Feste Spuren `expression`, `pitch`, `vibrato`, `bend` (`L/InstrumentCore/include/InstrumentCore/Tonauftrag.hpp:111–116`).
- Zunge: Spuren expression, pitch, vibrato, `balg`, `continuousExcitation = true`
  (`L/InstrumentModels/src/zunge/ZungeKern.cpp:440–441`); Blech: expression, pitch, vibrato, … und
  `continuousExcitation = true` (`L/InstrumentModels/src/blech/BlechKern.cpp:504–506`).
- Stufe → Stärke je Taste und Rest als Pegel (`L/InstrumentModels/include/InstrumentModels/gemeinsam/Dynamik.hpp:1–46`,
  BD1 a, BD3 a), gemessen am Dauerton (`InstrumentMeasure/Dynamics.hpp`) — für den Bogen direkt übertragbar, wenn die
  Stärke der Weg (v_B, β, F_B) ist.
- Rechenzeit mit laufender Expression: am Blech Kurven je Note statt je Frame (S272, 10 % → 2,6 %); dieselbe Falle droht
  hier, wenn `kraftZiel` je Takt aus Kurven gelesen würde (Vermutung).
- Vibrato mit Einsatz und Tiefe als Spur: `HandPath::setLanes` (`L/InstrumentCore/include/InstrumentCore/Handweg.hpp:69–72`),
  von der gezupften Saite genutzt.
- Der gestrichene Stab (`bar`) nennt `expression`, bleibt aber beim Pegel (`ToneCore.hpp:59`) — ein Vorbild, wie es **nicht**
  für die Bogen-Saite gelten sollte (F-3 a: Expression ist der Weg).

## 5. Was LumiViz schon hat

| Baustein | Pfad | Nutzen für Klasse 3 |
|---|---|---|
| Reibung nach Galluzzo Gl. 1 mit Friedlander-Hysterese, schon für „später Klasse 3 Saite“ angelegt (z_eff = 2 Z0 an der Saite) | `L/InstrumentModels/include/InstrumentModels/gemeinsam/Reibung.hpp:1–28`, `src/common/Friction.cpp` | wortgleich aus IC; der Kern `bar` nutzt ihn (`src/tonebar/ToneBar.cpp:356–406`, Fenster gestimmt KS3 a) — Beleg Bit für Bit gegen IC liegt in den Stab-Tests |
| `TubeCore` mit `ImpedanceMode`, `previous()`, `passThrough()`, `after()` | `L/InstrumentModels/include/InstrumentModels/gemeinsam/Rohr.hpp:122–154` | dieselbe Schnittstelle, die die Vorlage am Steg braucht (`H/Bogen.cpp:141–142`, `235–238`) |
| Umlauf-Filter der Saite (steife, gedämpfte Saite nach Valette / Woodhouse 2012, Thiran 5, Biquad-Allpässe, Verlust 8. Ordnung, kausal nach Kramers–Kronig) | `L/InstrumentModels/include/InstrumentModels/gemeinsam/Umlauf.hpp:1–89`, Tafel `src/pluck/RoundTripTable.cpp` | ersetzt Q-Filter 1. Ordnung und fehlende Steifigkeit der Vorlage; Saitenwerte (Zug, Masse, EI, η) statt Z0 + Q |
| Saitenschleife der gezupften Saite mit Körper am Steg im Takt, Durchgriff über alle Stegpunkte, Moden „genau für stückweise lineare Kraft“, Dämpfer über 5 kHz | `L/InstrumentModels/include/InstrumentModels/zupf/Schleife.hpp:1–63` | die Kopplung Saite–Körper mit Rückwirkung (Wolfton) ist hier schon passiv und mehrpunktig gelöst |
| **Punkte im Ring** (`RingPoint`): der Ring nahe am Steg geteilt, Hin- und Rückweg reinen Verzugs, Streuung je Punkt (Palm mute) | `…/zupf/Schleife.hpp:55–58`, `229–233` | Vermutung: der Ort, an dem eine nichtlineare Bogenstelle nahe am Steg (β ≈ 0,03–0,12) einsetzen kann — Machbarkeit nicht geprüft |
| Lagelauf / Handweg (Legato, Slide, Bend, Vibrato über die Lage, Direktform I bei laufender Länge GW5 a) | `L/InstrumentCore/include/InstrumentCore/Handweg.hpp`, `pluck/Strings.hpp` | Vibrato und Glissando als Längenänderung mit belegtem Nachführen (GW4 a: Energiepumpen beim Umstimmen war ein Fehler — betrifft die Vorlage, die die Länge je Takt ändert) |
| Saitensatz, bundlos (`CoreStringSet`, `CoreInfo::stringSet`) | `L/InstrumentCore/include/InstrumentCore/Tonkern.hpp:66–69` | Saitenwahl und Griff je Note statt „höchste leere Saite ≤ Note“ |
| Körper aus Bauplan oder Messung (`.lvinstbody`), `bridgeFrom`, Luftraum (Helmholtz/A0), Öffnungen, Rohr | `L/InstrumentBody/include/InstrumentBody/KoerperAmSteg.hpp:1–40`, `BuildPlan.hpp`, `AirCavity.hpp` | ein Violin-/Cellokörper könnte gerechnet (Bauplan mit f-Löchern) oder gemessen (Modalfit wie `classical_guitar.lvinstbodyfit`, `asset/loop/instrument_bodies/make_guitar.py`) werden; heute **kein** Streicherkörper unter `asset/loop/instrument_bodies/` |
| Messkette: `pitch` (YIN), `attackTransient`, `Teiltonmessung`, `Fundamental`, Lautheit (`AudioCore`), `Set`, `LevenbergMarquardt`, Stimmer-Muster (`StabStimmen` mit Bogenfenster, `ZungeStimmen`, `BlechStimmen`, `Dynamics`), `Anblasschwelle` | `L/InstrumentMeasure/include/InstrumentMeasure/` | Stimmer der Fenster (Muster KS3 a), Stufe → Stärke, Lautheit über den Umfang (Wächter LP3 a) |
| Abstrahlung als Leistung (minimalphasig) bzw. Hörorte am Körper | Blech LR26 a (`common/WaveLoop.hpp:25`); Zupf: Faltung je Stegpunkt in der App (`loop/StegTon`) | der fehlende Schritt Stegschnelle → Schall |
| Bestand App | `asset/loop/instruments/violin.lvinst`, `strings.lvinst`, `pizzicato_violin.lvinst` | nur Synthese-Schichten (Sägezahn), kein Modell — keine Rücksicht nötig |

## 6. Quellen

**Im Repo unter `bogen-saite/`:** `README.md`; `ic/` mit `README.md`, `modell-entwurf.md`, `modell.md`, `messplan.md`,
`offen.md`, `offene-fragen.md` (F-1 … F-9, alle entschieden), `quellen.md`, `aufnahmen.md`, `recherche/` (fünf Berichte
vom 2026-10-26: Physik/Rechenverfahren, Korpus/Dämpfer/Ensemble, Spielweisen/Steuerung, Aufnahmen, Moden und Waveguides);
`aufnahmen/` und `daten/` je nur `HERKUNFT.md`, `LADELISTE.tsv`, `SHA256SUMS` (Iowa MIS 2012 mono und stereo, TinySOL,
TU-Note Violin, VSCO 2 CE, CNSM Zenodo 18696786, Lampis Zenodo 13374477). Kein eigener Bericht von LumiViz bisher.

**Externe Ablage, Dokumente** (`docs/archiv/Index_quellen.md:24–28`, Stand 2026-12-11): unter `quellen\bogen-saite\` nur
drei PDFs — Maestre, Scavone & Smith 2013 (Admittanz-Modalfit), Russo, Ducceschi & Bilbao 2022 (modale Bogensaite),
Chatziioannou & Mayer 2025 (Rababs). Unter `gezupfte-saite` dazu Elie 2012 (Diss., Schwingungscharakterisierung
Saiteninstrumente), Elie u. a. 2011 (Stegadmittanz hoch), unter `body` u. a. MAESSTRO (`Index_quellen.md:83–85`, `180`).
Suche nach Galluzzo, Schoonderwaldt, Guettler, Chudy, Zhang, Woodhouse 2014, Pätynen, Serafin, Desvages, Demoucron,
Bissinger, Askenfelt (Streicher) im Index: **kein Treffer** (Reichweite: nur dieser Index, grep über Dateinamen).
`IC/quellen.md:4–5` sagt: „Unter `quellen/` liegt noch keine Datei. PDFs liegen im Cache der Claude-Sitzung“ — die in IC
„nachgelesenen“ Kernquellen (Galluzzo 2017, Woodhouse 2014, Zhang & Woodhouse 2014, Schoonderwaldt 2008, Guettler &
Askenfelt 1997, Chudy 2013) sind also **nicht abgelegt**; ihre Seitenangaben lassen sich heute nicht gegenlesen.

**Externe Ablage, Aufnahmen und Messdaten** (`docs/archiv/Index_samples.md:37–42`, `122–179`): CNSM (drei Violinen:
Stegadmittanz, Bewegung, Audio; 1,7 GB), Iowa MIS 2012 stereo (Vl 72, Va 66, Vc 48, Kb 78; 7,5 GB), Lampis 13374477
(Stegkraft beim Anstreichen von Cello-G-Saiten, Kraft und Beschleunigung systematisch, 37 295 WAV, 50 kHz; 4,8 GB),
TinySOL Streicher (1193 WAV), TU-Note Violin (2,1 GB), VSCO 2 CE Streicher. Die Monofassung Iowa hat im Repo eine
`HERKUNFT.md`, steht aber nicht im Index — ob sie liegt, **nicht geprüft**. **Nicht geladen:** Lampis-Saitenantworten
Zenodo 17749111 (Roboterbogen, Fenster über β, F, v_B; 44 GB Teil 1, F-9-1 a zurückgestellt), Pàmies-Vilà 17207713 /
17201350 / 10696680 (Bogentechniken, Bogenwechsel) (`IC/aufnahmen.md:29`, `41–45`).

**Lücken — Größen ohne Quelle:**

- Korpus: Stärken (und Güten) aller Moden außer der Cello-Wolfmode; Viola und Kontrabass ganz (Askenfelt 1982 „nicht
  erreicht“); Steghügel nur Frequenz. CNSM (Violine) liegt vor, der Modalfit (F-7 a) ist nie gelaufen.
- Abstrahlung Steg → Schall: keine Quelle im Modell, keine Richtwirkung (Pätynen & Lokki nur Bericht).
- Saiten: Güte bzw. Verlust je Saite (nur je eine Saite belegt), Biegesteife außer Cello D3, Z0 von Viola/Kb nur Händler;
  Torsion.
- Bogen: Abstand zum Steg außer Cello; v_B-Weg über pp … ff; Kraft als Funktion der Stärke (F-3 a) — „keine
  veröffentlichte Abbildung auf (vB, β, F) gefunden“ (`IC/modell-entwurf.md:111`); Ansatz/Bogenwechsel-Zeiten; Pizzicato-
  und Col-legno-Stoß.
- Reibung: welche der beiden Kurven Galluzzos; thermische Stoffwerte (Woodhouse 2003 „nicht erreicht“).
- Dämpfer, Ensemble-Streuung, Vibrato-Tiefe je Register (MacLeod nur Abstracts).

## 7. Risiken und offene Fragen für einen Teilplan (nach Gewicht)

1. **Ausgang ohne Abstrahlung, Korpus ohne belegte Stärken → Lautheit und Klangfarbe über den Umfang unbekannt.** Kein
   Test misst Lautheit je Taste; die Doku selbst meldet an der Violine A4 einen Grundton 30 dB unter H2. Wie bei Zunge und
   Blech ist ein Gefälle weit über 15/22 LU zu erwarten (Vermutung). **Zuerst messen:** Lautheit (R128 aus `AudioCore`) je
   Taste bei pp/mf/ff für alle vier, Spanne, größter Sprung; Teiltonspektrum je Taste gegen Iowa/TinySOL (M3).
2. **Die gestimmten Fenster sind unruhig und schmal; „spielt“ ist schwach definiert** (±50 Cent, Haften > 50 %). Sprünge
   um Faktor 3–10 zwischen Nachbartasten (§2), Fenster mit oben < 0,05 N (Viola 62, 87), fehlende Punkte werden still von
   Nachbarn überbrückt. Damit kann die gewählte Kraft bei mittlerer Stärke oder an einer Taste ohne Fenster außerhalb des
   Spielbereichs liegen (kratzen, Oktave, stumm). **Zuerst messen:** je Taste und Stärke 0 / 0,25 / 0,5 / 0,75 / 1:
   schwingt, Tonhöhe ±10 Cent mit unabhängiger Messung, Haftanteil, Schlupfe je Periode (Helmholtz, nicht nur RMS);
   dazu der Prüfstein M2: Fenster der Saite **ohne Korpus** gegen Lampis (liegt im Archiv; die Saitenantworten 17749111
   nicht).
3. **Expression-Weg widerspricht dem Entscheid F-3 a.** F-3 a: „leiser: langsamer, weiter vom Steg, weniger Kraft“
   (`IC/offene-fragen.md:96–100`); der Code ändert nur v_B und F_B, der Abstand bleibt fest (`H/Bogen.cpp:160`). Dynamik
   damit höchstens rund 14 dB (v_B 1 : 5) — gegen Iowa pp/ff nicht geprüft. Für LumiViz kommt Stufe → Stärke (BD1 a /
   BD3 a) dazu.
4. **Saite zu einfach gegen den Stand der gezupften Saite:** keine Steifigkeit, Verlust nur 1. Ordnung bei konstanter Q,
   nur am Sattel; Stimmkorrektur bis 4,6 % (rund 78 Cent) ohne genannte Ursache (Vermutung: Laufzeit des Stegs bzw. der
   Lagrange-Lesung, nicht geprüft). Mit dem Umlauf-Filter und der Schleife aus `zupf/` ändert sich das Fenster — die
   Stimmung ist danach ganz neu.
5. **Laufende Anregung fehlt ganz** (§4); Längenänderung je Takt ohne das Nachführen aus GW5 a kann Energie pumpen
   (Befund S237 an der gezupften Saite). **Zuerst messen:** Vibrato 30 Cent und Glissando hin und zurück gegen gehaltenen
   Ton (Pegel je Teilton).
6. **Determinismus und Compiler:** die Reibung ist ein Schnitt mit Hysterese (Newton mit Rückfall) in einem chaotischen
   System; Abdrücke der Vorlage nur gcc = clang unter Linux. Unter MSVC und clang-cl (`/clang:-ffp-contract=off`) nicht
   gerechnet; die Stab-Übernahme (gleicher Baustein) ist Bit für Bit gelungen — ein Hinweis, kein Beleg für die Saite.
7. **Kleinere Fehler in der Vorlage:** Pizzicato-Abstand laut Kommentar doppelt, im Code nicht; Mittel zweier Takte als
   Dezimierung; Dämpfer −1,9 statt −5 … −13 dB; Haften 0,82 statt 0,92; Viola C3 stumm.
8. **Quellenlage:** die in IC gelesenen Kernquellen liegen nicht im Archiv (§6) — jede Zahl „nachgelesen“ ist heute nicht
   gegen die Seite prüfbar; vor einer Herleitung neu beschaffen (über Patrik, `dld\`).
9. **Rechenzeit:** 1,9 % unter Linux für eine Stimme; mit Umlauf-Filter, Körper am Steg (viele Moden) und Ensemble ×N
   unbekannt; Grenze 4,6 % (RZ1-1 a).

**Offene Fragen für den Teilplan** (nur benannt, nicht als Entscheidungsvorlage): Umzug Bit für Bit als Beleg zuerst (wie
34m-1) oder gleich Rechenfassung 2 auf `zupf/`-Schleife und `RoundTrip`; Körper gerechnet (Bauplan) oder gemessen (Modalfit
CNSM, Maestre 2013) — und für Viola/Kb welcher; Abstrahlung wie Zupf (Faltung je Stegpunkt in der App) oder im Kern;
welche Instrumente ausgeliefert werden (Viola, Kb ohne Korpusquelle); Ensemble als Kern-Rechenweg oder als App-Schicht;
Lampis 17749111 laden (44 GB) für M2.

**Reihenfolge der ersten Messungen am Ton** (Vorschlag, ohne Entscheid): (a) Vorlage in LumiViz als Probe bauen und je
Taste/Stärke: NaN, stumm, Tonhöhe, Haftanteil, Lautheit, Spanne über den Umfang — wie der Befund S188/S245 an Zunge und
Blech; (b) Saite ohne Korpus gegen Lampis (Fenster, Einschwingen); (c) Teiltöne gegen Iowa/TinySOL bei pp/mf/ff;
(d) Rechenzeit unter beiden Compilern auf CCD2 mit Taktprobe.
