# Entscheide und Vormerkungen zu den Klassen 3, 6, 8, 9, 11

> **Sitzung:** LumiViz S274 (Agent, Entscheide und Vormerkungen zu den Klassen 3, 6, 8, 9, 11)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen

Zweck: Vor der Planung der Klassen, die nach 34m noch als Vorlage unter
`harvest/instruments-calculation/rechnung/klassen/` liegen (03 Bogen-Saite, 06 Becken/Gong, 08 Rohrblatt/Rohr,
09 Luftstrahl/Rohr, 11 Tonrad), gesammelt: was zu ihnen entschieden, vorgemerkt oder gefragt ist. Zitate sind kurz
und wörtlich; Zeilen beziehen sich auf den Stand vom 2026-12-14 (Commit `f0c22420` plus Arbeitsbaum).

## 0. Reichweite der Suche

Kein Fund ist kein Beweis. Durchsucht wurde:

- `projects/apps/LumiViz/docs/audio/Instrumente_IC_Konzept.md` (0.157.0, 3084 Zeilen) — Stichworte „Klasse 3/6/8/9/11“,
  „Klassen 3“, „Becken“, „Gong“, „Rohrblatt“, „Luftstrahl“, „Tonrad“, „Hammond“, „Orgel“, „Klarinette“, „Saxophon“,
  „Flöte“, „Bogen“, „gestrichen“, „34l“, „nach 34“; dazu §3, §5 (IK2-0 bis IK2-13), §6 (Tabelle 34a–34m) gelesen.
- `projects/apps/LumiViz/docs/Offene_Punkte.md` (7064 Zeilen) — dieselben Stichworte, dazu „IK2“, „34l“, „L5“,
  „ungehört“, „Werkbank“; der Abschnitt §6 „Anbindung InstrumentsCalculation“ (ab Z. 2832) gezielt gelesen.
- `projects/apps/LumiViz/docs/modellierung/anbindung-ic/` — `Aufloesung_IC_Plan.md`, `README.md`, die Berichte S172–S186,
  `Uebernahme_Journal.md` (nur Treffer); unter `ic/` gezielt `KLASSEN.md`, `STAND.md`, `BERICHT_BAU.md` §4,
  `FRAGEN_KONSOLIDIERT.md` (T8, Z-1).
- `projects/apps/LumiViz/docs/modellierung/{bogen-saite,becken-gong,rohrblatt-rohr,luftstrahl-rohr,tonrad,rohr}/README.md`
  und je `ic/offene-fragen.md` (Überschriften und Entscheidzeilen, nicht jede Option ganz).
- `harvest/instruments-calculation/README.md`.
- `projects/apps/LumiViz/docs/audio/Spielweisen_Konzept.md` (SF9 a, SF10 a — nicht im Auftrag genannt, aber eine
  Reihenfolge der Familien; nur diese Stellen).
- Changelogs `projects/apps/LumiViz/docs/sessions/Changelog_Session*.md` per Suche (Treffer nur S179, S202, S203).
- Recherche-Werkbank `…\cmake\LumiViz_Research\` — `auftraege/`, `ergebnisse/`, `archiv/`, `reihen/` (Listen, Kopf
  jedes `bericht.md` der zehn betroffenen Aufträge, `voraussetzung:` der Aufträge).
- Lokal und unversioniert nur am Rand: `.claude/sessions/LumiViz_Session202_…md` (Entscheide 1 b, 2 a zur Werkbank),
  `.claude/handover/` nur per Dateisuche (kein Treffer außer `plan_S172_anbindung_ic.md`, nicht gelesen).

Nicht gelesen: der ganze Wortlaut der IC-Dokumente je Klasse (`modell.md`, `offen.md`, `messplan.md`), die
Werkbank-Berichte über ihren Kopf hinaus, die Session-Reports außer S202.

## 1. Klassenübergreifend (gilt für alle fünf)

| Fundstelle | Kürzel | Wortlaut (kurz) | Datum / Sitzung |
|---|---|---|---|
| `Instrumente_IC_Konzept.md:48–55` | **Z1 a** | „Ketten (Klassen 3, 7, 8, 9) und Clip-Rechnung (11, Mitschwingen in 1 und 2) später als eigene Teilschritte.“ Kippt, wenn Patrik zuerst etwas anderes hören will. | Patrik S172, 2026-11-02 |
| `Instrumente_IC_Konzept.md:57–61` | **Z2 a** | ungemessen ausliefern nach SP1 a, „vorher die Hörproben der betroffenen Klassen bei Patrik im HörTest“; „fällt eine Klasse in den Hörproben klar durch, bleibt sie bis zur Messung draußen“ | Patrik S172 |
| `Instrumente_IC_Konzept.md:2377–2378` | (Z1 a, IK2-7 a) | „Ketten (3, 7, 8, 9) und Clips (11, Mitschwingen) als eigene spätere Stufen (Z1 a).“ | S173 |
| `Instrumente_IC_Konzept.md:224–233` | **IK2-7 a** | Einteilung C (IC `BERICHT_BAU.md` §4.1) „wird nicht mitgeliefert“, „die Stufe der Klasse entscheidet neu; **D** bleibt als Gerüst in IC bis zu seiner Klasse“ | Patrik S173 |
| `Instrumente_IC_Konzept.md:2380–2388` | **TP1 a** *(überholt S182)* | „Neue Kerne (Klassen 3, 6, 7, 8, 9, 11) entstehen in IC als Werkstatt-Code …“ — mit der Auflösung von IC hinfällig | Patrik S173, überholt S182 (LP2 b) |
| `Instrumente_IC_Konzept.md:236–250` | **IK2-8 a** | allgemeiner Name des echten Instruments, alte bleiben, `synth_<name>` nur bei Kollision; je Klasse ein `<name>_demo`; „kein mitgelieferter Loop wird auf IC umgestellt“ | Patrik S173 |
| `Instrumente_IC_Konzept.md:427` | Teilplan 34l | „den Teil der übernommenen Klassen in `harvest/instruments-calculation/` löschen“ — nennt nur die *übernommenen* | S173, nachgeführt S182 |
| `Instrumente_IC_Konzept.md:428–435` | **LR1 a** | Klasse 7 als 34m „vor dem Abschluss 34l (der die Vorlagen unter `harvest/` löscht)“; verworfen c „erst nach 34l entscheiden — gewinnt nichts“ | Patrik S186, 2026-11-10 |
| `Aufloesung_IC_Plan.md:40–42` | (U-Plan) | „**Nicht übernommen:** Klassen 2, 3, 6–11 (34j/34k planen 10 und 2; 3, 6–9, 11 sind ohne Stufe).“ | S182, 2026-11-09 |
| `Aufloesung_IC_Plan.md:69` | **AU2 a** | `rechnung/` nach `harvest/`: „Vorlage für 34j, 34k und spätere Klassen; … je übernommene Klasse wird der Teil dort entfernt“ | Patrik S182 |
| `harvest/instruments-calculation/README.md:12, 16, 28, 31, 35, 41` | (AU2 a) | „Klassen 3, 6–9, 11 ohne Stufe“; Regel: gelöscht wird erst, wenn eine Klasse „übernommen und ihr Wächter grün“ ist; `gemeinsam/` Rohr, Rohrschleife „offen (Klassen 7–9)“; Stimmer `…_bogen`, `…_luftstrahl`, `…_rohrblatt` „offen, mit ihrer Klasse“ | S182 ff. |
| `Offene_Punkte.md:2899` | — | „Für 2, 3, 6–11 bleiben die IC-Listen die einzigen bis zum Port.“ | S186 |
| `Offene_Punkte.md:2924`, `Aufloesung_IC_Plan.md:110–114` | L5 | „Als Nächstes im Hörtest: L5 (die Listen hören)“; L5 = „592 Klänge ungehört“ (Übergabe IC) | S182/S186 |
| `Spielweisen_Konzept.md:190–209` | **SF9 a** | Familien nach der Saite: „(1) Hammer-Saite … (2) **Bogen-Saite** … (3) Platte und Stab … (4) Lippe und Rohr und (5) Rohrblatt und Rohr“; Nachsatz: „Mit SF10 a kommen die Flöten mit dem Rohr-Schritt, … Pfeifenorgel und Tonrad nach den Rohren.“ Kippt, „wenn Patrik eine Familie im Klang vorziehen will“ | Patrik S140 |
| `Spielweisen_Konzept.md:211–237` | **SF10 a** | Bauart = Anregung × Schwinger; Geige/Streicher Bogen × Saite, Saxophon Rohrblatt × Rohr, Flöte/Shakuhachi Luftstrahl × Rohr, Pfeifenorgel Luftstrahl oder Rohrblatt × Rohr, Hammond — × Tonrad (Leslie) | Patrik S140 |
| `anbindung-ic/ic/KLASSEN.md:69–78` | (IC-Vorschlag) | Reihenfolge der Vorab-Recherche „… 4. Rohr (7, 8, 9 zusammen) … 5. Bogen-Saite (3), dann Membran/Becken (5, 6), Tonrad (11) …“; „ein Vorschlag … Patrik entscheidet“ | IC, Stand 2026-10-26 |
| `anbindung-ic/ic/STAND.md:94–96` | AUFTRAG_BAU (IC) | Bau in der Cloud „in der Reihenfolge 4 → 1 → 7/8/9 → 3 → 5/6 → 11 → 10 → 2“ | Patrik über LumiViz S163, 2026-10-29 |
| `anbindung-ic/ic/BERICHT_BAU.md:166–189` | Einteilung A–D (IC) | B „neuer Rechenweg“: 3, 7, 8, 9 (Ketten), 11 (ganzer Clip), 6 (Vorabrechnung 1–7 × Echtzeit); C „vorerst nicht mitliefern“: Altsaxophon 21/33, Shakuhachi 6/25, Blockflöte D6–E6, Viola C3, „Becken nur als flache Platte“; D nicht spielbar: Horn, Tuba, Didgeridoo, Oboe, Fagott, Querflöte, Altflöte, Koto; Empfehlung „Danach der Rechenweg für Ketten (3, 7–9) und Clips (11, 2)“ | IC Session 4/5 (Einschätzung) |
| `anbindung-ic/ic/FRAGEN_KONSOLIDIERT.md:605–607, 908–910` | **T8 a**, **Z-1 a** | „für K6 F-1, K7 F-1, K8 F-1, K9 F-1, K10 F-8 ebenso: **nichts zurückstellen**“ — was nicht gemessen ist, wird aus Literatur und Modell gebaut und „ungemessen“ gekennzeichnet | Patrik, IC Session 3, 2026-10-29 |
| `.claude/sessions/LumiViz_Session202_…md:34–37` (lokal) | **1 b** (Werkbank) | „erst alle erledigten Berichte gegenlesen und Folgeaufträge schreiben, danach die Recherchen der weiteren Klassen“ | Patrik S202, 2026-11-17 |
| `Changelog_Session202.md:41–44` | — | Werkbank: „eine Reihe je Instrumentenklasse mit ersten Aufträgen (Lippe-Rohr, Bogen-Saite, Rohrblatt, Luftstrahl, Becken und Gong, Tonrad)“ | S202 |

## 2. Je Klasse

### Klasse 3 — Bogen-Saite (`03_bogen_saite`)

- **Stufe:** keine (`bogen-saite/README.md:3–4`: „ohne Stufe — noch kein Kern gebaut“).
- `Instrumente_IC_Konzept.md:605–611`, **KS3 a** (Patrik S178): der Bogen am Vibraphon zieht mit Klasse 4 um
  (`Reibung` nach `InstrumentModels/gemeinsam`); verworfen b „(Bogen mit Klasse 3 — 10 von 11 Abdrücken, später alles
  zweimal anfassen)“. Folge: die Reibung liegt schon in LumiViz, Klasse 3 baut darauf.
- `bogen-saite/ic/offene-fragen.md:10–24`, **F-1 a** (Patrik 2026-10-26, IC Session 2): „Zuerst der Kern an der
  Cellosaite ohne Korpus …, dann das Cello mit Korpus (Wolfton als Prüfstein), dann die Violine …, dann Viola und
  Kontrabass, …, zuletzt das Ensemble aus den fertigen Stimmen.“
- `bogen-saite/ic/offene-fragen.md:37–39`, **F-2 b**: „Waveguide-Saite aus S-K1 a mit Reibstelle, Korpus als Moden am
  Steg“ (gegen die modale Empfehlung a, Z. 51). F-3 bis F-8 a (Expression, Bogenwechsel, Vibrato 5,5 Hz, Orte der
  Spielweisen, Korpus der Violine, Ensemble aus Stimmen), Z. 81–228.
- `bogen-saite/ic/offene-fragen.md:250–252, 280–290`, **F-9 a**, **F-9-1 a**: Downloads freigegeben; die
  Saitenantworten Zenodo 17749111 (14,1 GB) „zurückgestellt, bis Platz und Bedarf geklärt sind“.
- `BERICHT_BAU.md` §4.1 (Z. 166–181): B (Ketten, Expression, Vibrato); C „Viola C3“.
- `Offene_Punkte.md:3485–3486` (Vormerkung Tabs): „Violine wird eher gestrichen als angeschlagen“ — bei der Vorlage
  zu klären.
- Mitgeliefert heute (SF9 a, `Spielweisen_Konzept.md:199–200`): `violin`, `strings`, `pizzicato_violin`,
  `upright_bass` — Kandidaten für Kollisionen nach IK2-8 a (nicht entschieden).
- **Werkbank:** `bs01_bogen_saite_quellen` (Bericht 28 kB) und `bs11_bogen_saite_grundlagen` (40 kB, mit
  Python-Nachbild des Kerns, R1–R9) liegen fertig unter `ergebnisse/`, **nicht archiviert, nicht im Repo**
  (kein `bogen-saite/recherche/`; Suche nach „bs01“/„bs11“ in `docs/` ohne Treffer). bs11 meldet vorweg einen
  Widerspruch im Messplan M2 (Lampis-Daten sind Guettler-Diagramme, kein Schelleng-Fenster).
- Hörliste IC: `hoertest/listen/ic/03_bogen_saite/` (vorhanden), ungehört (L5).

### Klasse 6 — Becken und Gong (`06_becken_gong`)

- **Stufe:** keine (`becken-gong/README.md:3–4`).
- `Instrumente_IC_Konzept.md:658–661`, **TM3 a** (Patrik S179): das Kit `modelled_drums` führt nur Klasse 5, „mit
  Klasse 6 kommen die Becken in dieses Kit“; verworfen b (Becken aus DRSKit); kippt, „wenn Patrik das Kit vor Klasse 6
  allein spielen will“. — **die einzige LumiViz-Vormerkung, die eine Lieferung an Klasse 6 bindet.**
- `Instrumente_IC_Konzept.md:212–218`, **IK2-6 a** (Patrik S173): „Deluxe (Cimbalom je Clip) und Becken (10 × vorab)
  bekommen ihre Grenze mit ihren Klassen, nicht in Stufe 34.“
- `Instrumente_IC_Konzept.md:119–127, 344`, **IK2-0 a**: Becken „live unmöglich“ (1–7 × Echtzeit) — Vorab-Rechnung
  und Tonspeicher tragen sie.
- `becken-gong/ic/offene-fragen.md:14–30`, **F-1 a** (Patrik 2026-10-29, über T8): „physikalisch gerechnet (von Kármán,
  energieerhaltend), vorab je Stärke und Schlagstelle — kein Deluxe-Pfad allein. Reihenfolge: Tamtam und Gong …
  zuerst, dann Crash, China, Splash und Ride …, zuletzt das Hi-Hat“; „nichts wird zurückgestellt“.
- `becken-gong/ic/offene-fragen.md:45–141`, **F-2 a** (feste Rechenregeln für Bestimmtheit chaotischer Töne),
  **F-3 a** (Hi-Hat: Öffnung als Größe an der Note), **F-4 a** (Choke am Ende der Note), **F-5 a**, **F-6 a**.
- `BERICHT_BAU.md:178, 183–186`: B (Vorabrechnung, Modellversion im Tonspeicher); C „Becken nur als flache Platte“.
- `anbindung-ic/2026-11-02_S172_messung_clang_windows.md:42, 119`: Abdruck `becken_Crash_e80` plattformabhängig;
  Crash 5,7 × vorab.
- **Werkbank:** `bg01_becken_gong_quellen` (33 kB) und `bg11_becken_gong_grundlagen` (26 kB) fertig, nicht abgeholt.
- Hörliste IC: `hoertest/listen/ic/06_becken_gong/`, ungehört (L5).

### Klasse 8 — Rohrblatt und Rohr (`08_rohrblatt_rohr`)

- **Stufe:** keine (`rohrblatt-rohr/README.md:3–4`). Teilt `gemeinsam/` Rohr und Rohrschleife mit 7 und 9
  (`harvest/…/README.md:35`; `modellierung/rohr/README.md`). Klasse 7 hat in 34m `gemeinsam/Rohr`, `Rohrschleife`,
  `Wellenschleife`, `Modalresonator`, `Abschluss::Unbeflanscht` in LumiViz gebaut (Steckbrief S247, S269) — ob 8 sie
  nutzt, ist nirgends entschieden.
- `rohrblatt-rohr/ic/offene-fragen.md:12–24`, **F-1 a** (Patrik 2026-10-29, über T8): „Zuerst die Klarinette …, dann
  das Altsaxophon …, dann Oboe und Fagott, sobald eine Geometrie vorliegt“; nichts zurückstellen.
- `rohrblatt-rohr/ic/offene-fragen.md:36–96`, **F-2 a** (Bend: Pitch-Spur über Vokaltrakt), **F-3 a** (Zungenstoß
  physikalisch, Atemgeräusch/Flatterzunge/Growl ohne Modell), **F-4 a** (Bezug Iowa MIS).
- `BERICHT_BAU.md:175, 182, 187`: B Klarinette, Sopran-, Tenorsaxophon „ersetzt `sax`“; C Altsaxophon 21/33; D Oboe,
  Fagott.
- `Offene_Punkte.md:2921–2922`, Befund (d) S186: „IC 08: leeres Fenster des Blasdrucks an Sopran H3, Alt E3, Tenor H2“
  (Ursache `harvest/…/08_rohrblatt_rohr/Rohrblatt.cpp:129–130`, `anbindung-ic/2026-11-10_S186_lv6_gleiche_klaenge.md:39`);
  **LV6-4 a** (Z. 2906–2907): Tenorsax H2 aus der Liste genommen; Liste IC 08 jetzt 49 Klänge.
- Mitgeliefert heute: `sax`, `alto_sax` (SF9 a) — Kollision mit IK2-8 a offen.
- **Werkbank:** `rb01_rohrblatt_quellen` (29 kB; Fagott-Bohrung nicht vollständig gefunden) und
  `rb11_rohrblatt_grundlagen` (35 kB; Tonlochmatrix nach Debut u. a. 2005 mit voller Klarinettengeometrie) fertig,
  nicht abgeholt.
- Hörliste IC: `hoertest/listen/ic/08_rohrblatt_rohr/`, ungehört (L5).

### Klasse 9 — Luftstrahl und Rohr (`09_luftstrahl_rohr`)

- **Stufe:** keine (`luftstrahl-rohr/README.md:3–4`). Rohr gemeinsam mit 7 und 8 (wie oben).
- `luftstrahl-rohr/ic/offene-fragen.md:12–25`, **F-1 a** (Patrik 2026-10-29, über T8): „Zuerst die Blockflöte …, dann
  die Orgel-Labialpfeife …, dann die Querflöte …, dann die Altflöte …, zuletzt die Shakuhachi …“; nichts zurückstellen.
- `luftstrahl-rohr/ic/offene-fragen.md:39–126`, **F-2 a** (Ansatz der Querflöte aus der Note), **F-3 a** (Spuren, Pfeifenorgel),
  **F-4 a** (Mundtöne/Vorläufer als eigener Pfad), **F-5 a** (Bezug; ShareAlike der Orgeldaten).
- `Spielweisen_Konzept.md:208–209, 235–236` (SF9 a/SF10 a): Flöten „mit dem Rohr-Schritt“; Pfeifenorgel Luftstrahl oder
  Rohrblatt je Register.
- `BERICHT_BAU.md:176, 181–182, 187`: B Labialpfeife, Blockflöte; C Shakuhachi 6/25, Blockflöte D6–E6; D Querflöte,
  Altflöte.
- `Offene_Punkte.md:2923`, Befund (e) S186: „IC 09 Shakuhachi D5, Ais5 nicht auf dem Ton“; **LV6-4 a** nahm sie aus
  der Liste (IC 09 jetzt 25 Klänge).
- Mitgeliefert heute: `flute`, `alto_flute`, `shakuhachi` (`KLASSEN.md:50`) — Kollision offen.
- **Werkbank:** `ls01_luftstrahl_quellen` (29 kB; drei Korrekturen an der IC-Doku, u. a. Fletcher 1975 frei) und
  `ls11_luftstrahl_grundlagen` (38 kB; Nachbau trifft die Vorlage; kein belegter Strahl-Tiefpass, Literatur rechnet mit
  3–5 Moden) fertig, nicht abgeholt.
- Hörliste IC: `hoertest/listen/ic/09_luftstrahl_rohr/`, ungehört (L5).

### Klasse 11 — Tonrad (`11_tonrad`)

- **Stufe:** keine (`tonrad/README.md:3–4`).
- `Instrumente_IC_Konzept.md:86–90` (**T2 a**, IC Session 3): Rechenweg **Clip** „(Tonradorgel, Mitschwingen;
  Rotary-Zustand über Clips im Kanal)“; „der Clip-Weg ist neu“. Z1 a (Z. 51–52) stellt die Clip-Rechnung „später“.
- `tonrad/ic/offene-fragen.md:12–26`, **F-1 a** (Patrik 2026-10-29, über T2): „rechnet je Clip als Ganzes“, vorab
  gespeichert „der Klang des Clips (wie Freeze)“. **F-2 a** (Z. 43–57): Leslie als Ausstattung, auf der Summe.
  **F-3 a** (Z. 73–84): Expression = Schweller, Vibrato = Scanner. **F-4 a** (Z. 99–110): Registrierung und Perkussion
  als Ausstattung. **F-5 a** (Z. 123–135): „`organ` wird die gerechnete Tonradorgel …; `house_organ` … dieselbe
  Tonradorgel mit kurzer Registrierung und Perkussion“; ob das trägt, „entscheidet eine Hörprobe“. **F-6 a**, **F-7 a**
  (Markennamen nur in Quellen).
- `BERICHT_BAU.md:177`: B — „ganzer Clip mit Rotary, Register, Schweller; Rotary-Zustand über Clips“.
- `Spielweisen_Konzept.md:209`: „Pfeifenorgel und Tonrad nach den Rohren“.
- `Offene_Punkte.md`: keine eigene Zeile zu Klasse 11 (so auch der Werkbank-Bericht tr11, Kopf: „`Offene_Punkte.md`
  nennt die Klasse nicht“).
- **Werkbank:** `tr01_tonrad_quellen` (31 kB, Service-Manual, Rotor) und `tr11_tonrad_grundlagen` (51 kB) fertig, nicht
  abgeholt.
- Hörliste IC: `hoertest/listen/ic/11_tonrad/`, ungehört (L5).

### Recherche-Werkbank im Überblick

| Auftrag | Reihe | `voraussetzung` | Bericht | im Repo |
|---|---|---|---|---|
| `2026-11-17_bs01_bogen_saite_quellen` / `bs11_…_grundlagen` | bogen-saite | bs11 ← bs01 | beide da (2026-11-17) | nein |
| `2026-11-17_bg01_becken_gong_quellen` / `bg11_…_grundlagen` | becken-gong | bg11 ← bg01 | beide da (2026-11-17) | nein |
| `2026-11-17_rb01_rohrblatt_quellen` / `rb11_…_grundlagen` | rohrblatt-rohr | rb11 ← rb01 | beide da (2026-11-19) | nein |
| `2026-11-17_ls01_luftstrahl_quellen` / `ls11_…_grundlagen` | luftstrahl-rohr | ls11 ← ls01 | beide da (2026-11-17) | nein |
| `2026-11-17_tr01_tonrad_quellen` / `tr11_…_grundlagen` | tonrad | tr11 ← tr01 | beide da (2026-11-18/19) | nein |

Alle zehn gestellt in S202; keiner unter `archiv/` (dort nur 01–28 und 39). Keine Folgeaufträge zu diesen Reihen in
`auftraege/` (jüngste: 41–54, Blech und ganze Stücke). „Im Repo: nein“ heißt: kein `recherche/`-Ordner in den fünf
Klassenordnern und kein Treffer für die Kürzel unter `docs/` (außer zufälligen Teilstrings im Quellenindex).

## 3. Reihenfolge und Abhängigkeiten

**Belegt:**

1. Die fünf Klassen haben **keine Stufe** im Plan (Aufloesung §2 Z. 42; harvest-README Z. 12; je Klassen-README).
   Z1 a und IK2-7 a sagen nur „später als eigene Teilschritte/Stufen“ — **ohne Reihenfolge untereinander** und ohne
   Nummer.
2. **34l löscht nur übernommene Klassen** (Konzept Z. 427, harvest-Regel Z. 16). Die Vorlagen 03, 06, 08, 09, 11 und
   `gemeinsam/` Rohr bleiben also über 34l hinaus liegen; ob 34l vor oder nach diesen Klassen kommt, ist nicht
   entschieden. LR1 a hat für Klasse 7 den Weg „vor 34l“ gewählt.
3. **Rechenwege:** 3, 8, 9 brauchen Ketten (gebaut mit 34m für Klasse 7 und mit 34k für die Saite); 11 braucht den
   Clip-Weg (T2 a: „neu“); 6 braucht Vorab-Rechnung mit Grenze je Klasse (IK2-6 a).
4. **Gemeinsames Rohr:** 7, 8, 9 teilen ein Rohrmodell (SF9 a/SF10 a, KLASSEN.md Z. 74, `modellierung/rohr/`); 7 ist
   in LumiViz gebaut.
5. **Kit:** TM3 a bindet die Becken des Kits `modelled_drums` an Klasse 6.
6. **Hören vor Ausliefern:** Z2 a — Hörproben vor dem Ausliefern; die IC-Listen 03, 06, 08, 09, 11 sind ungehört (L5).
7. **Reihenfolge innerhalb jeder Klasse** ist entschieden (F-1 a je Klasse, IC 2026-10-26/29).
8. **Werkbank:** Grundlagen-Berichte aller fünf Reihen liegen vor; S202 Entscheid 1 b legt „erst gegenlesen,
   Folgeaufträge, dann weitere Klassen“ fest.

**Nur vermutet / in Quellen widersprüchlich:**

- Drei Reihenfolgen stehen nebeneinander, keine davon für LumiViz nach S182 bestätigt:
  SF9 a (S140): Bogen-Saite vor den Rohren, Tonrad nach den Rohren;
  IC-Bau (S163): 7/8/9 → 3 → 5/6 → 11;
  BERICHT_BAU §4.1: „Ketten (3, 7–9) und Clips (11, 2)“.
  SF9 a ist ein ausdrücklicher Entscheid, aber von vor Z1 a; Z1 a legt nichts Abweichendes fest. Ob SF9 a heute noch gilt,
  steht nirgends.
- Dass 8 und 9 die in 34m gebauten Bausteine (`gemeinsam/Rohr`, `Rohrschleife`, Abschluss, Modalresonator) direkt
  nutzen, liegt nahe, ist aber nicht entschieden und nicht geprüft.
- Die IC-Entscheide (F-x je Klasse, T8 a, Z-1 a, T2 a) sind in IC gefallen; IK2-7 a sagt für C „die Stufe der Klasse
  entscheidet neu“. Ob die übrigen IC-Entscheide ohne Neuvorlage gelten, steht nicht im Konzept.

## 4. Offene Fragen an Patrik

Nur Fragen, die aus den Fundstellen folgen; als Liste zur Vorlage, nicht als fertige Vorlage (Empfehlungen und
Zahlen je Option stehen aus — die Rechenzeiten und Befunde je Klasse sind nur aus IC bekannt).

1. **Reihenfolge der fünf Klassen nach 34m.** Ort: `Instrumente_IC_Konzept.md:51–52` (Z1 a) und `:2377–2378`;
   heutiger Wortlaut „Ketten (Klassen 3, 7, 8, 9) und Clip-Rechnung (11 …) später als eigene Teilschritte“. Problem:
   keine Reihenfolge, keine Stufennummer; SF9 a (Bogen-Saite zuerst), IC-Bau (Rohr zuerst) und BERICHT_BAU (Ketten
   vor Clips) widersprechen sich. Optionen wären etwa: nach SF9 a (3 → 8/9 → 6 → 11), Rohr zuerst wegen der gebauten
   Bausteine aus 34m (8/9 → 3 → 6 → 11), oder nach dem, was Patrik zuerst hören will (Kipppunkt von Z1 a und LR1 a).
2. **34l vor oder nach den fünf Klassen.** Ort: `Instrumente_IC_Konzept.md:427` (34l) und `:428–435` (LR1 a);
   Wortlaut 34l „den Teil der übernommenen Klassen … löschen“. Problem: 34l schließt Stufe 34 ab (Handbuch, Sichttest,
   Hörproben, Modul-Doku, voller Lauf), lässt aber 03/06/08/09/11 liegen; LR1 a nahm Klasse 7 bewusst vor 34l. Optionen:
   34l jetzt nach 34m, die fünf Klassen als neue Stufen danach; oder die fünf (oder einige) als 34n ff. vor 34l.
3. **Gelten die IC-Entscheide je Klasse weiter?** Ort: je `modellierung/<klasse>/ic/offene-fragen.md` F-1 bis F-9
   (2026-10-26/29), `FRAGEN_KONSOLIDIERT.md` T8 a / Z-1 a; IK2-7 a „die Stufe der Klasse entscheidet neu“ (nur für C).
   Problem: vor S182 in IC gefallen, darunter Reihenfolgen innerhalb der Klassen und Rechenwege (Bogen-Saite F-2 b
   Waveguide; Tonrad F-1 a Clip). Optionen: als gültig übernehmen und nur Abweichungen neu vorlegen; oder je Stufe neu
   vorlegen.
4. **Werkbank-Berichte bs/bg/rb/ls/tr 01 und 11 abholen.** Ort: `…\LumiViz_Research\ergebnisse\2026-11-17_*`;
   S202 Entscheid 1 b. Problem: zehn fertige Berichte seit 2026-11-17/19, weder archiviert noch im Repo noch
   gegengelesen. Frage: abholen und gegenlesen jetzt (alle) oder je Klasse zu Beginn ihrer Stufe?
5. **IC-Hörlisten 03, 06, 08, 09, 11 hören (L5) — vor dem Teilplan oder erst mit dem Port?** Ort: `Offene_Punkte.md:2899,
   2924`; Z2 a (`Instrumente_IC_Konzept.md:57–61`). Problem: Z2 a verlangt Hörproben vor dem Ausliefern; die Befunde
   (d) IC 08 und (e) IC 09 stehen schon fest; die Listen sind seit S186 ungehört. Optionen: L5 für diese fünf vor ihrem
   Teilplan; oder wie bei 34j/34k/34m erst die Vorlage am Ton messen (Befund je Klasse) und die IC-Listen nicht mehr
   hören.
6. **Becken im Kit (TM3 a).** Ort: `Instrumente_IC_Konzept.md:658–661`. Wortlaut „mit Klasse 6 kommen die Becken in
   dieses Kit“; kippt, „wenn Patrik das Kit vor Klasse 6 allein spielen will“. Frage nur, wenn Klasse 6 nicht bald
   kommt: bleibt das Kit `modelled_drums` bis dahin ohne Hats, Ride, Crash?
7. **Namen bei Kollision (IK2-8 a).** Ort: `Instrumente_IC_Konzept.md:236–250`. Problem: für `violin`, `strings`,
   `upright_bass`, `sax`, `alto_sax`, `flute`, `alto_flute`, `shakuhachi`, `organ`, `house_organ` sind die Namen nicht
   festgelegt; Tonrad F-5 a (IC) sieht vor, dass `organ`/`house_organ` die gerechnete Orgel werden — das widerspricht
   IK2-8 a („die alten bleiben alle bestehen; umbenannt wird nur bei Kollision“ zu `synth_<name>`) nicht unbedingt,
   aber der Weg ist ungeklärt. Gehört in den Teilplan der jeweiligen Klasse.
