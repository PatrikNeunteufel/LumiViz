# InstrumentModels — die Rechenkerne der Instrumentklassen

> **Version:** 0.30.0  
> **Datum:** 2026-12-04  
> **Typ:** CppModuleDoc  
> **Status:** gebaut (Stufe 34d: der Flügel; 34g: Klasse 4, der Kern `bar`; 34h: Klasse 5, der Kern `membrane`; 34i: Klasse 1 ohne Flügel — Upright, Honky-tonk, CP-70 auf `hammerString`, der Kern `struckString`; 34j: Klasse 10, der Kern `freeReed`; 34k: Klasse 2, der Kern `pluckedString` Rechenfassung 2)  
> **Modul:** InstrumentModels (STATIC, `projects/libs/InstrumentModels`)  
> **Namespace:** `lumi::kern` (Fabrik, geteilte Bausteine), je Klasse `lumi::kern::<klasse>` (`lumi::kern::hammer`, `lumi::kern::saite`, `lumi::kern::stab`, `lumi::kern::trommel`, `lumi::kern::zunge`, `lumi::kern::zupf`)  
> **Abhängigkeiten:** InstrumentCore (PUBLIC), Standardbibliothek; kein Qt, kein `windows.h`  
> **Zielgruppe:** Entwickler  
> **Sprache:** Deutsch

---

## 1. Zweck

Die Kerne der Instrumentklassen über der einen Ton-Schnittstelle von `InstrumentCore` (`Tonkern`, `KernTyp`, `Fabrik`,
Parametertafel). **BK1 a** (Patrik S175, `docs/audio/Instrumente_IC_Konzept.md` §6): zwei Bibliotheken für das
Rechnen — `InstrumentCore` kennt keinen Kern, `InstrumentModels` trägt alle; Richtung App → (Messung →) Models → Core.
IC baut neue Kerne gegen das Paket von `InstrumentCore` allein (TP1 a) und bekommt die fertigen als Paket
`instrumentmodels`.

Je Klasse ein Unterordner mit eigenem Namensraum und eigener `Source.cmake`; geteilte Bausteine der Kerne bleiben in
dieser einen Bibliothek. Jede Übernahme steht im
[Übernahme-Journal](../../../../apps/LumiViz/docs/modellierung/anbindung-ic/Uebernahme_Journal.md) (J12 ff.).

## 2. Bau

- `Solution.json`: STATIC, `compile_options` nach E1 a (IK2-5 a) wie `InstrumentCore` — MSVC `/fp:precise`,
  clang/gcc `-ffp-contract=off -fno-fast-math`, **PRIVATE**. Gerechnet wird in den `.cpp`-Dateien.
- `src/Source.cmake` nennt `Kerne.cpp` und bindet je Klasse `src/<klasse>/Source.cmake` ein; jede nennt ihre Quellen
  **und** Köpfe (sonst fehlen sie im Paket).
- Paket `package_instrumentmodels` → `out/package/instrumentmodels-v<ver>.zip`: das erzeugte `CMakeLists.txt` bricht ab,
  wenn das Ziel `InstrumentCore` fehlt (dessen Paket zuerst einbinden), und linkt es PUBLIC.

## 3. Schnittstellen

| Kopf | Inhalt |
|---|---|
| `Kerne.hpp` | `kerne()`: die Fabrik der eingebauten Kerne — `hammerString` (34d), `bar` (34g), `membrane` (34h), `struckString` (34i), `freeReed` (34j), `pluckedString` (34k); die übrigen Klassen folgen |
| `zupf/Zupf.hpp` | 34k-7d-4 (c): das Spiel der Rechenfassung 2 `ZupfSpiel` — Saiten je Taste als Kurven (Harfe, Cembalo) oder ein Saitensatz (Gitarre, Laute, Oud; `jeSaite`), Zupf (Ort je Taste, Auslenkung oder Kraft je Taste, Pegel und Neigung je Stufe, Winkel, Breite, Abloesetempo), Notenende `daempfenS` (ZN1 a), die gestimmte Tafel `umlauf`, Bezug; `tastensaiteAus`, `setzeSaitenJeTaste`, `zupfNote` (die Note fuer die Schleife: Saite und Bund aus der Note nach ZK2 a, Filter aus der Tafel, Zupf nach der Stufe, Daempfer ab dem Ende), `kVorlauf` 2 ms, die fuenf Vorgaben Seit 0.17.0: `Mitschwingen` im Spiel, `freieSaiten` (die mitschwingenden Saiten zur Note), `freiBisStille` (NF1 a). Seit 0.18.0: der Tastenstoß (`stossImpuls`, `stossBreite`, `stossJeStufe`; GZ10 a), je Note in `ZupfNote::stossImpuls`. Seit 0.19.0: der Lautenzug (`lautenzug`, `filzWiderstand`, `filzAbstand`; GZ11 a). Seit 0.20.0: die Pedale (`hatPedale`, `pedale`; PD1 a–PD4 a) mit `Harfensaite`, `gespielteHarfensaite`, `harfensaiteDerTaste`, `istSaiteDerTaste`, `pedalstellungen`, `tastensaiteAus` je Saite und Stellung; `freieSaiten` der Harfe nach dem Klang (PD2 a); 34k-7e: `capoAus` (das Capo aus Note und Bund; die leeren Saiten klingen mit ihm), `ClipNote`, `baueZupfClip`, `rechneZupfClip` (BZ1 a: mehrere Noten in einer Schleife, Bezug der Tests) |
| `zupf/ZupfKern.hpp` | der Kern: `kKernName` `"pluckedString"`, `kRechenFassung` 2, `kernTyp()` (Tafel mit *Keys*, *Strings*, *Pluck*, *Tunable*, *Output*; `stegImAuftrag`), `werteAus`/`spielAus`, `vorlagen()`, `werteVon`, `ZupfKern` (`rechneAmSteg`: die Kraft am Stegpunkt der Note, ohne `Steg` im Auftrag starr; `rechne` dieselbe Kraft als Ton; `nachklang`) Seit 0.17.0: Gruppe *Sympathetic strings* (`sympatheticStrings`: `none`, `openStrings`, `octavesFifthsFourths`), `rechneAmSteg` mit einer Kraft je Stegpunkt, `rechne` ihre Summe, `nachklang` bis zur langsamsten freien Saite (NF1 a). Seit 0.18.0: Gruppe *Key knock* (`knockImpulse`, `knockWidth`, `knockPerStep`), nur mit Körper im Auftrag. Seit 0.19.0: Gruppe *Buff stop* (`buffStop` `off`/`on`, `buffResistance`, `buffDistance`). Seit 0.20.0: Gruppe *Pedals* (`pedalC` … `pedalB`, −1/0/+1), `pedalMechanism` (`none`/`harp`) unter *Strings*; 34k-7e: `festeRate` 48 kHz (RU1 a), `beginneAmSteg` (NK1 a). Seit 0.25.0 (34k-8b, ZG2 a): `fretless` unter *Strings* (die Oud an; nicht in den Abhängigkeiten der Umlauf-Tafel), `KernAuskunft::saitensatz`, `saitensatzVon(spiel)` und `kernTyp().saitensatzAus` (je Chor die leere Saite, Mensur, Bünde, bundlos; Harfe und Cembalo leer). Seit 0.26.0 (34k-8c, ZG3 b): Rechenweg Kette, Spuren `bend` und `vibrato`, Gruppe *Left hand* (`slideTime`, `vibratoRate`, `vibratoOnset`); eine Kette (die erste Note und die gebundenen danach) haelt bis zum Ende der letzten, die gezupften Saiten bekommen einen `Lagelauf` (`kettenWeg`, `kettenGlieder`, `setzeLagelauf` in `zupf/Zupf`) |
| `zupf/Pedale.hpp` | 34k-7d-4: die Pedale der Harfe aus IC ohne das Spiel (`harfenSaiten`, `saitenFuer`, `spielbar`, `glissandoNoten`, `pedaleVorschlag`, `pedalSpurVorschlag` mit `PedalNote`); in die Tafel mit 34k-7d-6 |
| `zunge/Zunge.hpp` | 34j: das Spiel `ZungenSpiel` (Größen je Taste als Kurven: Länge, Breite, Masse je Fläche, Dämpfung, Aufbiegung, Seitenspalt, Kanzelle, Kanal, Ventil; ein Windbereich `windMin`/`windMax`; Chöre und Bass-Chöre als `Chor`; die gestimmten Kurven f₀, Bend, Stärke je Stufe, Nachklang), `ZungenAnschlag` (Expression, Pitch, Vibrato, Balg je als Wert und Verlauf), `ZungenMessung`, `rechneZungenTon`, `rechneEineZunge`, `zungeAn`, `windBei`/`windMitte`, `bendAn`/`oeffnungFuer`/`ventilFuerCent` (ZV8 a), `staerkeBei` (ZV10 a), `nachklangBei` (ZV13 a), die vier Vorgaben `baueVorgabeAkkordeon/Harmonium/Melodica/Mundharmonika` (`src/zunge/Vorgaben.cpp`, Herleitung S190) |
| `zunge/ZungeKern.hpp` | der Kern: `kKernName` `"freeReed"`, `kernTyp()` (Tafel „Free reed“, Rechenfassung 2, neun Gruppen), die gestimmten Namen (`reedFrequency`, `bendStep1…7`, `bendLimitOpening`, `bendLimitCent`, `strengthAtLevel2…20`, `releaseTime`; `gestimmteNamen()`), die Spur `bellows`, die innere Größe `reedTip`, `werteAus`/`spielAus`, `anschlagAus`, `vorlagen()` (`accordion`, `harmonium`, `melodica`, `harmonica`), `werteVon`, `ZungeKern` |
| `saite/Saite.hpp` | 34i, aus IC: das Spiel `SaitenSpiel` (Kurven über den Umfang, Tangente oder Schlägel, Mittelsteg, Mitschwingen, Dämpfer, Garn, Schieber, Tonabnehmer, Verstärker), `SaitenAnschlag`, `SaitenMessung`, `saitenNachklang`, `rechneSaitenTon`, `rechneSaitenClip` (Mitschwingen je Clip), `richteSaitenSpiel` (auf den Umfang der Tafel, `kSaitenUmfangMin/Max`, KL4-1 a), die drei Vorgaben `baueVorgabeClavinet/Hackbrett/Cimbalom` |
| `saite/SaiteKern.hpp` | der Kern: `kKernName` `"struckString"`, `kernTyp()` (Tafel mit zehn Gruppen, Bezug in einer Runde), die Spuren `damperSlider`, `keyPressure`, `pickupSelection`, `werteAus`/`spielAus`, `abnehmerWahlAus`, `anschlagAus`, `vorlagen()` (`clavinet_modal` ausgeliefert, `hammered_dulcimer`, `cimbalom` nicht — KL1 a), `werteVon`, `SaiteKern` |
| `gemeinsam/Membran.hpp` | 34h, aus IC: die Moden kreisrunder Felle mit Luftlast (Rayleigh) und Kessel als Luftfeder, zwei Felle gekoppelt (`Fell`, `FellMode`, `Kessel`, `fellModen`, `formAn`, `besselNull`); der Löser `zerlegeSymmetrisch` aus dem Core |
| `trommel/Trommel.hpp` | 34h, aus IC: das Spiel `TrommelSpiel` (Felle mit `Belag` als Werte, Kessel, Schlägel, Gleiten, Teppich, Rauschen, Wirbel), `TrommelAnschlag` (mit `tempo` von außen und der Spur `pitch`), `TrommelMessung`, `bereite`, `rechneTrommelTon`, `trommelNachklang`, `belagFunktion`, die sieben Vorgaben (`baueVorgabe…`) |
| `trommel/TrommelKern.hpp` | der Kern: `kKernName` `"membrane"`, `kernTyp()` (Tafel mit dem Umfang je Instrument, Bezug in zwei Runden), die Spuren `stroke`, `roll`, `snaresOff`, `pitch`, `werteAus`/`spielAus`, `schlagAus`, `anschlagAus`, `vorlagen()` (die sieben mit Namen nach TM4 a, je mit den Quellen der Werte ohne Kurve, QM1 a), `werteVon` (die Werte einer Vorlage mit ihren Quellen; die Tafel trägt die der ersten Vorlage), `TrommelKern` |
| `gemeinsam/Balken.hpp` | 34g, aus IC: Biegemoden eines Balkens aus finiten Elementen (Euler–Bernoulli, Lager frei, gelenkig, eingespannt), `formAn`, `freiFreiVerhaeltnisse`, `kragBetaL`; der Löser `zerlegeSymmetrisch` aus dem Core |
| `gemeinsam/Umlauf.hpp` | 34k-7c (UL3 a, UL3-1 a): der Umlauf der gezupften Saite — das Ziel exp(−2 i k L) aus der Wellenzahl der steifen, gedämpften Saite (`Saitenwerte`, `wellenzahl`, `umlaufDerSaite`: Valette oder monofil nach Woodhouse & Lynch-Aird), das Filter H = z^(−N) · Thiran(D) · Kette · Verlust (`Umlauffilter`, `Biquad`, `thiranNenner`, `verzugThiran`, `verzugKette`, `antwort`, `stimmeGlied`) und im Takt (`Iir` in transponierter Direktform II, `Umlauflauf`). Der Verzug des Thiran-Glieds geschlossen als N ω + 2 arg A(e^{iω}) (S220: einmal abgewickelt lag er über rund 4,8 kHz um 2π daneben); a₀ = 1 gesetzt (bei D = N stand 0/0). Seit 0.9.0 (34k-7d-3) die Teile, die der Kern zur Laufzeit braucht und der Entwurf mit ihm teilt: Raster und Takt (`kRate`, `kRaster`, `rasterHz`, `omegaVon`, `verzugVon`), `grundtonDerSaite`, `stimmeAmGrundton` (das Glied am Grundton wie der Entwurf — die Tafel trägt N und D nicht), `sigmoid`, `legendre`, die gebundene Tafel einer Saite `Saitentafel` (`ketteAn`, `verlustAn`) und `filterAn` |
| `zupf/Saiten.hpp` | 34k-7d-3: die Saiten von Rechenfassung 2 — `harfenSaite` (Bell 1988, je Taste über die Pedale, KQ22 a; Verluste der Metallsaiten HM2 a), `cembaloSaite` (Taskin 1769, Di Veroli), `saitensatzGitarre` / `saitensatzLaute` / `saitensatzOud` (Mensur, Bünde, Chöre mit Oktave und Verstimmung im Einklang), `monofil`, `umsponnen`, `gestimmtAmZug` (EK1 a: jede Saite über den Zug auf den ersten Teilton mit Steife am starren Steg gestimmt); dieselben Zahlen wie der Prüfstand S199 (`werte/zupf_pruefstand.txt`) |
| `zupf/UmlaufTafel.hpp` | 34k-7d-3 (ZK1 a): die Tafel des Umlauf-Filters als Liste der Parametertafel (`kUmlaufTafel`, `umlaufTafelAngabe`, `UmlaufEintrag`, `umlaufTafelListe`, `umlaufTafelEintraege`) — je Taste Kette, Verlust und Ordnung des Glieds, je Saite Reihen und Verlust an den Stellen |
| `zupf/Schleife.hpp` | 34k-7d-4 (a) (GZ5 a, GZ5-1 a, ZU1 a, UL3 a): die Saitenschleife einer Note an einem Stegpunkt im Takt — `quelleImTakt` (die Quelle des Zupfs je Saite genau aus der Frequenzantwort auf der Geraden ω − i s₀, mit einer FFT über die Note, höchstens 2¹⁸ Werte: Kraftstufe, Fingerbreite, Neigung GZ6 a, Kraftstoß der Harfe), `welleBei` (Wellenzahl und Impedanz bei komplexer ω; seit 0.13.0 dazu der verlustfreie Teil der Impedanz `zVerlustfrei` und ihr Grenzwert `zLang` — die Quelle nimmt den Anteil der Steife heraus, den die Saite am Steg mit festem √(T μ) nicht trägt, ZT1 a; seit 0.15.0 `steife` x = EI′ k² / T′ und in der Quelle der Faktor (1 + x) / (1 + 2 x), die Kraft der gelenkigen steifen Saite am Steg, ZI1 a), `Zupfangabe::kipp` (die Neigung je Stufe ohne Pegel, GZ6 a; S224 berichtigt — die Stufe zählte doppelt), `daempferAn` (sieben breite Moden, φ² per NNLS an Re Y = n(f) φ_rms² / 4), `rechneSchleife` (Umlauf-Filter je Saite und Polarisation mit Ringpuffer für N; Moden der Körperdatei und des Dämpfers „genau für stückweise lineare Kraft“; Durchgriff (I + M Z) u = u_frei + 2 M Z v⁺; Ausgang die Stegkraft senkrecht und parallel, Summe über einen Chor). Noch nicht im Kern: Tafel, Adapter, `rechneAmSteg` folgen mit 7d-4 (c) Seit 0.17.0 (34k-7d-5, GZ8 a, DSP1 a): mehrere Stegpunkte (`Schleifenauftrag::punkte`, `SchleifenSaite::punkt`), mitschwingende Saiten ohne Quelle (`gezupft`), der Durchgriff über alle Punkte (F = Z A (2 v⁺ − u_frei)), der Dämpfer je Punkt, die Kraft je Punkt (`Schleifenkraft::punkte`). Seit 0.18.0 (34k-7d-6, GZ10 a): der Tastenstoß als Kraft auf den Boden am ersten Punkt (`stossImpuls`, `stossBreite`), über den Steg mit den Saiten gekoppelt. Seit 0.19.0 (GZ11 a): der Lautenzug am Sattel (`SchleifenSaite::sattelWiderstand` / `sattelAbstand`, `sattelBei` geschlossen, `sattelfilterFuer` im Takt, passiv); 34k-7e: `Schleife` (dieselbe Rechnung in Stücken, zusammen Bit für Bit wie `rechneSchleife`; NK1 a), `Zupfung` / `Schleifenauftrag::zupfe` (mehrere Zupfe je mit Saite und Beginn; BZ1 a) |
| `zupf/ModenSchritt.hpp` | RK2 a (S232): die Moden der Schleife einen Takt weiter — `ModenFelder`, `ModenWeg` (`vor`: Rekursion und Projektion in vier festen Bahnen, `zurueck`: die Kraft auf die Moden), skalar oder mit AVX (256-Bit-Intrinsics, keine Schalter für die Datei, kein FMA), Bit für Bit gleich; `modenWeg` wählt einmal über CPUID und XGETBV, `modenAvxMoeglich`, `setzeModenWeg` (Tests) |
| `gemeinsam/Reibung.hpp` | 34g, aus IC: die Reibung Bogen–Schwinger nach Galluzzo mit Haften und Hysterese (der Bogen am Stab, später Klasse 3) |
| `stab/Stab.hpp` | 34g, aus IC: das Spiel `StabSpiel` (Kurven über den Umfang des Instruments), `StabAnschlag`, `StabMessung` (mit dem gehaltenen Teil für den Stimmer), `stabModen`, `stabNachklang`, `rechneStabTon`, `richteStabSpiel`, die zehn Vorgaben (`baueVorgabe…`, `alleStabSpiele`) |
| `stab/StabKern.hpp` | der Kern: `kKernName` `"bar"`, `kernTyp()` (Tafel mit dem Umfang je Instrument, Auskunft, `erzeuge`), die Spuren `motor`, `bowed`, `malletOffset`, `damperPressure`, die gestimmten Werte `partnerGain` und `bowForce*`, `werteAus`/`spielAus`, `anschlagAus`, `vorlagen()` (die zehn mit Namen nach KS4 a, je mit den Quellen der Werte ohne Kurve, QM1 a), `werteVon` (die Werte einer Vorlage mit ihren Quellen; die Tafel trägt die der ersten Vorlage), `StabKern` |
| `hammer/HammerSaite.hpp` | das Spiel des Flügels: `HammerSaite` (22 Kurven über A0–C8), `kurvenAngaben()` (die eine Liste: Feld, Name in `coreParams`, Titel, Gruppe, Einheit, Skala, Grenzen), `richteHammerSaite`, `hammerSaiteVorgabe` (jede Kurve mit Belegkraft und Herkunft), `chorAn`, die Formeln nach RT-0425, Kartofelev & Stulov 2014 (Hysterese ε und Steife Q0, seit S187 HS-3 a) und Rigaud |
| `hammer/HammerTon.hpp` | der Ton: `HammerAnschlag` (Taste, Hz, Stufe, Halten, Dämpfer, Rate, `tempoFaktor`, Moderator, `ueberabtastung` — Vorgabe `kHammerUeberabtastung` 32 seit S187), `rechneHammerTon`, `hammerNachklang`, `hammerTempo`, Moden des Chors (`chorModen`, `ebenenModen`, `stossJeSaite`, `hammerTeiltonModen`), `kHammerKraftBezug`, `kSchalldruckBezug` |
| `hammer/HammerKern.hpp` | der Kern: `kKernName` `"hammerString"`, `kernTyp()` (Tafel „Hammer string“, Auskunft, `erzeuge`), `Pedalwerte` (Gruppe *Pedals*, FU2 a), `werteAus` (seit 34i mit dem Umfang, KL4 a)/`saiteAus`/`pedalwerteAus` (Spiel ↔ Werte), `anschlagAus`, `vorlagen()` (34i: `upright_piano`, `honky_tonk_piano`, `electric_grand_piano`; der Flügel selbst ist die Tafel), `werteVon`, `HammerKern` |
| `hammer/HammerSaite.hpp` (34i) | dazu `baueVorgabeUpright`, `baueVorgabeHonkytonk`, `baueVorgabeCp70` aus IC `VorgabenRest.cpp` (`src/hammer/Vorgaben.cpp`) |

### 3.1 Der Flügel — Kern `hammerString`

- **Tafel** (IK2-4 a, §6a; Titel „Hammer string“, TT1 a): Gruppen *Keys* (seit 34i `noteMin`/`noteMax`, KL4 a),
  *String*, *Choir*, *Decay*, *Hammer*, *Damper*, *Pedals*; die 22 Kurven aus `kurvenAngaben()`, dazu `undampedFrom`
  (Ganzzahl, 89), `softFactor` (1), `moderatorStiffness` (2), `moderatorExponent` (2). Möglicher Tastenumfang 21–108,
  `rechenFassung` 2 (seit S187, HS-3 a: der Kontakt 32-fach überabgetastet, mit der Hysterese nahe 1 erst dort
  konvergent). Der Körper steht **nicht** in der Tafel, sondern
  an der Schicht (FU1 a) — die App faltet ihn.
- **Auskunft:** Rechenweg *Note*, Stufe im Namen (`:a<stufe>`), Spuren `soft` und `practice` (Stufe ≥ 0,5 am Beginn der
  Note), innere Größe `contact` (Kontaktzeit, Kraftspitze); die Vorbereitung ist billig.
- **Rechnen:** `HammerKern::rechne` rechnet je Auftrag die erste Note mit `rechneHammerTon`, in Einheiten von
  `kHammerKraftBezug` Newton am Steg (Mono). Mit den Vorgaben (`tempoFaktor` 1, Moderator 0) Bit für Bit wie die
  Hammer-Saite der App bis S175 (Flügel-Bezug `hammer_bezug_windows.txt`, alle Töne).
- **Belegkraft:** jede Kurve trägt die ihre; besteht eine aus gemessenen und belegten Teilen (B: gemessen bis E2,
  darüber Rigaud), gilt die schwächere. Ungemessen bleibt der Flügel, solange ein klangbestimmender Wert nicht
  *Gemessen* ist (`kern::ungemessen`) — heute die Pedale und die vorläufigen Kurven.

### 3.2 Die Stabspiele — Kern `bar` (34g)

- **Ein Kern, viele Instrumente** (KS1 a): die Tafel trägt den möglichen Umfang 21–108, jedes Instrument seinen eigenen
  in `noteMin`/`noteMax` (Gruppe *Keys*); Kurven, Probe des Bezugs und Ansicht folgen ihm. Gruppen *Keys*, *Bar*,
  *Partner*, *Mallet*, *Damper*, *Motor*, *Pickup*, *Bow*, *Output*; 57 Werte; Grenzen aus IC `richteStabSpiel`.
- **Gestimmt** (KS2 a, KS3 a): `partnerGain` (Ziel `partnerGainDb` an `partnerGainNote`), danach die sechs Fenster des
  Bogens; der Stimmer steht in `InstrumentMeasure/StabStimmen`. Bezug `outputReference` (IK2-10 a).
- **Auskunft:** Rechenweg *Note*, Stufe im Namen, Spuren `expression`, `motor`, `bowed`, `malletOffset`, `damperPressure`
  (im Loop mit 31g), innere Größe `contact`; der Körper liegt im Kern (`koerperAnDerSchicht` aus — der Creator zeigt
  keinen *Body*).
- **Adapter:** die erste Note; der Dämpfer am Ende der Note; ohne Spur `motor` kein Motor (Phase 0); gestrichen ab
  `bowedFrom` (63). Die Rechnung Bit für Bit wie IC (die elf Abdrücke aus IC `werte/abdruck_msvc.txt`, Windows).
- Übersicht der Instrumente, Rechenzeit und Kennzahl: `apps/LumiViz/docs/modellierung/platte-stab/README.md`.

### 3.3 Die Trommeln — Kern `membrane` (34h)

- **Ein Kern, sieben Trommeln:** Tom, Pauke, Bassdrum, Snare, Tabla, Conga, Bongo (Dateinamen nach TM4 a); eine feste
  Trommel hat eine Note (die Rolle im Kit), die Pauke den Umfang C3–G3 und `tunable` (die Note wählt die Spannung, (1,1)
  auf der Note). Gruppen *Keys*, *Heads* (Liste, ein oder zwei Felle, je mit Belag als Werte), *Shell*, *Stroke*,
  *Glide*, *Snares*, *Noise*, *Roll*, *Output*. Keine Kurven, keine gestimmten Werte; der Bezug in zwei Runden (die
  Rauschanteile hängen am Bezug, IK2-10 a).
- **Adapter** (TM1 a): die Geschwindigkeit des Kopfes folgt der Stufe in dB wie bei Hammer und Stab, tempoFf ·
  10^(Stufe/20) — `tempoPp` aus IC steht nicht in der Tafel. **Spielweisen** (TM2 a) als Spuren am Beginn der Note:
  `stroke` 0–5 (normal, Mitte, Rand, Randschlag, Reifen/Cross-Stick, gedämpft), `roll` (Wirbel über die Länge der Note),
  `snaresOff`; `pitch` ist das Pedal der Pauke. Feste Werte je Kit-Rolle und Drum-Spur trägt die App (`coreTracks`).
- **Vorbereitung:** die Moden je Instrument beim Bau des Kerns (`bereite`, 0,05–0,3 s; `vorbereitungTeuer`); die Vorgaben
  sind Daten. **Nachklang:** neu (IC kennt keinen) — die langsamste Mode bis −60 dB nach den Schlägen.
- Die Rechnung Bit für Bit wie IC (`werte/trommel_ic.txt`: zwei IC-Abdrücke, sieben ff-Töne, sieben Spielweisen der
  Snare, sieben Bezüge — gerechnet mit den IC-Quellen unter MSVC, `docs/modellierung/anbindung-ic/abdruck_trommel.cpp`).
- Übersicht, Rechenzeit und Kennzahl: `apps/LumiViz/docs/modellierung/membran/README.md`.

### 3.4 Klasse 1 ohne Flügel (34i)

- **Auf dem Flügel-Kern** (KL2 a): Upright (Flügel mit Bass gekappt auf 1,189 m, µ und B mal (L_F/L_U)²), Honky-tonk
  (das Upright, ±1 Hz bei A4 ab MIDI 41), CP-70 (eine Saite bis MIDI 42, 73 Tasten 28–100). Die IC-Vorgabe des Flügels
  ist dieselbe wie unsere (fünf IC-Abdrücke Bit für Bit). Ohne Boden (KL3-1 a: ein Upright-Bauplan mit Maßen fehlt).
- **Kern `struckString`** (KL1 a): die angeschlagene Saite aus IC — Tangente (Stoß und Klemme, nach dem Loslassen drei
  Halbtöne tiefer), Schlägel, Mittelsteg 3 : 2, Mitschwingen je Clip. Gruppen *Keys*, *String*, *Decay*, *Course*,
  *Excitation*, *Tangent*, *Damper*, *Pickups* (Liste der Lagen), *Amp*, *Output*. Bezug in einer Runde (er teilt nur
  den Ausgang); die Probe von LumiViz gibt dieselben Bits wie IC `normiere`. Auskunft: Rechenweg *Note*, Stufe im Namen,
  Spuren am Beginn der Note, innere Größen `contact`, `release`.
- **Umfang** (KL4-1 a): die Kurven aller Kerne richten sich nur nach dem Umfang der Tafel, nicht nach dem des Instruments
  (`richteStabSpiel`, `richteSaitenSpiel` ebenso) — ein kleinerer Umfang ändert keinen Ton darin.
- Die Rechnung Bit für Bit wie IC (`werte/klasse1_ic.txt`: zwölf Abdrücke aus `abdruck_msvc.txt`).

### 3.5 Die durchschlagende Zunge — Kern `freeReed` (34j)

- **Ein Kern, vier Instrumente:** Akkordeon (F1–A6, Bass-Seite unter F3 mit 8′ + 4′, Diskant Musette aus zwei Chören 8′),
  Harmonium (C3–F6, ein Chor, Gehäuse als Tiefpass 3 kHz), Melodica (F3–C6), Mundharmonika (C4–C7). Gruppen *Keys*,
  *Reed*, *Chamber*, *Wind*, *Ranks* und *Bass ranks* (Listen von `Chor`), *Case*, *Tunable*, *Output*.
- **Rechenfassung 2** (34j-6, ZV2 a–ZV9 a): die Größen je Taste als Kurven mit Quelle und Belegkraft (Gesetze aus der
  Herleitung S190, `docs/modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md`), ein Windbereich je Instrument über
  der Expression, f₀ am mittleren Druck gestimmt (ZV5 a), Bend über das Ventil je Taste auf dem Raster 2^(−1/4) mit
  Grenze (ZV8 a) — an Akkordeon und Melodica (`palletBend`).
- **Laufender Wind** (34j-7, ZV3 a, SK4 a): `KernAuskunft::anregungDauernd` — die Expression ist der Wind, kein Pegel;
  Expression, `pitch`, `vibrato` und `bellows` (Richtung 0/1, am Wechsel ein Druckeinbruch) über die Zeit, eine konstante
  Spur Bit für Bit wie der feste Wert. Stärke = `staerkeBei(Stufe)` · Expression (ZV10 a: je Taste gestimmt, bei welcher
  Stärke der Ton 2 … 20 dB leiser klingt; unter der Dynamik der Taste 0). Nachklang je Taste gestimmt (ZV13 a: der
  längste Ausklang über sechs Haltedauern und drei Stärken bis −60 dB unter der lautesten Stelle der Note).
- **Gestimmt** im Stimmer `InstrumentMeasure/ZungeStimmen` (alle vier in rund 41 s); Bezug `outputReference` über
  `normiere` (IK2-10 a).
- Die Rechnung des Übergangs Bit für Bit wie IC (34j-2), seit Rechenfassung 2 gegen `werte/zunge_ic.txt`, das der Kern
  selbst schreibt (`LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN=1`, Vermerk J70).
- Übersicht, Befunde und Rechenzeit: `apps/LumiViz/docs/modellierung/zunge/README.md`.

## 4. Tests

- `tests/unit/UnitTests/test_InstrumentModels.cpp` — `*InstrumentModels*`: `kerne()` kennt den Flügel (Tafel), Werte ↔
  Spiel, der Adapter rechnet wie `rechneHammerTon`, Soft und Practice über Spuren.
- `test_InstrumentModelsStab.cpp` — `*InstrumentModels 34g*`: Balken und Reibung, die Tafel `bar`, gestimmt und
  normiert Bit für Bit wie IC, die Fälle aus IC `test_stab.cpp`, der Adapter, die Reihenfolge der gestimmten Werte, die
  Rechenzeit (meldet Zahlen); das volle Stimmen der Bogenfenster am Modell mit `LUMIVIZ_34G_STIMMEN=1` (rund 150 s).
- `test_LoopStab.cpp` — die mitgelieferten Dateien (schreiben mit `LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN=1`, Wächter,
  Hörproben `LUMIVIZ_34G_WAV`).
- `test_InstrumentModelsMembran.cpp` — `*34h*`: die Membran (Bessel-Verhältnisse, Nullstellen, Form), die Tafel
  `membrane`, Bezug und Abdrücke Bit für Bit wie IC, die Fälle aus IC `test_trommel.cpp`, der Adapter (Stufe, Spuren,
  Nachklang, innere Größen).
- `test_LoopTrommel.cpp` — die mitgelieferten Dateien (schreiben mit `LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN=1`, Wächter),
  die Spielweise an Drum-Spur und Kit-Rolle, die Hörliste `LUMIVIZ_34H_WAV`, die Rechenzeit (meldet Zahlen).
- `test_InstrumentModelsKlasse1.cpp` — `*34i*`: die Flügel-Vorgabe gegen IC, Upright/Honky-tonk/CP-70 und
  Clavinet/Hackbrett/Cimbalom/Clip Bit für Bit wie IC (direkt und über den Kern), der Bezug über die Tafel gleich IC
  `normiere`, die IC-Fälle aus `test_hammer_rest.cpp`, die Rechenzeit (meldet Zahlen); der Messfall
  `LUMIVIZ_34I_KLEMMEN=1` (was das alte Klemmen am CP-70 änderte).
- `test_LoopKlasse1.cpp` — die mitgelieferten Dateien (schreiben mit `LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1`, Wächter),
  die Hörliste `LUMIVIZ_34I_WAV`.
- `test_InstrumentModelsZunge.cpp` — `*34j*`: die Tafel `freeReed`, die Gesetze je Taste, die Abdrücke und Kurven gegen
  `werte/zunge_ic.txt`, Windbereich und Bend als Wächter, Stärke je Stufe und Nachklang am Ton nachgemessen, konstante
  Spuren und Balg; Messfälle `LUMIVIZ_34J_MESSUNG`, `LUMIVIZ_ZV12_MESSUNG`, alle vier stimmen mit `LUMIVIZ_34J_STIMMEN=1`.
- `test_LoopZunge.cpp` — die mitgelieferten Dateien (schreiben mit `LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN=1`, Wächter), der
  Wind im Ton der App (Expression, Crescendo, Pitch, Vibrato), die Hörliste `LUMIVIZ_34J_WAV`, die Rechenzeit (Zahlen).
- `test_LoopHammerSaite.cpp` (Kurven, Vorgaben, Datei Fassung 24), `test_LoopHammerTon.cpp` (am gerechneten Ton
  gemessen; Bezug je Plattform Bit für Bit, Rechenzeit `*31b-3*`), `test_LoopKleinEigen.cpp`.
- Wächter der Bits: `*Loop Werte*`, `*Klangfassung*`, Flügel-Bezug; im Creator `test_LoopInstrumentEditor`
  „Instrument-Creator 34d“ (Ansicht der Tafel, Save as Bit für Bit).

## 5. Changelog

| Version | Datum | Änderung |
|---|---|---|
| 0.30.0 | 2026-12-04 | Session 238 (Bibliothek 0.30.0). UB1 a (Instrumente_IC_Konzept.md §6, Messfall 8d-6): `umlauf::grundtonDerSaite` sucht die Stelle mit Verzug 2π halbiert statt der Reihe nach (Bit für Bit gleich, an 111 Saiten geprüft); `Lagelauf::umlaufBei` liest f₁ aus dem Raster der Glieder, dazwischen linear, der Konstruktor rechnet das Raster vor den Gleitfenstern. Der glatte Slide der Oud brauchte bis 156 % der Echtzeit, der Aufbau eines Slide bis 4 s; nachher wie die gehaltene Note (Oud 60: Schleife 1,8 %, Aufbau 0,15 s). |
| 0.29.0 | 2026-12-04 | Session 238 (Bibliothek 0.29.0). 34k-8d-5 Up / Down (ZG6 a, UD1 a; Instrumente_IC_Konzept.md §6): `pluckedString` liest die Richtung der Note — Up spiegelt den Winkel des Zupfs, neuer Wert `upLevel` (*Articulation*, −40 … 0 dB, Vorgabe 0) versetzt die Stufe wie eine leisere; nur am Saitensatz (Gitarre, Laute, Oud). `zupfNote` nimmt die Stufe als `double` (ganzzahlig Bit für Bit wie vorher). Ohne Angabe Bit für Bit wie vorher. |
| 0.28.0 | 2026-12-04 | Session 237 (Bibliothek 0.28.0). GW4 a geklärt, GW5 a gebaut (Instrumente_IC_Konzept.md §6): an einer Saite mit wechselnder Lage (`Lagelauf`: Legato, Slide, Bend, Vibrato) behielt das Umlauffilter beim Umstimmen den Zustand der transponierten Direktform II — je Umstimmen ein Stoß, der sich im Ring aufsummierte (Bend 200 Cent hin und zurück +1,4 dB im Band, Vibrato 30 Cent in 0,6 s +6,1 dB, nach einem glatten Slide der Grundton bis 3,5 dB und die Teiltöne 2–6 bis 25 dB neben 20 lg(L0 / L1)). Neu `umlauf::IirSignal` (Direktform I: der Zustand sind die eigenen Ein- und Ausgänge) und `Umlauflauf(filter, amRing)` mit `schrittAmRing`: das Glied vorn, es liest seine Eingänge im Ring (`kGliedTakteAmRing` Takte hinter dem Lesezeiger, der Ring ist um so viel länger; `ruheInDieMitte` rückt sie mit), dahinter Verlust und Kette. Dieselben Filter; Saiten ohne `Lagelauf` Bit für Bit wie vorher, Ketten mit wechselnder Lage klingen anders als in 0.27.0. Gemessen am Kern: Bend hin und zurück im Band ≤ 0,06 dB, Grundton ≤ 0,03 dB, glatter Slide am Grundton ≤ 0,05 dB, Teiltöne 2–6 ≤ 0,95 dB (Probe `docs/modellierung/gezupfte-saite/proben/2026-12-04_S237_slide_je_teilton.py`). |
| 0.27.0 | 2026-12-04 | Session 236 (Bibliothek 0.27.0). 34k-8d-4 in Arbeit (Instrumente_IC_Konzept.md §6: ZG8 a, GW1 a–GW4 a): Wert `slideLoss` (*Left hand*, 2 dB) — je Slide ein Widerstand am Saitenende als Glocke sin² über die Gleitdauer, wenigstens ein Umlauf, die Spitze an der Energie über die Phase (`Lagelauf::Gleitfenster`, `gleitDaempfung`); ohne Bünde der Faktor exp(m(t) − m(t − N)) auf die zurückkehrende Welle (`gleitMass`, `umlaufBei`), beim glatten Verlängern keine Ruhe (`gleitetGlattBei`). Ohne Slide Bit für Bit wie vorher; Slides der Oud abwärts klingen anders als in 0.26.0 (die Ruhe zählte dort mit). |
| 0.25.0 | 2026-12-03 | Session 233 (Bibliothek 0.25.0). 34k-8b (GZ1-1 a, ZG2 a; Instrumente_IC_Konzept.md Schnittfolge 34k-8): der Kern `pluckedString` meldet einen Saitensatz — `zupf::Saitensatz::bundlos` (die Oud), Wert `fretless` in *Strings* (für die Planung der App; die Umlauf-Tafel hängt nicht daran, ihr Abdruck bleibt), `saitensatzVon`, `kernTyp().saitensatzAus`. Der Ton bleibt Bit für Bit; die Spielweise der Note liest der Kern erst ab 34k-8c. |
| 0.26.0 | 2026-12-03 | Session 233 (Bibliothek 0.26.0). 34k-8c (ZG3 b, GZ9 a): Legato, Slide, Bend und Vibrato am Saitensatz als gleichwertige Länge. `zupf/Schleife`: `Lagelauf` (die Lage über die Zeit aus `Handweg`, das Glied an Grundton und Verzug auf einem Raster von 1/16 Halbton vorgerechnet, dazwischen linear — höchstens 0,0026 Cent neben `filterAn`), `SchleifenSaite::lage`; die Schleife liest den Ring mit eigenem Zeiger (bei fester Lage gleich dem Schreibzeiger, Bit für Bit wie vorher) und setzt je `kLageSchritt` (0,25 ms) das Filter an der auf 1/1024 Halbton gerundeten Lage (je Lage gemerkt). `gemeinsam/Umlauf`: `GliedZiel` und `gliedZielAmGrundton` (`stimmeAmGrundton` ruft es, Bit für Bit), `Iir::setzeBeiwerte` / `setzeZweiter`, `Umlauflauf::setze` (Beiwerte tauschen, Zustand behalten). `zupf/ZupfKern`: Rechenweg Kette, Spuren `bend` / `vibrato`, Gruppe *Left hand*. Ohne Bewegung Bit für Bit wie vorher; Harfe und Cembalo lesen keine Kette. |
| 0.25.0 | 2026-12-03 | Session 233 (Bibliothek 0.25.0). RK2 a (Instrumente_IC_Konzept.md §6): neu `zupf/ModenSchritt` — die Moden der Schleife skalar oder mit AVX (256-Bit-Intrinsics, zur Laufzeit über CPUID gewählt, `setzeModenWeg` für Tests), Bit für Bit gleich; `welleBei(saite, ω, verlust, angepasst)` mit den Merkwerten in der Hand, `quelleImTakt` holt sie einmal je Saite. Aufbau je gezupfter Saite rund 30 % schneller, die Schleife einer Saite 15–25 %. |
| 0.23.1 | 2026-12-03 | Session 232 (Bibliothek 0.23.1). RK1 a (Instrumente_IC_Konzept.md §6): `zupf/Schleife` (`Schleife::Zustand::weiter`) vektorisierbar — Zeiger ohne Überlappung auf die Felder der Moden, `w` und `A`, Grenzen lokal, Projektion mit Lanes; jede Rechnung in derselben Reihenfolge, Bit für Bit gleich. Eine Saite ohne Mitschwingen rund halb so viel Rechenzeit. |
| 0.23.0 | 2026-12-02 | Session 231 (Bibliothek 0.23.0). EK1 a (Instrumente_IC_Konzept.md §6): `zupf/Saiten` stimmt jede Saite über ihren Zug (`gestimmtAmZug`, T = 4 L² m f² − π² EI / L²) — Harfe auf die gleichstufige Tonhöhe ihrer Saite statt Bells ganzer Hertz, Gitarre statt der gerundeten T der Quelle, Cembalo, Laute, Oud mit Steife; Masse, Biegesteife, Verluste unverändert. Tafel, Bezüge und Abdrücke neu (Journal J83). |
| 0.22.0 | 2026-12-01 | Session 229 (Bibliothek 0.22.0). 34k-7e (Instrumente_IC_Konzept.md §6: RU1 a, BZ1 a, NK1 a): die Schleife in Stücken, mehrere Zupfe, `rechneZupfClip` neu, Capo der leeren Saiten; am Stück Bit für Bit wie vorher (`werte/zupf_ic.txt` unverändert). |
| 0.21.0 | 2026-12-01 | Session 229 (Bibliothek 0.21.0). HM2 a (Instrumente_IC_Konzept.md §6): Verlust der elf Metallsaiten der Harfe η_F 2,5·10⁻⁵, η_A 0,2 1/s, η_B 1,2·10⁻² (bisher von der Gitarre übertragen); `werte/zupf_umlauf.json` 33 Einträge der Harfe neu, `zupf_pruefstand`, `zupf_mitschwingen`, `zupf_pedale`, `zupf_ic` neu (J82); die übrigen Instrumente unverändert. |
| 0.20.0 | 2026-11-30 | Session 228 (Bibliothek 0.20.0). 34k-7d-6, dritter Teil (Instrumente_IC_Konzept.md §6: PD1 a–PD4 a): Pedale der Harfe; `UmlaufEintrag::saitenTaste` (`stringKey`, immer geschrieben), `werte/zupf_umlauf.json` mit 58 Einträgen mehr (die übrigen 164 gleich), `werte/zupf_pedale.txt` neu. Ohne Körper Bit für Bit wie vorher (`werte/zupf_ic.txt` unverändert); mit Körper ändert PD2 a in C-Dur die mitschwingenden Saiten an F, H und den schwarzen Tasten. |
| 0.19.0 | 2026-11-30 | Session 228 (Bibliothek 0.19.0). 34k-7d-6, zweiter Teil (Instrumente_IC_Konzept.md §6: GZ11 a): Lautenzug des Cembalos, Gruppe *Buff stop* (aus); `werte/zupf_lautenzug.txt` neu. Ohne Lautenzug wie vorher (`werte/zupf_ic.txt` unverändert). |
| 0.18.0 | 2026-11-30 | Session 228 (Bibliothek 0.18.0). 34k-7d-6, erster Teil (Instrumente_IC_Konzept.md §6: GZ10 a, KQ30 a, KQ75 a): Tastenstoß des Cembalos, Gruppe *Key knock*; `werte/zupf_tastenstoss.txt` neu. Ohne Körper Bit für Bit wie vorher (`werte/zupf_ic.txt` unverändert). |
| 0.17.0 | 2026-11-30 | Session 227 (Bibliothek 0.17.0). 34k-7d-5 (Instrumente_IC_Konzept.md §6: GZ8 a, DSP1 a, NF1 a): Mitschwingen je Note über mehrere Stegpunkte; `werte/zupf_mitschwingen.txt` neu. Ohne Steg Bit für Bit wie vorher (`werte/zupf_ic.txt` unverändert). |
| 0.16.0 | 2026-11-29 | Session 225 (Bibliothek 0.16.0). VF1 a, CE1 a (Instrumente_IC_Konzept.md §6): `umlauf::Verlust` als Verstärkung und Abschnitte (`Verlustabschnitt`, `abschnittAus`), `Saitentafel::verlustPegel` / `verlust` als Legendre-Reihen mit `verlustAn` (die Mittelung zwischen Stellen entfällt); `UmlaufTafel` mit `lossGain`, `lossSections`, `lossGainSeries`, `lossSeries`. `werte/zupf_umlauf.json` (Format 2), `werte/zupf_pruefstand.txt` (22 Fälle) und `werte/zupf_ic.txt` neu. |
| 0.15.0 | 2026-11-29 | Session 225 (Bibliothek 0.15.0). ZI1 a (Instrumente_IC_Konzept.md §6): die Quelle mit der Kraft der gelenkigen steifen Saite am Steg (`Welle::steife`, `quelleBei`). `werte/zupf_pruefstand.txt` und `werte/zupf_ic.txt` neu. |
| 0.14.0 | 2026-11-28 | Session 225 (Bibliothek 0.14.0). SU1 a (Instrumente_IC_Konzept.md §6): die Schleife bei 96 kHz (`kSchleifenRate`, `kKernRate`, `kUeberabtastung`, `kBandSperre`; `kQuelleLaenge` 2¹⁹, `kNeigungFein` 2²²), die Kraft als jeder zweite Wert, die Zeiten des Daempfers im Takt des Kerns; `gemeinsam/Umlauf` — `kRate` 96 kHz, `kVerlustRate` 48 kHz (Band des kausalen Verlusts), `Umlauffilter::rate`, `Saitentafel::rate`, `omegaVon(hz, rate)`, `stimmeAmGrundton` und `filterAn` im Takt des Filters bzw. der Tafel; `zupf/UmlaufTafel` — Feld `rate` je Eintrag (ohne: 48 000), `UmlaufEintrag::rate()`; `zupfNote` lehnt eine Tafel eines anderen Takts ab. `werte/zupf_umlauf.json` und `werte/zupf_ic.txt` neu. |
| 0.13.0 | 2026-11-28 | Session 225 (Bibliothek 0.13.0). ZT1 a (Instrumente_IC_Konzept.md §6): `zupf/Schleife` — die Quelle rechnet mit z(ω) · √(T′μ) / (T′ k_vf / ω) statt z(ω) = T k / ω, die Saite am Steg mit festem √(T μ) (`impedanzImTakt`); vorher stand in der Stegkraft z / z(ω), an steifen Saiten über 4 kHz bis +2 dB (Cembalo 36 +0,10 LU am Hörort). `Welle` mit `zVerlustfrei`, `zLang`. `werte/zupf_ic.txt` mit den 45 Abdrücken neu. |
| 0.12.0 | 2026-11-27 | Session 224 (Bibliothek 0.12.0). VL1–VL7 (Instrumente_IC_Konzept.md §6): die Quelle des Zupfs und die Saite kausal — `zupf/Schleife`: Quellfilter `quellfilterKausal` (Neigung je Stufe minimalphasig, VL2 a; Bandgrenze 1 bis 20 kHz, darueber auf −120 dB, kausal, VL5 a; `kNeigungFein`, `kBandDurchlass`, `kBandBodenDb`), die FFT der Quelle fest `kQuelleLaenge` 2¹⁸ mit s₀ · Dauer = 8 und nur in der ersten Haelfte genutzt (VL3 a; an Noten ueber 5,4 s sprang die Kraft vorher um 20–90 dB), `welleBei(saite, laenge, ω)`; `gemeinsam/Umlauf`: der Verlust der Saite kausal (VL7 a) — `kausalerVerlust` (Δk je Satz Saitenwerte aus dem Cepstrum von Im k), `kausalAngepasst` (Zug und Biegesteife je Saite und Laenge an den Teiltoenen 1–30), `kausalerVerlustAuf` (Δk + i Im k auf der Geraden ω − i s₀ analytisch fortgesetzt, aus dem gedaempften Cepstrum — die Quelle der Schleife und der Bezug rechnen dort; mit Δk an |Re ω| klang der Bezug der Laute 38 rund 10 % langsamer ab), `wellenzahl(saite, laenge, ω)`, `wellenzahlOhneDispersion`, `wellenzahlVerlustfrei`. Der Vorlaeufer der Quelle vor −2 ms an allen fuenf Instrumenten ≤ −101 dB (vorher bis −8 dB). Tests: in `test_InstrumentModelsZupfBezug` die Faelle „Vorlauf der Note (VL1 a)“ (`LUMIVIZ_VL1_MESSUNG=1` misst Vorlaeufer und eine Note von 6,5 s) und „Note laenger als die Quelle (VL3 a)“ (12 s ohne Sprung); `werte/zupf_pruefstand.txt` neu (Bezug mit VL2 a, VL5 a, VL7 a), `werte/zupf_umlauf.json` neu entworfen, die Abdruecke neu. |
| 0.11.0 | 2026-11-27 | Session 224 (Bibliothek 0.11.0). 34k-7d-4 (c), (e), ZB1 a: **Rechenfassung 2 ersetzt Rechenfassung 1** — `zupf/Zupf` (Spiel, `zupfNote`), `zupf/ZupfKern` (Tafel *Keys*, *Strings*, *Pluck*, *Tunable*, *Output*, Adapter `rechneAmSteg`, `stegImAuftrag`), `zupf/Vorgaben` nach GZ6 a, GZ10 a, GZ13 a, KQ30 a, ZW1 a, ZD1 a, ZD1-1 a, ZD2 a, ZN1 a; `zupf/Saiten` mit dem Zupfort je Taste (`Tastensaite::zupfort`: Harfe 0,36 L, Cembalo nach Taskin); `zupf/Schleife` mit dem Daempfer am Sattel (`SchleifenSaite::daempferAb`, `…Rampe`, `…Leitwert`, `leitwertFuerAbklingen`, ZN1 a); `zupf/Pedale.hpp` ohne das Spiel. Entfernt: die Fassung aus IC (`rechneZupfTon`, `rechneZupfClip`, `rechneZupfSumme`, `StegMode`, `ZupfAnschlag`, `ClipNote`, `harfeMitPedalen`, `delayFactor`, `staerkeBei`, `anschlagAus`; zuletzt im Commit `62377e1a`, Journal J81). Tests: `test_InstrumentModelsZupf` neu (Tafel, Staerke, Daempfer, Bezug, Pedale, Determinismus, Abdruecke in `werte/zupf_ic.txt` mit `LUMIVIZ_ZUPF_ABDRUCK_SCHREIBEN=1`, zweite Tonhoehenmessung), `test_InstrumentModelsZupfBezug` prueft die 17 Faelle ueber `zupfNote`. Release-clang und Testing-MSVC eng gruen, alle Ziele bauen; 1941 Cases. |
| 0.10.0 | 2026-11-27 | Session 224 (Bibliothek 0.10.0). 34k-7d-4 (a): `zupf/Schleife` — die Saitenschleife der Rechenfassung 2 wie der Kandidat S200 (Quelle nach ZU1 a, Umlauf-Filter aus der Tafel, Steg „genau für stückweise lineare Kraft“ mit Durchgriff, Dämpfer GZ5-1 a mit `kern::nnls`). Neuer Fall „34k-7d-4 Schleife gegen den Bezug: alle Faelle“ in `test_InstrumentModelsZupfBezug` (mit 7d-4 (b) über den `Steg` aus `InstrumentBody/KoerperAmSteg`): die 17 Fälle von `werte/zupf_pruefstand.txt` samt Chören, Dämpfer auf 10⁻⁹; an Teiltönen bis 60 dB unter dem stärksten die Lage ≤ 1 Cent (im verstimmten Chor dazu die Verstimmung; gemessen ≤ 0,91, Laute 65 4,36 bei 4 Cent Verstimmung), früh ≤ 1 dB bis 40 dB darunter, ≤ 2 dB bis 60 dB, das Abklingen nach UL2 a (gemessen ≤ 5,8 %, Cembalo 84); die Stegkraft im Band 20 Hz – 20 kHz je Fenster (PK1 a) ≤ 0,1 / 0,1 / 0,5 dB (gemessen ≤ 0,08 / 0,08 / 0,40), über das ganze Band nur Meldung; rund 0,13–0,23 s je Note; `LUMIVIZ_34K7D4_TEILTOENE=1` meldet je Fall die Teiltöne und die Bänder 1–3 s. Kein Kern ruft die Schleife bisher — alle Kerne Bit für Bit wie vorher. |
| 0.9.0 | 2026-11-26 | Session 222 (Bibliothek 0.9.0). 34k-7d-3: in `gemeinsam/Umlauf` die Teile zur Laufzeit (Raster, `grundtonDerSaite`, `stimmeAmGrundton`, `Saitentafel`, `filterAn`, `sigmoid`, `legendre`) — der Entwurf in `InstrumentMeasure` 0.7.0 rechnet mit ihnen, Bit für Bit wie vorher (die Meldungen der Fälle `*34k-7c*` gleich wie S221); neu `zupf/Saiten` und `zupf/UmlaufTafel`. Der Kern `pluckedString` rechnet weiter Rechenfassung 1. Tests: `test_InstrumentModelsZupfBezug.cpp`. |
| 0.8.0 | 2026-11-24 | Session 220 (Bibliothek 0.8.0). 34k-7c: `gemeinsam/Umlauf` — Ziel und Glieder des Umlauf-Filters der gezupften Saite (UL3 a, UL3-1 a), im Takt gegen ihre Antwort geprüft (Journal J80). Kein Kern liest sie bis 34k-7d. **Lücke der Doku:** der Kern `pluckedString` (`zupf/`, 34k-2) steht hier noch nicht — kommt mit dem Abschluss der Stufe. |
| 0.7.0 | 2026-11-12 | Session 192 (Bibliothek 0.7.0; S183 trug die Doku 0.6.0, `Solution.json` blieb auf 0.5.0). S187 HS-3 a: der Hammer nach Kartofelev & Stulov 2014 (`stulovHammerHysterese`, `stulovHammerSteife`), `kHammerUeberabtastung` 32, `hammerString` Rechenfassung 2, die Celesta 32-fach (J65). 34j (S189–S192): der Kern `freeReed` unter `zunge/` — Übernahme Bit für Bit (J66–J68), Rechenfassung 2 mit den Größen je Taste (J70), laufender Wind, Stärke je Stufe und Nachklang je Taste (J71, J72), die vier Vorlagen `accordion`, `harmonium`, `melodica`, `harmonica` (J73). |
| 0.6.0 | 2026-11-09 | Session 183. LP2 b (WU1 a, KA1 a, CL1 a): die Vorgaben von Wurlitzer, Kalimba und Clavinet je Taste (`stab/Vorgaben.cpp` `wurlitzerMasseKg`, `kalimbaMasse`; `saite/Vorgaben.cpp` Durchmesser je Taste); Kern `bar`: Zupfen mit Kraft (`zupfKraftN`, Tafel `pluckForce`), Abnahmen `Schlitz` (Wurlitzer, Tafel `slot`) und `Steg` (Kalimba, Tafel `bridge`), Rechenfassung 2; Kern `struckString`: `durchmesserMm` statt `masseGm` (Tafel `stringDiameter` statt `stringMass`), der magnetische Tonabnehmer mit d² gewichtet, Rechenfassung 2; `StabStimmen` stimmt den Partner auch bei Abnahme Steg (Journal J60–J64). |
| 0.5.0 | 2026-11-09 | Session 181. 34i: Upright, Honky-tonk, CP-70 als Vorlagen des Flügel-Kerns (`hammer/Vorgaben.cpp`, `Vorlage`, `vorlagen()`, `werteVon`), der Umfang in der Tafel des Flügels (KL4 a), die Tafel heißt „Hammer string“ (TT1 a); der Kern `struckString` (`saite/`, KL1 a); `richteStabSpiel`/`richteSaitenSpiel` auf den Umfang der Tafel (KL4-1 a) (Journal J53–J59). |
| 0.4.0 | 2026-11-08 | Session 180. QM1 a: `Vorlage::quellen` und `werteVon` in `membrane` und `bar` — die Quellen je Instrument für die Werte ohne Kurve (Trommel je 2–5 der 9 Quellen; Celesta und Reed electric piano Stulov, Tine electric piano Sønderbo und Falaize & Hélie); die Tafel trägt die der ersten Vorlage; die Herkunft der Schlägel der Membran sagt jetzt, dass nur der Stock an der Kontaktzeit gesetzt ist (wie IC `Vorgaben.cpp`) (Journal J50, J51). |
| 0.3.0 | 2026-11-08 | Session 179. 34h (TM1 a–TM4 a): Klasse 5 als Kern `membrane` (Trommel, Vorgaben, Adapter), geteilter Baustein `gemeinsam/Membran` (Journal J42–J46). |
| 0.2.0 | 2026-11-08 | Session 178. 34g (KS1 a–KS4 a): Klasse 4 als Kern `bar` (Stab, Vorgaben, Adapter), geteilte Bausteine `gemeinsam/Balken` und `gemeinsam/Reibung`; der Flügel meldet `koerperAnDerSchicht` (Journal J31–J40). |
| 0.1.0 | 2026-11-07 | Session 176. Angelegt mit 34d (BK1 a, FU1 a, FU2 a): der Flügel als Kern `hammerString`. |
