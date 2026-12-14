# Klasse 9 Luftstrahl und Rohr — Bestandsaufnahme der IC-Vorlage vor einem Teilplan

> **Sitzung:** LumiViz S274 (Agent, Bestandsaufnahme vor einem Teilplan)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Gelesen: die Vorlage `harvest/instruments-calculation/rechnung/klassen/09_luftstrahl_rohr/` (`Luftstrahl.hpp`,
`Luftstrahl.cpp`, `Vorgaben.cpp`, `Stimmung.inc`, `test_luftstrahl.cpp`), die IC-Doku unter `ic/` (README, modell,
modell-entwurf, offen, offene-fragen, quellen, aufnahmen, messplan, beide Recherchen), `../rohr/` (README, `ic/rohr.md`,
Recherchen nur durchsucht), die Bausteine `projects/libs/InstrumentModels/include/InstrumentModels/gemeinsam/` (Köpfe),
`InstrumentMeasure/BlechStimmen.hpp`, `BlechMessung.hpp` (Köpfe) und die Indizes unter `docs/archiv/`. **Nicht geprüft:**
der Code von `RohrKern` im Einzelnen (`src/gemeinsam/Rohr.cpp` nur an `impedanzModen`), `Kurve`/`wertAn` in
`InstrumentCore`, die IC-Werkzeuge `werkzeuge/stimme_luftstrahl.cpp`, `hoerproben.cpp`, `glaette_ziel.cpp`, die IC-Hörproben
selbst. Kein Ton gerechnet; alle Zahlen zum Spiel stammen aus der IC-Doku oder aus `Stimmung.inc`. Pfade ohne Präfix
beziehen sich auf `harvest/instruments-calculation/rechnung/klassen/09_luftstrahl_rohr/`.

## 1. Instrumente der Vorlage

| Instrument | Umfang (MIDI) | Rohr | Mund, Strahl | spielbar | Stelle |
|---|---|---|---|---|---|
| Blockflöte (Sopran) | 72–96 (C5–C7, „offen“) | ein Zylinder r 9,5 mm, Länge je Note gestimmt | h 1 mm, W 4 mm, H 12 mm, S_m = H·W | ja, „ungemessen“ | `Vorgaben.cpp:57–81` |
| Labialpfeife (Prinzipal 8′) | 36–96 (C2–C7, „offen“) | Zylinder, Radius nach Normmensur 155,5 mm an 8′ C, halbiert je 16 Halbtöne | Breite ¼ des Umfangs je Note, Aufschnitt W je Note gestimmt, h 1 mm | ja, „ungemessen“; Orgel (Schweller, Tremulant) | `Vorgaben.cpp:83–115` |
| Shakuhachi | 62–86 (D4–D6, „offen“) | Zylinder r 10,5 mm | Abstand 6 mm, Lippenspalt 1 mm (beides „offen“), utaguchi 11,4 × 2,8 mm | ja, „ein freier Ton“ | `Vorgaben.cpp:117–141` |
| Querflöte | 60–96 | keine Bohrung | — | **nein** (Gerüst, F-B2) | `Vorgaben.cpp:143–146` |
| Altflöte | 55–86 | keine Geometrie | — | **nein** (Gerüst) | `Vorgaben.cpp:148–151` |

**Griffe und Tonlöcher:** keine. Jede Note ist ein beidseits offener Zylinder mit einer **wirksamen Länge je Note**
(`Luftstrahl.hpp:47–51`, `Luftstrahl.cpp:28–35`), gestimmt durch das Modell (`stimme`, `Luftstrahl.cpp:206–360`) und als
Kurve in `Stimmung.inc` abgelegt (erzeugt von `werkzeuge/stimme_luftstrahl.cpp`, nicht geprüft). Die IC-Doku bestätigt:
„Tonlöcher **nicht gebaut**“ (`ic/offen.md:9`). Gabelgriffe, Daumenloch, Halblöcher, meri/kari: nicht gebaut.

**Auffälligkeiten in `Stimmung.inc` (gelesen, nicht gerechnet):**

- Blockflöte: Noten 84, 85 als Register 2 mit Länge 0,324 / 0,305 m (doppelt so lang wie die Nachbarn) und einem
  Druckfenster von **2854–4036 Pa** (`Stimmung.inc:4–5`) — das Vier- bis Sechsfache der berichteten Schwelle 1.→2.
  Register 695 Pa (Auvray 2015, nur Bericht; `ic/recherche/2026-10-26_physik_spielweisen.md:114`) und weit über
  `druckMaxPa` 600 (`Vorgaben.cpp:71`). Noten 86–88 ohne Fenster (keine Punkte in `druckUnten/ObenJeNote`), Länge
  0,285–0,253 m (Register-2-Länge, aber `registerJeNote` = 1) — laut `ic/offen.md:11` spielen sie „falsch (+700 … +1636
  Cent)“. Noten 89–96 mit Fenstern von nur **89–300 Pa**, also unter dem Druck der tieferen Noten (424–1200 Pa) —
  physikalisch erwartet wäre P ∝ f² bei festem κ (`Luftstrahl.cpp:76–79`). Vermutung: dort spielt ein anderes Regime des
  Strahls (andere Laufzeit je Periode), nicht der Grundton im erwarteten Zustand.
- Blockflöte 72–83: oberer Rand des Fensters 848–1200 Pa (`Stimmung.inc:5`), über der berichteten Überblasschwelle 695 Pa.
  Die Vorlage überbläst dort nicht — sie hat keine Schwelle mit Quelle, nur das Fenster des Modells.
- Labialpfeife: Aufschnitt an Note 44 **0,145 m** gegen 0,027 / 0,022 m an den Nachbarn (`Stimmung.inc:12`); bei einem
  Pfeifendurchmesser von rund 110 mm und Mundbreite rund 86 mm (Normmensur nach `Vorgaben.cpp:93–100`, gerechnet von Hand)
  wäre der Aufschnitt größer als die Mundbreite. Ab Note 85 springt der Aufschnitt von 2,5 mm auf **13,5 mm** und fällt
  dann wieder (`Stimmung.inc:12`); bei rund 19 mm Durchmesser fast gleich der Mundbreite statt rund ⅓ (Castellengo 21 × 7,
  nur Bericht). Vermutung: auch hier ein anderes Regime; die Tonhöhe trifft trotzdem (Test unten prüft nur die Höhe).
- Shakuhachi: ab Note 72 springt die Länge auf 0,645 m (länger als die tiefste Note), Noten 72–86 **ohne Fenster**
  (`Stimmung.inc:17–19`) — 15 von 25 Noten ohne spielbaren Druck; die IC-Doku nennt 6 von 25 getroffen (`ic/modell.md:62`).

## 2. Rechengesetz der Vorlage

### 2.1 Strahl

| Teil | Gesetz | Stelle | Belegkraft laut Vorlage |
|---|---|---|---|
| Strahlgeschwindigkeit | U_j = √(2P/ρ), ρ = 1,2041 | `Luftstrahl.cpp:71, 140` | Bernoulli |
| Laufzeit | τ = W/(c_p), c_p = 0,4·U_j (`cpJeUj`) | `Luftstrahl.cpp:142`; `.hpp:62` | Terrien, „nur Bericht“ (`.hpp:10`); Recherche: 0,3–0,5 U_j, Blockflöte symmetrisch 0,8 (`physik_spielweisen.md:67–75`) |
| Auslenkung am Labium | η = (h/U_j)·v(t − τ)·e^(α_i·W), v = U/S_m aus einem Ring, linear interpoliert | `Luftstrahl.cpp:143–147, 167` | Empfänglichkeit nach de la Cuadra/Terrien, „nur Bericht“; α_i = 350 1/m (`.hpp:61`; Recherche 0,3/h–0,4/h) |
| Rauschen im Strahl | 10⁻⁷ · Gleichverteilung auf η (Anstoß) | `Luftstrahl.cpp:147` | — |
| Tiefpass des Strahls | erster Ordnung bei f_j = 0,1·U_j/W | `Luftstrahl.cpp:148–151` | **offen**; eingeführt, weil das Modell „auf Moden um 3 kHz“ schwang (Befund IC Session 4) |
| Kennlinie an der Kante | Q = b·H·U_j·(1 + tanh((η − y0)/b)), b = 0,4·h | `Luftstrahl.cpp:107, 152` | Fletcher & Douglas 1980 S. 768 **Quelle** (nachgelesen); b = 2h/5 nur Bericht; y0 = 0 überall (`.hpp:60`, in keiner Vorgabe gesetzt) |
| Druckquelle | Δp = (ρ·δ_d/S_m)·dQ/dt, δ_d = (4/π)·√(2hW), dQ/dt als Rückwärtsdifferenz | `Luftstrahl.cpp:108, 153–157` | Verge 1997 „aus dem Gedächtnis, offen“ (`.hpp:13–14`, `ic/offen.md:14`) |
| Ablösung | −ρ/(2·α_vc²)·v_m·\|v_m\|, α_vc = 0,6, mit der Schnelle des **vorigen** Takts | `Luftstrahl.cpp:156–157` | nur Bericht |
| Schneidenton | Oszillator f_e = 0,3·U_j/W, Pegel 0,1·P·e^(−t/30 ms), auf Δp addiert | `Luftstrahl.cpp:158–163` | **offen**, „halbphysikalisch“ (T5 a / F-4 a) |
| Turbulenz | weißes, gleichverteiltes Rauschen · `rauschPegel` · P auf Δp | `Luftstrahl.cpp:164` | Pegel **offen** (0,003; Shakuhachi 0,01). Der Kopf nennt „geformtes Rauschen“ (`.hpp:23`) — gebaut ist ungeformtes (gelesen `Luftstrahl.cpp:164`) |

Das Register entsteht im Modell über κ = τ/T (`laufzeitJePeriode` 0,26, „Rechnung, offen“, `.hpp:65–67`); der Stimmer
sucht je Note das Druckfenster (Flöten) bzw. den Aufschnitt (Orgel), in dem die Note ±100 Cent spielt, auf einem Raster
2^(1/4), schneidet die Ränder ab und kappt Flöten auf höchstens ×2 um die Mitte (`Luftstrahl.cpp:238–282`). Ohne
Fenster wird die zweite Admittanzspitze auf die Note gelegt („überblasen“, `Luftstrahl.cpp:283–319`).

### 2.2 Rohr, offene Enden, Abstrahlung

- **Rohr:** `Bohrung` mit einem Zylinderabschnitt, Ende `Abschluss::Offen` (Levine–Schwinger, kleines ka), Wandverluste an
  (`Luftstrahl.cpp:28–35`; Gesetz in `gemeinsam/Rohr.hpp:8–15`, dort selbst „aus dem Gedächtnis, offen“).
- **Moden:** Spitzen von |Y| = 1/|Z_in| von 0,3·f₁ bis 0,45·**48000** Hz, 10 Moden (`Luftstrahl.cpp:37–43`, `.hpp:51`),
  im `RohrKern` mit Durchgriff (Eingang Druck, Ausgang Fluss: `u = kern.vorher() + kern.durchgriff()·dp`,
  `Luftstrahl.cpp:165–166`). Die Obergrenze hängt an 48 kHz fest, nicht an `a.rate`.
- **Mund als offenes Ende:** **nicht modelliert.** Der Eingang ist ideal offen (Y-Spitzen eines am Ende abstrahlenden
  Rohrs); die Mündungskorrektur des Fensters und dessen Abstrahlung fehlen und stecken in der gestimmten „wirksamen Länge“.
  Der Test erwartet f₁ = c/2(L + 2·0,61r) mit ±5 % (`test_luftstrahl.cpp:65`) — bei L = 0,3 m und r = 9,5 mm sind die
  beiden Korrekturen zusammen 2,5 %, der Test unterscheidet eine Mündung nicht von keiner (gerechnet von Hand).
- **Griffwechsel:** `blendeAuf` über 10 ms (`Luftstrahl.cpp:126–130`).
- **Abstrahlung:** Monopol ρ/(4π)·dU/dt **nur am Mund**; das Ende „gleich gewichtet“ steht im Kopf (`.hpp:17–18`), gebaut
  ist nur der Mund (`Luftstrahl.cpp:169–171`; `ic/offen.md:21` „vereinfacht“). Vermutung: bei einem beidseits offenen Rohr
  strahlen Mund und Ende im Grundton gegenphasig; der Klang ohne Ende ist in Pegel und Spektrum nicht der des Instruments.
- **Ausgang:** Tiefpass des Schwellers (nur Orgel; Flöten fc = 10⁹), Bezug `ausgangBezug` aus der Spitze der mittleren
  Note bei e = 1 (`Vorgaben.cpp:28–41`), 5 ms Ausblende am Ende (`Luftstrahl.cpp:196–203`).

### 2.3 Vorgaben mit Belegkraft (laut Code/Doku)

Tabelle `ic/modell.md:27–40`. Mit **Quelle** belegt ist nur die tanh-Kennlinie und „Tonhöhe steigt mit dem Druck“
(Fletcher & Douglas 1980, S. 767–768). Alles andere ist „nur Bericht“ (Terrien, Auvray, Castellengo, Wikipedia
„Normmensur“, NMM, Pykett), **offen** (Strahl-Tiefpass, δ_d, Schneidenton, Rauschpegel, Schweller, Mündung, Kernspalt der
Pfeife, Halbierung der Mensur, Wind 785 Pa „Lehrbuch“, Druckgrenzen der Blockflöte 150/600 Pa) oder **Rechnung** (Länge,
Fenster, Aufschnitt, κ = 0,26). Die Vorgabe y0 = 0 schaltet laut der Quelle selbst alle geraden Harmonischen ab (Fletcher
& Douglas S. 768, nachgelesen laut `ic/modell-entwurf.md:24–26`); Auvray nennt y0 = 0,1 mm für die Blockflöte (nur
Bericht, `physik_spielweisen.md:88–89`) — nicht übernommen.

## 3. Tests der Vorlage

| Test (`test_luftstrahl.cpp`) | prüft | prüft nicht |
|---|---|---|
| `:59–68` offenes Rohr | Admittanzspitzen 1 : 2 : 3 (±3 %), f₁ ±5 % | Mündung (siehe 2.2), Güten, Lage gegen eine Messung |
| `:70–80` Labialpfeife | jede **vierte** Note bei mf auf ±10 Cent; Aufschnitt bei 36 > bei 72 | die 45 übrigen Noten; den Sprung des Aufschnitts an 44 und ab 85 (Abschnitt 1); Einschwingen (50 Perioden, Keeler); Spektrum; Pegel |
| `:82–112` Schweller, Tremulant | Schweller > 2× RMS; Hülle mit Tremulant > 2 dB und > 4× ohne | Rate, Tiefe in Cent gegen Pykett |
| `:114–133` Blockflöte | **≥ ¾** der Noten auf ±10 Cent (erlaubt 6 falsche); D5 ff höher als pp, Differenz < 100 Cent | Überblasschwelle 695/534 Pa (M3 im Messplan), Hysterese, Lautheit, Spektrum, Einschwingen |
| `:135–151` Shakuhachi, Gerüste | nur die **tiefste** Note auf ±10 Cent; Gerüste still | die übrigen 24 Noten (gedruckt als „Befund“) |
| `:153–174` Determinismus, Abdruck, Rechenzeit | Threads gleich; Abdrücke `luftstrahl_Labialpfeife_m60_mf`, `luftstrahl_Blockfloete_m74_mf`; Labialpfeife C2 unter der Grenze (0,65 %, `ic/modell.md:64`) | Rechenzeit der anderen; der Abdruck der Blockflöte ist unter MSVC ein anderer als unter clang/gcc (`werte/abdruck_msvc.txt:21` gegen `abdruck_clang.txt:21`) |

**Kein Test** misst: Lautheit über den Umfang (die Größe, an der 34g–34m jede Vorlage verfehlten), stumme Noten außerhalb
der Stichprobe, NaN, Pegel über die Expression, Rate ≠ 48 kHz, Ketten (Legato), Vibrato der Flöten.

**Was die IC-Doku selbst als offen, angenommen oder fehlerhaft nennt** (`ic/offen.md:6–21`, `ic/modell.md:56–64`):
Querflöte/Altflöte ohne Bohrung; Tonlöcher nicht gebaut; Blockflöte D6–E6 ohne Fenster (+700 … +1636 Cent); Shakuhachi
19 von 25 falsch; Strahl-Tiefpass, δ_d, Schneidenton, Rauschpegel, Schweller, Tremulant offen; Tonhöhe ±15 Cent über
pp/ff „ohne Ausgleich des Spielers“; Kernspalt 1 mm für alle Pfeifen; Halbierung der Mensur aus dem Lehrbuch;
Abstrahlung nur am Mund. **Gehört: noch nicht** (`ic/modell.md:72`). Messplan M1–M6 nie ausgeführt; der „Prüfstein vor
dem Setzen“ (Tonhöhe über den Umfang und Sprung an der berichteten Schwelle, `ic/messplan.md:21–22`) ist nicht erfüllt
(Blockflöte springt nicht an 695 Pa, Fenster bis 1200 Pa). Die Glätte des Ziels wurde nur am Vibrato der Blockflöte D5
geprüft: „fest wellig (231 von 231)“, mit Suche glatt; der Druck setzt die Vibratotiefe nicht 1 : 1 um (`ic/messplan.md:63–64`).

## 4. Laufende Anregung

| Größe | Vorlage | Stelle |
|---|---|---|
| Blasdruck (Expression) | **ein fester Wert je Anschlag**; Flöten: geometrisch im Fenster der **ersten** Note (Faktor höchstens 2 im Druck); Orgel: fester Wind, Expression = Schweller (Pegel 0,1 + 0,9e, Tiefpass 2 + 10e kHz) | `Luftstrahl.cpp:75–100, 116–119`; `.hpp:99` |
| Überblasen über den Druck | nicht als Spiel: das Register wird je Note vom Stimmer gewählt und durch das Fenster (×2) vermieden; ein Druckverlauf, der überbläst, ist nicht vorgesehen | `Luftstrahl.cpp:270–281` |
| Vibrato | Flöte: Druck × (1 + 0,002·Cent·sin) — bei 100 Cent ±20 % Druck, „Abbildung Cent → Druck offen“; Orgel: Tremulant ±37,5 % bei 100 Cent, 5 Hz; Rate fest je Anschlag | `Luftstrahl.cpp:133–138`, `.hpp:101–102` |
| Pitch / Bend | **fehlt** (`StrahlAnschlag` hat kein Feld, `.hpp:96–105`) | — |
| Rauschanteil | fester Wert des Instruments, keine Spur | `.hpp:81`, `Luftstrahl.cpp:164` |
| Ansatz (W, y0) der Querflöte | nicht gebaut (T3a a: „aus Note und Expression, Kurven, offen“) | `.hpp:21–22` |
| Ketten | Moden werden je Note überblendet, aber Druck, Aufschnitt, W, Mundbreite und Periode kommen **nur aus der ersten Note** (`a.kette.front()`) | `Luftstrahl.cpp:80–106` |
| Anblasen / Loslassen | lineare Rampe `anblasS` 30 ms, Abfall 30 ms; kein Zungenstoß, keine Anstiegsrate als Steuerung (Castellengo 2004: Anstieg bestimmt die Mundtöne, nur Bericht) | `Luftstrahl.cpp:131–132`, `Vorgaben`-Wert `.hpp:78` |

Fazit: die Vorlage trägt laufende Anregung **nicht**. Gegen den Bestand der Klasse 7 (`BlechAnschlag::expressionVerlauf`,
`pitchVerlauf`, `vibratoVerlauf`, `blech/Blech.hpp:201–204`; Stufe → Stärke `gemeinsam/Dynamik.hpp`) fehlt alles.

Kleiner Befund im Ring (gelesen, nicht gerechnet): der Lesezeiger ist `pos + 16384 − τ·fs` als `double`, dann `size_t`
(`Luftstrahl.cpp:111, 143–144`). Während der Anblasrampe ist U_j klein und τ groß; übersteigt τ·fs den Ring (0,34 s bei
48 kHz), liest der Strahl umgelaufene Werte, wird der Ausdruck negativ, ist die Umwandlung undefiniert. Vermutung: bei
W = 0,145 m (Note 44 der Pfeife) und U_j knapp über 0,1 m/s erreichbar.

## 5. Was aus LumiViz direkt nutzbar ist

| Baustein | Pfad | Urteil | Begründung |
|---|---|---|---|
| `Bohrung`, `kettenmatrix`, `eingangsImpedanz`, `impedanzModen(…, admittanz = true)`, `modenAusBetrag`, `RohrKern` | `InstrumentModels/include/InstrumentModels/gemeinsam/Rohr.hpp:58–177`; `src/gemeinsam/Rohr.cpp:149–159` | **passt so** für die Vorlage 1 : 1 | wortgleich aus IC übernommen (`Rohr.hpp:31–32`); der Admittanzweg ist da. Gesetz der Wandverluste und Kegelmatrix weiter „aus dem Gedächtnis, offen“ (`Rohr.hpp:9–15`) |
| `Abschluss::Unbeflanscht` | `Rohr.hpp:71–77` | **passt so** fürs ferne Ende | Silva u. a. 2009 an der Quelle nachgelesen (S253); ersetzt `Offen` über ka ≈ 1 (Flöte: ka bei 4 kHz und r 9,5 mm ≈ 0,7) |
| Mund als Öffnung (Mündung, Abstrahlung am Fenster) | — | **braucht Erweiterung** | `Bohrung` kennt nur ein Ende; ein zweiter Abschluss am Eingang (Fensterimpedanz, Korrektur des Fensters, Strahl- und Schneidenvolumen) fehlt |
| Tonlöcher | `Bohrung::gitterGrenzeHz` | **braucht Erweiterung** | nur Grenzfrequenz eines Gitters (Klasse 8), keine Löcher mit Lage, Radius, Kamin; für Gabelgriffe, Daumenloch nötig, wenn Griffe statt wirksamer Länge |
| `Wellenschleife` (Eingangsglied + Zylinder als Verzögerung + Rest als FIR) | `gemeinsam/Wellenschleife.hpp:45–153` | **braucht Erweiterung** | Schnittstelle p = vorher + D·U ist für einen Anreger am **geschlossenen** Eingang (Lippe sieht Z); der Strahl braucht U = vorher + D·Δp (Y). Mit Tonlöchern und Wandverlusten mit Länge wäre die Wellenform der natürliche Ort des Strahls als Verzögerung (`ic/recherche/2026-10-26_moden_und_waveguides.md:15–18`). Die Mischung zweier Sätze (`setzeMischung`) taugt für Griffwechsel |
| `SchleifenFilter`, `firFest`, `abstrahlFaktor` | `gemeinsam/Rohrschleife.hpp:28–83` | **passt** für das ferne Ende; **Erweiterung** für den Mund | Abstrahlung aus der Leistung (LR26 a) gilt am Ende; die zweite Quelle am Mund und ihre Summe mit dem Ende fehlen |
| `ModalKern`, `poleAusUebertragung`, `passeResiduen`, `Ausgangsfilter`, `Rohrausgang` | `gemeinsam/Modalresonator.hpp:39–141` | **braucht Erweiterung** | Pole aus H = 1/(C·Z_L + D) sind die Pole von Z; für Y = (C·Z_L + D)/(A·Z_L + B) sind es die Nullstellen von A·Z_L + B. `passeResiduen` an ein Ziel Y statt Z und die Passivität (Re Y ≥ 0) sind übertragbar; Güten aus der Halbwertsbreite waren an der Klasse 7 ab 1 kHz falsch (`Modalresonator.hpp:10–11`) — dieselbe Halbwertsbreite nutzt `RohrKern` der Vorlage. Der Ausgang ohne Rückwirkung (`Rohrausgang`) passt für das ferne Ende |
| `Polbank`, `Avx`, `Skalarprodukt` | `gemeinsam/Polbank.hpp`, `Avx.hpp`, `Skalarprodukt.hpp` | **passt so** | reine Rechenbausteine; die Vorlage rechnet heute 0,65 % (Labialpfeife C2), Rechenzeit ist kein Risiko (Vermutung, nicht gemessen) |
| `dynamik::anStufe` (Stufe → Stärke, Rest als Pegel) | `gemeinsam/Dynamik.hpp:26–46` | **passt so** für Flöten; **passt nicht** für die Orgel | Flöte: Stärke = Druck wie Blech; Orgelpfeife: keine Stärke je Ton (F-3 a: Expression = Schweller) — dort Stufe nur als Pegel |
| Stimmer `blechStimmung` | `InstrumentMeasure/include/InstrumentMeasure/BlechStimmen.hpp:12–36, 91–135` | **passt nicht** als Code, **passt** als Muster | Lippenfrequenz und Zug haben keine Entsprechung; das Muster (Register aus linearer Analyse, Kennfeld statt Sekante, Ende der Kennlinie `blowingEnd`, Bericht je Taste, pp/mf/ff gestimmt) ist auf Druck/W des Strahls übertragbar; heute sucht die Vorlage auf einem groben Raster 2^(1/4) |
| `Anblasschwelle` (lineare Analyse der Schwelle) | `InstrumentMeasure/Anblasschwelle.hpp` (nicht gelesen) | **braucht Erweiterung** (Vermutung) | lineare Stabilität für den Strahl ist eine andere Gleichung (Laufzeit, e^(α_i W), Kennlinie), ergibt aber genau die Registerschwellen, die M3 fordert |
| Messkette `grundtonAmEnde`, `blechSchall`, `messeLauf`, `schwelleAmTon` | `InstrumentMeasure/include/InstrumentMeasure/BlechMessung.hpp:40–66` | **passt** bis auf die inneren Größen | Grundton, Pegel in 1 m (A/K), Einschwingzeit, Stehen sind klassenfrei; `BlechInnen` (Kessel) muss durch Größen des Strahls ersetzt werden (η am Labium, Fluss am Mund) |
| `messung::tonhoehe`, `einschwingen` (die Vorlage misst damit) | `InstrumentMeasure/include/InstrumentMeasure/Bausteine.hpp:84, 122` | **passt so** | dieselben Bausteine B1–B8 aus IC |

## 6. Quellen

**Im Repo** (`docs/modellierung/luftstrahl-rohr/`): `README.md` (Verweis, „noch kein Kern gebaut“), `ic/` mit acht Dateien
und `ic/recherche/` (Agentenbericht `2026-10-26_physik_spielweisen.md`, Befund Z1 `2026-10-26_moden_und_waveguides.md`).
**Kein `recherche/` außerhalb von `ic/`, kein Bericht der Research-Werkbank zur Klasse 9.** `ic/quellen.md:4, 27–29`:
„Unter `quellen/` liegt noch keine Datei.“

**`docs/modellierung/rohr/`:** gemeinsames Rohrmodell der Klassen 7, 8, 9 aus IC (`README.md`, `ic/rohr.md` — Verfahren
TMM/modal/Waveguide/FDTD, Entwurf des Kerns, Datenlage „Bohrungsprofile … kein freier Datensatz für … Blockflöte,
Orgelpfeifen gefunden“, `ic/rohr.md:78`), dazu drei Agentenberichte (`ic/recherche/2026-10-26_aufnahmen_blaeser.md`,
`…_moden_und_waveguides_rohr.md`, `…_rohr_verfahren.md`; nur nach Flöte/Orgel durchsucht).

**Externe Ablage** (`docs/archiv/Index_quellen.md`, Stand 2026-12-11): **kein Ordner `luftstrahl-rohr`** — weder auf der
Systemplatte noch im Archiv. Unter `rohr/` nur Ernoult u. a. 2021 (Full Waveform Inversion, `Index_quellen.md:329–331`,
`:698–700`). Treffer zu Fletcher nur aus Klasse 2, 7 und Zunge (`Index_quellen.md:89, 249, 359–360`); Verge erscheint nur
als Doc/Vergez (Trompete, `:247`), Fabre nur in Harfen-/Cembalo-Arbeiten (`:88, :123`), Castellengo nur im Cembalo
(`:69`). **Keine Datei** zu Auvray, Hirschberg, Coltman, Terrien, Castellengo (Flöte), Fletcher & Douglas 1980, Verge 1994/1997.
`Index_samples.md`: **keine Flöten-, Blockflöten- oder Orgelaufnahmen** (nur Klassen 1–3, Gesang, Drums;
`Index_samples.md:30–46`). Hörproben: `IC/09_luftstrahl_rohr` 25 Dateien und `IC_vor_S186/09_luftstrahl_rohr` 33 Dateien,
Stand „offen“ (`Index_hoerproben.md:43, 52`).

**Benannte, aber nicht abgelegte Quellen** (aus `ic/quellen.md`, `ic/aufnahmen.md`, Recherche): Fletcher & Douglas 1980
(UNSW, frei lesbar, © ASA); Castellengo 1999 und 2004 (lam.jussieu.fr, frei lesbar); Terrien u. a. 2013/2014 und Auvray u. a.
2015 (arXiv 1402.3143, 1403.7487, 1601.05545, frei); Verge, Fabre, Hirschberg 1997 und Verge u. a. 1994 (nicht frei);
Hirschberg & Verge 1995 (HAL, gesperrt); Rucz u. a. 2025, Onogi u. a. 2021 (CC BY, 403); Fletcher 1975/1976 (gesperrt bzw.
nicht gelesen); Nolle & Finch 1992 (nicht gelesen); Bolton 1983 (Kanalmaße). Datensätze: Iowa MIS Flöte/Altflöte, VCSL
Blockflöten und Orgel (CC0), VSCO 2 CE Flöte (CC0), VAO Cuntz/Silbermann (BY-SA, 6 GB), Palo (BY-SA), **Blockflöte Druck
und PIV Zenodo 13919050** (CC BY, nur Bericht) — keiner geladen.

**Lücken (Größe ohne Quelle, Stand dieser Durchsicht):**

1. **Bohrung** jeder Flöte in Zahlen mit freier Lizenz (Querflöte, Altflöte, Blockflöte mit Tonlöchern, Shakuhachi);
   die Blockflöte hat nur „Innendurchmesser 19 mm, 26,5 cm“ der Laborflöte (nur Bericht), keine Griffe.
2. **Pfeifenmaße** je Taste (Mensur, Mund, Aufschnitt, Kernspalt, Fuß) — heute Wikipedia (nur Bericht) und „Lehrbuch“;
   VAO (BY-SA) wäre die Quelle mit Maß und Aufnahme, nicht geladen.
3. **δ_d** (Verge 1997, aus dem Gedächtnis), **Strahl-Tiefpass** (keine Quelle), **y0** je Instrument.
4. **Pegel des Anblasgeräuschs** relativ zum Ton (`ic/messplan.md:34`: „nicht gefunden“).
5. **Schneidenton/Mundtöne**: Strouhal 0,3 und Pegel 0,1 ohne Quelle (Castellengo beschreibt qualitativ).
6. **Mündung des Fensters** (Korrektur, Abstrahlung am Mund) — keine Quelle in der Doku genannt.
7. **Abbildung Vibrato → Druck** (Fletcher: ±10 % bei 5 Hz, nur Bericht, gesperrt bis 2037).
8. **Wind der Orgel** (80 mm WS „Lehrbuch“) und Tremulant (Pykett, nur Bericht).
9. **Ansatz der Querflöte** (W, Öffnung, y0 über Note und Stärke): de la Cuadra 2008 „Zahlen nicht erreicht“.

## 7. Risiken und offene Fragen für einen Teilplan (nach Gewicht)

1. **Das Register ist nicht an einer Quelle gestellt.** Die Vorlage hält Noten nur durch ein schmales Druckfenster
   (×2) auf ihrem Register; an der Blockflöte liegen Fenster über der berichteten Überblasschwelle (bis 1200 Pa gegen
   695 Pa) und an 84–85 bei 2,9–4,0 kPa, 86–88 haben keins; die Pfeife zeigt Aufschnitte, die größer als der Mund sind.
   Ob das Modell mit Werten aus der Quelle (y0 = 0,1 mm, c_p symmetrisch/antisymmetrisch, α_i 0,3/h) die Schwellen
   695/534 Pa trifft, ist ungeprüft — ohne das ist jede weitere Stimmung „gegen einen falschen Resonator“ gesetzt
   (`ic/messplan.md:21–22`). **Zuerst messen:** an der Blockflöte (Laborflöte Auvray) Ton über dem Druck 100–1500 Pa
   steigend und fallend an drei Noten; Sprungstellen gegen 695/534 Pa; Einschwingen gegen 25–30 Perioden.
2. **Lautheit und Pegel über Umfang und Stärke sind nie gemessen.** Die Expression bewegt den Druck höchstens um ×2
   (Vermutung: wenige dB), die Abstrahlung fehlt am Ende und ist nur ein Monopol am Mund; nach der Erfahrung 34g–34m
   (15–53 LU) ist hier mit Gefällen zu rechnen. **Zuerst messen:** LUFS je Note bei pp/mf/ff für alle drei spielbaren
   Instrumente mit der Messkette aus `BlechMessung` (`blechSchall`), dazu stumme/NaN-Noten über den ganzen Umfang.
3. **Rohr ohne Mund und ohne Griffe.** Die wirksame Länge verdeckt die Mündung des Fensters und alle Tonlöcher; Gabelgriffe,
   Daumenloch, die zweite Oktave der Blockflöte (die heute an 84–88 scheitert) und meri/kari hängen daran. Ohne freie
   Bohrungsdaten (Lücke 1) bleibt jedes Griffmodell geraten. Offene Frage: wirksame Länge behalten (wie Klasse 8 laut
   `ic/offen.md:9`) oder Bohrung mit Löchern als Teil der Stufe — Entscheid für Patrik, mit Zahlen zu beiden.
4. **Laufende Anregung fehlt ganz** (Abschnitt 4): Druck je Frame, Pitch, Vibrato als Druck mit Abbildung, Rauschanteil;
   Ketten nehmen Strahlgrößen der ersten Note. Da die Tonhöhe im Strahl vom Druck abhängt, ist ein Druckverlauf zugleich
   ein Tonhöhenverlauf — der Stimmer muss das Kennfeld je Druck liefern, nicht ein Fenster.
5. **Querflöte nicht spielbar.** Das bekannteste Instrument der Klasse hat weder Bohrung noch Ansatzmodell; nach F-1 a
   kommt sie nach Blockflöte und Pfeife. Lücken 1 und 9.
6. **Halbphysikalische Teile ohne Maß:** Schneidenton (0,3·U_j/W, Pegel 0,1, 30 ms ab t = 0, nicht an den Anstieg
   gebunden), ungeformtes weißes Rauschen (der Kopf verspricht geformtes), Strahl-Tiefpass als Notbehelf gegen
   Schwingen um 3 kHz. Vermutung: der Tiefpass verdeckt eine andere Ursache (Güten aus der Halbwertsbreite, fehlende
   Mündung) — Gegenprobe ohne ihn mit genauen Polen nach `Modalresonator`.
7. **Rate:** Modenobergrenze fest 0,45·48000 (`Luftstrahl.cpp:41`), Stimmer misst nur bei 48 kHz; die App rechnet bei der
   Rate der Ausgabe (Lehre RT1 a aus S273). Strahl-Laufzeit und Tiefpass hängen an fs — bei 44,1/96 kHz messen.
8. **Abdruck der Blockflöte unterscheidet MSVC von clang/gcc** (`werte/abdruck_msvc.txt:21`); ein Beleg der Übernahme
   Bit für Bit braucht wie bei Klasse 7/10 den MSVC-Abdruck als Bezug.
9. **Ring der Laufzeit** (Abschnitt 4): möglicher Lesezugriff außerhalb bei kleinem U_j; klein, aber vor der Übernahme
   absichern.
10. **Quellen fehlen in der Ablage vollständig** (Abschnitt 6): vor jeder Herleitung die frei lesbaren Arbeiten ablegen
    (Fletcher & Douglas 1980, Castellengo 1999/2004, Terrien 2013/2014, Auvray 2015) und die Werte, die heute „nur
    Bericht“ sind, am Seitenbild lesen; Datensatz Zenodo 13919050 (Druck und Audio an einer echten Blockflöte) als
    Zielgröße der Schwellen prüfen. Freigaben (VAO, Palo, Iowa) stehen aus (`ic/aufnahmen.md:28`).

**Reihenfolge der Messung am Ton (Vorschlag, aus dem Obigen):** (a) Vorlage unverändert bauen und über den ganzen Umfang
bei pp/mf/ff messen: Tonhöhe, schwingt/stumm/NaN, LUFS, Einschwingzeit in Perioden — Befund wie S245 für Klasse 7;
(b) Blockflöte Druckrampe auf/ab gegen 695/534 Pa; (c) dieselben Größen mit `Abschluss::Unbeflanscht` und Polen nach
`Modalresonator` statt Halbwertsbreite, mit und ohne Strahl-Tiefpass; (d) erst danach Teilplan.
