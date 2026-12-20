# InstrumentCore — die Bibliothek der Rechenkerne

> **Version:** 0.21.0  
> **Datum:** 2026-12-20  
> **Typ:** CppModuleDoc  
> **Status:** gebaut (Stufe 34c; 34g: Umfang je Instrument, gestimmte Werte in Reihenfolge; QM1 a: Quellen am Wert; 34k-7b: Steg im Auftrag, Saite und Bund, Kraft je Stegpunkt; 34k-7d: gestimmte Liste; 34k-7d-4: Ausgleichsrechnung aus `InstrumentMeasure`; 34k-7e: feste Rate, Rechnung am Steg in Stücken, Umsetzer der Rate; 34k-8b: Spielweise der Note, Saitensatz des Kerns; 34k-8c: Weg der Hand, Bindung; 34m-8: Fall, Doit, Growl an der Note, Namen der Stufen einer Schalter-Spur; 34m-9: spielbare Tasten des Kerns; 34m-10d-1: Saat je Vorkommen; 34m-10e: Linien des Kerns; 34m-10f-1: Flussgesetz des Kerns; 34m-10f-3: Atem-Linie, Massstab der Dynamik; 34m-10f-5: Streuung der Intonation; 34m-10h-4: stellbare Werte); die Kerne in `InstrumentModels` (34d, BK1 a)  
> **Modul:** InstrumentCore (STATIC, `projects/libs/InstrumentCore`)  
> **Namespace:** `lumi::kern`  
> **Abhängigkeiten:** Standardbibliothek, pocketfft (`externals/pocketfft`, PRIVATE); kein Qt, kein `windows.h`  
> **Zielgruppe:** Entwickler  
> **Sprache:** Deutsch

---

## 1. Zweck

Die Rechenkerne der Instrumente rechnen hier, ohne Qt, hinter **einer** Ton-Schnittstelle
(`docs/audio/Instrumente_IC_Konzept.md` IK2-0 a, IK2-3 a, KN1 a). LumiViz nutzt die Bibliothek im Prozess und vorab
(Tonspeicher, Freeze); InstrumentsCalculation (IC) bezieht sie als Quellpaket (`package_instrumentcore`, TP1 a).
Die Bausteine kommen je aus der reicheren Fassung von IC oder LumiViz; jede Übernahme steht im
[Übernahme-Journal](../../../../apps/LumiViz/docs/modellierung/anbindung-ic/Uebernahme_Journal.md).

## 2. Bau

- `Solution.json`: STATIC, `compile_options` nach E1 a (IK2-5 a) — MSVC `/fp:precise` (ohne `/fp:contract`: keine
  automatische FMA; `/fp:contract-` gibt es nicht, Journal J0), clang/gcc
  `-ffp-contract=off -fno-fast-math`, **PRIVATE**. Deshalb wird in den `.cpp`-Dateien gerechnet, nicht in den Köpfen:
  was ein Kopf rechnet, übersetzt der Bezieher mit seinen Schaltern.
- `src/Source.cmake` nennt jede Quelle und jeden Kopf (private Köpfe gehören dorthin, sonst fehlen sie im Paket).
- `projects/libs/.gitattributes` und `externals/pocketfft/.gitattributes`: LF im Arbeitsbaum, damit `SHA256SUMS` des
  Pakets auf jedem Rechner gleich sind (LV-4).

## 3. Schnittstellen

| Kopf | Inhalt |
|---|---|
| `Tonkern.hpp` | `Tonkern` (`nachklang`, `rechne` → Mono `float`, auf Wunsch innere Größen), `KernTyp` (Tafel, Auskunft, `erzeuge`), `KernAuskunft` (Rechenweg Note/Kette/Clip, Stufe im Namen, Spuren, innere Größen, Vorbereitung teuer, seit 34g `koerperAnDerSchicht`: der Körper liegt an der Schicht, nicht im Kern — CK1 a; seit 34j-7 `anregungDauernd`; seit 34k-7b `stegImAuftrag`: der Kern rechnet den Körper am Steg in seiner Saitenschleife), `Stegkraft` und `rechneAmSteg` (34k-7b: die Kraft je Stegpunkt; die Vorgabe ruft `rechne` und gibt den fertigen Ton als eine Kraft mit Taste −1), `Fabrik` (je Name; `erzeuge` richtet die Werte und baut; die eingebauten Kerne kennt `kerne()` in `InstrumentModels`, BK1 a), `normiere` (Bezug des Ausgangs, IK2-10 a); `bezugsProbe` (mittlere Note des Instruments, Stufe 0, 1 s; seit 34g mit den Werten, KS1 a) und `normiereNachTafel` (34f-3, IK2-10 a); seit Bibliothek 0.11.0 (34k-7e) `KernAuskunft::festeRate` (RU1 a; 0 = jede) und `Tonkern::beginneAmSteg` → `Stegrechnung::weiter` (NK1 a: dieselbe Rechnung am Steg in Stücken; Vorgabe `nullptr`); seit Bibliothek 0.12.0 (34k-8b, ZG2 a) `KernAuskunft::saitensatz`, `KernSaitensatz {leer, mensur, buende, bundlos}` und `KernTyp::saitensatzAus` (der Satz eines Instruments aus seinen Werten, leer = keiner; Auskunft und Funktion nur zusammen, `registriere` prüft es); seit Bibliothek 0.15.0 (34m-8) `KernAuskunft::geblaseneSpielweise` (der Kern liest Fall, Doit, Growl) und `KernTyp::stufenNamen` (die Namen der Stufen einer ganzzahligen Schalter-Spur aus den Werten, etwa `mute`); seit Bibliothek 0.17.0 (34m-10d-1, SA1 a) `Tonauftrag::saat` und `KernTyp::zufallJeVorkommenAus`; seit Bibliothek 0.18.0 (34m-10e, AT3-1 a) `KernLinie {name, von, bis, vorgabe, einheit}` und `KernAuskunft::linien` — die Spuren unter `spuren`, die der Kern linear liest (am Blech *breath* und *lip*); alle übrigen außer Expression, Pitch, Vibrato und Bend sind Schalter; seit Bibliothek 0.19.0 (34m-10f-1) `Flussgesetz` (Luftfluss in l/s je Taste, Anschlagstufe in dB und Faktor der Spuren) und `KernTyp::flussAus` (das Gesetz eines Instruments aus seinen Werten, billig ohne `erzeuge`; leer = das Instrument atmet nicht — die Planung führt damit die Lunge, AZ1 a, LV1 a); seit Bibliothek 0.20.0 (34m-10f-3, FS1-1 a) nimmt das Gesetz dazu den Maßstab der Dynamik des Musters (der Pegel des Tons durch ihn geteilt) und `KernAuskunft::atemLinie` nennt die Linie, die mit der Expression den Faktor bildet (am Blech `breath`); seit Bibliothek 0.21.0 (34m-10f-5, ST1 a) `Streuungsgesetz` (je Taste die Standardabweichung der Intonation in Cent), `KernTyp::streuungAus` (billig ohne `erzeuge`; leer = keine Streuung) und `KernAuskunft::streuLinie` (die Linie, auf die die Planung den festen Versatz je Vorkommen legt; am Blech `lip`) |
| `Tonauftrag.hpp` | `Frames`, `KettenNote {beginn, ende, note, hz, bindung, saite, bund, richtung, gedaempft, getippt, teilton}` (seit 34k-8c `Bindung` Neu / Legato / Slide statt `bool gleitet`, ZG3 b) (Saite und Bund seit 34k-7b, ZK2 a; −1 = ohne Angabe; die Spielweise seit 34k-8b: `Anschlagrichtung` Down / Up, Palm mute, Tapping, Teilton des Flageoletts 1 … `kFlageolettTeiltonMax` — ohne Angabe wie bisher), `Spur` mit `SpurPunkt`, feste Namen `spur::kExpression`/`kPitch`/`kVibrato`/`kBend` (`kBend` seit 34k-8c, Cent), `Tonauftrag {rate, noten, stufe, frames, spuren, steg}` (`steg` seit 34k-7b: `shared_ptr<const Steg>`, `nullptr` = starrer Steg), `spurWert`, `einzelnote`, `pruefeAuftrag` (prüft seit 34k-7b auch Saite, Bund und den Steg, seit 34k-8b Teilton und Richtung, seit 34k-8c die Bindung: unbekannt oder an der ersten Note; seit Bibliothek 0.15.0 `KettenNote::endgeste` (`Endgeste` Keine / Fall / Doit, BW1 a) und `growl` (BW2 a), geprüft in `pruefeAuftrag`; seit Bibliothek 0.22.0 `KettenNote::stufe` (34m-10h-1): die eigene Anschlagstufe der Note, ohne Angabe die des Auftrags) |
| `Handweg.hpp` | seit Bibliothek 0.13.0 (34k-8c, ZG3 b; aus `loop/Instrument.cpp` der App, Rechnung wortgleich): `Handweg` — der Weg der greifenden Hand in Frames, `HandWechsel` (Legato springt, Slide gleitet `msJeHalbton` je Halbton, mit Bünden stufig `kBundHalt` 0,43 nach S-L9 a), Biegung, Spuren Pitch und Vibrato (Rate, Einsatz); `tonBei`, `biegungBei`, `spurBei`, `verhaeltnis`, `halbtoeneBei`, `hoechstes` / `tiefstes`, `fest`; `kGleitMsMin` / `kGleitMsMax` (S-L10 a). Die Saiten-Schicht der App und der Kern `pluckedString` rechnen mit ihm |
| `Steg.hpp` | 34k-7b (GZ5 a, GZ5-1 a, GZ7 a): der Körper am Steg — `Steg::Mode {hz, verlust, winkelGrad}` (gemeinsam für alle Stegpunkte), `Steg::Punkt {taste, form, streuung}` (Formwert je Mode längs ihrer Richtung, φ_rms des statistischen Teils), `Steg::Dichte {vonHz, bisHz, dichte, anstieg}` mit `bei(f)` (für den Dämpfer Re Y = n(f) φ_rms² / 4), `Steg` mit allen Stegpunkten des Körpers und `punktZu(taste)` (genau gesucht, KQ22 a); `pruefeSteg`. Der Kern wählt, welche Punkte ein Ton braucht (gespielte, freie Saiten, Chöre) |
| `Parametertafel.hpp` | `Wert` (Zahl, Ganzzahl, Schalter, Wahl, Kurve, Liste), `Werte` (seit QM1 a mit `quellen` je Wert ohne Kurve — `QuellenJeWert`, `quellenVon`, `setzeQuellen`; nicht im Vergleich und nicht im Abdruck, nur an den Werten eines Instruments, nicht an Einträgen einer Liste; `vorgaben` setzt die der Angaben, `richteWerte` ordnet sie nach der Tafel und füllt fehlende aus der Angabe), `ParameterAngabe` (Gruppe, Art, Darstellung, Einheit, Grenzen, Skala, Wahlen, Felder einer Liste, Vorgabe, Belegkraft, Herkunft, klangbestimmend, gestimmt mit Abhängigkeiten), `Parametertafel` (Kern, Titel, Fassung der Rechnung, Tastenumfang, Gruppen, Werte); `pruefeTafel`, `vorgaben`, `richteWerte`, `eingabenAbdruck`, `veralteteGestimmte`, `ungemessen`, `wertAlsText`, `belegkraftName`; an der Tafel `bezugWert`/`bezugRunden` (der Bezug zählt nicht zum Abdruck gestimmter Werte), an der Angabe `quellen` (34f, WZ1 a); seit 34g `umfangVon`/`umfangBis` und `tastenumfang` (ein Kern, viele Instrumente: der Umfang ist ein Wert des Instruments, KS1 a; seit 34i richten sich die Kurven nur nach dem Umfang der Tafel, KL4-1 a) und gestimmte Werte in der Reihenfolge der Tafel (ein späterer darf an einem früheren hängen, sein Abdruck enthält ihn — KS2 a); seit 0.7.0 (34k-7d, ZK1 a) darf ein gestimmter Wert auch eine Liste sein (leer vorgegeben, leer beim Richten ein Fehler, in ihren Feldern nichts gestimmt) |
| `Ausgleich.hpp` | seit 0.8.0 (Bibliothek 0.10.0, 34k-7d-4): `Matrix` (dicht, zeilenweise), `loese` (Gauss mit Spaltenpivot), `Qr` (Householder), `kleinsteQuadrate`, `nnls` (Lawson & Hanson, Schranke wie scipy; mit `ldpLaenge` für das LDP einer LSI) — wortgleich aus `InstrumentMeasure` umgezogen (dort per `using`), damit der Kern `pluckedString` die Gewichte seines Dämpfers zur Laufzeit anpasst (GZ5-1 a); der Entwurf des Umlauf-Filters Bit für Bit wie vorher |
| `Anschlag.hpp` | `anschlagStufe`, `anschlagFaktor`, `anschlagRest`, `kAnschlagStufeMin` (−40), `kAnschlagSchrittDb` (1) |
| `Kurve.hpp` | `Kurve` über den Tonumfang (Stützpunkte, Abweichungen, Belegkraft, Herkunft), `wertAn` (monoton kubisch; bis 34d Bit für Bit gegen `Tastenkurve` der App geprüft, seither rechnet der Flügel selbst damit), `richteKurve` mit Umfang (seit 34g wird auch der Ersatz einer leeren Kurve gerichtet und trägt seine Quellen mit — Abweichung von IC), `kurveAusPunkten`, `kurveKonstant`, `kurveAlsText`; `quellen`: die Schlüssel des Registers `asset/loop/instrument_quellen.json` (34f-1, WZ1 a; zählen nicht zum Klang) |
| `Modal.hpp` | Moden als komplexe Pole, `ModalBank` mit Impulsinvarianz, `impulsantwort`, `nachklangFrames`, gekoppeltes Paar, `Stossanreger`/`stosse` |
| `Eigenzerlegung.hpp` | `KleineMatrix` bis 32 × 32, `zerlegeKlein` (Hessenberg, QR nach Wilkinson, Nachschärfen, links als Inverse), `kleinsterAbstand`, `entartet`; `zerlegeSymmetrisch` für reelle symmetrische Matrizen beliebiger Größe (Jacobi, aus IC `Balken`, ME2 a — Balken, Membran, ESPRIT) |
| `Fft.hpp` | `Fft` (`vorwaerts`, `rueckwaerts`), `fftUmsetzungen()`, `fft()` (pocketfft `4d865cb`), `direkteDft()` (Prüfumsetzung, O(n²)), `zweierpotenzAb`, `falte` |
| `Pool.hpp` | `parallelJe` (höchstens 11 Threads, Ausnahme beim Rufer), `poolThreads`; seit Bibliothek 0.9.0 (S222) `setzePoolHoechstens` / `poolHoechstens` — eine Grenze für den ganzen Prozess (lange Läufe gegen die Wärme), ohne gesetzte Grenze wie vorher |
| `Pruefsumme.hpp` | `Sha256`, `sha256`, `abdruck` (floats Little-Endian) |
| `Umsetzer.hpp` | seit Bibliothek 0.11.0 (34k-7e, RU1 a): `setzeUm` (verschränkter Ton auf eine andere Rate, Kaiser-Sinc 130 dB, ohne Laufzeit; Durchlass bis min(20 kHz, 0,907 · halbe kleinere Rate), Faktoren je Paar von Raten gemerkt), `umgesetzteFrames` |

### 3.1 Eigenzerlegung (aus der Modul-Doku der App, S153)

Die Moden der Hammer-Saite je Teilton (Stufe 31d-7, P2 a, P6 a): N ≤ 3 Saiten mit je zwei Schwingungsebenen geben eine
allgemein komplexe Matrix bis 6 × 6. A = rechts · diag(λ) · links; für eine Antwort c·e^(At)·b zählt je Mode
(c·v_m)(w_m·b). Verfahren: eine schon diagonale Matrix bleibt Bit für Bit (darauf baut die Zusage, dass eine Saite mit
γ = 0 wie vorher rechnet); sonst Householder auf Hessenberg-Form, QR mit Verschiebung nach Wilkinson (alle zehn Schritte
eine Ausnahmeverschiebung), Eigenvektoren rückwärts eingesetzt, isolierte (Abstand über 10⁻⁸·‖A‖) mit einem Schritt
inverser Iteration nachgeschärft, `links` als Inverse von `rechts` mit Pivotsuche. Neu aus IC: liegt ein Eigenwert
näher, meldet die Zerlegung `entartet` (L11) — die Vektoren des Paars sind dann beliebig.

## 4. Tests

- `tests/unit/UnitTests/test_InstrumentCore.cpp` — `*InstrumentCore*`: Fft gegen die direkte DFT, Eigenzerlegung
  (Entartung, 20 × 20), Anschlagstufe, SHA-256 (FIPS 180-2 B.1/B.2), Pool, Kurve (Grenzen, Ersatz),
  Modal gegen die geschlossene Impulsantwort, Tonauftrag, Parametertafel (Prüfung, Richten, gestimmte Werte,
  ungemessen), Fabrik und `normiere` an einem Prüfkern; seit 34k-7b Saite und Bund in der Note, der Körper am Steg
  (`pruefeSteg`, `punktZu`, Dichte im Band), Kraft je Stegpunkt (Vorgabe Bit für Bit wie `rechne`, ein Prüfkern mit Steg).
- `test_LoopFft.cpp` (jede Umsetzung aus `fftUmsetzungen()`), `test_LoopKleinEigen.cpp` (gegen Eigen).
- Wächter der Bits: `*Loop Werte*`, `*Klangfassung*`, Flügel-Bezug in `test_LoopHammerTon`.

## 5. Changelog

| Version | Datum | Änderung |
|---|---|---|
| 0.21.0 | 2026-12-20 | Session 296 (Bibliothek 0.24.0). 34m-10h-4 (XB2 a): `ParameterAngabe::einstellbar` (der Creator zeigt einen Regler von `von` bis `bis` auf `skala`), `KernTyp::ohneWirkung` (warum ein solcher Wert an diesem Instrument nichts bewirkt). |
| 0.20.0 | 2026-12-20 | Session 295 (Bibliothek 0.23.0). 34m-10h-2 (BH1 a): `Bindung::Weich` — gebunden mit weichem Stoß der Zunge (*Soft tongue*), geprüft in `pruefeAuftrag`; Kerne ohne Blech lesen sie wie `Legato`. |
| 0.19.0 | 2026-12-20 | Session 295 (Bibliothek 0.22.0). 34m-10h-1: `KettenNote::stufe` (`std::optional<int>`, dB; ohne Angabe die Stufe des Auftrags), geprüft in `pruefeAuftrag`. Es liest sie der Kern `lipReed`; ohne Angabe wie bisher. |
| 0.18.0 | 2026-12-17 | Session 282 (Bibliothek 0.21.0). 34m-10f-5 (ST1 a, ST1-1 a): `Streuungsgesetz`, `KernTyp::streuungAus`, `KernAuskunft::streuLinie`; ohne Funktion oder Linie wie bisher. |
| 0.17.0 | 2026-12-17 | Session 281 (Bibliothek 0.20.0). 34m-10f-3: `Flussgesetz` mit dem Maßstab der Dynamik (FS1-1 a), `KernAuskunft::atemLinie`. |
| 0.16.0 | 2026-12-17 | Session 281 (Bibliothek 0.19.0). 34m-10f-1: `Flussgesetz`, `KernTyp::flussAus` (freiwillig; ohne Funktion oder leer: keine Lunge). |
| 0.15.0 | 2026-12-17 | Session 280 (Bibliothek 0.18.0). 34m-10e (AT3-1 a): `KernLinie`, `KernAuskunft::linien`; ohne Linien wie bisher. Nachgetragen Bibliothek 0.17.0 (S279, 34m-10d-1, SA1 a): `Tonauftrag::saat` (0 = ohne Zufall) und `KernTyp::zufallJeVorkommenAus`. |
| 0.14.0 | 2026-12-14 | Session 273 (Bibliothek 0.16.0). 34m-9 (NT1 a): `SpielbareTaste`, `KernTyp::spielbareTastenAus` (freiwillig; leer = jede Taste des Umfangs), `spielbareTasten`, `mittlereSpielbareTaste`, `bezugsProbe(typ, werte)`; `normiereNachTafel` normiert an der mittleren spielbaren Taste (bei lueckenlosem Umfang dieselbe Note wie vorher). |
| 0.13.0 | 2026-12-14 | Session 271 (Bibliothek 0.15.0, nachgetragen S272). 34m-8 (BW1 a, BW2 a, Skizze des Editors): `Endgeste`, `KettenNote::endgeste` und `growl` (geprüft in `pruefeAuftrag`), `KernAuskunft::geblaseneSpielweise`, `KernTyp::stufenNamen`. Ohne Angabe wie bisher. Die Bibliotheksfassungen 0.13.0 und 0.14.0 (S233–S236) stehen unter 0.11.0 und 0.12.0. |
| 0.12.0 | 2026-12-04 | Session 236 (Bibliothek 0.14.0). 34k-8d-4: `Handweg::bundlos()` (gleitet ein Slide glatt; der Kern rechnet dann die Schnelle beim Gleiten). Sonst unverändert. |
| 0.11.0 | 2026-12-03 | Session 233 (Bibliothek 0.13.0). 34k-8c (ZG3 b): neu `Handweg.hpp` (der Weg der Hand aus der App, Bit für Bit), `Bindung` statt `KettenNote::gleitet` (kein Kern las es), `spur::kBend`; `pruefeAuftrag` prüft die Bindung. |
| 0.10.0 | 2026-12-03 | Session 233 (Bibliothek 0.12.0). 34k-8b (GZ1-1 a, ZG2 a): `KettenNote` mit `richtung`, `gedaempft`, `getippt`, `teilton` (`Anschlagrichtung`, `kFlageolettTeiltonMax`); `KernAuskunft::saitensatz`, `KernSaitensatz`, `KernTyp::saitensatzAus`; `pruefeAuftrag` und `Fabrik::registriere` prüfen das Neue. Ohne Angabe wie bisher — kein Kern außer `pluckedString` meldet einen Saitensatz, keiner liest die Spielweise vor 34k-8c. |
| 0.9.0 | 2026-12-01 | Session 229 (Bibliothek 0.11.0). 34k-7e: `KernAuskunft::festeRate` (RU1 a), `Stegrechnung` und `Tonkern::beginneAmSteg` (NK1 a), neu `Umsetzer.hpp`. Andere Kerne unverändert. |
| 0.8.0 | 2026-11-27 | Session 224 (Bibliothek 0.10.0). 34k-7d-4 (a): `Ausgleich.hpp` — `Matrix`, `loese`, `Qr`, `kleinsteQuadrate`, `nnls` aus `InstrumentMeasure` (`LevenbergMarquardt`, anonym im Entwurf des Umlauf-Filters) wortgleich hierher; der Kern `pluckedString` passt damit seinen Dämpfer an. Beleg Bit für Bit: der Schreiber der Tafel entwarf Cembalo T60, T84, Harfe T60 und Laute Chor 1 neu, `werte/zupf_umlauf.json` blieb unverändert. Nachgetragen: Bibliothek 0.9.0 (S222) brachte `setzePoolHoechstens` / `poolHoechstens`. |
| 0.7.0 | 2026-11-26 | Session 222 (Bibliothek 0.8.0). 34k-7d-2 (ZK1 a): ein gestimmter Wert darf eine Liste sein — die Tafel des Umlauf-Filters (`pruefeTafel`: gestimmt nur Kurve oder Liste, nichts Gestimmtes in den Feldern einer Liste; `richteWerte`: eine leere gestimmte Liste ist ein Fehler); Abdruck und Wächter wie bei Kurven. Neuer Fall „InstrumentCore 34k-7d gestimmte Liste (ZK1 a)“. Kein Kern trägt bisher eine gestimmte Liste — alle Kerne Bit für Bit wie vorher. |
| 0.6.0 | 2026-11-24 | Session 220 (Bibliothek 0.7.0). 34k-7b (GZ5 a, GZ7 a, ZK2 a): `Steg.hpp` (der Körper am Steg: Moden mit Richtung, Stegpunkte mit Formwert und Streuung, Dichte des statistischen Teils), `Tonauftrag::steg`, `KettenNote::saite` / `bund`, `KernAuskunft::stegImAuftrag`, `Stegkraft` und `Tonkern::rechneAmSteg` (Vorgabe ruft `rechne`). Kein Kern liest das Neue — alle bisherigen Kerne Bit für Bit wie vorher (Journal J79). |
| 0.5.0 | 2026-11-12 | Session 191 (Bibliothek 0.6.0). 34j-7 (ZV3 a, SK4 a): `KernAuskunft::anregungDauernd` — ein Kern, der dauernd anregt (Wind), bekommt die Expression als Stärke der Anregung über die Zeit; die App legt sie dann nicht als Pegel hinter den Ton (Journal J71). Alle bisherigen Kerne melden `false`, Bit für Bit wie vorher. |
| 0.4.0 | 2026-11-09 | Session 181 (Bibliothek 0.5.0). KL4-1 a: `richteWerte` richtet die Kurven nur auf den Umfang der Tafel — der Umfang des Instruments verschiebt keine Stützpunkte mehr (er begrenzt Spiel, Bezugsprobe und Ansicht); vorher änderte ein kleinerer Umfang den Klang der Tasten darin (am CP-70 der Ton an Taste 60 um −36 dB). Die Abdrücke von `bar`, `membrane` und Flügel bleiben Bit für Bit (Journal J55). |
| 0.3.0 | 2026-11-08 | Session 180 (Bibliothek 0.4.0). QM1 a: Quellen am Wert für alle Werte ohne Kurve (`Werte::quellen`, `QuellenJeWert`), `vorgaben` und `richteWerte` mit Quellen, der Vergleich ohne sie (Journal J50). |
| 0.2.0 | 2026-11-08 | Session 178 (Bibliothek 0.3.0). 34g: der Umfang je Instrument (KS1 a: `umfangVon`/`umfangBis`, `tastenumfang`, `bezugsProbe(tafel, werte)`), gestimmte Werte in Reihenfolge (KS2 a), `KernAuskunft::koerperAnDerSchicht` (CK1 a), `richteKurve` richtet den Ersatz und trägt seine Quellen mit (Journal J33, J34, J40). |
| 0.1.3 | 2026-11-08 | Session 177. 34f (WZ1 a, IK2-10 a): `quellen` an Kurve und Angabe, der Bezug in der Tafel, `bezugsProbe`, `normiereNachTafel` (Journal J28, J30). |
| 0.1.2 | 2026-11-08 | Session 177. 34e-3 (ME2 a): `zerlegeSymmetrisch` aus IC `gemeinsam/Balken` (Journal J23). |
| 0.1.1 | 2026-11-07 | Session 176. Nach 34d: `kerne()` in `InstrumentModels` (BK1 a); MSVC-Schalter ohne `/fp:contract-` (J0); der Test gegen `Tastenkurve` entfällt (der Typ ist weg, die Gleichheit belegt der Flügel-Bezug). |
| 0.1.0 | 2026-11-07 | Session 175. Angelegt (34c, KN1 a, KN2 a); §3.1 aus `include/loop/Eigenzerlegung.md` der App (0.1.0, S153). |
