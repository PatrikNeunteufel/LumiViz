# Klasse 8 Rohrblatt und Rohr — Bestandsaufnahme der IC-Vorlage vor einem Teilplan

> **Sitzung:** LumiViz S274 (Agent, Bestandsaufnahme vor einem Teilplan)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Kürzel der Pfade: **H** = `harvest/instruments-calculation/rechnung/klassen/08_rohrblatt_rohr/`, **HG** =
`harvest/instruments-calculation/rechnung/gemeinsam/`, **IC** = `projects/apps/LumiViz/docs/modellierung/rohrblatt-rohr/ic/`,
**IM** = `projects/libs/InstrumentModels/include/InstrumentModels/`, **LR** = `projects/apps/LumiViz/docs/modellierung/lippe-rohr/`.
Nichts wurde gebaut oder ausgeführt; alle Zahlen zum Verhalten der Vorlage stammen aus ihrer eigenen Doku (IC-Sitzung 4,
2026-10-30) und sind in LumiViz **nicht nachgemessen**.

## 1. Instrumente der Vorlage

| Instrument | Umfang (MIDI, klingend) | Register ab | spielbar | Bohrung | Datei:Zeile |
|---|---|---|---|---|---|
| Klarinette (B♭) | 50–82 (D3–B♭5; Altissimo offen) | 69 (A4, Duodezime) | ja, „ungemessen“ | Profil nach Debut, Kergomard, Laloë 2005 (nur Bericht, „vor Übernahme am Original prüfen“), 11 Punkte, 664 mm, Becher 60 mm | H/Vorgaben.cpp:71–94 |
| Sopransaxophon | 56–87 | 74 (Oktave) | ja, „Blatt der Klarinette übertragen“ | Kegel 1,74°, 710 mm ab Ø 9,2 mm, Mundstück 2,25 cm³ (Chen, Smith, Wolfe 2009, nur Bericht) | H/Vorgaben.cpp:96–117 |
| Tenorsaxophon | 44–75 | 62 | ja | Kegel 1,52°, 1490 mm; Abschnitt und Mundstück **abgeleitet** (fehlender Kegel im Verhältnis der Längen, 23 cm³, Rechnung) | H/Vorgaben.cpp:119–143 |
| Altsaxophon | 49–80 | 67 (Annahme „18 Halbtöne“) | ja | Kegel r = 6,25 mm + 0,028·x über 1,05 m (Petersen u. a. 2020 Tab. A1; Länge Ukshini & Dirckx 2025 — beide selbst gelesen, CC BY 4.0); Mundstück 9,1 cm³ (Rechnung) | H/Vorgaben.cpp:145–173 |
| Oboe | 58–91 | 76 | **nein** — „das Blatt der Klarinette treibt die Oboe nicht (7/36)“ | Kegel aus Mamou-Mani u. a. Abb. 11 abgelesen, Becher als Verlängerung (Rechnung) | H/Vorgaben.cpp:175–205 |
| Fagott | 34–75 | — | **nein**, Gerüst ohne Bohrung | — | H/Vorgaben.cpp:207–210 |

**Griffe und Tonlöcher:** es gibt **keine** Tonlöcher und keine Grifftabelle. Je Note eine **wirksame Länge** der Bohrung
mit offenem Ende, durch das Modell gestimmt (`stimme`, H/Rohrblatt.cpp:250–363; Kopf H/Rohrblatt.hpp:16–20). Hinter der
wirksamen Länge ersetzt ein „Gitter offener Tonlöcher“ als Abschluss die übrigen Löcher (`gitterGrenzeHz` 1500 Hz für alle
Instrumente, H/Rohrblatt.hpp:64, H/Rohrblatt.cpp:78–79). Das zweite Register entsteht nicht aus einem Registerloch, sondern
indem die erste Mode mit 0,1 multipliziert wird (H/Rohrblatt.cpp:92, Wert H/Rohrblatt.hpp:60, „offen“). Gabelgriffe,
halbgedeckte Löcher, Triller: nicht vorhanden. Die gestimmten Kurven (Länge, Schwelle, Obergrenze je Note) liegen in
H/Stimmung.inc für Klarinette, Sopran, Tenor, Alt; beim Tenor fehlen den Noten 51–52 Schwelle und Obergrenze (Stimmung.inc:17–18,
„ohne Fenster: kein Punkt“, H/Rohrblatt.cpp:353), beim Alt den Noten 51–60 (Stimmung.inc:23–24).

## 2. Rechengesetz der Vorlage

### 2.1 Blatt (Einzelrohrblatt, ein Freiheitsgrad)

- Gleichung m·ÿ + m·g·ẏ + k·y = S_r·Δp + F_Bahn + F_Zunge, y zur Bahn hin positiv (nach innen schlagend), Spalt h = H − y
  (H/Rohrblatt.hpp:9–14, Rechnung H/Rohrblatt.cpp:167–192).
- Fluss nach Bernoulli U = w·max(h, 0)·√(2|Δp|/ρ)·sgn Δp, plus **Fluss des Blatts** S_r·ẏ (H/Rohrblatt.cpp:170–179); mit
  p = p_vorher + D·U geschlossen gelöst (quadratische Formel, H/Rohrblatt.cpp:173–181). Keine Strahlverluste, kein
  Druckrückgewinn, keine Vena contracta.
- **Schlagen:** Kontakt erst bei h < 0 (also wenn das Blatt den ganzen Ruhespalt geschlossen hat), Kraft nach Hunt–Crossley
  k_lay·h²·(1 + r_lay·ẏ) (H/Rohrblatt.cpp:183); der Exponent 2 ist aus der Einheit „N/m2“ der Tabelle **gedeutet**
  (H/Rohrblatt.hpp:12–13). Die gekrümmte Bahn (y_lay = 0,246 mm bei Chatziioannou) ist nicht abgebildet.
- Zeitschritt: vier Teilschritte je Takt, Schnelle vor Lage (semi-implizit), Druck aus dem Rohr im Takt fest
  (H/Rohrblatt.cpp:22, 167–192).
- **Werte (Klarinette, für alle übertragen):** m = 3,25 mg (Chatziioannou u. a. 2019 Tab. I, **nur Bericht**), Resonanz
  ω_r = 2π·1500 und q_r = 0,4 (Silva u. a. 2007 Fig. 1, **nur Bericht**), daraus k = m·ω_r² ≈ 289 N/m und g = q_r·ω_r
  (H/Rohrblatt.hpp:65–70). Begründung im Kopf: mit Chatziioannous k = 1765 N/m und g = 3000 1/s „quietschte das Modell bei
  1,7 kHz“. **Befund dieser Bestandsaufnahme:** der Satz ist geflickt — Masse aus einer Quelle (Blasmaschine), Resonanz und
  Güte aus einer anderen (Modell mit Lippe, dort dimensionslos gerechnet); kein Satz der Literatur trägt m = 3,25 mg zusammen
  mit k ≈ 289 N/m.
- Ruhespalt H = 0,41 mm (Chatziioannou, nur Bericht); Breite w = 12 mm (**offen**); Schließdruck p_M = 8 kPa (**offen**),
  daraus S_r = k·H/p_M (H/Rohrblatt.cpp:131) ≈ 1,5·10⁻⁵ m² (eigene Rechnung, nicht nachgeprüft gegen eine Quelle);
  k_lay 1,97·10⁶, r_lay 2 (Chatziioannou, nur Bericht) (H/Rohrblatt.hpp:71–75).
- **Lippe/Ansatz** ist kein eigener Parameter: sie steckt nur pauschal in q_r = 0,4. Almeida u. a. 2013 (Schwelle 4 → 2 kPa
  mit steigender Lippenkraft, IC/recherche/2026-10-26_physik_spielweisen.md:84–89) ist nicht umgesetzt.
- **Zunge:** drückt das Blatt bis zum Einsatz zu und gibt es in 10 ms linear frei (H/Rohrblatt.cpp:155–156, 184–188),
  Steife 3,16·10⁴ linear (Chatziioannou, Exponent offen); Flatterzunge periodisch (H/Rohrblatt.cpp:157–162).
- **Doppelrohrblatt** (Oboe, Fagott): nicht vorhanden (H/Vorgaben.cpp:197–202).

### 2.2 Bohrung

- Eingangsimpedanz aus Übertragungsmatrizen, Kegelstümpfe als Treppe von Zylindern ≤ 1 mm (HG/Rohr.cpp:5–7), Wandverluste
  erster Ordnung „aus dem Gedächtnis, offen“ (HG/Rohr.hpp:7–14). In LumiViz wortgleich übernommen (IM/gemeinsam/Rohr.hpp:7–36;
  `kStufeM` 1 mm, `projects/libs/InstrumentModels/src/gemeinsam/Rohr.cpp:21`).
- **Mundstück** der Saxophone und der Oboe: ein Volumen parallel zum Eingang, 1/(iωC + 1/Z) (H/Rohrblatt.cpp:39–47). Die
  Klarinette: das Mundstück als Zylinder 14,8 mm bis 89 mm (Annahme, H/Vorgaben.cpp:81–82).
- **Rohr im Zeitbereich:** die IC-Fassung von `RohrKern` — je Spitze von |Z| eine Mode zweiter Ordnung, Höhe = Spitze, Güte
  aus der Halbwertsbreite (HG/Rohr.hpp:16–19, `grifModen` H/Rohrblatt.cpp:83–94, Raster 20–9000 Hz, Schritt 2 Hz, 16 Moden).
  Spitzen mit Q < 5 werden verworfen (H/Rohrblatt.cpp:21, 89–91), weil ihre Flanken gerade Teiltöne +10 dB über H1 gaben.
- **Legato:** Moden des neuen Griffs in 10 ms überblendet (Maestre 2018; H/Rohrblatt.cpp:143–147).
- Zylindrisch (Klarinette) gegen konisch (Saxophone): nur über das Profil, ein Rechenweg. Die Probe 1 : 3 : 5 gegen 1 : 2 : 3
  prüft der Test (H/test_rohrblatt.cpp:55–65).
- **Register/Überblasen:** statisch je Note über `registerAb`; das Modell ist mehrstabil, darum wird je Note ein
  **Druckfenster** gesucht (`stimme`, H/Rohrblatt.cpp:276–343) und der Druck auf dessen Obergrenze geklemmt
  (H/Rohrblatt.cpp:128–129).

### 2.3 Abschluss

`Abschluss::Offen` (Levine–Schwinger, kleine ka, „offen“, HG/Rohr.hpp:13–14), mit dem Tonlochgitter als Überblendung
Z_L → Z_c mit x⁸/(1 + x⁸), x = f/1500 Hz (HG/Rohr.cpp:113–118; Form des Übergangs „offen“, Benade aus dem Gedächtnis,
IC/offen.md:14). Beim längsten Griff ohne Gitter (H/Rohrblatt.cpp:78–79).

### 2.4 Abstrahlung

Monopol iωρ/(4π)·U_Ende je Mode als komplexes Gewicht aus der Kettenmatrix (H/Rohrblatt.cpp:49–61), **ohne** das Gitter
(H/Rohrblatt.cpp:113–117) — „die Abstrahlung durch die offenen Löcher oberhalb der Grenze ist damit unterschätzt“ (ebd.,
IC/offen.md:15). Abgestrahlt wird am Ende der wirksamen Länge, nicht an Löchern und Becher getrennt. Pegel über
`ausgangBezug` aus einer Note in der Mitte (H/Vorgaben.cpp:28–41). Atemgeräusch: Rauschen × Spalt, „nicht physikalisch“,
Pegel 10⁻⁵ offen (H/Rohrblatt.cpp:199–204).

### 2.5 Vorgaben mit Belegkraft (Zusammenfassung aus IC/modell.md:36–49)

| Größe | Belegkraft laut Vorlage |
|---|---|
| Bohrung Klarinette | nur Bericht (Debut-Tabelle umformatiert, am Original **nie** geprüft) |
| Bohrung Sopran / Tenor | nur Bericht / Tenor-Mundstück Rechnung |
| Bohrung Alt | Quelle (Petersen 2020, Ukshini 2025), Mundstück Rechnung |
| Tonlochgitter 1500 Hz, x⁸ | offen (Gedächtnis), für die Saxophone übertragen |
| Blatt m / ω_r, q_r | nur Bericht (zwei Quellen gemischt) |
| Breite, p_M, Registerloch ×0,1, Zunge 10 ms, Atem, Vokaltrakt | offen |
| Druck P_max Klarinette 5,4 kPa, Sax 7,8 kPa | nur Bericht (Fuks & Sundberg), Sax vom Alt übertragen |

## 3. Tests der Vorlage

**Was sie prüfen** (H/test_rohrblatt.cpp; Ergebnisse laut IC/modell.md:59–70):

- Zylinder 1 : 3 : 5 (±5 %), Kegel 1 : 2 : 3 (±8 %), ungestimmt, an **einer** Länge 0,5 m (:55–65).
- Klarinette: jede **dritte** Note bei pp/mf/ff, ≥ 90 % auf ±10 Cent (:67–92; gemeldet 32/33, D4 mf springt +1926 Cent);
  Schwelle 1,5–6 kPa (Quelle verlangt 2–4 kPa; die eigene Doku nennt 2,5–6 kPa, IC/modell.md:65).
- Chalumeau D3–C4: gerade Teiltöne schwach, ≥ 2/3 der Noten (:94–119); Anstieg mit Zunge 100–3000 dB/s an **einer** Note (G3).
- Legato (eine Kette, ±20 Cent), Bend nur abwärts, Bend nach oben bitgleich, Flatterzunge ≠ ohne, rms(ff) > rms(pp) (:121–154).
- Saxophone: nur die **mittlere** Note bei mf auf ±15 Cent (:156–167). Oboe, Fagott still.
- Determinismus, zwei Abdrücke (Klarinette m60 mf, Alt m70 mf), Rechenzeit Klarinette D3 unter einer Grenze „hier“ (:178–197;
  IC meldet ≈ 5 % bei Grenze 6,4 %, IC/modell.md:70).

**Was sie nicht prüfen:** Lautheit über den Umfang (kein Wert in LU, kein Wächter); jede Taste bei jeder Stärke (nur jede
dritte Klarinettennote, je Saxophon eine Note); NaN/Inf; Dauerton über 0,6 s; andere Raten als 48 kHz (der Test rechnet fest
mit 48000, :49); Spektrum oder Pegel gegen eine Aufnahme; Tonhöhe unabhängig gemessen (die Messung ist dieselbe wie im
Stimmer, H/Rohrblatt.cpp:209–227 — Kern und Prüfung teilen die Messkette); Impedanz gegen eine Messung; Vibrato; Einschwingen
außer G3; Lautstärke- oder Helligkeitsverlauf über die Stärke außer „lauter“; Passivität der Modensumme.

**Was die IC-Doku selbst offen, angenommen oder fehlerhaft nennt** (IC/offen.md:6–26, IC/messplan.md:61–62):

- Tonlöcher nicht gebaut; Gitter 1500 Hz und x⁸ aus dem Gedächtnis; Abstrahlung oberhalb f_c unterschätzt; Moden mit Q < 5
  weggelassen.
- Saxophone **mehrstabil**, schmale Fenster (Sopran Note 66: ein Rasterpunkt); Tenor zwei Noten ohne Fenster; Alt tiefe Lage
  51–61 überbläst in die Oktave, nur **21/33** Prüfpunkte auf ±10 Cent (IC/modell.md:13–15).
- Klarinette D4 mf springt auf die Duodezime (Befund).
- Blattwerte für die Saxophone von der Klarinette übertragen; Registerloch ×0,1, Zunge 10 ms linear, Atem 10⁻⁵, Vokaltrakt,
  Vibrato Cent → Druck: offen.
- Oboe: Doppelrohrblatt ohne Quelle, mit dem Klarinettenblatt 7/36 (Befund); Fagott ohne Bohrung.
- **Vibrato trägt fast keine FM:** verlangt 25 Cent über den Druck, gemessen 0,10–0,17 Cent (IC/messplan.md:62).
- Hörproben 42 WAV, „gehört: noch nicht“ (IC/modell.md:77–78); Iowa als Bezug geplant, **nichts heruntergeladen**
  (IC/aufnahmen.md:4).

## 4. Laufende Anregung (Spuren über die Zeit)

Die Vorlage trägt **keine** Spuren:

- Blasdruck `druck0` wird einmal aus `expression` gewählt (H/Rohrblatt.cpp:129–130) und nur mit einer festen Hülle (Zunge
  2 ms bzw. Atem 30 ms an, 30 ms ab) und dem Vibrato moduliert (H/Rohrblatt.cpp:148–153). Kein Crescendo.
- Lippe/Ansatz: nicht vorhanden (Abschnitt 2.1).
- Vibrato: fest Cent und Hz je Ton, umgesetzt als Druck ±0,1 % je Cent (H/Rohrblatt.cpp:151–153) — am Modell wirkungslos
  (0,1–0,17 Cent bei verlangten 25, IC/messplan.md:62).
- Pitch: ein fester Wert je Ton, nur abwärts, als **feste** Resonanz des Vokaltrakts unter der **ersten** Note der Kette,
  gekappt bei 300 Cent (H/Rohrblatt.cpp:123–125); bei Legato bleibt die Resonanz an der ersten Note (Vermutung: der Bend
  wirkt auf spätere Noten der Kette anders; nicht geprüft).
- Kette: Griffwechsel als Überblenden der Moden (H/Rohrblatt.cpp:143–147); die Gewichte der Abstrahlung springen beim
  Wechsel ohne Überblenden (H/Rohrblatt.cpp:198, `gewichte[aktiv]`) — Vermutung: hörbarer Sprung am Griffwechsel, nicht geprüft.
- Register und Druckgrenze gelten für die erste Note der Kette (`n0`, H/Rohrblatt.cpp:126–129); eine Kette über die
  Registergrenze nimmt Schwelle und Obergrenze der ersten Note.

Klasse 7 hat dafür in 34m-8 Spuren in Frames (`expressionVerlauf`, `pitchVerlauf`, `vibratoVerlauf`,
IM/blech/Blech.hpp:201–204), Stufe → Stärke je Taste (IM/gemeinsam/Dynamik.hpp) und Schalter-Spuren; diese Muster fehlen in
der Vorlage ganz.

## 5. Was aus Klasse 7 nutzbar ist

| Baustein | Pfad | Urteil | Begründung |
|---|---|---|---|
| `Rohr` (Luft, Abschnitt, Bohrung, Kettenmatrix, Eingangsimpedanz, Abschlüsse) | IM/gemeinsam/Rohr.hpp, src/gemeinsam/Rohr.cpp | **passt, braucht Erweiterung** | Kegelstümpfe als Treppe tragen Klarinette und Kegel; `Abschluss::Unbeflanscht` nach Silva u. a. 2009 (an der Quelle nachgelesen S253, IM/gemeinsam/Rohr.hpp:71–78) ersetzt Levine–Schwinger kleiner ka; `gitterGrenzeHz` ist schon da (:91–94). **Fehlt:** ein Seitenloch als Glied der Kette (Keefe 1982 / Dalmont, offen und geschlossen, mit Kamin), damit Griffe aus einer Bohrung mit Löchern entstehen statt aus einer wirksamen Länge; ein Registerloch als solches. Die Wandverluste und die Luftwerte bleiben „aus dem Gedächtnis“ (:7–14, :47–48). |
| `RohrKern`, `impedanzModen`/`modenAusBetrag` | IM/gemeinsam/Rohr.hpp:122–165 | **passt nicht als Rechenweg** | genau der Weg der Vorlage; an der Klasse 7 gemessen: Höhen aus den Spitzen +9 … +98 %, −3 … −7 Cent (LR/2026-12-07_S250_herleitung.md:288–297), Güten aus der Halbwertsbreite ab ~1 kHz falsch (IM/gemeinsam/Modalresonator.hpp:9–11). Das Verwerfen der Moden mit Q < 5 in der Vorlage ist sehr wahrscheinlich dasselbe Symptom (Vermutung). Nur noch als Prüfgröße. |
| `Rohrschleife` (`SchleifenFilter`, `firFest`, `abstrahlFaktor`, `schleifenFilterFestJe`) | IM/gemeinsam/Rohrschleife.hpp | **passt für die Klarinette, mit Erweiterung**; Kegel: **passt nicht direkt** | Reflexion und Abstrahlung des Rests hinter einem Zylinder als FIR (2048 / 512 Takte); der Rest wäre Becher plus offene Löcher je Griff. `abstrahlFaktor` (Leistung über alle Richtungen, LR26 a) passt für das Ende; Abstrahlung **aus mehreren Löchern** fehlt. Für Kegel ist der Bezug „Zylinder mit Z_c“ nicht gegeben (Kugelwellen, Impedanz am Kegelstumpf frequenzabhängig) — Vermutung, nicht gerechnet. |
| `Wellenschleife` (Eingangsglied, Zylinder als Verzögerung, zwei Sätze gemischt) | IM/gemeinsam/Wellenschleife.hpp | **passt für die Klarinette, mit Erweiterung** | Mundstück als Eingangsglied, Zylinder als Verzögerung, Rest je Griff; die Schnittstelle vorher/durchgriff/nachher ist unabhängig vom Erreger (:14–17), ein nach innen schlagendes Blatt kann sie lösen. **Fehlt:** mehr als zwei/vier Sätze (je Griff ein Satz und Überblenden beim Griffwechsel — heute linear zwischen zwei Sätzen nach Zug/Hand, :37–45); `setzeZylinderLaenge` gibt es (:47). Schmettern (β) ist für Holz nicht nötig (β = 0). Für Kegel: passt nicht (eine Verzögerung ebener Wellen bildet den Kegel nicht ab; die Reflexionsfunktion eines Kegelstumpfs ist nicht kurz — Vermutung nach Lehrbuch, nicht gerechnet). |
| `Modalresonator` (Pole aus der Übertragung, komplexe Residuen, passiv, Ausgang Bank + FIR) | IM/gemeinsam/Modalresonator.hpp | **passt für Kegel (Saxophone, Oboe, Fagott), braucht Erweiterung** | der Weg von Maestre 2018 in der gemessenen Fassung der Klasse 7 (32 Pole, Spitzen ≤ 1,4 Cent, passiv, :13–16). **Fehlt:** viele Griffe je Instrument (je Taste ein Satz Pole/Residuen, Überblenden beim Griffwechsel wie `blendeAuf`), die Rechenzeit beim Vorbereiten (Alphorn: eine Bohrung 1,16 s auf Threads, LR24 a, Steckbrief CLAUDE.md) mal ~30 Griffe — Ladezeit, Speicher oder Ablage in Datei sind offen; ein Mundstückvolumen bzw. die Nachgiebigkeit des Blatts in der Anpassung. |
| `Polbank`, `Skalarprodukt`, `Avx` | IM/gemeinsam/Polbank.hpp, Skalarprodukt.hpp, Avx.hpp | **passt so** | erregerunabhängig, bitgleich skalar/AVX. |
| `Dynamik` (Stufe → Stärke je Taste, Rest als Pegel) | IM/gemeinsam/Dynamik.hpp | **passt so** | für jeden Kern mit dauernder Anregung gebaut (:5–12). Eine zweite Achse (Lippe neben Druck) wäre eine Erweiterung, falls die Expression ein Weg in (Druck, Lippe) wird. |
| `blech/Blech` (Spiel, Lippe, Tasten, Spuren, Vokaltrakt, Growl, Dämpfer) | IM/blech/Blech.hpp, src/blech/Blech.cpp | **Muster passt, Erreger passt nicht** | Lippe nach außen schlagend (:14–16) gegen Blatt nach innen mit Bahn und Zunge — der Erreger ist neu. Übernehmbar als Muster: `Taste` mit Griff (:76–84), Spuren in Frames (:201–204), Vokaltrakt in Reihe (:157–159, 206), Einschwingen LR16 a, Nachklang `releaseTime`. Dämpfer, Zug, Schmettern entfallen. |
| `blech/BlechKern` (Tafel, Werte ↔ Spiel, Adapter) | IM/blech/BlechKern.hpp | **Muster passt** | Gruppen *Bore*, *Mouthpiece*, *Blowing*, *Tunable*, gestimmte Kurven je Note; für Klasse 8 kämen *Reed*, *Fingering* (Löcher je Griff) dazu. |
| `blech/Bohrungen` | IM/blech/Bohrungen.hpp | **Muster passt** | vermessene Bohrungen mit Fundstelle je Punkt; für Klasse 8 neu zu belegen. |
| Stimmer `BlechStimmen`, Messkette `BlechMessung`, `Anblasschwelle`, `Dynamik` (Measure) | `projects/libs/InstrumentMeasure/include/InstrumentMeasure/` | **Muster passt, Analyse braucht Anpassung** | die lineare Stabilitätsanalyse (Anblasschwelle.hpp:5–12) ist für die Lippe hergeleitet (G mit ω_L, nach außen); für das Blatt ändern sich Vorzeichen und die Flussgleichung (Blattfluss S_r·ẏ) — eine eigene Herleitung, keine Übernahme. Messkette und Wächter „jede Taste spricht an“ übertragbar (nicht im Einzelnen gelesen). |

## 6. Quellen

**Im Repo unter `docs/modellierung/rohrblatt-rohr/`:** README.md (12 Zeilen, „noch kein Kern gebaut“), `ic/` mit README,
aufnahmen, messplan, modell-entwurf, modell, offen, offene-fragen, quellen und `ic/recherche/` mit zwei Berichten
(2026-10-26_physik_spielweisen.md, Agent, 286 Zeilen; 2026-10-26_moden_und_waveguides.md, Sitzung). **Kein** eigenes
`recherche/` außerhalb von `ic/`, keine Herleitung, keine Proben. Gemeinsame Rohr-Doku: `docs/modellierung/rohr/ic/` (nicht
gelesen).

**Externe Ablage laut Index** (`docs/archiv/Index_quellen.md`):

- `quellen/rohrblatt-rohr/` (System :333–338, Wechselplatte :702–707): `2506.16220v3.pdf` (vereinfachtes Sopransaxophon),
  `oboes_paper_revised_submitted.pdf` (Mamou-Mani u. a.), `Petersen_et_al_2020_ActaAcustica_4_13_Saxophon.pdf`,
  `Ukshini_Dirckx_2025_Acoustics_7_15_Altsaxophon.pdf`. Das sind **vier** Dateien.
- `quellen/rohr/`: Ernoult u. a. 2021 (Rekonstruktion von Bohrungen, Elementarinstrument) (:329–331).
- Aus der Klasse 7 mitnutzbar: `Silva_etal_2008_RadiationImpedanceCylindricalPipe` (:269; der Abschluss), Cabaret u. a. 2023
  „Experimental Database Resonators“ (Inhalt für Holz nicht geprüft), Velut 2016/2017 (Lippe nach außen — als Gegenstück).
- Klasse 10 (Zunge): Tarnopolsky/Fletcher, Millot/Baumann u. a. — Durchschlagzungen, für das Rohrblatt nur am Rand.
- **Nicht in der Ablage:** Chatziioannou u. a. 2019 (Blattwerte), Silva u. a. 2007 (ω_r, q_r), Debut, Kergomard, Laloë 2005
  (Bohrung Klarinette), Chen, Smith, Wolfe 2009/2011 (Saxophon, Vokaltrakt), Almeida u. a. 2007/2013/2016, Dalmont, Gilbert,
  Ollivier 2003 (Kennlinie), Dalmont & Frappé, Taillard u. a. 2014 (Blätter gemessen), Li u. a. 2016 (Zungenstoß), Fuks &
  Sundberg (Blasdruck), Keefe 1982 (Tonloch), Maestre, Scavone, Smith 2018 (Legato), Scavone (Tonloch, Vokaltrakt),
  Chaigne & Kergomard 2016 (Lehrbuch; Verluste, Kegel), Bilbao (keine Holzbläser-Arbeit im Index). Die Stichworte Dalmont,
  Chaigne, Kergomard, Scavone, Bilbao treffen im Index nur Dateien anderer Klassen (Saite, Flügel, Zunge).
- `Index_samples.md`: **keine** Aufnahme eines Holzblasinstruments (nur Klasse 1–3, Gesang, Loops; TinySOL nur Streicher,
  :152–157). Iowa, TinySOL-Bläser, Good-Sounds, VSCO, VCSL-Tenorsax, MIPCAT sind nur in IC/aufnahmen.md genannt, nicht geladen.
- `Index_hoerproben.md`: `IC/08_rohrblatt_rohr` (49 Dateien) und `IC_vor_S186/08_rohrblatt_rohr` (56), Stand „offen“ (:42, :51).

**Lücken — Größen ohne Quelle (oder nur „nur Bericht“):**

| Größe | Stand |
|---|---|
| Tonlöcher (Lage, Durchmesser, Kamin) aller Instrumente | keine Quelle in der Ablage; Debut-Tabelle nur als Bericht; Petersen 2020 nennt die Löcher des echten Alts nicht (IC/quellen.md:49) |
| Blatt: Breite w, Schließdruck p_M, wirksame Fläche S_r, gekrümmte Bahn | ohne Quelle |
| Blatt als Satz (m, k, g, H aus einer Messung) | nur Bericht, zwei Quellen gemischt; Saxophonblatt ohne Quelle |
| Lippe/Ansatz als Größe | ohne Quelle im Modell (Almeida 2013 nur Bericht) |
| Doppelrohrblatt (Kennlinie, Öffnung, Druckrückgewinn) | nur Bericht (Almeida 2007), nicht in der Ablage |
| Bohrung Klarinette | nur Bericht, Original nicht in der Ablage |
| Bohrung Sopran/Tenor, Mundstückvolumen Tenor | nur Bericht / Rechnung |
| Becher der Oboe, Bohrung Fagott | ohne Quelle |
| Tonlochgitter (f_c je Instrument, Übergang) | Gedächtnis |
| Wandverluste, Luftwerte | Gedächtnis (gemeinsam mit Klasse 7) |
| Blasdruckbereiche, Vokaltrakt, Zungenstoß, Vibrato-Umsetzung | nur Bericht bzw. offen |
| Bezugsaufnahmen für Lautheit, Spektrum, Tonhöhe | nicht geladen |

## 7. Risiken und offene Fragen für einen Teilplan (nach Gewicht)

1. **Die Griffe sind keine Griffe.** Ohne Tonlöcher ist jede Note eine abgeschnittene Bohrung mit einem pauschalen
   Gittergesetz; das trägt Register, Helligkeit, Abstrahlung und Legato nur genähert, und die Vorlage hat die Folgen selbst
   geflickt (Gewichte ohne Gitter, Moden mit Q < 5 verworfen, Register ×0,1). Ein Teilplan muss entscheiden: Löcher als
   Glieder der Kette mit belegter Geometrie (dann fehlt die Quelle fast ganz) oder wirksame Länge als bewusste Vereinfachung.
   Zuerst am Ton messen: Tonhöhe je Taste unabhängig, Teiltöne H1–H10 gegen eine Aufnahme (Iowa) an Chalumeau und Clarion.
2. **Mehrstabilität statt Ansprache.** Der Kern spielt die richtige Note nur in einem gesuchten Druckfenster, das an
   manchen Noten einen Rasterpunkt breit ist oder fehlt (Alt 21/33, Tenor zwei Noten ohne Fenster, Klarinette D4 mf). Das
   widerspricht dem Ziel „jede Taste spricht bei jeder Stärke an“ der Klasse 7 direkt. Vermutete Ursachen (nicht geprüft):
   die Modensumme aus den Spitzen (Höhen bis +98 % zu hoch an der Klasse 7), das fehlende Registerloch, das geflickte Blatt.
   Zuerst messen: an Klarinette und Alt je Taste und Stärke, ob und welche Mode spielt, mit der Modensumme der Vorlage und mit
   der passiven Anpassung des `Modalresonator` — die Mehrstabilität sollte sich so einer Ursache zuordnen lassen.
3. **Das Blatt ist ein geflickter Satz ohne Lippe.** m aus Chatziioannou, ω_r und q_r aus Silva, w und p_M offen; die Lippe
   (Dämpfung, Schwelle, Expression) fehlt als Größe, die Saxophone erben das Klarinettenblatt, die Oboe hat keins. Nach der
   Regel „ein vollständiger, belegter Satz schlägt einen geflickten“ braucht der Teilplan eine Recherche zu einem
   vollständigen Blattsatz je Instrument (Kandidaten: Chatziioannou & van Walstijn 2012, Taillard u. a. 2014, Muñoz Arancón,
   Tonetti & Piana, Almeida 2007 für das Doppelrohrblatt) und die Schwelle gegen die lineare Analyse (eigene Herleitung für
   ein nach innen schlagendes Ventil mit Blattfluss).
4. **Lautheit über den Umfang ist unbekannt.** Kein Test, keine Messung; bei Klasse 7 und 10 lag die Vorlage 15–53 LU
   daneben. Zuerst messen: LUFS je Taste bei pp/mf/ff mit der Messkette von `BlechMessung`, Spanne gegen ≤ 15/22 LU.
5. **Kegel gegen Schleife.** Die Schleife der Klasse 7 setzt einen Zylinder voraus; Saxophon, Oboe, Fagott brauchen den
   modalen Weg je Griff — Ladezeit (je Griff Pole anpassen, Alphorn 1,16 s je Bohrung) und Überblenden zwischen Polsätzen
   sind neu. Klarinette und Kegel könnten verschiedene Rohrwege bekommen (wie Posaune/Alphorn, LR2 a).
6. **Laufende Anregung fehlt ganz.** Druck, Lippe, Vibrato, Pitch sind feste Werte; Vibrato über den Druck ist am Modell
   wirkungslos (0,1–0,17 Cent bei 25 verlangt). Offen: Vibrato über Druck oder Kiefer (Lippe), Bend über einen laufenden
   Vokaltrakt statt einer festen Resonanz an der ersten Note.
7. **Mundstück und Nachgiebigkeit des Blatts doppelt gezählt (Vermutung).** Chen 2009 nennt Mundstück 2,25 cm³ plus
   Nachgiebigkeit des Blatts 1,2–1,9 cm³ für einen fehlenden Kegel von 3,35 cm³ (IC/recherche/…physik_spielweisen.md:105–108);
   Tenor und Alt setzen das **ganze** Kegelvolumen als Mundstück **und** rechnen den Blattfluss S_r·ẏ dazu
   (H/Vorgaben.cpp:130–132, 158–162; H/Rohrblatt.cpp:171–172). Die Stimmung gleicht das über die Länge aus, die Inharmonizität
   der Moden nicht. Nicht gerechnet.
8. **Rechenzeit und Rate.** IC meldet ≈ 5 % der Echtzeit an Klarinette D3 (über der Hausgrenze 4,6 % des Flügels); dazu
   berechnet `rechneRohrblattTon` die Moden je Griff bei jedem Ton neu (Raster 20–9000 Hz in 2 Hz, H/Rohrblatt.cpp:86–87).
   Die Tests prüfen nur 48 kHz; die App rechnet bei der Rate der Ausgabe (Steckbrief, S273). Nicht gemessen.
9. **Oboe und Fagott** sind ohne Doppelrohrblatt bzw. ohne Bohrung nicht spielbar; ein Teilplan sollte entscheiden, ob sie
   in die Stufe gehören oder als Gerüst bleiben (wie Tuba/Horn in 34m).
10. **Ablauf:** 34l löscht die Vorlagen der übernommenen Klassen unter `harvest/` (Konzept §6, Instrumente_IC_Konzept.md:427);
    Klasse 8 ist in Stufe 34 nicht eingeplant. Ob ihre Vorlage bis zu einer eigenen Stufe stehen bleibt, ist zu klären.

**Was zuerst am Ton zu messen wäre** (wie S245 an der Klasse 7, Vorlage unter `harvest/` bauen und messen): (a) jede Taste der
vier spielbaren Instrumente bei pp/mf/ff — spricht an, welche Mode, Cent unabhängig gemessen, NaN; (b) Lautheit je Taste,
Spanne in LU; (c) Modensumme der Vorlage gegen die genaue Eingangsimpedanz (Lage, Höhe, Passivität, Durchgriff) an je drei
Griffen Klarinette und Alt; (d) Schwelle des Kerns gegen eine lineare Analyse; (e) Rechenzeit bei 44,1/48/96 kHz.
