# LumiViz — Instrumente aus InstrumentsCalculation (Konzept)

> **Version:** 0.281.0  
> **Datum:** 2027-01-02 (Session 331)  
> **IC aufgelöst (S182, LP2 b):** LumiViz ist die einzige Quelle für Rechenkerne und Vorgaben; IC wird nicht mehr
> gebaut oder geändert. Die Doku von IC liegt unter `../modellierung/<klasse>/ic/` und `../modellierung/anbindung-ic/ic/`,
> der Code als Vorlage unter `harvest/instruments-calculation/rechnung/` (Plan
> [../modellierung/anbindung-ic/Aufloesung_IC_Plan.md](../modellierung/anbindung-ic/Aufloesung_IC_Plan.md)). Wo dieses
> Konzept von IC als Werkstatt, von Paketen für IC oder von einer Cloud-Sitzung spricht, ist das Geschichte.
> **LP2 b erledigt (S183):** die Vorgaben von Wurlitzer, Kalimba und Clavinet je Taste hergeleitet (WU1 a, WU2 a, KA1 a,
> CL1 a, CL2 a; Herleitung [2026-11-09_S183_vorgaben_je_taste.md](../modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md),
> Journal J60–J64) — erster Fall der Regel, dass die IC-Abdrücke Beleg der Übernahme sind, kein Maßstab: Kern `bar` mit
> Zupfkraft und den Abnahmen `slot`/`bridge`, Kern `struckString` mit Durchmesser je Taste, beide Rechenfassung 2.
> **Typ:** Konzept — Planung der Anbindung der Rechenkerne aus `InstrumentsCalculation` (IC) an LumiViz;
> Zielbild Z1 bis Z4 und M1 entschieden (Patrik S172), **IK2-0 bis IK2-13 entschieden, IK2-2-1 a, CC1 a, TP1 a**
> (S173); **Teilplan Stufe 34 (34a–34m, 34m vor 34l) in §6**; 34b erledigt (S174, CMakeCraft v0.14.0, §5a), 34a gebilligt (§6a, CK1 a, CK2 a); 34c erledigt (S175, `InstrumentCore`, KN1 a, KN2 a); 34d erledigt (S176, `InstrumentModels`, FU1 a–FU3 a, BK1 a); 34e erledigt (S177, `InstrumentMeasure`, `AudioCore`, ME1 a–ME4 a); 34f erledigt (S177, Register, Wächter, `InstrumentTuneTool`, WZ1 a, WZ2 a); 34g erledigt (S178, Kern `bar`, neun Stabspiele, KS1 a–KS4 a); 34h erledigt (S179, TM1 a–TM4 a; S180 QM1 a, `.lvinst` Fassung 23); 34i erledigt (S181, KL1 a–KL4 a, KL4-1 a, KL3-1 a, TT1 a; `.lvinst` Fassung 24, Kern `struckString`); 34j erledigt (S189–S192, ZV1 a–ZV14 a; Kern `freeReed`, Akkordeon, Harmonium, Melodica, Mundharmonika); **Teilplan 34k (34k-1 bis 34k-11) in §6** (S193, GZ1 a–GZ4 a, GZ1-1 a); 34k erledigt (S193–S244, 34k-1 bis 34k-11; Kern `pluckedString`, Cembalo, Harfe, Gitarre, Laute, Oud); 34m erledigt (S245–S298; Kern `lipReed`, Posaune, Trompete, Alphorn); **34l erledigt (S299, VS1 a) — Stufe 34 abgeschlossen**
> **Status:** Entwurf
> **Zielgruppe:** App-Entwickler
> **Bezug:** [Spielweisen_Konzept.md](Spielweisen_Konzept.md) (IK1, UF12 a, UF13 a, SP1 a, RF1 a) ·
> [VST3_Konzept.md](VST3_Konzept.md) (Entwurf S123, nichts entschieden) · IC `BERICHT_BAU.md`, `STAND.md`,
> `SCHNITTSTELLE.md`, `UEBERNAHME_LUMIVIZ.md`, Prüfung `pruefungen/LV-2026-10-30-erster-baudurchgang.md` (seit S182
> unter [../modellierung/anbindung-ic/ic/](../modellierung/anbindung-ic/ic/))
> (IC-A1 bis A18) · Plan der Sitzung `.claude/handover/plan_S172_anbindung_ic.md` (lokal) ·
> Berichte unter [../modellierung/anbindung-ic/](../modellierung/anbindung-ic/)
> **Sprache:** Deutsch

---

## 1. Ziel

Die Rechenkerne der elf Instrumentklassen aus `InstrumentsCalculation` (`rechnung/`, reines C++20 ohne Qt) werden
über **eine** Schnittstelle an LumiViz angebunden, so dass ihre Instrumente im Loop wie die heutigen spielbar sind
(Creator, Palette, Tonspeicher, Freeze, Pegel, Körper). Dieses Dokument hält das Zielbild, die Entscheide und den
Teilplan; die Herleitungen liegen unter `docs/modellierung/anbindung-ic/`.

## 2. Voraussetzungen (Patrik, Ende S171)

- **Keine Legacy-Rücksicht:** LumiViz ist unveröffentlicht. Eine Option wird nicht schlechter, weil sie
  Dateifassungen, die Ton-Funktion, den Tonspeicher je Ton, `.lvinst`-Felder oder mitgelieferte Instrumente bricht.
  Alte Fassungen weiter lesen oder `_old`-Kopien nur auf ausdrücklichen Wunsch.
- **Bestand weiterverwenden:** was es in LumiViz oder IC gibt (Rechenkerne, Eigenlöser, FFT, Messkette, Tonspeicher,
  Freeze, Klangerzeuger, Bausteine), bleibt, solange ein Neubau keine **deutliche** Verbesserung bringt; je Option
  steht je Baustein, was übernommen, angepasst oder neu gebaut wird, und für jedes „neu“ die Verbesserung als Zahl
  oder Grund.

## 3. Zielbild (Patrik S172, „alles nach Vorgabe“ — je Frage Option a)

✅ **Z1 — Reihenfolge:** Zuerst **Klasse 4** (Platte und Stab) und **Klasse 5** (Membran) als erste echte IC-Kerne
über die neue Schnittstelle; als zweites **Klasse 1** (Upright, Honky-tonk, CP-70, Clavinet) mit den IC-Vorgaben am
LumiViz-Kern der Hammer-Saite (der Port in IC zieht nicht als zweiter Kern ein, IC-A12); danach **Klasse 10**
(Zunge) und **Klasse 2** (gezupfte Saite, je Note). Ketten (Klassen 3, 7, 8, 9) und Clip-Rechnung (11, Mitschwingen
in 1 und 2) später als eigene Teilschritte. Grund: die Schnittstelle wird sofort an fremdem Code geprüft; die
Klassen 4 und 5 haben Prüfsteine und Rechenzeiten von 0,2 bis 3,6 % (IC `BERICHT_BAU.md` §2); der Upright hängt am
Flügel-Kern, dessen Klang noch nicht abgenommen ist (Hörtest PV1 4 / 30). Kippt: will Patrik zuerst ein besseres
Klavier hören, Klasse 1 vor; sollen die Drum-Kits unberührt bleiben, Klasse 4 vor 5 und die Kits später.

✅ **Z2 — Ungemessen ausliefern:** **Ja, nach SP1 a** — Vorgaben aus Quellen; vorher die Hörproben der betroffenen
Klassen bei Patrik im HörTest (Stufe S2 ist gebaut, Listen unter IC `hoertest/listen/`); Kennzeichnung
**„ungemessen“** im Creator und in der Palette; die Messung (IC-A5, Plan A bis D) als spätere Stufe. Grund: dieselbe
Reihenfolge wie beim Flügel (`grand_piano` seit S146, Feinabstimmung läuft); die Feinabstimmung aller Klassen läge
sonst vor jedem Instrument. Kippt: fällt eine Klasse in den Hörproben klar durch, bleibt sie bis zur Messung draußen.

✅ **Z3 — IC bleibt Werkstatt:** Beide Repos bleiben bestehen und bauen für sich; IC bleibt die Werkstatt für
Recherche, Messpläne, Setzen, Hörproben und Cloud-Sitzungen. Wo die Rechenkerne liegen und in welche Richtung die
Abhängigkeit zeigt, entscheidet **IK2-1** mit Zahlen. Kippt: keine weiteren Cloud-Sitzungen gewollt — dann alles
lokal in LumiViz, das IC-Repo nur noch Beleg.

✅ **Z4 — Plugins in beide Richtungen als spätere Ziele:** eigene Instrumente als Plugin nach außen (Hülle um die
eigenen Bibliotheken) **und** fremde Plugins in LumiViz (Host) sind Ziele, je als eigene spätere Stufe. Jetzt wird
die Schnittstelle der Rechenkerne so geschnitten, dass eine Plugin-Hülle sie ohne Umbau nutzt; die Recherche
(`modellierung/anbindung-ic/2026-11-02_S172_recherche_plugins_clap_vst3.md`) belegt, was das heißt. Kein Host und
keine Hülle in der ersten Stufe der Anbindung. Kippt: will Patrik fremde Plugins nie, nur die Hülle.

## 4. Ausgangslage (gelesen 2026-11-02)

- **IC** (`…\cmake\InstrumentsCalculation`, `master` `bb7e6d6`; der Stand von IC Session 5 vom 31.10. ist im
  Arbeitsbaum, nicht committet): `rechnung/` mit `ic_gemeinsam` → `ic_klassen` → `ic_messung`, elf Klassenordner,
  Werkzeuge, 114 Testfälle grün unter gcc, clang (Linux) und MSVC (lokal); nichts gemessen, nichts gehört.
  **IC-A8 bis A12 offen** (Abdrücke für 21 Instrumente, MSVC-Abweichung 29 von 42, Rechenzeit nur relativ aus der
  Cloud, GLOB und Gleitkomma-Schalter in `CMakeLists.txt`, Dubletten zu LumiViz); erledigt IC-A2 bis A4.
- **LumiViz:** IK1 (S151) — der Flügel wird hier fertig, neuer Rechencode ohne Qt und `windows.h`, nur gegen `Fft`
  und `EigenSolver`; Stufe 31 ruht (31d-8 ff., 31e bis 31h offen, 31g Creator/Editor nach UF12 a); Stufe 32 ist das
  Upright. Heutige Instrumente, die die Einteilung A ersetzen oder ergänzen würde: `piano`, `marimba`, `vibraphone`,
  `bell`, `clavinet`, die Drum-Kits. `VST3_Konzept.md` (S123): Lizenz des VST3-SDK (MIT seit 3.8, Pressemitteilung
  29.10.2025 gelesen), Ablauf, Wege B1/B2, Stufen P1 bis P6 — nichts entschieden.
- **Hörtest** (Sync `sync_hoertest`, Leitung HT): HT hat Stufe S2 gebaut und die elf IC-Listen geprüft (gültig; zwei
  Befunde an IC); LV im Leerlauf, LV-2 und LV-3 offen.
- **IC T2 a** (Patrik, IC Session 3, 2026-10-29) legt den Rechenweg fest: „das Modell rechnet über die Spanne, in der
  der physikalische Zustand lebt, und speichert das Ergebnis vorab mit der Spur im Namen“ — **Note**, **Kette** (ein
  Ton), **Passage-Spur** (Motor, Balg), **Clip** (Tonradorgel, Mitschwingen; Rotary-Zustand über Clips im Kanal).
  LumiViz hat Note und Spur im Namen (SK12 a, Ketten `:p1`/`:p2`); der Clip-Weg ist neu.
- **Architektur** (`modellierung/anbindung-ic/2026-11-02_S172_architektur_rechnung_loop.md`, tragende Befunde in S172
  nachgelesen): zwei Flügel-Kerne ohne Bitgleich-Beleg; `HammerString.hpp` zieht Qt in den Kopf des Kerns; der
  Rechenkern hat in LumiViz keine eigene Bibliothek (App-Core, alle Bibliotheken in `Solution.json` INTERFACE); 16
  Ton-Funktionen in 12 `Spiel`-Typen mit je eigener Stärke, Zeit, Tonhöhe und Vorbereitung; zwei pocketfft-Fassungen,
  Gleitkomma-Schalter nur in IC. Dubletten 6.281 Zeilen in IC gegen 6.416 in LumiViz; ohne Dubletten bleiben in
  `rechnung/` 15.638 Zeilen ohne Tests.
- **Plugins** (`…_recherche_plugins_clap_vst3.md`): VST3-SDK 3.8.1 und CLAP 1.2.10 unter MIT; Marke „VST“ mit Pflichten
  (Logo, Zuschreibung), ein neutrales „Plug-in“ nicht; kein Format verspricht gleiche Ausgabe bei gleicher Eingabe
  (REAPER warnt ausdrücklich); kein Vertrag für vorab gerechnete Töne je Note; Host-Bausteine ohne JUCE vorhanden
  (VST3-Hosting-Klassen, `clap-helpers`, `clap-wrapper`).
- **Messung** (`…_messung_clang_windows.md`, M1 a): `rechnung/` unter Windows-clang 20.1.7 gebaut; 125 Fälle, 115 grün,
  alle 29 roten Prüfungen Abdrücke, **bitgleich mit MSVC** (die 13 übrigen bitgleich mit Linux) — die Abweichung hängt
  an der Plattform, nicht am Compiler. Rechenzeit (drei Läufe allein, Taktprobe ruhig): Klasse 4 höchstens 2,21 %
  (Vibraphon), 5 2,40 % (Tom), 1 ohne Deluxe 2,09 % (CP-70), 10 1,40 %, 2 0,20 %; Flügel-Port 3,38 %; Deluxe Cimbalom
  5,34 %, Crash 5,7 × vorab.
- **Zahlen der Loops** (56 mitgelieferte): 229 Instrument-Muster, 249 Instrument-Clips, 6836 Noten, 2605 verschiedene
  Töne (ein Ton 2,6-mal wiederverwendet); nur in sieben Loops liegt ein Muster in zwei Clips.

## 5. Entscheide (IK2-0 bis IK2-13)

*Reihenfolge: IK2-0 (Grundsatz: Form der Schnittstelle), dann IK2-1 bis IK2-13 einzeln. Die Fragen stehen im Plan der
Sitzung (`.claude/handover/plan_S172_anbindung_ic.md` §3); hier kommen die Entscheide mit Wortlaut, Grund, Verworfenem
und Kipppunkt hinein.*

✅ **M1 a** (Patrik S172): Die Messungen aus Plan §2.4 laufen in der LumiViz-Sitzung, nur lesend und bauend (Bauordner
`rechnung/out-clang`, ignoriert), nichts im IC-Repo geändert außer einer Prüfdatei unter `pruefungen/` nach dem Vorbild
S166. Ergebnis in §4.

✅ **IK2-0 a** (Patrik S173, „a nach Empfehlung“): **drei Schichten** — (1) Qt-freie Kern-Bibliothek (STATIC unter
`projects/libs/`, nur gegen `Fft` und `EigenSolver`) mit **einer** Ton-Schnittstelle (Auftrag mit Notenfolge Note/Kette/
Clip, Stärke, Haltezeit, Spuren als Kurven, Rate → Mono-Puffer) und einer Auskunft je Kern, je Klasse ein Adapter auf
`rechne<X>Audio`; (2) LumiViz nutzt sie direkt im Prozess, vorab (Tonspeicher mit Tonnamen, Clip-Kerne über den
Clip-Abdruck aus Freeze; Stereo, Körper, Pegel aus LumiViz); (3) Plugin-Hüllen und Host als spätere eigene Stufen, nicht
in Stufe 34. Der Flügel-Kern bekommt getrennte Köpfe (Daten ohne Qt, Datei mit Qt). Verworfen: b (je Klasse ein
Sonderweg, `Layer` und if-Kette wachsen, Hülle müsste 16 Funktionen spiegeln), c (fremde Plugins nicht bestimmt, ohne
Vorab-Rechnung und Tonspeicher, Becken live unmöglich). Nachgeprüft S173: CMakeCraft v0.13.1 baut STATIC mit Quellen
(`LibraryCreate.cmake` Z. 138–170, STATIC ist Vorgabe, `Solution.cmake:240`) — in LumiViz der erste Einsatz, alle
Bibliotheken bisher INTERFACE. Kippt auf b, wenn dieser erste Einsatz scheitert und die Lücke in CMakeCraft nicht
geschlossen wird; Richtung c, wenn fremde Plugins vor den IC-Instrumenten gewünscht sind (Host als Stufe vor 34).

✅ **IK2-1 c** (Patrik S173, gegen die Empfehlung a): **Die Kern-Bibliothek liegt in LumiViz unter `projects/libs/`**,
angelegt mit der Struktur, die CMakeCraft dafür hat. Patrik: „sie können separat erstellt werden und bei Bedarf auch
separat zur Verfügung gestellt werden. gleiche thirdware braucht es dann nur in einem Repo … das sollte Standardvorgehen
sein.“ Folgen: jedes External der Kerne (pocketfft, doctest, Eigen für Werkzeuge) liegt nur in LumiViz; IC bezieht die
Bibliothek von dort — separat gebaut, bei Bedarf als Paket (CMakeCraft `package_<name>`, Archiv mit SHA-256,
`cmake/project/PackageBuild.cmake`; Gegenstück der Archiv-Handler der Externals). Wie die Cloud-Sitzung sie bekommt
(Paket im IC-Repo, Abruf, oder Kern-Arbeit lokal in LumiViz), klärt der Teilplan. Verworfen: a (eigenes Repo; Patrik:
die Struktur in `projects/libs/` trägt das schon), b (Kern im Werkstatt-Repo), d (Kopie, zwei Fassungen). Gilt als
Standard für künftige Bibliotheken (Memory „Bibliotheken unter projects/libs“).

✅ **IK2-2 a** (Patrik S173): **je Baustein die reichere Fassung als die eine Quelle, angelegt in LumiViz, an IC als
Paket.** Zwei Bibliotheken unter `projects/libs/`: **Kern** (rechnet, hängt nur an Fft und Eigenzerlegung) und
**Messung** (Messkette, Setzen; hängt am Kern) — Richtung App → Messung → Kern. Je Baustein: Flügel-Kern = LumiViz mit
den IC-Feldern (Moderator, `tempoFactor`, Bass sustain, Soft, Upright/Honky-tonk/CP-70) bei neutralen Vorgaben, der
IC-Port fällt weg; Eigenzerlegung = IC (Grenze 32 — LumiViz schneidet heute bei n > 16 still ab, `EigenDecomposition.cpp:266`;
`entartet`); Fft = LumiViz-Schnittstelle mit `DirectDft` aus IC als Prüfumsetzung — **pocketfft korrigiert durch IK2-2-1 a**
(die IC-Fassung, neuer und belegt; hier stand irrtümlich die LumiViz-Fassung `c90e55b`); `Curve` = IC-Modul (Belegkraft, Herkunft), Qt-JSON in die Dateischicht;
Messkette = LumiViz-Stand (LM je Block) plus IC-`Bausteine` in „Messung“; Setzen = IC-`fitting` mit LM je Block, die
Flügel-Suche liefert ihre Modell-Funktion; Lautheit und WAV = LumiViz (`audio/Lautheit` gegen EBU Tech 3341),
`parallelPer` und SHA-256 aus IC in den Kern; `Modal` aus IC in den Kern, HammerTon bleibt wortgleich; `ChainNote`,
`normalize`, `stufeAus`/`velocityLevel` je einmal; IC-`Json` und IC-`Body` (Luftraum) bleiben in IC. Die IC-Kerne geben
ihre Messgrößen an die Messschicht ab statt Messcode einzubinden (Form in IK2-3). **Bitgleich:** alles, was LumiViz heute
rechnet — Wächter `Loop Values`, `Klangfassung`, `hammer_bezug_<compiler>.txt` (neu mit Prüfsumme; seit 34d
`hammer_bezug_windows.txt` nach IK2-5 a).
**Übernahme-Journal (Patrik S173):** „etwas kann ja eine reichere Fassung haben, aber falsch sein“ — jede Übernahme steht
in `docs/modellierung/anbindung-ic/Uebernahme_Journal.md`: je Baustein Quelle (Repo, Commit, Datei), Ziel, was
übernommen und was verworfen wurde, warum, Ergebnis der Wächter vorher/nachher. So lässt sich eine falsche Übernahme
finden und an der Quelle in Git nachlesen; die Reproduzierbarkeit bleibt über die Commits beider Repos. **Nichts geht
verloren (Patrik S173: „auch Fehlschläge sind Erkenntnisse — sogar wertvolle“):** was wegfällt (etwa der IC-Port des
Flügels als Code), steht im Journal mit dem, was er gezeigt hat, und mit Commit und Datei, an denen es nachzulesen ist;
verworfene Übernahmen, gescheiterte Wächter und ihre Ursache ebenso. Die Kenntnis je Klasse — Vorgaben mit Herkunft und
Belegkraft (IK2-4 a), Rechenzeiten, Prüfsteine, Befunde — bleibt beim Kern und unter `docs/modellierung/<klasse>/`.
Kippt: liefern die IC-Flügelfelder mit neutralen Vorgaben nicht bitgleich, kommen sie als eigener Teilschritt mit neuer
Klangfassung; läuft die Flügel-Suche (Plan A–D) wieder, zieht die Messkette erst nach dem Lauf um (Befund 9).
Verworfen: b (IC-Bestand verloren), c (Flügel-Port ohne Bitgleich-Beleg, älterer LM, ungeprüfte Lautheit), d (Kern trüge
die Messkette).

✅ **IK2-3 a** (Patrik S173): **abstrakte Klasse `ToneCore`** in der Kern-Bibliothek; die Schicht hält
`std::shared_ptr<const ToneCore>`, je Klasse ein Adapter (hält ihr `Spiel`, ruft `rechne<X>Audio`), Fabrik je Name.
**Auftrag:** Rate einmal; **Zeit überall in Frames** (`std::int64_t`, auch Kurvenpunkte); **Notenfolge**
`{beginn, ende, note, hz, gleitet}` (eine Note, Kette oder Clip-Noten; `hz` von außen, Stimmung bleibt in der App,
`toneHz`); **Stärke** als Anschlagstufe in dB (`int` ≤ 0, wie `:a<stufe>`) plus Expression als Kurve 0…1 — die
Übersetzung in `strength` 0…1 steht im Adapter und im Übernahme-Journal; **Spuren** als benannte Kurven
`{name, points(frame, wert)}`, fest `expression`, `pitch` (Cent), `vibrato` (Cent), weitere nennt der Kern (`motor`,
`balg`, `register`, `rotary`). **Ausgabe** Mono `float`; innere Größen (Kontaktkraft, Moden) auf Wunsch als Daten, alles
Messen am Ausgang in „Messung“. **`vorbereite(Spiel)`** einmal je Instrument, gemerkt unter `instrumentFingerprint` (deckt
`prepare` und `voice`; wann `voice` vorab rechnet: IK2-11). **Auskunft** je Kern: Rechenweg Note/Kette/Clip, Stufe im
Namen, unterstützte Spuren, Nachklang in Frames (heute `hammerTail`, `Instrument.cpp:2927`), Vorbereitung teuer;
ersetzt `InstrumentInfo::hammer`. Einzelnote zuerst in Stufe 34, Kette und Clip als eigene Teilschritte. Flügel
bitgleich: `halten = huelle.ende` ist schon Frames (`Instrument.cpp:2919`), `hz`, `velocity_level` unverändert. Verworfen: b
(`std::variant` — jede Klasse fasst `variant` und jedes `visit` an, die Hülle muss jedes Spiel kennen), c (Sekunden —
Flügel bräuchte Rundung zurück, Kurvenpunkte zwischen Abtastwerten). Kippt auf b nur bei Aufruf je Block in Echtzeit (in
IK2-0 verworfen); auf Sekunden nur bei einem Kern mit eigener innerer Rate.

✅ **IK2-4 a** (Patrik S173): **`.lvinst` Fassung 21** — eine Schicht mit Kern trägt `"core": "<name>"` und
`"coreParams": { … }`. Jeder Kern meldet über die Fabrik eine **Parametertafel** (Name, Einheit, Art — Zahl, Ganzzahl,
Wahl aus Namen, Kurve je Note —, Grenzen, Vorgabe, Herkunft; reine Daten, ohne Qt); die App liest und schreibt die Werte
**allgemein nach der Tafel** in der Qt-Dateischicht, kein Code je Klasse; Kurven je Note in einer Form (`Curve` mit
Punkten, Abweichungen, Belegkraft, Herkunft); alle Werte immer geschrieben. Der Flügel wird der erste Kern auf diesem Weg:
`"core": "hammerString"` mit seinen 23 Werten, `excitation`/`stringModel` fallen für diese Schicht weg; Fassung 20 wird
nicht weiter gelesen, `grand_piano.lvinst` (die einzige mit `hammerString`, von keinem Skript geschrieben) neu.
Wächter: `Loop Values` bleibt, `klangfassung.txt` und Freeze-Abdrücke neu (nur Abdrücke). Creator und Setzen aus der
Tafel: IK2-13 und Teilplan. Verworfen: b (je Klasse Objekt, Lese-/Schreibcode, Erkennung — elfmal, dazu Abbildung für
Setzen und Plugins), c (eigene Datei je Kern — Publish, Datensicherung, Austausch, Abdruck müssten mitziehen). Kippt nur
für Werte, die keine Tafel trägt (gerechnete Tabellen wie der Körper): dieser Teil als eigene Datei, von der Tafel mit
Namen genannt.

✅ **IK2-5 a** (Patrik S173): **E1 a (kein fast-math, keine automatische FMA, feste Reihenfolge) wird Eigenschaft der
Bibliotheken Kern und Messung** — `compile_options` je Bibliothek in `Solution.json`, eine neue Fähigkeit von CMakeCraft
(heute nur für Tests und Executables; `LibraryCollect.cmake`/`LibraryCreate.cmake` ohne Treffer), als Auftrag über den
Sync CC, und sie muss ins Paket (`package_<name>`), damit IC und die Linux-Cloud dieselben Schalter bauen. Kein Behelf in
einer `Source.cmake`; die Bibliotheken entstehen nach dem CC-Release. **Bezüge je Plattform statt je Compiler:**
`hammer_bezug_windows.txt` ersetzt die beiden Dateien (gemessen S173: `hammer_bezug_clang.txt` und `_msvc.txt` gleich bis
auf die Kopfzeile, je 11 Zeilen — wie IC in S172: die Bits hängen an der Plattform); IC benennt seine Abdrücke ebenso um.
Beim Umzug: `*31b-3 ComputeTime*` dreimal, `Loop Values`, `Klangfassung`, Flügel-Bezug unter beiden Compilern, Ergebnis
ins Übernahme-Journal (erwartet gleich: MSVC `/fp:precise` ohne Kontraktion, clang ohne `-mfma` ohne FMA — ungemessen).
Verworfen: b (Regel für die ganze Solution — engt Visuals/UI ein, reist nicht mit dem Paket), c (Vorgaben der Compiler —
Linux-gcc kontrahiert ab Werk, ein `-march` änderte die Bits still). Kippt auf b, wenn CMakeCraft `compile_options` je
Bibliothek ablehnt; eigene Vorlage, wenn E1 a am Flügel die Grenze von 4,6 % (RZ1-1 a) reißt.

✅ **IK2-6 a** (Patrik S173, nach Rückfrage neu gefasst): **eine Grenze für die Bibliothek Kern: 4,6 % der Echtzeit**
am schwersten Ton jeder Klasse, unter Release-clang hier, nach der Taktprobe, dreimal allein, von Hand (Verfahren
RZ1-1 a). Tests melden **zwei Zahlen ohne Urteil**: den absoluten Anteil und das **Verhältnis zum einen Flügel-Kern** auf
derselben Maschine als Kennzahl (macht Cloud-Läufe vergleichbar); je Klasse mit Datum und Maschine im Bericht der Klasse.
Die relative Grenze in IC (Port × 5 / 4,6, `TestHilfe.hpp:99–102`) fällt weg — sie war ein Messtrick ohne festen Bezug,
keine Kenntnis über ein Instrument; die gemessenen Zahlen je Klasse (S172) bleiben. Deluxe (Cimbalom je Clip) und Becken
(10 × vorab) bekommen ihre Grenze mit ihren Klassen, nicht in Stufe 34. Heute höchstens 2,40 % (Tom) in Z1. Verworfen: b
(5 % neben 4,6 % — zwei Zahlen in einer Bibliothek), c (relativ zum Flügel — der Bezug wandert mit dessen Ausbau,
3,73–4,60 %). Kippt: braucht ein Kern der Reihenfolge Z1 mehr als 4,6 %, eigene Vorlage mit seinen Zahlen.

✅ **IK2-7 a** (Patrik S173): **Stufe 34 in dieser Reihenfolge:** (1) **Fundament** — Bibliotheken Kern und Messung (nach
dem CC-Release, CC1 a), `ToneCore` mit Fabrik und Auskunft, `.lvinst` Fassung 21 mit Parametertafel, der Flügel als
erster Kern umgezogen und bitgleich, die Messkette umgezogen, Übernahme-Journal; (2) Klassen 4 und 5 je Note;
(3) Klasse 1 ohne Flügel mit den IC-Vorgaben am einen Kern — **die bisherige Stufe 32 (Upright) geht hier auf**, die
Nummer 32 bleibt frei; (4) Klasse 10; (5) Klasse 2 je Note. **Der Rest von Stufe 31 danach auf der Bibliothek:** 31f als
Erweiterung des einen Flügel-Kerns, 31g zusammen mit IK2-13 (Creator/Editor nach der Parametertafel), 31e (Mitschwingen)
mit dem Clip-Weg, der auch Klasse 2 trägt, 31h als Abschluss; 31d-8 ff. wann Patrik es ansetzt. **Einteilung C** (IC
`BERICHT_BAU.md` §4.1) wird nicht mitgeliefert — Klasse 4 kommt ohne die gestrichene tiefe Lage des Vibraphons —, die
Befunde bleiben in den IC-Berichten, die Stufe der Klasse entscheidet neu; **D** bleibt als Gerüst in IC bis zu seiner
Klasse. Verworfen: b (Stufe 31 zuerst — 31e/31f im App-Core gebaut und umgezogen, 31g als Flügel-Creator vor der Tafel,
Mitschwingen zweimal), c (Fundament, dann 31e–31h — 31e vor dem Clip-Weg). Kippt auf c (mit 31e nach dem Clip-Weg), wenn
Patrik den Flügel vor den neuen Klassen hören will; zieht der Flügel nicht bitgleich um, kommen 4 und 5 trotzdem, der
Flügel-Teil als eigener Teilschritt mit neuer Klangfassung.

✅ **IK2-8 a** (Patrik S173, nach Rückfrage neu gefasst): **Die IC-Instrumente tragen den allgemeinen Namen des echten
Instruments** (Muster `grand_piano`; `upright_piano`, `marimba`, `vibraphone`, `glockenspiel`, `tubular_bells` …, keine
Markennamen; Namen je Instrument im Teilplan). **Die alten bleiben alle bestehen; umbenannt wird nur bei Kollision** — die
heutige Nachbildung, deren Name ein IC-Instrument braucht, heißt `synth_<name>` (Titel „Synth …“): sicher `marimba` →
`synth_marimba` (1 Loop: bells_demo) und `vibraphone` → `synth_vibraphone` (4: dnb, hiphop, lofi, waltz); `piano` und
`bell` bleiben (IC heißt `upright_piano`, `tubular_bells`/`glockenspiel`/`celesta`); `tine_piano`, `thumb_piano` nur, wenn
der Teilplan einen IC-Namen so wählt (vorgesehen: eigene allgemeine Namen). **`clavinet`** ist schon ein Modell
(Waveguide-Saite mit zwei Tonabnehmern — IC `BERICHT_BAU.md` §4.1 nennt es irrtümlich Sample): nach den Hörproben behält
das bessere den Namen, das andere bekommt sein Verfahren als Zusatz (kein `synth_`). Ein Skript zieht die Verweise in den
mitgelieferten Loops nach — sie klingen gleich, `Loop Values` dieselben Zahlen unter neuem Namen; auf Patriks eigenen
Loop-Ordner nur auf Wunsch. Die 14 Kits bleiben, aus Klasse 5 kommt ein neues Kit; kein mitgelieferter Loop wird auf IC
umgestellt, je Klasse ein Beispiel `<name>_demo`; Umstellen bestehender Loops entscheidet Patrik nach dem Hören.
Verworfen: b (gleichnamig ersetzen — bis zu 21 Loops still auf ungemessene Klänge, Synth-Klangfarben verloren), c (IC mit
Zusatz daneben — „Marimba“ bliebe ein Sinus). Kippt: fällt ein IC-Instrument in den Hörproben durch, bleibt es draußen
(Z2 a), die Nachbildung behält ihren Namen.

✅ **IK2-9 — durch Z2 a beantwortet** (S173): ungemessen ausliefern nach SP1 a, Hörproben vorher, Kennzeichnung
„ungemessen“ in Creator und Palette, Messung als spätere Stufe. Folgerung (Claude S173, Einspruch offen): die
Kennzeichnung wird nicht von Hand gesetzt, sondern folgt aus der Herkunft der Werte in der Parametertafel (IK2-4 a) —
ein Instrument ist „ungemessen“, solange ein klangbestimmender Wert keine Herkunft „gemessen“ trägt.

✅ **IK2-10 a** (Patrik S173): **`outputReference` wird ein Wert der Parametertafel** — die Zahl liefert `normalize` für die
Vorgabe, einmal gerechnet, mit Herkunft im Übernahme-Journal; `normalize` bleibt als Werkzeug, das sie neu rechnet, ein
Wächter prüft Zahl gegen Werkzeug. Grund: in Klasse 5 hängen die Rauschanteile am Bezug (`IC rechnung/klassen/
05_membran/Vorgaben.cpp:25–40`, „relativ zum Bezug gesetzt“) — er gehört zum Klang; ohne Rechnen beim ersten Gebrauch.
**Pegel** des Instruments über `instrument_levels.py` (−13,4 LUFS) wie bei allen. **Körper:** Klassen 4 und 5 im Kern
(Partner Resonatorrohr/Tonebar/Kasten, `ToneBar.hpp:61`; Membran und Kessel), der Flügel behält den LumiViz-Boden; Klasse 2
nimmt `bodyImpulseResponse` (LumiViz, Stufe 23), der IC-Luftraum (`gemeinsam/Koerper`, heute ohne Nutzer) wird im
Teilschritt der Klasse 2 dagegen verglichen (Prüfstein, Hörproben) und ersetzt nur bei deutlich besserem Ergebnis
*(für Klasse 2 berichtigt S193, GZ4 a: Steg und Abstrahlung aus einem Körper nach KB1 a, §6 Teilplan 34k; umgesetzt 34k-5 bis 34k-7 — Körper mit Luftraum aus `InstrumentBody`, Steg im Tonauftrag, J79, J81; der Vergleich mit `bodyImpulseResponse` im Bericht der Klasse `../modellierung/gezupfte-saite/README.md`, S244)*.
**Stereo:** Mono durch Pan/Stereo XY der Schicht, mit Boden durch die Faltung. Verworfen: b (`normalize` zur Laufzeit —
63 Vorgaben rechnen je einen Ton, die Zahl steht nirgends), c (ein physikalischer Bezug — ohne hörbare Folge neben LUFS,
Hörorte und Rauschwerte je Klasse neu). Kippt auf c nur als Frage für alle Instrumente (Lautstärke physikalisch statt
LUFS).

✅ **IK2-11 a** (Patrik S173): **gestimmte Werte sind Daten** — Kurven in `coreParams` mit Belegkraft „Rechnung“, Herkunft
(Verfahren, Kriterium) und einem **Abdruck der Eingaben** (Tafel ohne die gestimmten Werte, Fassung der Rechnung des
Kerns). Das Stimmen (`voice`, `stimmeBogen`, die sechs `ic_stimme_*`) zieht als Werkzeug in die Bibliothek Messung; ein
Programm `InstrumentTuneTool` (Muster `InstrumentBodyTool`) schreibt die Werte in die `.lvinst` — von Hand für die
mitgelieferten (Befehl im README des Ordners), für eigene über einen Knopf im Creator (IK2-13). **Wächter:** ein Test
vergleicht den gespeicherten Abdruck mit dem der heutigen Eingaben und meldet veraltete gestimmte Werte, ohne zu rechnen.
Fehlt ein gestimmter Wert, meldet das Laden einen Fehler — kein stiller Ersatz (Befund 11; heute
`#ifdef IC_STAB_STIMMUNG … #else stimmeBogen(s)`, `IC rechnung/klassen/04_platte_stab/Vorgaben.cpp:205–216`).
`Tuning.inc` und `__has_include` fallen weg, die Werte ziehen mit Herkunft ins Journal; Klasse 2 stimmt nicht mehr bei
jedem Bau der Vorgabe (heute `Pluck.cpp:391–403`). In Stufe 34 betrifft es Klasse 10 und Klasse 2 (die Stimmung der
Klasse 4 gilt nur dem gestrichenen Vibraphon, IK2-7 a). Verworfen: b (`Tuning.inc` als Code — zweiter Ort, kein
Wächter, eigene Instrumente nicht stimmbar), c (stimmen in `vorbereite` — Suche am Modell bei jedem ersten Gebrauch,
Dauer ungemessen; Setzen und Creator sähen die Werte nicht). Kippt für eine Klasse auf c, wenn ihr Stimmen gemessen
unter rund 100 ms je Instrument bleibt (Messung im Teilschritt der Klasse 2).

✅ **IK2-2-1 a** (Patrik S173, Korrektur zu IK2-2 a): **pocketfft wird die neuere Fassung aus IC** — in IK2-2 a stand
irrtümlich, sie habe keine Herkunft; tatsächlich belegt in IC `UEBERNAHME_LUMIVIZ.md` §3 (Zweig `cpp`, geladen
2026-10-29, SHA-256 `518a95c5…` mit LF; die Datei liegt in IC mit CRLF, daher `bc0095b2…` im Architektur-Bericht —
nachgerechnet S173), neuer als LumiViz `c90e55b` (2026-06-30). Im Fundament: Commit feststellen (Blob gegen die
LF-Prüfsumme), im README pinnen wie heute, `POCKETFFT_NO_MULTITHREADING`; den Diff der 91 Zeilen lesen und ins Journal;
dann `Loop Values`, `Klangfassung`, Flügel-Bezug. Bleiben die Bits gleich, erledigt; ändern sie sich, eigener Teilschritt
mit neuer Klangfassung und Grund. Verworfen: b (`c90e55b` bleibt — Bitgleichheit ist kein Grund für die ältere Fassung,
wenn die Wächter jede Änderung zeigen). Kippt: lässt sich der Commit nicht eindeutig feststellen, der neueste Commit des
Zweigs `cpp` mit Prüfsumme.

✅ **IK2-12 a** (Patrik S173): **Quellenregister als Daten** in `asset/loop/` (Name im Teilplan) — je Quelle Schlüssel,
Nennung, Lizenz, Pflicht zur Nennung, **ob Werte daraus ausgeliefert werden dürfen**; Anfang ist die Tabelle aus IC
`UEBERNAHME_LUMIVIZ.md` §3 (26 Einträge, darunter CC BY-NC-SA Weinzierl und CC BY-ND TU-Note: „nichts ausliefern“). Die
Herkunft eines Werts in der Parametertafel nennt den Schlüssel. **Wächter:** kein Wert einer mitgelieferten `.lvinst`
aus einer Quelle „nicht ausliefern“; jede Pflichtquelle steht in der `CREDITS.md` des Instrument-Ordners, die ein Skript
aus dem Register schreibt (Muster `make_samples.py` bis zur Marke). **Ignorieren:** die Regeln für `aufnahmen/` und
`daten/` aus IC §2 als Sicherung in die LumiViz-`.gitignore` (nur Begleitdateien; `git check-ignore -v`). **Recherche
bleibt in IC** (Z3 a); LumiViz verweist und behält `docs/modellierung/<kebab>/` für eigene Berichte — nichts umbenannt
oder kopiert. Externals: pocketfft (BSD-3) in den Hinweisen der Anwendung, doctest nur bei Tests. Verworfen: b/c
(`CREDITS.md` von Hand, Recherche nach LumiViz mit kebab- bzw. IC-Namen — ND/NC nur durch Sorgfalt geschützt, zwei Orte
gegen Z3 a). Kippt auf b, wenn IC als Werkstatt aufgegeben wird (Kipppunkt Z3 a).

✅ **IK2-13 a** (Patrik S173): **eine Skizze für alle Kerne zuerst, Bau nach den Klassen.** Der erste Teilschritt des
Fundaments ist eine Skizze von Creator und Editor (Zeichenwerkzeug) für den Flügel und die Kerne der Reihenfolge Z1
zugleich, gebilligt und als Beschreibung ins Konzept (wie UF12 a): Gruppen aus der Tafel, Kurven über die Tastatur mit
Herkunft und Belegkraft (Kipppunkt UF12 a: Fenster *Keyboard curves*), gestimmte Werte mit „veraltet“ und „Neu stimmen“
(IK2-11 a), Marke „ungemessen“ (IK2-9), Ausstattung als Haken, Anspielen je Stufe. Die Parametertafel bekommt danach die
Angaben, die die Skizze braucht (Gruppe, Reihenfolge, Darstellung). Bau der Bedienung als 31g nach den Klassen (IK2-7 a),
ein Creator für alle Kerne; bis dahin zeigt der Creator eine Kern-Schicht mit Namen, Herkunft und „ungemessen“, die
Kern-Werte nur zum Ansehen — Anspielen, Palette, Pegel, „Save as“ wie bei jedem Instrument. Körper-Editor (UF13 b) bleibt
vorgemerkt als eigene spätere Stufe. Verworfen: b (Bedienung je Klasse — Code je Klasse gegen IK2-4 a, Tafel wüchse mit
jeder Klasse), c (eigene Stufe getrennt von 31g — zwei Creator-Formen). Kippt: will Patrik ein IC-Instrument vor 31g
verändern, vorab eine Liste der Tafelwerte (Zahlen editierbar, Kurven ansehen), nach der Skizze gebaut, von 31g ersetzt.

✅ **CC1 a** (Patrik S173): **Der Auftrag an CMakeCraft geht nach IK2-13 und dem Teilplan, in einem Stück** — als
`auftrag/CMakeCraft_Auftrag_v0.14.0.md` im Sync `sync_LumiViz_CMakeCraft` (Spezifikation, Abnahme, Prüffälle), Sync neu
eröffnet mit `session-sync` (LumiViz leitet), die CC-Sitzung startet Patrik. Bis dahin sammelt §5a die Punkte. Verworfen:
b (jetzt mit Teilpunkten — ein zweites Release und ein zweiter Pin-Wechsel, wenn IK2-11/IK2-12 Punkte bringen; Punkt 3
hängt am Teilplan). Kippt auf b, wenn Patrik die CC-Sitzung parallel offen haben will; Nachträge dann in denselben
Auftrag vor dem Release.

*Wortlaut der Vorlage IK2-0 (S172, in S173 erneut gestellt):*

**Ort:** Plan §3 IK2-0; IC `SCHNITTSTELLE.md` (unverbindlich); IC T2 a; `VST3_Konzept.md` §4 (nichts entschieden).

**Heutiger Wortlaut:** Patrik (Ende S171): „macht es Sinn, den ganzen Aufbau zu hinterfragen — Bibliotheken, oder gar
Plugins (VST), die von der Oberfläche her den LumiViz-Stil behalten? Die Schnittstellen sollten so oder so vereinheitlicht
werden.“ Dazu T2 a (§4).

**Problem:** 16 Rechenfunktionen in 12 `Spiel`-Typen, formgleich im Aufruf, verschieden in Stärke (Stufe in dB, Stärke
0…1, Expression als Skalar), Zeit (Frames oder Sekunden), Tonhöhe (Note, Kette, Clip-Noten) und Vorbereitung
(`prepare`, `voice`). `renderTone` kennt nur den Flügel; jede Klasse vergrößerte `Layer`, die if-Kette in
`Instrument.cpp` und `InstrumentInfo`. `HammerString.hpp` zieht Qt in den Kern, der Kern hat keine Bibliothek.

| Zielgröße | a Schichten | b nur Bibliotheken, je Klasse | c Plugins als Schnittstelle |
|---|---|---|---|
| Bestimmtheit (Abdruck, Freeze, `Loop Values`) | ja, vorab im Prozess | ja | eigene Hüllen ja; fremde Plugins nein |
| Rechenwege aus T2 a (Note, Kette, Passage, Clip) | eine Schnittstelle trägt alle vier | je Klasse ein Sonderweg (4 Ketten-, 3 Clip-Kerne, 2 Passage-Spuren) | Ereignisstrom trägt alle, aber live |
| Rechenzeit live | 0 (vorab) | 0 | je Stimme 0,2–4,6 % eines Kerns; Becken 1–7 × Echtzeit, live unmöglich |
| Tonspeicher | Schlüssel bleibt Tonname; Clip-Kerne über den Clip-Abdruck aus Freeze | gleich | entfällt für Plugin-Töne |
| Wiederverwendung (2,6 je Ton) | bleibt | bleibt | entfällt |
| Neu zu bauen | Qt-freie Kern-Bibliothek (STATIC, Erstfall in CMakeCraft), eine Ton-Schnittstelle mit Auskunft je Kern, dünne Adapter je Klasse, Kopf von `HammerString` teilen | Adapter je Klasse in `Instrument.cpp`, 12 Felder mehr an `Layer` | Host (Laden, Parameter, Zustand, Threads, Fenster, Absturzschutz), 11 Hüllen, Ereignisweg im Klangerzeuger |
| Übernommen | alle Kerne, Tonspeicher, Freeze, Tonauftrag, Klangerzeuger | gleich | Kerne; Tonspeicher und Freeze nicht für Plugin-Töne |
| Plugin-Fähigkeit später | Hülle um dieselbe Schnittstelle; Vorab-Rechnung im Plugin belegt möglich | Hülle müsste 16 Funktionen spiegeln | sofort |

- **a (Empfehlung):** Drei Schichten. (1) Eine Qt-freie **Kern-Bibliothek** (reines C++20, STATIC unter
  `projects/libs/`, nur gegen `Fft` und `EigenSolver`) mit **einer** Ton-Schnittstelle: ein Auftrag trägt die Notenfolge
  (eine Note, eine Kette, oder die Noten eines Clips mit Beginn), die Stärke, die Haltezeit, die Spuren als Kurven über
  die Zeit (Expression, Pitch, Vibrato, benannte Passage-Spuren wie Motor, Balg, Register, Rotary), die Rate; heraus
  kommt ein Mono-Puffer; dazu je Kern eine **Auskunft** (Rechenweg Note/Kette/Clip, Stufe im Namen, Nachklang,
  Vorbereitung). Je Klasse ein Adapter auf das heutige `rechne<X>Audio`. (2) **LumiViz nutzt sie direkt** im Prozess,
  vorab: Tonspeicher mit dem Tonnamen als Schlüssel, Clip-Kerne über den Clip-Abdruck aus Freeze, Stereo, Körper und
  Pegel aus LumiViz. (3) **Plugin-Hüllen** um dieselbe Bibliothek und ein **Host** für fremde Plugins als spätere
  eigene Stufen, nicht in Stufe 34. Der Flügel-Kern bekommt getrennte Köpfe (Daten ohne Qt, Datei mit Qt).
- **b:** Nur Bibliotheken, Schnittstelle je Klasse wie heute in IC; je Klasse ein Adapter in `Instrument.cpp` und Felder
  an `Layer`; Ketten- und Clip-Kerne je ein eigener Weg; keine Vorbereitung für Plugins.
- **c:** Plugins sind die Schnittstelle: jeder IC-Kern wird eine CLAP, LumiViz baut jetzt den Host und spielt eigene wie
  fremde Instrumente als Ereignisstrom live, blockweise im Klangerzeuger.

*Warum die Empfehlung:* Den Ausschlag gibt T2 a — die vier Rechenwege sind entschieden, und a ist die eine Form, die sie
trägt, ohne je Klasse etwas zu erfinden; Abdruck, Freeze und `Loop Values` verlangen die Vorab-Rechnung im Prozess, die a
behält. Für b spricht der kleinste Umbau; das wiegt weniger, weil jede Klasse die if-Kette und `Layer` weiter
aufbläht, die Ketten- und Clip-Kerne drei Sonderwege brauchen und eine Plugin-Hülle später 16 Funktionen einzeln spiegeln
müsste. Für c spricht, dass Ereignisstrom und Oberfläche je Plugin sofort da wären; das wiegt weniger, weil c die
Bestimmtheit für fremde Plugins nachweislich nicht hat, Vorab-Rechnung und Tonspeicher verliert, Becken live unmöglich
macht und den größten Bau vor das erste Instrument stellt. Kippt auf b, wenn CMakeCraft eine STATIC-Bibliothek mit
Quellen nicht trägt und die Lücke dort nicht geschlossen wird; kippt in Richtung c, wenn Patrik fremde Plugins vor den
IC-Instrumenten hören will (dann der Host als eigene Stufe vor 34, die Bibliothek bleibt).

## 5a. Aufträge an CMakeCraft (gesammelt nach CC1 a)

1. `compile_options` je Bibliothek in `Solution.json` (IK2-5 a; heute nur Tests und Executables).
2. Die Schalter reisen mit dem Paket `package_<name>` (IK2-5 a), damit IC und die Linux-Cloud dieselben bauen.
3. Das Paket einer Bibliothek lässt sich in einem Projekt **ohne** CMakeCraft einbinden (IC baut mit einfachem CMake;
   etwa `find_package` oder Archiv) — ob CMakeCraft das heute kann, ungeprüft; nach TP1 a liegt das Paket als Fassung
   unter `rechnung/externals/<name>/<version>/` im IC-Repo und wird dort von einfachem CMake eingebunden.
4. Erster Einsatz STATIC mit Quellen in LumiViz (`LibraryCreate.cmake:138–170`) — kein neuer Bau in CMakeCraft, aber
   als Prüffall in die Abnahme.

✅ **Erledigt S174: CMakeCraft v0.14.0** (`8b68d25`), Pin gewechselt, voller Lauf 1753 / 1753 unter beiden Compilern.
Gebaut nach Auftrag und Nachtrag CC (Entscheide P1 a–P3 a in der CC-Sitzung): `compile_options` PRIVATE an
`libraries[]` (E105 bei INTERFACE); Paket `{ "name", "library" }` mit `src/`, `include/`, `externals/<ext>/`, erzeugtem
`CMakeLists.txt` (Sprachregeln `/permissive- /Zc:… NOMINMAX`, Ausnahmen/RTTI, `CXX_STANDARD`/`CXX_EXTENSIONS` wie in
LumiViz — hier OFF über das Preset), übertragenen Defines lokaler Externals (`POCKETFFT_NO_MULTITHREADING`) mit
Prüfsumme, `VERSION`, `SHA256SUMS` mit LF (E106 bei nicht Abbildbarem). Gegenprüfung mit einer Probe-Bibliothek: Schalter
nur an der Probe, Bezieher mit einfachem CMake unter clang und cl gleicher Abdruck; der Befund CRLF in den erzeugten
Dateien wurde vor dem Release behoben. **Für 34c:** privater Kopf muss in `Source.cmake` unter `_HEADERS` stehen, sonst
fehlt er im Paket; `.gitattributes` `eol=lf` unter `projects/libs/` (LV-4); `std::sin`/`exp` aus UCRT/glibc können je
Plattform im letzten Bit abweichen (Bezug je Plattform, IK2-5 a).

**Abgelegt S174** als `auftrag/CMakeCraft_Auftrag_v0.14.0.md` im Sync (gelesen gegen CMakeCraft `2d0656f`). Befund zu
Punkt 3: heute kann es CMakeCraft nicht — ein Paket kopiert nur Dateien (`Packages.cmake`: `headers_of`, `binary_of`,
`output_dir_of`, `from`), ohne Quellenliste, CMake-Beschreibung oder Schalter; der Bezieher eines Archive External ist
selbst CMakeCraft und linkt nichts. Der Auftrag verlangt deshalb ein **Quellpaket** einer Bibliothek: Quellen, Köpfe,
erzeugtes einfaches `CMakeLists.txt` mit den `compile_options` wörtlich (Generator Expressions je Compiler), lokale
Header-Externals (pocketfft) im Paket, `VERSION` der Bibliothek. Aus TP1 a abgeleitet und **neu** dazu: `SHA256SUMS` über
jede Datei des Pakets, weil IC den entpackten Ordner prüft, nicht das Zip; in IC dafür `.gitattributes` `* -text` (sonst
CRLF beim Checkout, wie bei pocketfft). Für 34c gemerkt: die Schalter gelten PRIVATE — gerechnet wird in `.cpp`-Dateien,
nicht in Köpfen, sonst übersetzt der Bezieher die Rechnung mit seinen Schaltern.

## 6. Teilplan

**Stufe 34 — Anbindung der Rechenkerne** (Entwurf S173, nach IK2-0 bis IK2-13; Nummern fest, Wachstum nur als
Entscheid). Prüfung je Teilschritt nach MT1 a (eng unter Release-clang, beide gebaut); **voller Lauf** nach UF17-1 a bei
34d, 34e und 34l (Rechenkern, Dateifassung, geteilte Dienste). Rechenzeit von Hand nach RZ1-1 a, wo ein Kern berührt
wird. Hörproben sammelt Patrik später (Memory „Proben später“); kein Teilschritt wartet darauf. TP1 a entschieden (unten).

| Nr. | Teilschritt | Inhalt | Prüfung, fertig wenn |
|---|---|---|---|
| 34a | Skizze | Creator und Editor für Flügel und Kerne Z1 (IK2-13 a), Zeichenwerkzeug | gebilligt, als Beschreibung in diesem Konzept |
| 34b | CMakeCraft | Auftrag v0.14.0 nach §5a (CC1 a), Sync, Release, Pin | CC-Abnahme; LumiViz konfiguriert mit neuem Pin unter beiden Compilern |
| 34c | Bibliothek Kern | `projects/libs/InstrumentCore` STATIC (KN1 a; ohne einen Kern, BK1 a): Eigenzerlegung (IC), Fft + pocketfft (IK2-2-1 a, Commit gepinnt), `Curve`, `Modal`, `parallelPer`, SHA-256, `ChainNote`/`normalize`/Stufe je einmal; `ToneCore`, Fabrik, Auskunft, Parametertafel nach 34a (IK2-3 a, IK2-4 a); E1 a an der Bibliothek (IK2-5 a); Übernahme-Journal angelegt | Tests ohne Qt gegen die Schnittstellen; Journal je Baustein |
| 34d | Flügel umziehen | HammerTon/HammerSaite als Kern `hammerString` in `projects/libs/InstrumentModels` (BK1 a, `lumi::core_models::hammer`, `cores()`), Köpfe getrennt (Daten ohne Qt, Datei mit Qt), IC-Felder mit neutralen Vorgaben, Adapter; Körper an der Schicht (FU1 a), Pedale in der Tafel (FU2 a), der Creator zeigt die Kern-Schicht (FU3 a); `.lvinst` Fassung 21 (`core`, `coreParams`), `grand_piano.lvinst` neu, Verteilung über `ToneCore`, `InstrumentInfo::hammer` ersetzt | **bitgleich:** `Loop Values` gleich, `klangfassung.txt` neu (nur Abdrücke), `hammer_bezug_windows.txt` mit Prüfsumme; `*31b-3 ComputeTime*` dreimal; voller Lauf beide Compiler |
| 34e | Bibliothek Messung | Messkette (LumiViz-Stand) + IC-`Bausteine`, `fitting` mit LM je Block, `Loudness`, `WavFormat`; Flügel-Suche liefert ihre Modell-Funktion (IK2-2 a) | `salamander_*.txt` unverändert, Salamander-Fälle gleich; voller Lauf |
| 34f | Werkzeuge und Wächter | `normalize` als Werkzeug + Wächter (IK2-10 a), `InstrumentTuneTool` + Abdruck-Wächter (IK2-11 a), Quellenregister + Wächter + Skript für `CREDITS.md` (IK2-12 a), `.gitignore`-Regeln | Wächter rot bei absichtlich veralteter Zahl/Stimmung/ND-Quelle, sonst grün |
| 34g | Klasse 4 | Adapter, Vorgaben als `.lvinst` (Namen nach IK2-8 a), `synth_marimba`/`synth_vibraphone` mit Skript für die Loops, Pegel, Kennzeichnung „ungemessen“, `<name>_demo`, Hörproben-Liste | `Loop Values` nur Namen geändert; Rechenzeit ≤ 4,6 %; Kennzahl Verhältnis zum Flügel im Bericht |
| 34h | Klasse 5 | Trommeln, neues Kit, Demo, Pegel, Liste | wie 34g |
| 34i | Klasse 1 ohne Flügel | Upright, Honky-tonk, elektrischer Flügel (CP-70), Clavinet (Name nach den Hörproben, IK2-8 a); ehemals Stufe 32 | wie 34g |
| 34j | Klasse 10 | Akkordeon, Harmonium, Melodica, Mundharmonika; Stimmung über `InstrumentTuneTool`; Vorlage `harvest/instruments-calculation/rechnung/klassen/10_zunge/` (S182). **Seit S188 nach ZV1 a–ZV3 a:** erst der Umzug Bit für Bit als Beleg, dann die Vorgaben je Taste mit Quellen hergeleitet, ein Winddruck für alle Tasten, laufender Wind — Teilplan 34j unten | Zielgrößen je Instrument (jede Taste spricht im Windbereich an, Lautheit über den Umfang ≤ 15 LU, ±10 Cent); Wächter der Stimmung; voller Lauf |
| 34k | Klasse 2 je Note | Cembalo, Harfe, Gitarre, Laute, Oud; Vorlage `harvest/instruments-calculation/rechnung/klassen/02_zupf_saite/` (S182). **Seit S193 nach GZ1 a–GZ4 a, GZ1-1 a:** erst der Umzug Bit für Bit als Beleg, dann Rechenfassung 2 mit Quellen (Zupf als Auslenkung, Saiten je Taste bzw. je Saite), Steg und Abstrahlung aus einem Körper nach KB1 a (statt `bodyImpulseResponse`), Mitschwingen je Note, Spielweisen am Kern mit Saitensatz — Teilplan 34k unten | Zielgrößen je Instrument (Lautheit über den Umfang ≤ 15 LU, kein Sprung über 6 LU, ±10 Cent unabhängig gemessen); Wächter der Stimmung und der Stegmoden; Bericht Luftraum und Steg gegen `bodyImpulseResponse`; voller Lauf |
| 34m | Klasse 7 (LR1 a; nach 34j und 34k, **vor 34l**) | Kern `Blech` mit laufender Anregung (Blasdruck als Spur) für alle spielbaren Instrumente der Klasse: Posaune, Trompete, Alphorn; Vorlage `harvest/instruments-calculation/rechnung/klassen/07_lippe_rohr/` (seit S298 archiviert), Doku `../modellierung/lippe-rohr/ic/`; Ursache des NaN am Alphorn A2 (ab rund 53 ms), Geometrie des Alphorns aus einer Quelle (R1, Mundstück, Becher, Länge); Rechenzeit (nach dem Tausch der Kühlung); Loops als Demos, das Alphorn zuerst; Hörliste. Tuba, Horn, Didgeridoo erst mit belegter Bohrung bzw. Lippe. **Seit S246 nach LR2 a–LR6 a:** erst der Umzug Bit für Bit als Beleg, dann Rechenfassung 2 — Mundstück als Teil der Bohrung, Lippe mit Quelle, das Alphorn mit modalem Resonator, nach den Quellen gestreckt und nur an seinen Naturtönen — Teilplan 34m unten; **erledigt 2026-12-20 (S247–S298); Bericht der Klasse [lippe-rohr/README.md](../modellierung/lippe-rohr/README.md)** | Zielgrößen je Instrument (jede Taste des Umfangs spricht bei jeder Stärke an, kein NaN, Schwelle und Ton gegen die Stabilitätsanalyse, Lautheit über den Umfang ≤ 15 LU, ±10 Cent unabhängig gemessen); Wächter der Stimmung; Rechenzeit im Bericht; voller Lauf |
| 34l | Abschluss | Handbuch, Sichttest-Liste, Hörprobenliste für HörTest, Doku (Modul-Doku der Bibliotheken); ~~Auftrag an IC als Datei~~ entfällt (IC aufgelöst S182, LP2 b); den Teil der übernommenen Klassen in `harvest/instruments-calculation/` archivieren, nicht löschen (Patrik S274); **erledigt 2026-12-21 (S299):** Teilplan 34l-1 bis -6 (TP34 a): Handbuch §16 „Gerechnete Instrumente“ (1.214.0), Sichttest-Liste `Sichttest_GerechneteInstrumente.md` (lokal), Hörlisten (IC 02 und 07 abgelöst, Übersicht `hoertest/README.md`), Modul-Doku der fünf Bibliotheken gegen den Code, `INDEX.md`, `modellierung/README.md`, harvest 01 / 04 / 05 mit `stimme_stab.cpp`, `gemeinsam/Membrane`, `CurveDistance`, `NelderMead` archiviert unter `E:\archive\LumiViz\entfernt\S299_34l-5_harvest_klassen_1_4_5` | Bereich und voller Lauf unter beiden Compilern; **VS1 a (Patrik S299):** der volle Lauf ist der von S298 auf `fb88c899` (2145 / 2145 clang, 2144 / 2145 MSVC, „Loop Panel 29d“ allein grün) — danach nur Doku und der Test der Hörlisten geändert, eng unter beiden Compilern geprüft |

✅ **LR1 a** (Patrik S186): **Klasse 7 kommt als eigene Stufe 34m in den Plan**, über den ganzen Kern `Blech` mit
Posaune, Trompete und Alphorn, nach 34j und 34k und vor dem Abschluss 34l (der die Vorlagen unter `harvest/` löscht).
Grund: alle Blechbläser teilen einen Kern; wer ihn für das Alphorn baut, baut ihn für alle, und die Befunde der Klasse
gehen in eine Fassung des Kerns statt in eine spätere zweite mit neuen Abdrücken und Hörproben. Das Alphorn ist das am
schwächsten belegte Instrument der Klasse (Geometrie unvollständig, A2 NaN). Verworfen: b (nur das Alphorn vorziehen —
die Demo stünde auf den schwächsten Werten), c (erst nach 34l entscheiden — gewinnt nichts). Kippt, wenn sich die Geometrie
des Alphorns belegen lässt und die Ursache des NaN klein ist (dann ginge das Alphorn zuerst ohne Nachteil). Ob 34m vor 34j
gezogen wird, ist eine eigene Frage (Reihenfolge nach dem, was Patrik zuerst hören will).

✅ **KN1 a** (Patrik S175, „Alle nach Empfehlung“): **Die Bibliothek Kern heißt `InstrumentCore`** (Ziel und Ordner
`projects/libs/InstrumentCore`, Namensraum `lumi::core_models`, Paket `instrumentcore`); die Bibliothek Messung (34e) heißt
`InstrumentMeasure` mit `lumi::measure`. Grund: Muster der Schwester `InstrumentBody` (`lumi::koerper`). Verworfen: b
(`LumiKern` — nur Beispiel im Auftrag, mischt Deutsch und Englisch im Zielnamen), c (`ToneCore` — Tafel und Auskunft gelten
je Instrument). Kippt, wenn die Bibliothek Dinge außerhalb der Instrumente tragen soll (dann `AudioCore`).

✅ **KN2 a** (Patrik S175): **34c verschiebt** — Eigenzerlegung, Fft mit pocketfft und `velocityLevel` ziehen aus der App
in `InstrumentCore`, App und Tests binden die Bibliothek, ihre Kopien entfallen; `parallelPer` der Tests wird das der
Bibliothek; pocketfft wird die IC-Fassung. Danach Wächter `Loop Values`, `Klangfassung`, Flügel-Bezug, `*31b-3 ComputeTime*`
dreimal und ein **voller Lauf unter beiden Compilern** (External geändert, UF17-1 a), alles im Übernahme-Journal. Neu dazu
`Curve`, `Modal`, SHA-256, `ChainNote`, `normalize`, `ToneCore`, Fabrik, Auskunft, Parametertafel; `Tastenkurve` weicht der
`Curve` erst in 34d (hängt an der Flügel-Datei). Grund: ändern sich Bits, hängt die Ursache an genau einer Übernahme
(pocketfft und Grenze 32 in 34c, Flügel in 34d). Verworfen: b (daneben anlegen — zwei Fassungen je Baustein für einen
Schritt, drei Ursachen in 34d zusammen). Kippt, wenn die Flügel-Suche (Plan A–D) wieder laufen soll, bevor 34c fertig ist.

✅ **FU1 a** (Patrik S175, „Alle nach Empfehlung“): **Der Resonanzboden ist ein Feld der Schicht, nicht der Tafel** —
`"body": "lib:steinway_d"` (leer = ohne) an jeder Kern-Schicht, deren Körper die App rechnet (Flügel jetzt, Klasse 2 mit
`bodyImpulseResponse` in 34k); `coreParams` des Flügels trägt die 22 Kurven (IK2-4 a „23 Werte“ berichtigt: 22 und der
Körper an der Schicht). Grund: CK1 a zeichnet *Body* als eigenen Kasten im Signalweg; den Körper faltet die App, der Kern
liest ihn nie. Verworfen: b (Wert der Tafel mit einer Art *Verweis* — die Datenschicht ohne Qt hinge an App-Dateien, IC sähe
den Körper nie). Kippt, wenn ein Kern seinen Körper selbst rechnet (IC-Luftraum, 34k): der gehört in seine Tafel.

✅ **FU2 a** (Patrik S175): **Was die Rechnung bestimmt, kommt in die Tafel; der Block `keyboard` bleibt für die
Planung.** Gruppe *Pedals* der Tafel: `undampedFrom` (Ganzzahl, 89), `softFactor` (1), `moderatorStiffness` (2),
`moderatorExponent` (2). Getreten wird über Spuren, die der Kern in seiner Auskunft nennt: `soft`, `practice` (Stufe 0/1 am
Beginn der Note); Sustain und Sostenuto bleiben in der Planung (`hold`). `keyboard` am Instrument trägt Umfang,
Pedalplätze und `bassSustainTo` (dazu `PedalKind::BassSustain` aus IC). Spuren Soft/Practice in Loops und Editor kommen mit
31g; in 34d prüfen Tests sie am Kern. Grund: IK2-4 a — ein Kern bekommt alles aus seiner Tafel (Fabrik, Abdruck, Hülle ohne
Wissen über Klaviere); vom Block ging nur `undampedFrom` in die Rechnung (`Instrument.cpp:2922`). Verworfen: b (alles im
Block, der Adapter bekäme die Tastatur dazu — ein Klavier-Sonderweg je Fabrik, der Abdruck sähe die Dämpfer nicht). Kippt,
wenn die Planung `undampedFrom` selbst braucht (Sostenuto je Taste, 31f): sie liest es aus der Tafel.

✅ **FU3 a** (Patrik S175): **Der Creator zeigt die Kern-Schicht schon in 34d** (IK2-13 a „bis dahin“): Kasten *Core* (Titel,
Tastenumfang), Marke *Unmeasured* aus `ungemessen`, *Body* nach FU1 a, die Werte der Tafel nur zum Ansehen in ihren Gruppen
(Kurve als Zeile mit Belegkraft); ein Fall über den Creator mit Bild `LUMIVIZ_CREATOR_CORE_IMAGE` prüft „Save as“ Bit für
Bit. Die Bearbeitung bleibt 31g. Verworfen: b (keine Ansicht bis 31g — der mitgelieferte Flügel bliebe im Creator
unlesbar, der Hörtest der IC-Instrumente braucht dieselbe Ansicht). Kippt, wenn der Creator vor 31g nicht für
Kern-Instrumente geöffnet werden soll.

✅ **BK1 a** (Patrik S175, Rückfrage während 34d): **Zwei Bibliotheken für das Rechnen — `InstrumentCore` ohne einen
Kern, darüber `InstrumentModels` mit allen Kernen.** `InstrumentCore` bleibt der allgemeine Teil (Tonkern, Fabrik, Auskunft,
Tafel, Tonauftrag, Fft, Eigenzerlegung, Modal, Kurve, Pool, SHA-256, Anschlagstufe); `InstrumentModels`
(`projects/libs/InstrumentModels`, Unterordner und Namensraum je Klasse, etwa `hammer/` und `lumi::core_models::hammer`; Paket
`instrumentmodels`) trägt die Kerne und `cores()`. Richtung: App → (Messung →) Models → Core. Ergänzt IK2-2 a („Kern“ =
Core + Models) und KN1 a. Grund: die Schnittstelle kennt keinen Kern; IC baut neue Kerne gegen das Core-Paket allein
(TP1 a); geschichtet wie IC (`ic_gemeinsam` → `ic_klassen`); die Kerne teilen Bausteine in einer Bibliothek. Verworfen: b (je
Klasse eine Bibliothek — bis zu zwölf gleiche Schalterblöcke und Pakete, geteilte Bausteine über Grenzen), c (alles in
`InstrumentCore` — die Schnittstelle hinge am Flügel). Kippt auf c, wenn IC nie gegen die Schnittstelle allein bauen soll;
auf b, wenn ein Instrument einzeln ausgeliefert werden soll und keine Bausteine mehr teilt.

**Teilplan 34e** (S177, Zuschnitt nach IK2-2 a, KN1 a, ME1 a, ME2 a; Nummern fest). `InstrumentMeasure` (`lumi::measure`,
STATIC, E1 a, Paket `instrumentmeasure`) hängt in 34e nur an `InstrumentCore` und `AudioCore`. Gefunden: die Messkette
liegt als Köpfe ohne Qt unter `tests/unit/UnitTests/` (schon `lumi::measure`); IC führt sie als Port mit geänderten
Namen und Pfaden, nur das LM ist in LumiViz neuer (`levenbergMarquardtPerBlock`, 7.5.12); `Bausteine`, `fitting` und
`Samples` gibt es nur in IC; `fitting` trägt ein eigenes LM je Gruppe (L8, L9) ohne A3.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34e-1 | Bibliothek anlegen; die LumiViz-Messkette (`PartialMeasurement`, `GrandPianoMeasurement`, `StructureMeasurement`, `CurveDistance`, `TargetSum`, `HearingThresholds`, `Probe7512` → `Probe` wie IC, `LevenbergMarquardt`, `NelderMead`) zieht um, geteilt in `.hpp`/`.cpp` (Schalter PRIVATE); die Kopien in `UnitTests/` entfallen | `LUMIVIZ_SALAMANDER` misst neu, `salamander_*.txt` ohne Diff; `*PartialMeasurement*`, `*Salamander*`, `*CurveDistance*` gleich |
| 34e-2 | `AudioCore` nach ME1 a mit `Loudness`, `WavFormat` (`lumi::audio`) | `*Loudness*`, `*Level*`, `*Wav*`, Composer-Lautheit grün; `Loop Values` gleich |
| 34e-3 | IC-`Bausteine` B1–B8, `amplitudesAt`, von `Samples` der allgemeine Teil (Name der Umgebungsvariable vom Aufrufer); `decomposeSymmetric` nach ME2 a; Fälle aus IC `test_messung.cpp` (der Fall „Modalfit am Modell“ braucht den Stab: 34g) | die übernommenen Fälle grün mit den Grenzen aus IC |
| 34e-4 | `fitting` = IC-Rahmen (L9, L11, L12, L16, `fitMultiStart`, `probe`, `smoothness`), innen das LM je Block aus LumiViz (A2, A3, Differenz je Parameter); das IC-LM entfällt; die Flügel-Suche (`Search.hpp`) liefert ihr `fitting::Model` | IC `test_setzen` und die LM-Fälle aus `test_LoopSalamanderSearch` grün; Probe vorher/nachher an zwei Tasten, zwei Iterationen — gleich oder Ursache im Journal |
| 34e-5 | Pakete `audiocore`, `instrumentmeasure` (`sha256sum -c`, LF), Modul-Doku, Journal J19 ff., Konzept, Steckbrief | voller Lauf unter Release-clang und Testing-MSVC |

In den Tests bleiben, was `loop/Instrument` oder Qt braucht: `GrandPianoLayer`, `ModelMeasurement`, `ModelTone`,
`SearchCurves`, `Suche`, `BeatingStep`, dazu `StringMeasurement`. Nicht in 34e: das Stimmen (IK2-11 a, 34f/34k); pYIN
bleibt in der App (HMM für Gesang 55–880 Hz, B2 misst Instrumente 25–4 000 Hz mit wählbarem Bereich — zwei Aufgaben).
Die IC-Kerne rufen heute `measure::pitch`/`attackTransient` selbst (fünf Klassen); nach IK2-2 a geben sie ihre
Messgrößen ab — Thema ab 34g.

✅ **ME1 a** (Patrik S177): **`Loudness` und `WavFormat` kommen in eine eigene Bibliothek `AudioCore`**
(`projects/libs/AudioCore`, STATIC, E1 a, Paket `audiocore`, Namensraum `lumi::audio` bleibt); `InstrumentMeasure` und
die App hängen daran, die App nicht an `InstrumentMeasure`. Grund: der Composer misst Songs (`Matching`,
`ClipLoudness`), `WavFormat` trägt Export, Freeze und Aufnahme — allgemeines Audio, der Kipppunkt von KN1 a. Verworfen:
b (in `InstrumentMeasure`, `lumi::measure` — der Composer hinge an einer Instrument-Bibliothek; spart nur ein Paket). Alle
Zielgrößen gleich (wortgleicher Umzug). Kippt, wenn beide nie außerhalb von Instrumenten gebraucht würden.

✅ **ME2 a** (Patrik S177): **`decomposeSymmetric` zieht wortgleich als allgemeiner Löser in
`InstrumentCore/EigenDecomposition`** (aus IC `common/Beam.hpp:28–34`), mit eigenem Test und Journal; der Balken nutzt
ihn in 34g von dort. Grund: Schichtung nach BK1 a — ein allgemeiner Löser in den allgemeinen Teil, ein Balken-Modell zu
den Kernen. Verworfen: b (ganzer `Beam.hpp` in den Core — FEM einer Klasse in der Schnittstelle), c (Kopie in der
Messung — zwei Fassungen, gegen „je einmal“). Kippt, wenn der Löser mit dem Cholesky-Schritt des Balkens verflochten ist
(geprüft in 34e-3: nicht verflochten).

✅ **ME3 a** (Patrik S177): **`fitting` bekommt einen Beobachter je Iteration und einen Startzustand für die
Wiederaufnahme** (wie das LM je Block); das IC-Protokoll bleibt als eigene Möglichkeit. Die Flügel-Suche ruft `fitting`
mit ihrem `Model` und schreibt ihre Dateien weiter im Beobachter — Formate, Wiederaufnahme (`readLastIteration`) und
`Probe` bleiben. Dazu nimmt `fitting` Schritt und Ende je Parameter (die Wege sind unter der Marquardt-Skalierung gleich,
nicht Bit für Bit), und das Flügel-`Model` rechnet ohne eigenen Pool (`parallelPer` verschachtelt sich nicht: bis
11 × 3 Threads). Grund: ein Setzen mit einem LM (IK2-2 a), ohne Verlust der gemessenen Läufe S162–S165. Verworfen: b
(Protokoll und Bericht von `fitting` auch für den Flügel — die Läufe S162–S165 nicht mehr aufnehm- und prüfbar), c (die
Flügel-Suche beim LM je Block direkt — bitgleich, aber der Flügel bliebe ohne L9, L12, L16, Mehrfachstart und Probe aus
IC). Kippt auf b, wenn alte Läufe nicht mehr aufgenommen werden sollen; auf c, wenn die Flügel-Suche bald wieder läuft
und Bitgleichheit mit S165 vorgeht.

✅ **ME4 a** (Patrik S177): **Beide LM werten auch den letzten kleinen Schritt aus** und nehmen ihn, wenn er Σ r² senkt;
danach Ende „Schritte klein“ (Regel aus IC `fitting`; „Ende, wenn jeder Schritt unter `LmSpace::end` liegt“ bleibt
wahr). Grund: nie schlechter, höchstens eine Auswertung je Block mehr; die übernommenen IC-Fälle gelten mit ihren
Zahlen (Rest 0,107 / 0,307 wie in IC) — mit der alten LumiViz-Regel 0,502 / 0,905, der Fall „ohne L12“ rot. Verworfen: b
(alte Regel, den IC-Fall auf den Rest der `beating` umschreiben — eine geflickte Prüfung für die übernommene Regel).
Kippt, wenn sich am Flügel zeigt, dass diese Schritte systematisch Rauschen der Messung fangen (`unique` über die
Startpunkte schlechter; erst in einem langen Lauf der Suche zu sehen).

**Teilplan 34f** (S177, Zuschnitt nach IK2-10 a bis IK2-12 a, WZ1 a, WZ2 a; Nummern fest). Gefunden: `normalize`,
`inputsFingerprint`, `staleTunedValues`, `rememberFingerprint` stehen im Core (34c, J10); der einzige Kern (Flügel) hat weder
Bezug noch gestimmte Werte — die Wächter prüfen bis 34g/34j an einem Prüfkern; die Herkunft der Flügel-Werte ist heute
freier Text ohne Schlüssel; `loop/CoreFile` hängt nur an der Tafel und Qt-JSON.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34f-1 | Feld `quellen` an `Curve` und `ParameterSpec` (WZ1 a), `.lvinst` **Fassung 22** (`sources`, immer geschrieben); Register `asset/loop/instrument_quellen.json` (WZ2 a) aus IC §3 und den Quellen des Flügels; die Vorgaben des Flügels nennen ihre Schlüssel; `grand_piano.lvinst` neu, `klangfassung.txt` neu (nur Abdrücke) | `Loop Values` gleich, Flügel-Bezug gleich, jeder Wert des Flügels mit Schlüssel |
| 34f-2 | Wächter Register (kein Wert aus „nicht ausliefern“, jeder Schlüssel bekannt); Skript schreibt `asset/loop/instruments/CREDITS.md` bis zur Marke | grün; rot bei eingesetzter ND-Quelle und unbekanntem Schlüssel |
| 34f-3 | `measure::tuners()` (je Kern die Funktion der gestimmten Werte; heute leer), `InstrumentTuneTool <datei.lvinst> [--bezug]` unter `projects/exec/` (kompiliert `loop/CoreFile` wie `InstrumentBodyTool` die Körper-Dateien) | am Prüfkern geschrieben, danach nichts veraltet |
| 34f-4 | Wächter Stimmung (Abdruck, ohne Rechnen) und Bezug (gegen `normalize`) über die mitgelieferten `.lvinst` | rot am Prüfkern mit veralteter Stimmung bzw. Bezug, sonst grün (heute ohne Fall: meldet das) |
| 34f-5 | `.gitignore` nach IC §2 (`aufnahmen/`, `daten/`, nur Begleitdateien; `git check-ignore -v`), README-Befehl, Journal J27 ff., Modul-Doku | Bereich unter beiden Compilern; **voller Lauf** (neue Dateifassung, UF17-1 a) |

✅ **WZ1 a** (Patrik S177): **Ein Wert trägt seine Quellen als eigenes Feld** — `Curve::sources` und
`ParameterSpec::sources` (Schlüssel des Registers), in der Datei `"sources": [ … ]` neben dem Text `source`, immer
geschrieben; `.lvinst` Fassung 22. Grund: ein Schlüssel, auf den ein Wächter die Lizenzpflicht stützt, gehört in ein
Feld, nicht in Prosa (Tippfehler oder eine zweite Quelle im Satz ließen ND/NC still durch); B nennt zwei Quellen.
Verworfen: b (Schlüssel vorn im Text, `[rt0425] …` — Fassung bliebe, Abdrücke änderten sich trotzdem). Kippt, wenn IC
das Feld nicht führen kann (es bezieht `Curve` aus dem Core-Paket).

✅ **WZ2 a** (Patrik S177): **Register `asset/loop/instrument_quellen.json`** — Liste von
`{ "key", "credit", "license", "creditRequired", "shippable", "note" }`; Qt liest es im Wächter, Python im Skript für
`CREDITS.md`; nicht in `asset/Asset.cmake` (wird nicht ausgeliefert). Verworfen: b (`.py` wie Katalog und Pegel — der
C++-Wächter bräuchte eine erzeugte Kopie), c (`.tsv` — keine Listen, keine Tabulatoren in Nennungen). Kippt, wenn die
App das Register zeigen soll (dann in `Asset.cmake`, Format bleibt).

**Teilplan 34g** (S178, Zuschnitt nach IK2-7 a, IK2-8 a, IK2-11 a, KS1 a–KS4 a; Nummern fest). Gefunden: IC Einteilung A
nennt neun Instrumente der Klasse 4 (die Steeldrum ist Deluxe); IC führt je Instrument einen Abdruck des Tons unter Windows
(`rechnung/werte/abdruck_msvc.txt`, `stab_<Name>_mitte_a-12` und `stab_Vibraphon_gestrichen_m72_mf`; Windows-clang ist
bitgleich mit MSVC, S172) — der Beleg des Umzugs; `Modal` und `decomposeSymmetric` liegen im Core, `Beam` und `Friction`
nicht; Celesta und Wurlitzer nehmen den Filzhammer aus `hammer::stulovHammer…` (in `InstrumentModels/hammer` vorhanden);
`computeToneBarTone` ruft für den Bogen `measure::pitch` (IC `ToneBar.cpp:489`) — das Messen zieht nach IK2-2 a in den Stimmer;
`partnerRadiation` wird beim Bau der Vorgabe durch das Modell gesucht (IC `Defaults.cpp:124–148`); `kalimba` kollidiert
zusätzlich, und `make_examples.py`/`make_genres.py` schreiben die heutigen `marimba`, `vibraphone`, `kalimba` selbst.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34g-1 | `InstrumentModels/gemeinsam/Balken` (IC, nutzt `decomposeSymmetric` des Core) und `gemeinsam/Friction` (KS3 a); Fälle aus IC `test_gemeinsam` | die übernommenen Fälle grün mit den IC-Grenzen |
| 34g-2 | Core nach KS1 a (Umfang aus den Werten) und KS2 a (gestimmte Werte in Reihenfolge der Tafel), `InstrumentCore` 0.3.0 | Flügel unberührt: `Loop Values`, `Klangfassung`, Flügel-Bezug gleich; Fälle zu Tafel und Abdruck |
| 34g-3 | Kern `bar` unter `InstrumentModels/stab/` (`lumi::core_models::tonebar`): Tafel mit den Gruppen aus IC `ToneBar.hpp`, Werte ↔ Spiel, Adapter Rechenweg Note (Dämpfer ab `hold` wie beim Flügel; Spuren `motor`, `bowed`, `malletOffset`, `damperPressure` — im Loop erst mit 31g; ohne Spur `motor` kein Motor), `stufeAus` → `core_models::velocityLevel`; die zehn Vorgaben in `tonebar/Defaults.cpp` mit Quellen-Schlüsseln (Steeldrum eingeschlossen) | je Instrument der Ton Bit für Bit gleich IC `abdruck_msvc.txt` (11 Abdrücke); die Fälle aus IC `test_stab` grün |
| 34g-4 | Stimmer `bar` in `InstrumentMeasure/Stimmen`: `partnerRadiation` (KS2 a), Bogenfenster (KS3 a, Tonhöhe dort gemessen); `InstrumentTuneTool --create <kern> <vorgabe> <datei>` | Fenster Bit für Bit gleich IC `Tuning.inc`, `partnerRadiation` gleich der IC-Vorgabe; Wächter Stimmung und Bezug grün, rot bei absichtlich veralteten Werten (Schreibweg erstmals an einem stimmenden Kern, J30) |
| 34g-5 | die neun `.lvinst` (`--create`, `--reference`, Kopf aus `instrument_catalog.py`), Register und `CREDITS.md`, `synth_…` in den Generatoren und Skript für die Loops (erst in einer Kopie, vergleichen), Pegel `--measurement` und `--loops`, Zahlen je Art in den Tests | `Loop Values` nur Namen geändert und neue Zeilen; `Klangfassung` nachgeführt; Quellen-Wächter grün |
| 34g-6 | `bars_demo.lvloop`; Hörproben `LUMIVIZ_34G_WAV=<Folder>` (je Instrument tief/mitte/hoch bei pp/mf/ff, Synth gegen IC, `hoertest.json`); Fall `*34g ComputeTime*` (Anteil und Verhältnis zum Flügel); IC-Fall B6 „Modalfit am Modell“ in `test_InstrumentMeasure`; Creator-Fall mit dem Vibraphon (Auswahl, Haken, Umfang aus den Werten; Bild) | Rechenzeit ≤ 4,6 % am schwersten Ton (RZ1-1 a, dreimal allein); Kennzahl im Bericht |
| 34g-7 | Modul-Doku, Journal J31 ff., Konzept, Bericht der Klasse `docs/modellierung/platte-stab/` (Rechenzeit, Kennzahl, Datum, Maschine), Pakete `instrumentcore` 0.3.0, `instrumentmodels` 0.2.0 | **voller Lauf** unter beiden Compilern (Core geändert, neue Instrumente; UF17-1 a) |

Abgeleitet (Muster 34d/34f, `vorgabeHammerSaite`): die Vorgaben bleiben als Herleitung im Code und als Vorgabe der Tafel;
die Datei schreibt einmal das Werkzeug, ein Wächter vergleicht mitgelieferte Datei und Vorgabe.

✅ **KS1 a** (Patrik S178, „alles a“): **Der Tastenumfang ist ein Wert des Instruments.** Die Tafel nennt zwei
Ganzzahl-Werte `noteMin`/`noteMax` (Gruppe *Keys*; Felder `keyRangeFrom`/`keyRangeTo` wie `referenceValue`); `sanitizeValues` richtet
die Kurven auf diesen Umfang, `referenceProbe` nimmt seine Mitte, die Kern-Ansicht zeigt ihn; die Tafel trägt den möglichen
Umfang (21–108); ein Kern ohne die Namen (Flügel) bleibt wie heute. Grund: nur so bleibt der Ton Bit für Bit gleich IC
(IC normiert an der Mitte des Instruments) und ein Kern ein Verfahren. Verworfen: b (Kern-Typ je Instrument — neun gleiche
Tafeln, Umfang eigener Instrumente fest), c (weitester Umfang in der Tafel — der Bezug wiche für 9 von 9 ab). Kippt, wenn
kein Kern außer `bar` je Instrument einen Umfang braucht (Klasse 10 braucht ihn).

✅ **KS2 a** (Patrik S178): **`partnerRadiation` ist ein gestimmter Wert**, das Ziel steht in der Tafel (`partnerGainDb` 15,
Quelle Rucz & Ulveczki 2021 S. 7; `partnerGainNote` 65 bzw. 84 bei der Celesta). Ein gestimmter Wert darf von gestimmten
Werten abhängen, die vor ihm in der Tafel stehen; gestimmt wird in dieser Reihenfolge, der Abdruck enthält die vorgelagerten
(die Bogenfenster veralten mit dem Partner). Grund: die belegte Größe ist die dB-Zahl, nicht das Gewicht; IK2-11 a „kein
stiller Ersatz“. Verworfen: b (Gewicht einmal gerechnet — nach einer Änderung still falsch), c (gestimmt, aber die Fenster
ohne die Abhängigkeit). Kippt, wenn das Stimmen gemessen deutlich über einer Sekunde je Instrument liegt (dann wann, nicht
wie).

✅ **KS3 a** (Patrik S178): **Der Bogen am Vibraphon zieht ganz um** — `Friction` nach `InstrumentModels/gemeinsam`, die
Fenster als gestimmte Werte (Stimmer in `InstrumentMeasure`, Tonhöhe dort gemessen), gespielt über die Spur `bowed` (0/1 am
Beginn der Note), gestrichen ab `bowedFrom` (Ganzzahl, 63, Herkunft: IC-Test der oberen Lage), darunter der Anschlag.
Prüfung: Fenster gleich `Tuning.inc`, Ton gleich `stab_Vibraphon_gestrichen_m72_mf`, ±10 Cent wie in IC, Rechenzeit
gestrichen ≤ 4,6 %. Grund: ein vollständiger, in IC belegter Satz; IK2-7 a schließt nur die tiefe Lage aus. Verworfen: b
(Bogen mit Klasse 3 — 10 von 11 Abdrücken, später alles zweimal anfassen). Kippt, wenn die Rechenzeit gestrichen über
4,6 % liegt.

✅ **KS4 a** (Patrik S178): **Namen** — Kern `bar`; `marimba`, `xylophone`, `vibraphone`, `glockenspiel`, `tubular_bells`,
`celesta`, `kalimba`, `tine_electric_piano` (Rhodes), `reed_electric_piano` (Wurlitzer); umbenannt `marimba` →
`synth_marimba`, `vibraphone` → `synth_vibraphone`, `kalimba` → `synth_kalimba` (Loops `bells_demo`, `dnb`, `hiphop`,
`lofi`, `trap`, `waltz`, die Generatoren, Katalog, Pegel); die Steeldrum umgezogen, nicht ausgeliefert (Deluxe, nicht in
A). Verworfen: b (`electric_piano`/`reed_piano` — zu allgemein neben CP-70 und Clavinet in 34i), c (Steeldrum als
`steelpan` — Tonfelder sind Platzhalter, IC `Defaults.cpp:412`). Kippt, wenn Patrik die Steeldrum trotzdem hören will.

**Teilplan 34h** (S179, Zuschnitt nach IK2-8 a, IK2-10 a, TM1 a–TM4 a; Nummern fest). Gefunden: IC `gemeinsam/Membrane` und
`klassen/05_membran/` mit sieben Vorgaben (Tom, Pauke, Bassdrum, Snare, Tabla, Conga, Bongo); IC führt nur zwei Abdrücke
(`trommel_Tom_mf`, `trommel_Pauke_m52_mf`) — ein Programm gegen die IC-Quellen unter Windows-clang (S179) rechnet die
übrigen ohne Änderung am IC-Repo; der Belag der Tabla ist in IC eine Funktion (`std::function`) und wird drei Zahlen
(σ 2,57, k 0,492, ξ 0,091); gemessen (clang -O2, S179): die sieben Vorgaben mit `normalize` 1,4 s, Rechenzeit ff höchstens
3,73 % (Bassdrum); `conga` kollidiert (`genres/afrobeat`; `flute_tropics` spielt das Sample `lib:conga_high`); eine Kit-Rolle kennt keine Spielweise;
IC normiert mit 0,5 s, LumiViz mit 1 s (die Spitze liegt am Anfang — 34h-3 prüft den Bezug).

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34h-1 | `InstrumentModels/gemeinsam/Membrane` per Skript aus IC (Anker je genau einmal), nutzt `decomposeSymmetric` des Core; Fälle aus IC `test_trommel` (Bessel-Verhältnisse, Pauke gegen Packer, Paar zweier Felle, Tabla harmonisch) | die übernommenen Fälle grün mit den IC-Grenzen |
| 34h-2 | Bezug aus IC: das Programm als Beleg unter `docs/modellierung/anbindung-ic/` mit Baubefehl; `werte/trommel_ic.txt` (sieben Abdrücke, die Spielweisen der Snare, die sieben Bezüge) | Tom und Pauke gleich IC `abdruck_msvc.txt` |
| 34h-3 | Kern `membrane` unter `InstrumentModels/trommel/` (`lumi::core_models::drum`): `Drum.cpp`, `Defaults.cpp` per Skript; Tafel (Gruppen *Keys* mit Umfang nach KS1 a und *Tunable*, *Heads* als Liste mit Belag als Werte, *Shell*, *Stroke*, *Glide*, *Snares*, *Noise*, *Roll*, *Output*), Bezug mit zwei Runden (IK2-10 a); Adapter nach TM1 a und TM2 a; neu `tail` aus den T60 der Moden (IC kennt keinen); abgeleitet: das Glissando der Pauke folgt der Spur `pitch` (die IC-Rampe ist der Fall mit zwei Punkten, kein Abdruck enthält ihn) | alle Abdrücke aus 34h-2 Bit für Bit unter Release-clang und Testing-MSVC; die IC-Fälle aus `test_trommel` grün |
| 34h-4 | die sieben `.lvinst` (Schreiber des Programms wie 34g, Bezug über `InstrumentTuneTool --reference`; keine gestimmten Werte), Katalog, Register und `CREDITS.md`, `conga` → `synth_conga` (Skript zuerst in einer Kopie), Pegel nur neue Zeilen, `loop_werte.txt` nur geänderte Zeilen | `Loop Values` nur Namen geändert und neue Zeilen; `Klangfassung` nachgeführt; Quellen-Wächter grün |
| 34h-5 | feste Spurwerte je Kit-Rolle und Drum-Spur (TM2 a): `.lvkit` Fassung 2, `.lvloop` Fassung 18, der Tonname trägt sie, der Kitwechsel nimmt sie mit | Fälle zu Datei, Kitwechsel und Ton; Datensicherung und Publish grün |
| 34h-6 | Kit `modelled_drums` (TM3 a) über `make_kits.py` (Pegel nur neue Zeilen), `membrane_demo.lvloop`, Hörliste `hoertest/listen/membran_34h` (Stufe −18/−9/0, Spielweisen, `synth_conga` gegen `conga`), Fall `*34h ComputeTime*` (Bassdrum), Creator-Fall mit der Snare | Rechenzeit ≤ 4,6 % dreimal allein (RZ1-1 a); `--liste-pruefen` gültig |
| 34h-7 | Modul-Doku, Journal J42 ff., Konzept, Bericht `docs/modellierung/membran/README.md`, Pakete | **voller Lauf** unter beiden Compilern (Dateifassungen, neue Instrumente; UF17-1 a) |

✅ **TM1 a** (Patrik S179, „alle a“): **Die Geschwindigkeit folgt der Stufe in dB wie bei Hammer und Stab** —
`tempo = tempoFf · velocityFactor(stufe)`, `tempoPp` fällt aus der Tafel; die IC-Abdrücke prüft der Test über den
direkten Aufruf mit `strength`, der Adapter gegen denselben Aufruf mit der Geschwindigkeit. Gemessen (RMS 1 s, Stufe −20
gegen 0): a −20,0 bis −23,9 dB, Umfang −40 … 0 30,9–49,8 dB; die IC-Abbildung −9,1 bis −11,3 dB, Umfang 18,2–23,9 dB.
Grund: die Stufe ist die Lautstärke der Note in dB — eine Note bei −20 dB wird rund 20 dB leiser wie jedes Instrument.
Befund dabei: die Snare wird unter etwa −20 kaum leiser (−40 gegen −30: 3 dB, Schwerpunkt 5,4–5,9 kHz), weil IC das
Rauschen des Teppichs durch die Geschwindigkeit teilt (`Drum.cpp:194`, offen) — er bleibt wie in IC und steht im
Bericht. Verworfen: b (IC-Abbildung `staerke = 1 + stufe/40` — Trommeln zusammengedrückt gegen alle anderen), c (wie a,
nicht leiser als pp — 22 gleiche Töne unter verschiedenen Namen). Kippt auf c, wenn Patrik die Snare unter −20 hören will,
bevor der Teppich gemessen ist.

✅ **TM2 a** (Patrik S179): **Spielweisen als Spuren des Kerns, feste Werte je Kit-Rolle und Drum-Spur** — der Kern liest
`stroke` (0 normal, 1 Mitte, 2 Rand, 3 Randschlag, 4 Reifen, 5 gedämpft; am Beginn der Note), `roll` (0/1, Wirbel über
die Länge der Note), `snaresOff` (0/1) und `pitch` (Pauke); Kit-Rolle und Drum-Spur tragen feste Werte dafür (`.lvkit`
Fassung 2, `.lvloop` Fassung 18), der Tonname trägt sie, der Kitwechsel nimmt sie mit; die Rolle *rim* ist `snare_drum`
mit `stroke` 4 (Cross-Stick, wie `lib:rim`, `lib:drs_rim`). Werte je Schritt bleiben bei 31g. Grund: das Rollenmodell
der Kits führt *rim* schon als „Snare, so gespielt“. Verworfen: b (Spuren nur im Kern wie 34g, Kit ohne Spielweisen — das
Lieferstück unvollständig), c (Spielweise als Wert des Instruments — drei Dateien mit denselben Werten). Kippt auf b,
wenn 31g Spurwerte je Rolle anders lösen soll.

✅ **TM3 a** (Patrik S179): **Das Kit führt nur Klasse 5** — kick Bassdrum, snare Snare, rim Snare Cross-Stick, snare 2
Snare Randschlag, tom 1 Tom, perc 1 Conga, perc 2 Bongo, perc 3 Tabla; ein Kitwechsel lässt Hats, Ride und Crash einer Spur
stehen (K2 a), mit Klasse 6 kommen die Becken in dieses Kit. Verworfen: b (Becken aus DRSKit — ändern sich mit Klasse 6
in Klang und Datei). Kippt, wenn Patrik das Kit vor Klasse 6 allein spielen will.

✅ **TM4 a** (Patrik S179): **Namen** — Kern `membrane`; `low_tom`, `timpani`, `bass_drum`, `snare_drum`, `tabla`, `conga`,
`bongo`; `conga` → `synth_conga` (Titel „Synth Conga“); Kit `modelled_drums` („Modelled drums“). Grund: `low_tom` hält, wenn
weitere Größen kommen (GM). Verworfen: b (`tom` — mehrdeutig mit dem zweiten Tom). Kippt, wenn es bei einem Tom bleibt.

✅ **QM1 a** (Patrik S179): **Quellen am Wert für alle Werte, in der Datei** — `Values` trägt auch zu Zahlen, Ganzzahlen,
Schaltern, Wahlen und Listen die Quellen (eine Kurve weiter ihre eigenen); die Vorgaben setzen sie je Instrument (Trommel,
Stab mit Celesta/Wurlitzer nach Stulov und Rhodes nach Sønderbo, Flügel); `.lvinst` **Fassung 23** mit `coreSources`
(Name → Schlüssel, immer geschrieben); `make_instrument_credits.py` liest sie, der Wächter prüft je Instrument. Grund: WZ1 a
— die Datei trägt ihre Herkunft; tafelweit stünde in `CREDITS.md` an 40 von 63 Stellen „benutzt in“, wo es nicht stimmt
(je Trommel sind 2–5 der 9 Quellen benutzt), und seit 34g fehlt Stulov bei Celesta und Wurlitzer. Verworfen: b (Quellen
ohne Kurve aus dem Code, `InstrumentTuneTool --credits` — die Herkunft halb in der Datei, halb im Code; ein abgeleitetes
eigenes Instrument wüsste nicht, woher seine Zahlen kommen), c (tafelweit — 40 falsche Angaben in einer ausgelieferten
Datei). Kippt auf b, wenn eigene Instrumente ihre Herkunft nicht tragen sollen.
**Gebaut S180** (Journal J50–J52): `Values::sources` (nicht im Vergleich, nicht im Abdruck; nur an den Werten eines
Instruments, eine Liste trägt sie als Ganzes), `coreSources` in Fassung 23, die Quellen je Vorlage in `InstrumentModels`
(`sourcesOfDrum`, `sourcesOfToneBar`, `valuesOf`; die Tafel trägt die der ersten Vorlage), die 17 Kern-Dateien ohne
neu zu stimmen (`LUMIVIZ_CORE_SOURCES_WRITE=1`), `CREDITS.md` mit 19 Quellen; InstrumentCore 0.4.0, InstrumentModels
0.4.0; voller Lauf 1837 / 1837 unter Release-clang und Testing-MSVC.

**Teilplan 34i** (S181, Zuschnitt nach IK2-8 a, IK2-10 a, KS1 a, FU1 a, KL1 a–KL4 a; Nummern fest). Gefunden: Upright,
Honky-tonk und CP-70 sind in IC Vorgaben auf dem Flügel-Kern (`klassen/01_hammer_saite/VorgabenRest.cpp`, aufgebaut auf
IC `defaultHammerString()`); das Clavinet rechnet auf einem zweiten Kern (`StruckString.hpp/.cpp`, `SaitenVorgaben.cpp`: Tangente
nach Gabrielli et al. 2013, Tonabnehmer, Verstärker-Shelves, Dämpferschieber, Tastendruck mit Grenze 0), der auch
Hackbrett und Cimbalom trägt (Schlägel, Mittelsteg 3 : 2, Mitschwingen je Clip; Deluxe); die Bezüge stehen alle in IC
`abdruck_msvc.txt` (`klasse1_*_m60_a-12` sechs, `saite_Hackbrett_clip_C4_G4`, `hammer_vorgabe_m*_a-12_d500` fünf) — kein
Beleg-Programm wie in 34h; ob die LumiViz-Vorgabe des Flügels gleich der IC-Vorgabe ist, belegen erst die fünf
`hammer_vorgabe`-Abdrücke (34i-1); IC rechnet Upright, Honky-tonk, Hackbrett, Cimbalom ohne Boden (Stegkraft), der CP-70
fachlich richtig ohne (Piezo); Rechenzeit in IC (S172): CP-70 2,09 %, Upright 1,88 %, Clavinet 0,64 %. **Die Messung der
Rechenzeit ist ausgesetzt, bis die Kühlung des Rechners erneuert ist (Patrik S181)** — die Fälle werden gebaut, die
Zahlen nachgeholt.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34i-1 | Beleg: die LumiViz-Vorgabe `defaultHammerString` gegen die fünf IC-Abdrücke `hammer_vorgabe_m{21,40,60,84,100}_a-12_d500`; dann `buildDefaultUpright/Honkytonk/Cp70` per Skript nach `InstrumentModels/hammer/` (Anker je genau einmal), Quellen je Vorlage (QM1 a), Pedalwerte aus IC `Keyboard` | 5 + 3 Abdrücke Bit für Bit unter Release-clang und Testing-MSVC; die IC-Fälle Upright, Honky-tonk, CP-70 aus `test_hammer_rest` grün. **Haltepunkt:** weicht die Flügel-Vorgabe ab, Ursache als Vorlage |
| 34i-2 | Umfang in der Tafel des Flügel-Kerns nach KL4 a | Flügel-Bezug, `Loop Values`, Klang von `grand_piano` und den Glasflügeln Bit für Bit; `klangfassung.txt` nur in der Spalte des Abdrucks; CP-70 auf 28–100 gleich dem IC-Abdruck |
| 34i-3 | Kern `struckString` nach KL1 a unter `InstrumentModels/saite/` (`lumi::core_models::stringIndex`), `String` und `SaitenVorgaben` per Skript; Tafel (*Keys*, *String*, *Decay*, *Course*, *Excitation*, *Tangent*, *Damper*, *Pickups*, *Amp*, *Output*), Bezug über `normalize` (IK2-10 a), Adapter Rechenweg Note mit Spuren `damperSlider` (0 … 1) und `keyPressure` (Grenze 0), Wahl der Tonabnehmer als Ganzzahl | Clavinet, Hackbrett, Cimbalom und der Clip Bit für Bit unter beiden Compilern; die IC-Fälle zum Clavinet und Hackbrett grün |
| 34i-4 | die vier `.lvinst` nach KL2 a (Schreiber des Programms, Bezug über `InstrumentTuneTool --reference`), Katalog, Register und `CREDITS.md`, Pegel und `loop_werte.txt` nur neue Zeilen, `klangfassung.txt` nachgeführt; keine Umbenennung (kein Name kollidiert) | `Loop Values` nur neue Zeilen; Quellen-Wächter grün |
| 34i-5 | ~~Körper `pleyel_p131` nach KL3 a~~ — entfällt nach KL3-1 a bis zu einem belegten Bauplan (Recherche) | — |
| 34i-6 | `keys_demo.lvloop`; Hörliste `hoertest/listen/klasse1_34i` (je Instrument tief/mitte/hoch bei −18/−9/0, Soft und Practice am Upright, `clavinet_modal` gegen `clavinet`, Upright gegen `grand_piano`); Creator-Fall mit dem Upright (Pedale, Umfang; Bild); Fall `*34i ComputeTime*` | `--liste-pruefen` gültig; Rechenzeit ≤ 4,6 % (RZ1-1 a) nach dem Tausch der Kühlung nachgeholt |
| 34i-7 | Modul-Doku, Journal J53 ff., Konzept, Bericht der Klasse unter `docs/modellierung/hammer-saite/`, Paket `instrumentmodels` 0.5.0 | **voller Lauf** unter beiden Compilern (neuer Kern, neue Instrumente; UF17-1 a) |

✅ **KL1 a** (Patrik S181, „a“ auf KL1–KL4): **Der ganze IC-Kern `String` zieht als Kern `struckString` um**
(`InstrumentModels/saite/`, `lumi::core_models::stringIndex`) — Tangente, Schlägel, Mittelsteg und `computeStringClip`; ausgeliefert nur
das Clavinet, Hackbrett und Cimbalom als Vorgaben ohne Datei (wie die Steeldrum, KS4 a); der Adapter für Mitschwingen je
Clip mit dem Rechenweg Clip (31e/34k). Grund: alle drei Abdrücke und der Clip sofort Bit für Bit belegt, der Kern in einer
Fassung, IC kann den Port ganz streichen (34l); der Name nennt das Verfahren (angeschlagene Saite), nicht ein Instrument.
Verworfen: b (nur die Tangente als `tangentString` — der Kern später ein zweites Mal geöffnet, ohne Beleg aus der ersten
Übernahme). Kippt auf b, wenn Hackbrett und Cimbalom nie ausgeliefert werden sollen.

✅ **KL2 a** (Patrik S181): **Namen** — `upright_piano`, `honky_tonk_piano`, `electric_grand_piano` (CP-70, ohne Marke),
`clavinet_modal` (IC); das heutige `clavinet` bleibt bis nach den Hörproben (IK2-8 a): ist das Modell besser, wird es
`clavinet` und das heutige `clavinet_waveguide` (Skript für die Loops); Demo `keys_demo`. Verworfen: b (sofort
umbenennen — nimmt das Hörurteil vorweg). Kippt bei einem anderen Wunschnamen.

✅ **KL3 a** (Patrik S181): **Upright und Honky-tonk bekommen einen eigenen Körper `pleyel_p131`** — Bauplan nach Chaigne,
Cotté & Viggiano 2013 (Maße, Rippen, Holz, Steglinie aus dem Paper abgelesen, nicht geschätzt), gerechnet mit
`InstrumentBodyTool` wie der Steinway; Voraussetzung: Patrik beschafft das Paper nach `quellen/`; bis dahin `body` leer.
Der CP-70 bleibt ohne Körper (Piezo misst die Stegkraft). Die Abdrücke hängen nicht daran (FU1 a: die App faltet den
Körper an der Schicht). Grund: nur so trägt der Upright den Boden seines Instruments. Verworfen: b (leer wie IC — ein
Klang ohne Abstrahlung neben `grand_piano` mit Boden), c (`lib:steinway_d` — ein Flügelboden unter einer Mensur von
1,19 m). Kippt auf b, wenn das Paper nicht zu bekommen ist oder die Steglinie auch dort nur als Bild ohne Maße vorliegt.

✅ **KL3-1 a** (Patrik S181, Kipppunkt von KL3 a erreicht): **Upright und Honky-tonk gehen ohne Boden mit** (Ausgang
Stegkraft wie IC, `body` leer); der Körper bleibt offen mit benannter Lücke, dazu eine Recherche nach einem Upright-Bauplan
mit Maßen; gebaut wird er, sobald ein belegter Satz da ist. Befund (34i-5): Chaigne, Cotté & Viggiano 2013 geben mit
Zahlen Fläche 1,365 × 0,96 m (S. 2461), Platte 9 mm und zehn Rippen 2,1 × 2,5 cm (S. 2457), Rippenabstände (Tab. III),
Faser 131°, Balken 2 × 3,5 cm, Diskantsteg Buche 39 × 28 mm (S. 2458), Holz Tab. I, η 1,5 % (S. 2459); die Stege nur als
Bild ohne Achsen (Abb. 5 die vereinfachte Platte, Abb. 9 Foto, Abb. 10 Netz), die Stegpunkte je Taste und der Bassteg
fehlen; ebenso nur Fotos bei Boutillon & Ege 2013 (Atlas) und Ege, Boutillon & Rébillat 2013. Grund: der Körper färbt
jede Taste über ihren Stegpunkt — geraten wäre gerade dieser Teil, und eine falsche Färbung je Taste ist im Hörtest
nicht von einer richtigen zu unterscheiden. Verworfen: b (aus Abb. 5 abgelesen, Stegpunkte als Annahme — ein geflickter
Satz). Kippt auf b (als „gedachtes Instrument“ gekennzeichnet), wenn die Recherche ergebnislos bleibt und der Hörtest das
Upright ohne Boden als unbrauchbar zeigt. Die Teilschritt-Zeile 34i-5 entfällt damit bis zum Fund.

✅ **KL4 a** (Patrik S181): **Der Flügel-Kern bekommt den Umfang in der Tafel** — `noteMin`/`noteMax` in der Gruppe *Keys*
wie `bar` (KS1 a); die Flügel-Dateien tragen 21/108; für Kern-Instrumente liest die Planung den Umfang aus der Tafel,
`keyboard.range` fällt dort weg (der Block behält Pedale und `bassSustainBelow`). Grund: ein Ort für den Umfang aller Kerne
(der Kipppunkt von KS1 a ist mit dem CP-70 eingetreten). Verworfen: b (nur `keyboard.range` wie IC `Keyboard` — zwei Orte
für denselben Wert). Kippt auf b, wenn das Richten der Kurven auf 28–100 den CP-70-Abdruck aus IC verändert.

✅ **KL4-1 a** (Patrik S181, nach dem Befund in 34i-2): **Kurven werden nur auf den Umfang der Tafel gerichtet; der Umfang
des Instruments verschiebt keine Stützpunkte**, er begrenzt Spiel, Bezugsprobe und Ansicht (KS1 a berichtigt,
InstrumentCore 0.5.0). Befund: `sanitizePairs` schob jeden Stützpunkt außerhalb auf den Rand — am CP-70 (28–100) wichen
danach B an 22 von 73 Tasten bis 95 %, die Länge an 55, der Dämpfer an 62 Tasten ab, der Ton an Taste 60 um −36 dB
(Differenz gegen den Ton); gerichtet nur auf die Tafel blieben alle Abdrücke von `bar`, `membrane` und Flügel Bit für Bit
(S181 nachgerechnet), anders nur die Lage konstanter Kurven in `kalimba` und `reed_electric_piano` (Werte gleich; neu
geschrieben). Verworfen: b (Umfang nur in `keyboard.range` — der Mangel bliebe für jedes Instrument mit eigenem Umfang,
zwei Orte), c (die Kurven des CP-70 auf 28–100 abtasten — `exp(log(x))` nicht sicher bitgleich, 73 Punkte je Kurve).
Kippt, wenn das Neuschreiben andere gestimmte Werte ergibt.

✅ **TT1 a** (Patrik S181, nach dem Bild des Creators in 34i-6): **Die Tafel des Kerns `hammerString` heißt „Hammer
string“** (bis S181 „Grand piano“) — der Titel nennt das Verfahren wie bei den anderen Kernen („Bar and plate“,
„Membrane“, „Struck string“); Upright, Honky-tonk und CP-70 zeigen im Creator nicht mehr „Core · Grand piano“. Der Titel
steht nicht im Abdruck der Werte (`Klangfassung` unverändert). Verworfen: b (lassen). Kippt, wenn der Kern im Creator als
Flügel benannt sein soll.

**Teilplan 34j** (S188, Zuschnitt nach IK2-2 a, IK2-8 a, IK2-10 a, IK2-11 a, SK4 a, ZV1 a–ZV3 a; Nummern fest). Gefunden
(Befund [2026-11-11_S188_befund_ic_vorlage.md](../modellierung/zunge/2026-11-11_S188_befund_ic_vorlage.md), am Ton der
Vorlage gemessen, Bau gleich IC `zunge_Akkordeon_m69_mf`): die Vorlage stuft über den Umfang nur die Länge der Zunge
(`Reed.cpp:38–42`) und gibt jeder Taste bei gleicher Expression einen anderen Druck (Fenster je Note, `Reed.cpp:45–51`)
— Lautheit über den Umfang 15,4–28,9 LU (Akkordeon Diskant, Melodica, Mundharmonika) und 48,9–52,8 LU (Harmonium), die
Bass-Seite des Akkordeons stumm, am Harmonium die Tasten 48–57 fast stumm und die Dynamik −0,6–5,6 LU, Bend −100 Cent
ergibt +8,0 Cent; mit einem Druck für alle Tasten ist die Lautheit eben (3–5 LU), aber die Ansprechschwelle steigt mit der
Tonhöhe (F3 unter 150 Pa, A6 ab rund 1 200 Pa). IC führt einen Abdruck (`zunge_Akkordeon_m69_mf`) — die übrigen rechnet
ein Programm gegen die Vorlage wie in 34h; der Kern ruft `measure::pitch` und `attackTransient` selbst
(`Reed.cpp:109–121`), `voice` läuft auf `parallelPer` (IC: alle vier 1:41 min auf vier Threads); IC normiert mit 0,6 s
bei Expression 1 an der Mitte oberhalb der Teilung, LumiViz mit 1 s bei Stufe 0; die App gibt einem Kern eine Note, die
Stufe und feste Spurwerte am Beginn (`Instrument.cpp:2964–2969`) und nimmt die Expression danach als Pegel
(`Instrument.cpp:3067 ff.`), der Tonname trägt die Spuren schon (`Loop.cpp:644–647`); der Kern `bar` nennt `expression`
in seiner Auskunft (Bogen) und bleibt beim Pegel; die Quellen der Klasse liegen nicht unter `…\cmake\quellen`, Aufnahmen
keine; kein Name kollidiert. Die Rechenzeit ist ausgesetzt (Kühlung): die Fälle werden gebaut, die Zahlen nachgeholt.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34j-1 | Beleg aus der Vorlage: Programm mit Baubefehl unter `docs/modellierung/anbindung-ic/` (Muster `abdruck_trommel.bat`), `werte/zunge_ic.txt` — je Instrument tief/mitte/hoch bei Expression 0 / 0,5 / 1, Vibrato, Bend, Balgwechsel, Bass-Seite, die vier Bezüge, die Kurven aus `Tuning.inc` | Akkordeon m69 mf gleich IC `abdruck_msvc.txt` |
| 34j-2 | Kern `freeReed` unter `InstrumentModels/zunge/` (`lumi::core_models::reed`), Tafel „Free reed“: `Reed.cpp`, `Defaults.cpp` per Skript (Anker je genau einmal); das Messen zieht aus dem Kern (IK2-2 a): innere Größe `reedTip`, gemessen wird im Stimmer; Tafel (*Keys* mit Umfang nach KS1 a und `bassBelow`, *Reed*, *Chamber*, *Wind*, *Ranks* und *Bass ranks* als Listen, *Case*, *Tunable*, *Output*); Bezug über `normalize` (IK2-10 a — Probe gegen den IC-Bezug prüfen, IC normiert anders); Adapter Rechenweg Note, in diesem Schritt wie IC (feste Werte am Beginn) | alle Abdrücke aus 34j-1 Bit für Bit unter Release-clang und Testing-MSVC; die IC-Fälle aus `test_zunge` grün |
| 34j-3 | Stimmer `freeReed` in `InstrumentMeasure/ReedTuning` (f₀ und Fenster des Drucks je Note, IK2-11 a), Dauer gemessen | Kurven Bit für Bit gleich `Tuning.inc` für alle vier; Wächter Stimmung rot bei absichtlich veralteten Werten |
| 34j-4 | Recherche und Quellen (ZV1 a): die freien Arbeiten aus `../modellierung/zunge/ic/quellen.md` nach `…\cmake\quellen\zunge\` (Ladeliste vorher zur Freigabe), Register, `archive_index.py`; gesucht: Maße der Stimmplatten je Ton (Länge, Breite, Dicke, Aufbiegung), Basszungen (Gewichte), Kanzellen je Ton, Harmonium- und Mundharmonika-Zungen, gemessene Balg- und Atemdrücke, Einschwingzeiten, Bend nach Adachi et al.; Agenten ohne Browser; Bericht unter `../modellierung/zunge/recherche/` | Bericht mit Fundstelle je Größe (Seite, an der Abbildung gegengeprüft). **Haltepunkt:** je Instrument, ob die Quellen für die Herleitung reichen — sonst Vorlage (Kipppunkt ZV1 a) |
| 34j-5 | Herleitung am Kern aus 34j-2, ohne App: Vorgaben je Taste als Kurven, Windbereich je Instrument (ZV2 a), Basszungen, Harmonium, Bend; je Instrument jede Option gegen **alle** Zielgrößen gerechnet (spricht im Windbereich an, Lautheit über den Umfang, Stimmung über den Windbereich, Dynamik, Einschwingzeit, Amplitude über dem Druck gegen Cottingham, Lilly, Reed 1999 Abb. 2 (ZH3 a), Tonhöhe über den Druck gegen Adachi und Cottingham 1999; dazu das belegte Verhalten nach ZH1 a); Dokument `../modellierung/zunge/<Datum>_vorgaben_je_taste.md` | Entscheide je Instrument (ZV4 ff.). **Haltepunkt:** was kein Instrument trägt, wird nicht ausgeliefert, mit benannter Lücke |
| 34j-6 | Kern Rechenfassung 2 nach 34j-5: die Größen je Taste als Kurven der Tafel mit Quelle und Belegkraft, Wind nach ZV2 a (`windMin`, `windMax`; f₀ am mittleren Druck gestimmt; die Fenster als Prüfgröße), Stimmer neu; Wächter „jede Taste deckt den Windbereich“; `zunge_ic.txt` mit Vermerk neu (Journal); Messfall `LUMIVIZ_34J_MEASUREMENT=<datei.md>` mit der Messkette des Befunds S188 (Lautheit aus `AudioCore`) | die Zielgrößen aus 34j-5 am gebauten Kern wie am Prüfstand; die IC-Fälle angepasst mit Grund im Journal |
| 34j-7 | Laufender Wind (ZV3 a): der Kern liest `expression`, `vibrato` und `bellows` (Richtung 0/1, am Wechsel der Druckeinbruch) über die Zeit, `pitch` über die Kurve Ventilöffnung → Cent je Taste aus dem Stimmer, gekappt an der Grenze der Taste (ZV7 a); Stärke = Stufe mal Expression (SK4 a), die Abbildung Stufe → Stärke an der gemessenen Kurve Pegel über Druck festgelegt (Grundsatz TM1 a: eine Note bei −20 dB klingt rund 20 dB leiser, begrenzt durch die Dynamik des Instruments); `tail` aus dem Ausklang der Zunge (gemessen 31–777 ms), gegen die Messung geprüft; `CoreInfo` bekommt ein Feld für dauernde Anregung (nicht die Liste der Spuren — `bar` nennt `expression` für den Bogen), `InstrumentCore` nächste Fassung; die App gibt solchen Kernen die Spuren von Muster und Clip in den Tonauftrag und nimmt die Expression nicht mehr als Pegel. Die Spuren `bellows` im Loop erst mit 31g (wie `motor`) | konstante Spur Bit für Bit wie 34j-6; ein Crescendo am gehaltenen Ton ändert Pegel und Teiltöne; `Loop Values`, `Klangfassung` und Flügel-Bezug unverändert (kein anderer Kern betroffen) |
| 34j-8 | die `.lvinst` der Instrumente, die 34j-5 trägt — `accordion`, `harmonium`, `melodica`, `harmonica` (IK2-8 a): Schreiber `LUMIVIZ_REED_INSTRUMENTS_WRITE=1`, `InstrumentTuneTool --all --reference`, Katalog, Register und `CREDITS.md`, Pegel und `loop_werte.txt` nur neue Zeilen, `klangfassung.txt` nachgeführt, Zahlen je Art in den Tests | `Loop Level LP3 a` ohne Ausnahme; `Loop Values` nur neue Zeilen; Quellen-Wächter grün |
| 34j-9 | `free_reeds_demo.lvloop` (Crescendo über die Expression am Clip, Musette), Loops je Instrument über `make_modelled_loops.py`, Lautstärke nach LV1 a (Skript zuerst in einer Kopie); Hörliste `hoertest/listen/zunge_34j` am Hörort (je Instrument tief/mitte/hoch bei −18/−9/0, Crescendo, Vibrato, Balgwechsel, Musette gegen einen Chor, Bass-Seite), sie löst `ic/10_zunge` ab (wie LG1 a); Creator-Fall mit dem Akkordeon (Listen der Chöre, gestimmte Werte; Bild); Fall `*34j ComputeTime*` (Akkordeon, Bass-Seite und Musette) | `--liste-pruefen` 0 Fehler, 0 Hinweise; Rechenzeit ≤ 4,6 % (RZ1-1 a) nach dem Tausch der Kühlung nachgeholt |
| 34j-10 | Modul-Doku, Journal J66 ff., Konzept, Bericht der Klasse `../modellierung/zunge/README.md`, Pakete `instrumentcore` und `instrumentmodels` (nächste Fassung), Steckbrief; `klassen/10_zunge` und `werkzeuge/stimme_zunge.cpp` unter `harvest/` gelöscht | **voller Lauf** unter beiden Compilern (neuer Kern, Core und Rechenweg der App geändert; UF17-1 a) |

Prüfung je Teilschritt nach MT1 a (eng unter Release-clang, beide gebaut). Modell je Sitzung: 34j-1 bis 34j-3 und 34j-6
bis 34j-10 Opus; 34j-4 und 34j-5 Fable (Herleitung aus mehreren Quellen).

Abgeleitet: Namen nach IK2-8 a (Kern nach dem Verfahren, wie `bar`, `membrane`, `struckString`); Stärke nach SK4 a; die
Hörliste von LumiViz löst die von IC ab wie bei den Klassen 1, 4, 5 (LG1 a).

**Nicht in 34j** (gebilligt Patrik S188; in IC nicht gebaut, `../modellierung/zunge/ic/offen.md`; jede Zeile braucht Bedienung aus 31g oder eine
Quelle, die fehlt): Register als Spur (F-4 a — die Chöre stehen fest in der Tafel), Bisonorik und Bellows shake (F-3 a),
Prolongement, Expression-Register und Percussion des Harmoniums (F-7 a), Bending und Overblow der Mundharmonika über den
Vokaltrakt (F-6 a), Cassotto und Verdeck.

✅ **ZV1 a** (Patrik S188, „Alle nach Empfehlung“): **34j zieht den Kern zuerst Bit für Bit um und leitet danach die
Vorgaben je Taste mit Quellen her wie LP2 b** — Zunge (Länge, Breite, Dicke, Aufbiegung), Kanzelle und Kanal je Taste,
Basszungen, Harmonium, Bend nach Adachi. Zielgrößen je Instrument: jede Taste spricht im Windbereich an, Lautheit über den
Umfang ≤ 15 LU, Stimmung ±10 Cent, Dynamik und Einschwingzeit im Bericht; ausgeliefert wird ein Instrument erst, wenn es
sie hält; Haltepunkt nach der Recherche. Grund: der wortgleiche Umzug fällt in allen gemessenen Zielgrößen durch
(15–53 LU, halbes Akkordeon, Harmonium ohne Dynamik), die Ursache ist von der Art, die LP2 b an Wurlitzer und Kalimba
behoben hat (41,9 → 10,8 LU, 37,5 → 1,4 LU). Verworfen: b (ausliefern, was spielt, vier Ausnahmen in LP3 a — Hörlisten,
Pegel, Loops und Abdrücke zweimal, der Hörtest an bekannten Fehlern), c (nur Beleg, Herleitung als spätere Stufe — der
Kern ohne spielbares Instrument, dieselben Dateien zweimal geöffnet). Kippt auf c, wenn die Recherche für kein Instrument
Maße je Taste hergibt; auf b, wenn Patrik die Klasse vor der Herleitung hören will.

✅ **ZV2 a** (Patrik S188): **Die Stärke gibt einen Winddruck des Instruments, gleich für alle Tasten** —
p = p_min · (p_max / p_min)^Stärke, der Windbereich als belegter Wert der Tafel (Harmonium 0,2–1,5 kPa nach Puranik &
Scavone; Akkordeon und Atem aus der Recherche); f₀ wird am mittleren Druck gestimmt; die Fenster je Note bleiben
gestimmte Werte als Prüfgröße, ein Wächter meldet jede Taste, deren Fenster den Windbereich nicht deckt. Berichtigt IC
F-2 a („Weg über den Tonumfang“). Grund: ein Balg hat einen Druck (IC F-5 a); die Gegenprobe zeigt bei gleichem Druck
3–5 LU über den Umfang, wo die Zungen ansprechen, gegen 22–26 LU mit dem Fenster je Note (F3 283 Pa, A6 2 934 Pa bei
derselben Expression). Verworfen: b (Fenster je Note wie IC — jede Diskanttaste spricht an, aber mit Drücken bis 4,5 kPa,
die kein Balg liefert). Kippt auf b, wenn sich keine Zungenmaße finden, mit denen alle Tasten eines Instruments über
seinen Windbereich ansprechen.

✅ **ZV3 a** (Patrik S188): **34j baut den laufenden Wind** — der Kern liest Expression, Vibrato und die Balgrichtung als
Kurven über die Zeit; die App gibt einem Kern mit dauernder Anregung die Spuren von Muster und Clip in den Tonauftrag
und nimmt die Expression dann nicht mehr als Pegel; mit konstanter Spur bleibt der Ton Bit für Bit gleich; 34m nutzt
denselben Weg. Grund: SK4 a — bei dauernder Anregung ist die Expression die Stärke der Anregung, und der Balg ist am
Akkordeon die einzige Quelle der Dynamik; die Zunge ist der einfachere erste Fall (kein Rohr, keine Kette). Verworfen: b
(feste Werte am Beginn der Note, laufend erst mit 34m — Hörliste, Demo und Töne der Zunge entstünden in 34m neu). Kippt
auf b, wenn das Blech einen anderen Weg braucht als Spuren im Tonauftrag (Rechenweg Kette), sodass die App-Seite zweimal
gebaut würde.

**34j-4 erledigt (S190).** Quellenlage:
[2026-11-11_S190_quellenlage_34j-4.md](../modellierung/zunge/2026-11-11_S190_quellenlage_34j-4.md) — 28 Arbeiten unter
`…\cmake\quellen\zunge\` (`LADELISTE.tsv` dort), drei Agentenberichte unter `../modellierung/zunge/recherche/`; eine
Maßtabelle je Ton gibt es öffentlich für kein Instrument der Klasse. (In der Sitzung hießen die fünf Entscheide LL1, LL2,
HP1–HP3; diese Kürzel waren vergeben, sie sind hier als ZQ1, ZQ2, ZH1–ZH3 geführt.)

✅ **ZQ1 a** (Patrik S190): **Die elf Arbeiten, an denen IC am 26.10.2026 gelesen hat, kommen aus dem Cache jener
Sitzung in die Ablage**, mit sha256 und dem Fundort aus `ic/quellen.md`; neu geladen wird nur, was dort fehlt. Grund: die
Seitenangaben der IC-Berichte gelten für genau diese Bytes. Verworfen: b (alles neu laden — eine getauschte Fassung
verschöbe die Seiten, cs.bu.edu war im Oktober gesperrt). Kippt auf b je Datei, wenn eine Kopie unvollständig ist.

✅ **ZQ2 a** (Patrik S190): **Alle 16 von den Agenten genannten Arbeiten werden abgelegt**, auch die nachrangigen.
Grund: jeder Beleg der Berichte soll an einer abgelegten Datei nachprüfbar sein, die Fundorte sind unsicher. Verworfen:
b (nur was eine Vorgabe trägt). Milne 1930 wird nicht abgelegt (nicht gemeinfrei, archive.org nur Ausleihe).

✅ **ZH1 a** (Patrik S190, Haltepunkt 34j-4): **34j-5 leitet die Vorgaben je Taste für Akkordeon, Harmonium und
Mundharmonika aus den Ankern und der Schwellentheorie her.** Jeder Wert der Tafel trägt seine Belegkraft: *gemessen*
(Anker mit Quelle), *abgeleitet* (Kurve durch die Anker, Skalierung nach Fletcher 1993) oder *Annahme* (Windbereich des
Akkordeons, Atemdruck — nirgends gemessen gefunden). Geprüft wird am Kern gegen das belegte Verhalten: Schwelle rund
0,2 kPa an tiefen Harmoniumzungen, Tonhöhe −16 bis −24 Cent/kPa im Spielbereich, Zungen ab C6 ersticken nie,
Einschwingzeit A4 60–90 ms mit dem Finger; dazu die Zielgrößen aus ZV1 a. Was sie nicht hält, wird nicht ausgeliefert
(Haltepunkt 34j-5). Richter 1985 steht in `../Bibliothek_offen.md`; kommt das Buch, werden abgeleitete Werte daran
geprüft. Grund: die Recherche gibt keine Tabelle, aber prüfbare Zielgrößen — eine Herleitung, die Schwelle, Tonhöhe über
dem Druck, Ersticken und Einschwingzeit zugleich trifft, ist an mehr Messungen gebunden als die Vorlage. Berichtigt den
Kipppunkt von ZV1 a („kippt auf c, wenn die Recherche für kein Instrument Maße je Taste hergibt“): Anker und geprüftes
Verhalten genügen für den Eintritt in 34j-5. Verworfen: b (anhalten bis Richter oder eine Vermessung — der Kern ohne
spielbares Instrument, Zugang zur Bibliothek frühestens Frühling 2027), c (Patrik vermisst einen Stimmstock — bleibt
möglich, gemessene Werte ersetzen abgeleitete). Kippt auf c, wenn vor 34j-5 ein Stimmstock vermessen wird; auf b, wenn
sich in 34j-5 für kein Instrument eine Skalierung findet, die alle Zielgrößen hält.

✅ **ZH2 a** (Patrik S190): **Die Melodica wird mit derselben Skalierung hergeleitet wie das Akkordeon** (Umfang F3–C6,
Atemdruck als Annahme); alle ihre Werte tragen die Belegkraft *Annahme*, der Katalog nennt sie „ungemessen“ (wie IC
Z-1 a, T8 a); ausgeliefert wird sie nur, wenn sie die Zielgrößen hält. Grund: zur Melodica fand sich keine Fachquelle
und keine Messung; die Zunge hat dieselbe Bauart wie am Akkordeon. Verworfen: b (nicht bauen, Lücke benennen), c
(Patrik vermisst eine Melodica — bleibt möglich). Kippt auf c, wenn eine zur Hand ist.

✅ **ZH3 a** (Patrik S190): **Zielgröße Amplitude in 34j-5: die Spitze über dem Druck gegen Cottingham, Lilly, Reed
1999, Abb. 2** — rascher Anstieg an der Schwelle, danach fast konstant, Größenordnung 3–4 % der Länge an tiefen
Harmoniumzungen; die 15 % (Cottingham 2011, Braasch & Cottingham 2023, ohne Messkurve) bleiben als Obergrenze der
Plausibilität im Bericht. Grund: eine Zielgröße hängt an einer Messung; die 5–11 % der Vorlage sind damit kein Mangel.
Verworfen: b (15 % bleiben), c (keine Zielgröße). Kippt auf b, wenn eine Quelle eine Messkurve mit rund 15 % für
Akkordeonzungen liefert.

**34j-5 gerechnet (S190).** Herleitung und Zahlen:
[2026-11-11_S190_vorgaben_je_taste.md](../modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md), Prüfstand unter
`../modellierung/zunge/proben/` (rechnet Bit für Bit wie der Kern). Schließdruck = Masse je Fläche · ω₀² · Aufbiegung,
Schwelle bestenfalls 2ζ mal Schließdruck; mit Gesetzen je Taste sprechen alle vier Instrumente auf jeder Taste über
ihren Windbereich an (Akkordeon Diskant 41 / 41 / 41, Lautheit über den Umfang 2,4 / 1,7 / 4,1 LU; Harmonium
42 / 42 / 42; Mundharmonika 37 / 37 / 37; Melodica 32 / 32 / 32; Bass 8′ 23 / 24 / 24).

✅ **ZV4 a** (Patrik S190): **Der Kern behält seine Gleichungen; Rechenfassung 2 ändert die Vorgaben** — die Größen je
Taste als Kurven der Tafel (Länge, Breite, Masse je Fläche, Aufbiegung, Seitenspalt, Dämpfung, Kanal, Ventil,
Kanzelle) mit Belegkraft je Wert. Das Modell nach Adachi u. a. 2026 (Gl. 2–7) bleibt Prüfgröße an C4 im Prüfstand.
Grund: nachgebaut trifft es seine veröffentlichten Zahlen (265,17 gegen 265,1 Hz, 261,65 gegen 261,7 Hz, 1,68 gegen
rund 1,6 mm), über den Umfang aber spricht es mit der veröffentlichten Trägheit bei 0 / 6 / 6 von 15 Tasten an
(Endwert erst nach 2–3 s; gemessen an A4 60–90 ms), und mit vierfacher Trägheit wächst die Amplitude bis 160 % der
Zungenlänge — es hat keinen Begrenzer. Die Kern-Form: 15 / 15 / 15, 70–95 ms, 1–5 % der Länge. Verworfen: b (Adachis
Gleichungen im Kern). Kippt auf b, wenn sich für die Adachi-Form eine belegte Begrenzung der Amplitude findet (etwa
die Plattendicke).

✅ **ZV5 a** (Patrik S190): **Die Tonhöhe folgt dem Druck wie gemessen** (Satz D3: Ventil 6 mm² an C4, über den Umfang
gestuft; an C4 −11 Cent/kPa gegen −16 gemessen, Harmonium C3 −22 gegen rund −24). Die Zielgröße Stimmung aus ZV1 a
lautet damit: **±10 Cent am mittleren Druck über alle Tasten**; die Abweichung über den Windbereich ist eine
Berichtsgröße mit der Messung als Bezug (Akkordeon +4,8 … −16,7 Cent, Harmonium +4,9 … −24,0 Cent). Grund: das
Sinken mit dem Balgdruck ist an zwei Instrumenten gemessen und trägt den Bend über die halb gedrückte Taste; alle
Tasten sinken gemeinsam (ein Balg, ZV2 a). Verworfen: b (halbe Steigung, ohne Beleg), c (±10 Cent über den ganzen
Windbereich, Ventil offen — die Tonhöhe über dem Druck als Lücke, der Bend ohne Mechanismus). Kippt auf c, wenn die
Verstimmung bei ff im Zusammenspiel stört.

✅ **ZV6 a** (Patrik S190): **Die Bass-Seite des Akkordeons klingt in 8′ und 4′** (`bassCourses` {0; 1,0} und {+12; 0,7}
statt 16′ und 8′), die tiefste Zunge ist F1; Tasten und Teilung bleiben. Grund: der 16′ von F1 läge bei 21,8 Hz, die
tiefste echte Zunge um E1; im Prüfstand sprechen die Zungen F0–E1 bei 200 Pa nicht an (0 von 5), die der Lage 8′
23 / 24 / 24, die 4′-Lage liegt im Diskantgesetz. Verworfen: b (16′ bleibt, Wind ab 300 Pa — der Windbereich des
Diskants ohne Beleg enger), c (Tasten eine Oktave hinauf — die Teilung rückt in den Diskant). Kippt auf b, wenn eine
Quelle Zungen unter E1 belegt.

✅ **ZV7 a** (Patrik S190): **34j-7 baut den Bend über das Ventil für Akkordeon und Melodica.** Der Stimmer (34j-6)
misst je Taste am mittleren Druck die Kurve Ventilöffnung → Cent und ihre Grenze (letzte Öffnung, bei der die Zunge
anspricht) und legt beide als gestimmte Werte ab; der Kern bildet die Spur `pitch` über diese Kurve ab und kappt an
der Grenze der Taste (SK3 a: die Grenze trägt das Instrument); `bendLimitCent` als fester Wert entfällt, ebenso die
Abbildung der Vorlage (−100 Cent → 1 % der Öffnung). Dass der Bend bei höherem Druck tiefer wird, bleibt. Grund: mit
dem Ventilgesetz aus ZV5 a verhält sich der Bend wie gemessen — bei 566 Pa bis −33 Cent an F3, −25 an C♯4, −9 an A4,
ab C♯6 keiner; bei 1 600 Pa bis rund −50 Cent (Spieler 10–35 Cent, mit Balg tiefer, ab C6 kein Bend). Verworfen: b
(Bend in 34j ungebaut), c (Eigenfrequenz unmittelbar verschieben — ein Bend ohne Pegelabfall und Klangänderung).
Kippt auf b, wenn die Kurve je Taste am gebauten Kern nicht eindeutig umkehrbar ist (am Prüfstand an sechs Tasten und
sieben Öffnungen monoton).

✅ **ZV8 a** (Patrik S191): **Der Stimmer legt den Bend je Taste auf dem Raster 2^(−1/4) mit der Grenze ab** — gestimmte
Kurven `bendStep1` … `bendStep7` (Cent gegen offen am mittleren Druck bei den Öffnungen 0,84 … 0,30; unter der Grenze
der Taste ihr Wert) und `bendLimitOpening`, `bendLimitCent` (die kleinste Öffnung, die noch anspricht, auf 1 %
eingegabelt, und die Tonhöhe dort); dazwischen linear in ln(Öffnung). Grund: gegen ein Raster 2^(−1/8) liegt der größte
Fehler bei 2,0 Cent (Raster 0,7 / 0,5 / 0,35 mit Grenze: 4,3 Cent an F3–F♯3; nur die Grenze: 14,9 Cent); die Grenze
liegt an F3 bei Öffnung 0,26 und −60 Cent, an A4 bei 0,375 und −15 Cent, ab C♯6 gibt es keinen Bend. Verworfen: b
(fünf Kurven, doppelter Fehler im Bass), c (nur die Grenze). Kippt auf b, wenn die Hörprobe in 34j-9 4 Cent im Bend
nicht hören lässt und neun Kurven im Creator unhandlich sind.

✅ **ZV9 a** (Patrik S191): **`pitch` wirkt schon in 34j-6** — am Beginn der Note über die gestimmte Kurve der gespielten
Taste (`valveForCent`: nur abwärts, gekappt an der Grenze), dieselbe Öffnung für alle Zungen der Taste; 34j-7 macht
daraus einen Verlauf. Grund: kein Zwischenstand, in dem die Auskunft eine Spur nennt, die nichts tut; Umkehrung und
Grenze werden geprüft, wo die Kurve entsteht. Verworfen: b (`pitch` erst mit 34j-7). Kippt auf b, wenn 34j-7 für den
laufenden Bend eine andere Größe braucht als Cent am Beginn.

**34j-7 erledigt (S191, S192):** der laufende Wind (S191) — der Kern liest `expression`, `pitch`, `vibrato` und `bellows`
über die Zeit (eine konstante Spur rechnet Bit für Bit wie der feste Wert), `CoreInfo::continuousExcitation`, die App gibt
einem solchen Kern Expression (Muster mal Clip), Pitch und Vibrato als Spuren und legt die Expression nicht als Pegel
hinter den Ton. Gemessen (Messfall `LUMIVIZ_34J_MEASUREMENT` in `test_InstrumentModelsReed`): Dynamik Stärke 0 → 1 15–18 LU,
Ausklang bis −60 dB 55–4 570 ms, Bend über die Spur −19,9 Cent in der Mitte des Winds. Dazu (S192, Journal J72): ZV10 a
— der Stimmer misst je Taste `strengthAtLevel2` … `strengthAtLevel20` am ganzen Ton (Raster 0,05, eingegabelt auf
0,05 LU; `measureDynamics`), der Adapter setzt Stärke = `strengthAt(Step)` · Expression; am Ton nachgemessen trifft eine
Note bei −x dB ihr Ziel auf 1,79 LU (Akkordeon), 0,27 (Harmonium), 1,84 (Melodica), 0,28 (Mundharmonika) — der Fehler
liegt zwischen den Stufen, die Stützpunkte treffen auf 0,05 LU. ZV11 a nach ZV13 a — `releaseTime` je Taste
(`measureTail`), `tail` liest ihn: Akkordeon 190–4 575 ms, Harmonium 845–1 110, Melodica 310–1 525,
Mundharmonika 60–340. Das Stimmen aller vier dauert 41 s (vorher 13 s). Messung
[`proben/2026-11-12_S192_messung_34j7.md`](../modellierung/zunge/proben/2026-11-12_S192_messung_34j7.md). ZV12 a danach
untersucht, ZV14 a (unten).

✅ **ZV10 a** (Patrik S191, „alle nach Empfehlung“; **seit S272 mit BD3 a:** unter der Dynamik der Taste Stärke 0 und der
Rest als Pegel, letzte Stützstelle (−Dynamik, 0), Kurve `dynamicRange` — siehe 34m-8): **Die Stufe setzt die Stärke je Taste an ihrer gemessenen Kurve** —
gestimmte Kurven `strengthAtLevel2` … `strengthAtLevel20` (die Stärke, bei der die Taste 2, 4 … 20 dB leiser klingt als
bei voller Stärke; unter ihrer Dynamik 0), dazwischen linear; Stärke = diese Stärke mal Expression (SK4 a). Grund: am Ton
nachgemessen größter Fehler gegen TM1 a 1,8 LU (Akkordeon, Melodica), 0,3 LU (Harmonium, Mundharmonika); an der
mittleren Kurve 2,9 / 0,6 LU, an der Geraden 1 + Stufe/Dynamik 4,4 / 0,9 LU. Verworfen: b (mittlere Kurve), c (Gerade).
Kippt auf b, wenn ZV12 zeigt, dass der Anstieg des Pegels unter voller Stärke ein Fehler des Modells ist und die Kurven
danach über alle Tasten gleich laufen.

✅ **ZV11 a** (Patrik S191): **Der Nachklang ist eine gestimmte Kurve je Taste** (`releaseTime`): am Kern bei `windMin`
bis −60 dB unter dem gehaltenen Ton gemessen (dort klingt die Zunge am längsten, 1,03–1,50 mal die Mitte). Grund: nichts
wird abgeschnitten (fest 1 s schneidet 30 von 65 Akkordeon- und 5 von 32 Melodicatasten ab, Akkordeon tief bis 4,6 s), und
kein Ausklang wird umsonst gerechnet — die Formel 6,9/(ζω₀) überschätzt um das 1,2- bis 2,9-Fache (die Dämpfung durch die
Strömung fehlt ihr; im Bass 8,3 s). Verworfen: b (Formel wie `bar`, `membrane`), c (fest 1 s). Kippt auf b, wenn die
Messung bei `windMin` an langsam ansprechenden Tasten (F1) unstet ist.

✅ **ZV12 a** (Patrik S191): **Der Befund „lauter wird dunkler“ wird nach ZV10 und ZV11, vor 34j-8 untersucht** — Spektren
über dem Blasdruck in den Quellen (Cottingham 2011, Braasch & Cottingham 2023, Tarnopolsky u. a. 2000) und am Kern die
Ursache; Vorlage mit Optionen. Befund: der Schwerpunkt der Teiltöne 1–20 wird von Stärke 0 auf 1 nur an einem Teil der
Tasten heller (Akkordeon 10 von 17, Verhältnis 0,49–2,05; Harmonium 4 von 11; Melodica 1 von 8; Mundharmonika 4 von 10;
Melodica A4 im Crescendo 1 394 → 895 Hz). Grund: 34j-8 liefert Instrumente, Pegel, Loops und Abdrücke aus — ist die
Klangfarbe über dem Druck falsch, entstünde alles zweimal (wie S187). Verworfen: b (in der Hörprobe 34j-9). Kippt auf b,
wenn die Quellen keine Spektren über dem Druck hergeben.

✅ **ZV13 a** (Patrik S192): **`releaseTime` ist je Taste der längste Ausklang über die Haltedauern 0,1 / 0,25 / 0,5 / 1 /
2 / 4 s und die Stärken 0 / 0,5 / 1, gemessen bis jeder 5-ms-Block 60 dB unter dem lautesten Block derselben Note
bleibt** (präzisiert ZV11 a, das die Haltedauer offen ließ). Befund beim Bau: mit 1 s Halten bei Stärke 0 und dem
gehaltenen Ton als Bezug klingen andere Haltedauern länger — Akkordeon bis 1,27-fach / +110 ms (0,25 s, Stärke 0; die
tiefen Zungen wachsen bei `windMin` über 1 s hinaus), die anderen bis +30 ms; gegen den eigenen gehaltenen Ton bis
1,79-fach, gegen den eingeschwungenen gleicher Stärke bis 1,32-fach. Grund: nur so wird bei keiner gemessenen Haltedauer und
Stärke etwas abgeschnitten, und die Lesart ist auch für eine Note eindeutig, die nur aus dem Einschwingen besteht; über
alle Tasten wird etwa gleich viel Nachklang gerechnet (Akkordeon 46,7 gegen 48,3 s, die anderen 0,99–1,03-fach); der
Stimmer misst 18 Ausklänge je Taste. Verworfen: b (ZV11 a wie gebaut, bis 110 ms abgeschnitten), c (Formel 6,9/(ζω₀),
1,3–2,1-fach Nachklang und an einer Akkordeontaste zu kurz). Kippt auf b, wenn Haltedauern über 4 s beim Akkordeon
deutlich länger ausklingen (von 2 auf 4 s 1,18 → 1,16).

**ZV12 a erledigt (S192):** der Befund „lauter wird dunkler“ war größtenteils ein Fehler der Messung — S191 las die
Teiltöne an der Sollfrequenz der Taste, die Tonhöhe folgt aber dem Druck (ZV5 a, bei ff bis −24 Cent), bei ff fielen die
hohen Teiltöne aus dem Fenster. An der gemessenen Tonhöhe wird der Ton mit dem Wind heller: Harmonium 11 von 11,
Mundharmonika 10 von 10, Melodica 6 von 8, Akkordeon (ganzer Ton) 12 von 17. Rest: Akkordeon E3–A3 und Melodica F3–A3
0,77–0,98-fach dunkler — dort drosselt das Ventil (ZV5 a), die Amplitude bleibt oder fällt (Ventil × 4: 1,15–1,23-fach
heller). Quellen: kein gemessenes Spektrum des Schalls über dem Druck in den 28 Arbeiten; die Zungenbewegung wird mit dem
Druck obertonreicher (Puranik & Scavone 2023, gedr. S. 1810–1811), die Amplitude von Harmoniumzungen bleibt fast gleich
und fällt oben um rund 15 % (Cottingham u. a. 1999). Befund
[`../modellierung/zunge/2026-11-12_S192_zv12_klangfarbe_ueber_druck.md`](../modellierung/zunge/2026-11-12_S192_zv12_klangfarbe_ueber_druck.md),
Messung `proben/2026-11-12_S192_messung_zv12.md`, Agentenbericht `recherche/2026-11-12_S192_klangfarbe_ueber_druck.md`.

✅ **ZV14 a** (Patrik S192): **Der Kern bleibt; die Messung liest die Teiltöne an der gemessenen Tonhöhe** (Messfall
`LUMIVIZ_34J_MEASUREMENT`, `LUMIVIZ_ZV12_MEASUREMENT`, der Crescendo-Fall in `test_LoopReed` prüft „heller“ an der Melodica A4:
1,08-fach). Der Rest am unteren Diskant und die Amplitude des Harmoniums über dem Druck (im Kern 1,5- bis 2-fach,
gemessen fast gleich) stehen als Befund in den Offenen Punkten, zu prüfen in der Hörprobe 34j-9; weiter mit 34j-8. Grund:
a liegt an allen gemessenen Zielgrößen am nächsten (Tonhöhe über dem Druck, Amplitude im unteren Diskant, Richtung
„heller“ an 39 von 46 Tasten); a legt nichts fest, was ein späterer Befund nicht neu stimmen kann. Verworfen: b (Ventil im
unteren Diskant × 4 — heller, aber die Tonhöhe fiele über den Wind nur noch 3–5 statt 17 Cent, die Amplitude wüchse um
70–130 %), c (vor 34j-8 Ricot u. a. 2005, Koopman & Cottingham 1997, Llanos-Vázquez u. a. 2014 laden). Kippt auf c, wenn die
Klangfarbe des unteren Diskants vor dem Ausliefern belegt sein soll; auf b, wenn eine dieser Quellen am Schall „heller über
den ganzen Umfang“ misst.

**34j-8 erledigt (S192, Journal J73):** `accordion`, `harmonium`, `melodica`, `harmonica` unter `asset/loop/instruments/`,
geschrieben vom Programm (`test_LoopReed`, `LUMIVIZ_REED_INSTRUMENTS_WRITE=1`), gestimmt und normiert mit
`InstrumentTuneTool --all --reference` (Stimmung und Bezug Bit für Bit wie `werte/zunge_ic.txt`; der neue Wächter
„Loop Zunge 34j-8“ bindet beides an die Datei); ohne Pedale; Art nach dem Aufbau (mit Balg und Tastatur *keys*, geblasen
*wind*); Pegel −12,4 / −10,7 / −8,7 / −13,8 LUFS bei 1,0 → 0,8904 / 0,7348 / 0,5814 / 1,0457 (alt = neu); `LP3 a` ohne
Ausnahme (über den Umfang 4,3 / 3,7 / 4,2 / 0,9 LU); `loop_werte.txt` und `klangfassung.txt` je zwölf neue Zeilen, keine
alte geändert; zehn Zeilen mehr in `CREDITS.md`. Die Fälle der App in `test_LoopReed` spielen jetzt die Dateien. Der
Quellen-Wächter vergleicht jede Kern-Datei mit ihrer eigenen Vorlage (bis S192 nur Trommel, Stab, Hammer — die übrigen
mit der ersten Vorlage der Tafel; jetzt auch `struckString` und `freeReed`). Genres bekommen die vier mit ihren Loops in
34j-9.

**34j-9 erledigt (S192, Journal J74):** `free_reeds_demo.lvloop` (`asset/loop/make_reed_loops.py`; Folk, 104 bpm,
Am – Dm – E – Am zweimal; das Akkordeon mit Melodie und Bass-Seite, das Harmonium mit dem Crescendo über die Expression am
Clip 0,3 → 1 über sechs Takte, danach Melodica und Mundharmonika) und je Instrument ein Loop der Nuancen über
`make_modelled_loops.py` (Spielweisen als feste Spuren: *Vibrato* an allen vier, *Pallet half closed* an Akkordeon und
Melodica; Balgwechsel und Bend als Verlauf erst mit 31g); alle bestehenden Loops Bit für Bit gleich (in einer Kopie
geprüft). Lautstärke nach LV1 a: alle fünf 1,0 (Spitze −5,4 … −8,6 dBFS); `loop_werte.txt` fünf neue Zeilen, in
`klangfassung.txt` nur die Abdrücke der vier Instrumente neu (das Genre Folk steht in der Datei, die Werte gleich). Das
Ensemble bleibt bei den Instrumenten bis 34i. Hörliste `zunge_34j` am Hörort und unter `hoertest/listen/` (53 Klänge, 51
Punkte: je Instrument tief / mitte / hoch bei −18 / −9 / 0, Crescendo und Vibrato, die Befunde ZV14 a als Crescendo an G3,
Balgwechsel über den Kern, Bass-Seite, Musette gegen einen Chor; `--liste-pruefen` 0 Fehler, 0 Hinweise); sie löst IC
`10_zunge` ab (aus dem Repo entfernt, am Hörort `abgeloest.txt`). Creator-Fall „Instrument-Creator 34j-9“ (Akkordeon: Core
und Level, Chöre und Bass-Seite als Listen, 21 gestimmte Kurven, Save as Bit für Bit; Bild `_accordion`). Fall
`*34j-9 ComputeTime*` meldet nur Zahlen: unter Drosselung gemessen 1,25–1,27 % am Akkordeon (Musette, Bass-Seite, F1),
0,63 % an den drei übrigen, 0,43 × Flügel — die Prüfung gegen 4,6 % (RZ1-1 a) wird nach dem Tausch der Kühlung nachgeholt.

**34j-10 erledigt (S192, Journal J75) — Stufe 34j fertig:** Modul-Doku `InstrumentModels.md` 0.7.0 (die Zunge; dazu
der Hammer seit S187 und der Kopf, der seit S183 auf 0.5.0 stand), `InstrumentCore.md` 0.5.0 (`continuousExcitation`),
`InstrumentMeasure.md` 0.4.0 (`ReedTuning`); Bibliotheken in `Solution.json` `InstrumentCore` 0.6.0, `InstrumentModels`
0.7.0 (stand seit S183 auf 0.5.0), `InstrumentMeasure` 0.4.0; Quellpakete `instrumentcore-v0.6.0`,
`instrumentmodels-v0.7.0`, `instrumentmeasure-v0.4.0` (Summen gut, jede Datei LF, Zunge und Modul-Doku darin — die ersten
seit 34g); Bericht der Klasse `../modellierung/zunge/README.md`; `klassen/10_zunge` und `werkzeuge/stimme_zunge.cpp` unter
`harvest/` gelöscht (zuletzt im Commit `6e9f4756`, die Belege `abdruck_zunge.bat` und S188 nennen ihn). **Voller Lauf**
1888 / 1888, 0 Skips unter Release-clang (802 s) und Testing-MSVC (752 s).

**Teilplan 34k** (S193, Zuschnitt nach IK2-2 a, IK2-3 a, IK2-8 a, IK2-11 a, KB1 a, F-K1 a, UF9 a, GZ1 a–GZ4 a, GZ1-1 a;
Nummern fest). Gefunden — Befund [2026-11-12_S192_befund_ic_vorlage.md](../modellierung/gezupfte-saite/2026-11-12_S192_befund_ic_vorlage.md)
und Gegenprobe [2026-11-12_S193_gegenprobe_ursachen.md](../modellierung/gezupfte-saite/2026-11-12_S193_gegenprobe_ursachen.md),
beide am Ton der Vorlage gemessen (Bau gleich IC `abdruck_msvc.txt`):

- **Lautheit:** keines der fünf hält `LP3 a` (Cembalo 36,1, Harfe 26,3, Laute 20,0, Gitarre 19,4, Oud 18,6 LU über den
  Umfang, Sprünge bis 21,8 LU). Zwei Ursachen im Rechengesetz, nicht in den Werten je Taste: **U1** der Zupf ist ein
  Kraftstoß fester Dauer (`Pluck.cpp:147`, `stossS` 2–4 ms, erste Nullstelle bei 500–1000 Hz); **U2** der Steg trägt 5–10
  scharfe Moden, die Annahmen sind (`Defaults.cpp:92–93, 117, 147, 165, 178`). Mit Stoß = ¼ Periode und einem glatten
  Prüfsteg fallen die Sprünge auf 1,9–4,2 LU; übrig bleibt ein glatter Anstieg von rund 1 LU je kleine Terz (gleiche Kraft
  je Taste, Ausgang = abgeleitete Stegschnelle, `Pluck.cpp:187`).
- **Saiten:** die Vorlage rechnet jede Note als eigene leere Saite (Gitarre 650 mm und 70 N für alle Noten);
  `ZupfAnschlag` kennt Note, Stärke, Haltedauer, *laissez vibrer*, Lautenzug, Polarisation — keine Saite, keinen Bund,
  keine Anschlagrichtung. Der Tastenstoß des Cembalos ist stumm (`Pluck.cpp:194`, Faktor 1e-4).
- **Mitschwingen:** Saiten und Steg sind linear — Clip mit zwei Noten minus Summe der Einzelnoten −184,4 dB (frei), mit
  Dämpfen 53 dB unter dem Ton. Je Note: Gitarre mit sechs leeren Saiten 1,1–1,3 % der Echtzeit, Harfe mit allen 47 Saiten
  9,4–9,9 %, mit Oktaven, Quinten, Quarten (18–20 Saiten) 3,7–4,9 % bei höchstens 2,2 dB im Nachklang und 2,1 LU an der
  Note neben „alle“. Die Saiten am Steg ändern die Lautheit der Note selbst (bis −8,1 LU). Alles unter Drosselung und an
  den Stegmoden der Vorlage gemessen.
- **App:** alle Kerne melden Rechenweg „Note“, die App baut `core_models::singleNote` (`Instrument.cpp:3027`); einen Clip-Weg
  gibt es nicht. `ToneJob` trägt schon `pitch`, `vibrato` und `glides`. Die **Planung** der Spielweisen (Saitensatz,
  Akkorde, Griffbilder, Tabs, Saitenwahl, Strum) hängt am Instrument (`instrument.saiten`: `StringPlan.cpp:131`,
  `Chord.cpp:390`, `InstrumentEditor.cpp`), ihr **Klang** (Saite, Bund, Up/Down, Palm mute, Harmonic, Tapping, Bend,
  Slide, Legato) nur an der Saiten-Schicht (`Instrument.cpp:3046` ff.). Kein Kern-Instrument trägt heute einen Saitensatz
  — ob die Planung damit ohne Änderung läuft, ist nicht getestet.
- **Körper:** `bodyImpulseResponse` (`Instrument.cpp:3232`) gibt es für Parlor und Classical, kein Kern-Pfad ruft sie; der
  Kern-Pfad faltet nur `.lvinstbody` (`:3037`). `InstrumentBody` rechnet Moden mit Wert am Stegpunkt, Verlustfaktor und
  Abstrahlgewicht (`Evaluation.hpp:156–165`) und den statistischen Teil, keinen Luftraum; die IC-Fassung des Luftraums
  liegt unter `harvest/instruments-calculation/rechnung/gemeinsam/Koerper.hpp:66–104`.
- **Namen und Quellen:** `guitar`, `nylon_guitar` (Extended KS, 7 und 5 Loops) und `harp` (Sample) sind vergeben;
  `harpsichord`, `concert_harp`, `lute`, `oud`, `classical_guitar` frei. In der Ablage `…\cmake\quellen\gezupfte-saite\`
  liegen Bader 2025 (Dulcken), Chadefaux 2013, Mores, Wright 1996; Aufnahmen im Archiv (Iowa MIS Gitarre, Mores 2021,
  VCSL). Dünn: Mensuren (Taskin nach Di Veroli nur an den C-Tönen), Harfen-Saitentabellen nicht gefunden, Le Carrou
  (Dissertation) ungelesen, Abdallah 2026 (Oud) ungeladen. YIN springt bei schwachem Grundton auf Teiltonverhältnisse
  (Befund S192). Die Rechenzeit ist ausgesetzt (Kühlung): die Fälle werden gebaut, die Zahlen nachgeholt.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34k-1 | Beleg aus der Vorlage: Programm mit Baubefehl `docs/modellierung/anbindung-ic/abdruck_zupf.bat` (Muster `abdruck_zunge.bat`; MSVC `/MD`), `werte/zupf_ic.txt` — je Instrument tief/mitte/hoch bei Stärke 0,2 / 0,5 / 1, *laissez vibrer*, Lautenzug, Doppelchor, Polarisation, Tastenstoß, je ein Clip mit Mitschwingen (Gitarre, Harfe; eine Pedalstellung ungleich C-Dur), die Bezüge, die gestimmten Laufzeitfaktoren aus `voice` | die drei IC-Abdrücke gleich `abdruck_msvc.txt` |
| 34k-2 | Kern `pluckedString` unter `InstrumentModels/zupf/` (`lumi::core_models::pluck`), Tafel „Plucked string“: `Pluck.cpp`, `Defaults.cpp`, `Pedals.cpp` per Skript (Anker je genau einmal); die fünf Vorlagen in `templates()` ohne Datei (wie KL1 a); das Messen zieht aus dem Kern (IK2-2 a); `computePluckClip` zieht als Funktion des Kerns mit (Bezug für die Tests, GZ3 a); Tafel (*Keys* mit Umfang nach KS1 a, *String*, *Pluck*, *Bridge* als Liste der Stegmoden, *Courses*, *Sympathetic strings*, *Tunable*, *Output*); Bezug über `normalize` (Probe gegen den IC-Bezug prüfen); Adapter Rechenweg Note wie IC, ohne Mitschwingen; `clang-cl` mit `/clang:-ffp-contract=off` | alle Abdrücke aus 34k-1 Bit für Bit unter Release-clang und Testing-MSVC; die IC-Fälle aus `test_zupf` grün; `Loop Values`, `Klangfassung` unverändert |
| 34k-3 | Stimmer `pluckedString` in `InstrumentMeasure/PluckTuning` (Laufzeitfaktor je Note, IK2-11 a), Dauer gemessen; dazu eine **zweite, unabhängige Tonhöhenmessung** für die Prüfung ±10 Cent (Grundton aus den Teiltönen an der gemessenen Tonhöhe, nicht YIN allein — Befund S192), an synthetischen Tönen mit schwachem Grundton geprüft | Kurven Bit für Bit gleich der Vorlage für alle fünf; Wächter Stimmung rot bei absichtlich veralteten Werten; die zweite Messung an einem Ton ohne Grundton auf ±1 Cent |
| 34k-4 | Recherche und Quellen (GZ2 a, GZ4 a): Ladeliste vorher zur Freigabe, Ablage `…\cmake\quellen\gezupfte-saite\`, Register, `archive_index.py`; Patrik um Ablage und Archiv bitten. Gesucht je Instrument: **Saiten** (Länge, Durchmesser, Werkstoff, Zug je Taste bzw. je Saite; Cembalo Zupfpunkt je Taste und Register; Harfe Saitentabelle eines Konzertmodells; Laute und Oud Chöre, Stimmung, Mensur; Gitarre Saitensatz mit Zug je Saite); **Zupf** (Auslenkung, Ablösegeschwindigkeit, Zupfstelle, Breite von Finger, Plektrum, Risha, Kiel — Chadefaux 2012 / 2013 und was sie zitieren; Tastenstoß des Cembalos nach Penttinen); **Körper** (Dicke, Fläche, Holz, Beleistung der Decke oder des Bodens, tiefe Moden, Luftraum und Schalllöcher; gemessene Stegadmittanz in zwei Richtungen; Le Carrou für die Harfe, Bader 2025 und Mores für Cembalo und Gitarre, Abdallah 2026 für die Oud); **Ziele** (Ausklang je Lage, Dynamik, Lautheit über den Umfang aus VCSL, Iowa MIS, Mores 2021 — mit derselben Messkette wie das Modell). Agenten ohne Browser; Formeln und Tabellen an der Seite als Bild gegengeprüft; Bericht unter `../modellierung/gezupfte-saite/recherche/` | Bericht mit Fundstelle je Größe. **Haltepunkt:** je Instrument, ob die Quellen für Saiten und Zupf reichen (sonst Kipppunkt GZ2 a), und welchen Weg der Körper nimmt — Bauplan, Plattenwerte oder „gedachtes Instrument“ (Kipppunkt GZ4 a) |
| 34k-5 | Körper und Steg (GZ4 a): **zuerst die Probe**, ob der statistische Teil von `InstrumentBody` aus Plattenwerten allein (ohne Bauplan) Moden mit Wert am Stegpunkt liefert; Luftraum aus `harvest/…/gemeinsam/Koerper` nach `InstrumentBody` (F-K1 a) hinter der bestehenden Schnittstelle, Tests gegen die geschlossene Lösung (Helmholtz, Kasten); je Instrument ein Körper mit Quellen (`.lvinstbodyplan` oder Plattenwerte mit belegten tiefen Moden) unter `asset/loop/instrument_bodies/`; ~~Werkzeug schreibt die Stegmoden mit Abdruck des Körpers in die Tafel~~ (KQ27 a: die Form leitet 34k-6 her, das Werkzeug baut 34k-7); die Richtung der Moden als Annahme mit Vermerk, wo keine Quelle sie gibt; `InstrumentBody` nächste Fassung, Modul-Doku | je Instrument ein Körper mit Wächter (KQ27 a: ohne das Werkzeug); `*Loop Body*` und die Körper des Flügels unverändert. **Haltepunkt:** liefert die Probe keine Moden ohne Bauplan, Vorlage an Patrik (Bauplan je Instrument, ein gemeinsames Plattenmodell, oder Kipppunkt GZ4 a) |
| 34k-6 | Herleitung am Kern aus 34k-2, ohne App (Prüfstand wie `proben/2026-11-12_S193_gegenprobe_ursachen.cpp`), Dokument `../modellierung/gezupfte-saite/<Datum>_herleitung.md`: **Zupf** als Auslenkung und Loslassen (Stärke → Auslenkung und Ablösegeschwindigkeit; Zupfstelle und Breite je Instrument); **Saiten** aus 34k-4 — bei Cembalo und Harfe je Taste als Kurven, bei Laute, Oud und Gitarre **je Saite des Saitensatzes**, die Note als gegriffene Saite (Länge um den Bund verkürzt; GZ1-1 a); **Steg** aus 34k-5; **Ausgang** (Abstrahlung statt abgeleiteter Stegschnelle, KB1 a); **Mitschwingen je Note** (GZ3 a): Gitarre, Laute, Oud die übrigen Saiten des Satzes leer, Harfe die Regel der Auswahl gegen „alle 47“ (Nachklang ≤ 3 dB, Lautheit ≤ 2 LU, Rechenzeit ≤ 4,6 %), Cembalo keines; **Tastenstoß**; **Probe Bend**: eine Saite mit laufender Tonhöhe (`pitch`, Bend um 2 Halbtöne, Slide über 5 Bünde) im Wellenleiter mit zwei Polarisationen. Je Instrument jede Option gegen **alle** Zielgrößen gerechnet: Lautheit über den Umfang ≤ 15 LU ohne Ausnahme (Messung wie `LP3 a`: jede dritte Taste, `laut` 0,7, 500 ms) und zusätzlich an **jeder** Taste, kein Sprung über 6 LU zwischen Nachbarn im Terzabstand, Tonhöhe ±10 Cent an der zweiten Messung aus 34k-3, Ausklang und Dynamik gegen Quellen und Aufnahmen, Rechenzeit | Entscheide je Instrument (GZ5 ff.). **Haltepunkte:** was kein Instrument trägt, wird nicht ausgeliefert, mit benannter Lücke; hält der Bend ±10 Cent nicht, Kipppunkt GZ1-1 a (Saite, Bund, Up/Down, Palm mute bleiben; Bend, Slide, Legato eigene Stufe) |
| 34k-7 | Kern Rechenfassung 2 nach 34k-6: Zupf, Saiten (Kurven je Taste oder Werte je Saite, mit Quelle und Belegkraft), Steg aus dem Körper nach GZ5 a und GZ7 a: die Moden der Körperdatei in der Saitenschleife, vom Tonauftrag gereicht (`InstrumentCore` nächste Fassung, andere Kerne Bit für Bit gleich), der Kern gibt die Stegkraft senkrecht zur Decke aus, die App faltet mit der Antwort des Körpers wie beim Flügel, der Tonname trägt den Abdruck des Körpers; **kein Stegmoden-Werkzeug** (GZ7 a ersetzt den Teil aus KQ27 a), Ausgang, Tastenstoß, Mitschwingen je Note im Rechenweg Note (Liste der freien Saiten in der Tafel bzw. aus dem Saitensatz; `computePluckClip` als Bezug: je Note gleich dem Clip mit einer Note); Pedalstellung der Harfe als fester Wert am Beginn (TM2 a), dazu die Gruppe *Pedals* der Tafel (sieben Werte C–H, −1/0/+1; PD1 a); Stimmer neu; `zupf_ic.txt` mit Vermerk neu (Journal); Messfall `LUMIVIZ_34K_MEASUREMENT=<datei.md>` mit der Messkette aus 34k-6 (Lautheit aus `AudioCore`) | die Zielgrößen aus 34k-6 am gebauten Kern wie am Prüfstand; Linearität (Clip minus Summe der Noten, frei) unter −120 dB; die IC-Fälle angepasst mit Grund im Journal |
| 34k-8 | **erledigt 2026-12-05 (S241**, Schnittfolge 34k-8 unten, ZG1 a, ZG2 a, RA1 a; J84–J87) — Spielweisen am Kern (GZ1-1 a): `ChainNote` bekommt Anschlagrichtung und Artikulation (Saite und Bund seit 34k-7, ZK2 a; `InstrumentCore` nächste Fassung; ohne Angabe wie bisher, andere Kerne Bit für Bit gleich); `CoreInfo` nennt, dass der Kern einen Saitensatz spielt; die App gibt solchen Kernen aus `ToneSpec` Saite, Bund, Richtung, Artikulation und die Verläufe (`pitch`, `vibrato`, Kette mit `glides`) in den Tonauftrag, der Tonname trägt sie wie bei der Saiten-Schicht; der Kern rechnet Up und Down, Palm mute, Harmonic, Tapping (nach 34k-8a, ZG1 a), Bend, Slide, Legato, Vibrato nach 34k-6; Kern-Instrument mit Saitensatz in Planung und Fenstern: Instrument-Editor (Tab-Linien, Spur Strum, Menü), Fenster Chords (Griffbilder), Creator (Zeilen *Tuning*, *Strum*, *Play as*) — je ein Fall **über das Fenster** (Memory „Test-Eingaben wie im Programm“), Bilder | ohne Angaben Bit für Bit wie 34k-7; jede Spielweise ändert den Ton messbar in der belegten Richtung (Muster `test_LoopArticulationSound`); Bend und Slide ±10 Cent am Ziel; `Loop Values`, `Klangfassung`, Flügel-Bezug unverändert |
| 34k-9 | **erledigt 2026-12-06 (S244**, Teilplan unten, UT1 a, QL1 a, QL2 a, LP4 a) — die `.lvinst` der Instrumente, die 34k-6 trägt — `harpsichord`, `concert_harp` (*keys* bzw. nach dem Katalog), `lute`, `oud`, `classical_guitar` mit Saitensatz (Oud bundlos; Laute und Oud mit Chören): Schreiber `LUMIVIZ_PLUCK_INSTRUMENTS_WRITE=1`, `InstrumentTuneTool --all --reference`, Katalog, Register und `CREDITS.md`, Pegel und `loop_werte.txt` nur neue Zeilen, `klangfassung.txt` nachgeführt, Zahlen je Art in den Tests; braucht die Datei ein neues Feld, neue `.lvinst`-Fassung (Feld immer geschrieben, Literale in `tests/` breit suchen) | `Loop Level LP3 a` ohne Ausnahme; `Loop Values` nur neue Zeilen; Quellen- und Stimm-Wächter grün |
| 34k-10 | **erledigt 2026-12-06 (S244**, Teilplan unten, ZL1 a, KR1 a, HA1 a) — `plucked_strings_demo.lvloop` (alle fünf; Laute, Oud und Gitarre mit Tabs, Strum und einem Bend), Loops je Instrument über `make_modelled_loops.py`, Lautstärke nach LV1 a (Skripte zuerst in einer Kopie); Hörliste `zupf_34k` am Hörort (je Instrument tief/mitte/hoch bei −18/−9/0, Lautenzug, Tastenstoß, *laissez vibrer*, Mitschwingen an und aus, Doppelchor, Akkord als Strum Up und Down, Palm mute, Harmonic, Bend, `classical_guitar` gegen `nylon_guitar`), sie löst IC `02_zupf_saite` ab (wie LG1 a); Creator-Fall mit der Laute (Listen der Chöre und Stegmoden, gestimmte Werte, Saitensatz; Bild); Fall `*34k ComputeTime*` (Harfe mit Mitschwingen, Gitarren-Akkord mit sechs Noten) | `--liste-pruefen` 0 Fehler, 0 Hinweise; Rechenzeit ≤ 4,6 % (RZ1-1 a) nach dem Tausch der Kühlung nachgeholt |
| 34k-11 | **erledigt 2026-12-06 (S244**, J90) — Modul-Doku (`InstrumentModels`, `InstrumentCore`, `InstrumentMeasure`, `InstrumentBody`; Kopf, Changelog und `Solution.json` gegeneinander geprüft), Journal J76 ff., Konzept (IK2-10 a berichtigt), Bericht der Klasse `../modellierung/gezupfte-saite/README.md` mit dem Abschnitt „Luftraum und Steg gegen `bodyImpulseResponse`“, Quellpakete der nächsten Fassungen, Steckbrief; `klassen/02_zupf_saite` und die zugehörigen Werkzeuge unter `harvest/` gelöscht (der Beleg nennt den Commit) | **voller Lauf** unter beiden Compilern (neuer Kern, Core, `InstrumentBody` und Rechenweg der App geändert; UF17-1 a) |

Prüfung je Teilschritt nach MT1 a (eng unter Release-clang, beide gebaut). Modell je Sitzung: 34k-1 bis 34k-3 und 34k-7
bis 34k-11 Opus; 34k-4 bis 34k-6 Fable (Herleitung aus mehreren Quellen, Schwellen in Frage). Scheitert in 34k-8 der Bend
am gebauten Kern ohne erkennbare Ursache, ist das ein Fable-Kandidat.

**Teilplan 34k-7** (S220, ZK1 a, ZK2 a; Nummern fest, Bauvorlage `../modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md`):

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 34k-7a Bezug | Prüfstand (`proben/2026-11-15_S199_pruefstand_zupf.py`) an den heutigen fünf Körpern (Harfe Fassung 8 mit Federn und Rohr, Oud nach KQ42 a–KQ45 a, Gitarre mit Richtung nach KQ35); Zielgrößen nach KQ36 a neu (Spanne, Sprünge, Tonhöhe, Abklingen), die Auswahl der mitschwingenden Harfensaiten gegen alle 46 neu; Herleitung §4, §6, §11 nachgeführt. Kein Programmcode | hält ein Instrument nicht mehr: Vorlage vor dem Bau |
| 34k-7b Core | `InstrumentCore` nächste Fassung: `ChainNote` mit Saite und Bund (ZK2 a; ohne Angabe wie bisher); `ToneJob` trägt den Steg — je Stegpunkt der gespielten und der freien Saiten Frequenz, η, Formwert und Richtung je Mode, dazu n(f) und φ_rms für den Dämpfer; `ToneCore` gibt die Stegkraft je Stegpunkt aus (Vorgabe ruft `compute`). Vorher prüfen, ob die Saitenwahl der App Chöre (Laute, Oud) trägt (Kipppunkt ZK2 a) | andere Kerne Bit für Bit gleich; neue Fälle in `test_InstrumentCore` |
| 34k-7c Umlauf-Filter | Glieder in `InstrumentModels/gemeinsam` (Thiran 5, Kette aus Biquad-Allpässen, Verlust 8. Ordnung); Entwurf in `InstrumentMeasure/PluckTuning` (ZK1 a: Bank & Välimäki, Abel & Smith, Levenberg–Marquardt über logit; Tafel je Taste für Harfe und Cembalo, je Saite gebunden über Legendre für Gitarre, Laute, Oud); Rechenzeit des Entwurfs je Instrument gemessen (Kipppunkt ZK1 a) | an Stichtasten dieselben Zahlen wie die Proben S204 / S205 (Cent, Abklingen nach UL2 a), Ausnahme Laute Chor 8.1 |
| 34k-7d Kern | Rechenfassung 2, Rechenweg Note: Vorgaben der Saiten je Instrument mit Quelle und Belegkraft, Zupf als Kraftstufe, Steg im Zeitschritt („genau für stückweise lineare Kraft“, Durchgriff), Dämpfer über 5 kHz als sieben breite Moden, Mitschwingen je Note, Tastenstoß (GZ10 a, KQ75 a), Lautenzug (GZ11 a, Kipppunkt Stabilität hier entschieden), Gruppe *Pedals* (PD1 a, TM2 a); Tafel neu | am Ton gegen eine Bezugsdatei des Prüfstands (Gitarre ≤ 0,01 LU, Cembalo ≤ 0,14 LU, Cent nach UL2 a) |
| 34k-7e App | **erledigt 2026-12-01 (S229)** — der Körper je Note in den Auftrag (aus `SoundboardInSound`, Stegpunkte der gespielten und der freien Saiten), eine Faltung je Stegpunkt, der Tonname trägt den Abdruck des Körpers; Saite und Bund aus `stringPerformanceFor`; feste Rate und Umsetzer (RU1 a), blockweise bis −60 dB am Druck (NK1 a) | Linearität unter −120 dB nach BZ1 a (`computePluckClip` neu), blockweise Bit für Bit wie am Stück |
| 34k-7f Abschluss | **erledigt 2026-12-03 (S232**, [Bericht](../modellierung/gezupfte-saite/2026-12-01_S230_zielgroessen_gebauter_kern.md) §6) — Stimmer neu (Filtertafel und Feinzug am Grundton), `zupf_ic.txt` mit Vermerk, Journal; Messfall `LUMIVIZ_34K_MEASUREMENT=<datei.md>` mit der Messkette nach KQ36 a (Lautheit aus `AudioCore`) | die Zielgrößen aus 34k-7a am gebauten Kern; Rechenzeit gemessen und berichtet; am Stufenende die engen Fälle unter beiden Compilern und der Bereich (MT1 a) |

**Schnittfolge 34k-7d** (S222, mit ZB1 a, ZU1 a; Nummern fest, innerhalb von 34k-7d). Der Stimmer zieht mit dem Entwurf der Tafel aus 34k-7f nach 7d-3 vor (die Tests brauchen eine abgelegte Tafel), die Abdrücke von Rechenfassung 2 nach 7d-4 (ZB1 a); in 34k-7f bleiben Feinzug am Grundton, Wächter und Messfall.

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 7d-1 Bezug | Zupfstelle der Gitarre (16 cm gegen rund 6,5 cm, Regel an hohen Bünden) als Vorlage mit Zahlen des Prüfstands gegen alle Zielgrößen; danach schreibt ein Skript `werte/zupf_pruefstand.txt`: Stichtasten je Instrument mit Stegkraft im Zeitverlauf, Teiltönen (Lage, Abfall) und Lautheit am Hörort | der Bezug trifft den Kandidaten S200 |
| 7d-2 Core | `InstrumentCore` 0.8.0: eine Liste darf gestimmt sein (ZK1 a), mit Abdruck und Wächter wie bei Kurven | andere Kerne Bit für Bit gleich; neue Fälle in `test_InstrumentCore` |
| 7d-3 Tafel | Stimmer entwirft die Tafel aus den Werten der Saiten; ein Schreiber legt sie für die Tests ab (rund 2 h, angesagt) | die Tafel hält UL2 a wie die Proben S220 / S221 |
| 7d-4 Kern | neue Tafel, Rechenweg Note für eine Saite an einem Stegpunkt: Saitenwerte mit Quelle, Zupf als Kraftstufe (ZU1 a), zwei Polarisationen, Umlauf-Filter, Steg „genau für stückweise lineare Kraft“ mit Durchgriff, Dämpfer als sieben breite Moden, Ausgabe über `computeAtBridge`; Rechenfassung 1 geht (ZB1 a) | gegen den Bezug mit geglätteter Abstrahlung: Gitarre ≤ 0,01 LU, die übrigen ≤ 0,05 LU, der Weg des Programms an derselben Kraft ≤ 0,005 LU (GH1 a), Lage nach UL2 a; die Stegkraft im Band 20 Hz – 20 kHz (PK1 a) und über 4 kHz ≤ 0,3 dB (ZT1 a, SU1 a); die Antwort des Bodens mit Vorlauf (VB1 a) |
| 7d-5 Mitschwingen | mehrere Stegpunkte über den Körper gekoppelt (Harfe 20 Saiten nach GZ8 a; Gitarre, Laute, Oud die leeren Saiten); voller Durchgriff (DSP1 a), Notenende (NF1 a) — **erledigt 2026-11-30 (S227)** | gegen den Prüfstand mit Mitschwingen: sechs Fälle (Gitarre 57, Laute 43, Oud 45, Harfe 36 / 48 / 72) gegen `werte/zupf_mitschwingen.txt`: geglättet ≤ 0,007 LU, Abfall ≤ 0,021 dB, Teiltöne ≤ 0,10 Cent, Kraft am gespielten Punkt ≤ 0,012 dB in 0–1 s und ≤ 0,02 dB in 1–3 s, an den Punkten der freien Saiten ≤ 0,25 und ≤ 0,31 dB (gezählt bis 40 dB unter dem lautesten; Schwelle 0,3 dB in 0–1 s, 0,5 dB in 1–3 s, gesetzt S227); Nachklang Gitarre 7,3, Laute 16,0, Oud 12,2, Harfe 12,4 s; Harfe mit 20 Saiten 1,8–2,8 s Rechenzeit für 3,75 s, die übrigen 0,9–1,5 s (Anhalt, Kühlung ungetauscht) |
| 7d-6 Cembalo, Harfe | Tastenstoß (GZ10 a, KQ75 a) — **erledigt 2026-11-30 (S228)**; Lautenzug mit Probe der Stabilität (Kipppunkt GZ11 a) — **erledigt 2026-11-30 (S228)**; Gruppe *Pedals* (PD1 a, TM2 a, PD2 a–PD4 a) — **erledigt 2026-11-30 (S228)** | *Pedals*: fünf Fälle der Harfe gegen `werte/zupf_pedale.txt`, jede Taste in allen 2187 Diagrammen mit Saite und Eintrag (PD2 a–PD4 a); Lautenzug: fünf Fälle (Cembalo 36 / 48 / 60 / 72 / 84) gegen `werte/zupf_lautenzug.txt`: Kraft ≤ 0,006 dB, über 4 kHz ≤ 0,29 dB (Schwelle 0,3), Teiltöne ≤ 0,31 Cent / 0,15 dB, geglättet ≤ 0,017 LU, Abfall ≤ 0,18 dB; Tastenstoß: sieben Fälle (Cembalo 36 / 48 / 60 / 72 / 84, 60 auch bei −9 und −18 dB) gegen `werte/zupf_tastenstoss.txt`: Kraft ≤ 0,015 dB, die Kraft der Saite aus dem Stoß ≤ 0,004 dB, geglättet ≤ 0,036 LU, 30–300 Hz ≤ 0,031 dB; alle fünf gegen den Bezug; Rechenzeit als Anhalt |

**Schnittfolge 34k-8** (S233, mit ZG1 a, ZG2 a; Nummern fest, innerhalb von 34k-8). 34k-8b und 34k-8c hängen nicht an
34k-8a und dürfen davor laufen; 34k-8d braucht 34k-8a, 34k-8e braucht 34k-8b und 34k-8c, 34k-8f braucht 34k-8e. Modell: 34k-8a
Fable (Herleitung aus Quellen), sonst Opus; scheitert in 34k-8c der Bend am Kern ohne erkennbare Ursache, Fable-Kandidat.

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 8a Herleitung | **erledigt 2026-12-03 (S234**, ZG5 a–ZG8 a; Herleitung §10a, Bericht 39) — Up / Down, Palm mute, Harmonic, Tapping am Kern (ZG1 a), dazu die Anregung beim Legato und der Verlust eines Slide (ZG4 a), ohne App, als Abschnitt der Herleitung `../modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` mit Prüfstand; Quelle je Wert (Bericht 37: Flageolett als Punktdämpfer nach Pakarinen 2005, Dämpfung durch die Hand G3); fehlt eine Quelle (Up / Down, Tapping), ein Auftrag an die Werkbank (erst Patrik zeigen, WA1 a) | jede Artikulation ändert den Ton am Prüfstand in der belegten Richtung, mit Zahl gegen die Quelle |
| 8b Core | **erledigt 2026-12-03 (S233**, J84) — `InstrumentCore` 0.12.0: `ChainNote` mit Richtung und Artikulation (Palm mute, Tapping, Teilton), ohne Angabe wie bisher; `CoreInfo::stringSet` und je Kerntyp `stringSetFrom(Values)` (leere Saiten, Mensur, bundlos; ZG2 a); `checkJob` | andere Kerne Bit für Bit gleich — Leser von `ChainNote` sind alle Kerne: `*InstrumentCore*,*InstrumentModels*,*Loop Stab*,*Loop Trommel*,*Loop Zunge*,*Loop Klasse1*` und der Flügel-Bezug |
| 8c Kette | **erledigt 2026-12-03 (S233**, ZG3 b, J85) — der Kern rechnet Ketten (Rechenweg Kette): `HandPath` in `InstrumentCore` (ZG3 b), die Note mit `Slur` (neu, Legato, Slide), Spuren `bend` und `vibrato`, *Slide time* und Vibratorate als Werte des Kerns; die Lage der Saite über die Zeit als gleichwertige Länge (GZ9 a), die Glieder des Umlauf-Filters je Block aus der Legendre-Reihe der Saite; Harfe und Cembalo ohne Saitensatz lesen das nicht | ohne Angaben Bit für Bit (`zupf_ic`, Bezüge S222 / S227); Bend und Slide am Ziel ±10 Cent aus den Teiltönen, am starren Steg gegen die Probe S200; Störung beim Sprung nicht über S205 |
| 8d Artikulationen | **in Arbeit seit 2026-12-03 (S235**, Teilplan unten; 8d-1 bis 8d-5 gebaut, 8d-6 offen) — der Kern rechnet Up / Down, Palm mute, Harmonic, Tapping, die Anregung beim Legato und den Verlust des Slide nach 8a | die Zahlen aus 8a am gebauten Kern; ohne Angabe Bit für Bit |
| 8e App | **erledigt 2026-12-05 (S241**, Teilplan unten; gebaut S240, EX1 a; Testing-MSVC in 8g-4) — ein Kern-Instrument mit Saitensatz übernimmt `instrument.saiten` aus dem Kern (ZG2 a), die Kern-Schicht folgt der Saite (`layerFollowsString`), eine Kette geht als ein Auftrag mit mehreren Noten; aus `ToneSpec` Richtung, Artikulation, Verlauf, Biegung, Pitch, Vibrato in den Auftrag, der Tonname trägt sie | Testinstrument aus der Vorlage `classical_guitar` (die `.lvinst` kommt mit 34k-9); Fälle nach dem Muster `test_LoopArticulationSound`; `Loop Values`, `Klangfassung`, Flügel-Bezug unverändert |
| 8f Fenster | **erledigt 2026-12-05 (S241**, Teilplan unten; gebaut S240, GR1 a; Testing-MSVC in 8g-4) — Instrument-Editor (Tab-Linien, Spur Strum, Menü), Chords (Griffbilder), Creator (*Tuning* zeigt den Satz des Kerns, *Strum*, *Play as*, Capo) | je ein Fall über das Fenster, Bilder |
| 8g Abschluss | **erledigt 2026-12-05 (S241**, Teilplan unten; RA1 a, J87) — Messfall aller Spielweisen am Kern mit Körper, Rechenzeit einer Kette; Konzept, Herleitung §10 und der neue Abschnitt, Journal, Modul-Doku `InstrumentCore`, `InstrumentModels` | enge Fälle unter beiden Compilern; mehr nur mit einer benannten Stelle, die sonst ungeprüft bliebe (voller Lauf mit 34k-11) |

**Teilplan 34k-8d** (S235; Nummern fest, innerhalb von 8d; die zwei Kipppunkte zuerst). Nur Gitarre, Laute, Oud (Saitensatz);
Harfe und Cembalo lesen keine Artikulation. Bezug: `../modellierung/gezupfte-saite/proben/…_S235_bezug_artikulationen.py` auf
dem Prüfstand S234, je Schritt ein Teil, schreibt `werte/zupf_artikulationen.txt`; dazu je eine Größe gegen außen (Messfälle
S134, S136). Werte des Kerns in der Gruppe *Articulation*, nicht in den Abhängigkeiten der Umlauf-Tafel. Je Schritt eng unter
Release-clang `*34k-7*,*34k-8*,*InstrumentModels*,*VL7 a*,*HM2 a*,*RK2 a*,*tragen ihre Vorlage*,*Instrument Quellen*,*Instrument
Stimmen*,*Instrument-Creator*,*InstrumentCore*` (Leser der Schleife und der Tafel der Werte; die App bleibt unberührt).

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 8d-1 Palm mute | **erledigt 2026-12-03 (S235**, ZG10 a) — Punkte im Ring (Abstand in ganzen Takten, ρ; Streuung −ρ / (2 + ρ), 2 / (2 + ρ)), die Quelle hinter dem letzten Punkt; *Mute* 0,6 (ρ = 0,36), Auflage 20–60 mm (ZG7 a) | zuerst die Passivität mit Durchgriff an Gitarre, Laute, Oud (Kipppunkt ZG7 a); gegen die genaue Fläche ≤ 0,06 LU, ≤ 0,12 Cent; ohne Angabe Bit für Bit |
| 8d-2 Flageolett | **erledigt 2026-12-03 (S235**; Rest mit Hochpass 10 Hz, Aufbau 11–25 ms, der Kipppunkt tritt nicht ein) — Quelle aus den n Bildern, Kuppe 10 mm als Tiefpass (Annahme); der Rest je Note geschlossen mit den Moden des Körpers über 0,2 s als Kraft auf den Stegpunkt; *Touch* 0,3 (ZG5 a) | Aufbau je Note messen (Kipppunkt ZG5 a: über 30 ms → b); gehaltener Ton ≤ 0,05 dB; Energie gegen die leere Saite gegen S134 |
| 8d-3 Linke Hand | **erledigt 2026-12-03 (S235**, ZG9 a, ZG11 a) — Hammer-on und Tapping als Quelle aus der Schnelle des Endes (h aus der Saitenlage, ZG9 a; 2 m/s), Pull-off als Zupf am alten Bund (1,7 mm, 60°), Ruhe in die Mitte des Rings beim Verlängern (ZG8 a) | Messfall Sprung: Hammer-on +3,6 dB, Pull-off +2,7 dB; Probe Sprung der Länge ohne die ±5,8 dB |
| 8d-4 Slide | **erledigt 2026-12-04 (S237**, GW5 a–GW7 a) — 2 dB je Slide als Dämpfer am Saitenende über die Gleitdauer (GW1 a, GW2 a); bundlos die zurückkehrende Welle je Umlauf mal L(t − N) / L(t), beim glatten Verlängern ohne Ruhe (ZG8 a) | −2 dB gegen ohne Slide; je Teilton 20 lg(L0 / L1) (GW3 a) |
| 8d-5 Up / Down | **erledigt 2026-12-04 (S238**, UD1 a) — Up spiegelt den Winkel, *Up level* 0 dB als Versatz der Stufe (ZG6 a), −40 … 0 dB | gegen den Teil `direction` des Bezugs Teiltöne ≤ 0,05 dB, geglättet ≤ 0,007 LU; Up gegen Down je Teilton wie der Bezug auf ≤ 0,02 dB; am starren Steg Up = Down |
| 8d-6 Abschluss | **erledigt 2026-12-04 (S239**, M8d6 a, UB1 a, LI2 a–LI4 a; Journal J86) — Messfall aller Artikulationen am Kern mit Körper, Rechenzeit (Punkte, Aufbau des Flageoletts); Herleitung §10a, Konzept, Journal, Modul-Doku, Offene Punkte | enge Fälle unter beiden Compilern |

**Teilplan 34k-8e** (S240; Nummern fest, innerhalb von 8e). Der Kern bleibt unberührt; geändert wird der Weg der App
(`Saiten.hpp`, `StringPlan.cpp`, `Instrument.cpp`). Testinstrument: `classical_guitar` (dazu Laute, Oud, Harfe, Cembalo) aus der
Vorlage mit der Tafel der Tests (`tests/…/PluckInstrument.hpp`, geteilt mit `test_InstrumentModelsZupfBezug`); Fälle in
`test_LoopPluckCore.cpp`. Je Schritt eng unter Release-clang über die Leser: Saitenwahl und Grenze (Planung, Editoren, Akkorde,
Griffbilder), `layerFollowsString` und `carriesLane` (Spielweisen, Pedale, Spuren), die Datei (Abdruck, `Loop Values`, `Klangfassung`),
der Rechenweg der Schichten (Flügel-Bezug, 34k-7e).

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 8e-1 Saitensatz | **erledigt 2026-12-04 (S240**, ZG2 a) — `adoptCoreStrings` beim Laden: leere Saiten, Mensur, bundlos und die Grenze der Bünde aus der ersten Kern-Schicht, deren Kern einen Satz nennt (ein- oder ausgeschaltet, damit die Planung beim Stummschalten bleibt), der Hebel 0; Capo, Saitenwahl, Strum aus der Datei; die `.lvinst` schreibt für solche Instrumente nur diese drei (keine neue Fassung: ein fehlendes `open` las sich schon als „aus dem Kern“); `StringSet::frets` (nicht in der Datei) und `highestFret` — greifbar bis zur Grenze des Instruments ab dem Capo, ohne Grenze 24 wie bisher | Gitarre / Laute / Oud übernehmen 19 / 12 / 12 Bünde, 650 / 625 / 600 mm, die Oud bundlos; Datei geschrieben und gelesen gleich; Grenze mit und ohne Capo, Flageolett, Saitenwahl; Harfe und Cembalo ohne Satz |
| 8e-2 Auftrag | **erledigt 2026-12-04 (S240**, EX1 a) — `corePlaysStrings`: der Kern folgt der Saite; `jobAtBridge` aus der Angabe des Tons: Richtung, Palm mute, Tapping, Teilton (der Bund eines Flageoletts an der gegriffenen Stelle — vorher die klingende), je Wechsel des Verlaufs eine gebundene Note (Legato, Slide) auf derselben Saite, Bend (Viertelton = 50 Cent) und Vibrato als Spuren, wenn der Kern sie liest; Saite und Bund nur, wenn greifbar; Schichten mit *Follow string* gleiten und schwingen mit *Slide time* und Vibrato des Kerns; `carriesLane` nach der Auskunft des Kerns (Pitch nicht, Expression nach EX1 a) | der Auftrag gleich einem von Hand gebauten (Down, Up, Palm mute, Tapping, zwei Flageoletts, Kette mit Einsatz und Versatz, Bend, Vibrato, Harfe ohne); der Ton der App Bit für Bit der Ton des Kerns mit diesem Auftrag (Note, Kette, Flageolett) |
| 8e-3 Programm | **erledigt 2026-12-04 (S240**) — das Instrument als eigene Datei, geladen wie im Programm, durch Planung und Rechenkern | die Kette ein Ton `:p1` gleich dem Ton des Kerns, die Glieder ohne Schicht mit *Own note* still, eine Note über der Grenze ohne Saite und Bund (der Kern der Gitarre reicht bis Note 83: still); `Loop Values`, `Klangfassung`, Flügel-Bezug unverändert |

**Teilplan 34k-8f** (S240; Nummern fest, innerhalb von 8f). Menü und Spur Strum des Editors laufen seit 8e über den
Saitensatz des Kerns; offen waren die Grenze der Bünde in Tabs und Griffbildern und die Zeile *Tuning* (ZG2 a). Fälle in
`test_LoopPluckCore.cpp`, je Schritt eng unter Release-clang über die Leser (Editor, Creator, Akkord, Griffbild, 34k-8e).

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 8f-1 Editor | **erledigt 2026-12-04 (S240**) — Tab-Eingabe bis `highestFret` (`setFret`, zwei Ziffern); ohne Kern fällt die Grenze weg (`adoptCoreStrings` setzt `frets` 0) | Laute des Kerns im Editor: acht Linien, „1“ „2“ setzt Bund 12, „1“ „3“ Bund 3, mit Capo 3 höchstens 9; Bild `LUMIVIZ_EDITOR_CORE_IMAGE` |
| 8f-2 Chords | **erledigt 2026-12-04 (S240**, GR1 a) — `fitsWith` mit der Grenze über dem Capo, `bundledChords` und das Fenster *Chords* zeigen nur Spielbares und lesen neu, wenn sich die Grenze ändert; `lute.lvchords`, `oud.lvchords` (je 468, gerechnet nach S-T4 a bis Bund 12; `make_chords.py` mit `COMPUTED_FRETS`, die sechs übrigen Sammlungen Byte für Byte gleich) | Wächter: zu jedem Instrument des Kerns mit Satz eine Sammlung mit seiner Stimmung (Gitarre 2069, Laute 468, Oud 468; mit Capo 6 2032 / 376 / 358); das Fenster mit der Laute; Bild `LUMIVIZ_CHORD_CORE_IMAGE` |
| 8f-3 Creator | **erledigt 2026-12-04 (S240**, Skizze gebilligt, §6a) — `StringRow::setFromCore`: „From core: …“ statt der Auswahl, Saiten, Töne, Scale, Fretless gesperrt, Frets angezeigt, kein Tremolo arm; Capo (höchstens die Bünde) und String choice frei; der Creator ruft `adoptCoreStrings` beim Öffnen und bei jeder Änderung | Laute des Kerns im Creator: gesperrt auch über die Setter, Capo und String choice gespeichert und wieder geladen, *Play as* Hammer-on, ohne Kern-Schicht frei und ohne Grenze; Bild `LUMIVIZ_CREATOR_CORE_VALUES_IMAGE` |

**Teilplan 34k-8g** (S241; Nummern fest, innerhalb von 8g). Der Kern blieb seit S239 unverändert (169 / 169 unter beiden
Compilern); 8g misst, was nur die App tut, und holt Testing-MSVC für 8e und 8f nach. Fälle in `test_LoopPluckCore.cpp`.

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 8g-1 Messfall | **erledigt 2026-12-05 (S241**) — `LUMIVIZ_8G_MEASUREMENT=<datei.md>`: Gitarre, Laute, Oud als eigene Datei, je Spielweise ein Loop durch Planung und Rechenkern (Down, Up, Palm mute, leere Saite, Flageolett, Tapping, Hammer-on, Pull-off, Slide, Bend, Vibrato, Strum Down / Up, mit Capo 2); Lautheit, Spitze, lautester Einzelton, Rechenzeit zerlegt in Kern, `computeBridgeTone`, `renderTone` (`../modellierung/gezupfte-saite/proben/2026-12-05_S241_spielweisen_app_messfall.md`) | gegen 8d-6 an derselben Saite auf 0,1 LU; Strum der Laute +13,6 LU aus der Spanne der Laute (LH1 a); die Spitze ohne Grenze (Pegel erst mit 34k-9) |
| 8g-1b Grenze | **erledigt 2026-12-05 (S241**, RA1 a) — ein Ton mit Ende rechnet den Kern nur bis `kLimitAfterEndS` hinter das Ende | Fall „34k-8g-1b RA1 a“: fünf Töne Bit für Bit gegen den Ton ohne Ende, von Hand abgedämpft (48 / 44,1 kHz), 3,8- bis 6,8-mal schneller |
| 8g-2 Rechenzeit | **erledigt 2026-12-05 (S241**) — `*34k-8c ComputeTime*` dreimal auf CCD2 mit Taktprobe | fest 0,71 %, Bend 1,12 %, Vibrato 1,22 % der Echtzeit, Taktprobe ruhig (1,27–1,36 ms über 180 s) |
| 8g-3 Quelle | **erledigt 2026-12-05 (S241**) — Quelle von `pluckDisplacement`: Laute und Oud 4 mm (LI3 a); `InstrumentModels` 0.31.1 | Leser der Quellen unter Release-clang (unten) |
| 8g-4 Compiler | **erledigt 2026-12-05 (S241**) — Release-clang über das in 8g Geänderte, Testing-MSVC über die Leser von 8e und 8f | Release-clang `*34k-8g*,*34k-7e*,*34k-8e*,*34k-8f*,*Instrument Quellen*,*tragen ihre Preset*,*Instrument-Creator*` 37 / 37; Testing-MSVC `*Articulation*,*String*,*Saiten*,*Loop Values*,*Klangfassung*,*Hammer*,*Chord*,*Griffbild*,*Editor*,*Loop Instrument*,*Instrument-Creator*,*Creator*,*34k-7e*,*34k-8e*,*34k-8f*,*34k-8g*,*Vibrato*,*Pitch*,*Expression*,*Pedal*,*Zeitspur*,*Strum*,*Tab*,*Loop Core*,*Loop Modelled*,*Instrument Quellen*,*tragen ihre Preset*` ohne `*ComputeTime*,*nur Zahlen*` 473 / 473 (530 454 Prüfungen, 12,8 min); kein voller Lauf (mit 34k-11) |
| 8g-5 Doku | **erledigt 2026-12-05 (S241**) — Konzept, Herleitung §10 / §10a, Journal J87, `InstrumentModels.md` 0.31.1 (`InstrumentCore` unverändert) | — |

**Teilplan 34k-9** (S243; Nummern fest, innerhalb von 9). Der einzige gestimmte Wert des Kerns ist die Tafel des
Umlauf-Filters (`loopFilterTable`); bis 34k-9 steht sie nur in `werte/zupf_umlauf.json` der Tests. `harp` bleibt das
Sample-Instrument, die Datei des Kerns heißt `concert_harp`. Lautheit am gebauten Kern (Messung S232, 16 Hörorte, nicht der
Messweg von LP3 a): Spanne Cembalo 5,9, Harfe 11,8, Gitarre 12,6, Laute 15,4, Oud 18,5 LU.

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 9-1 Schreiber | `test_LoopPluckInstruments.cpp` (Muster `test_LoopReed.cpp`): `LUMIVIZ_PLUCK_INSTRUMENTS_WRITE=1` schreibt die fünf Vorlagen als `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des Programms — Körper, Tastatur bzw. Saitensatz aus dem Kern (Capo, Saitenwahl, Strum, 34k-8e), Quellen der Vorlage (QM1 a), ohne Tafel und Bezug; danach je Datei `InstrumentTuneTool <datei> --all --reference` (UT1 a; langer Lauf auf CCD2 nach Ansage) | alle fünf lesbar, `--check` „up to date“ |
| 9-2 Wächter | „die mitgelieferten Zupfinstrumente tragen ihre Vorlage und ihre Stimmung“: Werte gleich der Vorlage, die Tafel Bit für Bit gleich `werte/zupf_umlauf.json`, der Ton über den Kern Bit für Bit gleich einem Abdruck in `werte/zupf_ic.txt` | rot bei einer veralteten Datei; weicht die Tafel des Werkzeugs ab, zuerst die Ursache |
| 9-3 Katalog | `instrument_catalog.py` (Cembalo *keys*, die übrigen *plucked*), Register, `make_instrument_credits.py`; Zahlen je Art in `test_LoopInstrument`, `test_LoopInstrumentPalette` (132 → 137) | `*Instrument Quellen*`, `*Instrument Stimmen*`, `*Loop Instrument*` |
| 9-4 Pegel | Standardprobe (`LUMIVIZ_LEVEL_FILE`, `instrument_levels.py --measurement`, nur die fünf neuen Zeilen), `loop_werte.txt` nur neue Zeilen, `klangfassung.txt` nachgeführt; die Spitze des Strum Up (Gitarre +3,7 dB) prüft LV1 a an den Loops in 34k-10 | `*Loop Level*` ±1 LU, `*Loop Values*`, `*Klangfassung*` |
| 9-5 LP3 a | Lautheit über den Umfang mit dem Messweg von LP3 a. **Haltepunkt:** liegen Laute oder Oud über 15 LU, Vorlage mit den gemessenen Zahlen (Ausnahme mit Grund wie CL2 a oder anderes) | `Loop Level LP3 a` grün |

Prüfung: je Schritt eng unter Release-clang; am Ende `*Loop Werte*,*Klangfassung*,*Loop Pegel*,*Instrument Quellen*,*Instrument
Stimmen*,*Loop Instrument*,*34k-8*` und der neue Wächter unter beiden Compilern; kein voller Lauf (34k-11). Keine neue
`.lvinst`-Fassung (nur Inhalt).

**Teilplan 34k-10** (S244; Nummern fest, innerhalb von 10). Vorbild 34j-9. Der Kern `pluckedString` bietet als Spuren nur *Bend* und *Vibrato*; seine übrigen Spielweisen sind Artikulationen der Note (Up, Palm mute, Flageolett, Tapping, Hammer-on, Pull-off, Slide, Strum). Die Expression wirkt an ihm nicht (EX1 a). Gestimmte Werte (Lautenzug, Mitschwingen) lassen sich im Loop nicht schalten — sie gehören in die Hörliste.

| Schritt | Inhalt | Prüfung |
|---|---|---|
| 10-1 Nuancen | `make_modelled_loops.py` mit der Gruppe `PLUCK` (die fünf): Muster *Notes* wie die übrigen, Takt 4 Sustain als *laissez vibrer* statt Expression; Muster *Techniques* nach ZL1 a (an Gitarre, Laute, Oud; Harfe und Cembalo ohne — Kipppunkt von ZL1 a, S244); zuerst in einer Kopie, alle übrigen Loops Byte für Byte gleich | `*Modelled loops*` (jede Spielweise ändert den Ton) |
| 10-2 Demo | `plucked_strings_demo.lvloop` aus einem eigenen Skript (Muster `make_reed_loops.py`): alle fünf; Laute, Oud und Gitarre mit Tabs, Strum Down / Up und einem Bend; Harfe und Cembalo mit Arpeggio und Akkord; mit Genre | `*Loop Instrument*` (ohne Genre wieder 34) |
| 10-3 Lautstärke | `loop_volume.py --measurement` nur für die neuen Loops (LV1 a), danach Katalog; die Spitze des Strum Up (Gitarre +3,7 dB über Down) | `Loop Peak LV1 a`, `*Loop Values*` nur neue Zeilen, `*Klangfassung*` |
| 10-4 Hörliste | `zupf_34k` (`LUMIVIZ_34K_WAV`, Muster `Loop Zunge 34j-9 Hoerproben`) am Hörort `…\cmake\hoerproben\LumiViz\zupf_34k`, Inhalt nach Zeile 34k-10 (ohne die Auswahl der Harfe gegen alle Saiten, HA1 a); löst IC `02_zupf_saite` ab (LG1 a) | `Hoertest.exe --liste-pruefen` 0 Fehler, 0 Hinweise |
| 10-5 Creator | Fall „Instrument-Creator 34k-10“ mit der Laute: Kern-Schicht, Listen der Chöre und Stegmoden, gestimmte Werte, Saitensatz (*From core*), Bild | der Fall |
| 10-6 Rechenzeit | `*34k-10 ComputeTime*`: Harfe mit Mitschwingen, Gitarren-Akkord mit sechs Noten, Strum der Laute — nur Zahlen (KR1 a) | meldet Zahlen, Taktprobe daneben |
| 10-7 Prüfung | je Schritt eng unter Release-clang, am Ende die Leser unter beiden Compilern; kein voller Lauf (34k-11) | — |

Keine neue `.lvloop`- oder `.lvinst`-Fassung.

**Befund S244 (10-7, behoben):** der Saitenplan setzte die Anschlagstufe nicht (`StringPlan.cpp`, Bau des Tons) — `plane` rechnet für einen Kern mit `velocityLevelInName` nur den Rest des Anschlags als Pegel, also spielten Gitarre, Laute und Oud seit 34k-8e jede Note eines Loops mit Stufe 0 (der Unterschied leise / laut unter einer Stufe Pegel, die Farbe gleich). Gefunden am Fall „Loop Saiten 23b“ (die Klangnamen der neuen Loops ohne `:a`). Jetzt setzt der Saitenplan `velocityLevelOfNote(note, velocityLevelInName)` wie der Weg ohne Saiten; die Instrumente mit Saiten ohne Kern (23g) bleiben bei Stufe 0. Fall „Loop 34k-10 die Anschlagstufe am Kern mit Saitensatz“: Note 0,25 gegen 1 an G3 der Gitarre — die Klänge 8,78 dB auseinander (Stufe −12 mit `tiltPerStep`), der Durchlauf 8,82 dB (Rest −0,04 dB). Betroffen nur die Loops aus 34k-10; die Messfälle über die App (8g) spielten mit voller Stärke. Weil die Standardprobe über die Planung spielt, sind die Pegel aus 9-4 neu gemessen: `level` Gitarre 0,1578 → 0,1829, Laute 0,5204 → 0,6557, Oud 0,7405 → 0,9328 (Harfe und Cembalo unverändert auf dem Bezug); danach die Lautstärken der Loops (Laute 0,5026, Oud 0,3633, Demo 0,6365) und `loop_werte.txt` / `klangfassung.txt` nur in den Zeilen der drei Instrumente und der vier Loops.

Abgeleitet: Kern nach dem Verfahren benannt (IK2-8 a); die Hörliste von LumiViz löst die von IC ab (LG1 a); Stärke über
die Anschlagstufe (TM1 a); gestimmte Werte und Stegmoden sind Daten mit Abdruck-Wächter (IK2-11 a).

**Nicht in 34k** (jede Zeile braucht den Rechenweg Clip aus 31e, Bedienung aus 31g oder eine eigene Stufe):
Pedalwechsel der Harfe innerhalb einer Passage und das Zusammenspiel der Dämpfer (31e); im Akkord gegriffene Saiten als
mitschwingende Saiten — je Note schwingen die übrigen Saiten **leer** mit, das ist eine benannte Annahme (31e);
Register des Cembalos als Spur (31g; die Register stehen fest in der Tafel); `guitar` (Stahlsaiten), E-Gitarren und
Bässe auf dem Kern — eigene spätere Stufe nach der Hörprobe `classical_guitar` gegen `nylon_guitar`; `harp` (Sample) und
`koto` bleiben; was IC in `../modellierung/gezupfte-saite/ic/offen.md` als nicht gebaut führt.

✅ **GZ1 a** (Patrik S193, „alle a“; in einem Punkt ersetzt durch GZ1-1 a): **34k liefert `harpsichord`, `concert_harp`,
`lute` und `oud` auf dem Kern `pluckedString`; `harp` (Sample), `guitar` und `nylon_guitar` bleiben** (IK2-8 a). Der
Satz „die IC-Gitarre wird nicht ausgeliefert, Polarisationen und Steg kommen später an die Waveguide-Saite der
bestehenden Gitarren“ gilt nicht mehr (GZ1-1 a). Verworfen: c (die IC-Gitarre ersetzt `nylon_guitar` — fünf Loops
verlören ihre Spielweisen).

✅ **GZ1-1 a** (Patrik S193): **34k baut die Spielweisen in den Kern.** Laute, Oud und Gitarre tragen einen Saitensatz
(Oud bundlos, Laute und Oud mit Chören je Saite); Akkorde, Griffbilder, Tabs, Saitenwahl und Strum gelten für sie wie für
jede Gitarre. Der Tonauftrag bekommt an der Note Saite, Bund, Anschlagrichtung und Artikulation; der Kern rechnet die
gegriffene Saite des Satzes, Up und Down, Palm mute, Harmonic, Tapping sowie Bend, Slide, Legato und Vibrato über `pitch`,
`vibrato` und `glides`. Das Mitschwingen nimmt die übrigen Saiten des Satzes. Die Gitarre wird als `classical_guitar`
neben `nylon_guitar` ausgeliefert; welches den Platz behält, entscheidet Patrik nach der Hörprobe. Harfe und Cembalo ohne
Saitensatz. Grund: eine gegriffene Saite ist das Modell des Instruments, und die Vorgaben aus GZ2 a sind bei
Griffbrett-Instrumenten Werte je Saite, nicht je Taste — wer erst je Taste herleitet, leitet zweimal her; ohne die
Erweiterung hätten Laute und Oud keine der Spielweisen, die LumiViz an Saiteninstrumenten hat. Verworfen: b (nur der
Saitensatz, der Klang je Saite später — der Tab zeigt eine Saite, zu hören ist eine andere), c (wie GZ1 a zuerst
entschieden — gibt Laute und Oud nichts, die zwei Polarisationen müssten im App-Zweig nachgebaut werden). Kippt auf b,
wenn die Probe in 34k-6 für Bend und Slide die ±10 Cent nicht hält (dann bleiben Saite, Bund, Up/Down und Palm mute, der
Rest wird eigene Stufe); auf c, wenn Patrik 34k bei vier Instrumenten ohne Griffbrett-Spielweisen halten will.

✅ **GZ2 a** (Patrik S193): **34k zieht den Kern zuerst Bit für Bit um und leitet danach Rechenfassung 2 mit Quellen
her** — der Zupf als Auslenkung und Loslassen, Saiten aus Mensuren und Saitentabellen, Steg nach GZ4 a, Tastenstoß nach
Penttinen. Zielgrößen je Instrument: Lautheit über den Umfang ≤ 15 LU ohne Ausnahme, kein Sprung über 6 LU zwischen
Nachbarn im Terzabstand (Schwelle gesetzt in S193, ohne Quelle), Tonhöhe ±10 Cent an einer unabhängigen Messung, Dynamik
und Ausklang gegen Quellen und Aufnahmen; ausgeliefert wird ein Instrument erst, wenn es sie hält; Haltepunkt nach der
Recherche. Grund: die Gegenprobe S193 — die Sprünge fallen von bis zu 21,8 LU auf 1,9–4,2 LU, sobald Zupf und Steg
stimmen, und nur dann; Werte je Taste berühren keine der zwei Ursachen. Verworfen: b (wortgleich mit einer Pegelkurve je
Taste — die Stegspitzen sind schmaler als der Tastenabstand des Wächters, der Diskant bliebe ohne Grundton, der
Tastenstoß stumm), c (ausliefern mit vier bis fünf Ausnahmen in `LP3 a` — Hörliste, Pegel, Loops und Abdrücke zweimal, wie
bei ZV1 a verworfen). Kippt auf b je Instrument, wenn die Recherche keine Mensur hergibt und das neue Gesetz die Grenze
trotzdem verfehlt; auf c, wenn Patrik vor der Herleitung hören will.

✅ **GZ3 a** (Patrik S193): **34k rechnet das Mitschwingen je Note** — die gespielte Saite und die freien Saiten des
Instruments an einem Steg, Rechenweg „Note“. Harfe: eine Auswahl der Saiten, deren Regel die Herleitung gegen die
Rechnung mit allen Saiten festlegt (Nachklang höchstens 3 dB, Lautheit höchstens 2 LU daneben, Rechenzeit ≤ 4,6 %;
Grenzen gesetzt in S193); Gitarre, Laute, Oud: die übrigen Saiten des Satzes; Cembalo: keines (Dämpfer).
`computePluckClip` zieht als Bezug für die Tests mit um. Pedalwechsel der Harfe in der Passage und das Zusammenspiel der
Dämpfer bleiben bei 31e. Grund: die belegte Linearität (−184 dB) — je Note gerechnet ist für frei schwingende Saiten
dasselbe wie der Clip und der Weg, den UF9 a den exakten nennt; die Saiten am Steg verschieben die Lautheit der Note
(bis −8,1 LU), Vorgaben ohne sie müssten mit 31e neu gesetzt werden. Ergänzt IK2-7 a („31e mit dem Clip-Weg, der auch
Klasse 2 trägt“): der Clip-Weg bleibt für das, was je Note nicht geht. Verworfen: b (Adapter ohne Mitschwingen bis 31e,
wie KL1 a), c (Rechenweg Clip in 34k — App-weite Fragen zu Tonspeicher, Vorhören und Flügel-Pedal, für die 31e einen
eigenen Messschritt vorsieht; der gemessene Gewinn ist klein). Kippt auf c, wenn die Auswahl am neuen Steg die Grenzen
nicht innerhalb von 4,6 % hält; auf b, wenn Patrik die Harfe zuerst ohne Mitschwingen hören will.

✅ **GZ4 a** (Patrik S193; **berichtigt IK2-10 a für Klasse 2**): **Steg und Abstrahlung eines Instruments kommen aus
einem Körper in der Form von KB1 a** — Moden mit Frequenz, Dämpfung, Wert am Stegpunkt und Abstrahlgewicht, darüber der
statistische Teil. Woher die Moden kommen, entscheidet ein Haltepunkt je Instrument nach der Recherche: aus einem Bauplan
mit `InstrumentBody`, wo Maße belegt sind; sonst aus Plattenwerten über den statistischen Teil und den belegten tiefen
Moden (Cembalo: Helmholtz 37 Hz nach Bader 2025). Der Luftraum zieht aus `harvest/…/gemeinsam/Koerper` nach
`InstrumentBody` (F-K1 a). Ein Werkzeug schreibt die Stegmoden mit Abdruck des Körpers als Daten in die Tafel des Kerns
(IK2-11 a); der Kern liest `InstrumentBody` nicht. Die Richtung der Moden am Steg (2×2) bleibt Annahme mit Vermerk, bis
eine Quelle sie gibt. Grund: Rückwirkung und Abstrahlung sollen aus einer Quelle kommen (KB1 a), und der Steg ist die
gemessene Ursache der Sprünge; er sitzt in der Saitenschleife, eine Faltung nach dem Kern kann ihn nicht ersetzen.
Verworfen: b (die Vorlage um Moden ergänzen, bis der Steg glatt ist — jede Mode ohne Quelle), c (IK2-10 a wörtlich:
`bodyImpulseResponse` als Faltung — lässt die Sprünge unverändert und legt einen Gitarrenkorpus hinter ein Cembalo).
Nicht nachgerechnet: ob der statistische Teil ohne Bauplan Moden liefert — erste Probe in 34k-5. Kippt auf b, als
„gedachtes Instrument“ gekennzeichnet, für ein Instrument, zu dem weder Bauplan noch Plattenwerte zu finden sind.

✅ **PD1 a** (Patrik S194): **Die Gruppe *Pedals* kommt mit 34k-7 in die Tafel**, zusammen mit dem Mitschwingen je Note —
sieben Werte C–H (−1/0/+1), die die mitschwingenden Saiten der Harfe stimmen. Bis dahin trägt die Harfe ihre 47 Saiten
in C-Dur unter *Sympathetic strings*, der Clip stimmt sie wie IC mit `harfeMitPedalen`. Grund: im Rechenweg Note wirkt
eine Pedalstellung erst mit dem Mitschwingen; ein Regler ohne Wirkung wäre im Creator ein falsches Versprechen, und die
Abdrücke gestimmter Werte hingen an einer Größe, die nichts rechnet. Die Tafel wird erst mit den Dateien (34k-9) fest,
also ändert sich bis dahin keine Datei. Verworfen: b (sieben Ganzzahlen schon in 34k-2, ohne Wirkung bis 34k-7). Kippt,
wenn vor 34k-7 etwas die Pedale aus der Tafel lesen muss.

✅ **PD2 a** (Patrik S228; **34k-7d-6, ersetzt in GZ8 a die Stufe an der Harfe**): **Es schwingen die Saiten mit, deren klingender Ton unter dem Diagramm der Pedale 0, 5 oder 7 Halbtöne modulo 12 von der gespielten Note liegt.** Grund: die Auswahl folgt dem, was sie begründet — gemeinsamen Teiltönen mit der gespielten Saite; die Stufe zählt Saiten, nicht Töne, und lässt eine Saite im Einklang (D♯ und E♭) aus. Größte Abweichung gegen alle 46 Saiten (`../modellierung/gezupfte-saite/proben/2026-11-30_S228_harfe_pedale.txt`, bis 8 kHz; 11 Fälle in fünf Diagrammen / 6 Fälle in C-Dur mit Tritonus und schwarzen Tasten): Klang 0,17 LU, 1,1 dB / 0,40 LU, 0,3 dB (1–20 Saiten); Stufe **2,98 LU, 4,4 dB** / 0,36 LU, 0,3 dB (19–20); Stufe und Einklang, ebenso Stufe und Klang 0,17 LU, 1,1 dB / 0,36 LU, 0,3 dB (19–27). In C-Dur ändert sich an den weißen Tasten nur F und H (13 statt 19–20 Saiten); an C♯ und D♯ schwingt keine mit. Verworfen: b (Stufe und Einklang), c (nur die Stufe). Kippt auf b, wenn am gebauten Kern ein Fall mit a über 2 LU oder 3 dB liegt und mit b darunter.

✅ **PD3 a** (Patrik S228; **34k-7d-6, erweitert PD1 a**): **Das Diagramm bestimmt die gespielte Saite: geben zwei Saiten den Ton, gilt die in ♮, sonst die in ♯, sonst die in ♭ (Annahme); ist die Note unter dem Diagramm nicht spielbar, spielt die Saite der Taste mit eigenem Pedal (KQ22 a). Die nicht gespielte Saite schwingt mit ihrem Pedal mit.** Grund: sonst stünde dieselbe Saite in zwei Stellungen zugleich. Dieselbe Taste auf ihrer anderen Saite (13 Tasten, ohne Mitschwingen): −2,6 … +3,3 LU, Nachklang bis 3,5 dB (Taste 90 9,3 dB). Der Stegpunkt ist die Öse der Saite — die Taste, wenn es die Saite der Taste ist, sonst ihre weiße Taste; die Körperdatei trägt ihn schon, der Kipppunkt von KQ22 a (neue Bauplan-Fassung) tritt nicht ein. Mit dem Diagramm in C-Dur spielt jede Taste ihre Saite wie vorher. Verworfen: b (Pedale nur für das Mitschwingen). Kippt auf b, wenn eine Pedalstellung den Klang der gespielten Note nicht ändern soll; die Reihenfolge kippt mit einer Quelle.

✅ **PD4 a** (Patrik S228; **34k-7d-6, ergänzt ZK1 a**): **Jede Saite der Harfe bekommt je Stellung ihren eigenen Eintrag der Tafel des Umlauf-Filters: 58 neue, zusammen 138; die 80 bisherigen bleiben unverändert.** Der Eintrag nennt die weiße Taste seiner Saite (`stringKey`; −1 = die Saite der Taste), das Pedal ist `key` − `stringKey`. Grund: ein fremder Eintrag verfehlt UL2 a — der Nachbar bis 59 Cent (über 3 Cent an 32 von 58), der eigene in ♮ neu gestimmt bis 5,9 Cent (26 von 58) und 5,9 % Verlust. Entworfen S228 in Sekunden je Saite: alle 58 halten UL2 a, ≤ 0,30 Cent, ≤ 1,3 %. Verworfen: b (Eintrag in ♮), c (Eintrag der Taste).

Gebaut S228 (34k-7d-6): Gruppe *Pedals* (sieben Werte), `pedalMechanism` unter *Strings*. Bezug `werte/zupf_pedale.txt` (Harfe 51 Es-Dur, 59 Ces-Dur, 63 im verminderten Septakkord, 48 Ganzton, 61 C-Dur): geglättet ≤ 0,004 LU, Abfall ≤ 0,03 dB, Teiltöne ≤ 0,15 Cent; an den Punkten der mitschwingenden Saiten bis 0,43 / 0,91 dB (0–1 / 1–3 s) neben dem genauen Umlauf, aber ≤ 0,074 dB neben derselben Rechnung **mit dem Filter der Tafel**: die Abweichung ist die des Filters (≤ 0,3 Cent), nicht der Schleife — Saiten im Einklang bewegen sich mit ±0,15 Cent um bis 3,4 dB (`../modellierung/gezupfte-saite/proben/2026-11-30_S228_pedale_einklang.txt`). Der Test prüft diese Punkte gegen die Rechnung mit dem Filter (0,1 dB); damit ist auch die Vermutung aus S227 zur Schwelle 0,3 dB an der Harfe belegt (an Gitarre, Laute und Oud nicht gerechnet).

✅ **HM1 a** (Patrik S229; **vor 34k-7e**): **Das Abklingen der Basstöne je Teilton wird an den Aufnahmen (VCSL-Harfe, TU-Harfe) und am Modell mit derselben Messkette gemessen; danach werden η_A, η_F und η_B der elf Metallsaiten der Harfe gegen alle Zielgrößen vorgelegt. Erst dann ändern sich Vorgaben, Tafel, Bezug und Abdrücke.** Grund: die Werte sind von umsponnenen Gitarrensaiten übertragen (Woodhouse u. a. 2012); an den Saiten 38 und 42 rechnet das Modell bei 123 Hz 0,57 und 0,58 1/s, gemessen ist die Saite samt Boden 0,21 und 0,11 1/s (Le Carrou u. a. 2009 Tab. II; `../modellierung/gezupfte-saite/proben/2026-12-01_S229_harfe_metallsaiten_verlust.txt`) — 2,7- und 5,3-mal zu viel. Nachklang und Tonlänge der Harfe in 34k-7e hängen daran; ein Ton der App ist höchstens 30 s lang (`kToneMaxSeconds`). Verworfen: b (erst 34k-7e, dann 34k-7f), c (bekannte Abweichung). Kippt auf b, wenn die Aufnahmen im Bass nicht lang genug ausklingen, um die Saite zu trennen.

✅ **HM2 a** (Patrik S229; **Ergebnis von HM1 a, vor 34k-7e**): **Die elf Metallsaiten der Harfe bekommen η_F 2,5·10⁻⁵, η_A 0,2 1/s, η_B 1,2·10⁻² (bisher 5·10⁻⁵, 1,1 1/s, 2·10⁻², von der Gitarre übertragen). Gitarre, Laute und Oud bleiben.** Grundlage (`../modellierung/gezupfte-saite/proben/2026-12-01_S229_harfe_metallsaiten/`): Energieabfall je Teilton an der VCSL-Harfe (E1–F2) und der TU-Harfe (B0–G2), 15 von 22 Dateien, gegen das Modell mit Steg, Dämpfer und zwei Polarisationen (gerechnet, ohne mitschwingende Saiten). Abstand der Abklingraten rms über sechs Bänder, 400 Ziehungen der Dateien: bisher 0,97 Oktaven, a 0,59 (0,45–0,74), b (Luft nach Woodhouse & Lynch-Aird, 2,5·10⁻⁵, 1·10⁻²) 0,64, c (frei: 0 / 0,4 / 1,2·10⁻²) 0,36. Die direkte Grenze aus Le Carrou u. a. 2009 (Saiten 38 / 42 bei 123 Hz, 0,21 / 0,11 ± 0,01 1/s samt Boden): a 0,111 / 0,115, b 0,113 / 0,113, c 0,201 / 0,205 — c verletzt sie an Saite 42. Lautheit +0,67 / +0,68 / −0,01 / 0,00 LU an den Tasten 36 / 40 / 48 / 72. Der Rest unter 200 Hz (das Modell nimmt dort zu wenig ab) liegt vermutlich am Boden, getrennt belegt ist das nicht. Verworfen: b, c. Kippt auf c, wenn der Boden unter 200 Hz nachweislich nicht mehr abnehmen kann oder der Nachklang im Hörtest zu lang ist; auf b, wenn eine Messung an umsponnenen Saiten den Verlauf über die Frequenz stützt.

Gebaut S229 (HM2 a): 33 Einträge der Tafel neu (Metallsaiten samt Pedalen), jede Stelle hält UL2 a (≤ 0,29 Cent, ≤ 0,70 %); Bezug, Mitschwingen, Pedale und die drei Abdrücke der Harfe bei Taste 25 neu (J82), die übrigen Instrumente gleich; eng 75 / 75 unter beiden Compilern. Der Kernton mit Mitschwingen und Boden, gemessen wie die Aufnahmen (acht Basstöne, Messfall `LUMIVIZ_HM2_MEASUREMENT`, `kern.txt`): 0,57 Oktaven an den Aufnahmen — HM1 a verlangt dieselbe Messkette, das ist damit erfüllt. Folge: `tail` nennt rund 67 s an jeder Taste mit mitschwingenden Saiten (vorher 12 s), die Grenze der App liegt bei 30 s.

✅ **NK1 a** (Patrik S229; **34k-7e, ändert NF1 a und seinen Kipppunkt Rechenzeit**): **Der Kern rechnet auf Wunsch blockweise weiter; die App faltet jeden Block und beendet den Ton, sobald der Druck nach dem Notenende über 0,4 s um 60 dB unter dem lautesten Fenster liegt, spätestens bei 30 s (`kToneMaxSeconds`) mit kurzer Ausblendung. `tail` nennt weiter die obere Grenze. Der Teil bis zum Ende ist Bit für Bit wie am Stück gerechnet. Gilt für jeden Kern mit `bridgeInJob`.** Grund: nach HM2 a nennt `tail` rund 67 s an jeder Taste mit mitschwingenden Saiten, am Hörort fällt der Ton nach 4,2–34,8 s um 60 dB (zwölf Tasten, je 0,1 / 0,5 / 2 / 5 s gehalten; Mittel 13,1, Median 11,6 s; zwei von 48 Fällen über 30 s, dort −55 und −58 dB; `../modellierung/gezupfte-saite/proben/2026-12-01_S229_harfe_metallsaiten/nachklang_kern.txt`). Die Rechenzeit liegt bei 0,3–0,5 s je Sekunde Ton (Anhalt, Kühlung ungetauscht): rund 6 statt 14 s je Ton. Die Stegkraft taugt nicht als Maß (Taste 96 2,6 statt 6,6 s, Taste 48 30 statt 21 s). Verworfen: b (Ausklang je Taste gestimmt wie ZV13 a — hängt an Körper und 2187 Pedalstellungen), c (30 s für jeden Ton). Kippt auf b, wenn die blockweise Rechnung nicht Bit für Bit gleich dem Stück ist (die Quelle rechnet heute über die ganze Länge — zuerst zu prüfen). Nicht gemessen: Gitarre, Laute, Oud.

Gebaut S229 (34k-7e): `InstrumentCore` 0.11.0 (`fixedRate`, `beginAtBridge`, `Resampler`), `InstrumentModels` 0.22.0 (`Loop` in Stücken, mehrere Zupfe, `computePluckClip`, Capo), in der App `loop/BridgeTone` (Faltung je Stegpunkt in Blöcken von 0,5 s, Ende am Druck beider Hörorte zusammen), `SoundboardInSound::bridge`, der Körper im Creator auch für `bridgeInJob`. **NK1 a:** in Stücken Bit für Bit wie am Stück (vier Instrumente); der Kipppunkt tritt nicht ein, die Quelle hängt seit VL3 a nicht an der Länge der Note. Der Ton gegen `convolveWithSoundboard` je Punkt ≤ −142 dB (gerechnet mit den Maßstäben des Flügels, der Pegel kommt mit 34k-9); Ende der Harfe 60 nach 10,8 s, Gitarre 57 7,8 s, Cembalo 60 1,2 s, danach höchstens −61,7 / −62,2 / −84,1 dB in den folgenden Sekunden. **RU1 a:** Umsetzer im Durchlass ≤ −128,9 dB Fehler, 23 kHz −131,5 dB. **BZ1 a:** Clip minus Summe der Noten Harfe −250, Gitarre −257, Laute −257 dB. Die Summe der App gegen den vollen Clip mit Dämpfern (Leistung der Stegkraft, nur Bericht): Harfe −0,8 dB (0–1 s) / −5,9 dB (1–2 s), Gitarre −0,01 / +9,7 dB, Laute −0,1 / −0,2 dB — bewusst nach GZ3 a und NF1 a: an der Gitarre dämpft der Clip die Saiten, die in der Summe frei klingen; an der Harfe klingt im Clip die zweimal gezupfte Saite bis zur letzten Note. **Capo** (Lesart, aus ZK2 a): der Bund zählt ab dem Capo, die Lage ab dem Sattel — der Unterschied ist das Capo, die leeren Saiten klingen um so viele Bünde höher. Der Abdruck der Körperdatei geht in `instrumentFingerprint` und in den Abdruck beim Einfrieren ein (beides fehlte auch beim Flügel, FZ2 a).

✅ **RU1 a** (Patrik S229; **34k-7e**): **`CoreInfo` nennt die feste Rate des Kerns; die App rechnet die Schicht samt Faltung bei dieser Rate (48 kHz) und setzt den Stereoton einmal auf ihre Rate um. Der Umsetzer kommt als eigener Baustein in `InstrumentCore` (Kaiser-Sinc, 147 / 160); die übrigen Kerne bleiben Bit für Bit.** Grund: `pluckNote` rechnet nur bei 48 kHz und gibt sonst Stille, Engine und Pegelmessung laufen bei 44,1 kHz; Bezug und Weg des Programms bleiben so bis zum letzten Schritt gleich. Gerechnet: Durchlass bis 20 kHz ±0,000003 dB, Sperre ab 22,05 kHz −130 dB mit 199 Werten je Ausgangswert, 18 Mio. Multiplikationen je Sekunde Stereo. Verworfen: b (der Kern setzt jede Stegkraft um, die App faltet bei ihrer Rate), c (Schleife und Tafel je Rate). Kippt auf b, wenn ein anderer Aufrufer den Kern ohne App bei fremder Rate braucht.

✅ **BZ1 a** (Patrik S229; **34k-7e, berichtigt den Bezug der Linearität**): **`computePluckClip` entsteht neu in `InstrumentModels/zupf` auf der Schleife von Rechenfassung 2: mehrere Zupfe je mit Beginn und Saite, alle beteiligten Saiten in einer Schleife. Der Test verlangt bei gleichem Saitensatz und ohne Dämpfer Clip minus Summe der Noten unter −120 dB (doppelte Genauigkeit); dazu berichtet er ohne Schwelle, wie weit die Summe der App an Gitarre und Harfe vom vollen Clip abliegt.** Grund: die alte Funktion ging mit Rechenfassung 1 (ZB1 a); gleich sein können Clip und Summe nur so, gegriffene Saiten, die Auswahl der Harfe je Note und das Notenende weichen nach GZ3 a und NF1 a bewusst ab. Verworfen: b (nur prüfen, dass die App addiert), c (Bezug aus Python). Kippt auf c, wenn a über −120 dB liegt und die Ursache im Kern nicht zu trennen ist.

✅ **EK1 a** (Patrik S231; **34k-7f, Feinzug am Grundton**): **Jede Saite wird über ihren Zug so gestimmt, dass ihr erster Teilton mit Steife am starren Steg auf der gleichstufigen Tonhöhe ihrer offenen Länge liegt; die Harfe in der Stellung ♭, die sie bei Bell trägt. Masse, Länge, Durchmesser, Biegung und Verluste bleiben. Alle fünf Instrumente gleich. Tafel, Bezugsdateien und Abdrücke neu. Im Chor bleibt die Verstimmung um die gestimmte Mitte.** Grund: die Quellen nennen gerundete Werte (Bell 1988 ganze Hertz, Harfe bis −20,7 / +17,5 Cent; Woodhouse u. a. 2012 gerundete T und m, Gitarre Saite 1 +6,5 Cent); ein Instrument wird am Zug auf den klingenden ersten Teilton gestimmt. Probe vor dem Entscheid (`LUMIVIZ_34K_FEINZUG`, heutige Tafel): Harfe am starren Steg −2,2, Teiltöne 2–4 −1,6 Cent; Gitarre −0,3 / +5,0; Laute +2,1 / −10,5 (Taste 40, Bass-Chor in Oktaven); Cembalo und Oud ändern sich um ≤ 0,1 Cent, Lautheit gleich (S231, `proben/2026-12-02_S231_messung_feinzug_cembalo_oud.md`). Verworfen: b (Grundton ohne Steife, nur Harfe und Gitarre — je Instrument verschieden festgelegt), c (Faktor je Taste im Stimmer, gegen den Körper — gibt es am Instrument nicht, Tafel hinge am Körper). Kippt auf b, wenn die neue Tafel an Cembalo oder Oud UL2 a verfehlt; auf c, wenn VG1 entscheidet, dass Töne mit verstimmtem Grundton nicht ausgeliefert werden.

✅ **VG1 b** (Patrik S231; **34k-7f, Kipppunkt von GZ9 a**): **Die Verstimmung des Grundtons durch den Körper bleibt, wo der Körper sie trägt: an der Gitarre (gemessener Körper) und an der Oud (Lagen an der Quelle geprüft, eine Höhe der Stegadmittanz nennt die Quelle nicht). Der Körper der Laute wird gegen die ganze Kurve von Woodhouse 2021 Abb. 1 nachgestellt statt nur gegen die Höhen von vier Spitzen; der Test prüft dann auch zwischen den Spitzen. Bis dahin ist die Verstimmung des Grundtons an der Laute eine bekannte Abweichung. ±10 Cent gelten für die Teiltöne 2–4; der Grundton steht im Bericht ohne Schwelle.** Grund: an g34 ist die Verstimmung bestätigt (0,94 / 0,79 der gemessenen Spanne, S230); an der Laute liegt die Stegadmittanz zwischen Chor 1 und 2 zwischen den Spitzen 7–10 dB über der Messung (175–247 Hz und 440 Hz; an den Spitzen 131 / 277 Hz ≤ 1 dB), die Senke bei 160 Hz (−46 dB) fehlt — die Dämpfung ist nur an den Höhen der vier Spitzen angepasst, die Spitze 277 Hz liegt bei 263,5 Hz (−4,9 %) und 4,7 dB zu hoch (`proben/2026-12-02_S231_laute_admittanz.txt`). Neun der elf Tasten der Laute mit Grundton über 10 Cent liegen auf dieser Flanke; geschätzt (Verstimmung etwa wie der Blindanteil) bleiben mit der gemessenen Höhe rund drei. Verworfen: a (die Verstimmung überall behalten — an der Laute ist sie ein Fehler des Bauplans). Kippt, wenn die Laute an der ganzen Kurve nur unter Verlust der vier Spitzen oder von GZ14 a nachzustellen ist (dann neu vorlegen), oder wenn die Oud ebenfalls belegt sein soll (Auftrag an die Werkbank nach ihrer Stegadmittanz).

✅ **TL1 a** (Patrik S231; **34k-7f, Prüfung der Teiltöne im Chor**): **Der Bezug S222 rechnet die Fälle mit zwei Saiten im
Chor (Laute, Oud) zusätzlich mit dem Filter der Tafel (die Reihen längs der Bünde wie der Kern, das Glied am Grundton
gestimmt; `teiltonfilter`). Die Teiltöne dieser Fälle werden gegen diese Rechnung geprüft, gegen den genauen Umlauf nur
gemeldet — dieselbe Regel wie bei den Pedalen (S228) und beim Mitschwingen der Harfe.** Grund: nach EK1 a rutschte Teilton 11
an Laute 39 mit 59,6 dB unter dem stärksten in die Zählung (Kern 8,7 Cent, 12,3 dB daneben); ±0,15 Cent zwischen den zwei
Saiten des Chors bewegen ihn im Bezug selbst auf −96,8 / −75,9 dB, die übrigen Teiltöne ≤ 0,1 dB
(`../modellierung/gezupfte-saite/proben/2026-12-02_S231_laute39_teilton11.py` / `.txt`). Mit dem Filter liegt er bei
−127,5 dB, unter der Zählgrenze; die gezählten Teiltöne von laute_39 und oud_45 liegen mit dem Filter auf Hundertstel-dB wie
genau. Die Rechnung des Filters steht seither im Bezug S222 (`eintrag_an`, `filter_umlauf`); die Probe der Pedale S228 nimmt
sie von dort.

✅ **VK1 a** (Patrik S231; **VL7 a, was geprüft wird**): **VL7 a prüft je Stichsaite die Wirkung der Anpassung statt der
Faktoren: die Lage der Teiltöne 1–30 der steifen Saite mit T′ und EI′ des Kerns gegen die mit den Faktoren des Bezugs und den
Rest gegen den des Bezugs, je ≤ 10⁻³ Cent; die Faktoren werden gemeldet.** Grund: an Cembalo T29 hat die Anpassung ein
flaches Tal — der Bezug springt bei Zug · (1 ± 10⁻¹⁵) um 10⁻⁹ / 10⁻⁷ in den Faktoren, der Kern liegt 1,2·10⁻⁸ / 9,7·10⁻⁷
daneben (beide Compiler Bit für Bit gleich), der Rest 0,268212 gegen 0,268223 Cent, die Teiltöne 1–30 ≤ 2,05·10⁻⁵ Cent.

✅ **LK1 a** (Patrik S231; **VG1 b, Zielgrößen des Lautenkörpers, erweitert KQ11 a**): **Zielgrößen sind am Messpunkt der
Quelle mit Saitenlast 2,47 N s/m (1) die ganze gemessene Kurve aus Woodhouse 2021 Abb. 1, 100–1000 Hz, je Terzband das
Mittel Modell minus Messung ≤ 3 dB; (2) die vier Spitzen 132 / 277 / 341 / 476 Hz nach KQ11 a (Lage 5 %, Höhe ±6 dB);
(3) die Breite bei −3 dB der Spitzen 132 / 341 / 476 Hz auf ±30 % (gemessen 5,8 / 20,9 / 14,0 Hz; 277 Hz ist eine
Doppelspitze und zählt nur über Lage, Höhe und Band).** Grund: der Körper hielt KQ11 a, lag aber in den Terzbändern
100–700 Hz +8 / +4 / +9 / +7 / +4 / −4 / +7 / +10 / +11 dB über der Messung, seine Spitzen 1,6- bis 3-mal zu breit — die
Dämpfung war gegen zu kleine modale Massen getauscht.

✅ **LK2 a** (Patrik S231; **Suchraum des Lautenkörpers**): **Frei sind Decke (1,4–3,0 mm), Balken (Höhe in der Mitte, an den
Enden, Anteil des zweiten, Lage der zwei untersten ±15 mm), Stegleiste (Masse, Höhe), Anteil der Rose offen, die Querwerte
des Holzes E_y, G_xy, G_yz zwischen Sitka (Abdallah u. a. 2026 Tab. 1) und Fichte (Chabassier u. a. 2013 Tab. I),
Dämpfung α = b f + c; fest bleiben Umriss, Rose, Lage und Länge des Stegs, Volumen, Rand.** Grund: mit dem besten
Dämpfungsgesetz und der besten Güte der Luft blieb jede gerechnete Variante bei Schärfe ≥ 3,6, die Bänder über 500 Hz
+4 … +12 dB; das Holz der Laute ist nicht gemessen, seine Querwerte wirken stark (S197 §5). Kipppunkt: findet die Suche
gleich gute Lösungen mit sehr verschiedenem Holz, wird das Holz festgehalten und als Annahme gekennzeichnet.

✅ **LK3 a** (Patrik S231; **die Luft der Rose**): **Die Güte der Luft ist eine freie Größe der Suche (8 … 60), Mündungsmodell
wie bisher, im Bauplan als angepasster Wert gekennzeichnet.** Grund: das Modell „Geometrie“ (KQ71 a) nimmt keine Löcher in
der Platte, und für die Laute gibt es keinen gemessenen inneren Verlust — beide Wege hätten eine angepasste Zahl, die Ziele
sehen die Luft nur an der Mode bei 132 Hz. Prüfwert: die Rose strahlt bei 132 Hz mit einer Güte von rund 30 ab (Kolben in
der Wand, 68,8 cm² offen), die gemessene Spitze hat f / Breite 22,8, der innere Rest läge um 95. Kipppunkt: trifft die
Suche Höhe und Breite nur mit einer Güte weit über 30, ist sie unphysikalisch — dann die Öffnung aus ihrer Geometrie
(Bibliothek erweitern).

✅ **LK4 a** (Patrik S231; **der Rand der Decke im Suchraum**): **Eine dritte Suche mit festem Holz und der Drehfeder des
Randes als freier Größe (ein Wert für den ganzen Rand, 10⁴ … 10⁹ N).** Grund: zwei Suchen mit eingespanntem Rand
(`../modellierung/gezupfte-saite/proben/2026-12-02_S231_laute_suche.py`; Holz frei Schärfe 1,60, Holz fest nach dem
Kipppunkt von LK2 a 1,53 — unter den guten Fassungen streuten E_y, G_xy, G_yz über den ganzen Bereich) trafen die Deckenmode
bei 341 Hz nicht (366 Hz, +7,5 %); eine Drehfeder 10⁵ N zog sie an der besten Fassung auf 347 Hz. Befund: der nachgiebige
Rand geht bei großer Feder nicht ganz in den eingespannten über (10⁹ / 10¹⁰ N: 358–359 Hz gegen 366 Hz).

✅ **LK5 a** (Patrik S231; **Bauplan der Laute**): **Die Fassung der dritten Suche wird der Bauplan der Laute: Decke 2,86 mm;
Balken 11,7 mm in der Mitte, 6,2 mm an den Enden, der zweite zu 82 %, der unterste 15 mm höher, der zweite 6,8 mm tiefer;
Stegleiste 14,6 g, 12,6 mm hoch; Rose zu 84 % offen; Holz Sitka (Abdallah, Annahme); Rand als Drehfeder 2,6·10⁴ N;
Dämpfung α = 54 1/s; Güte der Luft 26,5. Der Test prüft LK1 a mit bekannten Abweichungen mit Wert (rot, wenn eine wächst
oder verschwindet): Breite 341 Hz −45 %, 476 Hz +46 %, Bänder 290–450 Hz −4,0 / −3,6 dB, 700–1000 Hz +4,3 / +4,3 / +3,5 dB.**
Gegen die Ziele (Netz 1 kHz): Bänder 100–250 Hz +1,8 / −1,5 / +3,5 / +1,1 dB, Spitzen +0,2 / −4,7 / +1,0 / +3,9 % und
−3,8 / +1,4 / +0,3 / −0,7 dB, Breiten +33 / −45 / +46 %, Schärfe 1,52 (heute 3,4); am Netz für 5 kHz gleiche Moden. Drei
Stellen trifft keine der drei Suchen, auch nicht mit Dämpfung je Mode frei (Schärfe 1,37): sie hängen am Modell der Decke
auf starrer Muschel. Kipppunkt: wird die Verstimmung des Grundtons der Laute (VG1) am gebauten Kern damit nicht kleiner,
sind Bänder und Spitzen nicht die Stellschraube. **Noch nicht gebaut** (nächste Sitzung).

✅ **LK6 a** (Patrik S232; **Dämpfung und Luft der Laute am Netz des Körpers, ändert LK5 a**): **Die Decke bleibt nach LK5 a;
Dämpfung α = 0,00008 f + 39,07 1/s und Güte der Luft 30,2 werden am Netz des Körpers angepasst (5 kHz, Moden bis
1,5 kHz). Der Test prüft LK1 a mit allen bekannten Abweichungen mit Wert: Bänder 159–200 Hz, 252–317 Hz, 317–400 Hz und
504–800 Hz, Breiten 341 / 476 Hz.** (Vorgelegt war „504–1000 Hz“ aus der Rechnung mit Moden bis 1,5 kHz; am Körper mit
Moden bis 5 kHz hält das Band 800–1000 Hz mit +2,6 dB.) Grund: die Suche S231 rechnete am Netz für 1,5 kHz; am Netz des Körpers liegt die
zweite Mode des Paars um 480 Hz 0,8 % tiefer (489,4 statt 493,3 Hz), die Spitze bei 476 Hz wird +73 % statt +46 % breit,
die Fassung von LK5 a hat dort Schärfe 2,43 statt 1,52 — Dämpfung und Güte waren an einem Netz angepasst, das der Körper
nicht hat. Gerechnet (`../modellierung/gezupfte-saite/proben/2026-12-03_S232_laute_feinnetz.py`): a Schärfe 1,88, alle
vier Spitzen halten KQ11 a, Breiten +10 / −56 / +56 %; LK5 a wie entschieden 2,43; eine enge Nachsuche der Decke am
feinen Netz (±10 % der Spanne, 1408 Fassungen) 1,55, aber 277 Hz −5,9 % außerhalb von KQ11 a. Die Liste der bekannten
Abweichungen von LK5 a war unvollständig (Band 159–200 Hz, Breite 132 Hz fehlten) und nannte die Bänder um 300 Hz
„290–450 Hz“ (die Terzbänder der Suche sind 252–317 und 317–400 Hz). Kipppunkt: zeigt der Messfall 34k-7f, dass die
Verstimmung des Grundtons der Laute an der Breite um 341 Hz hängt, folgt eine volle Suche am Netz für 5 kHz.

Gebaut S232 (LK5 a, LK6 a): `make_lute.py`, Bauplan und Körper der Laute neu (87 Moden bis 5 kHz, 13 s), am Körper
Schärfe 1,88; der Fall „Luftraum die mitgelieferte Laute“ prüft LK1 a ganz (Terzbänder aus der Kurve der Probe S197,
Spitzen, Breiten) mit den bekannten Abweichungen mit Wert; Bezüge S222 / S227 neu (nur die sechs Lautenfälle ändern
sich), SR1 a mit den Stichproben der neuen Laute. Messfall 34k-7f an Prüfkörpern mit 16 Orten, alter gegen neuer Körper
(`../modellierung/gezupfte-saite/proben/2026-12-03_S232_messung_laute_koerper_alt|neu.md`): die Verstimmung des
Grundtons wird kleiner — Stegkraft schlimmste −25,4 → −10,5 Cent, über 10 Cent 6 → 1 Taste; Druck über 10 Cent 11 → 3
Tasten — **der Kipppunkt von LK5 a tritt nicht ein**. Offen: der Druck an Taste 60 mit −43,3 Cent (Stegkraft +0,4,
Teiltöne 2–4 +2,2 Cent; vorher +0,9), nicht erklärt; die Lautheit über GZ14 a: Spanne 13,2 → 15,4 LU (größter / mittlerer
Sprung 10,7 / 2,7 LU halten) — die Basstasten werden leiser, weil der Körper unter 130 Hz näher an der Messung liegt
(Modell minus Woodhouse Abb. 1 bei 70–85 / 85–100 / 100–126 Hz alt +16,3 / +13,3 / +8,7, neu +9,7 / +6,7 / +1,9 dB).

✅ **LH1 a** (Patrik S232; **die Spanne der Lautheit der Laute über GZ14 a**): **Der Körper bleibt nach LK6 a. Die Spanne der
Laute von 15,4 LU ist eine bekannte Abweichung mit Wert (Ursache: der Körper liegt unter 130 Hz näher an der Messung, die
Basstasten 38–41 werden 1–4 LU leiser; größter und mittlerer Sprung 10,7 / 2,7 LU halten). Der Bass der Laute wird ein
offener Punkt in 34k-7f: Saiten und Zupf der Chöre 1–4 gegen die Quellen, dazu der Druck an Taste 60 (−43,3 Cent).**
Grund: die Grenze wird überschritten, weil der Körper sich zur Messung hin bewegt hat, und das ist gemessen; der Wert hält
die Abweichung sichtbar (rot, wenn sie wächst), ohne etwas zu sperren, was die Klärung des Basses ändert. Kipppunkt:
zeigt die Klärung, dass Saiten oder Zupf im Bass zu schwach sind, entfällt die Abweichung.

Befund S232 zu LH1 a (am Seitenbild bzw. am Text der Quellen, nach dem Bau gelesen): **Saiten.** Die Saiten der Laute
im Kern (`pluck/Strings.cpp`, `lute()`) sind Durchmesser für Durchmesser und Werkstoff für Werkstoff die aus Woodhouse &
Lynch-Aird 2019 Tab. II; Elastizität und Dichte sind die aus Tab. I (Nylon E′ = 4,5 + 39σ GPa, E″ 0,25 GPa, 1070 kg/m³;
Fluorcarbon 3,2 + 41σ, 0,18, 1800). Achtung, die Zählung: in der Quelle ist Chor 1 der höchste (392 Hz, einzeln) und
Chor 8 der tiefste (73,4 Hz); die „Chöre 1–4“ von LH1 a sind die Basschöre 8–5 der Quelle, die leeren Tasten 38 / 41 / 43
/ 48. Gemessen hatte die Quelle die vier Fluorcarbon-Saiten an der Laute dünner als nominal (Abb. 3: 1,57 / 1,33 / 1,22 /
0,88 statt 1,60 / 1,40 / 1,25 / 0,91 mm) — im Kern stehen die Nennwerte; das macht den Zug 4–10 % kleiner, die Bässe also
eher leiser, und erklärt die Spanne nicht. Die Quelle zeigt, dass alle Chöre etwa gleichen Zug tragen (rund 30 N, „some
historic evidence for choosing strings of equal tension“): bei gleicher Auslenkung gleiche Kraftstufe je Chor. **Zupf.** Für
die Laute ist nichts gemessen (Recherche S202, §2.5); Ort 16 cm und Auslenkung 2 mm gelten für alle Tasten gleich (ZD2 a),
ändern die Spanne also nicht. Die einzige noch nicht gelesene Quelle mit Zupfen an der Laute ist Woodhouse 2017 („Influence
of damping and nonlinearity in plucked strings“, Acta Acust. united Ac. 103, 1064–1079; Woodhouse 2021 verweist für die
Laute darauf; frei als eingereichte Fassung im Repositorium der Universität Cambridge). **Taste 60** (Druck −43,3 Cent,
Stegkraft +0,4): die Kopplung des Grundtons an die stärkste Deckenmode — 261,6 Hz liegen 16 Cent unter der Mode bei
264,0 Hz (η 0,024). Im Druck 0,1–0,5 s trägt die untere Mode des gekoppelten Paars den Grundton (Spitzen 257,7 / 267,6 Hz),
über 2 s die beiden Saiten des Chors (261,1 / 262,1 Hz); an der Stegkraft fehlt der Grundton dort ganz (die Messung nimmt
die Teiltöne 2–8). Am Bezug S222 ohne Mitschwingen −28,4 Cent; mit der Mode an der gemessenen Lage 277,1 Hz −12,0 Cent an
Taste 60 und −34,3 Cent an Taste 61 (`../modellierung/gezupfte-saite/proben/2026-12-03_S232_laute_taste60.py` / `.txt`) —
die Erscheinung wandert mit der Mode; an der gemessenen Laute läge sie an Taste 61. Keine Abweichung des Kerns: die Lage
der Mode hält KQ11 a (−4,8 %).

✅ **LH2 a** (Patrik S232; **Woodhouse 2017 vor dem Abschluss des Bassbefunds**): **Woodhouse 2017 wird geladen und gelesen;
steht dort Zupf oder Pegel je Chor an der Laute, wird der Bass dagegen geprüft, sonst wird der Punkt geschlossen.** Grund:
die einzige benannte Quelle zur Lücke war frei zugänglich und ungelesen. Ergebnis (geladen aus dem Repositorium der Universität
Cambridge, eingereichte Fassung vom 11.10.2017, 23 Seiten, nach `…\cmake\quellen\gezupfte-saite\` mit Prüfsumme): **gemessen
sind vier Nylonsaiten des Diskants an einer Gitarre**, gleich gestimmt, mit dem Daumen „in the manner of a lutenist“ und mit
einem reißenden Draht (1,5 N) gezupft (S. 1–2); Zupf oder Pegel je Chor an einer Laute stehen nicht darin. Zum Zupf nur eine
Vermutung ohne Messung (S. 18, am Seitenbild): Spieler zielen auf eine Lautheit und regen eine Saite mit kleinerem Zug darum
mit größerer Auslenkung an. Damit gilt der zweite Teil von LH2 a: **der Bass der Laute ist geschlossen** — Saiten nach der
Quelle, Zupf für alle Tasten gleich, der leise Bass folgt aus dem Körper unter der Luftmode; die Spanne von 15,4 LU bleibt
bekannte Abweichung mit Wert (LH1 a). Kipppunkt: kommen Aufnahmen einer Laute mit Pegel je Chor dazu, wird der Zupf je Chor
daran gestellt.

✅ **RK1 a** (Patrik S232; **die Rechenzeit einer Saite gegen GZ8 a**): **Die Schleife wird schneller gebaut, ohne dass sich ein
Ergebnis ändert (lokale Zeiger ohne Überlappung, die vier Bahnen der Projektion als Lanes); die Grenze 4,6 % für eine Saite ohne
Mitschwingen bleibt; was danach darüber liegt, wird mit Zahlen neu vorgelegt, AVX2 im Bau als eigene Frage.** Grund: die Schleife
lief skalar (clang vektorisierte die Moden nicht), der Umbau ändert keinen Klang. Gebaut S232 in `pluck/Loop.cpp`
(`Loop::State::advance`): `__restrict`-Zeiger auf die Felder der Moden, `w` und `A`, die Grenzen `N`, `D`, `P` lokal (ein Feld
des Zustands las der Compiler nach jedem Schreiben neu: „uncountable loop“), die Projektion mit Lanes — jede Rechnung in derselben
Reihenfolge; vektorisiert sind Rekursion, Rückweg und das Produkt mit `A`. Bit für Bit gleich: `*34k-7*,*InstrumentModels 34d*,…,*HM2 a*`
86 / 86 unter Release-clang und Testing-MSVC (darin die 45 Abdrücke `zupf_ic`). Messfall RK1 (neu, `LUMIVIZ_RK1_MEASUREMENT`; nicht in
Ruhe, Tctl 98–100 °C), eine Saite ohne Mitschwingen vorher / nachher: Laute 3,9–4,7 / 2,1–2,7 %, Harfe 6,6–7,9 / 3,0–4,2 %, Oud 8,5–9,1
/ 4,2–5,0 %, Gitarre 9,2–10,1 / 4,3–4,8 %, Cembalo 15,2–19,5 / 6,6–10,7 %; mit Mitschwingen Laute 26 / 19 %, Gitarre 30 / 18 %, Oud
32 / 22 %, Harfe an Taste 64 67 / 42 % (`../modellierung/gezupfte-saite/proben/2026-12-03_S232_rk1_rechenzeit_vorher|nachher.md`).
Der Kipppunkt (Gewinn unter 30 %) tritt nicht ein. Über 4,6 % bleiben Oud (bis 5,0 %), Gitarre (bis 4,8 %), Cembalo (6,6–10,7 %);
dazu der Aufbau je Note, rund 0,1 s je gezupfter Saite (Quelle per FFT 2¹⁹) — offen als RK2.

✅ **RK2 a** (Patrik S232; **die Reste über 4,6 % nach RK1 a**): **Zwei Schritte, beide Bit für Bit gleich: (1) die Quelle holt die
Merkwerte des Verlusts einmal je Saite statt je Frequenz; (2) die Moden in einer eigenen Übersetzungseinheit, skalar und mit AVX,
zur Laufzeit über CPUID gewählt, beide Wege gegeneinander Bit für Bit geprüft. Was danach über 4,6 % liegt, wird bekannte
Abweichung mit Wert.** Grund: 15–25 % schneller ohne Änderung am Klang, ohne einen Rechner ohne AVX auszuschließen (`-mavx2` für die
ganze Bibliothek wäre gleich schnell, schlösse ihn aber aus). Befund vor dem Bau (Messfall RK1 erweitert): eine FFT mit 2¹⁹ Werten
5 ms — der Aufbau sind die 262 000 Auswertungen der Quelle, davon 20–35 % Merkwerte unter einer Sperre; die Dämpfer des statistischen
Teils kosten nichts Messbares; an Cembalo T29 hat das Umlauf-Filter der Tafel 101 Glieder (sonst 2–30), am starren Steg allein 4,4 %.
Gebaut S232: `zupf/ModeStep` (`ModeFields`, `ModePath` mit `vor` / `back`, `modePath`, `modesAvxPossible`,
`setModePath`) — der AVX-Weg als 256-Bit-Intrinsics (clang: `target("avx")`, keine Schalter für die Datei; jede Rechnung in
derselben Reihenfolge, kein FMA, die vier Bahnen der Projektion als die vier Lanes), der skalare wie RK1 a; `waveAt` mit den
Merkwerten in der Hand, `sourceInTick` holt sie einmal. Benutzt werden AVX-Befehle (kein AVX2 nötig). Neuer Fall „RK2 a: die Moden
skalar und mit AVX Bit fuer Bit gleich“ (alle fünf Instrumente, je zwei Tasten, Schleife und Note wie im Programm). Messfall
nachher (`../modellierung/gezupfte-saite/proben/2026-12-03_S232_rk2_rechenzeit_nachher.md`; vorher `…_rk2_rechenzeit_sse2.md`, die
Probe `-mavx2` `…_rk2_rechenzeit_avx2.md`; nicht in Ruhe, Tctl um 99 °C): Aufbau 0,105 → 0,075 s je gezupfter Saite; eine Saite ohne
Mitschwingen Laute 1,8–2,5 %, Harfe 2,2–3,4 %, Gitarre 3,1–3,7 %, Oud 3,4–4,2 %, **Cembalo 4,8–5,3 %, an T29 9,1 % — bekannte
Abweichung** (die 389 Moden des Bodens, an T29 dazu das Filter mit 101 Gliedern); mit Mitschwingen Laute 17 %, Gitarre 13 %, Oud 18 %,
Harfe an Taste 64 32 %.

✅ **ZG1 a** (Patrik S233; **34k-8, Artikulationen am Kern**): **34k-8a leitet Up / Down, Palm mute, Harmonic und Tapping am Kern
her, mit Quelle je Wert (Bericht 37 für Flageolett und die Dämpfung durch die Hand, eine Suche der Werkbank für Up / Down und
Tapping, wo nötig); gebaut wird danach (34k-8d).** Grund: GZ1-1 a legt die Spielweisen in den Kern, weil die gegriffene Saite das
Modell des Instruments ist; die Herleitung 34k-6 trägt nur Bend, Slide und Legato (§10), die Saiten-Schicht rechnet die vier mit
von Claude gesetzten Faktoren (`Instrument.cpp`, `stringPerformanceFor`). Die Regler (*Mute*, *Touch*, *Up level*) können als
Spielgrößen bleiben, ihre Wirkung wird hergeleitet. Verworfen: b (die Regeln der Saiten-Schicht in den Kern übernehmen — gesetzte
Werte ohne Beleg im gemessenen Modell). Kippt, wenn für Up / Down oder Tapping weder Quelle noch Ableitung trägt: dann nur diese mit
der Regel der Saiten-Schicht, als bekannte Annahme.

✅ **ZG2 a** (Patrik S233; **34k-8, Saitensatz eines Kern-Instruments**): **Leere Saiten, Mensur und bundlos kommen aus den Werten
des Kerns (`stringSetFrom`), die App übernimmt sie beim Laden; die `.lvinst` trägt nur die Felder der Planung (Saitenwahl, Strum,
Capo), der Hebel ist 0; im Creator zeigt *Tuning* den Satz des Kerns, das Capo bleibt einstellbar.** Grund: eine Quelle für die
Stimmung, dort, wo Zug (EK1 a), Tafel des Umlauf-Filters und Stegpunkte an ihr hängen. Verworfen: b (der ganze Saitensatz in der
`.lvinst`, ein Wächter prüft die Gleichheit mit dem Kern — dieselbe Angabe zweimal). Kippt, wenn Kern-Instrumente in der App anders
gestimmt werden sollen (Drop D) — dann braucht es zuerst eine Stimmung über den Zug im Kern, eine eigene Frage.

✅ **ZG3 b** (Patrik S233; **34k-8c, Legato, Slide, Bend und Vibrato im Kern**): **Der Weg der Hand (`HandPath`: Legato springt, Slide
gleitet mit *Slide time* und auf Bünden stufig nach S-L9 a / S-L10 a, Bend und Vibrato obendrauf) zieht aus der App nach
`InstrumentCore`, ohne Qt; Saiten-Schicht und *Follow string* rufen ihn von dort, Bit für Bit wie vorher. Der Auftrag trägt die
Absicht: die Note sagt `Slur` (neu angeschlagen, Legato, Slide) statt `glides`, der Bend kommt als Spur `bend` in Cent, das
Vibrato als Spur `vibrato` (Tiefe); *Slide time* und Vibratorate sind Werte des Kerns. Der Kern rechnet die Lage mit demselben
`HandPath` als gleichwertige Länge (GZ9 a).** Grund: jede Angabe steht einmal (die Noten sagen, wohin und wie die Hand geht, die
Spuren Bend und Vibrato), die Regeln des Wegs gibt es einmal für Saiten-Schicht und Kern, der Kern bleibt ohne App prüfbar, und
34k-8d sieht, wo ein Legato neu anregt. Ein Bend ändert den Zug, nicht die Länge; die Tafel ist nur über die Länge bei festem
Zug entworfen, ein Entwurf zur Laufzeit dauert Minuten — darum in beiden Optionen die gleichwertige Länge. Verworfen: a (die App
gibt den fertigen Weg als eine Spur in Cent — dieselbe Bewegung zweimal im Auftrag, eine Spur mit anderer Bedeutung als „Pitch“
bei Zunge und Trommel, Legato und Slide für 34k-8d nur zu erraten). Kippt, wenn sich `HandPath` nicht ohne Qt und die Typen der
App lösen lässt — geprüft S233: er hängt nur an drei einfachen Typen der App und drei Konstanten, der Kipppunkt tritt nicht ein.

✅ **ZG4 a** (Patrik S233; **erweitert ZG1 a, 34k-8a / 8d**): **34k-8a leitet auch die Anregung beim Legato (Hammer-on und Pull-off
am Bund: Ort, Stärke, Form) und den Verlust eines Slide her, je mit Quelle; 34k-8d baut sie.** Grund: 34k-8c rechnet nur die Länge
der Saite — ein Legato klingt am Kern heute ohne Anschlag des Fingers, ein Slide ohne Reibverlust; die Saiten-Schicht der App
trägt dafür einen an einem Messfall abgeglichenen Pegel (*Legato level* 0,38, S-L11 a) und einen am Klang gemessenen Mehrverlust
(2 dB, S-L8 a, IDMT-SMT-Guitar), keine Größe der Saite. Verworfen: b (die Regeln der Saiten-Schicht in den Kern — Pegel neben einer
physikalischen Saite), c (außerhalb von 34k-8 — Laute und Oud blieben beim Legato ohne Anschlag, die Lücke, die GZ1-1 a schließen
sollte). Kippt auf b, wenn die Suche in 8a für den Anschlag beim Hammer-on oder den Verlust beim Slide keine Quelle findet: dann
dort die belegte Regel der App als bekannte Annahme.

✅ **ZG5 a** (Patrik S234; **34k-8a / 8d, Flageolett am Kern**): **Der Kern rechnet ein Flageolett ohne Dämpfer im Ring. (1) Die
Saite wird mit den n Bildern der Zupfkraft angeregt (Kräfte ±F₀ / n an den gespiegelten Orten x_p + 2 L m / n der ungeraden
Fortsetzung): genau die Teiltöne mit Knoten am Finger. (2) Der Rest der Kraft läuft an der Saite mit Finger (ρ = *Touch*) und
klingt in wenigen Umläufen ab; der Kern rechnet ihn je Note geschlossen mit den Moden des Körpers über 0,2 s und gibt ihn als
Kraft auf den Stegpunkt dazu. (3) Breite der Kuppe und Liegedauer wirken als Tiefpass der Quelle (Form wie die Fingerbreite des
Zupfs), Werte nach Bericht 39, bis dahin Annahme.** Gerechnet an der Gitarre, Saiten 6, 3, 1, n = 2, 3, 5
(`../modellierung/gezupfte-saite/proben/2026-12-03_S234_artikulationen.py` mit `…_takt.txt`, `…_projektion.txt`,
`…_flageolett.txt`): der Punktdämpfer im geteilten Ring (c) trifft Lautheit und Einschwingen auf ≤ 0,07 dB, dämpft aber die
Teiltöne mit Knoten, solange der Finger liegt, am 6. Teilton des Flageoletts mit 9 … 1400 dB/s (Saite 3 am VII. Bund 387 dB/s;
eine Kuppe von 10 mm 28 … 262 dB/s) — die Steifheit der Saite sitzt im Umlauf-Filter an einer Stelle, der Knoten hoher Teiltöne
liegt bis rund 1 cm neben dem Finger; die Projektion mit dem Rest am starren Steg (b) trifft den gehaltenen Ton auf ≤ 0,05 dB
(einmal 0,38), das Einschwingen 30–100 ms im schlechtesten Fall +2,2 dB und +1,1 LU (Saite 3, IV. Bund; *Touch* 0,1 +1,5 dB).
Grund: a hält als einzige beide Zielgrößen, die Schleife bleibt unverändert. Verworfen: b (Rest am starren Steg, eine FFT), c
(Ring am Finger geteilt, Pakarinen 2005 wörtlich). Kippt auf b, wenn der Aufbau nach a je Note über rund 30 ms liegt (8d misst;
geschätzt 10–20 ms), auf c, wenn Bericht 39 zeigt, dass der Finger die ganze Note breit liegen bleibt — dann müsste der Ring die
Steifheit anteilig auf beide Stücke tragen.

✅ **ZG6 a** (Patrik S234; **34k-8a / 8d, Up und Down am Kern**): **Up spiegelt den Winkel des Zupfs (die Komponente parallel zur
Decke dreht ihr Vorzeichen, die senkrechte bleibt). *Up level* ist ein Versatz der Anschlagstärke in dB: er wirkt auf die
Auslenkung und über GZ6 a auf die Neigung des Spektrums, wie eine leisere Stufe; Vorgabe 0 dB. Belegt Bericht 39 einen
Unterschied je Instrument (Stärke, Winkel, Breite), wird er Wert des Kerns je Instrument.** Gerechnet (`…_S234_artikulationen_richtung.txt`,
+30° gegen −30°): Lautheit Gitarre Median 0,0 LU (−0,8 … +0,4), Laute ≤ 0,1, Oud ≤ 0,14 LU; Teiltöne 1–12 früh im Mittel
0,17–0,19 dB, einzelne bis 4,7 dB (Oud einer 14 dB), im Abklingen bis 12 dB — der gespiegelte Anschlag ändert die Farbe
einzelner Teiltöne, nicht Lautstärke oder Helligkeit im Ganzen. Grund: das ganze Vorzeichen umzudrehen (Saiten-Schicht) ist an
einer ruhenden Saite nicht hörbar; ein Pegelfaktor am Ausgang ist keine Größe der Saite, ein schwächerer Anschlag ist vor allem
dunkler (Zollner Kap. 1.5, S134); ein Unterschied der Stärke ist nicht belegt (S134). Verworfen: b (nur der Winkel, kein Regler),
c (Faktor auf den Ausgang wie die Saiten-Schicht). Kippt auf b, wenn Bericht 39 für keines der drei Instrumente einen Unterschied
belegt und der Regler dann nicht geführt werden soll.

✅ **UD1 a** (Patrik S238; **34k-8d-5, Bereich von *Up level***): ***Up level* −40 … 0 dB: Up schlägt höchstens so stark an wie
Down; die Stufe des Zupfs bleibt im belegten Bereich der Neigung** (GZ6 a ist an Stufen ≤ 0 dB angepasst). Verworfen: b (−40 …
+12 dB, die Neigung über Stufe 0 extrapoliert). Der einzige Lehrtext (Oud, Bericht 39) nennt den Abschlag lauter; die App kennt
*Up level* ebenso nur als 0 … 1. Kippt auf b, wenn ein Bericht für ein Instrument einen lauteren Aufschlag mit Zahl belegt — dann
mit einer Messung der Neigung über Stufe 0.

✅ **M8d6 a** (Patrik S238; **34k-8d-6, Umfang des Abschlusses**): **8d-6 baut den Messfall `LUMIVIZ_8D6_MEASUREMENT`: je
Artikulation an Gitarre, Laute und Oud Lautheit, Abklingen und Rechenzeit im Weg des Programms (Körper, mitschwingende Saiten,
Tafel), als Tabelle gegen die Zahlen aus 8a.** Verworfen: b (ohne neuen Messfall). Ergebnis
`../modellierung/gezupfte-saite/proben/2026-12-04_S238_artikulationen_messfall.md`, Befunde in der Herleitung §10a.

✅ **UB1 a** (Patrik S238; **34k-8d-6, Rechenzeit des Slide**): **`fundamentalOfString` sucht die Stelle mit Verzug 2π halbiert (Bit
für Bit wie der Reihe nach), und `PlacementRun::roundTripAt` liest f₁ aus dem Raster, aus dem auch das Glied gestimmt wird, dazwischen
linear — im Aufbau wie in der Schleife (das Raster vor den Gleitfenstern).** Vorher brauchte der glatte Slide der Oud bis 156 % der
Echtzeit (je 24 Takte ein Grundton, der Reihe nach ~520 Auswertungen an 261 Hz), der Aufbau eines Slide bis 4 s; nachher Oud 60
glatt 2 → 4 Schleife 1,8 %, Aufbau 0,15 s wie die gehaltene Note. N passt so zum Filter, das die Schleife rechnet; die Schleife
rundet N auf ganze Takte. Verworfen: b (nur die halbierte Suche: Schleife 5,7 %, Bit für Bit garantiert). Kippt auf b, wenn die
engen Fälle an Slide, Bend oder Vibrato Werte des Bezugs verfehlen.

✅ **LI1 a** (Patrik S238; **34k-8d-6, linke Hand an Laute und Oud**): **8d-6 bleibt offen; die nächste Sitzung klärt mit Fable,
warum die linke Hand an Laute und Oud weit über S136 liegt** (Hammer-on Median Laute +11,0 dB, Oud +8,6 dB; Pull-off +9,2 /
+5,0 dB; Tapping einzelner Saiten bis +20 LU über dem Zupf; S136 +3,3 / +2,7 dB, die Gitarre hält mit +2,4 / +2,8 dB): ob das Maß
von S136 übertragbar ist, die übertragenen 2 mm des Zupfs, das Abklingen vor dem Wechsel, die Ausreißer je Saite. Weder das Tempo
des Fingers noch der Zupf allein bringt es ins Ziel (Testfall `LUMIVIZ_8D6_HAND`). Verworfen: b (Tempo und Zupf je Instrument auf
die Mediane anpassen — ein geflickter Satz auf eine ungeprüfte Zielgröße). Kippt, wenn eine einzelne Ursache sichtbar wird.
**Geklärt in S239** (Messfall `LUMIVIZ_LI1_MEASUREMENT`, `../modellierung/gezupfte-saite/proben/2026-12-04_S239_linke_hand_*.md`): zwei
Ursachen, kein Fehler im Kern — das Maß am geglätteten Hörort trägt nicht (LI2 a), und der Zupf von 2 mm an Laute und Oud ließ
die in Millimetern festen Quellen der linken Hand gegen den Zupf doppelt so hoch stehen wie an der Gitarre (LI3 a); am
tragfähigen Maß war auch das Tempo des Fingers neu anzupassen (LI4 a).

✅ **LI2 a** (Patrik S239; **34k-8d, woran der Sprung der linken Hand gemessen wird; ändert das Maß von ZG11 a**): **Der Sprung
nach Hammer-on und Pull-off ist der Pegel 0–40 ms nach gegen 10 ms vor dem Wechsel an der Stegkraft, im Band ab 20 Hz** — im
Fall 8d-3, in der Spalte *Sprung* des Messfalls 8d-6 und im Messfall `LUMIVIZ_8D6_HAND`. Gemessen: der geglättete Hörort
(GH1 a) rechnet die Abstrahlung ohne Phase, seine Antwort liegt symmetrisch um null und legt Energie der neuen Quelle vor den
Wechsel (Laute 53, 7 → 9, Stufe −9: 10 ms vor dem Wechsel −9,9 dB mit Quelle, −21,1 dB ohne); ohne jede Quelle (Saitenlage 0,
Pull-off 0) streut der Sprung des Hammer-on dort um −4,2 … +5,3 dB (Gitarre), −14,6 … +10,4 dB (Laute), −6,6 … +9,5 dB (Oud),
an der Stegkraft um −1,2 … −0,1 / −4,3 … −0,4 / −4,2 … +0,1 dB — am Hörort misst der Sprung, wie verschieden der Körper alte und
neue Note abstrahlt. Grund: S136 maß an E-Gitarren, also an der Saite; Modell und Aufnahme mit derselben Kette. Verworfen: b
(50 ms davor — an tiefen Saiten länger als eine Periode, im Median ≤ 1 dB anders, aber nicht das Fenster von S136), c (der
genaue, kausale Hörort — ohne Quelle an der Laute weiter −5,2 … +11,4 dB). Kippt auf b, wenn die Rohwerte von S136 an tiefen
Saiten ein längeres Fenster zeigen. Der geglättete Hörort bleibt das Maß für Lautheit und Abfall über den Ton.

✅ **LI3 a** (Patrik S239; **34k-8d, Auslenkung des Zupfs an Laute und Oud**): **Laute und Oud zupfen bei Stufe 0 mit 4 mm, dem
gemessenen Wert der Gitarre (Pavlidou 1997), übertragen; bis S238 2 mm ohne Quelle (für die Laute ist nichts gemessen, LH2 a).
Dazu ein Auftrag an die Werkbank: Auslenkung oder Zupfkraft an Laute und Oud.** Der Ausgang ist auf den Bezug normiert (Spitze
0,5 am starren Steg): der gezupfte Ton bleibt, es ändert sich das Verhältnis der linken Hand (Saitenlage, Pull-off in mm) zum
Zupf. Gemessen an der Stegkraft (50 ms davor, 5,3 m/s): Hammer-on / Pull-off mit 2 mm Laute +8,0 / +4,2 dB, Oud +12,2 / +5,4 dB
(Gitarre +3,2 / +2,7 dB); mit 4 mm Laute +2,9 / +1,7 dB, Oud +6,5 / +2,7 dB; Tapping am 5. Bund gegen den Zupf am genauen Hörort
mit 2 mm Laute +13,0 / +3,8 / +5,5 LU, Oud +15,6 / +3,6 / +5,1 LU, mit 4 mm +7,0 / −2,3 / −0,5 und +9,6 / −2,4 / −0,9 LU. Stufe
gegen Zupf h / d mit 2 mm: Gitarre 0,15–0,28, Laute 0,34–0,76, Oud 0,46–0,99. Grund: von zwei unbelegten Werten steht der von
einer Messung übertragene besser; mit 2 mm war ein Hammer-on im Median lauter als ein frischer voller Zupf. Verworfen: b (2 mm
bleiben, als Folge der Saitenlage festgehalten), c (Tempo und Pull-off-Tiefe je Instrument kleiner — bei 1 m/s dauert die Rampe
an hohen Noten eine Periode und löscht die Teiltöne, Stegkraft Laute 67 −33,9 dB). Kippt, sobald die Werkbank eine Auslenkung
oder Zupfkraft für Laute oder Oud belegt. Neu: `werte/zupf_pruefstand.txt`, `zupf_artikulationen.txt`, `zupf_mitschwingen.txt`
(nur die Blöcke von Laute und Oud, +6,02 dB).
**Bestätigt in S242 (Patrik a) nach Bericht 40 der Werkbank**
(`../modellierung/gezupfte-saite/recherche/2026-12-05_S242_zupf_laute_oud_werkbank.md`): an Laute und Oud ist weiter nichts
gemessen (weder Auslenkung noch Kraft, weder Fingerkuppe noch Risha), und keine Arbeit misst dieselben Spieler an Saiten
verschiedenen Zugs — der Kipppunkt ist nicht eingetreten, die 4 mm bleiben. Gerechnet am Kern
(`../modellierung/gezupfte-saite/proben/2026-12-05_S242_li3_optionen.md`; Messfall `LUMIVIZ_8D6_HAND` mit
`LUMIVIZ_8D6_HAND_MM`, `LUMIVIZ_8D6_HAND_FORCE`), Hammer-on / Pull-off an der Stegkraft Laute und Oud: 4 mm +1,8 / +2,1 und
+3,9 / +3,7 dB; gleiche Energie wie die Gitarre (5,8 / 5,7 mm) +0,4 / +1,3 und +1,4 / +3,1 dB; gleiche Kraft fest (8,4 mm)
−0,1 / +0,8 und −0,3 / +2,8 dB; gleiche Kraft je Saite (2,2 N, *Pluck by force*) +0,3 / +1,3 und +1,4 / +3,0 dB — S136: +3,3
(P10 +0,6) / +2,7 dB (P10 +0,9). Lautheit über den Umfang (Spanne / größter Sprung): jede feste Auslenkung Laute 15,4 / 10,7,
Oud 18,5 / 14,3 LU; Kraft je Saite Laute 14,2 / 10,3, Oud 21,1 / 16,7 LU. Gegen die Saitenlage (der Winkel 30° steht gegen die
Senkrechte, 87 % der Auslenkung senkrecht): 8,4 mm geben an der Laute am 9. Bund 4,0 mm bei 2,8 … 4,5 mm Saitenlage. Grund: die
zwei gemessenen Instrumente (Harfe 260 N, Gitarre 66 N) zeigen beide rund 4 mm, und nach dem Abstract von Chadefaux u. a. 2020
folgt die Zupfkraft dem Saitenzug; für die Kraft stehen eine Modellannahme (Chadefaux u. a. 2013, F_max), Firths „feel“ als
Eigenschaft der Saite und Lehrmeinungen zum Zug der Chöre untereinander. Verworfen: b (2,2 N je Saite — der Hammer-on der
Laute fiele unter P10 und wäre mit einem zweiten ungemessenen Wert zurückzuholen, die Spanne der Oud wüchse um 2,6 LU, die
Laute käme rechnerisch an die Bünde; dafür spräche die Risha und die Spanne der Laute unter 15 LU), c (gleiche Energie —
keine Quelle nennt sie als Steuergröße). Kippt auf b, sobald eine Messung an Laute oder Oud vorliegt oder der Volltext von
Chadefaux u. a. 2020 / 2023 (HAL hal-04466322, hal-04261156; nicht gelesen) zeigt, dass dieselben Spieler über Saiten
verschiedenen Zugs die Kraft halten. Offen an der Quelle: Chadefaux u. a. 2012 S. 852 passt in sich nicht (4 mm an 260 N geben
wenigstens 8,5 mJ, genannt ist 1 mJ; die 15 N von S. 849 gäben 13 mm).

✅ **LI4 a** (Patrik S239; **34k-8d, Tempo des Fingers bei Hammer-on und Tapping; ändert ZG11 a**): **v = 2,6 m/s, an der
Stegkraft angepasst (LI2 a): der Median trifft die gemessene Untergrenze +3,3 dB (am Kern +3,36 dB). Pull-off bleibt 1,7 mm
unter 60° (am Kern +3,0 dB gegen +2,7).** Gemessen (Messfall `LUMIVIZ_8D3_FIT`, die Wechsel aus S136 an der Gitarre):
2 / 2,4 / 2,5 / 2,6 / 2,7 / 2,8 / 3 / 4 / 5 / 6 / 8 m/s Median +2,52 / +3,14 / +3,25 / +3,36 / +3,46 / +3,56 / +3,75 / +4,48 /
+5,04 / +5,49 / +5,98 dB; Pull-off 0 / 0,5 / 1,0 / 1,7 / 2,5 mm +1,49 / +1,70 / +2,13 / +3,04 / +4,41 dB. Grund: die 5,3 m/s
stammten aus dem Maß, das LI2 a ersetzt — am geglätteten Hörort wirkte das Tempo kaum (2 → 8 m/s +1,3 dB); die Regel von
ZG11 a (Median trifft die Untergrenze) gilt am tragfähigen Maß. Verworfen: b (5,3 m/s bleiben, +5,2 dB, innerhalb P10 … P90),
c (2 m/s wie ZG8 a, +2,5 dB unter der Untergrenze). Kippt, sobald eine Quelle das Tempo des Fingers oder einen unverzerrten
Sprung belegt. Bekannt bleibt als Folge der belegten Saitenlage: die Oud beim Hammer-on über der Gitarre (Sattel 1,0 mm, Stufe
0 → 2 fast 2 mm) und das Tapping an den Basschören von Laute und Oud über dem Zupf (der Stoß ist kürzer als der Zupf an der
langsamen Saite breit; Zahlen `…_S239_linke_hand_nach_li4.md`).

✅ **EX1 a** (Patrik S240; **34k-8e, Expression an der Kern-Saite**): **Expression wirkt an einer Kern-Schicht, die die Saiten
spielt (`corePlaysStrings`), nicht — wie an einer Saite ohne Tonabnehmer (SF6 a); die Spur erscheint im Editor nur, wenn eine
andere Schicht sie trägt oder der Kern sie liest.** Grund: SF6 a lässt die Ausstattung entscheiden; die Saite des Kerns ist
akustisch und ohne Abnehmer, ihr Kern nennt Expression nicht unter seinen Spuren — Saiten-Schicht und Kern-Saite derselben Bauart
folgen derselben Regel. Verworfen: b (Expression als Pegel hinter dem Ton wie an jeder anderen Kern-Schicht — eine Saite, die nach
dem Zupf lauter wird, gibt es ohne Abnehmer nicht; Anschwellen geht über Clip und Fader). Kein mitgelieferter Ton ändert sich (es
gibt noch keine Datei eines Kern-Instruments mit Saitensatz). Kippt, wenn ein Kern einen Tonabnehmer rechnet (E-Gitarre über den
Kern): dann über ihn, wie bei der Saiten-Schicht.

✅ **GR1 a** (Patrik S240; **34k-8f, Griffbilder für Laute und Oud**): **Laute und Oud bekommen gerechnete Griffbilder nach
S-T4 a wie Drop D, Bass und Violine — die Laute über alle acht Chöre, beide bis zu ihrer Grenze von zwölf Bünden; die Stimmungen
stehen in `make_chords.py`, ein Wächter bindet sie an den Kern.** Nachgerechnet (Probe mit der Regel, höchster Bund ≤ 12): Laute
und Oud je 468 Griffbilder, 156 / 156 Akkorde (13 Arten auf 12 Grundtönen) mit je drei Lagen, 1–2 s. Grund: die Regel gibt es
für genau diesen Fall (Stimmungen ohne Quelle), die Violine trägt sie schon an einem bundlosen Instrument; ohne Sammlung bliebe
das Fenster *Chords* an zwei Saiteninstrumenten leer. Verworfen: b (nur die Laute — die Oud wird meist einstimmig gespielt, das
spricht gegen Akkorde als Spielweise, nicht gegen spielbare Lagen im Fenster), c (keine Sammlung — keine zweite Angabe der
Stimmung, aber zwei Instrumente ohne die Funktion aller übrigen; die Abweichung vom Kern fängt der Wächter). Kippt, wenn eine
Quelle Lautengriffe belegt (Tabulaturen der Renaissance): dann diese, wie chords-db für Gitarre und Ukulele.

✅ **ZL1 a** (Patrik S244; **34k-10-1, Muster *Techniques* der Zupfinstrumente**): **An den fünf Zupfinstrumenten ist *Techniques* ein Notenmuster: je Spielweise eine Note oder ein Notenpaar auf einem halben Takt, dieselbe Saite und Lage, zuerst *Normal* zum Vergleich — Gitarre, Laute, Oud: Up, Palm mute, Flageolett (12. Bund), Tapping, Hammer-on, Pull-off, Slide, Bend (Spur), Vibrato (Spur); Harfe und Cembalo: *Normal* und *Let ring*.** `*Modelled loops*` misst, dass jede Spielweise den Ton gegen *Normal* ändert. Grund: die Loops der Nuancen zeigen und prüfen an jedem Kern-Instrument seine Spielweisen; Artikulationen schreiben die Skripte seit S136 / S138. Verworfen: b (kein Muster *Techniques* — das Instrument mit den meisten Spielweisen bliebe ohne Prüfung im Loop). Kippt, wenn eine Spielweise über Planung und Rechenkern nicht wie im Messfall 8g klingt (dann erst nach einem Befund). **Kipppunkt eingetreten für Harfe und Cembalo (S244):** Artikulationen wirken nur an einem Instrument mit Saitensatz (`Note::articulations`), *Let ring* bliebe dort ohne Wirkung — beide ohne *Techniques*, ihr *laissez vibrer* ist Sustain in Takt 4 (eigener Fall, Harfe −3,2 dB, Cembalo −0,2 dB gegen ohne). An Gitarre, Laute, Oud ändern alle 27 Spielweisen den Ton (−24,3 … +4,3 dB gegen *Normal*).

✅ **HA1 a** (Patrik S244; **34k-10-4, die Auswahl der Harfe in der Hörliste**): **Das Paar „Harfe Auswahl gegen alle Saiten“ entfällt aus `zupf_34k`; der Vergleich bleibt die Messung aus S228 (`../modellierung/gezupfte-saite/proben/2026-11-30_S228_harfe_pedale.txt`), auf die PD2 a sich stützt; die Liste nennt das im Ziel.** Befund: der Kern kennt an der Harfe nur keine Saiten oder die Auswahl nach PD2 a — `openStrings` wirkt nur mit Saitensatz (`freeStrings`, `Pluck.cpp`), das Paar verglich die Auswahl mit nichts (Hinweis von `Hoertest.exe --liste-pruefen`: dieselbe Datei wie „ohne Mitschwingen“). Die Auswahl liegt höchstens 0,17–0,40 LU und 1,1 dB neben allen 46 Saiten. Grund: die Frage ist gemessen beantwortet, eine Wahl im Kern nur für einen Hörvergleich wäre eine Einstellung ohne Zweck. Verworfen: b (Wahl `allStrings` im Kern, `InstrumentModels` 0.33.0). Kippt, wenn die Vereinfachung von PD2 a mit dem Ohr bestätigt werden soll oder der Hörtest einen Mangel im Mitschwingen der Harfe zeigt.

✅ **KR1 a** (Patrik S244; **34k-10-6, Rechenzeit**): **Wie 34j-9: `*34k-10 ComputeTime*` meldet nur Zahlen (Anteil an der Echtzeit, das Kleinere aus zwei Läufen, auf CCD2 mit Taktprobe), ohne Grenze; die Grenze 4,6 % (RZ1-1 a) kommt nach dem Tausch der Kühlung mit 34j-9 und RZ-S180 a.** Grund: beim Stimmen in S244 Tctl 100,6 °C, CCD1 kurz 106,6 °C — eine Grenze unter Drosselung sagt nichts über den Code. Verworfen: b (Grenze jetzt, bei Drosselung wiederholen). Kippt, wenn die Kühlung getauscht ist.

✅ **LP4 a** (Patrik S244; **34k-9-5, Grenze der Harfe im Wächter LP3 a**): **LP3 a übernimmt für `concert_harp` die Grenze aus KQ34 a: ab Taste 38 (D2) höchstens 22 LU, das Raster der Messung trifft D2; die Spanne über den vollen Umfang steht in der Meldung. Alle anderen Instrumente mit Kern bleiben bei 15 LU über den vollen Umfang.** Befund (Probe `../modellierung/gezupfte-saite/proben/2026-12-06_S244_lp3a_harfe_s232.py` / `.txt` aus der Messung S232): die Harfe misst im Weg von LP3 a 21,8 LU über den vollen Umfang, ab D2 20,7 LU (leisest Taste 86 −28,5, lautest 56 −7,9 LUFS); am selben Ort `front` in S232 ab D2 20,4 LU, am Leistungsmittel über 16 Orte in 2,06 m (KQ36 a) 11,8 LU. Die Spanne sitzt am einen Hörort: im Diskant bis 11,5 dB unter dem Mittel (Tasten 86, 88, 90, Richtwirkung), um die Körpermode 208 Hz bis 11,5 dB darüber (Tasten 53–56). Die echte Harfe (TU, reflexionsarm) zeigt ab D2 22,0 LU über 32 Mikrofone und 23,6 LU an einem (Median). Laute 14,0, Oud 14,2, Gitarre 7,8, Cembalo 5,5 LU halten 15 LU — der Haltepunkt des Teilplans greift für sie nicht. Grund: LP3 a war älter als KQ34 a und kannte dessen Grenze nicht; übertragen wird ein gemessener Entscheid, die Prüfung bleibt scharf (1,3 LU Reserve). Verworfen: b (Ausnahme wie CL2 a — ließe jede Verschlechterung durch, und die Harfe hält die entschiedene Grenze), c (LP3 a am Leistungsmittel über 16 Prüfkörper-Orte — prüft nicht den Klang der App, Prüfkörper mit 1556 Moden je Lauf). Kippt, wenn LP3 a als Aussage über den Klang an `front` gegen eine strengere Erwartung als die echte Harfe gelten soll (dann der Hörort als eigene Stufe), oder wenn die 22,0 LU der TU-Harfe sich als Messfehler erweisen (die Aufnahmen aus S195 zeigten ab D2 10,8 LU).

✅ **QL1 a** (Patrik S243; **34k-9, Quellen der Vorlagen `pluckedString`**): **Werte, die LumiViz an IDMT-SMT-Guitar oder Iowa MIS
gemessen hat, nennen diese Datensätze als Quelle; die Einträge im Register tragen die echte Lizenz (`idmt-smt-guitar`: CC BY-NC-ND
4.0, am Zenodo-Eintrag 7544110 gelesen; Iowa MIS wie bisher), dazu `shippable: true` mit der Notiz „nur von LumiViz gemessene
Kennzahlen, keine Aufnahme und keine Bearbeitung ausgeliefert“, und stehen in `CREDITS.md`.** Betroffen: `levelPerStep`,
`tiltPerStep` (Gitarre; Laute und Oud übertragen), `palmMute`, `harmonicTouch`, `slideLoss`, `slideTime`. Grund: eine Kennzahl
(Median eines Abklingens, angepasste Neigung) ist ein Messergebnis, keine Bearbeitung der Aufnahme — wie Zahlen aus Fachartikeln
(„numbers used, no text“) und wie bisher „in LumiViz nur gemessen“ (S134). Verworfen: b (neu messen an auslieferbaren Daten),
c (die Rechteinhaber fragen und bis dahin sperren). Kippt auf c, wenn LumiViz kommerziell oder öffentlich vertrieben werden soll und
Rechtssicherheit verlangt ist; für einen einzelnen Wert auf b, wenn er mehr als eine Kennzahl übernimmt. Mit QL1 a kamen 18
Quellen der fünf Instrumente ins Register (Bell 1988, Chadefaux 2012, Di Veroli 2011, Woodhouse 2012, Woodhouse & Lynch-Aird
2019, D'Addario EJ95A, Traube 2004, Scherrer 2013, Pavlidou 1997, Lee 2024, Vorreiter, Aydin Tutak, Penttinen 2006, Perng 2011,
Pakarinen 2005, Le Carrou 2009, IDMT-SMT-Guitar, Mitsou 2023). Kurven je Taste, die ein Instrument nicht liest (die Saiten je
Taste an Gitarre, Laute, Oud; die Kraft je Taste ohne `forceGiven`), tragen die Werte des Cembalos als Platzhalter mit eigener
Herkunft „not used: …“ und `lumiviz` — vorher stand dort die Herkunft des Cembalos.

✅ **QL2 a** (Patrik S243; **34k-9, Quelle der Verluste der Metallsaiten der Harfe**): **Die Saitenkurven der Harfe nennen
`bell1988`, `lecarrou2009` und `vcsl-zupf`; die Herkunft sagt, dass die Verluste an der VCSL-Harfe unter der Grenze aus Le Carrou
angepasst sind und die TU-Harfe nur Gegenprobe ist. `weinzierl2017` bleibt nicht auslieferbar (G F-D1).** Grund: allein an VCSL
angepasst liegen die Werte von HM2 a gleichauf mit dem besten Kandidaten unter der Grenze (0,451 Oktaven; mit VCSL und TU 0,523,
`../modellierung/gezupfte-saite/proben/2026-12-05_S243_hm2_nur_vcsl/`) — die ausgelieferten Zahlen folgen aus einer CC0-Aufnahme und
einer Fachquelle, ohne die offene Lizenz der TU-Datenbank zu entscheiden. Verworfen: b (`weinzierl2017` als eigene Messung wie QL1 a),
c (die Harfe nicht ausliefern bis G F-D1). Kippt auf b, wenn die Quellenangabe den Weg der Herleitung von S229 nachzeichnen soll.

✅ **UT1 a** (Patrik S243; **34k-9, Tafel des Umlauf-Filters in den Dateien**): **Das Werkzeug stimmt die Tafel:
`InstrumentTuneTool <datei> --all --reference` je Instrument, als langer Lauf auf CCD2 nach Ansage; der Wächter vergleicht
die Tafel der Datei Bit für Bit mit `werte/zupf_umlauf.json`.** Grund: jede spätere
Änderung an einer Saite geht über das Werkzeug; so läuft dieser Weg einmal an den fünf echten Dateien, und der Vergleich zeigt,
ob er dieselbe Tafel liefert wie der Schreiber der Tests. Verworfen: b (der Schreiber übernimmt die Tafel aus
`werte/zupf_umlauf.json` mit `inputsFingerprint`, das Werkzeug setzt nur den Bezug — spart rund 2 h 10 min, lässt den Weg des
Werkzeugs ungeprüft). Kippt auf b, wenn Werkzeug und Schreiber nachweislich dieselbe Funktion rufen und das Werkzeug schon an
einer Datei mit Tafel lief.

✅ **RA1 a** (Patrik S241; **34k-8g, Grenze eines Tons mit dem Körper am Steg**): **Endet ein Ton am Abdämpfen (`ToneSpec::endMs`), rechnet ein Kern mit dem Körper am Steg (`bridgeInJob`) nur bis `kLimitAfterEndS` = 0,1 s hinter dieses Ende; was `renderTone` behält, bleibt Bit für Bit dasselbe.** Gemessen im Messfall 8g-1: `renderToneOnString` gab `computeAtBridge` die Grenze `kToneMaxSeconds` (30 s), der Ton lief bis −60 dB (Gitarre 57 bis 8,2 s, mit mitschwingenden Saiten) und wurde erst danach am Ende gekürzt — an der Gitarre kostete eine Note 1,28 s statt 0,45 s (`computeBridgeTone` mit der Länge des Klangs), ein Strum aus fünf Tönen 5,1 statt 2,2 s. Die Reserve deckt die Blende am Ende von `computeBridgeTone` (0,05 s) und die Breite des Umsetzers (unter 0,01 s); Prüffall „34k-8g-1b RA1 a“: fünf Töne (Gitarre, Laute, Oud; 48 und 44,1 kHz; einer endet vorher von selbst) gegen den Ton ohne Ende, von Hand abgedämpft — Bit für Bit, 3,8- bis 6,8-mal schneller. Grund: 8g misst die Rechenzeit dieses Wegs; eine Zahl, deren größerer Teil weggeworfen wird, ist kein Abschluss, und 34k-9 bringt diese Töne in die Loops. Verworfen: b (Befund festhalten, Bau mit einer Stufe zur Rechenzeit — heute spielt kein mitgelieferter Loop den Kern, aber 34k-9 bräuchte es sofort). Kippt, wenn der behaltene Teil nicht Bit für Bit gleich bleibt (eine Blende an der Grenze, die in den behaltenen Teil reicht).

✅ **ZG7 a** (Patrik S234; **34k-8a / 8d, Palm mute am Kern**): **Der Kern rechnet Palm mute als Widerstand über die Auflage der
Hand: der Ring der Saite wird nahe am Steg an drei Punkten geteilt (reiner Verzug auf ganzen Takten bis dorthin), an jedem ein
Drittel des Widerstands; ρ im Ganzen = *Mute*². Die Quelle des Zupfs speist hinter dem letzten Punkt ein. Lage und Breite der
Hand sind Werte je Instrument nach Bericht 39; bis dahin 20–60 mm vom Steg, übertragen von E-Gitarren (S134, IDMT-SMT-Guitar).**
Gerechnet an der Gitarre (`…_S234_artikulationen_daempfer.txt`, `…_takt.txt`; ρ 0,36 und 1,0): die drei Punkte im Takt gegen die
genaue Fläche (40 Punkte) Lautheit ≤ 0,06 LU, Grundton ≤ 0,12 Cent, Abklingraten der Teiltöne 1 / 2 / 4 / 8 auf 0–6 %; am Ton
−3 … −12 LU, die Höhen zuerst, Grundton +0,4 … +6,8 Cent. Grund: die Hand liegt flächig auf (Biral u. a. 2014); ein Punkt lässt
Teiltöne mit Knoten an seiner Stelle ungedämpft und liegt an den hohen Teiltönen bis Faktor 3 daneben. Verworfen: b (ein Punkt
40 mm vor dem Steg, die Regel der Saiten-Schicht), c (der Verlust je Teilton als Filter im Umlauf: +0,1 … +1,2 LU, −0,2 … −7,4
Cent gegen genau). Kippt auf b, wenn Bericht 39 für die klassische Gitarre eine schmale Auflage am Stegsattel belegt, und wenn
die drei Punkte im Zeitschritt mit dem Durchgriff am Steg nicht passiv bleiben (8d prüft das zuerst). Bericht 39 (S234) belegt die
Lage der Hand nur in Worten (Pujol über Scherrer 2013 S. 54): der Kipppunkt tritt nicht ein, 20–60 mm bleiben übertragen.

✅ **ZG8 a** (Patrik S234; **34k-8a / 8d, Werte für Legato, Tapping und Slide; füllt ZG4 a**): **(1) Hammer-on und Tapping: das
Saitenende geht in h / v um h zur Decke hin; h aus der Saitenlage des Instruments und dem Bund davor (Gitarre am 12. Bund je
Saite 2,9 … 3,7 mm nach Lee 2024, gemessen Median 2,8 mm an 50 Gitarren, Mores 2021; Sattel 0,41 mm über der Bundebene; Laute
2,8 / 4,5 mm am 9. Bund, Oud 1,0 mm am Sattel und 3,5–4,0 mm am Halsansatz, Werkstattregeln), v = 2 m/s, angepasst am Messfall
S136; *Legato level* und *Tap level* stellen v. (2) Pull-off: ein Zupf am alten Bund, 1,7 mm unter 60°, angepasst am Messfall;
der Winkel ist Annahme; das neue Stück der Saite ruht (Ruhe in der Mitte des Rings). (3) Slide: mit Bünden Sprünge je Bund, ohne
Bünde stetig mit dem Faktor 1 / (1 + Δx) je Umlauf; dazu 2 dB je Slide als Widerstand am Saitenende über die Gleitdauer (der
Baustein des Notenendes, ZN1 a), angepasst an E-Gitarren (S136) — bekannte Annahme nach dem Kipppunkt von ZG4 a.** Grundlage:
Bericht 39 der Werkbank (`../modellierung/gezupfte-saite/recherche/2026-12-03_S234_artikulationen_werkbank.md`) belegt die
Saitenlage, nicht das Tempo des Fingers, die Auslenkung beim Pull-off und den Verlust an der Fingerkuppe. Gerechnet
(`…_S234_artikulationen_sprung.txt`, Pegel 0–40 ms nach dem Wechsel gegen den 250 ms alten Ton): Hammer-on bei 1 / 2 / 3 / 5 m/s
Median +2,8 / +3,6 / +4,1 / +4,6 dB (gemessen +3,3, P10 +0,6, P90 +7,2); Pull-off 0,5 / 1 / 2 mm unter 60° +0,3 / +1,1 / +3,3 dB
(gemessen +2,7), unter 90° 0,0 dB. Die 2 dB des Slide stehen in S136 schon bei 5–10 ms Gleitdauer und wachsen kaum: je Slide,
nicht je Zeit; der Tonabnehmer wirkt in die andere Richtung. Grund: jeder Wert bleibt, wo er belegt ist, das Fehlende ist an
derselben Messung angepasst wie die Saiten-Schicht; der Hammer-on wird mit h von selbst je Bund verschieden. Verworfen: b (Slide
ohne die 2 dB), c (die Pegel der Saiten-Schicht für Hammer-on, Pull-off und Slide). Kippt für den Pull-off auf den Pegel der App,
wenn der Winkel als Annahme nicht trägt; für das Oud, sobald eine Messung gegriffener gegen leere Saiten vorliegt (dann trägt die
Fingerkuppe als Saitenende einen eigenen Wert, auch für gehaltene Töne).

✅ **ZG9 a** (Patrik S235; **34k-8d, Saitenlage als Wert des Kerns**): **Die Saitenlage ist ein eigener Wert in der Gruppe
*Articulation*: die Höhe am Sattel über der Bundebene, je Chor die Höhe an einer Stelle des Halses (Lage in Halbtönen),
dazwischen linear in der Länge — Gitarre 0,41 mm am Sattel und am 12. Bund 2,9 … 3,7 mm je Saite, Laute am 9. Bund, Oud am
Halsansatz (ZG8 a). Nicht in den Abhängigkeiten der Umlauf-Tafel.** Grund: die Saitenlage ist eine Einstellung des Halses und
wirkt nur auf die linke Hand; der Saitensatz ist, was die Saite stimmt (Zug, Tafel, Stegpunkte). Verworfen: b (ein Feld je Chor
im Saitensatz — die Tafel hinge an einer Größe, die sie nicht liest; eine Ausnahme im Abdruck oder ein Neuschreib der Tafel von
rund 2 h ohne Änderung am Ton). Kippt, wenn 34k-8f die Saitenlage im Creator unter *Tuning* mit der Stimmung bearbeiten soll.

✅ **ZG10 a** (Patrik S235; **34k-8d-1, welche Saiten die Hand bei Palm mute dämpft; ergänzt ZG7 a**): **Die Hand legt sich bei
Palm mute auf alle Saiten des Satzes am Steg: die Saiten der Note und die mitschwingenden tragen dieselben drei Punkte (je Saite
auf ihre Takte gerundet).** Gemessen am Kern mit Körper (Stegkraft, je Chor die Note drei Bünde über der leeren Saite, dB gegen
ohne Hand): am Anfang (0–0,4 s) beide Wege meist innerhalb 3 dB (Laute 65: −4,0 gegen −14,9 dB); nach 2 s mit nur der Note
an den hohen Saiten fast der ganze Nachhall des offenen Tons (Laute 70 −0,4 dB, Oud 58 −3,5 dB, Gitarre 62 −8,6 dB), mit allen
Saiten −52 … −89 dB; spät gegen früh nur die Note −19 … −39 dB, alle Saiten −36 … −74 dB. Grund: der Handballen liegt flächig
quer über den Saiten am Steg (Biral u. a. 2014) und dämpft jede, nicht nur die angeschlagene. Verworfen: b (nur die Saiten der
Note — ein gedämpfter Ton klänge an den hohen Saiten wie ein offener, leiser angeschlagener). Kippt, wenn eine Quelle zeigt, dass
an Laute oder Oud nur die gespielten Chöre unter der Hand liegen.

✅ **ZG11 a** (Patrik S235; **34k-8d-3, Hammer-on und Pull-off am Kern angepasst; ändert ZG8 a (1)**): **Hammer-on und Tapping
am Kern angepasst: v = 5,3 m/s, der Median trifft die gemessene Untergrenze +3,3 dB. Pull-off bleibt 1,7 mm unter 60°: am Kern
+4,3 dB, über der Untergrenze +2,7 dB; jede Tiefe liegt darüber (am wenigsten +3,4 dB bei 0,5 mm), weil schon das ruhende neue
Stück den Sprung trägt. Der Messfall `LUMIVIZ_8D3_FIT` wiederholt die Anpassung.** Gerechnet am Kern (die Wechsel aus
S136 an der Gitarre mit Körper, Stufe 0 und −9, Pegel 0–40 ms nach gegen 10 ms vor dem Wechsel am Hörort): Hammer-on 2 / 3 / 4 /
5 / 6 / 8 m/s Median +2,6 / +2,8 / +3,0 / +3,2 / +3,5 / +3,9 dB (Spanne −2 … +9 dB); Pull-off 0 / 0,5 / 1,0 / 1,7 / 2,5 mm
+3,6 / +3,4 / +3,5 / +4,3 / +5,2 dB. Grund: ZG8 a passte v am Prüfstand S234 an, als Summe zweier Leistungen ohne Ring, Wechsel
der Länge und Ruhe des neuen Stücks; am Kern ist die Kette genau gerechnet, die Messung (Mitsou 2023, verzerrt) ist eine
Untergrenze. Verworfen: b (2 m/s, 1,7 mm bleiben — der Hammer-on läge mit +2,6 dB unter der Untergrenze). Kippt, wenn eine Quelle
das Tempo des Fingers beim Hammer-on unter rund 5 m/s belegt: dann fehlt ein anderer Anteil (etwa der Anschlag des Fingers als
Kraft), keine Frage des Tempos. **Seit S239 gilt LI2 a (gemessen an der Stegkraft) und LI4 a (v = 2,6 m/s):** die Zahlen oben
stammen vom geglätteten Hörort und gelten nicht mehr.

✅ **GW1 a** (Patrik S236; **34k-8d-4, Form des Widerstands über die Gleitdauer; ergänzt ZG8 a (3)**): **Der Widerstand am
Saitenende folgt über das Fenster des Slide (`start` … `arrival` des `HandPath`) einer Glocke a(t) = Spitze · sin²(π (t − start) /
(ankunft − start)), am Anfang und Ende null; die Spitze ist so gesucht, dass die Summe über die Umläufe genau den Verlust
ergibt (Σ_t f₁(t) / f_s · 20 lg((1 − a) / (1 + a)) = −2 dB).** Grund: beide Formen (b: Rampe wie am Notenende, dann gehalten,
an der Ankunft abgeschaltet) treffen die Zielgröße (−2 dB nach dem Slide) genau, weil die Höhe in beiden darauf gesucht wird;
sie unterscheiden sich nur an den Rändern, und b schaltet die Reflexion an der Ankunft hart ab, wo der neue Ton frei klingen
soll — bei Slides von 5 ms ist das Fenster kürzer als ein Umlauf der tiefen Saiten. Verworfen: b. Kippt, wenn die Rohdaten
der Messung S136 zeigen, dass der Verlust gleichmäßig über die Dauer anfällt: dann die Form danach, die Kante an der Ankunft
mit einer kurzen Rampe geglättet.

✅ **GW2 a** (Patrik S236; **34k-8d-4, Verlust bei Slides kürzer als ein Umlauf; ergänzt GW1 a**): **Das Fenster des Widerstands
beginnt wenigstens einen Umlauf (f_s / f₁ an der Lage) vor der Ankunft; die Spitze ist an der Energie der Welle danach gesucht,
gemittelt über ihre Phase (10 lg ⟨Π r(t_k)²⟩ über die Durchgänge einer Stelle am Ende), nicht an der Summe über die Umläufe.**
Nachgerechnet an der Gitarre (Saiten E4, D3, E2, 1 / 3 / 7 Bünde, 5 / 20 / 60 ms je Halbton): ab 20 ms −2,00 … −2,04 dB, bei 5 ms
im Mittel über acht Lagen des Beginns −1,84 … −2,17 dB (E2 ein Bund −1,84, Streuung −2,97 … −1,07). Grund: die Zielgröße ist der
gemessene Verlust je Slide, und S136 zeigt ihn schon bei 5–10 ms (−1,7 / −2,1 / −2,6 dB); nur mit der Gleitdauer als Fenster
trifft der Widerstand bei kurzen Slides auf tiefen Saiten nur einen Teil der Welle (E2 ein Bund in 5 ms im Mittel +0,06 statt
−2 dB, D3 −1,67). Verworfen: b (das Fenster genau die Gleitdauer). Kippt, wenn die Rohdaten von S136 je Saite zeigen, dass kurze
Slides auf tiefen Saiten weniger verlieren.

✅ **GW3 a** (Patrik S236; **34k-8d-4, wogegen der Kern beim glatten Gleiten geprüft wird**): **Je Teilton auf demselben Ton —
das Abklingen vor dem Beginn und nach der Ankunft je für sich angepasst und auf die Mitte des Slide hochgerechnet, gegen
20 lg(L0 / L1) (E / ω bleibt).** Gebaut an der G-Saite der Gitarre ohne Bünde (an der Oud schweben die zwei Saiten eines Chors,
die Teiltöne tragen keine Gerade — der Kipppunkt von GW3 a trat dort ein); `fretless`, `PlacementRun` und der Faktor sind für jeden
Saitensatz dieselben. Verworfen: b (der Faktor nur an der Probe). Befund: siehe GW4 a.

✅ **GW4 a** (Patrik S236; **34k-8d-4, Abweichung je Teilton beim glatten Gleiten**): **Die Ursache wird zuerst geklärt, in
einer eigenen Sitzung mit Fable (Merkmal: Fehlschlag ohne Ursache); bis dahin meldet der Fall je Teilton und prüft den
Verlust je Slide und die Passivität.** Befund (S236, G ohne Bünde mit 40 ms je Halbton): Grundton 2 → 3 / 5 / 9 +0,46 / +0,98 /
+5,23 dB (soll +0,50 / +1,51 / +3,51), 3 / 5 / 9 → 2 +0,14 / −0,10 / −0,02 dB (soll −0,50 / −1,51 / −3,51); Teiltöne 2–6 nach
einem Halbton +1,00 / +1,36 / +1,53 / −2,39 / +4,42 dB, nach mehreren bis 25 dB daneben. Die Zusage „Grundton ≤ 0,1 dB“ aus der
Vorlage hielt nicht (S236 nach dem Entscheid gemessen). Die Saite mit bewegtem Ende nach d'Alembert hält je Teilton ±0,3 dB
außer an schwachen Teiltönen nahe einem Knoten des Zupfs. Im Band (vom Grundton beherrscht, Probe) und als Wirkung des Faktors
allein (am Kern mit einem vorläufigen Schalter: ±0,50 dB je Halbton) stimmt der Bau; offen ist auch, ob die Messung je Teilton
am Kern selbst trägt (Abklingen auf die Mitte hochgerechnet). Verdacht: der Ring verschiebt beim Nachführen des ganzzahligen
Verzugs und beim Wechsel von Glied und Kette alle 0,25 ms (34k-8c) Energie zwischen den Teiltönen — dann träfe es jeden Slide und
Bend, nicht nur den Faktor. Nicht belegt: das Abbild des Rings in der Probe liefert je Teilton noch unplausible Zahlen. Nächster
Schritt: die Probe je Teilton tragfähig machen, am Kern dieselbe Größe am Slide mit Bünden und am Bend ohne Faktor messen, dann
Schwelle und Abschluss von 8d-4. Verworfen: b (hier mit Opus weiter). Kippt nicht.

**Geklärt S237 (GW4 a):** Die Ursache ist das Umstimmen des Umlauffilters, nicht die Messung und nicht der Faktor. Verlust,
Kette und Glied standen in transponierter Direktform II, und bei neuen Beiwerten (je 24 Takte, 34k-8c) blieb ihr Zustand — eine
mit den alten Beiwerten gewichtete Mischung, die zu den neuen nicht passt. Je Umstimmen entsteht ein Stoß, der sich im Ring
aufsummiert; das trifft jede Saite mit wechselnder Lage, auch Bend und Vibrato aus 34k-8c. Belege: (1) die Messung `partialOn`
trägt (an der exakten Saite Frequenzen auf 0,001 Hz, die vier Stücke auf 0,1 dB gleich); (2) das Abbild des Rings der Probe S236
schrieb −rueck statt +rueck in den Ring und schwang auf (k + ½) f_s / N — daher die unplausiblen Zahlen je Teilton, im Band
fiel es nicht auf; (3) Probe `proben/2026-12-04_S237_slide_je_teilton.py` (ohne Verlust, 40 ms je Halbton, ±1 / ±3 / ±7
Halbtöne, Abweichung von 20 lg(L0 / L1)): Thiran mit bleibendem Zustand im Band +0,4 … +4,6 dB, Grundton +0,2 … +2,6 dB,
schwache Teiltöne bis 33 dB; nur der ganzzahlige Verzug Grundton ≤ 0,12 dB, schwache Teiltöne bis 9,1 dB; Thiran in Direktform I
am Ring und Lagrange 5. Ordnung je Band ≤ 0,02 dB, Grundton ≤ 0,04 dB, Teiltöne 2–3 ≤ 0,33 dB, schwache bis 1,5 dB; die exakte
Saite selbst Grundton ≤ 0,01 dB, Teiltöne 2–3 ≤ 0,40 dB, an Teiltönen 37–46 dB unter dem Grundton bis 2,2 dB (ob Saite oder
Rechnung der Probe, ist nicht geklärt); (4) am Kern gegen die gehaltene Note derselben Lage (G der Gitarre, 2. Bund, starrer
Steg, Soll 0 dB): Bend 100 / 200 / 400 Cent hin und zurück im Band +0,35 / +1,40 / +2,18 dB, Grundton +0,56 / +1,54 /
+2,78 dB, Teiltöne 2–6 bis 13 dB; Vibrato 30 Cent über 0,6 s im Band +6,10 dB.

✅ **GW5 a** (Patrik S237; **wie der Kern das Umlauffilter an Saiten mit wechselnder Lage nachführt**): **An Saiten mit
`PlacementRun` rechnen Verlust, Kette und Glied in Direktform I — ihr Zustand sind die eigenen letzten Ein- und Ausgänge; das Glied
steht vorn und liest seine Eingänge im Ring (springt der ganzzahlige Verzug, rücken sie mit).** Dieselben Filter; Saiten ohne
`PlacementRun` bleiben Bit für Bit, Ketten mit Legato, Slide, Bend, Vibrato klingen anders. Gebaut S237 (`umlauf::IirSignal`,
`RoundTripRunner(filter, atRing)`, `stepAtRing`; der Ring trägt `kTermTapsAtRing` Takte hinter dem Lesezeiger,
`restIntoCenter` rückt sie mit; `InstrumentModels` 0.28.0). Gemessen am Kern: Bend 100 / 200 / 400 Cent hin und zurück im Band
−0,00 / −0,02 / −0,06 dB, Grundton ≤ 0,03 dB, Teiltöne 2–6 ≤ 0,73 dB; Vibrato im Band −0,08 dB; glatter Slide am Grundton
≤ 0,05 dB neben 20 lg(L0 / L1), Teiltöne 2–6 aufwärts ≤ 0,35 dB, abwärts ≤ 0,95 dB. Der Kipppunkt (über 0,1 dB im Band oder am
Grundton) trat nicht ein. Verworfen: b (Lagrange 5. Ordnung statt des Glieds: in der Probe gleich gut, dämpft aber bei 220 Hz
Grundton 0,7 dB/s bei 10 kHz und 7,2 dB/s bei 15 kHz zusätzlich und lässt Kette und Verlust in der Form, die pumpt).

✅ **GW6 a** (Patrik S237; **Schwelle des Verlusts je Slide bei 5 ms je Halbton; ergänzt GW2 a**): **Bei 5 ms je Halbton hält
der Verlust je Slide −2 dB auf 0,35 dB (im Mittel über die Phase), ab 20 ms weiter auf 0,05 dB.** Gemessen nach GW5 a: bei
5 ms −1,70 … −2,20 dB (D3 und E2 ein Bund −1,76 / −1,70; mit 32 statt 8 Phasen auf 0,003 dB dasselbe Mittel, je Phase
−1,0 … −3,0 dB), ab 20 ms −2,00 … −2,04 dB. Die Werte −1,84 … −2,17 dB aus GW2 a trugen das Pumpen des Umlauffilters.
Grund: das Fenster ist dort kürzer als ein Umlauf, und S136 streut dort selbst −1,7 … −2,6 dB. Verworfen: b (0,2 dB halten und
die Ursache der 0,3 dB suchen). Kippt, wenn die Abweichung auch ab 20 ms auftritt.

✅ **GW7 a** (Patrik S237; **Prüfung des glatten Gleitens und des Nachführens; füllt GW3 a**): **Glatter Slide (sechs Wege):
Grundton ≤ 0,1 dB neben 20 lg(L0 / L1), Teiltöne 2–6 ≤ 1,2 dB. Bend 100 / 200 / 400 Cent hin und zurück gegen die gehaltene
Note: Band ≤ 0,1 dB, Grundton ≤ 0,1 dB, Teiltöne 2–6 ≤ 1,0 dB. Vibrato 30 Cent: Band ≤ 0,15 dB, Teiltöne gemeldet.** Der Fall
„34k-8d-4 Nachfuehren …“ läuft im engen Filter mit. Grund: der Fehler zeigte sich an den Teiltönen (bis 25 dB), im Band zuerst
nicht. Verworfen: b (nur Grundton und Band prüfen). Kippt, wenn unter Testing-MSVC ein Teilton über der Schwelle liegt.

Gebaut S231 (EK1 a): `pluck::tunedByTension` (`InstrumentModels` 0.23.0) für alle fünf Instrumente, im Prüfstand S199
`tuned`; die Tafel `werte/zupf_umlauf.json` ganz neu (222 Einträge, alle halten UL2 a, ≤ 2,15 Cent an der Laute, sonst
≤ 0,3 Cent), alle Bezüge und die 45 Abdrücke neu (Journal J83). Die Bezüge Mitschwingen (Harfe) und S222 (Chöre) tragen die
Rechnung mit dem Filter der Tafel (TL1 a); an harfe_72 lagen die Punkte 36 und 84 spät 0,79 / −0,86 dB neben genau, mit dem
Filter traf der Kern sie auf 0,005 dB (`../modellierung/gezupfte-saite/proben/2026-12-02_S231_harfe_einklang.py` / `.txt`).

**Haltepunkt 34k-4 (S195).** Grundlage: `../modellierung/gezupfte-saite/recherche/2026-11-12_S195_gegenlesen.md`
(am Original gelesen), `…_ladeliste.md` (QZ1 a: Stufe 1 und 2 geladen), `../modellierung/gezupfte-saite/2026-11-12_S195_ziele_aufnahmen.md`.
Für keine Option waren die Zielgrößen schon gerechnet — das leistet die Probe in 34k-5; die Entscheide legen fest, welchen
Weg 34k-5 zuerst baut und misst.

✅ **KQ1 a** (Patrik S195, „alle a“): **Vorbild der `concert_harp` ist die Salvi „Orchestra“ nach Bell 1988** — 46 Saiten
(00–44, D1 bis G7; Tab. 2.1, 2.2 mit Kern- und Wickeldraht der elf Metallsaiten), der Körper aus dem Bauplan (Abb. 2.4–2.9:
Fichtenplatte 131 cm, 41→10 cm, 10→3 mm, Furnier, Deckleiste, zwei Leisten, Kasten, Öffnungen, Saitenorte) mit
`InstrumentBody`. Der Zupf kommt als Geste aus Chadefaux 2012/2013 (Ort als Bruchteil der Länge, Auslenkung,
Geschwindigkeit), Vermerk „an der Camac Atlantide gemessen“; die tiefen Moden der Atlantide (Le Carrou 2007) sind
Gegenprobe der Größenordnung, nicht Vorgabe. **Folge: die Harfe trägt 46 Saiten, nicht 47** (PD1 a, Tafel, GZ3 a „alle
47“ entsprechend). Grund: nur hier kommen Saiten und Körper als gemessene Maße aus einem Instrument, und der Körper ist
ein Bauplan. Verworfen: b (Camac Atlantide nach Le Carrou 2006: 47 Saiten mit Länge, Durchmesser, Winkel, Lage — aber
Werkstoffwerte der Saiten von Bell geliehen, Boden nur als Ersatzbalken auf eine Mode gestellt). Kippt auf b, wenn die
Probe in 34k-5 zeigt, dass `InstrumentBody` den halbkonischen Kasten mit der verjüngten Platte nicht abbildet, oder wenn
Patrik die 47. Saite (C1) behalten will.

✅ **KQ2 a** (Patrik S195): **Vorbild des `harpsichord` ist der Taskin 1769** — Mensur und Zupfpunkt aus dem Datenblatt
Edinburgh (elf Tasten), Besaitung nach Di Veroli (nach dem Gegenlesen). Der Körper kommt aus Plattenwerten über den
statistischen Teil und den belegten tiefen Moden, mit Vermerk, dass diese an anderen Instrumenten gemessen sind (Dulcken
1755, Välimäki 2004). Zupfpunkte der übrigen Register aus dem gemessenen und dem Springerabstand, Belegkraft
„abgeleitet“; Kielwerte nach Perng als Startwerte, Vermerk „Modellwert“. Verworfen: b (Körper als „gedachtes
Instrument“), c (erst Savage 1992 über die Bibliothek beschaffen). Kippt auf c, wenn die Probe in 34k-5 die Sprünge unter
600 Hz ohne gemessene Moden nicht unter die Grenze bringt; der Körper steht als Daten mit Abdruck in der Tafel und ist
ersetzbar, sobald Savage vorliegt.

✅ **KQ3 a** (Patrik S195; **ergänzt GZ4 a um einen dritten Weg**): **Die Stegmoden der `classical_guitar` kommen aus
einem Modalfit an einer Gitarre des Archivs Mores 2021** (Frequenz, Dämpfung, Wert am Stegpunkt; Weg nach Ducceschi
2026); welche Gitarre, legt 34k-5 mit Begründung fest. Abstrahlgewichte aus dem statistischen Teil über Plattenwerte; die
zweite Richtung am Steg bleibt Annahme mit Vermerk. Saiten nach Woodhouse u. a. 2012 Tab. I. Grund: der Steg ist die
gemessene Ursache der Sprünge, eine gemessene Stegmobilität die stärkste Quelle. Verworfen: b (Plattenwerte und tiefe
Moden, das Archiv nur als Gegenprobe). Kippt auf b, wenn der Fit oberhalb von rund 1 kHz keine stabilen Moden liefert.

✅ **KQ4 a** (Patrik S195): **Die `lute` bekommt die Saiten nach Woodhouse & Lynch-Aird 2019 Tab. II** (8-chörig in G,
0,625 m); der Körper aus Plattenwerten über den statistischen Teil — Fläche und Luftraum aus der Messzeichnung Rauwolf
1598, die tiefen Moden aus der Kurve bei Woodhouse 2021 abgelesen (Vermerk „aus der Kurve gelesen, andere Laute“). Der
Zupf wird von der Gitarre übertragen (Woodhouse 2012), Belegkraft „übertragen“; Dynamik und Ausklang gegen die Gitarre
plausibilisiert, weil Aufnahmen fehlen — das steht im Bericht der Stufe. Verworfen: b („gedachtes Instrument“). Kippt
auf b, wenn sich aus der Kurve keine drei bis vier Moden sicher ablesen lassen.

✅ **KQ5 a** (Patrik S195): **Die `oud` wird in 34k gebaut** — Saiten nach Herstellerangaben (Vermerk „Hersteller“), der
Körper aus Plattenwerten mit den vier gemessenen Moden nach Abdallah 2026 als Anker (142 / 226 / 242 / 280 Hz), die Risha
als Plektrum mit gesetzten Werten (Vermerk „Annahme“). Geprüft gegen Lautheit über den Umfang, Sprünge und Tonhöhe;
Dynamik und Ausklang nur gegen Laute und Gitarre plausibilisiert, vermerkt in Tafel und Bericht. Verworfen: b (aus 34k
herausnehmen, bis Quelle zur Risha und freie Einzeltöne vorliegen). Kippt auf b, wenn Patrik nur Instrumente mit
gemessenen Zielen ausliefern will.

**Haltepunkt 34k-5 (S195).** Probe `../modellierung/gezupfte-saite/2026-11-12_S195_probe_statistik_ohne_bauplan.md`:
der statistische Teil nimmt seine Größen aus gerechneten Moden und liefert ohne Bauplan nichts; Plattenformeln treffen an
den drei Flügelkörpern die Modendichte oberhalb 2,5 kHz auf −16 … +32 %, unter 1 kHz liegen sie um den Faktor 1,2–3,3 zu
hoch, der Formwert am Stegpunkt liegt um 1,3–4,5 unter 1/√M und streut zwischen den Stegpunkten um 2–8; für das
Abstrahlgewicht gibt es keine Formel.

✅ **KQ6 a** (Patrik S195; **ersetzt in KQ2 a, KQ4 a, KQ5 a den Weg „Plattenwerte über den statistischen Teil“**):
**Cembalo, Laute und Oud bekommen je einen Ersatz-Bauplan (`.lvinstbodyplan`), `InstrumentBody` rechnet ihre Moden wie
beim Flügel.** Belegte Maße gehen ein (Laute: Umriss, Rose, Steglage nach Rauwolf 1598; Oud: Balken und Holzwerte nach
Abdallah 2026; Cembalo: Mensur und Saitenorte nach Edinburgh, Bodendicke 2–4 mm nach Välimäki 2004); jedes fehlende Maß
steht als Annahme mit Vermerk im Bauplan. Die Annahmen werden so gesetzt, dass die gerechneten tiefen Moden die belegten
treffen (Oud 142 / 226 / 242 / 280 Hz; Laute aus der Kurve bei Woodhouse 2021; Cembalo Luftresonanz 37 Hz); der Abstand
steht im Bericht. **Erster Fall ist die Oud**; verfehlt sie die vier Moden um mehr als 10 %, kommt der Weg erneut zur
Vorlage. Grund: nur so entstehen einzelne Moden mit Wert am Ort jeder Saite und ein Abstrahlgewicht aus derselben
Rechnung (KB1 a, GZ4 a). Verworfen: b (gemeinsames Plattenmodell mit Abschlägen aus der Probe — am Flügelboden gemessen,
nicht übertragbar; ein Steg für alle Tasten), c (GZ4 a kippt auf „gedachtes Instrument“). Kippt auf b, wenn der erste
Fall die Moden nicht innerhalb von 10 % trifft und sich das nicht auf eine einzelne Annahme zurückführen lässt; für die
Oud auf c, wenn sich die Deckendicke weder belegen noch aus den vier Moden eingrenzen lässt.

**Erster Fall (S195)** `../modellierung/gezupfte-saite/2026-11-12_S195_oud_erster_fall.md`: der Ersatz-Bauplan der Oud
(Umriss und Balkenlagen aus Abb. 3 gelesen, ohne Löcher, ohne Steg) trifft die erste Mode bei jeder Dicke von 1,5–2,5 mm
(138–154 gegen 142 Hz), aber mit keiner Dicke alle vier innerhalb von 10 % (1,75 mm: +1 / −21 / +20 / +9 %); die
Reihenfolge der Formen ist anders als in der Quelle. Schwelle verfehlt.

✅ **KQ7 a** (Patrik S195): **`InstrumentBody` bekommt Löcher in der Platte** — im Bauplan eine Liste geschlossener
Innenumrisse, im Netz ausgespart, ihr Rand frei, in der Abstrahlung ohne Fläche. Bestehende Baupläne ohne Löcher rechnen
Bit für Bit wie vorher; geprüft an einer Platte mit Loch gegen eine geschlossene Lösung oder eine feinere Rechnung. Danach
die Oud mit ihren drei Löchern (Ø 10,5 cm in 30,0 cm Höhe; zwei Ø 3,9 cm in 20,4 cm Höhe, ±10,3 cm) neu: trifft sie die
vier Moden innerhalb von 10 % bei einer Dicke zwischen 1,5 und 3 mm, gilt KQ6 a weiter; sonst werden die Bildformen der
Quelle Mode für Mode zugeordnet, der Abstand je Form berichtet, und der Weg kommt mit diesen Zahlen noch einmal zur
Vorlage. Grund: ein Loch von 10,5 cm in einer Decke von 37 cm fehlt an der Stelle, an der die Quelle die Bewegung der
ersten Mode zeigt, und Löcher gehören bei Oud, Gitarre, Laute und Cembalo zur Geometrie. Verworfen: b (Bauplan ohne
Löcher, Dicke auf die erste Mode, Abweichung bis 21 % als bekannt geführt), c (KQ6 a kippt auf das gemeinsame
Plattenmodell). Kippt auf b, wenn die Oud auch mit Löchern nicht trifft und die Zuordnung zeigt, dass Messung und Rechnung
nicht dieselben Moden meinen — dann wird die Schwelle an Laute oder Cembalo neu geprüft.

**KQ7 a gebaut, zweiter Fall (S196)** `../modellierung/gezupfte-saite/2026-11-13_S196_oud_zweiter_fall.md`:
`InstrumentBody` rechnet Löcher (`.lvinstbodyplan` Fassung 4, `plate.holes`; der Kreisring gegen Kirchhoff auf 0,09 %;
die drei Körper des Flügels neu gerechnet, gleich bis auf Abdruck und Rechenzeit). Die Oud mit ihren drei Löchern:
143 / 169 / 260 / 276 Hz bei 1,5 mm (+1 / −25 / +7 / −1 %), 148 / 186 / 291 / 304 Hz bei 1,75 mm — die Löcher heben
die ersten Moden um 3–5 %, **die Schwelle ist wieder verfehlt**. Zuordnung über `InstrumentBodyTool --shapes`: die
Arten der Formen und ihre Reihenfolge stimmen mit der Rechnung der Quelle überein (die Lesart von S195 „zweite Mode
mit zwei Bäuchen nebeneinander“ war falsch); die Abstände je Form (bis −20 % und +33 %) schließt keine Dicke.
Unbelegte Annahmen wirken stärker als die Schwelle (Balkenenden am Rand: erste Mode 148 → 228 Hz), und eine falsche
Annahme erfüllt sie (Faser quer, 2,5 mm: 156 / 208 / 240 / 285 Hz) — vier Frequenzen ohne gemessene Form prüfen den
Bauplan nicht. Die Messung stammt von einer Oud mit Luftraum, die Rechnung hat keinen.

✅ **KQ8 a** (Patrik S196): **KQ6 a kippt noch nicht — zuerst zieht der Luftraum nach `InstrumentBody`** (F-K1 a, in
34k-5 ohnehin vorgesehen), geprüft gegen Helmholtz und Kasten. Danach wird die Oud mit Luftraum gegen die vier
gemessenen Spitzen gerechnet; Deckendicke, Anschluss der Balkenenden und Schalentiefe stehen als benannte Annahmen im
Bauplan. Die Schwelle heißt dann: jede gemessene Spitze hat eine gerechnete Mode innerhalb von 10 %, und die
Zuordnung der Formen wird mit dem Bild belegt. Verfehlt die Oud auch das, kommt KQ6 a zur Vorlage. Grund: Messung
und Rechnung beschreiben heute nicht dasselbe Ding (ein Überschlag mit angenommener Schalentiefe von 19 cm legt die
Helmholtz-Frequenz auf rund 125 Hz, dicht an der ersten gemessenen Spitze), und KQ6 a trägt auch Laute und Cembalo.
Verworfen: b (KQ6 a kippt nach seinem Wortlaut auf das gemeinsame Plattenmodell — dessen Abweichungen aus der Probe
S195 sind größer als alles, was die Oud verfehlt), c (Bauplan mit Löchern bei 1,5 mm, −25 % an der zweiten Mode als
bekannt geführt, Schwelle an der Laute neu — dort wartet dieselbe Lücke), d (Faser quer, weil sie trifft —
widerspricht Instrument und Quelle). Kippt auf b, wenn die Oud mit Luftraum und belegbarer Schalentiefe weiter mehr
als 10 % verfehlt und sich das nicht auf eine Annahme zurückführen lässt; auf c, wenn sich die Schalentiefe nicht
belegen lässt und der Luftraum damit nur eine weitere freie Annahme wäre.

**KQ8 a gebaut (S196)** — `InstrumentBody/AirCavity.hpp`: die Moden der Platte (im Vakuum) und die Luft in den Löchern,
gekoppelt über den Druck des Hohlraums, exakt als Diagonale plus Rang 1; im Bauplan der Block `cavity` (Fassung 4);
geprüft gegen Helmholtz, den Kasten ohne Loch, zwei gekoppelte Schwinger und den dichten Löser von Eigen. Die Oud
(Bericht §7): aus Abb. 3 am Bild gelesen die Schale 21 cm tief, Löcher R 5,3 und R 2,0 cm; mit „Querschnitt halbe
Ellipse“ 20,6 l. **142 Hz ist die Mode der Luft, 226 Hz die von ihr verschobene erste Deckenmode.** Mit Balken am
Rand und 1,5 mm: 132 / 243 / 305 / 324 Hz — drei gemessene Spitzen mit eigener Mode (−7 % / +7,5 % / +9 %), die Spitze
bei 242 Hz ohne eigene Mode; mit frei endenden Balken liegt die Luftmode bei 100–117 Hz. Netzunabhängig (drei Netze).

✅ **KQ9 a** (Patrik S196): **KQ6 a gilt weiter, die Oud bekommt diesen Bauplan** — drei Löcher, Luftraum (Schale
21 cm, 20,6 l), Balken am Rand, 1,5 mm Decke; Dicke, Balkenanschluss und Querschnitt der Schale stehen als Annahmen
mit Vermerk im Bauplan, die Spitze bei 242 Hz als „ohne Gegenstück“ im Bericht. Cembalo und Laute folgen auf demselben
Weg, jeweils mit Luftraum. Grund: die Rechnung erklärt die beiden kräftigsten Spitzen (Luft und verschobene
Deckenmode) aus einer belegten Schalentiefe — das sind die Moden, die die Saite am Steg sieht. Verworfen: b (KQ6 a
kippt auf das Plattenmodell — es hat keinen Luftraum und damit die 142 Hz nicht), c (Oud zurückstellen, erst die
Laute — verbessert die Oud nicht, die Laute kommt ohnehin als Nächstes). Kippt auf c, wenn „Balkenenden am Rand“
als unbelegte Annahme nicht tragen soll; auf b, wenn die Laute mit Luftraum ihre gemessene Kurve um mehr als 10 %
verfehlt und sich das nicht auf eine Annahme zurückführen lässt. **Ersetzt durch KQ10 a.**

**Befund an der gemessenen Kurve (S196, Bericht §8).** Abb. 6 der Quelle, erstmals als Bild gelesen und
digitalisiert: Spitzen bei **101 / 139 / 203 (die stärkste, Gruppe 197–210) / 280 / 362 / 385 Hz**, bei 242 Hz ein
Tal. Tab. 3 (142 / 226 / 242 / 280) ordnet die Messung den vier Moden der FE-Rechnung der Quelle zu und ist keine
Liste der Spitzen. Die Übertragungskurve am Messpunkt gerechnet: mit den Balken, wie Abb. 3 sie zeichnet
(1,3–1,5 cm vor dem Rand endend), und 1,5 mm Decke liegen 101 / 203 / 280 / 362 Hz bei 0 / +3 / −1 / 0 %; die
Fassung nach KQ9 a bei +31 / +20 / −13 / +5 %. 101 Hz ist die Mode der Luft, 203 Hz die verschobene erste
Deckenmode. Die Spitze bei 139 Hz hat kein Gegenstück (gerechnet eine gegengleiche Mode bei 169 Hz); weder ein
Steg noch die Lage der kleinen Löcher nach Abb. 5 b schiebt sie dorthin.

✅ **KQ10 a** (Patrik S196; **ersetzt KQ9 a**): **Die Oud bekommt die Balken, wie Abb. 3 sie zeichnet** (aus dem
Bild gelesen, 1,3–1,5 cm vor dem Rand endend), drei Löcher, Luftraum 20,6 l, Decke 1,5 mm, kein Steg. Zielgrößen sind
die Spitzen der gemessenen Kurve bei 101 / 203 / 280 / 362 Hz, innerhalb von 3 %. Im Bericht: 139 Hz „ohne
Gegenstück, möglich eine Mode des ganzen Instruments“ (es war frei gelagert, die Rechnung hält Schale und Rand
fest), die gerechnete Mode bei 169 Hz „in der Messung nicht als Spitze“. KQ6 a gilt weiter; Cembalo und Laute
folgen mit Luftraum. Grund: vier der sechs Spitzen innerhalb von 3 %, darunter die Mode der Luft und die stärkste
Spitze, und die unbelegte Annahme „Balken am Rand“ entfällt. Verworfen: b (1,6 mm — trifft auch 385 Hz, die vier
großen etwas schlechter; der Unterschied liegt in der Lesegenauigkeit), c (KQ9 a bleibt — verfehlt die Mode der
Luft um 31 % und die stärkste Spitze um 20 %), d (Oud zurückstellen, bis 139 Hz geklärt ist — die Decke allein
gibt die Spitze in keiner Gegenprobe her). Kippt auf d, wenn die Oud nur mit einem Bauplan ausgeliefert werden
soll, der jede gemessene Spitze erklärt. **Lehre:** eine Tabelle „gemessen gegen gerechnet“ ist die Zuordnung der
Quelle — die gemessene Kurve selbst lesen, bevor eine Schwelle an ihr hängt.

**KQ10 a gebaut (S196)** — `asset/loop/instrument_bodies/oud.lvinstbodyplan` (Schreiber `make_oud.py`) und
`oud.lvinstbody` (243 Moden bis 5 kHz): sechs Stegpunkte, je Chor einer (Tasten 36 / 41 / 45 / 50 / 55 / 60, die
leeren Saiten); Dämpfung α = 0,06 f + 23 1/s aus den Halbwertsbreiten der gemessenen Kurve. Gekoppelte Moden
99,9 / 168,6 / 207,8 / 269–280 / 351 / 362 Hz, gegen 101 / 203 / 280 / 362 Hz −1 / +2 / −2 / 0 %. Der Körper
trägt je Mode den Anteil der Luft (`.lvinstbody` Fassung 3, `airShare`), der Wächter rechnet die Dämpfung damit
nach. Bericht §9.

**Befund an der Laute (S197, Bericht `../modellierung/gezupfte-saite/2026-11-13_S197_laute.md`).** Woodhouse 2021
Abb. 1 (Stegadmittanz der Laute, zwischen Chor 1 und 2, dB re 1 m/s/N) als Bild gelesen: Spitzen bei **132 / 150 /
277 / 341 / 378 / 476 Hz** mit −28 / −34 / −17 / −20 / −32 / −12 dB. Die Rauwolf-Zeichnung ist ein Vektor-PDF 1:1 und
gibt Umriss, Rose, Steg und über sieben Querschnitte den Hohlraum (14,0 l), aber weder Balken noch Deckendicke; ihre
Mensur ist 677,4 mm, die der gemessenen Laute und des Saitensatzes 625 mm. Die Decke allein ist am Steg 12–18 dB
beweglicher als gemessen — es fehlen die Stegleiste und die Last der gedämpften Saiten (Summe der Wellenwiderstände
aus Woodhouse & Lynch-Aird 2019 Tab. II: 2,47 N s/m; dass die Saiten gedämpft waren, ist Annahme). Eine Schwelle nur
auf die Lage lässt einen Bauplan durch, der 3 % hält und die stärkste Spitze einer am Messpunkt unsichtbaren Mode
zuordnet (−17 dB).

✅ **KQ11 a** (Patrik S197): **Zielgrößen der Laute sind die vier Spitzen 132 / 277 / 341 / 476 Hz in Lage und Höhe**
— Lage innerhalb von 5 %, Höhe innerhalb von ±6 dB, gerechnet am Messpunkt der Quelle mit Stegleiste und Saitenlast.
Die Saitenlast gehört nur zum Vergleich; der Körper unter `asset/` ist ohne Saiten. 150 und 378 Hz stehen im Bericht
als „ohne Gegenstück“. Grund: erst die Höhe am Messpunkt zeigt, ob eine gerechnete Mode die gemessene ist, und sie
ist, was die Saite am Steg sieht. Verworfen: b (nur die Lage, 3 % wie bei der Oud — lässt die falsche Zuordnung
durch), c (3 % und ±6 dB zugleich — kein Fall hält beides, der Bauplan stammt von einer anderen Laute als die
Messung). Kippt auf c, wenn ein Fall beides hält; auf b, wenn die Annahme „Saiten gedämpft“ nicht Teil einer
Zielgröße sein soll.

✅ **KQ12 a** (Patrik S197; **ergänzt KQ4 a und KQ6 a**): **Der Bauplan nimmt die Form der Rauwolf-Laute, alle Längen
mal 625/677,4** (Mensur der gemessenen Laute und des Saitensatzes; Hohlraum 11,0 l), mit Vermerk im Bauplan. Grund:
Saiten, Stimmung und gemessene Admittanz gehören zu einer Laute mit 0,625 m; mit gleichen Annahmen liegt der Bauplan
1:1 bei −19 / −15 / −8 %, verkleinert bei −1 / −5 / +2 / +3 %. Verworfen: b (Rauwolf 1:1, die Annahmen gleichen den
Größenfehler aus), c (Rauwolf 1:1 als eigenes Instrument ohne gemessenes Ziel). Kippt auf b, wenn unveränderte Maße
wichtiger sind als die Übereinstimmung mit Saiten und Messung.

**KQ11 a und KQ12 a gebaut (S197)** — `asset/loop/instrument_bodies/lute.lvinstbodyplan` (Schreiber `make_lute.py`)
und `lute.lvinstbody` (128 Moden bis 5 kHz): Decke 1,8 mm, sieben Querbalken bis an die Muschel (14 mm, der zweite
9,8 mm), Rose zu 85 % offen, Stegleiste 7 g, Dämpfung α = 60 1/s und Güte der Luft 12 aus den Höhen der gemessenen
Kurve — alles Annahmen mit Vermerk; acht Stegpunkte, je Chor einer (Tasten 38 / 41 / 43 / 48 / 53 / 57 / 62 / 67).
Gekoppelte Moden 132,1 / 264,1 / 334,6 / 471,8 / 488,6 Hz; die Stegadmittanz mit Saitenlast gegen die vier Ziele:
Lage −1,8 / −4,6 / −1,3 / +3,6 %, Höhe −0,3 / +4,7 / −2,7 / +0,6 dB. Test „Loop Koerper 34k-5 Luftraum die
mitgelieferte Laute“ prüft beides am Körper. Offen (Bericht §7): 150 und 378 Hz, die Steife am Steg unter 120 Hz, die
Breite der Luftmode.

**Befund am Cembalo (S197, Bericht `../modellierung/gezupfte-saite/2026-11-13_S197_cembalo.md`).** Eine gemessene
Kurve des Bodens gibt es in den geladenen Quellen nicht. Bader, Plath & Kontopidis 2025 zeigt dafür den Boden des
Dulcken 1755 fast als Bauplan: Abb. 2 (Eingabe ihres Rechenmodells: Umriss, beide Stege mit Stiften, Anhangleiste des
4′, Querleiste, vier Rippen), Abb. 1 (gemessene Dicke, 497 Punkte, 2,4–7,5 mm), dazu gemessen die Luftresonanz 37 Hz
und die Abklingzeit des Bodens 235 ms. Maßstab aus den Stufen des Umrisses: 14 px je cm, Boden 166,4 × 79,7 cm
(Gegenprobe über die Breite des Instruments, 847 mm). Der Dulcken hat 52 Tasten (H₁–d‴), der Taskin 61.

✅ **KQ13 a** (Patrik S197; **ersetzt in KQ2 a und KQ6 a den Ersatz-Bauplan nach dem Taskin**): **Der Körper des
`harpsichord` ist der Boden des Dulcken 1755 nach Bader u. a. 2025** — Umriss, Stege, Stiftorte, Rippen, Querleiste,
Anhangleiste aus Abb. 2, Dicke aus Abb. 1. Die Saiten bleiben die des Taskin 1769 (KQ2 a); Vermerk in Bauplan und
Tafel „Boden Dulcken 1755, Saiten Taskin 1769“. Grund: Geometrie und Zielgrößen stammen aus demselben Instrument, fast
jedes Maß des Bodens ist gemessen statt gesetzt. Verworfen: b (Ersatz-Bauplan Taskin aus elf Mensuren — außer der
Steglinie nichts belegt), c (das Instrument ganz als Dulcken — seine Mensuren und Saiten sind nicht abgedruckt). Kippt
auf c, wenn sich die Mensuren des Dulcken beschaffen lassen.

✅ **KQ14 a** (Patrik S197): **Die gemessene Dicke geht als Feld in den Bauplan.** Befund danach: `InstrumentBody` hat
das Feld seit Fassung 1 (`plate.thicknessGrid`, der Steinway nutzt es) — die Vorlage nannte irrtümlich einen Eingriff
in die Bibliothek; es gibt keine neue Fassung und keine neu zu rechnenden Körper. Gilt auch für die Harfe (Bell 1988:
10 → 3 mm).

✅ **KQ15 a** (Patrik S197): **Die Tiefe des Hohlraums bleibt bei 20,7 cm** — dem Wert, bei dem die Formel für starre
Wände die 37 Hz gibt, die die Quelle aus Lochradius und Volumen selbst rechnet, und der zu 256 mm Höhe des Instruments
passt. Geprüft wird Helmholtz bei starrer Wand 37 Hz innerhalb von 3 % und die Dämpfung aus der gemessenen Abklingzeit
(α = 6 ln 10 / 0,235 s). Die gekoppelte Luftmode liegt bei 31,7 Hz, **14 % unter der Messung — bekannte Abweichung**,
in Bauplan und Bericht mit den möglichen Ursachen. Verworfen: b (Tiefe 13–15 cm, bis die gekoppelte Mode trifft — mit
der Höhe des Instruments nicht vereinbar), c (erst die Ursache suchen — es gibt keine zweite Messgröße, die die
Kandidaten trennt). Kippt auf c, wenn eine gemessene Kurve des Dulcken oder Savage 1992 vorliegt; auf b, wenn die
Luftmode in 34k-6 hörbar falsch liegt.

✅ **KQ16 a** (Patrik S197; **berichtigt KQ13 a**: die verlängerte Steglinie verlässt den Boden): **Die 52 Tasten des
Dulcken (35–86) behalten ihren Punkt; die Tasten 29–34 bekommen den Punkt der Taste 35, die Tasten 87–89 den der
Taste 86**, mit Vermerk je Punkt. Grund: 52 von 61 Tasten liegen dort, wo am Dulcken die Saite gleicher Tonhöhe den
Steg trifft. Verworfen: b (61 Tasten gleichmäßig über die Steglinie — jede Taste eigener Punkt, aber keine am Ort
ihrer Tonhöhe), c (`harpsichord` auf 52 Tasten — widerspricht KQ2 a). Kippt auf b, wenn in 34k-6 an den gleichen
Basspunkten ein Sprung über 6 LU entsteht.

**KQ13 a bis KQ16 a gebaut (S197)** — `asset/loop/instrument_bodies/harpsichord.lvinstbodyplan` (Schreiber
`make_harpsichord.py`) und `harpsichord.lvinstbody`: 61 Stegpunkte auf der Linie des 8′-Stegs, Dicke als Raster von 2 cm,
Buche für die Stege, Breiten der Leisten und Querschnitte der Stege als Annahme mit Vermerk. 389 gekoppelte Moden bis 5 kHz (5,7 min): Luft 31,7 Hz, Boden 95,9 / 117,8 / 166,1 / 183,0 / 225,0 Hz; Helmholtz bei
starrer Wand 37,0 Hz. Test „Loop
Koerper 34k-5 Luftraum das mitgelieferte Cembalo“. Offen (Bericht §8): keine gemessene Mode des Bodens, Dämpfung für
alle Frequenzen gleich, Dicke im Diskant eher zu dick gelesen. **Als Nächstes die Harfe** (Bell 1988), dann die
Gitarre.

**Befund an der Harfe (S197, `../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md`).** Bell 1988 am Bild
gelesen: Boden 131 cm, 41 → 10 cm breit, 10 → 3 mm dick, Faser quer, Deck- und Zugleiste aus Buche, zwei
Fichtenleisten; **sechs Öffnungen in der Rückseite der Schale** (Tab. 4.1: 58–93 cm², Lippen 1,2–2,1 cm), Luftvolumen
27 ± 2 l, Helmholtz bei starrer Wand 190 Hz; Tab. 6.1: 17 gemessene Moden des Kastens F mit Güte (186 / 204 / 250 /
289 / 332 / 421 / 468 / 535 Hz …), darunter das gekoppelte Paar aus Luft und erster Bodenmode (186 / 204 Hz) und
Kopplungen mit höheren Luftmoden (289, 637, 720 Hz). `InstrumentBody` kannte Öffnungen nur als Löcher der Platte
(`AirCavity.hpp`, `airCavityQuantities`) und rechnet nur die Helmholtz-Mode.

✅ **KQ17 a** (Patrik S197): **Der Hohlraum bekommt Öffnungen außerhalb der Platte** — `cavity.openings` (je Öffnung
Ort, Höhe über der Platte, Fläche, Lippenlänge, Quelle), immer geschrieben, **Bauplan Fassung 5**; `airCavityQuantities`
nimmt Löcher und Öffnungen parallel, eine Öffnung strahlt als freie Punktquelle von ihrem Ort. Bestehende Baupläne
rechnen gleich; alle sechs Körper neu gerechnet und verglichen, voller Lauf unter beiden Compilern. Grund: nur so ist
abgebildet, was gebaut ist. Verworfen: b (Öffnungen als Löcher im Boden — 450 cm² aus einem Boden, der an der
schmalen Stelle 10 cm breit ist), c (Harfe ohne Luftraum — gibt das Paar 186 / 204 Hz auf). Kippt auf c, wenn der
Eingriff nicht gewünscht ist und die Harfe nur oberhalb von 250 Hz stimmen soll. **Offen:** die höheren Luftmoden
im Kasten (Vorlage, sobald die Harfe einmal gerechnet ist und Tab. 6.1 mit Zahlen zeigt, was ohne sie fehlt); der
Überschlag mit einzelnen Öffnungen gibt 225 Hz statt der gemessenen 190 Hz — die Mündungskorrektur wird an Bells
Messung gestellt.

**Befund am Rand des Harfenbodens (S198).** Kap. 7 von Bell gelesen (Kasten G lose, in der Harfe, besaitet): ab
S(1,3) ändern Einbau und Saiten die Lage um höchstens 2–4 %, zwei Kästen desselben Modells liegen bis 6 %
auseinander, die Saiten sitzen auf der Knotenlinie aller S(2,n). Der Boden steckt zwischen Halte- und Randleiste
(Abb. 2.6). Gerechnet (Boden mit Leisten im Vakuum, geeichtes Holz, S(1,2)–S(1,7) gegen Tab. 6.1): Rand eingespannt
+47 … +16 %, gestützt −20 … −16 %, Drehfeder 3000 N bei gehaltenem w −5 … +1 %, Holz stellen (E quer × 1,5) −14 …
−10 % und die Eichung am freien Boden verloren. Zahlen in
`../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md` §8–§10.

✅ **KQ18 a** (Patrik S198): **Der Rand der Platte steht im Bauplan** — Block `rim`: eingespannt (Vorgabe, wie bisher)
oder elastisch (w gehalten, Drehfeder in N), immer geschrieben, **Bauplan Fassung 6**; `buildSystem` rechnet die Feder
als Randterm. Keine Wegfeder: sie bessert nur S(2,1), die die Saiten nicht anregen, und verschlechtert S(1,5)–S(1,7).
Verworfen: b (Holz oder Leisten stellen). Kippt, wenn S(2,1) Ziel wird (Stegpunkte neben der Mittellinie).
✅ **Folgeentscheid zu KQ18 a** (Patrik S198): **ein Federwert für den ganzen Rand**, kein Verlauf. Am selben Ziel ist
die größte Abweichung 5 gegen 3 % (Kasten F) und 7 gegen 5 % (Kasten G besaitet) — innerhalb der Streuung des Baus;
für den einen Wert spricht die Bauweise. Kippt, wenn die Höhen der Admittanz je Saitenort (Abb. 7.22) mit gleicher
Feder die Bäuche am Diskant sichtbar falsch setzen. **Offen:** S(2,1) 17–23 % zu hoch (kein Befund über den Rand);
Ziele und Schwelle der Harfe (Kasten G besaitet, Lage und Höhe mit Saitenlast) als nächste Vorlage.

🔴 **Berichtigung (S198, nach KQ18 a):** der Kipppunkt des Folgeentscheids ist eingetreten, und mehr als das. An der Lage der Bäuche längs der Deckleiste (Bell Abb. 7.8–7.16) geprüft, war die Zuordnung der gerechneten Formen zu Bells S(1,n) um eins versetzt (die Form zu S(1,n) hat n + 1 Bäuche, der am Bassende ist schwach). Richtig zugeordnet trifft der **gestützte Rand** (`elastic`, Feder 0) Ort und Frequenz zugleich: Lage +10 … −8 %, stärkster Bauch ±1 Messort; mit 4500 N liegen die Bäuche 6–9 Messorte zu weit am Bass. Die Zahlen „gestützt −20 … −16 %“ und die Federwerte 3000 / 4500 N im Befund oben sind hinfällig. `rim` und Fassung 6 bleiben (die Vorgabe ist eingespannt); die Harfe bekommt Feder 0. Zahlen im Bericht §11. Lehre: Moden nie nur über Frequenz und Zahl der Bäuche zuordnen, immer auch über deren Lage gegen ein gemessenes Profil.

✅ **KQ19 a** (Patrik S198): **Ziele der Harfe** — der Test prüft S(1,2)–S(1,7) am Kasten G in der Harfe (Bell Abb. 7.8–7.16): Lage ≤ 10 % gegen „ohne Saiten“ und gegen „besaitet“, Ort des stärksten Bauchs ≤ 2 Messorte, Höhe ≤ 6 dB gegen „ohne Saiten“ mit der Dämpfung des Bauplans aus Bells Güten ohne Saiten; S(1,6) fällt bei der Höhe heraus; S(1,1)− und S(1,8) stehen als bekannte Abweichung im Test. Der erste Probekörper verfehlte zwei Ziele knapp (S(1,2) Lage +10,4 %, S(1,7) Höhe −7,3 dB); nach dem Kipppunkt wurde die Ursache gesucht statt die Schwelle geweitet (Bericht §11): Leistenmasse, Wegfeder am ganzen Rand und schmalerer freier Boden scheiden aus; an Bells Messort 2 (Abb. 6.6) liegt die Messung 10–20 dB über der Rechnung, auch zwischen den Resonanzen — das Diskantende ist zu fest gehalten.

✅ **KQ20 a** (Patrik S198): **Halt je Randstück.** `rim.sections` — Abschnitte des Rands, je Abschnitt Kanten des Umrisses (`edges: [von, bis]`), eine Wegfeder (N/m²) und eine Drehfeder (N); im Abschnitt ist die Auslenkung nicht gehalten, der übrige Rand trägt `support`. **`.lvinstbodyplan` Fassung 7**, `sections` immer geschrieben, Fassung 6 liest sich ohne Abschnitte. Das hebt den Ausschluss der Wegfeder aus KQ18 a auf (seine Begründung beruhte auf der falschen Zuordnung). Geprüft gegen die Lévy-Lösung einer Platte mit einer freien Kante auf 1 %.

✅ **KQ21 a** (Patrik S198): **Fassung 7 bleibt, die Harfe bekommt an der Diskantkante 3·10⁶ N/m²** — angepasst, nicht gemessen. Am vollen Kasten gerechnet (Bericht §12) bringt keine Feder S(1,5)–S(1,8) zugleich in die Schwellen (der Kipppunkt von KQ20 a, wörtlich eingetreten); mit 3·10⁶ N/m² liegen S(1,3)–S(1,7) darin (S(1,7) −5,4 statt −7,4 dB), der Pegel an Messort 2 steigt um 5–10 dB von rund 20 dB Lücke. Bekannte Abweichungen im Test: S(1,1)−, S(1,8) (−14 dB) und die Lage von S(1,2) gegen den Kasten ohne Saiten (+10,4 %; besaitet +7 %). Offen: die übrige Ursache am Diskantende (Boden dort dünner, Kopfblock schwingt mit, Leisten enden vor der Kante — nicht untersucht), die Taste je Saite (Annahme Pedal Mitte).

✅ **KQ22 a** (Patrik S199): **Je chromatischer Taste ein Stegpunkt im Bauplan der Harfe** — 80 Stegpunkte für die Tasten 25–104 an den 46 Ösen: die weiße Taste an der Öse ihrer Saite (Pedal in der Mitte), die schwarze an der Öse der Saite darunter (Pedal unten), die Taste 25 an der tiefsten Saite (Pedal oben); je Punkt steht in `source`, welche Saite mit welcher Pedalstellung gemeint ist. Kein neues Format, keine Änderung am Programm. Befund: `bridgePointOf` (`src/loop/Soundboard.cpp`) sucht die Taste genau — mit 46 Punkten hätten 34 Tasten im Umfang keinen Körper, der Ton liefe dort ohne Faltung (gegen das Ziel „jede Taste“ aus 34k-6). Nachgerechnet am Körper (`proben/2026-11-15_S199_harfe_nachbarpunkte.py`): benachbarte Saiten unterscheiden sich je Terzband im Mittel um 1,5 dB (90 % unter 3,3 dB, an Knoten einzelner Moden bis 10,4 dB), breitbandig um 0,4 dB (höchstens 1,7 dB) — die Wahl „Saite darunter“ gegen „Saite darüber“ liegt unter der Schwelle von 6 dB aus KQ19 a. Grund: die Zuordnung Taste → Saite steht mit Quelle im Bauplan, wie bei den Randtasten des Cembalos (KQ16 a); das Programm muss nichts über Harfen wissen. Verworfen: b (Regel „nächster Punkt darunter“ in `bridgePointOf` — gälte für jeden Körper, gäbe bei Laute und Oud jeder gegriffenen Note den falschen Chor und ließe eine versehentliche Lücke still klingen), c (nur die weißen Tasten). Kippt, wenn die Pedalstellung in 34k-6 / 34k-7 als Spielweise bestimmen soll, welche Saite eine Taste spielt (dann trägt der Stegpunkt die Saite statt der Taste: neue Bauplan-Fassung, alle Körper neu), oder wenn in 34k-6 an einer schwarzen Taste ein Sprung über 6 LU gegen ihre weißen Nachbarn entsteht. Der Körper ist neu gerechnet (97 s): gleich bis auf Abdruck, Rechenzeit und die 34 neuen Spalten, die den Wert ihrer Saite tragen. **Nebenbefund:** Laute und Oud haben nur an den Tasten ihrer leeren Saiten einen Körper (8 und 6 Stegpunkte) — das löst nach Plan der Saitensatz in 34k-8.

**Gitarre, Modalfit am Archiv Mores (S199)** — Bericht [2026-11-15_S199_gitarre_modalfit.md](../modellierung/gezupfte-saite/2026-11-15_S199_gitarre_modalfit.md). Weg nach Ducceschi 2026 §3.4 mit zwei Abweichungen (volles Signal mit Exponentialfenster statt 62,5 ms; Pole aus ESPRIT über alle sechs Stegkurven statt Spitzensuche). Befund: der freie Fit (Residuen je Kurve) trifft die Kurven, ist aber kein Satz von Moden (24–51 % der Moden ohne gemeinsames positives Vorzeichen an den Antriebspaaren); eingeschränkt auf Normalmoden mit einer Form längs der Stegeinlage trägt der starre Stab bis rund 1,2 kHz, **mit Biegung (φ(x) = a + b x + c x²) bis 5 kHz** (g36: 1,3 / 1,7 / 2,7 / 3,6 dB gegen frei 1,1 / 1,5 / 2,4 / 2,8 dB) — je Mode Frequenz, Dämpfung und der Wert an jeder der sechs Saiten; der Kipppunkt von KQ3 a greift nicht. Dieselben Moden erklären die Nahfeld-Mikrofone bis 400 Hz auf 1,2–2,7 dB (reflexionsarm), 400–1000 Hz auf 3,6–5,9 dB, darüber nicht (5–13 dB). Gegenprobe gegen Wright 1996 Tab. 5.4: wirksame Masse an Saite 6 über 85–240 Hz 0,053–0,062 kg an vier von fünf Kandidaten gegen 0,062 kg.

✅ **KQ23 a** (Patrik S199): **Vorbild der `classical_guitar` ist g34 des Archivs Mores — Manuel Contreras 1971** (Zeder / Rio-Palisander, 662 mm, 1670 g, im reflexionsarmen Raum gemessen), nachdem die dichten Polpaare an A0 und T1 geklärt sind. Grund: bester Stegfit über 1 kHz (2,5 / 2,3 dB gegen 3,3 / 3,6 dB bei g35), der Schall bis 400 Hz am besten erklärt (1,2–2,0 dB), Messung reflexionsarm. Geklärt: die Paare sind geteilte Pole — ein Pol je Paar trifft 85–240 Hz besser (0,82 statt 1,06 dB): A0 98,1 Hz / Q 24, T1 199,7 Hz / Q 12, wirksame Masse 0,054 kg. Vermerk im Körper: „Mensur 662 mm; Saiten nach Woodhouse 2012 für 650 mm“. Verworfen: b (g35, M. López Bellido 1978 — 652 mm und sauber getrennte tiefe Moden, aber Fit über 1 kHz schlechter, Hammer fällt bei 8 kHz), c (g36, Fichte — Stufe bei 2,8 kHz ungeklärt), d (g08, 2018 — halbhallig). Kippt auf c, wenn die `classical_guitar` ausdrücklich eine Fichtendecke haben soll; auf b, wenn die Mensur des Vorbilds in 34k-6 in die Rechnung eingeht. **Offen:** Abstrahlung oberhalb von rund 500 Hz und der Hörort (Nahfeld 10 cm); Ablage eines gemessenen Körpers ohne Bauplan; die zweite Richtung am Steg; Pole nach ESPRIT allgemein nachstellen.

✅ **KQ24 a** (Patrik S199; **ersetzt in KQ3 a „Abstrahlgewichte aus dem statistischen Teil über Plattenwerte“**): **Die Abstrahlung der Gitarre ist gemessen und geteilt** — bis zur Grenze trägt jede Mode ein komplexes Gewicht aus dem Fit an den Mikrofonen (ein Satz je Hörort für alle drei Schlagorte), darüber einen Betrag je Terzband aus dem gemessenen Pegel mit gezogenem Vorzeichen (Samen 1), wie `listeningMagnitude` im statistischen Teil der anderen Körper. Hörorte: `left` = Mikrofon bass, `right` = Mikrofon treble, 10 cm über der Decke (Nahfeld, Vermerk). Die Grenze nach dem kleineren Fehler über beide Hörorte: **1 kHz** (1,62 dB gegen 1,84 dB bei 500 Hz). Grund: der Weg aus KQ3 a liefert ohne Bauplan nichts (Probe S195); ein Gewicht je Mode bis 5 kHz verfehlt den Terzpegel über 1 kHz um 2,7–5,9 dB (bis 10 dB), geteilt bleiben 1,4–2,6 dB. Verworfen: b (je Mode bis 5 kHz), c (Modell der Decke mit Ersatz-Bauplan). Nicht gerechnet: der Unterschied Nahfeld 10 cm gegen 1 m (das Archiv enthält die Fernfeld-Mikrofone nicht). Kippt auf eine Korrektur je Band oder auf c, wenn 34k-6 gegen die Aufnahmen eine Schieflage des Spektrums zeigt; auf c, wenn der Hörort wie bei den anderen Körpern in 1 m liegen soll.

✅ **KQ25 a** (Patrik S199): **Ein gemessener Körper ist eine `.lvinstbody` mit Herkunft „Messung“** — **`.lvinstbody` Fassung 4**: `origin` (`plan` / `measurement`) und `measurement` (`file`, `fingerprint`, `fitVersion`), beides immer geschrieben, Fassung 3 liest sich als `plan`. An der Stelle des Bauplans steht die Beschreibung `<name>.lvinstbodyfit` unter `asset/` (Datensatz mit DOI und SHA-256, Gitarre, Kanäle, Lage von Schlag und Aufnehmern, Einstellungen des Fits, Stegpunkte, Hörorte, Annahmen, Prüfzahlen); der Körper trägt ihren Abdruck (Bytes ohne Wagenrücklauf) und die Fassung des Fits (`kFitVersion`). Der Wächter prüft bei `measurement` Abdruck, Fit-Fassung, Stegpunkte und Hörorte gegen die Beschreibung. Grund: der gemessene Körper ist dieselbe Sache wie ein gerechneter; alles, was Körper liest, liest ihn. Verworfen: b (Stegmoden nur in der Tafel des Kerns), c (eigene Dateiart). Kippt auf b, wenn die Gitarre nicht in der Körper-Auswahl erscheinen soll.

**KQ23 a bis KQ25 a gebaut (S199)** — `asset/loop/instrument_bodies/classical_guitar.lvinstbodyfit` und `classical_guitar.lvinstbody` aus `make_guitar.py <qualified_selected_impulses.mat>` (numpy, scipy; 3,5 min): 75 Moden bis 5 kHz (52 über 1 kHz), sechs Stegpunkte (Tasten 40 / 45 / 50 / 55 / 59 / 64), Hörorte `left` / `right`. Fehler über die sechs Stegkurven mit Normalmoden 1,01 / 1,77 / 2,45 / 2,31 dB (frei 0,91 / 1,39 / 1,98 / 1,55 dB); drei Paare unter 300 Hz zusammengelegt (A0 98,0 Hz / Q 23; T1 200,1 Hz / Q 13; 260,1 Hz / Q 29, dort 0,75 statt 0,67 dB); wirksame Masse an Saite 6 über 85–240 Hz 0,049 kg (Wright 0,062 kg); Terzpegel an den Hörorten auf 0,65–2,52 dB. Die sieben Körper mit Bauplan mit `InstrumentBodyTool --rewrite` auf Fassung 4 geschrieben und verglichen: gleich bis auf `version`, `origin`, `measurement`. **Offen:** die zweite Richtung am Steg, dichte Paare über 300 Hz, Nahfeld gegen 1 m, die Gitarre in der Körper-Auswahl der App ungeprüft.

**Befund über 5 kHz (S199)** — die Messung trägt bis rund 10 kHz (Hammerkraft −6,5 dB bei 8 kHz, −10,5 dB bei 10 kHz, −24 dB bei 16 kHz; Störabstand an den Mikrofonen 15–22 dB bei 8 kHz, 11–16 dB bei 10 kHz, darüber unter 10 dB); der gemessene Pegel von Schalldruck je Kraft bleibt von 2 bis 10 kHz flach. Vier Fassungen gegen die Messung (Terzpegel 6,3 / 8 / 10 kHz `left`; Abklingen α in 1/s gegen gemessen 211 / 231 / 247; Schwankung des Pegels 6–10 kHz gegen gemessen 5,5 dB): **A** nur die Ausläufer der 75 Moden −3,6 / −4,4 / −7,7 dB, kein Abklingen (ein glatter Sockel), 0,5 dB; **B** statistischer Teil nach `estimate` wie bei den Körpern mit Bauplan +10,4 / +12,7 / +11,8 dB (Formwert und Abstrahlgewicht sind an gefitteten Polen gegenläufig, 2,6 dB; das angepasste Gesetz liegt unter der Dämpfung der Pole; die Gegenprobe im eigenen Band 2,5–5 kHz liegt 2–9,5 dB zu hoch); **C** statistischer Teil mit Größen an der Messung −0,4 / +1,2 / −0,8 dB, 211 / 218 / 240 1/s, 5,1 dB; **D** Modalfit bis 10 kHz: über 5 kHz 33 Pole, ihr Abstand wächst (133 → 167 Hz, Überlappung 1,2–1,4 — Ersatzpole, keine Moden), Fehler über die Stegkurven mit Normalmoden 5,7 / 6,0 dB, das Band 2,5–5 kHz wird schlechter (3,1 statt 2,3 dB). Nebenbefunde: die Aufteilung zwischen Formwert und Abstrahlgewicht ist über rund 2,5 kHz aus der Messung nicht bestimmt (Schlagorte und Aufnehmer an verschiedenen Stellen), nur das Produkt — für den Klang zählt nur das Produkt; im Band 3–4 kHz klingt der Körper schneller ab als gemessen (α 310 / 276 gegen 164 / 203 1/s).

✅ **KQ26 a** (Patrik S199): **Die Gitarre trägt über 5 kHz einen statistischen Teil bis 20 kHz, dessen Größen an der Messung bestimmt sind (Fassung C)** — Dämpfungsgesetz aus dem Abklingen der Mikrofone je Terzband 2,5–10 kHz, Betrag der Abstrahlung je Hörort aus dem Terzpegel 6,3–10 kHz, Dichte und Streuung am Steg aus den Polen 2,5–5 kHz, Samen 1; über 10 kHz fortgesetzt, nicht geprüft (Vermerk in der Beschreibung). Das Format der Körperdatei bleibt; `kFitVersion` 2. Verworfen: b (Modalfit bis 10 kHz), c (bei 5 kHz enden), d (`estimate` wie bei den Körpern mit Bauplan). Kipppunkte: fallen in 34k-6 die Töne über 5 kHz gegen die Aufnahmen zu hell oder zu rau aus, zuerst die Dichte prüfen (mit dreifacher Dichte bleiben Pegel und Abklingen, die Schwankung 5,2 / 6,0 dB).

✅ **KQ27 a** (Patrik S199): **Die Form, in der der Körper in den Kern kommt, leitet 34k-6 her; das Werkzeug dazu baut 34k-7.** Zeile 34k-5 verliert den Satz zum Stegmoden-Werkzeug und gilt mit den fünf Körpern als fertig. 34k-6 rechnet am Prüfstand die Formen gegeneinander — alle Moden in der Saitenschleife; Moden bis zu einer Grenze in der Schleife und der Rest gefaltet; nur Stegkraft aus dem Kern und Faltung wie beim Flügel — gegen Lautheit, Sprünge, Ausklang und Rechenzeit und legt sie als GZ5 vor. Grund: das Werkzeug legt ein Datenformat fest, bevor feststeht, was der Kern braucht; die Körper tragen weit mehr Moden als die Liste der Vorlage (Gitarre 236, Cembalo allein im Band 2,5–5 kHz 243, die Vorlage 5–10 je Instrument). Verworfen: b (das Werkzeug jetzt nach Wortlaut, alle Moden als `StegMode` in die Tafel). Kippt nachträglich auf denselben Bau, wenn die Herleitung die Liste in der Tafel mit wenigen Moden als richtige Form ergibt.

✅ **GZ6 a** (Patrik S199): **An der `classical_guitar` setzt die Stufe die Auslenkung und kippt das Spektrum des Zupfs** — Auslenkung 4 mm · 10^(Stufe/20) bei 16 cm vom Steg (Pavlidou 1997 nach Scherrer 2013 Tab. 2.1: 0,8 mm „soft“, 4 mm „strong“); dazu eine Neigung von 0,16 dB je Oktave je dB Stufe um 1 kHz, Belegkraft „angepasst an Iowa MIS, eine Gitarre, von Hand gespielt“. Der Kern rechnet weiter je Stufe einen eigenen Ton. Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-15_S199_dynamik_je_teilton.txt`, 66 Töne in pp / mf / ff, 748 Teiltöne): ff − pp im Mittel 18,7 dB, Neigung 3,0 dB je Oktave (ff − mf 0,8); Rest gegen die Messung 7,80 dB mit Neigung, 8,63 dB nur mit Auslenkung, 8,33 dB mit Fingerbreite je Stärke (6,3 mm), bei 13 dB Streuung. Verworfen: b (nur die Auslenkung — jede Stärke klingt gleich), c (Fingerbreite je Stärke — die Messung trägt sie nicht). Kippt auf eine vierte Fassung, wenn Scherrer 2013 Kap. 3 ein Gesetz für die Ablösung je Stärke hergibt (vor dem Bau lesen); auf b, wenn die Neigung an einer zweiten Aufnahme nicht wiederkehrt.

✅ **GZ5 a** (Patrik S199): **In der Saitenschleife stehen alle Moden der Körperdatei (bis 5 kHz, ohne den statistischen Teil); der Kern gibt die Kraft am Steg senkrecht zur Decke aus, die App faltet sie mit der Antwort des ganzen Körpers an beiden Hörorten wie beim Flügel.** Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-15_S199_steg_formen.txt`, Gitarre, 22 Tasten, gegen alle 236 Moden in der Schleife; größter Betrag in Lautheit / Pegel bei 1–2 s): Moden der Datei (75) 0,00 LU / 0,34 dB; bis 2 kHz (41) 1,0 LU / 1,0 dB; bis 1 kHz (23) 1,1 LU / 2,4 dB; bis 500 Hz (8) 1,5 LU / 10,5 dB; starr 7,2 LU / 22,4 dB; der Rest der weggelassenen Moden als Feder bringt wenig; Abstrahlung nur aus der Kraft senkrecht zur Decke höchstens 0,6 LU daneben (Median 0,07). Moden bis 5 / 2 / 1 kHz je Körper: Gitarre 75 / 41 / 23, Laute 128 / 34 / 13, Oud 243 / 73 / 28, Harfe 145 / 36 / 15, Cembalo 389 / 106 / 38. **Berichtigt GZ4 a** in einem Satz: die Faltung nach dem Kern ersetzt den Steg nicht, sie trägt aber die Abstrahlung. Verworfen: b (nur bis 2 kHz), c (nur bis 1 kHz), d (alle Moden samt statistischem Teil in der Schleife, Abstrahlung im Kern). Nicht gemessen: Rechenzeit; die anderen vier Instrumente. Kippt je Instrument auf b, wenn der Zeitbereichs-Kandidat mit allen Moden die 4,6 % nicht hält.

✅ **GZ5-1 a** (Patrik S199; **ergänzt GZ5 a**): **Über 5 kHz steht in der Saitenschleife ein Dämpfer aus den Größen des statistischen Teils** — der mittlere Wirkanteil der dichten Moden am Stegpunkt, Re Y = n(f) · φ_rms² / 4 (n Moden je Hz, φ_rms die Streuung am Stegpunkt, beides aus der Körperdatei; die App reicht sie mit dem Tonauftrag, GZ7 a). Gilt für alle fünf Instrumente. Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-15_S199_steg_formen_cembalo.txt`, `…_daempfer.txt`; Cembalo, jede fünfte Taste, größter Betrag in Lautheit / Pegel bei 1–2 s gegen alle 3460 Moden): Moden der Datei (389) 2,2 LU / 2,8 dB (an jeder Taste bis 3,4 LU); dazu die gezogenen bis 7,5 kHz (696) 2,1 / 1,7; bis 10 kHz (1097) 1,5 / 0,7; bis 15 kHz (2141) 0,9 / 0,9; Moden der Datei und der Dämpfer 0,45 LU / 1,1 dB. Die Abweichung sitzt ab etwa C5 in Teiltönen über 5 kHz, die ohne den Körper am Steg fast ungedämpft klingen. Verworfen: b (am Cembalo die gezogenen Moden bis 10 kHz), c (GZ5 a unverändert, Abweichung als bekannt), d (alle Moden). Kippt auf b, wenn sich der Dämpfer im Zeitbereich nicht passiv und einfach bauen lässt oder an einem der anderen Instrumente die Rechnung verschlechtert; auf c, wenn belegte Drahtverluste die Abweichung unter 1 LU drücken.

✅ **GZ7 a** (Patrik S199; **ersetzt in GZ4 a den Satz zum Werkzeug und in KQ27 a den Bau des Werkzeugs**): **Die App reicht dem Kern die Moden des Körpers mit dem Tonauftrag** — die Schicht nennt ihren Körper wie beim Flügel (`bodyOnLayer`), die App lädt ihn einmal und gibt je Note Frequenz, Verlustfaktor und Wert am Stegpunkt der gespielten und der mitschwingenden Saiten; kein Werkzeug, keine Kopie in der Tafel, der Kern bindet `InstrumentBody` weiter nicht ein; der Tonname trägt den Abdruck des Körpers. Grund: Rückwirkung und Abstrahlung kommen aus derselben geladenen Datei, es gibt keine zweite Fassung der Zahlen, die veralten kann (nach GZ5 a wären es in der Tafel rund 11 600 Zahlen an der Harfe, 23 700 am Cembalo). Verworfen: b (Werkzeug schreibt die Stegmoden in die Tafel), c (der Kern liest die Körperdatei selbst — ein Rechenkern lädt Dateien). Kippt auf b, wenn ein Kern-Instrument ohne Körperdatei spielbar bleiben soll oder der Tonauftrag die Daten nicht tragen kann, ohne die anderen Kerne zu berühren. Stimmer und Messfälle bekommen die Moden über denselben Auftrag.

✅ **GZ8 a** (Patrik S200; **ersetzt in GZ3 a die Rechenzeit-Grenze für das Mitschwingen**): **Die Harfe schwingt mit Oktaven, Quinten und Quarten der gespielten Saite mit (20 Saiten). Die Grenze 4,6 % gilt für eine Saite ohne Mitschwingen; mit Mitschwingen wird die Rechenzeit je Instrument am gebauten Kern gemessen und im Bericht geführt, ohne Grenze.** Laute, Oud und Gitarre nehmen die übrigen Saiten des Satzes, das Cembalo seine Register; der Kern rechnet in doppelter Genauigkeit. Grund: die Auswahl hält die beiden Klanggrenzen aus GZ3 a (größter Betrag gegen alle 46 über zehn Tasten: 0,43 LU, Nachklang 2,8 dB), und keine Auswahl, die den Nachklang trägt, hält 4,6 % (Probe S200, doppelte Genauigkeit, Durchgriff je Stegpunkt: 20 Saiten 20 %, 33 Saiten 33 %, 46 Saiten 47 % der Echtzeit; Laute 7,1 %, Oud 8,7 %, Cembalo mit drei Registern 6,0 %, Gitarre 3,6 % — ein Anhalt bei ungetauschter Kühlung). Eine Saite allein mit allen Moden der Körperdatei und dem Dämpfer hält die Grenze (Gitarre 0,8 %, Laute 1,3 %, Harfe 1,4 %, Oud 2,2 %, Cembalo 3,5 %) — der Kipppunkt in GZ5 a greift nicht. Verworfen: b (dazu Terzen und Sexten, 33 Saiten: 0,36 LU / 0,9 dB für das 1,6-Fache), c (alle 46 ohne Regel: mehr als das Doppelte für höchstens 0,43 LU und 2,8 dB, an C7 rund 40 dB unter dem Anschlag), d (die Grenze bleibt, Harfe, Laute und Oud ohne Mitschwingen: die Harfe verfehlt dann 3,9 LU und 15,4 dB). Gerechnet und verworfen: Oktaven allein (1,8 LU / 6,9 dB), die Auswahl nur im Umkreis von zwei Oktaven (1,2 LU / 7,1 dB), Kopplung nur bis 2 kHz (0,43 LU / 4,2 dB), Rückwirkung nur der gespielten Saite (14,3 LU / 18,4 dB). Kippt auf b, wenn die 2,8 dB an C7 am gebauten Kern über 3 dB liegen; steht unter Vorbehalt, bis die Rechenzeit am gebauten Kern gemessen ist. Nicht am Ton geprüft: der Durchgriff je Stegpunkt (die Kopplung zwischen den Punkten einen Takt später).

✅ **GZ9 a** (Patrik S200; **Haltepunkt aus GZ1-1 a**): **Der Haltepunkt ist bestanden; Bend, Slide und Legato bleiben in 34k.** Die ±10 Cent gelten für gehaltene Töne nach dem Stimmer und für das Ziel eines Bend oder Slide, nicht für den Durchgang durch eine Körpermode; die Tonhöhe wird aus den Teiltönen gemessen, nicht am Grundton allein. Dass das Modell den Grundton nahe A0 und T1 rund 1,7-mal so stark verstimmt wie die Iowa-Gitarre, wird in 34k-7 an der gemessenen Stegadmittanz von g34 geprüft. Grund: die Gegenprobe am starren Steg (gehalten ±0,1 Cent, am Ziel 0,1 Cent; Saite 1 mit Körper im Lauf höchstens 2,5 Cent) — was abweicht, ist die Kopplung von Saite und Körper (G2 auf Saite 6 gehalten −10 Cent, Slide auf Saite 4 durch 200 Hz im Durchgang 12–16 Cent, am Ziel 3,2 Cent), und die Iowa-Gitarre zeigt sie auch (Grundton gegen die Teiltöne 2–4: bis 12,7 Cent um 100 Hz, 10–17 Cent um 200 Hz; Modell 22,6 und 34,3 Cent). Verworfen: b (der Kipppunkt greift, Bend, Slide und Legato eigene Stufe — die Verstimmung betrifft gehaltene Töne genauso). Kippt, wenn die Prüfung in 34k-7 die Stegadmittanz von g34 bei 98 und 200 Hz bestätigt und die Verstimmung des Grundtons so nicht ausgeliefert werden soll — dann ist es eine Frage an den Körper der Gitarre.

GZ8 a und GZ9 a kamen auf ein einzelnes „a“ zu zwei Fragen; so gelesen.

✅ **GZ10 a** (Patrik S200): **Das Cembalo bekommt einen Tastenstoß: ein Kraftstoß senkrecht auf den Boden am Stegpunkt der Taste, Gauß mit 0,4 ms, 7 mN s bei ff, 10 dB weniger je Stufe (ff, mf, pp = Stufe 0, −9, −18 dB). Die Ablösekraft des Kiels beträgt 2 N bei ff und fällt bis pp um 1 dB.** Belegkraft: Stoßstärke angepasst an Penttinens Hörtest und die VCSL-Aufnahmen, Gesetz je Stufe nach Penttinen 2006, Ort und Form Annahme. Grund: Penttinens Spektren (Abb. 4 / 5) eichen den Stoß nicht (das Fenster fehlt; je nach Fenster 0–39 mN s an C3, 23–187 mN s an C6); mit der Saite bei 1 dB gibt 7 mN s pp → ff 2,3 / 1,8 / 1,7 / 1,3 / 1,1 LU an C2 … C6 gegen rund 1,3 / 2,4 / 2,2 / 1,4 / 1,3 dB im Hörtest (Abb. 6 a, grob gelesen — vor dem Bau am vergrößerten Bild nachlesen) und liegt in der Spanne der Aufnahmen (2,5–10 mN s; Band 30–300 Hz in den ersten 0,2 s). Verworfen: b (10 mN s: C2 um 2 dB überzeichnet), c (5 mN s: C3 / C4 0,9 dB zu wenig), d (kein Stoß: C3 / C4 1,3 dB unter dem Hörtest, das Merkmal lauter Töne fehlt). Kippt auf d, wenn der Stoß in der Hörprobe als Fremdkörper klingt; neu zu stellen, wenn eine Quelle den Weg von der Taste in den Boden belegt.

✅ **GZ11 a** (Patrik S200): **Der Lautenzug ist ein Dämpfer am Sattel: 40 N s/m im Abstand 0,5 mm, für alle Tasten gleich.** Belegkraft: angepasst an das englische Cembalo der VCSL-Sammlung (*Lute* gegen *Normal*, 27 Tasten). Grund: er trifft alle drei gemessenen Größen zugleich und ihren Gang über die Tasten — Lautheit im Median −1,8 LU (C2 −0,9 … C6 −3,4; Aufnahmen −1,8, Bass −0,4 … C6 −4,9), früher Abfall 2,2-fach (1,2–3,8; Aufnahmen 2,3, je Oktave 1,9–3,2), Grundton +0,0 … +4,2 Cent (Aufnahmen Median +1,6, C6 +5,2). Ein schwacher Dämpfer (R ≤ 3 Z0) nimmt die Höhen, nicht den Grundton, und trifft Lautheit und Abfall nie zugleich. Verworfen: b (80 N s/m bei 1 mm: −0,9 LU, bis +6,9 Cent), c (Güte durch acht wie die Vorlage: an der Vorlage 4,4 LU leiser, keine Verstimmung). Kippt, wenn der Dämpfer so dicht am Sattel im Zeitschritt nicht stabil zu bauen ist — dann ein gleichwertiger Abschluss mit denselben drei Zielgrößen.

Gebaut S228 (34k-7d-6): **der Kipppunkt tritt nicht ein.** Das Stück hinter dem Filz ist eine Feder K = T / a; die Reflexion im Takt ist ρ = F A z^m mit F = ((z₀ − R) s − K) / ((z₀ + R) s + K) bilinear, dem Vorziehen um 2 a f_s / c Takte als kürzerem Ring und einem Allpass 1. Ordnung — |ρ| ≤ 1 an jeder Taste 29–89, für R 0,1–1000 N s/m und a 0,1–2 mm. Am heutigen Bezug (ohne Tastenstoß, sieben Tasten): Lautheit Median −1,75 LU (C2 −0,83 … C6 −3,70), früher Abfall 2,2-fach, Grundton +0,0 … +3,9 Cent (f‴ +5,4) — die drei Zielgrößen halten; mit Tastenstoß −1,46 LU und 2,4-fach. Der Takt trifft den geschlossenen Sattel auf ≤ 0,02 LU; an der tiefsten Taste 29 nimmt er über 8 kHz 0,5 dB mehr ab (der geschlossene Sattel rechnet dort mit der Impedanz T k / ω der steifen Saite, der Takt mit √(T m)). Der Faktor des Notenendes allein (ZN1 a, ohne Feder) läge bei −2,4 LU, 4,1-fach und 0 Cent. ZN1 a bleibt, der Faktor ist ≤ 1. Probe `../modellierung/gezupfte-saite/proben/2026-11-30_S228_lautenzug_takt.txt`.

✅ **GZ12 a** (Patrik S200; **klärt den Satz „die Register stehen fest in der Tafel“**): **34k liefert das `harpsichord` mit einem 8′ je Taste. Zweites 8′ und 4′ kommen mit den Registern als Spur in 31g**; dafür festgehalten: Stegpunkte auf dem 4′-Steg im Körper (das Format um den Steg je Punkt erweitern), Ablösekraft und Zupfpunkt des 4′ an den Aufnahmen bestimmen. Grund: ein Register ist, was die Zielgrößen und alle Aufnahmen messen, und Register sind ein Spielmittel — fest eingebaut wäre das einzelne 8′ nicht mehr spielbar. Gerechnet (S200, Probe-Körper mit beiden Stegen): zweites 8′ ±0,1 LU gegen das erste, beide 8′ +3,9 LU, das 4′ mit 2 N rund 5–8 LU zu laut gegen die Aufnahmen, alle drei +6,9 LU und 9,3 % der Echtzeit. Verworfen: b (beide 8′ fest), c (alle drei fest mit Nachtrag zu 34k-5). Kippt auf c als schaltbares Feld in der Tafel, wenn 31g in absehbarer Zeit nicht gebaut wird.

GZ10 a, GZ11 a und GZ12 a auf „alle drei Fragen a“.

Gebaut und entschieden S228 (34k-7d-6; ✅ **GZ10-1 a, GZ10-2 a, GZ10-3 a**, Patrik): (1) Der Stoß bewegt den Steg, an dem die Saite hängt (F = Z A (2 v⁺ − u_frei − M f), der Boden trägt F + f); die Proben S200 / S220 zählten ihn nur zur Kraft dazu. Unterschied am Hörort ≤ 0,06 LU (geglättet ≤ 0,02), Teiltöne der Saite an C2 ≤ 0,5 dB, sonst ≤ 0,25 dB (`../modellierung/gezupfte-saite/proben/2026-11-30_S228_tastenstoss_kopplung.txt`). (2) „10 dB je Stufe“ (ff, mf, pp = 0, −9, −18) sind 10/9 dB je dB; die Probe S220 rechnete 1 dB je dB: gegen die Mediane 0,588 statt 0,585 dB rms, KQ75 a ist nicht berührt. (3) Ohne Körper im Auftrag (starrer Steg) kein Stoß: es gibt keinen Boden; der Bezug des Ausgangs und `werte/zupf_ic.txt` bleiben.

✅ **RG1 a** (Patrik S304; **führt GZ12 a für 31g aus**): **Jedes Register des Cembalos ist ein eigener Schalter über der Zeit: *8′ back*, *8′ front*, *4′*, dazu *Buff stop* (Lautenzug, wirkt auf *8′ back*). Ist kein Register an, bleibt die Note stumm.** Ohne Spur klingt *8′ back* allein wie bisher; abgeschaltete Register schwingen mit (GZ8 a). Grund: am Cembalo ist jedes Register ein eigener Zug, und Mischungen, die eine Liste nicht nennt, bleiben möglich. Verworfen: b (eine Spur *Registration* mit benannten Stufen). Kippt, wenn Registrierungen lieber als Ganzes gewechselt werden.

✅ **RG2 a** (Patrik S304; **bestätigt F-5 a**): **Unteres Manual: *8′ back* und *4′*; oberes Manual: *8′ front*. Ein Schalter *Coupler* nimmt das obere zum unteren dazu und ist von selbst an. Eine Note ohne Angabe spielt auf dem unteren Manual; das Rechtsklick-Menü bekommt *Manual*: *Lower*, *Upper*.** Es schwingen die Register mit, deren Springer die Taste hebt. Grund: Spieler wechseln das Manual Note für Note (Echo, kreuzende Hände); eine Spur über die Zeit kann das nicht. Verworfen: b (ein Manual, zwei Kanäle für zwei Manuale). Kippt, wenn keine Stücke für zwei Manuale geplant sind.

✅ **RG3 a** (Patrik S304; **schließt aus GZ12 a „Ablösekraft und Zupfpunkt des 4′“**): **Das 4′ zupft mit 6,4 dB weniger Kraft als das 8′ derselben Taste. Belegkraft: angepasst an den Schallpegel nach Fletcher & Beebe 2010** (4′ gegen 8′ −2 dB(A), 8′ + 4′ +2 dB(A); gerechnet −1,9 / +2,2). Der Zupfpunkt des 4′ folgt demselben Instrument (Abb. 8.4: Anteil des 4′ zum Anteil des 8′ derselben Taste, höchstens 0,5), der des zweiten 8′ liegt zwei Springerreihen (29 mm) weiter vom Sattel — Annahme, an keinem Instrument belegt. Verworfen: b (−4,9 dB nach Di Veroli 2012, an der Taste gewogen: −0,4 / +2,9 dB(A)). Kippt, wenn das 4′ im Hörvergleich zu schwach ist. Proben: `../modellierung/gezupfte-saite/proben/2026-12-22_S304_cembalo_register.txt`, `…_S304_cembalo_vierfuss_dba.txt`.

**Gebaut S304 (Kern und Körper, RG1 a bis RG3 a):** Körper `harpsichord` mit beiden Stegen (122 Stegpunkte, `.lvinstbodyplan` Fassung 12, `.lvinstbody` Fassung 9), im Kern `pluckedString` die Spuren `eightBack`, `eightFront`, `fourFoot`, `coupler`, `buffStop` und `ChainNote::manual`, Tafel des Umlauf-Filters für das 4′ (`fourFootFilterTable`, 61 Tasten, alle halten UL2 a). Am starren Steg steht das hintere 8′ und das 4′ auf 0,2 Cent, das vordere 8′ 2 Cent tiefer. Am Hörort trifft der Weg des Programms den Prüfstand an sechs Tasten im Mittel auf unter 0,7 LU, einzeln bis 1,4 LU (Taste 77, 8′ + 4′). Das Mitschwingen der stummen Saiten ändert das Cembalo ohne Spur um −0,05 bis −0,5 LU, an Taste 65 um −1,1 LU; Pegel −13,7 LUFS, Spanne 4,5 LU. Rechenzeit je Note mit allen Registern rund das 1,5- bis 2-Fache einer Saite; das Cembalo liegt wie bisher über 4,6 % der Echtzeit (GZ8 a).

✅ **SK-RG1 a** (Patrik S304; Skizze der Oberfläche gebilligt, gebaut in S304): **Die fünf Register stehen als Haken in der Zeile *Lanes*, hinter einem senkrechten Strich, in der Reihenfolge *8′ back*, *8′ front*, *4′*, *Coupler*, *Buff stop*.** Ihre Spuren zeigen *Off* und *On*, bis zum ersten Punkt die Vorgabe gestrichelt. Das Rechtsklick-Menü der Note hat *Manual* mit *Lower* und *Upper* für alle markierten Noten. Eine Note auf dem oberen Manual trägt ein „U“ und einen hellen Rand; eine Note, an der kein Register ihres Manuals an ist, steht gestrichelt. Eine Zeile unter dem Raster nennt die Note unter der Maus mit ihrem Manual und, wenn sie stumm bleibt, den Grund; sonst erklärt sie die Zeichen. Neue Noten liegen auf dem unteren Manual. Verworfen: b (eine eigene Zeile *Stops*). Kippt, wenn der Editor meist schmal benutzt wird.

**Beim Bau festgelegt** (Claude, S304): Das obere Manual ist ein Bit an der Note (`kUpperManual` = 1024 in `Articulation`, `.lvloop` Fassung 25), der Ton heißt damit `…:o`. Nur ein Instrument mit Koppel liest es (`hasManuals`); an jedem anderen bleibt es ohne Wirkung und unverändert in der Datei. Ob ein Register zupft, entscheidet `registerIsPlaying` nach derselben Regel wie der Kern. Der Kern liest die sieben Pedale nur noch mit Pedalmechanik: vorher bot die Zeile *Lanes* `pedalA` … `pedalG` auch an Cembalo, Gitarre, Laute und Oud an, ohne Wirkung. Das Beispiel `modelled_instruments/harpsichord` zeigt im Muster *Techniques* acht Registrierungen.

✅ **GZ13 a** (Patrik S200; **ergänzt GZ10 a**): **Die Ablösekraft des Kiels fällt über den Umfang um 2,8 dB je Oktave: 2 N an C4 bei ff, 4,9 N an F1, 1,0 N an f‴.** Belegkraft: angepasst an die Form der Lautheit von fünf Cembali der VCSL-Sammlung; der Maßstab (2 N an C4) ist Annahme. Grund: die gemessenen Cembali sind über den Umfang eben (je Oktave −1,0 … +0,9 LU), das Modell mit fester Kraft steigt um 15 LU; mit dem Gesetz Spanne 6,8 statt 18,7 LU, 10.–90. Perzentil 4,3 statt 13,0, Abstand zur Form der Aufnahmen 1,7 statt 4,5 LU (Aufnahmen: Spanne 6,1–13,6). Der Bauer schneidet die Kiele nach Gehör auf gleichmäßige Lautstärke: die Kraft je Taste ist am Instrument die Stellgröße. Eine Quelle für die Kraft je Taste gibt es nicht (Roy 2015, Chadefaux 2013 durchsucht; Chadefaux misst 0,8 N an G4). GZ10 a bleibt damit stimmig (Abstand zum Hörtest 1,4 statt 1,8). Verworfen: b (Parabel: 0,1 LU besser, ein Wert mehr), c (feste 2 N: 15 LU Gang bleiben). Nicht getrennt geprüft: ob der Gang am Hörort (ein Punkt 1 m über dem Boden) oder am Körper (Dämpfung für alle Frequenzen gleich) liegt — kippt, wenn sich das zeigt; 4,9 N im Bass liegen am oberen Rand dessen, was Perngs Modell nahelegt (1,6–2,8 N).

✅ **GZ14 a** (Patrik S200; **ersetzt in GZ2 a die Schwellen für Lautheit und Sprünge**): **Gemessen an jeder Taste, Sprünge als Paare bis 4 Halbtöne Abstand: Spanne ≤ 15 LU, an der Harfe ab D2 (darunter folgt sie dem Instrument); mittlerer Sprung ≤ 4 LU; größter Sprung ≤ 12 LU.** Die Schwellen stammen von den Aufnahmen aus S195 (mittlerer Sprung dort höchstens 3,9 LU, größter an den Cembali höchstens 11,3 LU; die Konzertharfe 17,7 LU über den vollen Umfang, 10,8 LU ab D2). Stand der Modelle (S200; Spanne / größter / mittlerer Sprung): Laute 13,9 / 11,8 / 2,4 und Cembalo mit GZ13 a 6,8 / 6,0 / 1,5 halten; Gitarre 13,8 / 13,8 / 2,0 verfehlt den größten Sprung (Tasten 78–83, Ursache offen); Oud 15,8 / 11,2 / 2,6 die Spanne (der einzelne Basschor); Harfe 23,3 / 13,5 / 3,0 Spanne und größten Sprung (Mode 208 Hz unter G3–A3; ohne die drei Tasten 17,0 / 10,4 / 2,8). Verworfen: b (ohne Schwelle für den größten Sprung — der Fehler der Harfe ginge durch), c (15 LU / 6 LU wie gesetzt — kein echtes Instrument hält die 6 LU). Kippt auf b, wenn die 13,8 LU der Gitarre eine Eigenschaft von g34 sind und kein Fehler.

GZ13 a und GZ14 a auf „alle a“.

✅ **KQ28 a** (Patrik S201; **ergänzt KQ23 a–KQ25 a im Weg des Fits**): **Die Form je Mode längs des Stegs der Gitarre wird an den sechs Stegkurven und den neun Schallkurven gemeinsam gestellt** (drei Schlagorte, drei Mikrofone; beide Kurvenarten mit gleichem Gewicht, abwechselnd Gewichte je Mikrofon und Form, acht Runden; Start ist der Fit an den Stegkurven allein). `make_guitar.py` Schritt 4, `FIT_VERSION` = `kFitVersion` = 3; Schritt 5 (Grenze 1 kHz, KQ24 a) und Schritt 6 bleiben. Anlass: die Körperdatei lag am Diskantende in 780–880 Hz 9–11 dB unter der Messung, weil die zwei Aufnehmer an den Enden der Stegeinlage die Form zwischen 500 und 1000 Hz nicht festlegen — fünf Moden (575,6 / 606,4 / 756,6 / 809,2 / 916,0 Hz) widersprachen den Mikrofonen; die Pole reichen. Zahlen vorher → nachher: größter Sprung der Lautheit über Paare bis 4 Halbtöne 14,3 → 11,9 LU (Schwelle 12 LU, GZ14 a; jetzt an den Tasten 68 / 71), Spanne 14,4 → 11,9 LU, mittlerer Sprung 2,0 → 1,6 LU; größter Fehler im Halbtonband −8,6 / −10,7 → −5,8 / −8,7 dB (`left` / `right`); Terzpegel 500–1000 Hz 2,14 / 2,10 → 1,67 / 1,69 dB, 1250–2500 Hz 1,45 / 1,87 → 1,87 / 2,26 dB; Stegkurven 1,01 / 1,77 / 2,45 / 2,31 → 1,34 / 2,20 / 2,77 / 2,71 dB; wirksame Masse an Saite 6 0,049 → 0,052 kg (Wright 0,062 kg). Verworfen: **b** (Schritt 4 wie bisher, der Sprung als bekannte Abweichung), **c** (Schallkurven mit dreifachem Gewicht: Stegkurven über 1 kHz 0,8–1,2 dB schlechter, der Sprung fällt nicht weiter), **d** (Gewicht 0,3: der Sprung bleibt bei 13,1 LU). Bericht [../modellierung/gezupfte-saite/2026-11-16_S201_gitarre_senke_780_880.md](../modellierung/gezupfte-saite/2026-11-16_S201_gitarre_senke_780_880.md). Offen daraus: der Sprung an den Tasten 68 / 71; über 1 kHz stimmen Form und Mikrofone bei einem Drittel bis der Hälfte der Moden nicht überein (dort trägt die Grenze nach KQ24 a).

✅ **KQ29 a** (Patrik S201; **ändert in KQ17 a–KQ21 a die Güte der Luft**): **Die Luft im Kasten der Harfe bekommt die Güte 5,5 statt 16** (`cavity.q` in `make_harp.py`), so gestellt, dass S(1,1)− / S(1,1)+ die Güte 13 bekommen — Bell 1988 misst am Kasten G in der Harfe ohne Saiten 11 und 16 (Abb. 7.8, 7.9); der Wert 16 stammte vom losen Kasten F (Tab. 6.1: 18, 14) und gab den Moden 192 / 208 Hz die Güte 27. Der Wert ist angepasst und steht auch für Verluste im Rahmen der Harfe. Körper neu gerechnet (96 s): nur die Verlustfaktoren ändern sich (129 / 192 / 208 Hz Q 25 / 27 / 27 → 13 / 13 / 13, S(1,2) 41 → 35, gemessen 39). Zahlen vorher → nachher: größter Sprung über Paare bis 4 Halbtöne 13,5 → 11,0 LU (Schwelle 12 LU), Spanne ab D2 23,3 → 19,6 LU (Schwelle 15 LU — **bleibt verfehlt**, sie hängt jetzt am Diskantende, Tasten 92–94), mittlerer Sprung 2,8 → 2,9 LU, Taste 55 gegen das Mittel von 52 und 59 +9,4 → +6,5 LU (Aufnahme KSHarp +4,5 LU). Die laute Stelle um 200 Hz bleibt und ist belegt (Le Carrou, Gautier & Foltête 2007 Abb. 7: Druck je Kraft im Fernfeld bei 204 Hz +16,6 dB gegen 240–250 Hz). Verworfen: **b** (Güte 16 lassen, die Tasten 55–57 als bekannte Abweichung). Bericht [../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md](../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md) §14. Offen daraus: das Diskantende; der Widerspruch zwischen Bells besaiteter Harfe (Abb. 7.22) und Le Carrous (Auftrag `2026-11-16_harfe_besaitet_admittanz` der Research-Werkbank).

✅ **KQ30 a** (Patrik S203; **ändert in GZ13 a den Maßstab und in GZ10 a die Stoßstärke**): **Die Ablösekraft des Kiels beträgt 1,07 N an C4 bei ff (2,6 N an F1, 0,54 N an f‴; die Form −2,8 dB je Oktave aus GZ13 a bleibt), der Tastenstoß 3,8 mN s bei ff (statt 7; die Spanne der Aufnahmen wird 1,3–5,4 statt 2,5–10 mN s).** Belegkraft: Quelle für den Maßstab — Chadefaux, Le Carrou, Le Conte & Castellengo 2013 (SMAC) Tab. 1/2 S. 158 am Seitenbild: G4, schneller Anschlag, Auslenkung beim Ablösen 0,90 ± 0,01 mm senkrecht und 0,28 ± 0,02 mm waagerecht, T 85,7 N, L 47,5 cm, K = T / (L β (1 − β)) mit β = 0,259 aus Taskin 1769 (in der Quelle nicht genannt) → 0,89 N, mit der Form von GZ13 a an C4 1,07 N; die Form bleibt angepasst. Grund: die 2 N stammten aus Perngs Modell (1,6–2,8 N) und lagen über der starren Klinge bei Giordano & Winans 1999 (Abb. 9, ≈ 1,6 N); gemessen sind 0,89 / 0,71 N an G4 (schnell / langsam) und an C4 0,57–0,66 N Gewicht an der Taste (Di Veroli 2012). Der Prüfstand ist in der Kraft linear (`2026-11-16_S200_cembalo_register.py` Z. 78, 99, 157–159, 179): mit dem Stoß im selben Verhältnis bleiben Lautheit über den Umfang, Anteil des Stoßes pp → ff und Band 30–300 Hz gegen die Aufnahmen Bit für Bit gleich — die Änderung macht die Zahlen belegt, nicht den Klang anders. Verworfen: b (0,66 N an C4 nach Di Veroli, Stoß 2,3 mN s: die Taste statisch über einen Hebel unbekannter Übersetzung gewogen, nicht die Kraft am Kiel), c (2 N lassen: eine Modellzahl über der Grenze der starren Klinge). Kippt, wenn β an Chadefaux' Instrument deutlich kleiner ist (β = 0,15 gäbe 1,6 N an C4). Nebenbefund: Chadefaux misst langsam gegen schnell +2,1 dB, GZ10 a setzt pp gegen ff 1 dB an — „langsam“ ist nicht sicher pp, GZ10 a bleibt. Für 34k-7: der Kern trägt heute 1,0 N bei ff an jeder Taste (`src/pluck/Defaults.cpp:76–77`); Belege der Nacharbeit in [../modellierung/gezupfte-saite/recherche/2026-11-17_S203_cembalo_nacharbeit_werkbank.md](../modellierung/gezupfte-saite/recherche/2026-11-17_S203_cembalo_nacharbeit_werkbank.md).

✅ **KQ31 a** (Patrik S203): **Die Admittanz der Harfe ohne Saiten über 200 Hz wird bis zur Ursache untersucht — ein eigener Schritt in 34k-6 vor 34k-7, mit Fable in eigener Sitzung (Merkmal 3); Ziel höchstens 3 dB Abstand je Terzband über 200–800 Hz gegen Bell 1988 (Ort 17 aus Abb. 7.6, Täler der Profile 7.8–7.17, Karte 7.3), danach der Körper neu und Spanne und Sprünge der Harfe neu gemessen.** Befund (S203, `../modellierung/gezupfte-saite/proben/2026-11-17_S203_harfe_ort17_ohne_saiten.py` und `…_harfe_nachgiebigkeit_oesen.py`): an Ort 17 ohne Saiten (Oesen der Saiten 20 / 21) Modell gegen Bell −1,5 dB (140–200 Hz), −6,3 dB (200–400 Hz), −10,0 dB (400–790 Hz), Steigung 200–790 Hz −6,3 gegen −2,2 dB/Oktave; die Spitzen der Moden trifft das Modell (S198). Nicht die Ursache: die abgeschnittene Modensumme (die Nachgiebigkeit Σ φ²/ω² konvergiert, Moden über 8 kHz 1–2 %). Gegen Abb. 7.22 (besaitet, Bezug 116 dB = 1 s/kg nach Bell S. 149 belegt) liegt das Modell an den Ösen im Median 23 dB darunter; das Besaiten hebt bei Bell die Täler über 380 Hz um rund 9,5 dB (Bericht 22), das Modell bildet das nicht ab — Frage nach diesem Schritt. Verworfen: b (Abweichung festhalten, nur an der Lautheit je Taste messen: glicht eine bekannte Ursache an der falschen Stelle aus). Kippt, wenn Bells Ort 17 nicht auf der Mittellinie liegt (Abb. 6.3 erneut lesen). Dazu ohne Entscheid: KQ29 a bleibt (Bells Helmholtz-Güte mit allen Öffnungen offen Q 6 bei 190 Hz am starren Kasten stützt 5,5); in Proben mit Saitenlast gilt der Querwiderstand cos² 30° = 0,75 (Le Carrou 2006 Gl. 6.12–6.15) statt 0,25 — an den Ösen ≤ 1,5 dB.

**Befund zu KQ31 a (S205, Bericht [../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md](../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md) §15, Proben `../modellierung/gezupfte-saite/proben/2026-11-18_S205_harfe_*`):** zwei Ursachen. **(1) Im Bauplan fehlt die Zugleiste in der Rechnung:** Deck- und Zugleiste liegen auf derselben Linie, `stiffnessAt` nimmt an einem Punkt nur eine Leiste (der Steg geht vor) — gerechnet ist Platte + 5 mm statt Platte + 5 + 20–25 mm Buche (Masse 1,764 statt 2,179 kg). Mit beiden Leisten: Lage S(1,2)–S(1,6) −6,4 / +4,0 / +0,3 / +1,6 / −1,5 % (mitgeliefert +10,4 / +9,7 / −0,3 / −3,3 / −9,6 %), Zahl und Lage aller Bäuche wie bei Bell (mitgeliefert im Bassdrittel je Mode ein Bauch zu viel); die Höhen am stärksten Bauch −4,2 / −8,5 / −9,4 / −6,8 / −8,1 dB (mitgeliefert +1,6 / −4,6 / −5,5 / −2,6 dB, mit einer um 0,4 kg zu leichten Mitte) — Ursache offen, Bells Pegel liegen rund 6 dB über einem Überschlag aus seinen eigenen Maßen. **(2) Bells Messung trägt einen federartigen Untergrund:** an den Orten 37–40 (Bodenblock) des losen Kastens steigt der Pegel mit 6 dB je Oktave, aus sechs Profilen folgt dieselbe Feder 2,6 · 10⁵ N/m (±0,3); mit ihr in Reihe liegt das Modell an Ort 17 über 200–790 Hz im Median +1,2 dB (ohne −17,2 dB), je Terzband −0,4 / −6,1 / −7,2 / +1,3 / +0,1 / +1,4 / +3,5 dB — es bleiben S(1,2) und die Lage eines Knotens von S(1,3) an Ort 17. Herkunft der Feder nicht belegt (Stift auf Holz: eigene Abschätzung 2–4 · 10⁵ N/m); für den Klang zählt sie nicht (Blindanteil). Prüfstand je Taste mit der Zugleiste: Spanne ab D2 21,7 LU, größter Sprung 14,6 LU (78 / 80; Schwelle 12), mittlerer 3,0 LU; Güte der Luft (KQ29 a) und Diskantkante (KQ21 a) sind am neuen Bauplan nicht nachgestellt. Der Körper im Repo ist unverändert. Entschieden mit KQ31-1 a und KQ31-2 a.

✅ **KQ31-1 a** (Patrik S205; **ändert das Format des Bauplans**): **Der Bauplan sagt, wie Leisten übereinander zählen — ein Feld mit den Werten „nur die erste“ (wie bisher: der Steg geht vor) und „Höhen addieren“, `.lvinstbodyplan` Fassung 8, immer geschrieben; die Harfe bekommt „addieren“, alle übrigen Körper bleiben bei „nur die erste“ und werden nur für den Abdruck neu gerechnet; `InstrumentBodyTool` meldet, wenn eine Leiste eine andere verdeckt.** Grund: der Bauplan bleibt die Zeichnung, der Kern behandelt die Überlagerung ausdrücklich. Für die Harfe liefern alle drei Wege dasselbe (zwei Probe-Baupläne auf 1 Hz und 0,3 dB gleich). Verworfen: b (der Kern addiert immer: am Steinway D lägen 157 von 988 cm² Stegfläche über Rippen, 278 cm³ kämen dazu; RT-0425 §2.1 nennt vier Zonen, gibt die Dicke nur für drei an, für den Steg 29–69 mm — die Wirkung auf den Flügel ist nicht gerechnet), c (nur der Bauplan der Harfe mit einer Deckleiste von 25 mm, die es nicht gibt; die Falle bliebe). Kippt zu b, wenn Chabassiers Netz an den Kreuzungen die Summe trägt. Bau: mit dem neuen Körper der Harfe (Güte der Luft und Diskantkante nachstellen, KQ34 a neu messen).

✅ **KQ31-2 a** (Patrik S205; **ersetzt das Ziel von KQ31 a und in KQ19 a die Schwelle der Höhe**): **Die Harfe wird ohne Saiten an den Moden S(1,2)–S(1,6) gemessen: Lage der Frequenz innerhalb 7 %, Zahl der Bäuche gleich, Lage jedes Bauchs innerhalb zwei Messorten, Höhe der übrigen Bäuche gegen den stärksten innerhalb 6 dB; die Höhe des stärksten Bauchs ist bekannte Abweichung mit Vermerk (heute −4 … −9 dB), bis eine Ursache gefunden ist; die Kurve an Ort 17 wird mit der Feder 2,6 · 10⁵ N/m in Reihe berichtet, ohne Schwelle. Das Terzband-Ziel entfällt.** Grund: an der Resonanz trägt die Feder nichts bei (bei 432 Hz 30 dB unter der Spitze) und Bells Bilder stimmen dort auf 1 dB überein; abseits weichen sie bis 7 dB voneinander ab, und an Ort 17 machen 7 cm in der Lage eines Knotens 20 dB. Verworfen: b (Terzband-Ziel mit der Feder: 250 Hz −6,1 dB, 315 Hz −7,2 dB; hängt an einer Feder ohne belegte Herkunft), c (Höhe des stärksten Bauchs bleibt Schwelle: Bells Pegel liegen rund 6 dB über einem Überschlag aus seinen eigenen Maßen). Kippt zu c, wenn eine zweite Messung einer Konzertharfe ohne Saiten Bells Höhen bestätigt; zu b, wenn die Feder aus Bells Messaufbau belegt wird.

**Gebaut (S206):** KQ31-1 a — `.lvinstbodyplan` Fassung 8 mit `barOverlap` (`first` / `add`), `InstrumentBody` 0.23.0, die Harfe mit `add`, alle sieben Körper mit Bauplan neu (die sechs übrigen gleich bis auf Abdruck und Rechenzeit); bei `add` gelten Werkstoff und Faserrichtung der ersten Leiste. Diskantkante (KQ21 a) nachgestellt: 3 · 10⁶ N/m² bleibt. Messung nach KQ31-2 a und Zahlen in [../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md](../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md) §16.

✅ **KQ29-1 a** (Patrik S206; **ersetzt den Wert von KQ29 a**): **Die Güte der Luft der Harfe ist 8,5 — der Wert mit der kleinsten gemeinsamen Abweichung von Bells zwei Güten im Logarithmus.** Mit der Zugleiste teilen sich die zwei Moden die Luft ungleich (134 Hz: 0,28; 198 Hz: 0,67), ein Wert trifft nicht beide (Bell 170 Hz Q 11, 216 Hz Q 16; Modell 18,2 / 11,5). Am Prüfstand je Taste ab D2: Spanne 21,9 LU, größter Sprung 14,5 LU (78 / 80), mittlerer 3,3 LU — der größte und der mittlere Sprung liegen über KQ34 a und sind offen. Verworfen: b (5,5 bleibt: hält den mittleren Sprung bei 3,0 LU, die Mode mit dem größten Luftanteil wäre doppelt so stark gedämpft wie gemessen — eine Dämpfung, die auf die Kennzahl hin gestellt ist, gliche einen offenen Fehler mit einem anderen aus), c (12,4: trifft 198 Hz genau, 134 Hz klingt doppelt so lang wie gemessen, alle drei Kennzahlen über der Schwelle). Kippt zu c, wenn die 134-Hz-Mode nicht Bells 170-Hz-Mode ist und nicht mitzählen soll.

✅ **KQ31-3 a** (Patrik S206): **Die Schwellen von KQ31-2 a bleiben; was am Körper darüber liegt, steht als bekannte Abweichung mit ihrem Wert im Test (rot, wenn sie wächst oder verschwindet), die Ursache als offener Punkt zusammen mit der Höhe der Spitzen.** Das sind zwei Lagen (S(1,2) Bauch 1 +2,1 Messorte, S(1,3) Bauch 2 +2,5) und sechs Höhen (S(1,5) Bäuche 4, 5: −9,1 / −11,2 dB; S(1,6) Bäuche 3–6: −6,5 / −8,2 / −15,4 / −16,5 dB). Bells schwache Bäuche liegen nur 6–9 dB über der Linie der Feder 2,6 · 10⁵ N/m; die Feder allein erklärt sie nicht (mit ihr verschwinden sie im Modell als Maxima). Verworfen: b (Höhe nur vergleichen, wo Bells Pegel 10 dB über der Federlinie liegt: nähme eine offene Abweichung aus dem Test, an einer Feder ohne belegte Herkunft), c (erst die Ursache suchen: der neue Körper liegt in jeder gemessenen Größe besser als der alte, die Suche hat keinen Weg). Kippt zu b, wenn die Feder aus Bells Messaufbau belegt wird.

**Gebaut (S206):** KQ35-1 a und KQ35-2 a — **`.lvinstbody` Fassung 5**: je Mode `bridgeAngle` (Winkel der Stegbewegung gegen die Senkrechte der Decke in Grad; `bridge` ist der Formwert längs dieser Richtung: senkrecht `bridge` · cos, parallel `bridge` · sin, 90 = nur parallel zur Decke), im statistischen Teil `bridgeAngle` (Betrag für die gezogenen Moden, Vorzeichen gezogen) und `parallelFactor` (je gezogener Mode eine zweite nur parallel zur Decke); alles immer geschrieben, ein Körper aus einem Bauplan schreibt 0, Fassung 4 liest sich mit 0. `InstrumentBody` 0.24.0 (`ModeInBody::bridgeAngleDegrees`, `verticalAt`, `parallelAt`; Antwort und Mobilität rechnen mit dem senkrechten Formwert, bei Winkel 0 Bit für Bit wie vorher; `drag` zieht das Vorzeichen nur mit einem Winkel). Die sieben Körper mit Bauplan mit `--rewrite` neu geschrieben: gleich bis auf `version`, `units` und die neuen Felder (alle 0). **Die Gitarre neu (`kFitVersion` 4):** 233 Moden bis 5 kHz — 75 gefittet, 42 gezogen bis zur Dichte nach Elie 2011, 116 nur parallel zur Decke; statistischer Teil 0,0215 / Hz, Winkel 12,76°, Anteil 0,397, 653 gezogene Moden. Gegen Elie 2012 an der Saite 1: Kreuzterm auf 0–5 dB, Yyy auf 1–5 dB (1–4 kHz −14,6 / −13,3 gegen −12,9 / −15,6 dB). Am Prüfstand je Taste (zwei Polarisationen, 30°): Spanne 12,7 LU, größter Sprung 12,7 LU (68 / 71), mittlerer 1,7 LU, Lautheit −2,04 LUFS, Abfall 14,4 / 13,1 dB/s — wie die Probe aus S205. **Abweichung von der Probe aus S205:** der Betrag der Abstrahlung der gezogenen Moden wird an überlappenden Terzbändern gestellt (4 kHz zählt für beide Auffüllbänder), ohne Überrelaxation und höchstens bis zum Betrag der kopierten Mode — das Stellen der Probe lag je Samen bis 8,6 dB über der Messung bei 4 kHz, so höchstens 1,3 dB (acht Samen); im Körper −5,3 / −13,2 / −3,6 dB, Terzpegel gegen g34 bei 2,5 / 3,15 / 4 kHz −0,1 / +0,6 / +0,6 dB (`left`). Der Prüfstand liest die Richtung aus der Körperdatei (`richtung_von`); die Annahme nach Scherrer gilt nur noch für Körper ohne Richtung. **Der größte Sprung 12,7 LU liegt über KQ34 a (12 LU) — offen.**

✅ **KQ32 a** (Patrik S203): **Die Teiltonmessung bestimmt zwei Stufen als Summe zweier abklingender Komponenten mit Boden, an die Energie angepasst; die zwei Geraden mit Knick sind nur der Startwert.** Ziel ±5 % auf beide Abklingzeiten auch bei flachem Knick (Fälle „flacher Knick“ in `test_PartialMeasurement.cpp`); danach Salamander neu messen (`salamander_*.txt`, Archiv `E:\samples`), Diff prüfen, den Flügel gegen die neuen Ziele vergleichen. Befund (S203, Bericht 16 der Research-Werkbank Fall D an unserem Code): bei einem Knick 20 dB unter der Spitze T60 früh 1,795 statt 1,5 s (+20 %) und 0,438 statt 0,4 s (+10 %, Harfe im Diskant), die späte Stufe auf 1 %; bei 30–35 dB unter 5 %. Verworfen: b (zwei Geraden mit Grenze: die frühe Rate wäre bei flachem Knick keine physikalische Größe), c (beide Verfahren: zwei Werte für dieselbe Größe). Kippt, wenn die Anpassung an Teiltönen mit Schwebung instabil wird — der Fall „zwei Stufen … Auslöschungen am Übergang“ muss grün bleiben.

✅ **KQ33 a** (Patrik S203; **ändert die Herkunft der Schwellen in GZ14 a**): **Die Schwellen für Spanne und Sprünge werden an reflexionsarmen Aufnahmen neu bestimmt — TU-Berlin-Datenbank (Weinzierl u. a., CC BY-NC-SA 4.0), Gitarre E2–B5 bei ff und Harfe C1–F4, je Ton die Leistungssumme der 32 Mikrofone; über F4 bleibt für die Harfe die heutige Schwelle mit Vermerk.** Vor dem Laden Größe und Dateien zur Freigabe. Grund: ein Mikrofon im Raum erzeugt allein über 72 Tasten einen mittleren Sprung von 2,4 LU und einen größten von 10,2 LU (95 %: 12,6; Bericht 16 § 3 C, Gl. 13) — die Schwellen 4 / 12 LU liegen fast ganz im Rauschen des Raums. Verworfen: b (Schwellen lassen), c (rechnerisch um den Raum verschärfen: angenommenes DRR, nicht unabhängige Größen abgezogen). Kippt, wenn die Datenbank Einzeltöne nicht trennbar liefert oder die Lizenz die Ablage verbietet.

✅ **KQ34 a** (Patrik S203; **ersetzt die Schwellen von GZ14 a**, nach KQ33 a): **Spanne ≤ 15 LU, an der Harfe ab D2 ≤ 22 LU; mittlerer Sprung ≤ 3 LU; größter Sprung ≤ 12 LU** (Sprünge weiter als Paare bis 4 Halbtöne an jeder Taste). Belegkraft: Messung an reflexionsarmen Aufnahmen — TU Berlin (Weinzierl u. a., DepositOnce 19858, CC BY-NC-SA 4.0; Ablage `E:\samples\FieldClass 2 - Gezupfte String\TU_Berlin_Weinzierl_DepositOnce19858\`), je Ton K-bewertete Leistung gemittelt über 32 Mikrofone, Momentary-Maximum wie im Prüfstand: Gitarre (Kohno 1985) ff 14,4 / 10,3 / 2,5 LU (Spanne / größter / mittlerer Sprung), Harfe ff ab D2 22,0 / 11,1 / 2,5 LU (MIDI 23–102; bei pp eine einzelne zu laut gespielte Note, 17,6 LU) — `../modellierung/gezupfte-saite/proben/2026-11-17_S203_kq33_tu_*`. Befund: ohne Raum liegt der größte Sprung am Instrument selbst bei 10–11 LU; Bericht 16 überschätzt den Anteil des Raums. Modelle (S201) gegen die neuen Grenzen: Gitarre 11,9 / 11,9 / 1,6, Laute 13,9 / 11,8 / 2,4, Cembalo 6,8 / 6,0 / 1,5, Harfe ab D2 19,6 / 11,0 / 2,9 halten; die Oud verfehlt die Spanne (15,8 LU, der einzelne Basschor). Verworfen: b (nur die Spanne der Harfe, mittlerer Sprung ≤ 4 LU), c (GZ14 a lassen). Kippt, wenn ein drittes Instrument ohne Raum einen mittleren Sprung über 3 LU zeigt (Kandidat Cembalo).

✅ **KQ36 a** (Patrik S207; **legt fest, woran KQ34 a am Modell gemessen wird**): **KQ34 a gilt für das Leistungsmittel über viele Hörorte in rund 2 m. Ein Körper aus einem Bauplan wird für diese Prüfung mit 16 Hörorten auf der vorderen Halbkugel in 2,06 m gerechnet (Prüfkörper, nicht der mitgelieferte). Ein gemessener Körper, der das nicht kann (Gitarre: zwei Mikrofone im Nahfeld), wird gegen die Verteilung der TU-Aufnahmen für dieselbe Zahl Mikrofone geprüft: größter Sprung ≤ 13,3 LU, mittlerer ≤ 3,0 LU (95. Perzentil der 496 Paare), mit Vermerk Nahfeld.** Befund (S207, Bericht [../modellierung/gezupfte-saite/2026-11-19_S207_spruenge_je_taste.md](../modellierung/gezupfte-saite/2026-11-19_S207_spruenge_je_taste.md), Proben `../modellierung/gezupfte-saite/proben/2026-11-19_S207_*`): die Sprünge über KQ34 a sitzen in |p/F| des Körpers am Grundton an ein bis zwei Hörorten, nicht in Saite, Steg oder Fit — Gitarre 68 / 71: −3,9 / −0,2 dB bei 415 Hz gegen +11,0 / +10,0 dB bei 494 Hz, an g34 an denselben zwei Mikrofonen gemessen (+10,8 dB, Modell +11,3 dB; am dritten Mikrofon `east` −9,2 dB); Harfe 78 / 80: −39 gegen −16 dB am einen Ort `front`. An einem einzelnen Mikrofon liegt die echte Harfe (TU, ff ab D2) bei 13,9 LU größtem Sprung (5.–95. Perzentil 11,6–16,3) und 3,1 LU mittlerem, die Gitarre bei 11,1 (10,1–14,9) und 2,8; Paare 11,9 (10,5–14,0) / 2,8 und 10,5 (9,7–13,3) / 2,7. Gemessen nach KQ36 a: **Harfe 20,0 / 12,8 / 3,0 LU** (Spanne / größter / mittlerer Sprung) — **der größte Sprung 0,8 LU über der Schwelle, am Paar 43 / 47 (Übergang Metall- zu Darmsaiten; die echte Harfe 11,1 LU an 45 / 48), offen**; das Paar 78 / 80 liegt bei 6,9 LU. Gitarre 12,7 / 12,7 / 1,7 LU — hält. Das Harfenmodell liegt bei jeder Zahl von Orten rund 2 LU über der echten Harfe; die Tasten 58, 64, 80 treffen eine Körpermode auf wenige Hertz und werden mit doppeltem Verlustfaktor 2,8 / 4,7 / 5,1 LU leiser (der Körper ist ohne Saitenlast gerechnet). Verworfen: b (am Modell je Zahl der Hörorte das 95. Perzentil der TU-Aufnahmen, gemessen am mitgelieferten Hörort — Harfe 14,5 / 3,3 hielte; der Ort `front` liegt aber günstig: 14,5 gegen 16,2 LU im Median der 16 Orte, die 2 LU Überschuss gälten als bestanden), c (KQ34 a lassen, die Sprünge als bekannte Abweichung). Kippt zu b, wenn die Schwelle als Aussage über den Klang am mitgelieferten Hörort verstanden wird; kippt auch, wenn die vordere Halbkugel die TU-Anordnung zu schlecht trifft (Abstrahlung nach hinten — nicht geprüft). **Laute, Oud, Cembalo nach KQ36 a (S207, Bericht §7):** Laute 12,9 / 8,4 / 2,4 LU — hält; Cembalo mit GZ13 a 5,8 / 3,0 / 0,6 LU — hält; **Oud 18,8 / 14,7 / 1,8 LU — Spanne und größter Sprung (40 / 44) verfehlt, offen**: in 2 m fällt der einzelne Basschor stärker ab als am bisherigen Ort in 0,5 m (dort 15,8 / 11,2 / 2,7); Laute und Oud strahlen in 2 m fast ungerichtet (Streuung über die Orte 0,4 dB). Die Moden der Prüfkörper sind die der mitgelieferten Körper; die gezogenen Moden über 5 kHz sind mit 17 Hörorten eine andere Ziehung (Laute Chor 8 bis 2,1 LU).

✅ **KQ37 a** (Patrik S207): **Die Oud bleibt nach KQ36 a bekannte Abweichung mit Ursache (18,8 / 14,7 / 1,8 LU; ohne den einzelnen Basschor, ab Taste 41, 11,4 / 10,3 / 1,6 LU), bis die Messgrundlage da ist: Auftrag `2026-11-19_35_oud_basschor_einzeltoene` an die Research-Werkbank (Pegel einzelner Töne je Chor, Abstrahlung oder Stegadmittanz einer arabischen Oud mit Zuordnung der Moden, Zupf des Basschors, Zug je Saite); mit dem Bericht wird entschieden, ob Modell, Zupf oder Schwelle geändert wird.** Befund (Bericht S207 §8): der Basschor liegt 12,9 LU unter dem Median der übrigen — eine Saite statt zwei (4–5 dB weniger Kraft bei gleicher Auslenkung), und sein zweiter und dritter Teilton liegen im Tal der Abstrahlung zwischen der Luftmode 99,9 Hz und den Moden 208 / 269 Hz (|p/F| in 2 m −19 … −10 dB gegen +3 … +8 dB). **Das Tal ist gemessen** (Değirmenli 2017 Abb. 7, sieben türkische Ouds, Schalldruck je Kraft in 1 m, in S207 am Seitenbild abgelesen: Tal 26 dB unter der Hauptspitze, Modell 33 dB; Luftmode −13 gegen −16 dB). **Verdacht am Bauplan:** die Hauptspitze der Abstrahlung liegt im Modell beim 2,7-Fachen der Luftmode (257 Hz), gemessen beim 1,7-Fachen (205 Hz); Abdallah 2026 Abb. 6 hat die stärkste Spitze bei 204 Hz und Tab. 3 die erste Mode der Decke bei 142 Hz, im Modell ist die Mode 207,8 Hz am Steg die schwächste unter 420 Hz und die Mode 168,6 Hz bewegt den Steg stark und strahlt kaum — der Bauplan wurde in S196 nur an der Lage der Spitzen ausgerichtet, Höhen und Formen sind nicht verglichen; offen. Verworfen: b (Zupf mit gleicher Kraft je Chor: 14,1 / 13,1 / 1,9 LU, der größte Sprung wandert nach 52 / 56 und verfehlt; träfe auch die Laute), c (Kennzahl ab Chor 2 wie „Harfe ab D2“: hielte, ohne Beleg an einer echten Oud). Kippt zu c, wenn der Bericht zeigt, dass der tiefe Chor echter Ouds um 10 LU oder mehr abfällt und der Bauplan in Höhe und Form hält.

✅ **KQ48 a** (Patrik S209; **nach dem Wortlaut von KQ40 a**): **Die Abstrahlung an den Saiten 33–22 gegen Bell 1988 Abb. 7.23 bleibt bekannte Abweichung mit Wert — die gebaute Fassung trägt ihre zwölf Werte im Bericht und die Zahl der gehaltenen Saiten im Test (rot, wenn sie fällt).** Befund: in rund 60 Fassungen halten höchstens 6 von 12 (heute 4), der Überschuss bei 155 / 165 Hz und um 233 Hz bleibt 10–15 dB; Bells Wert verlangt die beiden Moden mit Luft dicht beieinander (besaitet 187 / 207 Hz), im Modell liegen sie 50–60 Hz auseinander, und Bells Paare (ohne Saiten 170 / 216, besaitet 187 / 207) passen untereinander nicht zu einer festen Kopplung von Platte und Luft. Verworfen: b (das Ziel in drei Bändern fassen — formt das Ziel um, ohne dass der Körper besser wird). Kippt, wenn die Feinsuche nach KQ47 a eine Fassung findet, die in Bändern klar besser ist als eine andere mit gleichen Lagen.

✅ **KQ47 a** (Patrik S209): **Der Bauplan der Harfe wird der Kandidat aus S209, nach neuer Eichung fein gesucht — Boden 12 → 2 mm (Bell & Firth; Abb. 2.4 a nennt 10 → 3 mm), Bassende eingespannt (die Schraube durch Deck- und Zugleiste in den Bodenblock), Mündungskorrektur um 2,0. Zuerst die Eichung des Holzes am freien Boden mit der neuen Dicke nachrechnen (Tab. 3.1 / 3.2, elf Moden auf 3 %); dann fein suchen über Dicke am Bass, Mündung, Feder der Diskantkante und Güte der Luft gegen die sieben Lagen, am Netz des Körpers gegengeprüft; danach Körper, KQ31-2 a und die Lautheit mit Mitschwingen nach KQ39 a.** Kandidat (bis 1,2 kHz, Hohlraum 27 l): S(1,1)− / S(1,1)+ 164 / 222 Hz (−4 / +3 % gegen 170 / 216; heute 134 / 198), S(1,2)–S(1,6) +1,7 / +5,9 / +0,3 / +3,2 / +0,7 %; KQ31-2 a: vier bekannte Abweichungen statt acht (die zwei Lagen der Bäuche fallen weg); Lautheit je Taste (16 Hörorte, ohne Mitschwingen) 16,8 / 13,0 / 2,7 LU gegen 20,0 / 12,8 / 3,0 heute. Befund: die Platte allein liegt ohne Luft bei 146 Hz — sie ist im Bassteil zu weich, am Diskant stimmt sie; Luftraum, Drehfeder am ganzen Seitenrand und das eingespannte Bassende heben je für sich S(1,1)− nicht weit genug oder alle Moden gleich. Verworfen: b (Drehfeder 10⁴ N an den unteren 60 cm der Seiten: Lagen ähnlich, kein Beleg, Abstrahlung 2 / 12), c (Bauplan bleibt). Kippt, wenn die Eichung mit 12 → 2 mm die elf Moden des freien Bodens nicht auf 3 % hält und sich mit anderem Holz nicht herstellen lässt.

✅ **KQ50 a** (Patrik S210; **hebt KQ47 a auf**): **Der Boden der Harfe bleibt 10 → 3 mm nach Bell 1988 Abb. 2.4 a mit dem Holz aus S197. Die Steife im Bass kommt aus einer Drehfeder an den Bassseiten als Randabschnitt (angepasst, ohne Quelle, wie die Diskantkante nach KQ21 a). Die Feinsuche läuft über Länge und Wert der Feder, Mündung, Bassende und den Faktor der Saiten.** Befund (Harfenbericht §19): die Eichung am freien Boden mit 12 → 2 mm verlangt E quer 4,77 statt 7,3 GPa (längs 0,768, G 0,387 GPa, 456,7 kg/m³ aus der Masse 1,375 kg; elf Moden innerhalb 1,8 %) — der freie Boden unterscheidet die Dicken nicht (10 → 3 mm neu angepasst 0,94 %, 12 → 2 mm 0,83 % im quadratischen Mittel). Der Kandidat aus S209 rechnete 12 → 2 mm mit dem Holz für 10 → 3 mm; geeicht liegt er bei 145 / 214 Hz gegen 170 / 216 Hz (S209: 164 / 222). Im Raster nach der Eichung (32 Fassungen) kommt ohne Drehfeder an den Bassseiten keine über 154 Hz. Die Lage der Bäuche (KQ31-2 a) trennt die Dicken: mit 12 → 2 mm sitzen die Bäuche von S(1,2)–S(1,4) 1–3,5 Messorte zu weit am Diskant, mit 10 → 3 mm alle innerhalb von 2 Orten. Verworfen: b (12 → 2 mm geeicht mit Feder, Lage der Bäuche als bekannte Abweichung), c (KQ47 a wörtlich, S(1,1)− −15 % als bekannte Abweichung). Kippt, wenn Bell & Firth die 12 → 2 mm als an diesen Böden gemessen ausweisen oder die Feinsuche S(1,3) nicht unter 7 % bringt. Annahme der Eichung: die (2,n)-Moden aus Tab. 3.2 der Reihe nach zugeordnet (§19.1).

✅ **KQ51 a** (Patrik S211): **Die Harfe trägt eine Drehfeder von 7 000 N an beiden Seiten vom Bassende bis y = 0,6 m, die Mündung ist 2,3 (Fassung F4 der Feinsuche). Der größte Sprung der Lautheit je Taste (mit dem Faktor der Saiten nach KQ52 a 12,8 LU gegen 12) wird im Test als bekannte Abweichung mit Wert festgehalten.** Grund: nur die Fassungen mit 7 000 N treffen die Lage aller Bäuche (F2 / F3 verfehlen S(1,3)); der größte Sprung schwankt zwischen Nachbarn des Rasters um 3 LU und trennt nicht; gegen F1 liegt F4 an zweiter Mode mit Luft (+1,3 gegen +2,8 %), Güte, Sprung und Abstrahlung ohne Saiten näher. Verworfen: b F3, c F2, d F1 (Harfenbericht §20.2, §20.4, §20.5). Kippt auf b, wenn die Grenze 12 LU ohne bekannte Abweichung gelten soll, oder neu vorlegen, wenn der Sprung von F4 mit dem Faktor der Saiten nach KQ52 deutlich über 12 LU liegt. Der Kipppunkt ist geprüft (S211): mit 0,3 / 0,4 liegt der Sprung bei 12,8 LU, 0,8 LU über der Grenze und unter der Schwankung zwischen Nachbarn — F4 bleibt. **Nachtrag S211: die Werte stammen aus der Rechnung im Modenraum (KQ54 a, Befund); am gebauten Körper liegt der Sprung bei 15,7 LU (Spanne 18,1, Mittel 2,3) — der Kipppunkt greift, KQ51 ist neu vorzulegen (Harfenbericht §20.7).**

✅ **KQ52 a** (Patrik S211): **Die Saiten der Harfe wirken als Federn mit k = 0,3 · E·A/L an den Ösen (`pointSprings`), je mit ihrem Verlustfaktor nach KQ49 a. Der größte Sprung der Lautheit je Taste (12,8 LU) wird bekannte Abweichung mit Wert.** Grund: Bell 1988 misst beim Besaiten fünf Verschiebungen (S(1,1)− +10, S(1,2) +3, S(1,3) +5,7, S(1,4) −0,5, S(1,5) +1,8 %); an F4 gibt 0,3 +5,3 / +6,5 / +3,6 / +2,1 / +1,2 %, die kleinste Summe der Quadrate über fünf wie über drei Moden (46 / 39 gegen 56 / 51 bei 0,2 und 57 / 46 bei 0,4). Lautheit mit Mitschwingen 19,2 / 12,8 / 2,5 LU (0,2: 18,4 / 12,2 / 2,5; 0,4: 19,6 / 12,8 / 2,5) — der Unterschied im Sprung liegt unter den 3 LU, um die er zwischen Nachbarn schwankt. Verworfen: b 0,2 (kleinster Sprung, S(1,1)− am weitesten von Bell), c 0,4 (tiefste Mode am besaiteten Wert 187 Hz am nächsten, S(1,2) fast dreimal so weit wie bei Bell). Kippt, wenn die E-Module der Saiten gemessen vorliegen (dann c aus ihnen), oder wenn die Lage von S(1,1)− besaitet innerhalb 7 % von 187 Hz harte Zielgröße wird (dann 0,4). Harfenbericht §20.6.

✅ **KQ53 a** (Patrik S211): **Die Körperdatei trägt je Mode `springShare` (immer geschrieben, Fassung 5 liest sich als 0). `.lvinstbody` Fassung 6, alle sieben Körper mit `--rewrite` neu geschrieben, die Harfe neu gerechnet. Der Wächter rechnet die Dämpfung mit dem Anteil der Federn nach, genau wie für alle anderen Körper.** Befund: mit der Harfe als erstem Körper mit Federn meldete der Wächter alle 129 Moden als falsch — η = (1 − Anteil der Federn) · η der Platte, und der Anteil (an den tiefen Moden 0,19 / 0,19 / 0,13) stand nicht in der Datei. Verworfen: b (der Wächter prüft mit Federn nur, dass der zurückgerechnete Anteil zwischen 0 und 1 liegt). **Gebaut S211:** `kBodyVersion` 6, `InstrumentBody` 0.26.0; der Wächter rechnet genau, wenn alle Federn denselben Verlustfaktor tragen, sonst zwischen dem kleinsten und dem größten; die Gitarre schreibt `make_guitar.py` (Fassung 6 im Schreiber, die Datei um die zwei Felder ergänzt, nicht neu gefittet).

✅ **KQ54 a** (Patrik S211): **Der Fall der Harfe rechnet die Abstrahlung an den Saiten 33–22 an der besaiteten Platte mit den 16 Hörorten von KQ36 a selbst (Hörorte nur im Test) und hält 6 von 12 fest, rot, wenn es weniger werden. Der größte Sprung der Lautheit steht wie bei der Oud im Bericht, mit Wert und Verweis im Test.** Grund: die Hörorte im Bauplan änderten den Klang (das Programm nimmt für rechts `right`, ohne ihn den zweiten Hörort, `Soundboard.cpp`); die Lautheit je Taste ist eine Messung von rund 65 min und passt in keinen Unit-Test. Verworfen: b (beide nur im Bericht). **Gebaut S211:** der Fall rechnet die Platte ohne und mit Federn bis 1,5 kHz am Netz für 5 kHz (rund 28 s; bis 1,5 und bis 5 kHz auf 0,1 dB gleich). Befund beim Bau: die volle Rechnung mit Federn in der Platte gibt an den Basssaiten bis 5 dB andere Abstrahlung als die Suche, die die Saiten im Modenraum ansetzte — Luftanteil und Güte der beiden Moden mit Luft 0,65 / 0,34 und 11,9 / 19,0 gegen 0,50 / 0,45 und 15,1 / 16,7 (der Modenraum führt Luftanteil und Dämpfung nur auf der Diagonale; mit 409 statt 129 Moden gleich). Die Lautheit je Taste aus §20.4 / §20.6 des Harfenberichts ist am Modenraum gemessen; am gebauten Körper steht sie aus (Harfenbericht §20.7).

✅ **KQ55 a** (Patrik S212): **F1–F3 werden an der vollen Rechnung gemessen (Saiten 0,3 in der Platte, 16 Hörorte), danach F3 mit je einem Hebel an den Tasten 50–62: Faktor der Saiten 0,2 / 0,4, Güte der Luft 5,5 / 12, Mündung 1,8 / 2,2. Bringt kein Hebel das Paar 54–58 unter 12 LU, ist es ein Fable-Fall.** Befund (Harfenbericht §20.8): an der vollen Rechnung 13,2–15,7 LU in allen vier Fassungen, immer 54 → 58; S(1,3) überall 9,8–10,3 % zu hoch (im Modenraum ≤ 7 %). Kein Hebel unter 12 LU (am nächsten Faktor 0,2 mit 12,02 LU), jeder verschiebt den Sprung um höchstens 1,2 LU.

✅ **KQ56 a** (Patrik S212): **Der Bauplan der Harfe wird in einer eigenen Sitzung mit Fable neu gedacht, die Suche läuft an der vollen Rechnung (Federn in der Platte), nicht im Modenraum. Ziele zusätzlich zu KQ31-2 a, KQ40 a und GZ14 a: die zweite Mode mit Luft der besaiteten Harfe bei 216 Hz, S(1,3) auf 7 %, das Paar 54–58 unter 12 LU. Der gebaute Körper F4 (KQ51 a, KQ52 a) bleibt bis dahin.** Grund: die Hebel an F1–F4 kratzen nur an der Schwelle, die zweite Mode mit Luft (+4 bis +9 % gegen Bell) und S(1,3) (+9 bis +11 %) bleiben in jeder Variante — der Fehler liegt in der Struktur des Bauplans. Verworfen: Faktor 0,2 an F3 voll rechnen (12,02 LU auf der Grenze, gegen Bells Verschiebung beim Besaiten, KQ52 a; S(1,3) bliebe +8,7 %). Kippt, wenn S(1,3) und die Verschiebung beim Besaiten als bekannte Abweichungen genommen werden. **S213 (KQ57 a): die Ziele lauten gegen Bell besaitet — zweite Mode mit Luft 207 Hz, S(1,3) gegen 334 Hz; die Ursache liegt nicht im Bauplan, sondern im Modell von Luft und Kasten (KQ58 a).**

✅ **KQ57 a** (Patrik S213): **Die Lagen des gebauten Körpers der Harfe gelten gegen Bells besaitete Harfe (Kasten G in der Harfe, besaitet: 187 / 207 / 257 / 334 / 430 / 555 / 697 Hz für S(1,1)− bis S(1,6), je 7 %). Die Werte ohne Saiten (170 / 216 / 249 / 316 / 432 / 545 / 709 Hz) bleiben im Test als Bericht an der Platte ohne Federn, ohne Schwelle am Paar mit Luft. KQ56 a lautet damit: zweite Mode mit Luft bei 207 Hz, S(1,3) gegen 334 Hz.** Grund: der Körper ist nach KQ46 a die besaitete Harfe; `harfe_suche.py` und KQ56 a verglichen besaitete Körper mit den Werten ohne Saiten. Heute (F4): −7,4 / +10,5 / 0,0 / +4,4 / +4,9 / +3,4 / +2,6 % — nur das Paar mit Luft verfehlt. Verworfen: b (beide Zustände als Ziel) — eine Kopplung an die Luft trägt nicht beide: mit Faktor 1 hält der Zustand ohne Saiten (−3,3 / +1,3 %), mit 0,35 der besaitete (+1,3 / +1,7 %). Kippt, wenn sich Bells 187 / 207 Hz als andere Moden herausstellen (für 187 Hz nennt er keine Güte); dagegen steht Le Carrou 2007 mit 153,5 / 172 Hz. Harfenbericht §21.1, §21.2.

✅ **KQ58 a** (Patrik S213): **Erst die Ursache an den Quellen, dann das Modell. Das Modell koppelt den Boden drei- bis viermal zu stark an die Luft (Versteifung durch die eingeschlossene Luft 49 Hz gegen 12–15 Hz an zwei besaiteten Harfen), und die obere Mode des Paars strahlt 10–15 dB zu stark. Gelesen werden am Seitenbild Bell Kap. 5 und 7 (Bewegung der Schale, Profile und Höhen von S(1,1)± ohne und mit Saiten) und Le Carrou 2006 Kap. 3–4 (Formen von T1 / A0 samt Schale, Schnelle in den Öffnungen); drei Kandidaten je mit einer Probe gegen alle Zielgrößen: mitbewegte Schale, die Luft des 1,3 m langen Kastens als Rohr mit Öffnungen längs, Dämpfung durch die Saiten. Danach eine Vorlage, welches Bauteil in `InstrumentBody` kommt. F4 bleibt gebaut.** Grund: ein Kopplungsfaktor ohne Ursache (Probe, Faktor 0,35) bringt alle sieben Lagen auf 5 %, verschlechtert aber die Abstrahlung (3 / 12 statt 6 / 12) und den größten Sprung (19,0 statt 15,7 LU, 52 → 56). Verworfen: b (Kopplungsfaktor am Hohlraum, Bauplan-Fassung 10), c (F4 mit 15,7 LU als bekannter Abweichung, weiter mit 34k-7 — der Sprung liegt im Modell an der falschen Stelle, 54 → 58 statt 52 → 54 wie in Bell Abb. 7.23). Verworfen in der Sitzung: der Boden als flache Schale unter dem Saitenzug (das Volumen der ersten Mode bleibt 0,148 → 0,147 m³/√kg). Kippt zu c, wenn die Quellen keine der drei Ursachen unterscheidbar machen. Harfenbericht §21.2–§21.5.

✅ **KQ59 a** (Patrik S214): **Die Luft der Harfe wird als Rohr gerechnet: `InstrumentBody` bekommt eine zweite Art des Hohlraums mit dem Druck längs des Kastens (Längsmoden des beidseitig geschlossenen Rohrs mit dem Querschnitt längs, je Öffnung ein Luftpfropfen an seinem Ort, getrieben vom Volumen der Plattenmoden je Länge; Bauplan-Fassung 10). Ein Wächter prüft das Rohr allein gegen Bell Kap. 4 (nur Öffnung 6 offen: A2–A5 283 / 414 / 545 / 680 Hz; alle offen: Helmholtz 190 ± 1,5 Hz). Die Harfe wird damit neu gerechnet; die Form der ersten Mode geht danach als eigene Suche an den Bauplan.** Grund: die erste Längsmode der eingeschlossenen Luft liegt bei 150 Hz unter dem Paar mit Luft, ein Druck für 1,3 m Kasten überschätzt die Kopplung (Versteifung der ersten Bodenmode 55 Hz statt 36,5 Hz; gemessen 12–25 Hz an drei Kästen und einer zweiten Harfe). Probe `proben/2026-11-23_S214_harfe_rohr.py` an F4, Mündungskorrektur 1,85: Rohr allein 283 / 406 / 532 / 659 Hz und 189,4 Hz; Paar 172,5 / 215,4 Hz (−7,7 / +4,0 % gegen 187 / 207), S(1,2)–S(1,6) −4,1 / −2,2 / 0,0 / +9,2 / +5,3 %, eine Mode bei 312 Hz (Bell S(1,2)′ 284 Hz), Abstrahlung 33–22 6 / 12 mit größter Abweichung 11,2 dB (gebaut 20,3), größter Sprung an den Tasten 50–62 mit Mitschwingen 10,9 LU (gebaut 15,7), Öffnungen zu: untere Mode weg, obere 215 → 207 Hz (Bell S. 106). Verworfen: b (erst die Form der ersten Mode am Bauplan, Rohr nur als Probe — die Suche liefe wieder im Modenraum und mit dem falschen Luftmodell), c (F4 mit bekannter Abweichung). In der Sitzung verworfen: die Saiten als Dämpfer als Ursache der Lage (Zuwachs des Verlustfaktors 0,007–0,015, wie Bells Güten beim Besaiten; gehört zum Messzustand), die Schale als nachgiebige Wand (Bells Helmholtz-Mode am freien Kasten 187 Hz, im Sand 190 Hz). Kippt zu b, wenn das Rohr im Werkzeug die 10,9 LU der Probe nicht bestätigt — dann zuerst die Probe prüfen. Harfenbericht §22.

✅ **KQ60 a** (Patrik S214; ändert KQ29-1 a, KQ40 a, KQ51 a in den Zielen der Luft): **(1) Die Luft der Harfe wird auf Bells Helmholtz-Mode 190 ± 1,5 Hz gestellt (starre Wände, alle Öffnungen offen); dazu gilt ohne Saiten: die Bodenmode bei verschlossenen Öffnungen und die Helmholtz-Mode liegen auf 3 % beieinander (Bell S. 115: 191 / 187–190 Hz an Kasten A, 196 / 194 Hz an Kasten F). Das Paar 170 / 216 Hz von Kasten G in der Harfe ohne Saiten bleibt Bericht. (2) Die Abstrahlung an den Saiten 33–22 (KQ40 a) wird auf den Ausgleich über alle zwölf Saiten bezogen (Median der Abweichungen) statt auf Saite 26 und mit den Saiten als Dämpfer gerechnet (Wellenwiderstand √(T m′) je Saite quer zur Saite, Anteil cos² 35°; Bell S. 147, 163: Saiten mit Kunststoffband stark gedämpft). (3) Das Profil von S(1,1)− wird Zielgröße: Bauch bei y = 0,45 m auf zwei Messorte, Knoten bei Ort 14–16 (Bell Abb. 7.8).** Grund: ein Ziel trägt den Zustand, an dem die Quelle gemessen hat — 216 Hz ist ein schwacher Gipfel (16 dB unter S(1,2), Einbruch im Profil, Abb. 7.9), vier andere Bestimmungen geben 12–25 Hz Versteifung; Saite 26 sitzt auf der oberen Mode des Paars, mit ihr als Bezug fällt die Zielgröße umso schlechter aus, je richtiger das Paar liegt; das Modell hat für S(1,1)− einen Bauch von 0,74 m um y = 0,55 m ohne Knoten, Bell 0,40 m um 0,45 m. Mit dem neuen Bezug (ohne Dämpfer): gebaut 4 / 12, größte 17,5 dB; Rohr 6 / 12, größte 11 dB. Verworfen: b (nur 1 und 2, die Form bleibt Bericht), c (Zielgrößen unverändert). Kippt in (3), wenn die Rechnung am Bauplan zeigt, dass Bauch und Knoten nicht zusammen zu halten sind. Harfenbericht §22.2, §22.3, §22.6.

✅ **KQ61 a** (Patrik S215; zu KQ59 a): **Der Querschnitt des Rohrs steht im Bauplan als Tabelle längs: `cavity.kind` (`singlePressure` / `tube`) und `cavity.tube.sections` (y, Fläche) mit Quelle, beides immer geschrieben (Bauplan-Fassung 10); `check` verlangt, dass die Querschnitte das Volumen auf 1 % tragen. Die Harfe: Halbkreis mit Tiefe gleich halbe Breite (Bell Abb. 2.7), also S ∝ Breite², auf Bells 27 l gestellt.** Grund: die Form des Kastens gehört zu den Daten des Instruments, die Bibliothek nimmt nichts über Harfen an. Gegen Bells zwölf Luftmoden (Kap. 4): S ∝ w² rms 6,6 %, S ∝ w 12,1 %, S konstant 13,6 %. Verworfen: b (eine Regel `widthSquared` in der Bibliothek). Kippt, wenn auf absehbare Zeit kein zweiter Körper mit Rohr kommt. Harfenbericht §23.1, §23.2.

✅ **KQ62 a** (Patrik S215): **Gerechnet werden alle Längsmoden des Rohrs bis zur oberen Grenze des Rechenfensters (Harfe 5 kHz: rund 38); die Zahl folgt aus Querschnitt und Fenster und steht nicht im Bauplan. Der Kopf von `AirCavity.hpp` nennt die Grenze: ein Rohr kennt keine Quermoden.** Grund: die Platte wird bis 5 kHz gerechnet, der Druck soll dort aufgelöst sein. Am Rohr allein gleich ab 5 Längsmoden; an der Platte 10 gegen 38: Paar 173,2 / 215,1 gegen 172,9 / 215,6 Hz, S(1,2) −3,7 gegen −4,0 %. Verworfen: b (feste Zahl im Bauplan), c (10). Kippt, wenn die oberen Längsmoden die oberen Plattenmoden nur durch den Fehler des Rohrs verschieben. Harfenbericht §23.2, §23.4.

✅ **KQ63 a** (Patrik S215; ändert KQ29-1 a): **Zwei Güten der Luft: `cavity.q` für die Luft in den Löchern und Öffnungen, neu `cavity.tube.q` für die Luft längs; η der Luft = Anteil in den Pfropfen / Q_Öffnung + Anteil längs / Q_Rohr. Die Harfe: 4,4 und 28 aus Bells zwölf Güten der Luftmoden (Abb. 4.8, 4.11–4.15). Die Körperdatei trägt je Mode den Anteil längs (`tubeShare`, `.lvinstbody` Fassung 7), der Wächter `*31c-5d*` rechnet damit.** Grund: der Verlust sitzt in den Öffnungen (Bell: Q fällt, je mehr offen sind); eine Güte für alles trifft Bells Güten nur auf den Faktor 1,9 (Helmholtz 13 statt 6), getrennt auf 1,3. An der Platte: S(1,2) Q 18,0 gegen Bell besaitet 32 (mit einer Güte 13,4: 31,6). Verworfen: b (eine Güte 13,4), c (8,5 wie gebaut). Kippt, wenn S(1,2) auch nach der Suche nach der Form der ersten Mode bei Q um 18 bleibt. Harfenbericht §23.3, §23.4.

✅ **KQ64 a** (Patrik S215): **Jetzt bauen. Der Wächter gegen Bell 1988 Kap. 4 (`test_LoopBodyTube`): mit Öffnung 6 allein A2–A5 auf 3 %, mit allen Öffnungen die Helmholtz-Mode bei 190 ± 1,5 Hz und ihr Druckabfall zum Diskant (Bell rund 18 dB) auf 3 dB, die zwölf Güten auf den Faktor 1,5; mit allen Öffnungen A1–A5 und die Helmholtz-Mode mit Öffnung 6 allein, soweit über 3 %, als bekannte Abweichungen mit Wert (rot, wenn sie wachsen oder verschwinden). Die Ursache der zu tiefen Längsmoden mit allen Öffnungen (−9 bis −13 %) ist ein offener Punkt.** Grund: der Bau hängt nicht an der Ursache (sie ändert Daten je Öffnung, nicht die Rechnung); ausgeschlossen sind das Volumen und die Länge der Öffnungen. Verworfen: b (erst die Ursache, Fable-Kandidat). Kippt, wenn die Ursache eine andere Art der Rechnung verlangt (Quermoden im Bassende). Harfenbericht §23.2.

✅ **KQ65 a** (Patrik S215): **`InstrumentBody` hängt an `InstrumentCore` und zerlegt das gekoppelte Rohr dicht mit `core_models::decomposeSymmetric`; der eine Druck bleibt Bit für Bit beim Weg mit Rang 1. Ein Test prüft, dass das Rohr ohne Längsmoden den einen Druck auf 1e-9 trifft.** Grund: Abhängigkeit zur Grundnumerik wie bei `InstrumentModels` und `InstrumentMeasure`, kein zweiter Löser; die App bindet beide. Verworfen: b (`EigenSolver` mit Spectra, für dünne Fenster gebaut, nur in Werkzeug und Tests), c (eigener Jacobi). Kippt, wenn `InstrumentBody` als Quellpaket ohne `InstrumentCore` weitergegeben werden soll.

✅ **KQ66 a** (Patrik S215): **Der statistische Teil zählt nur Moden mit weniger als halber Energie in der Luft (`kStatisticsAirLimit` 0,5) — er setzt den Boden fort, nicht die Längsmoden des Rohrs.** Grund: über 5 kHz gilt das eindimensionale Rohr nicht; mit den 19 Längsmoden im Band stieg die Dichte der Harfe von 0,043 auf 0,051 je Hz, die Streuung am Steg fiel von 0,315 auf 0,285. Verworfen: b (alle Moden zählen). Kippt, wenn ein gemessener Körper zeigt, dass seine Luft über 5 kHz messbar beiträgt — dann als eigener Teil der Statistik.

✅ **ZK1 a** (Patrik S220; **Umfang 34k-7**): **Die Tafel des Umlauf-Filters ist ein gestimmter Wert (IK2-11 a): `InstrumentMeasure/PluckTuning` entwirft sie aus den Werten der Saiten, `InstrumentTuneTool` schreibt sie in die `.lvinst`, der Kern liest sie; der Stimmer-Wächter meldet eine Tafel, die nicht zu den Saiten passt.** Grund: der Entwurf dauerte in Python (S205) am Cembalo 1–40 s je Taste, rund 15 min für 61 Tasten, an Gitarre, Laute und Oud mit mehreren Starts je Saite; beim Laden (b) träfe das jeden Creator, der an einer Saite dreht; was ein Werkzeug aus anderen Werten rechnet, steht bei allen Kernen gestimmt in der Datei, der Wächter fängt veraltete Werte. Verworfen: b (Entwurf beim Erzeugen, `preparationExpensive`, nicht in der Datei). Kippt auf b, wenn der Entwurf in C++ unter rund einer Sekunde je Instrument liegt (in 34k-7c gemessen, dann neu vorgelegt).

✅ **ZK2 a** (Patrik S220; **Umfang 34k-7, zieht einen Teil aus 34k-8 vor**): **34k-7 nimmt Saite und Bund in `ChainNote` auf (ohne Angabe wie bisher); die App gibt sie aus ihrer Saitenwahl (`stringPerformanceFor`) wie bei der Saiten-Schicht. 34k-8 ergänzt Anschlagrichtung, Artikulation und Verläufe.** Grund: ab Rechenfassung 2 spielen Gitarre, Laute und Oud eine gegriffene Saite des Saitensatzes (GZ1-1 a), der Kern muss sie schon im Rechenweg Note kennen; so bleibt die Wahl der Saite in der App, `InstrumentCore` ändert sich in einer Fassung statt zweien, und die Zielgrößen in 34k-7 messen dieselben Saiten, die das Programm spielt. Verworfen: b (bis 34k-8 eine feste Regel im Kern — eine Regel, die 34k-8 wieder entfernt, und Messung mit einer anderen Saitenwahl als im Programm). Kippt, wenn die Saitenwahl der App die Chöre von Laute oder Oud nicht trägt (in 34k-7b vor der Schnittstelle geprüft).

ZK1 a und ZK2 a auf „alle nach Empfehlung“.

✅ **ZB1 a** (Patrik S222; **34k-7d**): **Rechenfassung 2 ersetzt Rechenfassung 1 im Schritt 34k-7d-4: `Pluck.cpp` in der Form aus IC, der gestimmte Faktor `delayFactor`, der IC-Teil von `PluckTuning` und die Fälle, die Rechenfassung 1 prüfen, gehen mit dem Umstieg; `werte/zupf_ic.txt` trägt danach die Abdrücke von Rechenfassung 2, vom Kern geschrieben, mit Vermerk (wie `zunge_ic.txt`); das Journal nennt den Commit der letzten Rechenfassung 1.** Grund: nach dem Umstieg ruft kein Kern, kein Werkzeug und keine Stelle der App Rechenfassung 1; IC-Fälle bis 34k-7f prüften drei Schritte lang Code, der nichts mehr erzeugt; der Beleg der Übernahme (J77) ist abgeschlossen und bleibt in Git und unter `harvest/`; gemessen wird gegen den Prüfstand, nicht gegen IC (S182). Verworfen: b (Rechenfassung 1 bis 34k-7f aufrufbar neben dem Kern). Kippt, wenn eine Probe oder Messung bis 34k-7f Rechenfassung 1 als Gegenstück braucht.

✅ **ZU1 a** (Patrik S222; **34k-7d**, Herleitung §12 „Quelle des Zupfs im Zeitschritt“): **Der Kern rechnet die Quelle g am Steg je Note genau aus der Frequenzantwort (Kraftstufe, Tiefpass der Fingerbreite, die Wege e^(−ikx_p) und e^(−ik(2L−x_p)), Neigung je Stärke) mit einer FFT über rund zwei Umläufe — wie Prüfstand und Kandidat S200.** Grund: Zielgröße von 34k-7d ist die Übereinstimmung mit dem Prüfstand; mit genauem g trug die Quelle im Kandidaten keinen eigenen Fehler (Gitarre ≤ 0,005 LU), eine Nachbildung im Takt (b) könnte nur Fehler dazugeben; die FFT je Note kostet gegen Sekunden Ton mit Hunderten Moden wenig, `core_models::fft()` liegt in `InstrumentCore`. Für beide gilt: der Puls trägt die genauen Wege, die Schleife das Umlauf-Filter (≤ 3 Cent, UL2 a). Verworfen: b (Verzögerungen mit Thiran-Glied, Fingerbreite als FIR, Neigung als Filter im Takt; nicht gerechnet). Kippt, wenn 34k-8 eine Quelle braucht, die sich während der Note stetig ändert (nicht nur neu einsetzt wie Legato oder Hammer-on).

ZB1 a und ZU1 a auf „alle nach Empfehlung“, mit der Schnittfolge 34k-7d-1 bis -6 (unter dem Teilplan 34k-7).

✅ **ZW1 a** (Patrik S222; **34k-7d-1**, Herleitung §12 „Zupfort der Gitarre“): **Gitarre, Laute und Oud zupfen 16 cm vom Steg, für alle Bünde gleich (die Hand bleibt stehen); die Kappe auf die halbe Saite entfällt.** Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-26_S222_zupfort_gitarre.py` mit den Ausgaben `…_iowa_mf.txt`, `…_iowa_hoch_*.txt`, `…_laut_*.txt`): das Teiltonprofil je Ton gegen die Iowa-Gitarre (mf, Teiltöne 1–12, ohne den Pegel je Ton; Median des Betrags) bis Bund 12 bei 16 / 10 / 6,5 cm 6,72 / 7,94 / 7,88 dB, in jeder Gruppe der Teiltöne 16 cm vorn, der Grundton im Mittel −2,8 / −6,1 / −8,9 dB; Bünde 13–19 bei 16 cm mit Kappe 22,72 dB (gerade Teiltöne −29 … −35 dB, in der Mitte gezupft), fest 8,06 dB. Lautheit nach KQ34 a: 16 cm mit Kappe 12,7 / 12,7 / 1,7 LU, fest 13,0 / 12,7 / 1,7, 10 cm 12,3 / 12,3 / 1,6, 6,5 cm 10,5 / 10,5 / 1,5 — alle im Band der TU-Gitarre (KQ36 a). Pavlidous Auslenkung (GZ6 a) ist am selben Ort gemessen. Laute und Oud spielen bis Bund 12, dort wirkt die Kappe nie. Quellen der Stellen: Traube 2004 Abschn. 3.1, 3.3, PDF-S. 156; Scherrer 2013 Abb. 3.7, Tab. 2.1. Verworfen: b (16 cm, über Bund 12 höchstens die halbe Saite), c (6,5 cm fest nach Sor und Biberian). Kippt, wenn eine zweite Aufnahme mit bekannter Spielweise (TU Berlin, Mores) ein Profil zeigt, das näher bei 6,5 oder 10 cm liegt — dann neu, oder die Stelle als Wert je Spielweise (34k-8).

✅ **SR1 a** (Patrik S223; **34k-7d-4**, Herleitung §2 „Zwei Polarisationen“): **Für einen Körper ohne Richtung am Steg (alle `bridgeAngle` 0 — jeder Körper aus einem Bauplan: Harfe, Cembalo, Laute, Oud) setzt der Bau des `Bridge` aus der Körperdatei (`InstrumentBody`) die Annahme nach Scherrer ein, wie `richtung_von` des Prüfstands (tan θ_n = 0,03 · (f / 200 Hz)^1,27 auf 0,03 … 0,4, Vorzeichen je Mode mit SplitMix64, Samen 7); die Körperdatei bleibt, wie sie gerechnet ist. Kern, App, Stimmer und Tests nehmen den `Bridge` aus derselben Funktion.** Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-26_S223_bezug_ohne_richtung.py`, Vergleich `…_vergleiche_bezug.py`, Ergebnis `…_bezug_ohne_richtung.txt`): der Bezug `werte/zupf_pruefstand.txt` rechnet mit der Annahme; mit Winkel 0 Gitarre unverändert, Cembalo 84 Pegel spät bis 16,6 dB und 1–2 s +2,6 dB, Harfe 91 +1,35 dB, Laute und Oud bis 6,9 Cent und spät bis 5,6 dB, Lautheit höchstens 0,10 LU — ohne Annahme schwingt die zweite Polarisation fast ungedämpft. Verworfen: b (`InstrumentBodyTool` schreibt die Annahme als `bridgeAngle` mit Kennzeichnung in die Körper — dieselben Zahlen, aber eine Annahme in den Daten der FE-Rechnung und eine neue Fassung der Körperdatei), c (die Annahme entfällt, Bezug mit Winkel 0 — ein Steg bewegt sich in beiden Richtungen). Kippt auf b, wenn andere Leser der Körperdatei (Abstrahlung parallel zur Decke, Werkzeuge) die Richtung brauchen; entfällt für einen Körper, sobald eine gemessene Richtung in seiner Datei steht (wie die Gitarre nach Elie). Umgesetzt S224 (7d-4 (b)): `InstrumentBody/BodyAtBridge.hpp`, `bridgeFrom`.

✅ **ZD1 a** (Patrik S224; **34k-7d-4 (c)**): **Die Harfe bekommt die Form des Gesetzes der Gitarre (GZ6 a): Auslenkung und Ablösetempo · 10^(Stufe/20), dazu eine Neigung je dB Stufe; ihr Wert wird an der VCSL-Konzertharfe gemessen (f gegen mf, Teiltöne 1–12, wie `../modellierung/gezupfte-saite/proben/2026-11-15_S199_dynamik_je_teilton`) und vor dem Eintrag in die Tafel vorgelegt.** Grund: für die Harfe liegt eine Messung bereit (22 Töne f, 18 mf), ein übertragener Wert wäre eine Zahl, deren Abweichung später beim Hören zu suchen wäre; die Harfe zupft an der Fingerkuppe mit anderer Ablösung (Chadefaux), die Neigung der Gitarre ist an einer einzigen Gitarre angepasst. Verworfen: b (das Gesetz der Gitarre unverändert, 0,16), c (nur die Auslenkung, ohne Neigung, als Annahme). Kippt auf b mit Vermerk, wenn die Streuung der Paare über dem Unterschied liegt. Messung S224 (`…/proben/2026-11-27_S224_harfe_dynamik.py`, `.txt`): 19 Paare, 122 Teiltöne, A = 9,57 dB, C = −0,52 dB je Oktave (5.–95. Perzentil über die Noten −1,41 … +0,52), k = −0,054 (−0,153 … +0,056), Rest 5,37 → 5,07 dB — vorgelegt als ZD1-1.

✅ **ZD1-1 a** (Patrik S224; **ZD1 a**): **Die Harfe folgt der Stufe nur über Auslenkung und Ablösetempo · 10^(Stufe/20), Neigung 0.** Belegkraft „gemessen: VCSL-Konzertharfe f gegen mf, 19 Paare; die Neigung ist von 0 nicht zu trennen (k −0,15 … +0,06), die der Gitarre (0,16) liegt außerhalb“. Grund: ein Bestwert, dessen Bereich die 0 einschließt, ist kein Befund über die Richtung; 0 erfindet keine Wirkung; die Neigung der Gitarre widerspräche der Messung. Verworfen: b (k = −0,054, „gemessen, ungesichert“ — das Vorzeichen liegt im Rauschen), c (0,16 der Gitarre). Kippt, wenn eine Aufnahme mit pp und ff den Bereich auf eine Seite der 0 legt.

**Befund zu GZ6 a** (S224, beim Bau von 7d-4 (c)): Der Bezug `werte/zupf_pruefstand.txt` schwächte an der Gitarre die Auslenkung um 10^(Stufe/20) **und** nahm `staerke_faktor` des Prüfstands, der den Pegel 10^(Stufe/20) schon enthält — die Stufe zählte doppelt (`gitarre_57_pp` −36 statt −18 dB bei 1 kHz); die Schleife 7d-4 (a) hatte es übernommen. Berichtigt wie GZ6 a es sagt: den Pegel trägt die Auslenkung, die Neigung ist ein eigener Faktor 10^(Stufe · k · lb(f / 1 kHz) / 20) mit k je Instrument (Gitarre, Laute, Oud 0,16; Harfe 0 nach ZD1-1 a; Cembalo 0) — im Bezug (`neigung_faktor`, `KIPP`, Zeile `pluck` mit `tiltPerLevel`) und in `zupf/Schleife` (`PluckSpec::tiltPerLevel`); im Bezug änderten sich nur die Zahlen von `gitarre_57_pp`. Die Proben S199–S222 riefen `ton2` nie mit einer Stufe, ihre Zahlen bleiben.

✅ **ZD2 a** (Patrik S224; **34k-7d-4 (c)**): **Laute und Oud übernehmen das Gesetz der Gitarre (GZ6 a: Auslenkung · 10^(Stufe/20), Neigung 0,16 dB je Oktave je dB Stufe), Belegkraft „übertragen“; die Lücke (keine Aufnahmen in mehreren Stärken) steht in den Offenen Punkten.** Grund: ohne Messung ist das gemessene Gesetz eines verwandten Instruments der belegteste Wert; Auslenkung und Ort sind aus demselben Grund übertragen; „keine Neigung“ wäre ebenfalls eine Zahl, nur keine gemessene. Verworfen: b (nur die Auslenkung je Stufe). Kippt, sobald eine Aufnahme in mehreren Stärken auftaucht (dann eine Probe wie ZD1 a).

✅ **ZN1 a** (Patrik S224; **34k-7d-4 (c)**): **Am Notenende setzt sich ein Dämpfer an die Saite — derselbe Baustein wie der Lautenzug (GZ11 a): ein Widerstand R nahe am Sattel, über `dampingTime` von 0 auf seinen Wert gefahren; R je Instrument so, dass die Saite in `dampingTime` um 60 dB fällt (die Vorgaben von Rechenfassung 1 als Ziel). *Laissez vibrer* bleibt 34k-8.** Grund: ein physikalischer Baustein, den 7d-6 für den Lautenzug ohnehin baut; er wirkt in der Schleife, der Körper klingt nach dem Abdämpfen über den Steg aus, es gibt keinen zweiten Mechanismus. Verworfen: b (wie Rechenfassung 1 jeden Umlauf linear bis 0,005 schwächen — außerhalb der Physik der Schleife), c (den Ausgang ausblenden — schneidet den Nachklang des Körpers ab). Kippt auf b bis 7d-6 mit Vermerk, wenn der Dämpfer mit dem Durchgriff instabil wird (dieselbe Probe wie GZ11 a).

ZD1 a, ZD2 a und ZN1 a auf „alle nach Empfehlung“.

✅ **VL1 a** (Patrik S224; **34k-7d-4 (c)**): **Der Vorlauf der Note im Kern bleibt 2 ms (`kPreRoll` in `pluck/Pluck.hpp`). Bevor 7d-4 (d) prüft, misst eine Probe je Instrument tief, mitte und hoch den Anteil der Quelle vor dem Einsatz bei 2 ms gegen 20 ms (Vorlauf des Bezugs); liegt er mehr als 80 dB unter der Spitze, gilt 2 ms mit dieser Zahl als Beleg, sonst wird neu vorgelegt.** Grund: die Quelle aus der Frequenzantwort ist nicht ganz kausal, was vor dem Loslassen liegt, braucht Platz vor dem Einsatz; der Tiefpass der Fingerbreite schmiert über 20–75 µs (7,5 mm bei 100–400 m/s), 2 ms halten rund das 25-Fache, die Verspätung bleibt in der App unmerklich. Verworfen: b (bis zur Messung 20 ms wie der Bezug — 20 ms Verspätung und die Abdrücke zweimal neu). Kippt auf b, wenn die Probe am Cembalo (3 mm, schärfste Bandgrenze) mehr als −80 dB vor 2 ms zeigt.

**Probe zu VL1 a** (S224, Fall „Vorlauf der Note (VL1 a)“ in `test_InstrumentModelsZupfBezug` mit `LUMIVIZ_VL1_MEASUREMENT=1`, `../modellierung/gezupfte-saite/proben/2026-11-27_S224_vorlauf.py`, Ergebnis `…_vorlauf.txt`): innerhalb der Note ist die Quelle mit 2 und 20 ms Vorlauf gleich (−228 dB), der Vorlauf entscheidet nur, was vor dem Loslassen wegfällt. Verfehlt: (1) die Neigung je Stufe (GZ6 a) ist als reeller Faktor nullphasig, mit dem Knick bei 20 Hz reicht die Quelle bei leisen Stufen weit vor das Loslassen (Gitarre, Laute, Oud Stufe −40 vor −2 ms −8 … −32 dB der Spitze, vor −200 ms −86 dB); (2) bei Stufe 0 ohne Neigung bleibt ein Vorläufer (Laute 38 −68,5 dB, Cembalo 84 / 89 −69,5 / −72,1 dB vor −2 ms); (3) **Fehler bei Noten über 2¹⁸ Werte (5,46 s):** der Teil vor dem Loslassen faltet die FFT der Quelle ans Ende, e^(s₀ n) hebt ihn um rund 95 dB — an einer gehaltenen Note von 6,5 s springt die Kraft im Band bei 5,4 s um 20–90 dB, an allen fünf Instrumenten, auch bei Stufe 0 (der Bezug reicht bis 3,75 s).

✅ **VL2 a** (Patrik S224; **VL1**): **Die Neigung je Stufe wirkt minimalphasig: derselbe Betrag 10^(Stufe · k · lb(max(f, 20 Hz) / 1 kHz) / 20), die Phase aus dem Cepstrum (kausal) — im Kern und im Bezug; `werte/zupf_pruefstand.txt` neu (es ändern sich nur die Zahlen von `gitarre_57_pp`).** Grund: ein Zupf hat keinen Vorläufer; gemessen vor −2 ms bei Stufe −18 −16 → −93 dB, bei Stufe −40 −8 … −11 → −80 … −96 dB; an den Zielgrößen Teiltöne ≤ 0,003 dB und 0,001 Cent, Lautheit am Hörort 0,000 LU, Pegel spät / früh ≤ 0,007 dB; nur das Band der Stegkraft verschiebt sich bei Stufe −40 (0–0,1 s 1,5–3 dB, Taste 83 1–3 s −26 dB im Anteil knapp über 20 Hz, der am Hörort nichts trägt). Verworfen: b (nullphasig mit 200 ms Vorlauf — Verspätung, und −67 dB bleiben), c (nullphasig mit 2 ms — der leise Einsatz verliert −8 dB der Spitze). Kippt, wenn eine Aufnahme in mehreren Stärken am Einsatz eine Form zeigt, die nur nullphasig entsteht.

✅ **VL3 a** (Patrik S224; **VL1**, Fehler (3)): **Die Länge der FFT der Quelle richtet sich nach der Quelle, nicht nach der Note; s₀ so, dass s₀ · Dauer = 8 (wie der Bezug: 4 s · 2 1/s, nichts wird um mehr als rund 70 dB gehoben); genutzt wird die Quelle nur in der ersten Hälfte der FFT, danach null; die Länge reicht mindestens bis zum Abklingen der Quelle, 2¹⁸ bleibt die Grenze. Geprüft gegen den Bezug (17 Fälle) und an einer Note von 12 s: der Pegel im Band je 100 ms ohne Sprung.** Grund: s₀ ist für die Quelle nur ein Mittel der Rechnung, es ändert die Funktion nicht, nur den Fehler der Faltung; a hält ihn in beide Richtungen unter −70 dB, unabhängig von der Länge der Note. Die reelle Achse (s₀ = 0) taugt nicht: das Verlustmodell der Saite ist bei 0 Hz singulär, schon der Mittelwert der Quelle hängt dann an der Länge. Verworfen: b (Noten auf 5,4 s begrenzen — schneidet gehaltene Töne ab, Harfe im Bass). Kippt, wenn die Quelle mit Neigung länger als die halbe FFT trägt (der Fall gegen den Bezug in 1–3 s zeigt es).

✅ **VL4 a** (Patrik S224; **VL1**, Befund (2)): **Zuerst die Ursache des Vorläufers bei Stufe 0 an Laute 38 und Cembalo 89 suchen — je Kandidat abgeschaltet (Gauß-Tiefpass der Fingerbreite, Bandgrenze der Kraftstufe, Verlust ohne passende Dispersion) —, dann den Vorlauf mit Ursache und Zahl neu vorlegen.** Grund: ein kausales Modell hat keinen Vorläufer; er zeigt einen Baustein, der die Phase falsch führt, auch im Ton selbst. Verworfen: b (2 ms mit den Zahlen als Beleg — schriebe einen Fehler fest), c (20 ms — ließe ihn mit 18 ms Verspätung stehen). Kippt auf b, wenn es nur die Bandgrenze bei 24 kHz ist (unvermeidlich).

VL2 a, VL3 a und VL4 a auf „alle nach Empfehlung“.

**Befund zu VL4 a** (S224, `../modellierung/gezupfte-saite/proben/2026-11-27_S224_vorlaeufer_ursache.py`, `…_vorlaeufer_kausal.py`, Ergebnisse `.txt`): zwei Ursachen. **Cembalo** — die Bandgrenze bei 24 kHz (bei 192 kHz fällt der Vorläufer um 40 dB); nullphasig begrenzt schwingt der Kraftsprung des Loslassens nach beiden Seiten nach. **Laute, Oud** (an Gitarre und Harfe unter −80 dB) — der Verlust der Saite: η(ω) dämpft in k = √k² (1 − i η / 2) nur, die Dispersion, die nach Kramers–Kronig dazu gehört, fehlt (ohne Verlust Laute 38 −68,5 → −85 dB). Gauß-Tiefpass und Biegesteife sind es nicht (abgeschaltet wird der Vorläufer größer oder bleibt). Der Kipppunkt von VL4 a („unvermeidlich“) traf nicht zu: unvermeidlich ist die Grenze, nicht ihr Nachschwingen nach vorn.

✅ **VL5 a** (Patrik S224; **VL4 a**): **Die Quelle bekommt einen kausalen Tiefpass — Betrag 1 bis 20 kHz, darüber mit einem halben Kosinus bis 24 kHz auf −120 dB, Phase aus dem Cepstrum wie die Neigung (VL2 a); im Kern und im Bezug.** Grund: gemessen fällt der Vorläufer des Cembalos auf −100 … −113 dB (Energie −87 … −102 dB), der Betrag der Quelle ändert sich bis 16 / 20 kHz um ≤ 0,001 / 0,007 dB. Verworfen: b (nullphasig mit den Zahlen als Beleg — ein vermeidbarer Fehler). Kippt, wenn der Tiefpass an einer Taste des Cembalos die Teiltöne um mehr als 0,1 dB ändert (der Fall gegen den Bezug).

✅ **VL6 a** (Patrik S224; **VL4 a**): **Zuerst die Quellen lesen (Woodhouse & Lynch-Aird 2019; Lynch-Aird & Woodhouse 2017, 2018): wie sind E, E″ und η bestimmt? Dann den kausalen Verlust — als komplexer Modul in k² oder als Dispersion nach Kramers–Kronig — als Vorlage mit Zahlen an allen fünf Instrumenten (Teiltöne, Bezug, Tafel). Bis dahin bleibt der Verlust, der Vorläufer der Laute steht im Test als bekannte Abweichung mit Wert.** Grund: nachgerechnet (Hilbert von ln|E|) wanderte an der Laute 38 (Darm) Teilton 12 gegen Teilton 1 um 7,2 Cent, an den übrigen Stichtasten ≤ 0,8 Cent — über UL2 a; ob die gemessene Biegesteife die Dispersion schon trägt, sagen nur die Quellen, ein falscher Schritt kostete einen Lauf der Tafel (rund 2 h). Verworfen: b (Kramers–Kronig jetzt zum heutigen η — zählte die Dispersion womöglich doppelt), c (der Vorläufer als Beleg — ein bekannter Modellfehler). Kippt auf b, wenn die Quellen zeigen, dass E und η unabhängig von den Teiltönen gemessen sind.

VL5 a und VL6 a auf „alle nach Empfehlung“.

**Befund zu VL6 a** (S224, gelesen): Lynch-Aird & Woodhouse 2017 (Materials 10, 497) S. 4, Gl. 17, 18 — E_B aus der Biegesteife, die aus den gemessenen Obertönen kommt (f_n / n ≈ a + c n², quadratisch angepasst); Woodhouse & Lynch-Aird 2019 (Acta Acust. 105) S. 517 — das E der Gleichungen ist dieses E_B, S. 518 — für den Verlust komplex, E(1 + i η_E). Die gemessenen Obertöne tragen also jede Dispersion der echten Saite; Kramers–Kronig zum heutigen η einfach dazu zählte sie doppelt — der Kipppunkt von VL6 a (b) greift nicht. Nachgerechnet (`../modellierung/gezupfte-saite/proben/2026-11-27_S224_verlust_kausal.py`, `.txt`): mit der Dispersion und je Saite neu angepasstem Zug und Biegesteife bleiben die Teiltöne ≤ 0,65 Cent (Laute 38 2,3 Cent über 30 Teiltöne), T′ / T ≤ +4,1 %, EI′ / EI ≤ +9,4 %, der Vorläufer vor −2 ms an allen 14 Stichtasten ≤ −96 dB (Laute 38 −69,8 → −102,5 dB).

✅ **VL7 a** (Patrik S224; **VL6 a**): **Der Verlust der Saite wirkt kausal: e^(−ikx) = H_min(ω) · e^(−ik′x) — H_min der minimalphasige Faktor zum heutigen Verlust (Betrag e^(−αx), Phase aus dem Cepstrum), k′ die verlustfreie Wellenzahl der steifen Saite mit je Saite neu angepasstem Zug und Biegesteife, so dass die Teiltöne bis 20 kHz bleiben; im Kern, im Prüfstand und im Bezug; danach die Tafel des Umlauf-Filters neu (rund 2 h, angesagt).** Grund: Betrag des Verlusts und Lage der Teiltöne bleiben gemessen, nur die Phase wird, wie die Physik sie verlangt; Zug und Biegesteife hängen in den Vorgaben schon an gemessenen Frequenzen (Grundton, Obertöne für E_B). Verworfen: b (Verlust wie bisher, der Vorläufer als Beleg — ein nachgewiesener Fehler in der Phase). Kippt auf b, wenn die Anpassung an einer Taste die Teiltöne nicht innerhalb UL2 a (±3 Cent) hält.

**Umsetzung VL7 a** (S224): `umlauf::causalLoss` (Δk je Satz Saitenwerte: Cepstrum von Im k auf 2²⁰ Werten der reellen Achse, jeder 16. Wert gemerkt) und `umlauf::causallyFitted` (T′ / T, EI′ / EI je Saite **und Länge** an den Teiltönen 1–30 bis 20 kHz, in Cent, Gauss-Newton) in `gemeinsam/Umlauf`; `umlauf::wavenumber(saite, länge, ω)` und `waveAt` rechnen damit, so auch der Entwurf der Tafel und der Grundton; der Bezug Schritt für Schritt gleich (`kausal_verlust`, `kausal_angepasst`, `wellen_kausal` in `proben/2026-11-26_S222_bezug_zupf.py`). Die Saitenwerte der Vorgaben bleiben. **Je Länge statt je Saite:** über die Länge gemeinsam angepasst (an der Wellenzahl 20 Hz – 20 kHz) blieben an der Darmsaite der Laute 38 10,6 Cent (logarithmisch gewichtet; linear 14,8) — über dem Kipppunkt; die Probe, deren Zahlen VL7 a trugen, passte je Fall an, also je Länge. An Gitarre, Laute, Oud heißt das je Bund. Bezug neu: Teiltöne gegen vorher ≤ 1,34 Cent (Laute 65 4,29 Cent — der um 4 Cent verstimmte Chor, die Messung greift einen der zwei Gipfel), Lautheit am Hörort ≤ 0,08 LU. **Auf der Geraden ω − i s₀** (Quelle und Bezug rechnen dort): Δk + i Im k als eine analytische Funktion fortgesetzt — das gefaltete Cepstrum c von Im k ist kausal, G = FFT(c) trägt auf der reellen Achse Im k − i Δk, auf der Geraden G = FFT(c · e^(−s₀ q / f_s)) (`umlauf::causalLossOn`, `kausal_verlust_auf`). Zuerst nahm die Umsetzung Δk an |Re ω| zur fortgesetzten k′(T′, EI′): auf der Geraden fehlte −i s₀ dΔk/dω gegen den Anteil des angepassten Zugs, der Bezug der Laute 38 (T′/T 1,041) klang rund 10 % langsamer ab, das Band 1–3 s lag 0,64 dB über der Schleife (die rechnet die Tafel auf der reellen Achse); berichtigt 0,03 dB (`proben/2026-11-28_S224_laute38_kopplung.py` / `.txt`: die Verstimmung im Chor trug es nicht). Die Tafel neu nach VL7 a: jede Stelle hält UL2 a außer Laute Chor 8.1 (bis 12,3 Cent); die 17 Fälle des Bezugs über den Kern ≤ 0,93 Cent, Abklingen ≤ 5,8 %, Band ≤ 0,03 / 0,08 / 0,39 dB.

✅ **PK1 a** (Patrik S224; **34k-7d-4**): **Der Bezug `werte/zupf_pruefstand.txt` trägt je Fall auch den Pegel der Stegkraft im Band 20 Hz – 20 kHz (Zeile `forceBand`, 0–0,1 / 0–1 / 1–3 s; je Fenster das Stück ohne Mittelwert mit Hann-Fenster, eine FFT darüber, außerhalb null — `band_db` in `../modellierung/gezupfte-saite/proben/2026-11-26_S222_bezug_zupf.py`), und der Test des Kerns prüft ihn; der Pegel über das ganze Band bleibt nur Meldung.** Grund: über das ganze Band trägt den Pegel im Bezug die statische Last unter 20 Hz (die Gerade ω − i s₀; an der Gitarre 1–3 s 21–40 dB über dem Band), dort lag schon der Kandidat S200 2–13 dB daneben bei gleicher Lautheit am Hörort; die Stegkraft ist der Ausgang des Kerns, ihr Pegel wird dort geprüft, wo er entsteht, nicht erst nach der Faltung in 7d-4 (d). Umsetzung je Fenster (S224, Probe `…/proben/2026-11-27_S224_bezug_statik.py`, Ergebnis `…_bezug_statik.txt`): über den ganzen Ton gefiltert trugen bei leisem Ausklang die Ausläufer der **statischen Kraft** das Band — sie bleibt im Bezug nach dem Loslassen stehen (Harfe 91 −4,9 N), in der Schleife klingt sie ab (das Umlauf-Filter ist bei 0 Hz nicht genau 1), ihre Sprünge und ihr Gefälle laufen unter den Grundton aus (Gitarre 57 pp −0,82 dB, Harfe 91 −2,3 dB); mit dem Fenster an allen 17 Fällen ≤ 0,08 / 0,08 / 0,40 dB — Grenzen 0,1 / 0,1 / 0,5 dB. Ob der Kern die statische Kraft halten soll, ist für den Klang ohne Belang (unter 20 Hz, am Hörort mit ω² gewichtet). Die übrigen Zeilen des Bezugs blieben beim Neuschreiben Zeichen für Zeichen gleich. Verworfen: b (der Pegel nur als Meldung, die Stärke erst über die Lautheit am Hörort in 7d-4 (d) — ein Fehler ließe sich dann nicht der Schleife oder der Faltung zuordnen). Kippt, wenn am Hörort in 7d-4 (d) ein Fall verfehlt, den der Pegel im Band hält: dann misst das Band nicht, was zählt.

✅ **VB1 a** (Patrik S225; **34k-7d-4 (d)**): **Die Antwort des Bodens behält den Teil vor t = 0 — 20 ms wie der Vorlauf des Bezugs (`loop::kSoundboardPreRollS`); `soundboardResponse` liefert ihn vor der Antwort mit, `convolveWithSoundboard` und `soundPressure` legen die Faltung um ihn nach vorn, die Zeitachse des Tons bleibt. Gilt für alle Körper.** Grund: die Abstrahlung je Mode ist eine feste komplexe Zahl, die Antwort aus dem Spektrum trägt darum einen Teil vor dem Anstoß (fast ganz in den 2 ms davor); abgeschnitten galt H(0) = 0 nicht, eine statische Kraft am Steg (Zupf: −0,1 … −2,3 N) gab einen bleibenden Druck bis 0,3 Pa, die Lautheit am Hörort lag 0,02–1,06 LU neben dem Bezug, der Pegel 1–2 s bis 25 dB. Mit dem Vorlauf trifft der Weg des Programms die genaue Rechnung auf ω − i s₀ an allen 17 Fällen auf 0,0011 LU und 0,011 dB; an allen acht mitgelieferten Körpern liegt die Antwort vor −20 ms unter −67 dB der Spitze, ihre Summe fällt von 0,03–0,23 auf ≤ 0,0004 Pa/N (Wächter „Loop Koerper Vorlauf der Antwort (VB1 a)“). Folge am Flügel: Spitzen −6 … −23 %, Lautheit −0,43 LU — Pegel 4,4916 → 4,7215, `kSoundRevision` 6, `loop_werte.txt` und `klangfassung.txt` neu. Verworfen: b (zuerst die Abstrahlung kausal mit Laufzeit — eigene Frage an das Modell, behebt den Rechenfehler nicht). Kippt, wenn ein Körper vor −20 ms über −60 dB der Spitze trägt (der Wächter wird rot): dann der Vorlauf aus der Antwort selbst.

✅ **ZT1 a** (Patrik S225; **34k-7d-4 (d)**, Ursache aus VB1 a): **Der Überschuss der Stegkraft über 4 kHz im Zeitschritt wird an der Ursache behoben; die Schwelle in (d) gilt für alle fünf Instrumente, dazu eine Prüfung der Kraft über 4 kHz.** Befund (`../modellierung/gezupfte-saite/proben/2026-11-28_S225_cembalo_lautheit.py`, `…_steg_diskret.py`, Ergebnisse `.txt`): nach VB1 a lag das Cembalo 0,11–0,16 LU über dem Bezug, die Kraft früh (0,02–0,42 s) zu hohen Frequenzen hin bis +2 dB (Cembalo 36: +0,37 / +0,93 / +1,55 dB bei 4–8 / 8–12 / 12–16 kHz; die Gitarre ebenso, ihr Körper strahlt dort 50–100 dB schwächer); der Kandidat S200 mit demselben Zeitschritt +0,10 / +0,12 LU — nicht die Faltung, nicht die Tafel (ihr Betrag trifft den genauen Umlauf bis 16 kHz auf 0,006 dB über 0,4 s). **Ursache:** die Kraft am Steg ist z (2 v⁺ − u) mit festem z₀ = √(T μ), die Quelle v⁺ ∝ f / (2 z(ω)) mit z(ω) = T k / ω des Bezugs — in der Kraft stand z₀ / z(ω), an der steifen Saite über 4 kHz bis +2,3 dB (am starren Steg ist die Kraft von der Impedanz unabhängig, wenn Quelle und Steg dieselbe nehmen). **Umsetzung:** die Quelle (`sourceAt` in `zupf/Schleife`) nimmt den Anteil der Steife heraus — sie rechnet mit z(ω) · √(T′μ) / (T′ k_vf / ω) (`Wave::zLossless`, `Wave::zLongWave`); den Verlust behält sie, er kürzt sich mit dem in k (mit festem z₀ allein blieb bei tiefen Frequenzen ein Anteil ∝ 1/ω: VL1 a −43 … −57 dB, der Dämpfer 43 statt 50 dB). Danach am Hörort Gitarre ≤ 0,005, Laute ≤ 0,034, Oud ≤ 0,006, Harfe ≤ 0,013, Cembalo 36 / 60 / 84 −0,005 / +0,069 / +0,106 LU; über 4 kHz früh alle Bänder, die höchstens 60 dB unter dem Band liegen, ≤ 0,54 dB. Bezug mit der Zeile `forceTop` (4–8 / 8–12 / 12–20 kHz, 0,02–0,42 s), Schwellen: Gitarre ≤ 0,01, Cembalo ≤ 0,14, Laute, Oud, Harfe ≤ 0,05 LU, Pegel 1–2 s gegen 0–0,4 s ≤ 0,3 dB, über 4 kHz ≤ 0,6 dB. **Rest:** der Steg im Takt „genau für stückweise lineare Kraft“ (foh) nimmt über 4 kHz zu wenig ab (Re Y −0,16 / −0,48 / −0,86 / −1,2 dB bei 4–8 / 8–12 / 12–16 / 16–20 kHz, das ist sinc² der linearen Interpolation); an der kurzen Saite (Cembalo 84) trägt der Steg den Verlust der hohen Teiltöne, sie klingen langsamer ab (früh bis +0,4 dB, 12–20 kHz +0,54 dB). Angepasste Zähler je Mode (zwei Werte, Pol fest) treffen die Admittanz nur auf ±0,4 dB und machen Cembalo 84 schlechter (−0,08 … −0,15 LU) — Ausweg: SU1 a. Verworfen: b (die Abweichung festhalten, Schwelle Cembalo 0,17 LU — eine Schwelle, die einen bekannten Fehler einschließt, verdeckt ihn an jedem späteren Instrument). Die eigene Frage, welche Impedanz die steife Saite am Steg trägt: ZI1 a.

✅ **SU1 a** (Patrik S225; **Rest von ZT1 a**): **Die Saitenschleife rechnet bei 96 kHz — Quelle, Umlauf-Filter, Steg- und Dämpfermoden im doppelten Takt (`kLoopRate`), nach außen bleibt der Kern bei 48 kHz (`kCoreRate`), die Stegkraft geht als jeder zweite Wert zurück. Die Tafel des Umlauf-Filters wird für 96 kHz neu entworfen, für alle fünf.** Befund (`../modellierung/gezupfte-saite/proben/2026-11-28_S225_steg_zaehler.py` / `.txt`, Kandidat S200 mit der Quelle wie der Kern und dem Umlauf als FIR aus der kausalen Wellenzahl): „foh“ bei 48 kHz Cembalo 84 +0,066 LU, Abklingen der hohen Teiltöne 11,5 %, früh 0,22 dB; die ganze Schleife bei 96 kHz +0,009 LU, 2,7 %, 0,07 dB, die übrigen Fälle ±0,02 LU; Re Y des Stegs bei 8–12 / 12–16 / 16–20 kHz −0,15 / −0,30 / −0,50 dB statt −0,48 / −0,86 / −1,20 dB. Verworfen: angepasste Zähler je Mode (2–4, Pol fest) und ein gemeinsames Vorfilter — sie treffen die Admittanz nur auf ±0,4 dB, schieben Fehler nach 1–4 kHz, Cembalo 84 −0,08 … −0,12 LU; b (foh bleibt, der Rest als bekannte Abweichung). **Umsetzung:** der Takt ist ein Parameter — `RoundTripFilter::rate`, `StringTable::rate`, `omegaOf(hz, rate)`, `DesignOptions::rate` (Vorgabe `umlauf::kRate` 96 kHz); die Tafel schreibt ihn je Eintrag (`rate`, ohne das Feld 48 000), der Kern nimmt nur Einträge seines Takts. Fest bleiben das Band des kausalen Verlusts (`kLossRate` 48 kHz, Kramers–Kronig wie im Bezug) und die Bandgrenze der Quelle (20 → 24 kHz, `kBandStop`); FFT der Quelle und Raster des Quellfilters doppelt so lang (gleiche Dauer, gleiches s₀). Zurück auf 48 kHz ohne Filter: Quelle und Schleife tragen über 24 kHz nichts (VL5 a, linear). Die Vergleiche mit den Proben S205 (`*34k-7c*`) entwerfen bei 48 kHz und halten wie vorher. **Kipppunkt** (UL2 a am ersten Stück): bei 96 kHz halten 15 / 15 Stichtasten von Harfe und Cembalo (Cent ≤ 2,71, Abklingen ≤ 8,3 %; Cembalo T29 101 Biquads, 845 s) und 5 / 5 Stichsaiten von Gitarre, Laute, Oud (fremd ≤ 0,20 Cent, ≤ 9,3 %). Kosten: die Schleife rechnet doppelt so lange, der Entwurf der Tafel braucht etwa so lange wie bei 48 kHz. Kippt, wenn die ganze Tafel bei 96 kHz an einer Stelle UL2 a verfehlt, die bei 48 kHz hielt: dann nur den Steg überabtasten. **Ergebnis** (S225): die ganze Tafel (164 Einträge) hält an jeder Stelle, auch Laute Chor 8.1 (G4) — 0,16 statt 12,3 Cent, die einzige Ausnahme von UL2 a entfällt; der Kipppunkt greift nicht. Über 4 kHz früh trifft die Kraft jetzt auf ≤ 0,20 dB (vorher ≤ 0,54), die Prüfung steht auf 0,3 dB; Cembalo 84 geglättet (GH1 a) +0,127 LU vor ZT1 a, +0,093 danach, +0,026 bei 96 kHz (36: +0,158 / −0,002 / −0,004; 60: +0,039 / +0,012 / +0,006). Höhere Ordnung des Verlusts, gemessen an Chor 8.1: 12 ist schlechter als 8 (1,9 Cent, 19,8 %), 16 nach fast drei Stunden abgebrochen — das maß den Entwurf, nicht die Ordnung (S225: der Verlust direkt angepasst, VF1 a).

✅ **GH1 a** (Patrik S225; **34k-7d-4 (d)**): **Die Lautheit in (d) wird mit geglätteter Abstrahlung gemessen: |H|² am Hörort als Leistungsmittel über 1/3 Oktave (nullphasig), für Kern und Bezug gleich (Zeile `hoerortglatt`). Schwellen: Gitarre ≤ 0,01 LU, Laute, Oud, Harfe und Cembalo ≤ 0,05 LU, Pegel 1–2 s gegen 0–0,4 s ≤ 0,3 dB. Der Wert am genauen Hörort bleibt als Meldung. Dazu prüft der Test den Weg des Programms (Faltung mit `soundboardResponse`) am genauen Hörort gegen die genaue Rechnung an derselben Kraft, ≤ 0,005 LU.** Grund: am genauen Hörort lag Cembalo 84 bei 96 kHz −0,275 LU und im Abfall +1,08 dB neben dem Bezug, obwohl die Kraft je Band bis 12 kHz auf 0,07 dB und die Teiltöne auf 0,8 Cent stimmen — die Moden des Körpers sind rund 9 Hz breit bei 4–11 Hz Abstand, und der Bezug gegen sich selbst ändert sich bei 0,5–3 Cent Verstimmung um −0,95 … +0,46 LU (`../modellierung/gezupfte-saite/proben/2026-11-28_S225_empfindlichkeit.py` / `.txt`); geglättet an Cembalo 84 bis 0,05, an 60 bis 0,06 LU bei ±2 Cent; an Gitarre 83 bleiben 0,06 LU je Cent, dort hängt schon die Kraft selbst an der Lage (der Kern trifft sie auf 0,02 Cent). Damit hängen auch die früheren Zahlen des Cembalos am genauen Hörort (ZT1 a: +0,069 / +0,106 LU; der Befund zu SU1 a ±0,02 LU) zum Teil am Zufall der Lage. Verworfen: b (genauer Hörort, Schwelle je Fall aus der Empfindlichkeit — Cembalo 84 rund 0,8 LU, der Fehler vor ZT1 a wäre durchgegangen), c (16 Hörorte nach KQ36 a: Cembalo 84 −0,175 LU, der Bezug verstimmt bis 0,43 LU; `…_S225_hoerort_16.py` / `.txt`), d (UL2 a auf 0,1–0,2 Cent verschärfen). **Umsetzung:** alle 17 Fälle grün, Gitarre ≤ 0,006, Laute ≤ 0,028, Oud ≤ 0,013, Harfe ≤ 0,008, Cembalo ≤ 0,026 LU, Abfall ≤ 0,16 dB, Weg des Programms ≤ 0,0011 LU. **Gegenprobe:** die Kraft vor ZT1 a (dieselbe Messung, oben) wäre an Cembalo 36 und 84 rot. **Laute 38** (am genauen Hörort Abfall −0,45 dB): kein Fehler der Schleife — das Umlauf-Filter der Oktavsaite (Chor 1.2, 146,8 Hz) verliert am Grundton 12,3 % mehr und an den Teiltönen 3 und 4 (440, 587 Hz) 7,8 / 7,0 % weniger als die Saite (innerhalb von UL2 a; alle übrigen Saiten der 17 Fälle ≤ 4,4 %); erledigt mit VF1 a (Laute 38 −0,001 LU, −0,003 dB). **Grenze:** ob ein einzelner Teilton eine schmale Mode trifft, sieht (d) nicht mehr — das prüft die Lage nach UL2 a.

✅ **ZI1 a** (Patrik S225; **offene Frage aus ZT1 a**): **Der Bezug rechnet die steife Saite am Steg gelenkig (y″ = 0) und genau: die Quelle f / (2 (T k / ω)(1 + x)), die Streuung mit Re Z = (T k / ω)(1 + x)² / (1 + 2 x) und dem Nahfeldanteil, x = EI k² / T. Der Kern behält am Steg das feste √(T μ); seine Quelle bekommt den Faktor (1 + x) / (1 + 2 x). Die Schwellen aus GH1 a und die 0,3 dB über 4 kHz bleiben.** Grund (`../modellierung/gezupfte-saite/proben/2026-11-29_S225_impedanz_steife_saite.py` / `.txt`): die Kraft am starren Steg ist f (1 + x) / (1 + 2 x) = f v_ph / v_g, Bezug und Kern rechneten f — an der Saite des Cembalos 36 +0,8 / +1,8 / +2,8 dB bei 4–8 / 8–12 / 12–20 kHz; die Streuform trifft das direkte Randwertproblem auf 1e-12. Lage (√(T q² + EI q⁴), gelenkig) und Stärke der Teiltöne passten nicht zusammen. Die Impedanz am Steg √(T μ) [(1 + x)^1,5 + i x^1,5] / (1 + 2 x) liegt weder bei T k / ω noch bei m ω / k, sondern nahe am festen √(T μ); sie allein ändert am Hörort ≤ 0,001 LU (die Angabe „rund 0,02 LU“ in ZT1 a traf nicht zu). Wirkung auf den Bezug, geglättet: Cembalo 36 / 60 / 84 −0,246 / −0,051 / −0,064 LU, Laute ≤ 0,024, Harfe ≤ 0,017, Gitarre ≤ 0,006, Oud ≤ 0,003 LU. Die Fingerbreite bleibt exp(−(ω h / c)²): Woodhouse u. a. 2012 S. 477 gibt sie über die Frequenz an (K = √(T/m) / h). Verworfen: b (nur die Impedanz genau), c (wie bisher) — Kern und Bezug trügen denselben Fehler, (d) sieht ihn nicht. **Umsetzung:** im Bezug `stiffness`, `stegimpedanz`, `source` / `stegkraft` mit `steif="genau"` (Vorgabe; `"tk"` wie vorher, so die Ausgaben der Proben vor ZI1 a); im Kern `Wave::stiffness`, `sourceAt`. Der Kern gegen den neuen Bezug: Gitarre ≤ 0,006, Laute ≤ 0,028, Oud ≤ 0,013, Harfe ≤ 0,008, Cembalo ≤ 0,025 LU, Abfall ≤ 0,16 dB, über 4 kHz ≤ 0,20 dB; VL1 a höchstens −101 dB; die Tafel des Umlauf-Filters bleibt. Kippt, wenn eine Messung zeigt, dass die Saite am Steg eher eingespannt ist (Überschlag: die Kraft dann um √(1 + x / (1 + x)) größer, die Teiltonformel ebenfalls neu).

✅ **VF1 a** (Patrik S225; **ersetzt den Verlust in UL3 a und UL3-1 a; offener Punkt aus GH1 a**): **Der Verlust (Ordnung 8) wird direkt an ln|H| / ln|E| je Teilton angepasst: kleinste Quadrate über vier Biquads je Zähler und Nenner mit |H| ≤ 1 als Nebenbedingung, Teiltöne mit σ ≤ 150 1/s mit Gewicht 1, die übrigen mit 0,3, mehrere Starts. Je Taste einzeln; an Gitarre, Laute und Oud gebunden wie die Kette (Polynom 3. Grades in der Lage), die Mittelung zwischen den Stellen entfällt. (d) bekommt Harfe 25, 45, 48 und Laute 39, 43 dazu. Die Tafel wird für alle fünf neu entworfen.** Grund: der Entwurf nach Bank & Välimäki verfehlte den Grundton bis 14 % je Umlauf (innerhalb von UL2 a), am Ton Harfe 25 / 45 / 48 −0,082 / +0,092 / +0,064 LU, Laute 43 +0,045 LU, Laute 39 −0,41 dB im Abfall; die Grenze war der Entwurf, nicht die Ordnung (`../modellierung/gezupfte-saite/proben/2026-11-29_S225_verlust_direkt/`) — „höhere Ordnung nicht besser, UL3 a bleibt“ in SU1 a maß den Entwurf. **Umsetzung** (`InstrumentMeasure/RoundTripDesign`, `umlauf::Loss` als Verstärkung und Abschnitte, `StringTable::lossAt` aus Legendre-Reihen; Tafel Format 2 mit `lossGain`, `lossSections`, `lossGainSeries`, `lossSeries`): 4 Abschnitte, unter 17 Teiltönen 2, unter 64 Teiltönen auch an Zwischenstellen; neun Starts. Die beste Lösung mit einer Laufzeit des Verlusts bis ein Viertel des Umlaufs — Harfe T90 fand sonst ein verstecktes Paar aus Pol und Nullstelle bei 51 Hz (787 Takte, Umlauf 65); an der fertigen Tafel höchstens 6 %. **Ergebnis:** alle 164 Einträge halten UL2 a, Gitarre, Laute, Oud ≤ 0,16 Cent und ≤ 0,3 %; Laute 38 / 39 / 43 am Ton −0,001 / −0,002 / −0,001 LU; der Kipppunkt (Laute 43) greift nicht. Mit CE1 a Harfe ≤ 0,30 Cent / ≤ 1,2 %, Cembalo ≤ 2,2 Cent / ≤ 4,3 %.

✅ **CE1 a** (Patrik S225; **Harfe 45 in (d) nach VF1 a**): **Der Entwurf je Taste sucht weiter, bis die Lage 0,3 Cent hält, und nimmt dafür Ketten bis 60 Biquads. Darüber, oder wenn keine 0,3 Cent erreicht, gilt die beste Kette, die UL2 a hält. UL2 a bleibt die Prüfschwelle. Harfe und Cembalo werden neu entworfen, wo die Tafel über 0,3 Cent liegt. Die Grenzen von (d) bleiben.** Befund: der Entwurf hörte beim ersten Filter unter 3 Cent auf (Harfe 45: 5 Biquads, 2,98 Cent); der 2. Teilton (220 Hz) neben der Körpermode um 217 Hz lag −0,98 Cent daneben und klang anders aus, −0,056 LU, −0,28 dB (mit der Phase des Filters im Bezug ebenfalls −0,284 dB). Über die Tasten (Filter im Bezug, `…_verlust_direkt/wirkung_cent.*`) bei 3 / 1 / 0,3 Cent: Harfe geglättet 0,086 / 0,023 / 0,015 LU, Cembalo T42–T89 0,062 / 0,006 / 0,006, am genauen Hörort 0,57 / 0,31 / 0,05 LU (über 0,1 LU 13 / 2 / 0 von 48 Tasten); Bass T29–T41 schon mit der heutigen Kette ≤ 0,001 LU geglättet. Verworfen: b (1 Cent), c (3 Cent, Harfe 45 als bekannte Abweichung). Zu GH1 a, dort verworfen d (UL2 a auf 0,1–0,2 Cent verschärfen): CE1 a ändert die Suche, nicht die Prüfschwelle. **Umsetzung:** `kCentTarget` 0,3, `kChainTarget` 60. Harfe alle 80 Tasten ≤ 0,30 Cent, Cembalo T42–T89 ebenso, T38–T41 0,46–0,70 Cent, T29–T37 unverändert (über 60 Biquads); Biquads Harfe 504 → 622 (längste 30, T27), Cembalo 1296 → 1542 (längste bleibt 101, T29); das Abklingen ist an keiner Taste um mehr als 0,02 Prozentpunkte schlechter. (d) an allen 22 Fällen: Harfe 45 −0,007 LU / −0,03 dB, Gitarre ≤ 0,002, Laute ≤ 0,007, Oud ≤ 0,007, Harfe ≤ 0,007, Cembalo ≤ 0,031 LU, Abfall ≤ 0,04 dB; am genauen Hörort (Meldung) Cembalo 84 +0,062 statt −0,266 LU. Die Kipppunkte greifen nicht.

✅ **DSP1 a** (Patrik S227; **34k-7d-5, berichtigt GZ8 a**): **Die Schleife löst den Steg in einem Schritt über alle Stegpunkte: A = (I + M Z)⁻¹ über alle Saiten und Polarisationen, einmal je Note vorab; je Takt F = Z A (2 v⁺ − u_frei). Der Dämpfer (GZ5-1 a) sitzt je Stegpunkt für sich. Die Näherung je Stegpunkt aus der Probe S200 entfällt.** Grundlage (`../modellierung/gezupfte-saite/proben/2026-11-30_S227_durchgriff_punkte.py` / `.txt`, geschlossen je Frequenz, 96 kHz gegen die stetigen Moden): voll ≤ 0,0002 LU, ≤ 0,0006 dB im Nachklang, ≤ 0,0013 Cent und an jeder geprüften Frequenz passiv; je Punkt an Gitarre 57 +0,10 LU / −1,11 dB, an Laute 43 0,23 Cent / −0,10 dB, an Oud 45 und Harfe 48 / 72 ≤ 0,005 LU, und an 56–99 % der Frequenzen nicht passiv. Aufwand gezählt: an der Harfe 1600 Multiplikationen je Takt gegen rund 13 400 der Moden (12 %). Verworfen: b (je Stegpunkt 2 × 2). Kippt auf eine andere Rechnung der Matrix (SIMD), wenn der gebaute Kern deutlich mehr kostet. Nicht gerechnet: Harfe 36 / 60 / 96; Rechenzeit.

✅ **NF1 a** (Patrik S227; **34k-7d-5, ergänzt ZN1 a**): **Am Notenende dämpft ZN1 a nur die gezupften Saiten. Die mitschwingenden Saiten klingen frei aus. `tail` reicht bis −60 dB der langsamsten mitschwingenden Saite, gerechnet aus ihrem eigenen Verlust und der Abgabe am Steg, höchstens bis zur Grenze der App. *Laissez vibrer* bleibt 34k-8.** Grund: nur so ist die Summe der Noten der Clip (GZ3 a; 34k-7e prüft −120 dB); die leeren Saiten sind an Gitarre 57 bei 0,5 s 3 dB und an Harfe 48 1 dB unter dem Pegel des ganzen Tons in 0–0,4 s, sie klingen dort 5,3 / 7,8 s bis −60 dB (`../modellierung/gezupfte-saite/proben/2026-11-30_S227_freie_saiten.py` / `.txt`, alle Saiten ungedämpft gerechnet). Verworfen: b (alle Saiten mitdämpfen). Kippt auf einen Schalter je Instrument oder Spielweise, wenn kurze Noten im Hörtest zu hallig sind, oder wenn die Harfe mit dem langen Nachklang zu lange rechnet.

✅ **TK1 a** (Patrik S220; **34k-7c**): **Cembalo T73 verfehlt im Messfall UL2 a (3,27 Cent, die Probe S205 0,01 Cent) — die Ursache wird gesucht, bevor die Taste als Ausnahme gilt.** Grund: an derselben Taste mit demselben Start trifft die Vorlage die Schwelle; eine Ausnahme ohne Ursache verdeckte einen Fehler der Übertragung, der auch andere Tasten treffen kann. Verworfen: b (T73 als bekannte Abweichung festhalten).

✅ **TK2 a** (Patrik S220; **34k-7c**, Ursache aus TK1 a): **Beide Behebungen am Entwurf — bei Rangverlust im Vertrauensbereich der Schritt kleinster Norm mit α = 0, und die Logit-Parameter der Kette nach jedem angenommenen Schritt auf ±40 gehalten; danach der Messfall über alle Tasten und Saiten neu.** Grund: läuft ein Winkel der Kette nach π, ist die Spalte von J exakt null; scipy rechnet dort α < 0 und einen Schritt, der das Modell vergrößert, und der Abbruch nach xtol hängt am gesättigten Parameter — Python kommt nur über Rundungen von LAPACK durch; beide Stellen greifen nur, wenn ein Parameter an seiner Grenze steht. Verworfen: b (nur eine der beiden Behebungen). Ergebnis S220: Harfe 80 / 80, Cembalo 61 / 61 (T73 0,01 Cent / 0,21 %), 17 Tasten mit anderer Kette, alle in der Schwelle; Gitarre, Laute, Oud mit TK2 a stehen aus (S221). Kippt, wenn eine Taste oder Saite mit TK2 a die Schwelle verliert, die sie vorher hielt.

✅ **KQ75 a** (Patrik S220; **bestätigt GZ10 a nach dem Nachlesen**): **GZ10 a bleibt. Penttinen 2006 Abb. 6 ist am Seitenbild nachgelesen (Mediane, C2 / C3 / C4 / C5 / C6: pp → ff 1,25 / 2,5 / 2,0 / 1,25 / 1,25, pp → mf 1,0 / 1,25 / 2,0 / 1,0 / 0,5, mf → ff 0,5 / 1,5 / 1,5 / 1,0 / 0,25 dB). Das Modell (Kraft nach GZ13 a / KQ30 a, Stoß 3,8 mN s, Saite bis pp 1 dB) trifft den Hörtest mit 0,59 dB rms gegen die Mediane und 0,33 dB gegen Tab. 1 (pp → ff 1,68, pp → mf 1,08, mf → ff 0,98), innerhalb seiner Streuung. Der Hörtest trennt Stoß und Saite nicht; die 1 dB der Saite bis pp bleiben Annahme, die Stoßstärke bleibt an den VCSL-Aufnahmen geeicht.** Befund (`../modellierung/gezupfte-saite/proben/2026-11-24_S220_cembalo_stoss_hoertest.py`): über Saite je Stufe 0,5 / 0,75 / 1,0 dB und Stoß 0–5 mN s liegt jede sinnvolle Fassung gegen die Mediane bei 0,53–0,59 dB; der Stoß klingt in unter 0,2 s ab, im Ausklang (auf den die Hörer achteten) misst das Modell nur die Saite; Penttinen misst an der Saite bei 0,4 s pp → ff Teilton 1 / 2 / 3 an C4 5 / 3 / 0,5 dB, an C6 0 / 2 / 1 dB — ein Gesetz je Taste ist daraus nicht mit Belegkraft zu rechnen (Absolutwerte nur an zwei Tasten, Abb. 3 relativ mit unklarem Bezug). Verworfen: b (Saite bis pp 2 dB nach Chadefaux 2013, G4 langsam gegen schnell: 0,70 / 0,49 dB rms, und „langsam“ ist nicht als pp belegt). Kippt auf b, wenn eine Quelle die Kraft am Kiel bei pp und ff misst; dann den Stoß an den VCSL-Aufnahmen neu prüfen.

✅ **KQ74 a** (Patrik S219; ändert KQ57 a, KQ70 a ruht): **Besaitet gelten als Schwelle die Lagen der Harfe ab S(1,2) (257 / 334 / 430 / 555 / 697 Hz, 7 %). Das Paar 187 / 207 Hz ist Bericht mit Wert und dem Vermerk „bei Bell ohne trennbare Gipfel“; der Gipfel des Modells bei 217 Hz am Messort 17 ist bekannte Abweichung im Fall „Luftraum die mitgelieferte Harfe“. Die Maße, Massen und Verbindungen von Säule, Hals und Sockel gehen als Auftrag `2026-11-24_36_harfe_rahmen_masse` an die Werkbank; KQ70 a ruht bis zu deren Bericht und wird dann mit der Rahmenprobe aus S219 wieder aufgenommen.** Befund (Harfenbericht §27): Bell liest 187 / 207 Hz an flachen Profilen mit Güte „indeterminate“ (Abb. 7.8 / 7.9), am Messort 17 steht besaitet kein Gipfel (Abb. 7.6); das Modell, gemessen wie bei Bell, zeigt 169–171 / 214–218 Hz; verworfen sind Ablesefehler, Vorspannung des Rahmens durch den Saitenzug (unter 3 Hz) und die Wölbung des Bodens (KQ73 a); die Rahmenprobe entscheidet mit angenommenen Querschnitten nichts. Verworfen: b (KQ70 a schließen), c (Schwelle lassen).

✅ **KQ73 a** (Patrik S219; erledigt, gekippt): **Die Wölbung des Bodens unter dem Saitenzug wird als Probe gerechnet (Platte mit großer Auslenkung, Ränder in der Ebene frei und gehalten als Grenzfälle).** Befund (Harfenbericht §27.6, `proben/2026-11-24_S219_harfe_woelbung.py`): Wölbung 3,4 mm; das verdrängte Volumen der ersten Mode bleibt in jedem Fall auf 1 % gleich, mit frei oder nur längs gehaltenen Rändern ändert sich keine Mode um mehr als 1 Hz, mit ganz gehaltenen steigt die erste um 16 % und der Abstand des Paars wächst — die Wölbung ist als Ursache verworfen. Verworfen: b (Schwelle sofort ändern), c (Maße des Rahmens über die Werkbank).

✅ **KQ72 a** (Patrik S218; nach KQ71 a, löst KQ63 a und KQ64 a ab): **Die Öffnungen der Harfe werden aus ihrer Geometrie gerechnet, als Kolben in einer Wand: Massenmatrix (die Öffnungen belasten sich gegenseitig, κ = 1), Strahlungswiderstand als Matrix R_ij = ρ c k² / 2π · sin(k d) / (k d), Schall an den Hörorten √2 · ρ / 4π (die Leistung passt zum Widerstand), der innere Verlust aus Bells Güten mit nur Öffnung 6 offen abzüglich deren Abstrahlung; Mündungskorrektur und die Güten 4,4 / 28 entfallen. Bauplan-Fassung 11 (`cavity.openingModel`, `cavity.surroundings`, `cavity.innerLoss`, je Öffnung `length`), Körperdatei Fassung 8 (`airLoss` je Mode), `InstrumentBody` 0.28.0; der Wächter prüft alle 36 Lagen aus Bell Kap. 4; alle Körper mit Bauplan neu.** Befund (Probe S218): Wand gegen frei gegen gebaut S215 — 36 Lagen rms 6,1 / 7,4 / 7,2 %, Helmholtz 192 / 209 / 190 Hz (angepasst), Paar besaitet −6,8 / +5,1 gegen −1,8 / +8,0 gegen −7,5 / +4,1 %, Abstrahlung 33–22 größte 14,6 / 12,9 / 10,9 dB, Lautheit 50–62 11,6 / 11,6 / 2,6 gegen 13,1 / 12,3 / 3,4 gegen 13,8 / 13,8 / 2,9 LU; nur die Wand hält GZ14 a; Bell: Helmholtz am freien Kasten 187, im Sand 190 Hz. Verworfen: b (freier Raum — trifft das Paar besser, verfehlt aber die Helmholtz-Mode um 10 %), c (nicht bauen — ließe drei angepasste Werte stehen). Kippt, wenn die Abstrahlung an den Saiten 33–22 Vorrang vor der Lautheit bekommt. Harfenbericht §26.

✅ **KQ71 a** (Patrik S217; löst KQ69 a ab): **Für die Luft der Öffnungen als Matrizen aus der Geometrie — die gegenseitige Belastung der Pfropfen (Massenmatrix, KQ69 a) und der Strahlungswiderstand der Öffnungen (R_ij = ρ c k² / 2π · sin(k d) / (k d), dazu der innere Verlust aus Bells Güten mit nur Öffnung 6 offen) — werden zuerst die Zielgrößen gerechnet: ein Körper aus der Probe, daran Lautheit der Tasten 50–62 mit Mitschwingen, Abstrahlung 33–22, Güten ohne und mit Saiten, Wächter gegen alle 36 Werte aus Bell Kap. 4. Danach wird der Bau vorgelegt; bis dahin gelten KQ63 a und KQ64 a.** Befund S217: die Strahlungsmatrix gibt die Güten der sechs Luftmoden mit allen Öffnungen ohne angepassten Wert (Wand 4,5 / 5,9 / 7,7 / 13 / 21 / 27, freier Raum 6,3 / 8,4 / 11 / 18 / 25 / 31 gegen Bell 6 / 6 / 7 / 10 / 15 / 30; gebaut mit zwei angepassten Güten 5 / 6 / 8 / 13 / 17 / 21); die Güten der Plattenmoden hebt sie wenig (besaitet 25 / 25 / 16–21 / 23–30 gegen Bell 32 / 27 / 28 / 19). Verworfen: b (jetzt bauen — S215 zeigte, dass eine an den Luftmoden bessere Probe den Sprung am gebauten Körper verschlechtern kann, 10,9 → 13,8 LU), c (auf Dauer Probe — stellt belegte Physik gegen Anpassungen zurück). Kippt zu b, wenn die Matrizen unabhängig vom Ergebnis an Lautheit und Abstrahlung ins Modell sollen. Harfenbericht §24.2, §25.6.

✅ **KQ70 a** (Patrik S217; hebt die Prämisse von KQ58 a, KQ67 a und KQ68 a auf): **Die Prämisse „das Modell koppelt den Boden zu stark an die Luft“ entfällt; die Kopplung Platte–Luft bleibt wie gerechnet. Die Harfe wird in zwei Zuständen gemessen: ohne Saiten gegen Bell Kasten G in der Harfe ohne Saiten (170 / 216 / 249 / 316 Hz), besaitet weiter nach KQ57 a. Die Abweichung des Paars im besaiteten Zustand (187 / 207 Hz) heißt „Wirkung des Besaitens“ und wird als eigene Frage geprüft — der Rahmen der Harfe aus Sockel, Säule und Hals mit mehr als einem Freiheitsgrad (Le Carrou 2007), die Saiten zwischen Boden und Hals —, als Probe, mit Lautheit, Abstrahlung und Profilen vor jeder Vorlage. Die Harfe bleibt gebaut.** Befund S217: (1) die Schale als elastischer Ring ändert das eingeschlossene Volumen nicht (Versteifung 48 / 51 / 54 Hz wie starr, Helmholtz × 0,995–0,999) — KQ68 a ist in der gefragten Form gekippt; (2) die Balken-Probe aus S216 hatte eine rund 10⁴-mal zu kleine Steife, ihr Befund ist hinfällig; (3) mit der Biegesteife aus der Geometrie biegt sich der lose Kasten bei 220–260 Hz und drückt die obere Mode des Paars nach unten (ohne Saiten 167 / 197–199 Hz, „Versteifung“ nach Bells Rechnung 30–32 statt 46 Hz; Bell Kasten A 176 / 201 Hz, 26 Hz), dazu eine Mode bei 257–289 Hz (Bell S(1,2)′ 284 Hz); (4) der gehaltene Kasten ohne Saiten trifft Bell ohne angepassten Wert an der Luft: 165,2 / 210,8 / 232,9 / 319,7 Hz (−2,8 / −2,4 / −6,5 / +1,2 %), Abstand des Paars 46 gegen 46 Hz. Offen: beim Besaiten steigt bei Bell die untere Mode um 17 Hz und die obere fällt um 9 Hz — Federn gegen einen festen Punkt können das nicht; ein Hals als ein Schwinger auch nicht; ohne Saiten tragen S(1,2)–S(1,5) im Modell 15–50 % Luft, bei Bell haben sie die Güte der Platte allein. Verworfen: b (Kopplung × 0,6 im Bauplan — verstellt den Zustand ohne Saiten, der stimmt, und hob in S213 den größten Sprung auf 19,0 LU), c (Kasten als Balken in `InstrumentBody` — betrifft den losen Kasten; wie er in der Harfe gehalten ist, ist nicht gemessen). Kippt, wenn kein plausibler Rahmen das Paar auf 187 / 207 Hz bringt — dann b als bekannte Abweichung neu vorlegen. Harfenbericht §25.

✅ **KQ69 a** (Patrik S216): **Die gegenseitige Belastung der Luftpfropfen der Öffnungen (Massenmatrix aus der Geometrie statt der angepassten Mündung) bleibt Probe und wird zusammen mit dem Ergebnis von KQ68 vorgelegt; bis dahin gilt KQ64 a.** Befund (Rohr allein gegen Bell Kap. 4): Helmholtz mit allen Öffnungen ohne Anpassung 192 Hz (Bell 190), Öffnung 6 allein 72 statt 69 Hz (Bell 75), A2 von −12 auf −4 %, die 36 Werte der Abb. 4.8, 4.11–4.15 rms 7,2 → 6,0 %; A3–A5 bleiben 6–9 % zu tief, der Luftanteil der Plattenmoden ändert sich nicht. Verworfen: b (jetzt bauen, Bauplan-Fassung 11) — das Luftmodell wäre nur halb erklärt und die Harfe an ihren Zielen nicht zu beurteilen, solange die Kopplung falsch ist. Kippt, wenn die Harfe ruhen soll (dann vor der Pause bauen). Harfenbericht §24.2.

✅ **KQ68 a** (Patrik S216; folgt auf KQ67 a): **Die Schale der Harfe wird als elastisches Bauteil geprüft, zuerst als Probe: der Querschnitt als Ring aus Boden und Schale, gegen Bells Hologramme (Phase von Boden und Rückseite je Mode, Abb. 5.3–5.19), die Versteifung der ersten Bodenmode 25 Hz, das Paar lose / in der Harfe (153 / 200 gegen 170 / 216 Hz) und die Güten. Erst danach wird vorgelegt, ob und wie die Schale in `InstrumentBody` kommt. Die Harfe bleibt gebaut, 13,8 LU bleibt bekannte Abweichung.** Befund S216: der Luftanteil der Plattenmoden (21–69 %) hängt an der Stärke der Kopplung Platte–Luft, nicht an der Lage der Luftmoden (alle Rohrmoden × 1,05 … 1,15: Luftanteil 0,30–0,53, Q 14–22; Kopplung × 0,6: Q von S(1,2)–S(1,5) 30 / 28 / 22 / 23 gegen Bell besaitet 32 / 27 / 28 / 19, Paar 183 / 212 Hz); Bells Paar am losen Kasten A gibt 25 Hz Versteifung (22–27), das Modell 54 Hz (ein Druck) und 42 Hz (Rohr). Nach Bell Kap. 5 bewegt sich die Rückseite in jeder Mode, bei S(1,1)+ Boden und Rückseite beide nach innen; `InstrumentBody` rechnet die Wände starr. Verworfen als Ursache: Lage der Luftmoden, Kasten als Balken mit starren Querschnitten (Rückstoß hebt die obere Mode auf 235–270 Hz, Versteifung 46–51 Hz). Verworfen: b (Faktor für die Kopplung im Bauplan — stellt einen Wert ohne Ursache ein, Lautheit, Abstrahlung und Profile dafür nicht gerechnet, erklärt die Verschiebung beim Einbauen und Besaiten nicht), c (Harfe ruhen lassen). Kippt zu b, wenn die Probe zeigt, dass eine elastische Schale die Kopplung nicht schwächt. Harfenbericht §24.

✅ **KQ67 a** (Patrik S215; bestätigt KQ63 a): **Die Güten der Luft bleiben 4,4 / 28 (KQ63 a); der größte Sprung der Harfe 13,8 LU an den Tasten 50–62 und die zu niedrigen Güten ihrer Plattenmoden sind bekannte Abweichung. Als Nächstes klärt eine eigene Sitzung mit Fable, warum die Plattenmoden S(1,1)–S(1,5) 21–69 % Luft tragen (Längsmoden mit allen Öffnungen 6–13 % zu tief, Versteifung der ersten Bodenmode 36,5 statt 19–25 Hz, Form der ersten Mode), mit den Güten der Harfenmoden ohne und mit Saiten als Zielgröße.** Grund: eine Güte 13,4 (b) träfe Lautheit (10,5 LU) und Güten der Harfe besser, weil sie die Luft zu schwach dämpft — sie gliche zu viel Luft in den Plattenmoden aus und läge an der Luft allein bei Faktor 1,9 (Helmholtz Q 13 statt 6). Verworfen: b. Kippt, wenn die Sitzung zeigt, dass die Luft in den Plattenmoden richtig ist. Harfenbericht §23.5, §23.6.

✅ **KQ49 a** (Patrik S210; ergänzt KQ46 a): **Die Energie der Federn zählt in der Dämpfung mit, jede Feder trägt einen eigenen Verlustfaktor `lossFactor` (immer geschrieben, 0 = ohne Verlust): η = (1 − Anteil der Federn) · η der Platte + Σ Anteil je Feder · η der Feder. Die Harfe schreibt 0 mit der Quelle „Annahme, wie die Probe S209“.** Befund: die Anteile der Verformungsenergie waren auf die Werkstoffe normiert — ohne die Regel trügen die Federn stillschweigend den Verlust des Holzes, die Probe aus S209 rechnete sie ohne Verlust. Am Kandidaten mit Saiten (Faktor 0,2) gegen alle Zielgrößen: Lagen gleich; η der Moden 170,8 / 225,3 / 261,6 Hz a 0,0521 / 0,0801 / 0,0251, b 0,0559 / 0,0826 / 0,0268, größter Unterschied über 129 Moden 7,2 % (0,6 dB an der Spitze); Lautheit 38–104 a 17,8 / 10,5 / 2,8 LU, b 17,6 / 10,7 / 2,7 LU, an einer Taste höchstens 0,5 LU (48). Verworfen: b (die Federn zählen in der Dämpfung nicht — die Annahme „die Saite verliert wie das Holz“ stünde nirgends). Kippt auf einen Wert größer 0, wenn eine Messung der Güte besaiteter Moden vorliegt (Bell nennt für S(1,1)− besaitet keine). **Gebaut S210 mit KQ46 a:** `.lvinstbodyplan` Fassung 9, `PointSpring`, `setPointSprings`, `Evaluation::setPointSprings`, `ModeInBody::springShare`; `InstrumentBody` 0.25.0; Test „KQ46 Punktfedern“ (gegen die Reihe nach Navier 0,1 %, gegen den Modenraum mit 60 Moden 0,03 %); sieben Baupläne und fünf Schreiber auf Fassung 9, die Körper neu gerechnet. Der Bauplan der Harfe hat noch keine Federn (KQ47 a steht aus). Bericht `../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md` §18, Probe `../modellierung/gezupfte-saite/proben/2026-11-20_S210_kq49_federverlust.py`.

✅ **KQ46 a** (Patrik S209): **Der Körper der Harfe ist die besaitete Harfe. Der Bauplan bekommt Federn an Punkten — neue Fassung 9, Block `pointSprings` (je Feder Ort, Steife in N/m, Quelle), immer geschrieben, bei allen anderen Körpern leer. Die Harfe trägt je Saite eine Feder an ihrer Öse: Längssteife E·A/L mal einem Faktor für Winkel und Nachgiebigkeit des Rahmens, der Faktor an Bells Verschiebung von S(1,1)− beim Besaiten (170 → 187 Hz) gestellt und an S(1,2) gegengeprüft. Geprüft wird ohne Federn gegen Bells Harfe ohne Saiten, mit Federn gegen die besaitete. Alle acht Körper werden neu gerechnet.** Befund (Federn im Modenraum auf den gerechneten Körper gesetzt; Nylon 4, Darm 5,5, Stahlkern 200 GPa, Durchmesser und Längen Bell Tab. 2.1 / 2.2; Summe E·A/L 1,8 · 10⁶ N/m): mit dem Faktor 0,2 steigt am heutigen Körper S(1,1)− um 9 % und S(1,2) um 4 % — Bell misst +10 % und +3 %. Lautheit je Taste mit Saiten: heutiger Bauplan 19,2 / 14,1 / 2,9 LU, Kandidat nach KQ47 a **17,8 / 10,5 / 2,8 LU — die erste Fassung der Harfe, die alle drei Schwellen hält** (ohne Mitschwingen gemessen). Verworfen: b (Saiten bleiben draußen: größter Sprung 13,0 LU), c (Steife nachträglich im Modenraum: die Körperdatei stimmt dann nicht mehr mit ihrem Bauplan überein). Kippt auf einen Block nur für die Harfe, wenn die Federn bei Laute oder Oud nicht dasselbe bedeuten. Bericht `../modellierung/gezupfte-saite/2026-11-13_S197_harfe_gelesen.md` §17, Suchgerüst `../modellierung/gezupfte-saite/proben/2026-11-19_S209_harfe_suche/`.

✅ **KQ45 a** (Patrik S209; **schliesst die Suche nach KQ38 a ab**): **Gebaut wird die Fassung mit den besten Lagen — Decke 2,23 mm, Steg 17 cm × 25,8 × 8,6 mm (650 kg/m³, E 10 GPa, 24,5 g), Balkenenden 2 mm vor dem Rand, Hohlraum 20,61 l, Mündung 1,52, Rosetten 11,4 g + 2 × 1 g. Der Test hält die Lagen des Instruments ohne Aufnehmer und Ziel 3; was verfehlt ist, steht als bekannte Abweichung mit Wert.** Gegen alle Zielgrößen (Bauplan vor S209 → neu): Lagen wie gemessen gegen 139 / 203 / 280 / 362 / 385 Hz +0,3 / +0,2 / −1,9 / −3,0 / +1,1 % (am Netz für 5 kHz; die Suche lief am Netz für 2,5 kHz und zeigte dort −0,9 % an der gegengleichen Mode); Ziel 3 2,72 → 1,51; Basschor T2 / T3 unter dem Maximum unter 300 Hz −32,8 / −11,6 → −9,4 / −0,3 dB (1 m, Terzmittel); **Ziel 2 verfehlt**: am Antwortpunkt 3 gewinnt die gegengleiche Mode um 4,4 dB (Rastermittel, mit Aufnehmer; vor S209 −16,9 dB), gemessen ist sie 0,37 der Spitze um 203 Hz, im Modell 1,65; **KQ36 a verfehlt**: Spanne / größter / mittlerer Sprung 18,8 / 14,7 / 1,8 → 19,8 / 14,3 / 2,9 LU (ab Taste 41: 16,6 / 13,5 / 2,7) — KQ37 a bleibt. Verworfen: b (erst die Höhen von Abb. 6 als Ziele — die Mittelung der Kurve ist nicht bekannt, ihr Tal zwischen 139 und 203 Hz ist mit ihrer eigenen Dämpfung keine Modensumme), c (leichter Steg 14 g: KQ36 a 18,7 / 12,8 LU, Lage −3,7 % — an die Schwelle statt an die Messung angepasst). Ziel 2 und KQ36 a trägt die Körperdatei nicht (kein Antwortpunkt, keine Saite): sie stehen im Bericht `../modellierung/gezupfte-saite/2026-11-19_S207_spruenge_je_taste.md` §12, nicht im Test.

✅ **KQ44 a** (Patrik S209): **Die Rosetten in den drei Löchern (Abdallah 2026 Abb. 4, 5 a) gehen als Masse am Lochrand in den Bauplan, als Annahme mit Vermerk.** Umsetzung ohne neue Dateifassung: je Loch ein weicher Ring als Leiste (5 mm breit, Mitte 3 mm außerhalb des Lochrands, 10 mm hoch, E 10 MPa, Dichte aus der Masse) — gegen die genaue Massenänderung im Modenraum auf rund 1 % (275,0 gegen 271–276 Hz), über die Netze 450 / 2500 / 5000 Hz stabil. Wirkung: nur die Mode am Lochfeld (302 → 275 Hz), Luft- und Deckenmode ≤ 0,2 %. Nach KQ36 a kostet die Masse rund 2 LU Spanne.

✅ **KQ43 a** (Patrik S209): **Die Lagen werden mit dem Aufnehmer der Messung verglichen (5,8 g fest am Antwortpunkt 3, der Hammer wandert); der Bauplan beschreibt das Instrument ohne ihn.** Gerechnet als Massenänderung im Modenraum (K = diag(ω²), M = I + m φφᵀ, dicht); eine 1-cm-Leiste im Bauplan taugt dafür nicht (die Leisten werden an Quadraturpunkten abgetastet: −13 % statt −5,5 %). Wirkung am Körper: 141,1 → 139,4, 214,1 → 203,4, 274,7 → 274,7, 372,5 → 351,2, 389,2 → 389,1 Hz.

✅ **KQ42 a** (Patrik S209; **fasst KQ10 a neu**): **Lesart der gemessenen Kurve (Abdallah 2026 Abb. 6): 139 Hz ist die Mode der Luft, 203 Hz die erste Deckenmode; die Spitze bei 101 Hz hat im Modell kein Gegenstück (vermutlich Hals oder Schale, die hier starr sind). Gebaut wird Familie R: die Balken reichen bis 2 mm vor den Rand, der Steg trägt Masse und Steife.** Befund der Suche: einzelne Stellgrößen (Dicke, Halt am Rand, Balkenhöhen, Hohlraum, Mündung, Lage der Stegpunkte) erfüllen Ziel 2 und 3 nicht; mit den Balken wie in Abb. 3 gezeichnet (10–16,5 mm vor dem Rand) liegt der Bauch der strahlenden Mode im Lochfeld (Steg 0,10 des Bauchs), mit den Enden am Rand am Steg (0,73 / 0,79); der Abstand muss bei 2 mm bleiben (3 mm: 128 / 197 Hz). Die alte Lesart (101 Hz Luft, 203 Hz Decke) traf die Lagen, hatte aber zwischen 101 und 203 Hz eine gegengleiche Mode ohne Gegenstück in der Messung und die gemessene Spitze bei 139 Hz ohne Mode.

✅ **KQ41 a** (Patrik S208; **ändert Ziel 2 von KQ38 a**): **Die Hauptspitze der Abstrahlung der Oud liegt beim 1,5- bis 2,0-Fachen der Luftmode (Değirmenli 2017 Abb. 7: 1,7; Değirmenli 2023 Abb. 3: 1,5–1,6; Abdallah 2026 am Antwortpunkt 3: 2,0). Die Formen und Güten aus Değirmenli 2023 Abb. 1 prüft die Suche nur als Bericht, nicht als Schwelle.** Befund (Bericht `../modellierung/gezupfte-saite/2026-11-19_S207_spruenge_je_taste.md` §11, Bericht der Werkbank `../modellierung/gezupfte-saite/recherche/2026-11-19_S208_oud_basschor_werkbank.md`, in S208 am Seitenbild gegengelesen): an zwei lauten türkischen Ouds erste Spitze 125–140 Hz, Maximum 170–225 Hz; der zweite und dritte Teilton des Basschors liegen 0 … −8 dB unter dem Maximum unter 300 Hz, im Modell −27 / −18 dB; Modell heute beim 2,7-Fachen. Gemessene Moden der besaiteten Oud 117,7 / 177,8 / 206,0 Hz mit Q 25 / 64 / 15, im Modell 99,9 / 168,6 / 207,8 Hz mit Q 26 / 32 / 35 — Folge der Formen gleich, Lage der Bäuche gegen den Steg am Bild nicht bezifferbar. Grund: ein Ziel schließt die gemessenen Instrumente ein; mit 1,7 als Untergrenze fiele eine von zwei Messungen der Abstrahlung heraus. Pegel je Chor an einer echten Oud ist nicht gefunden (nur in der Dissertation Değirmenli 2018, nicht erreicht); KQ37 a bleibt, der Zug nach D'Addario EJ95A (C2 35,6 N gegen F2-Chor 56,0 N, −3,9 dB) bestätigt die erste Ursache. Verworfen: b (Band 1,7–2,0, Değirmenli 2023 nur im Bericht). Kippt, wenn eine arabische Messung oder die Dissertation 2018 ein Verhältnis über 1,7 belegt, oder wenn eine Fassung nur bei 1,5–1,6 liegt und dort Ziel 1 verfehlt — dann gilt Abdallahs Oud vor den türkischen.

✅ **KQ39 a** (Patrik S208; **ergänzt KQ36 a**): **KQ34 a misst die Harfe so, wie der Kern sie rechnet — mit Mitschwingen nach GZ8 a (Oktaven, Quinten, Quarten der gespielten Saite, die Pedale der übrigen in der Mitte, die gespielte Saite mit ihrem Pedal), am Prüfkörper mit 16 Hörorten.** Probe `../modellierung/gezupfte-saite/proben/2026-11-19_S208_harfe_mitschwingen_16.py` (rund 50 s je Taste, 67 Tasten rund 1 h). Heute: Spanne / größter / mittlerer Sprung 20,9 / 13,3 (44 / 47) / 3,1 LU (eine Saite allein 20,0 / 12,8 (43 / 47) / 3,0). Grund: die Schwelle gilt für den Ton, der erklingt, und die Aufnahmen tragen alle Saiten frei; das Mitschwingen ändert einzelne Tasten bis 2 LU (Bericht S207 §10). Verworfen: b (eine Saite allein, das Mitschwingen erst am gebauten Kern in 34k-7). Kippt, wenn eine Suche viele Läufe hintereinander braucht — dann sucht sie mit einer Saite und prüft jede gewählte Fassung mit Mitschwingen.

✅ **KQ40 a** (Patrik S208; **erweitert KQ31-2 a**): **Der Harfenkörper bekommt zwei weitere Ziele — die Lage von S(1,1)− und S(1,1)+ gegen Bell in der Harfe ohne Saiten (170 / 216 Hz) auf 7 %, und die Abstrahlung an den Saiten 33–22 gegen Bell 1988 Abb. 7.23 (Schalldruck an der Öse bei der Frequenz der Saite, besaitete Harfe, Bezug Saite 26) auf 6 dB wie KQ19 a; Le Carrou, Gautier & Foltête 2007 Abb. 7 als Bericht. Danach wird die Ursache im Bauplan gesucht (Luftraum, Halt am Rand, Last aller 46 Saiten an den Ösen), mit Fable (Merkmal 3); dann Körper neu, KQ31-2 a und KQ34 a nach KQ39 a neu messen.** Heute: S(1,1)− 134 Hz (−21 %), S(1,1)+ 198 Hz (−8 %); an den Saiten 33–22 halten 4 von 12 (Modell − Bell −9,6 / −6,6 / +5,3 / +16,3 / +14,8 / +10,7 / −0,9 / 0 / +19,7 / +4,6 / −8,9 / −7,1 dB; Probe `…/proben/2026-11-19_S208_harfe_gegen_bell_723.py`, Bell und Le Carrou in S208 am Seitenbild gelesen). Grund: die Abweichung ist an zwei Harfen gemessen und betrifft ein Band (125–260 Hz, Tasten 45–62), nicht eine Taste; die Kraft der Metallsaiten ist es nicht (gegen die Darmsaiten 52–56 liegt das Metallregister im Modell 4,5 LU leiser, in der Aufnahme 1,6 LU lauter). Verworfen: b (bekannte Abweichung 13,3 / 3,1 LU im Test, Körper bleibt), die Güte der Mode S(1,2) senken (besaitet gemessen Q 32, Modell 34 — eine Anpassung gegen die Messung). Kippt auf b, wenn die Suche keinen Bauplan findet, der die zwei Ziele zusammen mit KQ31-2 a hält; dann bleibt die beste Fassung mit ihren Werten als bekannte Abweichung.

✅ **KQ38 a** (Patrik S207; **erweitert das Ziel von KQ10 a**): **Der Bauplan der Oud bekommt zwei weitere Ziele — am Antwortpunkt 3 von Abdallah ist die Spitze um 203 Hz die stärkste unter 400 Hz (gemessen +7 dB über 280 Hz), und die Hauptspitze der Abstrahlung liegt beim 1,7- bis 2,0-Fachen der Luftmode (Değirmenli 2017 Abb. 7: 1,7) — und wird über die benannten Annahmen neu gesucht (Deckendicke auch als Verlauf, Balkenenden, Stegleiste, Hohlraum, Rand). Die Suche beginnt, wenn der Bericht zu Auftrag `2026-11-19_35_oud_basschor_einzeltoene` gegengelesen ist; bringt er Formen oder eine Stegadmittanz einer arabischen Oud, kommen sie als Ziele dazu.** Befund (Bericht S207 §8, Bild `../modellierung/gezupfte-saite/proben/2026-11-19_S207_oud_formen.png`): die gleichsinnige Deckenmode 208,8 Hz hat ihren Bauch im mittleren Feld (y 19,5 cm, zwischen Balken 2 und 3) und am Steg 28 % ihres größten Werts; den Steg trägt die Mode 270 Hz (91 %). Am Antwortpunkt 3 rechnete S196 209 Hz 13 dB unter 276 Hz, gemessen liegt 203 Hz 7 dB über 280 Hz — rund 20 dB Abstand an dieser Größe; keine der in S196 gerechneten Fassungen (Decke 1,3–1,6 mm, Balken wie gezeichnet oder am Rand) macht die Spitze um 200 Hz zur stärksten. Der Bauplan trifft die Lagen (KQ10 a) und verfehlt, welche Mode der Steg treibt; der Basschor verliert dadurch Abstrahlung bei 130–250 Hz. Gemessene Formen gibt es in keiner der drei Quellen. Verworfen: b (sofort neu suchen: ein zweimal neu gefasster Bauplan zieht zweimal Körper, Test, Lautheit je Taste und Loops nach), c (Höhen als bekannte Abweichung: an zwei Messungen belegt und am Ton messbar). Kippt zu b, wenn der Bericht nichts zu Formen und Admittanz bringt.

✅ **KQ35 a** (Patrik S203): **Der Gitarrenkörper über 2,2 kHz und die zweite Stegrichtung werden an Elie gesetzt — ein eigener Schritt in 34k-6 vor 34k-7, mit Fable (Merkmal 2): die Dichte über 2,2 kHz nach Elie 2011 (Gitarre vom Gitarrenbauer, 0,022–0,029 / Hz; die gefitteten Moden bleiben, gezogene füllen die Lücke, gestellt am Terzpegel von g34), die Richtung je Mode nach Elies Messung (Kreuzterm je Band −9 … −19 dB, an T1 −15 dB) statt nach Scherrer; danach Körper neu, Lautheit je Taste, Sprünge (KQ34), Abklingen je Teilton (KQ32) und Stegkurven gegen Mores neu gemessen; die Wirkung auf alle Zielgrößen ist der erste Teil des Schritts.** Befund (S203): die Körperdatei hat in 2,5–5 kHz 26 Moden (0,0104 / Hz aus ESPRIT an g34) und setzt diese Dichte statistisch bis 20 kHz fort; Elie misst 0,019–0,029 / Hz und nennt fehlende Moden an Knotenlinien. Der Prüfstand nimmt tan θ = 0,03 (f / 200 Hz)^1,27 (Scherrer, Annahme): an T1 Yzy − Yzz −29 dB, Yyy − Yzz −58 dB gegen Elie −15,4 / −22,5 dB. Verworfen: b (beides als bekannte Abweichung). Kippt, wenn das Auffüllen die Stegkurven gegen Mores über 2,2 kHz verschlechtert (heute 2,2–2,8 dB) — dann nur die Richtung neu. Ohne Entscheid: Hörort 10 cm gegen 1 m bleibt offen — die TU-Gitarre (Kohno, 1,05 m, ohne Raum) ist um T1 5,9 LU lauter als ihr Mittel, das Modell flach; Mores g20 sagt das Gegenteil (T1 gegen A0 im Modell 10 dB zu stark); zwei fremde Gitarren widersprechen sich (`../modellierung/gezupfte-saite/proben/2026-11-17_S203_gitarre_form_gegen_tu.py`).

**Befund zu KQ35 a, erster Teil (S205, Bericht [../modellierung/gezupfte-saite/2026-11-18_S205_gitarre_kq35.md](../modellierung/gezupfte-saite/2026-11-18_S205_gitarre_kq35.md), Probe `../modellierung/gezupfte-saite/proben/2026-11-18_S205_gitarre_kq35.py`):** **Dichte:** aufgefüllt auf 0,027 / 0,026 / 0,0235 / Hz (2,2–3 / 3–4 / 4–5 kHz, 34–44 gezogene Moden zu den 31 gefitteten) und 0,0215 / Hz ab 5 kHz; die gezogenen Moden tragen am Steg einen um 9–13 dB kleineren Formwert² (die Moden, die ESPRIT verfehlt, sind die an den Messpunkten schwachen), ihre Abstrahlung ist je Band am Terzpegel gestellt (−8,7 / −29,7 / +0,4 dB gegen die gefitteten — in 3–4 kHz lässt die Messung keinen Platz). Stegkurven gegen Mores 2,5–5 kHz 2,60 statt 2,72 dB: der Kipppunkt greift nicht. Am Ton ändert das Auffüllen nichts Messbares (Lautheit ≤ 0,4 LU, Abfall ≤ 0,9 dB/s). **Richtung:** die Annahme nach Scherrer liegt über 1 kHz schon bei Elie (1–4 kHz −10,3 / −17,3 gegen −12,9 / −15,6 dB), unter 500 Hz 12–14 dB (Kreuzterm) und 15–31 dB (Yyy) zu tief. Mit |tan θ| je Band aus dem Kreuzterm stimmt der Kreuzterm auf 0–5 dB, Yyy liegt 5–17 dB zu tief (ein Winkel je Mode); mit zusätzlichen Moden nur parallel zur Decke stimmen beide auf 1–5 dB (Zahl, Lage, Dämpfung dieser Moden angenommen). Wirkung: Lautheit ≤ 1,1 LU, Spanne 12,7–12,9 LU, mittlerer Sprung 1,6–1,8 LU; das Abklingen ändert sich an 8–14 von 44 Tasten um mehr als 2 dB/s (bis +6,6 früh an Taste 47, +9,5 spät an Taste 48). Der größte Sprung liegt mit zwei Polarisationen bei 12,3 LU (heute) und 12,7 LU (nach Elie), über der Schwelle 12 LU von KQ34 a (Tasten 68 / 71). Der Körper im Repo ist unverändert. Entschieden mit KQ35-1 a und KQ35-2 a.

✅ **KQ35-1 a** (Patrik S205): **Der Körper der Gitarre bekommt je Mode |tan θ| aus dem Kreuzterm des Bands nach Elie 2012 Abb. 3.17 (Vorzeichen gezogen; unter 150 Hz die Werte von 150–300 Hz, über 4 kHz die von 1–4 kHz — Annahme) und dazu je Mode eine zweite, die den Steg nur parallel zur Decke bewegt: auf halbem Weg zur nächsten Mode, Dämpfung wie die Mode, ohne Abstrahlung, Formwert so, dass Yyy im Band stimmt.** Belegkraft: Kreuzterm und Yyy je Band gemessen (eine Gitarre, Yamaha CG131S, eine Saite, 183 Hz–4 kHz); Zahl, Lage und Dämpfung der Moden parallel zur Decke angenommen, im Körper vermerkt. Damit an der Saite 1 Kreuzterm auf 0–5 dB, Yyy auf 1–5 dB. Verworfen: b (nur |tan θ| je Band: Yyy 5–17 dB zu tief), c (Scherrer lassen: unter 500 Hz 12–31 dB daneben). Kippt zu b, wenn die doppelte Zahl der Stegmoden im Zeitbereichs-Kandidaten die Rechenzeit sprengt (nicht gemessen) oder eine Messung des Abklingens je Polarisation zeigt, dass Yyy für den Ton nicht zählt.

✅ **KQ35-2 a** (Patrik S205; **ändert das Format der Körperdatei**): **Die Richtung am Steg steht in der Körperdatei — je Mode ein Feld (Winkel gegen die Senkrechte), immer geschrieben; der statistische Teil trägt den Wert für die gezogenen Moden; neue Fassung der `.lvinstbody`. Körper aus einem Bauplan schreiben 0; `make_guitar.py` schreibt die Werte mit Quelle in die Fit-Beschreibung.** Grund: die Richtung ist eine Eigenschaft des Körpers und steht neben Formwert und Dämpfung derselben Mode; Kern und Prüfstand lesen dieselbe Stelle. Verworfen: b (Tafel je Instrument in den Vorgaben des Kerns). Bau: mit dem neuen Körper der Gitarre in einem Zug — `make_guitar.py` (Auffüllen nach dem Befund oben, Richtung, `kFitVersion` 4), neue Fassung der Körperdatei, alle Körper neu geschrieben, Wächter.

✅ **UL1 a** (Patrik S204): **Für Teiltonlage und Abklingen des Umlaufs zählt jeder Teilton bis 20 kHz, dessen Abklingrate am starren Steg höchstens 100 1/s beträgt (T60 mindestens 69 ms).** Die Grenze ist eine Setzung (aus Bericht 11 der Research-Werkbank), bis eine Quelle zur Hörbarkeit kurz klingender Teiltöne gelesen ist. Gerechnet über 295 Tasten (`../modellierung/gezupfte-saite/proben/2026-11-17_S204_dispersion_biquads.txt` und `…_jeder_teilton.txt`): mit dieser Zählung alle zählenden Teiltöne an 279 Tasten in 3 Cent, an 290 in 10 Cent, das Abklingen an 294 in der Schwelle; zählt jeder Teilton bis 20 kHz, sind es 240 / 284 Tasten, bis 160 Biquads, und an 14 Tasten fällt das Abklingen aus der Schwelle (schmale Pole). Verworfen: b (jeder Teilton bis 20 kHz), c (Teiltöne 1–12: am Cembalo blieben über 200 klingende Teiltöne ungeprüft). Kippt, wenn eine Quelle zeigt, dass die Lage so kurz klingender Teiltöne hörbar ist, oder wenn eine bessere Anpassung b ohne die Ausfälle erreicht.

✅ **UL2 a** (Patrik S204): **Der Umlauf des Kerns trifft den Umlauf des Prüfstands je zählendem Teilton (UL1 a): Lage ±3 Cent, Grundton ±0,1 Cent; Abklingzeit im Faktor 0,7923 … 1,4309 (HW1 a, auf den einzelnen Teilton übertragen — Abklingrate −30,1 … +26,2 %). Tasten, die das nicht erreichen, stehen mit Wert und Grund in einer Liste der Ausnahmen.** Belegkraft: das Abklingen aus Tolonen & Järveläinen 2000 Tab. 6 (gemessen am ganzen Ton, auf den Teilton übertragen); für die Lage einzelner Teiltöne ist **keine Hörschwelle an einer Quelle belegt** (Järveläinen, Välimäki & Karjalainen 2001, ARLO 2(3), nicht erreicht) — 3 Cent sind die sichere Seite und an 279 Tasten erreicht. Verworfen: b (±10 Cent: 290 statt 279 Tasten ohne Ausnahme, benennt 11 Tasten nur um). Kippt, wenn die Quelle deutlich weitere Schwellen belegt und die Ketten am Cembalo-Bass (bis 119 Biquads) die Rechenzeit sprengen.

✅ **UL3 a** (Patrik S204; **der Verlust seit VF1 a direkt angepasst, die Kette sucht seit CE1 a bis 0,3 Cent**; **ersetzt den Pol 1. Ordnung des heutigen Kerns und die Optionen aus den Berichten 11 §8 und 21 §4**): **Der Umlauf-Filter ist eine Tafel je Taste, vorab gerechnet. Verlust: Vorgabe nach Bank & Välimäki 2003 ohne Glättung und ohne Hochfrequenz-Vorgabe, unter f₁ der Wert bei f₁; Gewicht des relativen Fehlers 1 / (g ln g)²; Nenner aus dem Gleichungsfehler, Zähler mit Nebenbedingung |H| ≤ 1; Ordnung 8, an Tasten mit zu wenig Teiltönen 4 oder 2. Steifheit: Kette von Biquad-Allpässen, Start nach Abel & Smith an der Zielphase, danach Anpassung an die zählenden Teiltöne mit begrenztem Polradius; die kleinste Zahl, die UL2 a hält. Stimmung: Thiran 1. Ordnung, am Grundton nachgestimmt (seit UL3-1 a: Thiran 5. Ordnung). Vor dem Bau wird der Verlauf der Beiwerte längs der Bünde für Bend und Slide geprüft.** Herleitung des Gewichts: τ = −1 / (f₀ ln g), also d ln τ = −dg / (g ln g) — die Quelle minimiert den Fehler in Sekunden, die Hörschwelle ist ein Faktor. Abweichungen von der Quelle: die Glättung ist für streuende Messwerte gedacht (S. 20, VII), unser Ziel ist glatt; die Überblendung der letzten fünf Sollpunkte in einen Ein-Pol ändert dort das Ziel und war die Ursache der Fehler an den obersten Teiltönen (mit ihr 50–70 %, ohne sie 1–6 % bei Ordnung 8). Zahlen (`…_S204_umlauf_umfang.txt`, starrer Steg): Verlust Ordnung 8 an allen 287 damit rechenbaren Tasten jeder Teilton bis 21,6 kHz in der Schwelle, größter Fehler 3,0 % Gitarre, 15 % Harfe, 5,7 % Cembalo, 12 % Laute, 2,9 % Oud; Steifheit: Biquads je Taste im Median 4 (Gitarre, Harfe, Laute), 7,5 (Oud), 12 (Cembalo), höchstens 119 (Cembalo 29); 32 gleiche Allpässe halten 10 Cent nur an 103 Tasten. Über 10 Cent bleiben Harfe 101–103 (21–28 Cent) und Cembalo 88 / 89 (10–11 Cent) — offen. Verworfen: b (32 gleiche Allpässe, ein Wert je Taste). Kippt für die gegriffenen Instrumente, wenn die Beiwerte der Kette längs der Bünde springen und sich nicht glätten lassen — dann eine gebundene Anpassung über alle Bünde einer Saite.

✅ **UL3-1 a** (Patrik S205; **ersetzt in UL3 a „Thiran 1. Ordnung“ und legt die gebundene Anpassung fest**): **Der gebrochene Verzug läuft über einen Thiran-Allpass 5. Ordnung, Verzug in [4,5 ; 5,5), am Grundton nachgestimmt. An den gegriffenen Instrumenten (Gitarre, Laute, Oud) wird die Kette je Saite gebunden angepasst: logit(Radius) und logit(Winkel) jedes Biquads als Polynom 3. Grades in der Lage längs der Saite, Stützstellen an den Bünden und auf halbem Weg, Beiwerte ab Grad 1 gedämpft; der Verlustfilter wird zwischen Nachbarbünden gemittelt (seit VF1 a ebenfalls als Polynom 3. Grades in der Lage).** Befund: die Reste aus S204 (Saite 1: 9–19 Cent, Saiten 4–2: 3,6–4,5 Cent) kommen vom Glied, nicht von der Kette — zwischen zwei Bünden ändert sich der Umlauf um mehrere Takte, der Bruchteil durchläuft seinen Bereich mehrfach, und Thiran 1 verschiebt die obersten zählenden Teiltöne je nach Bruchteil (halbe Streuung an Saite 1, Bund 19: 7,0 Cent; Thiran 3: 2,1; Thiran 4: 1,2 — `../modellierung/gezupfte-saite/proben/2026-11-18_S205_verzug_glied_boden.*`); eine längs der Saite glatte Kette gleicht das nicht aus. Die Ausreißer zwischen den Bünden (S204: 110 / 23 Cent; an der Laute 10 Cent, ein überzähliges Biquad kippt zwischen zwei Stützstellen um) beseitigen die Stützstellen auf halbem Weg und die Dämpfung (0,05 Cent je Einheit). Zahlen (`…/2026-11-18_S205_gebunden_stuetzstellen*`; geprüft an Bünden, auf halbem Weg und an sechs Stellen je Bund, die die Anpassung nicht kennt; größter Fehler der zählenden Teiltöne in Cent, Thiran 1 / 3 / 4 / 5): Gitarre Saite 6 1,7 / 0,3 / 0,3 / 0,3; 5 4,0 / 0,5 / 0,4 / 0,4; 4 7,0 / 1,9 / 1,3 / 0,6; 3 3,7 / 0,3 / 0,2 / 0,2; 2 7,0 / 1,4 / 0,5 / 0,3; 1 24,8 / 4,9 / 3,0 / 2,7; Oud über alle Chöre 4,4 / 0,8 / 0,5 / 0,5; Laute Chöre 1.2 bis 6 ≤ 2,1 / ≤ 0,7 / ≤ 0,7 / ≤ 0,7, Chor 7 12,7 / 4,1 / 3,4 / 2,0. Abklingen mit Thiran 3 bis 5 an diesen Saiten überall in der Schwelle; Lagrange 5 hält die Lage (Saite 1: 0,9 Cent), sein Betrag wirft das Abklingen aber aus der Schwelle (Saite 1: 113 von 153 Stellen, bis 123 %). Annahme: Laute und Oud über die Lagen 0–12. Verworfen: b (Thiran 4: Saite 1 an der Schwelle, Laute Chor 7 darüber), c (Thiran 3 mit zwei Ausnahmen), d (Thiran 1 mit einer Kette, die auch vom Bruchteil abhängt — nicht gerechnet). Laute Chor 1.1 (73 Hz: 8,5–11,6 Cent bei jedem Glied, Abklingen an 4 von 97 Stellen außerhalb) und Chor 8.1 (zählend bis 19,7 kHz: auch mit Thiran 5 10,5 Cent) siehe „UL3-1 a nachgeschärft“; nicht gerechnet ist die Rechenzeit je Glied. **Kipppunkt geprüft (S205)** — das Einschwingen des Glieds, wenn der ganzzahlige Verzug im Slide umspringt, im Zeitbereich (`…/2026-11-18_S205_slide_einschwingen.*`; Gitarre Saiten 1, 4, 6, Bund 5 → 7 → 5 mit 50 und 10 ms je Halbton, 22 / 50 / 84 Sprünge; Kette und Verlust jeden Takt aus der Lage, Direktform 1, das Glied ohne Korrektur beim Sprung): die Störung je Sprung (Ausgang des Glieds gegen ein eingeschwungenes Glied am selben Eingang, ganzes Band, größter 1-ms-Wert gegen das Signal) liegt mit Thiran 5 bei −95 / −83 / −83 dB (50 ms je Halbton) und −80 / −67 / −67 dB (10 ms), mit Thiran 1 bei −75 / −72 / −74 und −75 / −64 / −67 dB — **die höhere Ordnung schwingt nicht schlechter ein, bei 50 ms je Halbton um 9–20 dB besser** (die Beiwerte springen an den Rändern ihres Bereichs weniger weit). Zwei überblendete Glieder (jedes mit Gewicht 0, wenn sein Verzug springt) senken die Störung im Band über den zählenden Teiltönen um weitere 2–16 dB und sind nicht nötig. Der Pegel nach dem Slide liegt bei jedem Glied 0,05–0,24 dB unter dem Ton ohne Slide. Der Kipppunkt greift nicht; d wird nicht nachgerechnet. Ohne Quelle: eine Hörschwelle für diese Störung — −64 dB und tiefer unter dem gleichzeitig klingenden Ton ist eine Einschätzung, keine Messung. Nicht gerechnet: Laute und Oud, andere Lagen, der Ton mit Körper.

**UL3-1 a nachgeschärft (S205)** — die zwei offenen Lautensaiten (`../modellierung/gezupfte-saite/proben/2026-11-18_S205_laute_je_teilton.py`, `…_verlust_entwurfsstellen.*`, `…_gebunden_stuetzstellen_*_rand_verlust_halb.txt`). **Chor 1.1** hatte zwei Ursachen: (1) nur der oberste zählende Teilton lag daneben (8,5 Cent bei einer Abklingrate knapp unter 100 1/s) — die Anpassung endete genau dort und lief darüber frei weg; (2) das Abklingen fiel nur zwischen Bund 10 und 11 heraus (bis +40 % am Grundton), weil dort zwei sehr verschiedene Verlustfilter gemittelt wurden (größter Polradius 0,960 gegen 0,9955). **Chor 8.1** verfehlt nur an Teiltönen über 16 kHz (bis 16 kHz ausgewertet höchstens 2,5 Cent, bis 17 kHz 3,6, bis 19 kHz 5,5, alle 10,3); Thiran 7 und 9 helfen kaum (8,4 / 7,3 Cent). Dazu ein Befund zur Anpassung selbst: sie endet je nach Startwert und Dämpfung in verschiedenen Nebenminima — Chor 1.1 lag in drei Läufen bei 2,3 / 0,4 / 8,8 Cent, Chor 2.1 bei 6,1 / 0,2 Cent; eine Zugabe bis zur doppelten Grenze brach an Gitarre Saite 5 ab. **Für die gebundene Anpassung gilt deshalb (Ergänzung zu UL3-1 a, keine neue Option):** (a) angepasst wird an den Teiltönen bis zur 1,5-fachen Grenze von UL1 a (die Zugabe nur bis 19,5 kHz), gezählt wird weiter bis 100 1/s; (b) der Verlustfilter wird an den Bünden und auf halbem Weg entworfen und dazwischen gemittelt; (c) je Saite vier Anpassungen (Startwert nach Abel & Smith bis zur 1,02- oder 1,3-fachen Grenze, Dämpfung 0,05 oder 0,1), es zählt die mit dem kleinsten größten Fehler an Bünden, halben und Achtel-Stellen; (d) geprüft wird an Stellen, die weder Anpassung noch Auswahl kennen (ungerade Sechzehntel). Damit, Thiran 5, Grad 3, größter Fehler an den fremden Stellen: Gitarre Saiten 6–1 0,06 / 0,09 / 0,45 / 0,12 / 0,23 / 1,59 Cent; Laute Chor 1.1 0,37, Chöre 1.2–6 ≤ 0,27, Chor 7 2,22 Cent; Oud ≤ 0,17 Cent; Abklingen überall in der Schwelle (größter Fehler 12,1 % an Laute Chor 1.1). **Liste der Ausnahmen nach UL2 a (angelegt S205, Patrik):** Laute Chor 8.1 (G4, Lagen 0–12) — Lage bis 12,2 Cent an Teiltönen über 16 kHz (Abklingen in der Schwelle, 21,9 %); Grund: zählende Teiltöne bis 19,7 kHz, das Glied für den gebrochenen Verzug trägt nahe der halben Abtastrate nicht. Sonst keine: **die Tafel je Taste für Harfe und Cembalo ist über den ganzen Umfang neu gerechnet (S205, starrer Steg; `../modellierung/gezupfte-saite/proben/2026-11-18_S205_tafel_je_taste*`)** — das Glied steht mit in der Anpassung (wie in der Probe zu kurzen Umläufen aus S204), Thiran 5, angepasst bis zur 1,5-fachen Grenze, Starts nach Abel & Smith und bei bis zu vier Biquads zehn zufällige: **Harfe 80 von 80 Tasten** in 3 Cent und mit dem Abklingen in der Schwelle (größter Fehler 2,99 Cent, 15,0 %; Biquads im Median 3, höchstens 21), **Cembalo 61 von 61** (2,99 Cent, 5,7 %; Median 7, höchstens 99; die Tasten 72, 73 und 89 brauchen 8 Biquads statt 4). Die Ausnahmen aus UL3 a (Harfe 101–103 mit 21–28 Cent, Cembalo 88 / 89) entfallen; ein Glied niedrigerer Ordnung an den höchsten Tasten ist nicht nötig (Harfe 104: Umlauf 14,4 Takte, ein Biquad, 2,0 Cent). **Mit Körper (S205, `…/2026-11-18_S205_tafel_mit_koerper*`, Rahmen und Tasten wie S204, gegen den genauen Umlauf):** Cembalo (11 Tasten, dazu 76) Lautheit höchstens 0,14 LU, Pegel 1–2 s 0,16 dB, Teiltöne 1–12 0,4 Cent, Abfall früh → spät 0,9 dB (S204: 0,36 LU / 0,13 dB / 1,4 Cent / 3,9 dB) — **Cembalo 71 und 76 sind damit erledigt** (71: Abfall 0,9 statt 3,9 dB, der Rest am 10. Teilton bei −72 dB; 76: 0,6 dB, am starren Steg Abklingen 1,9 %). Harfe (14 Tasten) Lautheit 0,01 LU, Pegel 0,60 dB (Taste 48, wie S204), Teiltöne 1–12 höchstens 2,8 Cent (Taste 84; S204: 1,7), Abfall 3,0 dB an Taste 26 — dort nur der 12. Teilton (450 Hz), der auf einer Körpermode sitzt, in 0,4 s um 49 dB fällt und spät bei −80 statt −85 dB liegt; die Teiltöne 1–11 weichen höchstens 0,06 dB ab. Kein Befund gegen die Tafel.

**UL3 a geprüft (S204)** — drei Proben unter `../modellierung/gezupfte-saite/proben/2026-11-17_S204_*`. (1) **Längs der Bünde** (`…_verlauf_buende`, sechs Gitarrensaiten, Bünde 0–19, Probe auf halbem Weg zwischen den Bünden): je Bund einzeln angepasste Ketten springen (Beiwerte gemittelt: bis 93 Cent); **der Kipppunkt von UL3 a greift — die Kette wird je Saite gebunden angepasst**: logit(Radius) und logit(Winkel) jedes Biquads als Polynom in x = Bund / 19, alle Bünde gemeinsam. Damit an den Saiten 6–2 an den Bünden und dazwischen höchstens 1,3 / 2,3 / 4,5 / 3,6 / 3,6 Cent (Grad 2 oder 3, 8–15 Biquads, 48–120 Zahlen je Saite); einzelne Ausreißer zwischen den Bünden (Saite 3 Grad 3: 110 Cent nach Bund 0, Saite 2 Grad 2: 23 Cent) — die Anpassung braucht Stützstellen auch zwischen den Bünden. Saite 1 bleibt bei 9–19 Cent (kurzer Umlauf, siehe (2)). Der Verlustfilter lässt sich zwischen Nachbarbünden mitteln (b und a direkt): Abklingen an allen Stellen in der Schwelle, Betrag ≤ 1. (2) **Kurzer Umlauf** (`…_kurzer_umlauf`, Harfe 96–104, Cembalo 83–89, Gitarre Saite 1 Bund 12 / 17): wird das Thiran-Glied mit angepasst, der ganzzahlige Verzug mit gesucht (er entscheidet: 0 bis 60 Cent je nach Wahl) und von 40 Startwerten aus gerechnet, liegen alle zwölf Tasten mit 3–4 Biquads unter 1 Cent, das Abklingen in der Schwelle — die Ausnahmen aus UL3 a entfallen an diesen Tasten; über den ganzen Umfang ist diese Fassung noch nicht gerechnet. (3) **Mit Körper** (`…_umlauf_mit_koerper`, Rahmen und Tasten wie S200, gegen den genauen Umlauf): Lautheit höchstens 0,01 LU (Gitarre, Harfe) und 0,36 LU (Cembalo 89; 71: 0,34), Teiltöne 1–12 höchstens 1,3 / 1,4 / 1,7 Cent, Pegel 1–2 s höchstens 0,16 / 0,13 / 0,60 dB (Harfe 48), Abfall früh → spät höchstens 0,4 / 3,9 (Cembalo 71) / 0,6 dB; der Pol 1. Ordnung liegt bei 1,66 LU, 50 Cent, 31 dB. Offen: Cembalo 71 und 76 (Abfall 3,9 dB; Abklingen an 76 außerhalb der Schwelle — vermutlich schmale Pole), die gebundene Anpassung mit Stützstellen zwischen den Bünden und für Saite 1, Laute und Oud, der Lauf der Fassung (2) über alle Tasten, Slide schneller als ein Halbton in 50 ms.

**Dokument der Herleitung (S205)** — [../modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md](../modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md): der Rechenweg des Kerns vom Zupf bis zum Hörort mit Gleichung, Wert, Belegkraft und Probe je Schritt, der Stand der Zielgrößen und die offenen Stellen vor 34k-7 (§12 dort); es ordnet die Entscheide dieses Abschnitts und entscheidet selbst nichts.

**Prüfstand 34k-6 (S199)** — `../modellierung/gezupfte-saite/proben/2026-11-15_S199_pruefstand_zupf.py`: der Ton einer Note geschlossen je Frequenz (steife Saite mit Dämpfung nach Valette, Zupf als Auslenkung und Loslassen mit Fingerbreite, Punktadmittanz und Abstrahlung aus der Körperdatei, Momentary-Maximum nach BS.1770); der Bezug, an dem der Kern in 34k-7 gemessen wird.

**KQ26 a gebaut (S199)** — `make_guitar.py` Schritt 6 (Statistik; `drag` mit SplitMix64, Rayleigh, Box-Muller nachgebaut), `FIT_VERSION` 2: α(f) = 0,0105 · f + 147 1/s (gemessen 177 / 164 / 203 / 211 / 211 / 231 / 247 1/s bei 2,5 … 10 kHz, das Gesetz 173 … 253), Dichte 0,0104 Moden je Hz, 161 gezogene Moden; Terzpegel 6,3 / 8 / 10 kHz `left` −0,36 / +1,20 / −0,84 dB, `right` −1,36 / +1,09 / +0,27 dB. Die 75 gefitteten Moden sind unverändert (Feld für Feld verglichen). Der Wächter prüft, dass die im Skript gezogenen Moden die von `drag` sind (Zahl, die ersten drei, die letzte).

Danach **Rest von Stufe 31 auf der Bibliothek** (IK2-7 a): 31f, 31g (Bedienung nach 34a), 31e mit dem Clip-Weg, 31h.
Ketten (3, 7, 8, 9) und Clips (11, Mitschwingen) als eigene spätere Stufen (Z1 a).

*(Überholt S182, LP2 b: IC ist aufgelöst, es gibt kein Paket für IC.)* ✅ **TP1 a** (Patrik S173): **Paket als Fassung im IC-Repo.** LumiViz baut je Fassung der Bibliotheken
`package_<name>` (Quellen, CMake-Beschreibung, Schalter nach E1 a, SHA-256; §5a Punkte 2 und 3); Patrik legt es unter
`rechnung/externals/<name>/<version>/` ins IC-Repo und committet es, wie IC heute pocketfft und doctest führt; das
IC-CMake bindet es ein, die Cloud sieht es im eigenen Repo. Geändert wird es in IC nie, ein Test dort prüft die
Prüfsumme. Neue Kerne (Klassen 3, 6, 7, 8, 9, 11) entstehen in IC als Werkstatt-Code gegen `ToneCore` und kommen über eine
Übernahme mit Journal nach LumiViz (Muster IK2-2 a). Verworfen: b (Abruf aus einem LumiViz-Release — Zugang einer
Cloud-Sitzung auf ein zweites privates Repo ungeprüft), c (Kern-Arbeit nur lokal — die Cloud baute keine Kerne mehr,
gegen Z3 a). Kippt auf b, wenn eine Cloud-Probe zeigt, dass eine Sitzung das LumiViz-Repo lesen kann; auf c, wenn keine
Cloud-Sitzungen für Kerne mehr gewollt sind.

**Teilplan 34m** (S246, Zuschnitt nach IK2-2 a, IK2-8 a, IK2-10 a, IK2-11 a, SK4 a, LR1 a–LR6 a; Nummern fest). Gefunden
(Befunde [2026-12-06_S245_befund_ic_vorlage.md](../modellierung/lippe-rohr/2026-12-06_S245_befund_ic_vorlage.md) am Ton
der Vorlage und [2026-12-06_S246_gegenproben_vor_teilplan.md](../modellierung/lippe-rohr/2026-12-06_S246_gegenproben_vor_teilplan.md)
an der genauen Eingangsimpedanz; Bau gleich IC `abdruck_msvc.txt`): Die Bohrung ist passiv (|R| ≤ 0,9995), das Filter der
Schleife nicht (Alphorn 1,09) — beim Alphorn enthält der „Rest“ das ganze Horn, die Schleife stellt an den Spitzen 1–5 nur
20–60 % der Impedanz dar, und das Alphorn spricht auch an seinen Naturtönen 2–9 nicht an. Die Lippe der Vorlage (µ 1,3
kg/m²) ist siebenmal leichter als Mattéoli u. a. 2021 Tab. 1 (9,1 kg/m²); an der Posaune liegt die Schwelle unten mehr als
zehnmal unter der gemessenen. Posaune und Trompete fehlt das Mundstück als Engstelle: mit der Trompete nach Soares als
Abschnitte spannt die Schwelle über die Spitzen 2–8 den Faktor 11 statt 77 — die Hauptursache der 45,5 / 29,2 LU über den
Umfang und der stummen oberen Ränder. Das NaN ist die Folgekette aus fehlender Schwelle, 18 200 Pa und einer Lippe, die
auf 38 mm öffnet. Die Bohrung des Alphorns nach den Quellen wird auf Fis gestimmt 3,45 m lang (Hersteller 3,40–3,47 m).
Nicht geklärt: warum der Zeitschritt am Alphorn an den Spitzen 6–9 nicht anspricht.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34m-1 | Beleg aus der Vorlage: Programm mit Baubefehl unter `docs/modellierung/anbindung-ic/` (Muster `abdruck_zunge.bat`), `werte/blech_ic.txt` — je Instrument tief / mitte / hoch bei Expression 0 / 0,5 / 1 (nicht endliche Töne als Marke, nicht als Abdruck), Vibrato, Bend, Kette, Fall, Doit, Growl, die drei Dämpfer, Wah-Wah, die Bezüge, die Kurven aus `Tuning.inc` | die drei IC-Abdrücke gleich `abdruck_msvc.txt` |
| 34m-2 | Kern `lipReed` (Name nach dem Verfahren, IK2-8 a) unter `InstrumentModels/blech/` (`lumi::core_models::brass`): `Brass.cpp`, `Defaults.cpp`, dazu `Tube` und `Rohrschleife` nach `gemeinsam/`, per Skript (Anker je genau einmal); das Messen zieht aus dem Kern (IK2-2 a); Tafel (*Keys*, *Bore*, *Mouthpiece*, *Lip*, *Blowing*, *Mutes*, *Tunable*, *Output*); Bezug über `normalize` (IK2-10 a) an einem Ton, der klingt; Kette über `ChainNote`; Adapter Rechenweg Note wie IC (feste Werte am Beginn) | alle Abdrücke aus 34m-1 Bit für Bit unter Release-clang und Testing-MSVC; die IC-Fälle aus `test_blech` grün |
| 34m-3 | Stimmer `lipReed` in `InstrumentMeasure/BrassTuning` (Lippe je Note an drei Stärken, Zuglage bzw. Griff, Schwelle; IK2-11 a), auf `parallelPer`, Dauer gemessen | Kurven Bit für Bit gleich IC `voice` unter MSVC (zweiter Beleg `abdruck_blech_stimme.cpp`, `werte/blech_stimmung_ic.txt`; BS1 a) für alle drei; gegen `Tuning.inc` höchstens 1e-7 relativ, gleiche Schwellen, als Meldung; Wächter Stimmung rot bei absichtlich veralteten Werten |
| 34m-4 | Prüfstand Anblasschwelle: die lineare Stabilitätsanalyse aus `proben/2026-12-06_S246_schwelle_linear.cpp` als Messhilfe in `InstrumentMeasure` (Schwelle und Ton je Spitze aus der genauen Eingangsimpedanz, ohne Zeitschritt); Fall: der Kern mit der Lippe der Vorlage gegen die Analyse an Posaune und Trompete; die offene Frage am Alphorn (Spitzen 6–9) an Kopplung Lippe–Kessel, Schwellenmaß und Filter getrennt | Posaune und Trompete: Schwelle im Faktor 1,5, Ton ±10 Cent an den Spitzen 2–8. **Haltepunkt:** die Ursache am Alphorn ist benannt oder als Lücke vorgelegt |
| 34m-5 | Recherche und Quellen (LR5 a, LR6 a): zuerst die vorhandenen Arbeiten unter `…\cmake\quellen\lippe-rohr\` lesen (Adachi & Sato 1995, Bromage 2007, Newton 2009, Stevenson 2009, Logie 2012, Petiot u. a. 2025, Mattéoli u. a. 2021 / 2023, Boutin u. a. 2015), dann ein Auftrag an die Werkbank für das, was fehlt: Lippenwerte für Trompete und Horn / Alphorn, Maße eines Posaunenmundstücks, gemessene Blasdrücke je Ton und Stärke und gemessene Schwellen (Gilbert u. a. 2018 hinter Mattéoli Abb. 4), Schallpegel über den Umfang, Schmettern kegeliger Bohrungen; den Becher des Alphorns an Marcinnò Abb. 3b gegenlesen; Bericht unter `../modellierung/lippe-rohr/recherche/` | Bericht mit Fundstelle je Größe (Seite, an Abbildung oder Tabelle gegengeprüft). **Haltepunkt:** je Instrument, ob die Quellen für eine eigene Lippe reichen — sonst die Lippe nach Mattéoli mit benannter Lücke (Kipppunkt LR5 a) |
| 34m-6 | Herleitung am Kern aus 34m-2, ohne App: (1) Mundstück als Teil der Bohrung — Kessel, Engnis, Rückbohrung als Glied vor dem Zylinder (Trompete nach Soares Abb. 4, Alphorn nach Schneider 1995, Posaune nach 34m-5); (2) Kopplung Lippe–Kessel im selben Takt gelöst, kein Druck über dem Höchstdruck; (3) Lippe je Instrument (LR5 a); (4) modaler Resonator für das Alphorn (LR2 a) — **Haltepunkt:** die Modensumme trifft die genaue Impedanz an den Spitzen 1–16 auf ±5 Cent und ±10 % der Höhe und die Schwelle an der Modensumme (B) die Analyse an der genauen Impedanz (A) an den Spitzen 2–16 im Faktor 1,5 und auf ±10 Cent, dazu der Kern (C) gegen B (`InstrumentMeasure/BlowingThreshold`, AS2 a), sonst LR2 neu vorlegen; (5) Bohrung des Alphorns nach den Quellen, gestreckt und am gespielten Ton gestimmt (LR3 a; Länge ohne Mundstück 3,40–3,47 m, Spitze 2 und Temperatur der Luft im Horn benannt); (6) Naturtöne des Alphorns auf ihren Tasten (LR4 a); (7) Schmettern an der Schwelle (AS1 a): die Ursache an einer Probe messen (Vermutung: der Gleichanteil der Welle im Zylinder), beheben, danach trifft der Kern mit Schmettern die Analyse an Posaune und Trompete auf ±10 Cent an den Spitzen 2–8 und die bekannte Abweichung im Prüfstand entfällt. Je Instrument jede Option gegen **alle** Zielgrößen: jede Taste spricht bei jeder Stärke an, kein NaN, Schwelle gegen die Analyse und gegen die Messung, Schleife gegen die genaue Impedanz (±5 Cent, ±10 %), ±10 Cent unabhängig gemessen, Lautheit über den Umfang, Dynamik je Taste, Schmettern gegen Myers u. a. 2012, Rechenzeit; Dokument `../modellierung/lippe-rohr/<Datum>_herleitung.md` | Entscheide je Instrument (LR7 ff.). **Haltepunkt LR6:** der Weg der Expression — gemessene Blasdrücke, auf gleiche Lautheit gestimmt, heutiger Weg mit belegten Faktoren — gegen alle Zielgrößen gerechnet und vorgelegt. **Haltepunkt Umfang:** stumme Ränder neu gemessen, Umfang je Instrument vorgelegt; was kein Instrument trägt, wird nicht ausgeliefert, mit benannter Lücke |
| 34m-7 | Kern Rechenfassung 2 nach 34m-6: die Größen als Werte und Kurven der Tafel mit Quelle und Belegkraft, die Art des Resonators je Instrument in der Vorgabe (`loop` / `modal`), Stimmer neu, Wächter „jede Taste des Umfangs spricht an“; `blech_ic.txt` mit Vermerk neu (Journal); Messfall `LUMIVIZ_34M_MEASUREMENT=<datei.md>` mit der Messkette der Befunde S245 / S246 | die Zielgrößen aus 34m-6 am gebauten Kern wie am Prüfstand; die IC-Fälle angepasst mit Grund im Journal |
| 34m-8 | Laufende Anregung (wie ZV3 a): der Kern liest `expression` (Blasdruck), `vibrato`, `pitch` und die Öffnung des Wah-Wah über die Zeit (`CoreInfo::continuousExcitation`); Stärke = Stufe mal Expression (SK4 a) nach dem Weg aus dem Haltepunkt LR6; Fall, Doit, Growl und Dämpfer als Spielweisen der Note — die Zuordnung zu Artikulation oder Spur wird vor dem Bau vorgelegt; `tail` aus dem Absetzen | konstante Spur Bit für Bit wie 34m-7; ein Crescendo am gehaltenen Ton ändert Pegel und Teiltöne; `Loop Values`, `Klangfassung` und Flügel-Bezug unverändert |
| 34m-9 | die `.lvinst` der Instrumente, die 34m-6 trägt — Posaune, Trompete, Alphorn (Namen gegen den Katalog geprüft): Schreiber `LUMIVIZ_BRASS_INSTRUMENTS_WRITE=1`, `InstrumentTuneTool --all --reference`, Katalog, Register und `CREDITS.md`, Pegel und `loop_werte.txt` nur neue Zeilen, `klangfassung.txt`; die nicht spielbaren Tasten des Alphorns in Creator und Editor ausgewiesen (LR4 a) — **Skizze vor dem Bau** | `Loop Level LP3 a` mit der eigenen Grenze der Klasse (22 LU, LR21 a), sonst ohne Ausnahme; `Loop Values` nur neue Zeilen; Quellen-Wächter grün |
| 34m-10 | Loops der Nuancen über `make_modelled_loops.py` und eine Demo, das Alphorn zuerst (Naturtonmelodie), Lautstärke nach LV1 a; Hörliste `blech_34m` am Hörort (je Instrument tief / mitte / hoch bei −18 / −9 / 0, Crescendo, Vibrato, Legato, Fall, Growl, Dämpfer, Wah-Wah), sie löst IC `07_lippe_rohr` ab (LG1 a); Creator-Fall mit dem Alphorn (Bild); Fall `*34m ComputeTime*`. **AL1 a (Patrik S273): zuerst Posaune und Trompete, der Creator-Fall an der Posaune; das Alphorn (Loops, Naturtonmelodie, Hörliste, Creator) kommt in diesen Teilschritt nach, sobald LR11 nach LR11-1 a neu entschieden ist** | `--liste-pruefen` 0 Fehler, 0 Hinweise; Rechenzeit ≤ 4,6 % (RZ1-1 a) mit Taktprobe |
| 34m-10b | Ganze Stücke des Blechs (GSB1 a, S274): Auftrag an die Werkbank (gemeinfreie Werke und Ausgaben für Posaune, Trompete, Alphorn, solo oder mit Begleitung durch ein Instrument mit Kern), Kandidaten vorlegen, übertragen unter `modelled_instruments/full/`, fehlende Spielweisen bauen | je Instrument mindestens ein Stück oder nach dem Kipppunkt nur die Demo; Leser der ganzen Stücke (`LUMIVIZ_WHOLE_PIECES=1`) grün |
| 34m-10c | Abhilfe ff (SS1 a, S275): `gemeinsam/Wellenschleife` rechnet die Flächenregel als konkave Hülle, Sprung und Knicke steiler Fronten bandbegrenzt (Weg C der Herleitung `../modellierung/lippe-rohr/2026-12-14_S275_herleitung_ff_periodisch.md`); `lipReed` Rechenfassung 3; danach `blech_ic.txt`, Stimmung, `.lvinst`, Pegel, `loop_werte.txt`, Klangfassung, Hörliste `blech_34m`, Demos neu | Wächter `34m-K1`: höchstens Trompete 75 ff über −40 dB (sonst SS1 b), `werte/blech_periodisch.txt` neu; ff − pp, Schwerpunkt, Lautheit, pp wie die Herleitung §4; Rechenzeit am Kern mit Taktprobe (Kipppunkt 4,69 %, RZ7 a) |
| 34m-10d | Schwankung und Atemgeräusch (AT1 a, AT2 a, S275): gemessen S279 an TU und Iowa (`../modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`; AT1-1 a, AT1-2 a, AT2-1 a, SA1 a); Teilschritte nach PL-10d a: | Messbericht mit Werten je Instrument |
| 34m-10d-1 | Kern `lipReed`: zwei Ornstein-Uhlenbeck-Prozesse (Blasdruck, Lippe) und das Geräusch der Turbulenz im Kessel als Drucksprung ε · ½ρU² · ξ neben dem Fluss am Spalt, ξ durch einen Bandpass mit Mitte K · U (AT2-3 a, S279; vorher am Spalt nach AT2-1 a); sechs gestimmte Kurven über der Stärke (Streuung Lippe, Streuung Blasdruck, Ecke, K, Güte, ε); Saat je Vorkommen als Teil der Kennung des Tons (SA1 a) | mit allen Werten 0 Bit für Bit wie vorher; der Kern durch die Messkette ergibt die Werte der Probe |
| 34m-10d-2 | Feinstimmung am gebauten Kern mit derselben Messkette gegen Iowa und TU (Kipppunkt AT2-1 a gegen b); Werte mit Quelle in `Defaults.cpp`; das Alphorn aus dem TU-Naturhorn, gemessen wie Trompete und Posaune | Messbericht je Instrument; Ladezeit des Arban (Kipppunkt SA1: über 1 s mehr) |
| 34m-10d-3 | Wächter: `34m-K1` misst die Periodizität mit abgeschaltetem Zufall; neu ein Wächter für Schwankung und Geräusch je Instrument gegen den Messbericht, mit der Messkette des Berichts als Baustein `InstrumentMeasure/Dauerton`; Befund am Geräusch → AT2-2 a, AT2-3 a | beide grün |
| 34m-10d-4 | alle Blech-`.lvinst` neu schreiben und stimmen, `blech_ic.txt`, Pegel, `loop_werte.txt`, Klangfassung, Hörliste `blech_34m`, Rechenzeit mit Taktprobe | Testing-MSVC eng (M1 a); Hörprobe durch Patrik |
| 34m-10e | Spuren *Atem* und *Lippe* (AT3 a, S280: AT3-1 a bis AT3-3 a); erledigt S280: | ohne Punkte Bit für Bit wie vorher (`blech_ic.txt`, Loop-Werte, Klangfassung) |
| 34m-10e-a | `InstrumentCore`: der Kern kündigt Linien an (`CoreLine`: Name, Bereich, Einheit, Vorgabe); `lipReed` meldet `breath` (0 … 1, Vorgabe 1) und `lip` (Cent, Vorgabe 0) | Fälle zur Auskunft |
| 34m-10e-b | Modell und Datei: benannte Linien am Muster (`TimeLanes::lines`, `.lvloop` Fassung 21, `lines` neben `switches`), Richten nach dem Bereich des Kerns, Lesen, Schreiben | Leser der Fassung grün |
| 34m-10e-c | Planung: die Linien in Frames in den Auftrag wie die Expression | Linien kommen im Auftrag an |
| 34m-10e-d | Kern `lipReed`: Stärke = Stufe × Expression × Atem (AT3-2 a), Lippenfrequenz × 2^(Lippe / 1200), je Frame | Atem und Lippe am Ton gemessen; ohne Punkte Bit für Bit — S280: laufender Atem wie laufende Expression (Trompete 58 mf / ff je 0,00 dB), Lippe −200 Cent senkt die Posaune 58 um 65 Cent, Pitch −200 um 193 Cent; Release-clang 103 / 103, Testing-MSVC 107 / 107 über die Leser |
| 34m-10e-e | Instrument-Editor: die Linien in der Zeile *Lanes* nach gebilligter Skizze (S280, AT3-S a); Handbuch | Fall durch den Editor, Bild angesehen — S280: `Loop Blech 34m-10e … Editor`, Bild `LUMIVIZ_EDITOR_AIR_IMAGE` angesehen; ein Klick legt auch eine leere Spur des Kerns an (behebt dasselbe an `mute` / `wah` aus 34m-8) |
| 34m-10f | Lunge, Atemstellen und Stimmen am Blech (AT4 a; Recherche S281 [Bericht](../modellierung/lippe-rohr/recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md); Entscheide AZ1 a, LV1 a, FG1 a, ST1 a, KR1 a, LB1 a); **erledigt 2026-12-18 (S284**, 10f-1 bis 10f-8 und 6a–6f) | je Teilschritt eng; ohne Atemzeichen und mit *Lungs* aus Bit für Bit wie vorher |
| 34m-10f-1 | Flussgesetz als Kern-Wert je Instrument: Q bei pp / mf / ff über der Tonhöhe mit Quelle und Belegkraft (Trompete Fréour u. a. 2010, Posaune Fréour 2013, Alphorn nach FG1 a als Annahme); die Auskunft des Kerns nennt den Fluss je Note und Stärke; erledigt S281: Liste `airFlow` (Gruppe *Breath*, nicht im Abdruck), `flowAtHz` / `flowLs`, `CoreType::flowLawFrom` (`InstrumentCore` 0.19.0, `InstrumentModels` 0.48.0), Quellen `freour2010` / `freour2013`, die drei `.lvinst` neu geschrieben und gestimmt (gegen vorher nur `airFlow` und seine Quelle anders) | Werte gegen den Bericht; Kern-Dateien gelesen — S281: zwei Fälle `34m-10f-1`, Release-clang eng 60 / 60 (`*34m-*`, `*Loop Blech*`, Quellen, Stimmen, Kernlisten, Klangfassung) |
| 34m-10f-2 | Atemzeichen am Muster (AZ1 a): Stelle und Dauer (Vorgabe 0,3 s), kürzt die klingende Note davor; `.lvloop` neue Fassung; Planung; erledigt S281: `TimeLanes::breath` (Stelle in Schritten, Wert die Dauer in s; wandert mit beim Wiederholen, Raster, Austausch), `.lvloop` Fassung 22 mit `breaths` in `lanes`, `breathMs` / `noteMsWithBreath` in `heldMs` und im Saitenplan (alle Wege der Planung), Mindestlänge 30 ms und Grenzen 0,05 … 5 s von Claude gesetzt | ohne Atemzeichen Bit für Bit — S281: zwei Fälle `Loop Breath 34m-10f-2`; Release-clang eng 231 / 232 (Leser von Planung, Spuren, Datei, `Loop Values` ohne ganze Stücke, Klangfassung); `Loop Saiten 23b` war rot an `trumpet_experiment` (alle Noten Stufe 0, kein `:a` im Namen — schon vor 10f-2); TE1 a: der Test verlangt `:a` nur, wo eine Note unter Stufe 0 spielt, danach grün |
| 34m-10f-3 | Lunge in der Planung je Vorkommen (Kanal × Clip, über die Wiederholungen): Vorrat sinkt mit Fluss × Dauer, füllt sich an Atemzeichen und Lücken; Schalter *Lungs* am Muster, Vorgabe aus (LV1 a); an: der Ton endet bei leerem Vorrat. Einatemfluss als markierte Annahme, Kipppunkt Bouhuys; erledigt S281: `Pattern::lungs` (`lungs` mit `on`, `capacity`, `dynamicScale` in Fassung 22), `lungsInClip` / `lungsStatesInClip`, `InstrumentInfo::flow`, `CoreInfo::breathLine` (`InstrumentCore` 0.20.0); ein Atem füllt ganz (Annahme); FS1 a / FS1-1 a: Tafel `dynamicLevels`, Pegel durch den Maßstab des Musters (`InstrumentModels` 0.49.0); die drei Stücke tragen Maßstab 0,5 | Vorrat über Arban, Guilmant, Kühreihen gegen den Bericht S281 — S281 ([Probe](../modellierung/lippe-rohr/proben/2026-12-17_S281_lunge_messung.md)): über e 54 / 126 / 47 l, nach FS1 a / FS1-1 a 56 / 109 / 47 l (Bericht mit notierter Dynamik nachgerechnet 57 / 112 / 49 l; ohne Maßstab 86 / 139 / 72 l); eine mf-Note der Tafel bläst den gemessenen mf-Fluss; Release-clang eng 279 / 279 nach TE2 a (der Aufbau-Test zählt `kuehreihen_appenzeller_demo2` und `trumpet_experiment`, in `demo2` die 15 Posaunennoten über 74 eine Oktave tiefer, Wort Patrik) |
| 34m-10f-4 | Vorbelegung aus den Noten: Atemzeichen an Lücken ≥ 0,3 s, in der Phrase, wo der Vorrat nicht reicht; danach von Hand änderbar; erledigt S281: `breathFromNotes` in `PedalPlan` (AZ2 a, AZ3 a) — Zeichen an Lücken, die in jedem Vorkommen wenigstens die Atemdauer lang sind (ändern keinen Ton), dann in Phrasen über alle Vorkommen; vorhandene Zeichen bleiben; der Befehl im Editor kommt mit 10f-6 | Zahl der Atemzeichen je Stück wie im Bericht — S281 ([Probe](../modellierung/lippe-rohr/proben/2026-12-17_S281_lunge_messung.md)): in Phrasen Arban 4, Guilmant 17, Kühreihen 14 (wie die Rechnung vorab), an Lücken 24 / 32 / 1, danach kein Ton leer und keiner stumm; 1,6–5,3 s je Stück; Release-clang die Fälle `Loop Breath`, `Loop Lungs` und der Messfall 5 / 5 |
| 34m-10f-5 | Streuung je Vorkommen (ST1 a): je Note ein fester Versatz der Lippe aus der Saat, SD nach Lage nach Bertsch 1998 (tief ≈ 15, Mitte und hoch ≈ 7 Cent), schaltbar am Muster; gebaut S282 nach ST1-1 a: `openPipeFundamental` (Bore) und Liste `intonationSpread` (Breath, Quelle `bertsch1998`), `partialAt`, `spreadCent`, `CoreType::spreadLawFrom`, `CoreInfo::spreadLine` = `lip` (`InstrumentCore` 0.21.0, `InstrumentModels` 0.50.0); `Pattern::spread` (`spread` in Fassung 22, Vorgabe aus), `intonationInClip` (Box–Muller aus der Saat, 0,1 Cent), Versatz in `toneInClip` auf die Linie *lip*; die drei `.lvinst` neu geschrieben und gestimmt (nur die zwei Werte und ihre Quellen neu); Kipppunkt ST1-1 a gemessen: der Teilton ist eindeutig (Trompete Rest ≤ 0,10, Posaune +0,04 … +0,37) | zwei Kanäle mit demselben Muster messbar verschieden — S282 ([Probe](../modellierung/lippe-rohr/proben/2026-12-17_S282_streuung_messung.md)): Trompete, acht Noten, SD K2 − K1 ohne *Spread* 2,4, mit 11,8 Cent (nach ST1-2 a); ST1-2 a gebaut: gestimmte Kurve `lipPitchShare` (Stimmer `lipShare`, `InstrumentMeasure/pitchNear`), `spreadOnLip`; gespielte SD auf 0,8 … 1,25 an 54 von 64 Proben, bekannte Abweichungen unter ST1-2 a; `werte/blech_ic.txt` neu (nur die neue Kurve), die drei `.lvinst` gestimmt; Release-clang eng 125 / 126 nach ST1-2 a (rot der Zähler im Creator-Test 21 → 22, berichtigt, `*Instrument-Creator*` 14 / 14), Messfall grün; die zwei Fälle 34m-10f-5 unter Release-clang und Testing-MSVC grün (ein hängender Zeiger im neuen Test berichtigt); kein voller Lauf |
| 34m-10f-6 | **erledigt 2026-12-18 (S284)** — Instrument-Editor (Atemzeichen, Anzeige des Vorrats, Befehl der Vorbelegung) nach gebilligter Skizze AZ1-S a; Handbuch; ganze Stücke mit Atemzeichen; in Etappen 6a–6f (S283, Wunsch Patrik: Haltepunkte) — jede Etappe endet gebaut unter beiden Compilern, eng geprüft, mit Commit-Message und „weiter mit …“ im Handover | Fall durch den Editor, Bild angesehen |
| 34m-10f-6a | Zeile *Breath* unter *Lanes* (nur Kerne mit Fluss): *Lungs*, *Spread*, Vorrat in l, *Breathe from notes…* im Hintergrund mit Undo, Summe „Lungs 4.0 l · used … · … empty“; erledigt S283: `InstrumentEditor` (`setLungs`, `setSpread`, `setAirSupply`, `breatheFromNotes` je ein Schritt), *Breathe from notes…* und die Summe je auf einem eigenen Faden (die Summe kostet im Kühreihen 135 ms, synchron wären es 124 ms je Änderung gewesen), Summe rot bei leerem Vorrat; *Spread* nur, wenn der Kern streut | Fall durch den Editor (Schalter, Vorrat, Befehl, Undo), Bild — S283: `Loop Blech 34m-10f-6a …` (Bild `LUMIVIZ_EDITOR_BREATH_IMAGE` angesehen; Alphorn-Demo ohne Zeichen „used 4.0 l · 2 empty“, nach *Breathe from notes…* „2.5 l · 0 empty“ mit denselben Zeichen wie `alphorn_breath_demo`); Release-clang über die Leser des Editors 153 / 153 |
| 34m-10f-6b | Spur *Breath marks* über den Noten (Komma, Klick legt an, Ziehen verschiebt, Doppelklick Dauer, Rechtsklick löscht); der gekürzte Teil der Note davor gestrichelt; erledigt S283: `NoteGrid` (`setBreathes`, `breathTop` / `breathHeight` zwischen Tab-Linien und Noten, `breathMarkAt`, `setBreathDuration`, `deleteBreathMark`, `breathEndOf` wie `breathMs` ohne Tempo-Spur, Zug `Breath`), Komma als Kopf mit Schwanz und Dauer daneben, Zeiger, Hinweiszeile und Tooltip | Fall durch den Editor, Bild — S283: `Loop Blech 34m-10f-6b …` an `alphorn_breath_demo` (drei gekürzte Noten genau 0,3 s vor ihrem Zeichen; Anlegen, Ziehen, Dauer per Doppelklick, Löschen je ein Schritt), Bild `LUMIVIZ_EDITOR_BREATH_MARKS_IMAGE` angesehen |
| 34m-10f-6c | Spur *Lungs* unter den Noten (Vorrat je Vorkommen, Skala, rot wo leer, Tooltip Fluss und Vorrat); Note mit leerem Vorrat rot, stummer Rest gestrichelt; *Lungs* aus: ausgegraut, „off – sounds as before“; erledigt S283: die Spur ganz unten unter *Note vol.* (`lungsTop`, `kLungsHeight` 56), zeigt den ersten Durchlauf des Bezugsclips (markiert, sonst der erste), die Stände rechnet der Faden der Summe aus 6a mit (`lungsStatesInClip`, `lungsInClip`) und gibt sie mit `setLungsDisplay`; `airSupplyAt`, `lungsEndOf`, `lungsEmptyAt`; Zeiten über `bpm` ohne Tempo-Spur | Fall durch den Editor, Bild — S283: `Loop Blech 34m-10f-6c …` an der Alphorn-Demo (ohne Zeichen zwei Noten leer und rot, nach *Breathe from notes…* keine, der Vorrat steigt an jedem Zeichen), Bild `LUMIVIZ_EDITOR_LUNGS_IMAGE` angesehen |
| 34m-10f-6d | Handbuch (Zeile *Breath*, beide Spuren, Atemzeichen, Streuung); erledigt S283: Benutzerhandbuch 1.209.0 („Spuren über der Zeit“: Zeile *Breath*, Spur *Breath*, Spur *Lungs*; „Eine Loop-Datei von Hand“: `breaths`, `lungs`, `spread`) | Handbuch-Beispiele grün — S283: `*Handbuch*` 2 / 2 |
| 34m-10f-6e | Ganze Stücke mit Atemzeichen und *Lungs* an (Arban, Guilmant, Kühreihen); dabei entscheiden, ob `…_breath_demo` (S283) bleibt — ✅ gebaut S284 nach 6E-1 a / 6E-2 a | Spitze LV1 a, Aufbau, Loop-Werte mit `LUMIVIZ_WHOLE_PIECES=1`, Klangfassung |
| 34m-10f-6f | Testing-MSVC eng über die Leser von 34m-10f; Modul-Doku und Konzept nachführen — ✅ S284 (56 / 56 unter Testing-MSVC: alle Fälle 34m-10e / 34m-10f ohne Messfälle, Atem-Demos, TE1 a / TE2 a, Creator, Bearbeiten, Austausch; Modul-Doku `InstrumentModels` 0.51.0, `InstrumentCore` / `InstrumentMeasure` unverändert seit S282) | eng unter Testing-MSVC grün |
| 34m-10f-7 | Schub (SB1 a): *breath* über 1, höchstens ff; über 1 auf der Stufe in dB nach SB1-1 a — ✅ gebaut S284; nach RF1 a vor 6e | bis 1 Bit für Bit (`blech_ic.txt`, `*34m-*`); Schub wirkt an pp, mf, f aller drei Instrumente; Fluss der Lunge folgt |
| 34m-10f-8 | Einatmen (EA1 a): Atemzeichen mit Menge (Prozent des Vorrats, Vorgabe 100 %), Füllung als Rampe über die Dauer; `breaths` als Tripel; Spur *Lungs* zeigt die Rampe, Doppelklick fragt Dauer und Menge; Lücken füllen weiter ganz; Handbuch; nach RF1 a vor 6e — ✅ gebaut S284 (`.lvloop` Fassung 23) | mit 100 % klingt jeder Loop wie vorher; Fall durch den Editor, Bild |
| 34m-10g | Befund an der Linie *lip* (LB1 a): Biegung −74 / +74 Cent gegen gemessen −122 / −132 und rund +50, Ton am Wechsel des Naturtons 0,25–0,75 s weg — ✅ erledigt S293 (34m-10g-3): Ursache belegt (Lippe mit einem Freiheitsgrad nach außen spielt nur über der Resonanz; Herleitung [2026-12-18_S286_herleitung_lippe_biegung.md](../modellierung/lippe-rohr/2026-12-18_S286_herleitung_lippe_biegung.md)), LB1-1 a (zweite Schwingung der Lippe nach Cullen u. a. 2000), Stufe 1 gebaut (Kern und Analyse, Stärke 0 = Bit für Bit), Stufe 2 gemessen, LB1-2 a | Stufe 1: enger Satz `*34m-*`, Abdrücke Bit für Bit |
| 34m-10g-2a | Luft in der gespielten Bohrung (Temperatur mit Quelle) und Lage der Resonanzen zu den Zielen (Trompete, tiefe Naturtöne des Alphorns); Vorlage — ✅ erledigt S287: LF1 a (trockene Luft 26,85 °C je Instrument), LF2 a (Stimmzug der Trompete an der gemessenen Impedanz, 21 mm; Länge des Alphorns in 34m-10g-3 neu); gebaut das Durchreichen `BrassPerformance::air` mit 20 °C Bit für Bit, die Werte kommen mit Rechenfassung 4 | Messfall `LUMIVIZ_34M10G_MEASUREMENT`: Trompete 25 / 25 / 25 von 29 gestimmt, 29 erreichbar; enger Satz `*34m-*` |
| 34m-10g-2b | Lippenwerte beider Schwingungen je Instrument (µ über der Lippenfrequenz, Q₁, a₂, f₂/f₁, Q₂) an den gemessenen Schwellen (Gilbert u. a. 2018, Doc u. a. 2023); Vorlage — ✅ erledigt S289 (gerechnet S288): LW1 a (ein Lippengesetz für alle drei Instrumente: Anker Cullen Tab. B bei 210 Hz µ 16,7 kg/m², Ruhespalt 0,49 mm, beide ∝ f_L^(−0,6), Güte 9,5, a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁; ändert LR8 a, HP5 a, LR15 a), LW2 a (Alphorn: Gesetz unverändert, Umfang oben in 2c am Blasdruck, Grenze 25 kPa), LW3 a (gegen die Messung der Posaune zählt der Blasdruck im pp; der Kipppunkt von LB1-2 a greift nicht); die Masse als Gesetz im Kern als Probe (abgeschaltet), die Werte kommen mit Rechenfassung 4 | Messfälle `LUMIVIZ_34M10G2B_SETS` und `LUMIVIZ_34M10G_MEASUREMENT`: Posaune 34 / 34 / 34 von 35, Trompete 29 / 29 / 29, Alphorn 18 / 19 / 19; Blasdruck der Posaune im pp 0,84–1,01 der Messung |
| 34m-10g-2c | Blasdruck für pp und ff (LR14 a) mit zwei Schwingungen gegen Dynamik (BD1 a – BD3 a) und Lautheit über den Umfang (LP3 a); Vorlage — ✅ erledigt S290: BF1 a (1,25 / 3,4 bleiben), BF2 a (Deckel 25 kPa an allen drei; ausgeliefert, was im pp darunter spielt — Alphorn mit LW1 a Naturtöne 2–18), BF3 a (die Lippe mit zwei Schwingungen verfehlt Fluss, Verlauf über den Umfang und Dynamik: neuer Teilschritt 2e vor 2d); Herleitung [2026-12-18_S290_herleitung_blasdruck.md](../modellierung/lippe-rohr/2026-12-18_S290_herleitung_blasdruck.md) | Messfall `LUMIVIZ_34M10G2C_MEASUREMENT`: Kennlinie je Taste, Dynamik am Dauerton, Lautheit über den Umfang |
| 34m-10g-2e | Fluss und Helligkeit der Lippe mit zwei Schwingungen (BF3 a): Herleitung, warum sie wenig Luft durchlässt und im ff dunkel bleibt, und mit welcher Größe (a₂ je Lage, f₂/f₁, Q₂, Fläche der Öffnung über der Auslenkung, Anschlag der Lippen) sie Fluss, Verlauf über den Umfang und Dynamik der Lippe mit einer Schwingung zurückbekommt, ohne Reichweite von *lip* und Stimmung an der gemessenen Bohrung zu verlieren; danach BF1 und BF2 am Messfall nachprüfen; Vorlage — ✅ erledigt S291: Ursache gemessen (der Ton sitzt an der Spitze der Impedanz, Last am Grundton 15–27 MΩ gegen 2,7–10 MΩ mit einer Schwingung, der Kessel ist gesättigt); widerlegt Fläche, Anschlag, Schwenkfluss, Sätze nach Newton 2009; LQ1 a (a₂ als Gesetz über der Lippenfrequenz: 1,1 · (f_L / 185 Hz)², höchstens 1,1; ändert LW1 a), LQ2 a (Fluss als Bereich aus Boutin u. a. 2015 und Fréours bequemer Stärke); BF1 a und BF2 a halten; das Gesetz im Kern und in der Analyse abgeschaltet, die Werte kommen mit Rechenfassung 4; Herleitung [2026-12-18_S291_herleitung_fluss_lippe.md](../modellierung/lippe-rohr/2026-12-18_S291_herleitung_fluss_lippe.md) | Messfall 2c je Fassung: Fluss gegen Fréour, pp und ff je Taste gegen die TU-Aufnahmen, Lautheit über den Umfang ≤ 22 LU, dazu Schwellen, ±10 Cent, Reichweite |
| 34m-10g-2d | Stimmer mit zwei Schwingungen: Register, Kanten, Pedalton; das Gesetz für a₂ nachstellen; Deckel 25 kPa (BF2 a) — ✅ erledigt S292: NG1 a (a₂ = 1,1 · (1 + (155 Hz / f_L)⁶)^(−1/3), ändert LQ1 a), NG2 a (Zugregel: S höchstens +2 %, höchstens 30 Cent über der Spitze); gebaut und abgeschaltet vorbelegt `lipTransverseRounding`, `slideExtra`, `slidePositionCent`, `pressureMaxPa`, Register an der festen Bohrung als nächste Spitze; Herleitung [2026-12-19_S292_herleitung_stimmer.md](../modellierung/lippe-rohr/2026-12-19_S292_herleitung_stimmer.md) | Posaune 35 / 35 / 35, 19,6 LU, S / Gilbert an B♭2 0,99; Trompete 29 / 29 / 29, 12,9 LU; Alphorn Naturtöne 2–18 alle auf ±10 Cent, 17,1 LU |
| 34m-10g-3 | Werte der zweiten Schwingung und die Luft der gespielten Bohrung (LF1 a: 26,85 °C als Tafelwert mit Quelle) in die Tafel (Quellen), Stimmzug der Trompete 21 mm und Länge des Alphorns neu (LF2 a), Rechenfassung 4, Instrumente schreiben und stimmen, `blech_ic.txt`, `blech_periodisch.txt`, `blech_atem.txt`, `lipPitchShare`, Loop-Werte mit ganzen Stücken, Klangfassung, Hörliste; Bedeutung der Linie *lip* vorlegen — ✅ erledigt S293: Rechenfassung 4, Alphorn 3,400 m mit den Naturtönen 2–18, Schwankung an denselben Aufnahmen neu gestellt, LP3 a hält an allen drei (17,6 / 12,2 / 15,9 LU; LA1-1 a entfällt), Balance der ganzen Stücke nachgestellt; LL1 und LL2 vorgelegt; Bericht [2026-12-20_S293_rechenfassung4.md](../modellierung/lippe-rohr/2026-12-20_S293_rechenfassung4.md) | enger Satz `*34m-*` unter beiden Compilern, Wächter 34m-K1 / 34m-10d-3 |
| 34m-10h | Bindung am Blech (BG1 a, S285; nach 34m-10g, weil die Bindung über die Naturtöne die Lippe mit zwei Schwingungen braucht): Herleitung des Übergangs in der laufenden Rechnung — Zielton, Lippe und an der Posaune die Länge des Zugs wechseln ohne neuen Ansatz; Legato mit weichem Stoß, Lippenbindung (alle drei Instrumente, „lip glissando“ nach Boutin u. a. 2020) ohne Stoß, Glissando der Posaune über den Zug; Zeit und Verlauf des Übergangs gegen Quellen; Kern `lipReed` liest `ChainNote::slur` (Neu / Legato / Slide, ZG3 b); Legato und Slide im Instrument-Editor auch für Blech-Instrumente; Bindebögen der ganzen Stücke (Arban, Guilmant, Kühreihen) aus der Partitur; Prüfstein `Alphorn_PN_edit_lip_F4` — **hergeleitet S294** ([2026-12-20_S294_herleitung_bindung.md](../modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md)): die Kette des Kerns wechselt mit der Lippe aus 34m-10g an 87 Paaren mal drei Stärken ohne falschen Ton und ohne Abriss; es fehlen Blasdruck und Stufe je Note, eine Zeit für die Ventile, die Zeit der Hand am Zug; Teilplan 34m-10h-1 bis -6 dort §9; BH1 a, BH2 a, BH3 a entschieden; **34m-10h-1 bis -3 gebaut S295** (App: Ketten aus *Legato*, *Slide*, *Soft tongue* ohne Saitensatz, `.lvloop` Fassung 24; Kern: Druck, Stufe, Schub je Glied, Ventile, Zug; *Legato*, *Soft tongue*, *Slide*; Protokoll [2026-12-20_S295_bindung_kern.md](../modellierung/lippe-rohr/proben/2026-12-20_S295_bindung_kern.md)); **-4 gebaut S296** (XB2 a); **-5 und -6 erledigt S297** (Bindebögen der drei Stücke, BH4 a, KH7 a, RZ9 a; [Protokoll](../modellierung/lippe-rohr/proben/2026-12-20_S297_boegen_messung.md)) | ohne Bindung Bit für Bit wie 34m-10g-3 (`blech_ic.txt`, Loop-Werte, Klangfassung); kein Abriss am Wechsel (Pegel über den Übergang), Übergangszeit gegen die Quelle; je Bindungsart ein Fall über den Editor |
| 34m-11 | Modul-Doku, Journal, Konzept, Bericht der Klasse `../modellierung/lippe-rohr/README.md`, Pakete (nächste Fassung), Steckbrief; `klassen/07_lippe_rohr` und das Stimmwerkzeug unter `harvest/` archiviert, nicht gelöscht (Patrik S274: nichts löschen, alles archivieren) — **erledigt 2026-12-20 (S298, J104):** Bericht, Modul-Doku, Pakete, Archiv; voller Lauf mit `LUMIVIZ_WHOLE_PIECES=1` 2145 / 2145 unter Release-clang und Testing-MSVC (MSVC: „Loop Panel 29d“ im Lauf rot, zeitabhängig seit S276, allein grün) | **voller Lauf** unter beiden Compilern (neuer Kern, Rechenweg der App geändert; UF17-1 a) |

Prüfung je Teilschritt nach MT1 a (eng unter Release-clang, beide gebaut). Modell je Sitzung: 34m-1 bis 34m-3 und 34m-7
bis 34m-11 Opus; 34m-4 Opus, Fable-Kandidat, wenn die Ursache am Alphorn offen bleibt; 34m-5 und 34m-6 Fable (Herleitung
aus mehreren Quellen).

✅ **LR2 a** (Patrik S246, „Alle nach Empfehlung“): **Das Alphorn bekommt einen modalen Resonator** — die Eingangsimpedanz
als Summe von Moden aus der genauen Impedanz (Bauart `TubeCore`); Posaune und Trompete behalten die Schleife, die Art
steht je Instrument in der Vorgabe. Grund: die Schleife mit 2048 Takten stellt an den Spitzen 1–5 des Alphorns 20–60 % der
Höhe dar (24–107 Cent zu tief). Verworfen: b (Kette von Wellenleitern je Kegel — nichts gerechnet, das Schmettern in der
Ausbreitung wiegt am Alphorn wenig), c (längeres Filter — mit 8192 Takten Spitze 1 bei 48 %, Spitze 2 bei 69 %, |R| 1,09,
Rechenzeit über der Grenze). Kippt, wenn das Alphorn im Fortissimo hörbar schmettern soll oder der Haltepunkt in 34m-6 reißt.

✅ **LR3 a** (Patrik S246): **Die Bohrung des Alphorns nach den Quellen wird gestreckt** — Marcinnò u. a. 2026 Tab. 3 Horn 3
mit R1 6,5 und R5 51,5 mm, Becher nach Abb. 3b, Mundstück nach Schneider 1995; alle Längen der Kegel und des Bechers mal
einem Faktor, am gespielten Ton gestimmt (Belegkraft „Rechnung“), geprüft an der Herstellerspanne 3,40–3,47 m ohne
Mundstück. Gerechnet: Faktor 1,086, 3,447 m, Spitzen 3–12 auf −32 … +7 Cent. Verworfen: b (ein Stück von 27,2 cm in der
Fuge — die Reihe springt, Spitze 9 ohne Schwelle), c (Horn 3 wie in der Tabelle — 101–144 Cent über Fis). Kippt, wenn
eine Quelle das Profil eines Fis-Handrohrs gibt.

✅ **LR4 a** (Patrik S246): **Das Alphorn spielt nur seine Naturtöne in Naturstimmung**, jeden auf der nächstgelegenen
Taste; die übrigen Tasten bleiben stumm und sind in Creator und Editor als nicht spielbar ausgewiesen (Skizze vor dem
Bau). Verworfen: b (nächster Naturton — still falsche Töne), c (die Lippe biegt zur Taste — am Alphorn nicht gemessen,
nicht gerechnet). Kippt, wenn das Alphorn bewusst chromatisch gespielt werden soll.

✅ **LR5 a** (Patrik S246): **Lippen mit Quelle.** Die Posaune nach Mattéoli u. a. 2021 Tab. 1 (µ 9,1 kg/m², Q 7, Breite
12 mm, Ruhespalt 0,074 m·Hz / f_L); für Trompete und Alphorn Werte aus den vorhandenen Quellen, sonst Auftrag an die
Werkbank (mit den Maßen eines Posaunenmundstücks); jede Lippe an gemessenen Schwellen geprüft. Verworfen: b (die Lippe
der Vorlage je Lage flicken), c (Mattéoli für alle drei — bleibt der Ausweg mit benannter Lücke).

✅ **LR6 a** (Patrik S246): **Der Weg der Expression zum Blasdruck wird am Haltepunkt in 34m-6 entschieden**, wenn Mundstück
und Lippe stehen — heute liegt die Schwelle der Vorlage um den Faktor 10 daneben, keine Option lässt sich rechnen.
Vorgelegt werden dann: Druck je Ton und Stärke aus gemessenen Blasdrücken, Druck je Taste auf gleiche Lautheit gestimmt,
der heutige Weg (1,3 … 6 × Schwelle) mit belegten Faktoren.

✅ **BS1 a** (Patrik S247): **Der Stimmer wird Bit für Bit gegen IC `voice` unter MSVC geprüft** (zweiter Beleg `docs/modellierung/anbindung-ic/abdruck_blech_stimme.cpp` mit `.bat`, `werte/blech_stimmung_ic.txt`), gegen `Tuning.inc` nur gemeldet (Warnung über 1e-7 relativ oder bei anderer Schwelle). Befund S247: `Tuning.inc` ist auf einer anderen Plattform entstanden — IC `voice` trifft sie unter Windows mit dem heutigen Code an 217 von 495 Punkten nicht in den letzten Stellen (Posaune 60, Alphorn 41, Trompete 116; höchstens 4,6e-8 relativ, Alphorn ff an Taste 73; Schwellen, Register, Griffe gleich); der Stimmer von LumiViz rechnet unter Release-clang und Testing-MSVC alle 495 Punkte Bit für Bit wie IC unter MSVC. Die Kurven in `werte/blech_ic.txt` bleiben: die 55 IC-Abdrücke aus 34m-1 sind mit ihnen gerechnet. Verworfen: b (gegen `Tuning.inc` mit Toleranz 1e-7) — die Toleranz verdeckte Fehler der Übertragung unter ihr.

✅ **AS1 a** (Patrik S248, „Alle nach Empfehlung“): **Der Kern bleibt bis 34m-7 unverändert; die Trompete an Spitze 8 ist im Prüfstand eine bekannte Abweichung mit Wert** (Ton +11,3 Cent gegen die Analyse, rot, wenn sie wächst oder verschwindet); derselbe Vergleich ohne Schmettern hält an allen Spitzen 2–8 von Posaune und Trompete. Befund S248: das Schmettern verschiebt den Ton schon an der Schwelle (ohne: −4 Cent), Vermutung über den Gleichanteil der Welle im Zylinder (nicht gemessen) — dafür Punkt (7) in 34m-6. Verworfen: b (die Ursache noch in 34m-4 an einer Probe messen) — das Schmettern wird in 34m-6 ohnehin neu hergeleitet und gegen Myers u. a. 2012 gerechnet, dort gehört die Messung hin; c (den Kern jetzt ändern) — bricht ohne Not „bis 34m-7 Bit für Bit“. Bericht `../modellierung/lippe-rohr/2026-12-07_S248_pruefstand_anblasschwelle.md`.

✅ **AS2 a** (Patrik S248): **Der Haltepunkt von 34m-4 ist erreicht — die Ursache am Alphorn an den Spitzen 6–9 ist das Filter der Schleife** (2048 Takte: falsche Phase am gespielten Ton, −33° … −48° statt −52° … −53°; mit 8192 Takten spricht der Kern bei 0,92–0,97 × A und ±2 Cent an). Die Spitzen 4–5 (mit 8192 Takten findet die Analyse Schwellen, der Kern schwingt nicht an) und Spitze 1 sind eine Lücke und werden am modalen Resonator in 34m-6 mit dem Prüfstand neu gemessen; der Haltepunkt LR2 in 34m-6 (4) prüft dazu die Schwelle. Kipppunkt: liegen B und C am modalen Resonator an den Spitzen 4–5 wieder auseinander, wird die Ursache vor dem Bau mit Fable geklärt. Verworfen: b (jetzt an der Schleife mit 8192 Takten klären) — diese Schleife wird nach LR2 a nicht gebaut.

✅ **HP5 a** (Patrik S249, „Alle nach Empfehlung“): **Haltepunkt 34m-5 geschlossen — Lippe je Instrument.** Posaune: Mattéoli u. a. 2021 Tab. 1 (LR5 a), geprüft an den Schwellen der Tenorposaune (HP6 a). Trompete: Doc, Vergez & Hannebicq 2023 Tab. II (µ 9 kg/m², Güte 20, Breite 12 mm; f_L 235 / 340 / 467 / 586 / 703 Hz, Ruhespalt 0,242 / 0,218 / 0,190 / 0,172 / 0,168 mm an den Naturtönen 2–6); der Ruhespalt je Naturton wird in 34m-6 an der Bohrung von LumiViz mit demselben Verfahren (Schwelle der Analyse gleich der Messung) neu bestimmt, Zielgröße Doc Tab. I (1047 / 1788 / 2477 / 3158 / 4109 Pa, Median von vier Trompetern), Gegenprobe Fletcher & Tarnopolsky 1999 (Schwelle 4–8 Pa/Hz, drei Spieler). Alphorn: Lippe nach Mattéoli mit benannter Lücke — an Horn und Alphorn ist weder Lippe noch Schwelle noch Blasdruck gemessen zu finden (Bericht 41 der Werkbank). Benannte Lücken: Güte 7 und 20 liegen über der gemessenen der Lippe (1,5–2,4, Newton 2009); µ und Güte sind bei Doc nur als Paar bestimmt; vom Mundstück der Posaune sind Kessel (25,4 mm, 11,6 cm³) und Engnis (6,66 mm, Denis Wick 6BS) belegt, Länge des Engnisses, Kesseltiefe und Rückbohrung nicht — in 34m-6 Punkt (1) als Entscheid vorzulegen, Prüfstein Resonanz des Mundstücks 500–600 Hz. Kipppunkt: liegt die Schwelle der Trompete von LumiViz mit Doc Tab. II außerhalb der Spanne von Fletcher und lässt sie sich über den Ruhespalt nicht hineinstellen, wird der Satz von Fréour u. a. 2020 (µ 2, Güte 3, 8 mm, 0,1 mm) gegengerechnet. Verworfen: b (Fréour 2020 für die Trompete) — ohne Messung übernommen; c (das Alphorn wartet auf einen zweiten Auftrag) — die naheliegenden Suchwege sind ohne Fund gegangen. Berichte `../modellierung/lippe-rohr/recherche/2026-12-07_S249_quellen_lippe_druck_schwelle.md` (§10, §11) und `…/2026-12-07_S249_blech_lippe_druck_werkbank.md`.

✅ **HP6 a** (Patrik S249): **Die Posaune von LumiViz ist eine Tenorposaune; Zielgröße „Schwelle gegen die Messung“ ist die Zeile Tenor aus Gilbert, Leblanc & Vergez 2018 Abb. 4** — 751 / 944 / 1372 / 1779 / 2333 / 2888 / 3916 / 5109 Pa an den Naturtönen 1–8 (Courtois 601, Bohrung 12 mm; vier Posaunisten, mittlerer Druck im Mund beim *piano*-Spiel). Die Schwelle der Analyse darf unter diesen Werten liegen, nicht darüber. In 34m-6 wird die Bohrung der Vorlage gegen 12 mm geprüft. Befund S249: die acht Werte in Mattéoli u. a. 2021 Abb. 4 (0,65–5,75 kPa) sind die der Bassposaune (13,5 mm). Kipppunkt: erweist sich die Bohrung der Vorlage als Bassbohrung und liegt keine Tenorbohrung mit Quelle vor, wird neu vorgelegt. Verworfen: b (Zeile Bass, Bohrung 13,5 mm) — das Instrument spielt den Umfang einer Tenorposaune.

✅ **LR7 a** (Patrik S250): **Die Posaune wird die Conn 88H nach Braden 2006** — Mundstück und Mundrohr nach Abb. 5.3 (PDF S. 88, aus den Vektordaten vermessen: Mundstück 79,0 mm, Kessel 25,7 mm weit, 31,6 mm tief, 9,7 cm³, Engnis 7,4 mm, Rückbohrung auf 11,1 mm; Mundrohr mit Engstelle 12,0 mm, bei 261 mm 13,3 mm), Zug, Bögen und Schallstück (fünf Bessel-Stücke) nach Tab. 5.1 (PDF S. 89); die Zuglängen je Lage bleiben nach Willemsen u. a. 2021. Neue Zielgröße der Posaune ist die gemessene Eingangsimpedanz der 88H (Braden Abb. 8.3 / 8.4, Spitzen 2–13 aus den Vektordaten), mit benannter Abweichung der Höhe an den Spitzen 2–5 (Rechnung 20–60 % über der Messung, wie Bradens eigene Rechnung). Gerechnet (Lippe nach Mattéoli, 1. Lage): Resonanz des Mundstücks 546 Hz, Lage der Spitzen 2–12 rms 12 Cent gegen die Messung (Vorlage 41), Höhe rms Faktor 1,26, Schwelle / Tenor 0,84 … 1,63 an den Spitzen 2–8 (Vorlage 0,77 … 7,15). Befund zu HP6 a: die Bohrung der Vorlage (13,8–14,8 mm) ist die einer weit gebohrten Tenorposaune wie der 88H (13,9 mm), nicht die der Courtois 601 (12 mm); keine Fassung hält „nicht über der Messung“ mit der Lippe nach Mattéoli — der Anstieg über die Spitzen bleibt bei kleinerem Ruhespalt stehen und gehört zu Punkt (3). Kesseltiefe und Länge des Engnisses ändern Spitzen und Schwelle um wenige Prozent; es zählt die Engstelle aus Rückbohrung und Mundrohr. Kipppunkt: soll die Posaune eine eng gebohrte Tenorposaune sein, braucht es eine vermessene Bohrung (Auftrag an die Werkbank). Verworfen: b (Mundstück und Mundrohr nach Braden an der Bohrung der Vorlage) — zwei Quellen an verschiedenen Instrumenten, Schwelle oben höher (1,87), die Messung der 88H prüfte eine fremde Bohrung; c (Mundstück aus den Einzelmaßen von 34m-5) — vier angenommene Maße, kein Mundrohr. Probe `../modellierung/lippe-rohr/proben/2026-12-07_S250_posaune_mundstueck.cpp`.

✅ **LR8 a** (Patrik S250): **Die Lippe der Posaune: Masse und Breite nach Mattéoli u. a. 2021 (µ 9,1 kg/m², 12 mm), Güte 12 und Ruhespalt 0,141 m·Hz / f_L an den sieben gemessenen Schwellen der Tenorposaune (HP6 a) an der Bohrung nach LR7 a bestimmt** (Belegkraft „Rechnung an der Messung“, wie die Trompete nach HP5 a; ändert LR5 a). Gerechnet (Analyse am Tal über f_L): Schwelle / Messung 0,86 / 0,95 / 1,00 / 0,96 / 0,98 / 0,97 / 0,93 an den Naturtönen 2–8 — HP6 a hält ohne Ausnahme. Mit der Lippe nach Mattéoli (Güte 7, 0,074 m·Hz / f_L) 0,84 … 1,63; bei Güte 7 müsste der Ruhespalt am achten Naturton gegen null gehen, bei Güte 4 gibt es ab dem sechsten keinen, die gemessene Güte der Lippe (1,5–2,4, Newton 2009) trägt das Modell mit einem Freiheitsgrad nicht (benannte Lücke). Trompete nach HP5 a dazu gerechnet: Ruhespalt 0,592 / 0,433 / 0,386 / 0,311 / 0,297 mm an den Naturtönen 2–6 (f_L 246 / 342 / 453 / 588 / 704 Hz) an der Bohrung nach Soares, Gegenprobe Fletcher 4,5–5,9 Pa/Hz, der Kipppunkt von HP5 a greift nicht. Kipppunkt LR8: liegt die Schwelle am gestimmten Ton (34m-7) deutlich anders als am Tal der Analyse, wird am gestimmten Ton neu angepasst. Verworfen: b (Mattéoli unverändert, HP6 a auf „im Faktor 2“ gelockert) — an einer Bassposaune angepasst, die Abweichung liegt oben, wo sie die Lautheit über den Umfang treibt; c (Güte 7, Ruhespalt je Naturton) — am achten Naturton 6 µm. Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §3, Probe `…/proben/2026-12-07_S250_lippe_ruhespalt.cpp`.

✅ **LR9 a** (Patrik S250): **Das Alphorn bekommt die Lippe der Trompete von LumiViz nach HP5 a** — µ 9 kg/m², Güte 20, Breite 12 mm, Ruhespalt 0,592 mm · (f_L / 246 Hz)^(−0,66); Belegkraft „übertragen“, mit benannter Lücke (ändert HP5 a für das Alphorn). Gerechnet an der Bohrung nach LR3 a mit dem vermessenen Becher (Faktor 1,098, 3,486 m ohne Mundstück bei 20 °C): Schwelle der Analyse 339 / 637 / 970 / 1469 / 2222 / 4151 / 5757 / 6670 / 5916 / 5349 / 4696 Pa an den Naturtönen 2–12, das sind 3,7–15,6 Pa/Hz gegen gemessene 4–8 (Trompete, Fletcher & Tarnopolsky 1999) und 8–11 Pa/Hz (Tenorposaune, Gilbert u. a. 2018); Ton gegen n · Fis1 −59 Cent am zweiten Naturton, −4 … +17 an 3–12. Mit der Lippe nach Mattéoli liegt die Schwelle an den Naturtönen 7–9 bei 14–30 kPa, und 8 und 9 sprechen bei keiner Lippenfrequenz als erste an. Dazu gerechnet, ohne Entscheid: **der Haltepunkt LR2 hält** — Modensumme mit nicht negativ angepassten Gewichten und nachgeführten Frequenzen an den Spitzen 1–16 auf 0,0 Cent und höchstens 8,3 % (aus den Spitzen allein +9 … +98 % Höhe; frei angepasst wird der Durchgriff negativ), Schwelle B / A 0,97–1,20, Zeitschritt C / B 0,996–1,002 und höchstens +1,6 Cent an den Naturtönen 2–16, am erwarteten Ton über 3 s gemessen; das Maß des Prüfstands aus S248 (Wachstum über alle Frequenzen in 1,5 s) meldet am Alphorn den Nachbarton (Faktor 1,6–3,9) und wird in 34m-7 durch das Maß am Ton ersetzt; die Lücke „Spitzen 4–5“ aus AS2 a ist geschlossen. Kipppunkt: eine gemessene Schwelle oder ein gemessener Blasdruck am Alphorn oder Horn — dann wird daran angepasst. Verworfen: b (Lippe der Posaune nach LR8 a) — 8–12 kPa in der Mitte, dreimal über der gemessenen Spanne; c (Doc Tab. II unverändert) — 90 Pa am zweiten Naturton, Ruhespalt unterhalb des gemessenen Bereichs fortgesetzt. Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §3.3, §4, Probe `…/proben/2026-12-07_S250_alphorn.cpp`.

✅ **LR10 a** (Patrik S251, „Alle nach Empfehlung“): **Zielton der Taste des n-ten Naturtons am Alphorn ist n · Fis1 (46,249 Hz).** Der Stimmer stellt die Lippenfrequenz je Taste und Stärke so, dass der Ton im Dauerzustand darauf liegt (±10 Cent); was er nicht erreicht, wird als bekannte Abweichung mit Wert geführt (präzisiert LR4 a). Tafel: Naturtöne 1–22 auf den Tasten 30, 42, 49, 54, 58, 61, 64, 66, 68, 70, 72, 73, 74, 76, 77, 78, 79, 80, 81, 82, 83, 84 (der 23. fiele mit dem 22. auf Taste 84); Naturstimmung gegen die Taste bis −49 Cent (11.), +41 (13.), −31 (7., 14.). Gerechnet (Lippe T, Bohrung nach §4.1 der Herleitung): an der Schwelle lässt sich jeder Naturton außer dem zweiten auf n · Fis1 stellen (Schwelle 1,00–1,26 mal das Tal, am 5. 1,98, am 6. 1,59); die gleichstufige Taste ist an 7, 10, 11, 14 nicht erreichbar; im Dauerzustand liegt der Ton 5–25 Cent unter dem Ton an der Schwelle und wandert mit dem Blasdruck — gestimmt wird deshalb am Dauerzustand bei den Blasdrücken aus LR6, und die Streckung der Bohrung (LR3 a) wird dort neu bestimmt (rund 0,6 % kürzer, 3,46–3,47 m). Gegen Marcinnò Tab. 1 (Horn 3, Naturtöne 4–10) liegt das Tal des Modells an 4, 5, 6, 8, 9 auf ±9 Cent, an 7 und 10 um ∓30 Cent daneben (die Messung weicht dort selbst +36 / −32 Cent von der Reihe ab). Kipppunkt: halten die Blasdrücke aus LR6 ±10 Cent an mehr als einzelnen Tasten nicht. Verworfen: b (Zielton ist der Ton im Tal der Schwelle) — der Ton im Tal ist nicht der gespielte, an den Naturtönen 7–9 klingt dort bis zur dreifachen Schwelle nichts oder der Nachbarton. Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §6, Probe `…/proben/2026-12-07_S251_alphorn_tasten.cpp`.

✅ **LR11 a** (Patrik S251): **Taste 42 spielt den zweiten Naturton so hoch, wie die Lippe ihn stellt; die Abweichung ist bekannte Abweichung mit Wert aus 34m-7** (heute −43 Cent an der Schwelle am oberen Rand, −79 … −86 Cent im Dauerzustand an der Lippenfrequenz des Tals). Grund: die Spitze 2 der Bohrung nach den Quellen liegt 115 Cent unter der Reihe, der Ton der nach außen schlagenden Lippe höchstens 72 Cent darüber; Marcinnòs eigene FEM zeigt Spitze 2 ebenfalls 25–73 Cent unter den übrigen. Dazu Auftrag 42 an die Werkbank: gespielte Tonhöhe des zweiten (und dritten) Naturtons am Alphorn. Kipppunkt: findet sich eine Messung, nach der Spieler den Ton auf die Reihe bringen, stehen b oder ein anderes Lippenmodell neu an. Verworfen: b (Taste 42 stumm, Umfang ab dem dritten Naturton) — streicht ohne Beleg einen Ton, der am Alphorn gespielt wird; c (zylindrisches Stück am Mundrohr, bis Spitze 2 auf der Reihe liegt) — als LR3 b gerechnet und verworfen (die Reihe springt, Spitze 9 ohne Schwelle).

✅ **LR12 a** (Patrik S251, „Alle nach Empfehlung“): **Die Geschwindigkeit des Hinwegs im Zylinder ist c + β · (p⁺ − p⁺₀) / (ρc); p⁺₀ ist der Gleichanteil von p⁺ aus einem Tiefpass mit 2 Hz. Zurück läuft die Welle linear.** Ursache der Tonverschiebung an der Schwelle (AS1 a, Punkt (7)): die Vorlage rechnet die Geschwindigkeit aus dem ganzen p⁺, dessen Gleichanteil (mittlerer Fluss der Lippe, an der Schwelle 540–950 Pa) nur den Hinweg beschleunigt. Belegt in beide Richtungen am Zeitschritt nach 34m-6 (2), Ton gegen die Analyse an den Spitzen 2–8: linear +0,4 … +0,8 Cent (Posaune) und −0,1 … +2,4 (Trompete), wie die Vorlage +1,7 … +2,2 und +1,3 … +3,5, linear mit dem Gleichanteil als fester Geschwindigkeit dasselbe auf 0,1 Cent, ohne Gleichanteil wie linear. Mit Mundstück und Lippe nach LR7 a / LR8 a / HP5 a hält jede Art ±10 Cent; die bekannte Abweichung des Prüfstands (Trompete Spitze 8) entfällt in 34m-7. Über der Schwelle: Schmettern (Schwerpunkt des Spektrums am Ende des Zylinders) auf 1–5 % wie die Vorlage, Ton an den Spitzen 4–8 bis zur sechsfachen Schwelle −0,2 … +3,7 Cent gegen linear (Vorlage +1,2 … +6,4); Eckfrequenz 2 statt 10 Hz ändert höchstens 2 % und 0,3 Cent. Kipppunkt: der Tiefpass wird beim Anstoß einer Note hörbar (in 34m-7 am Einschwingen prüfen). Verworfen: b (beide Richtungen mit c + β · p± / (ρc)) — zieht den Ton an Spitze 2 der Posaune um +12,8 Cent, Schwerpunkt bis 30 % tiefer, mit größerem β unruhig; c (wie die Vorlage, der Stimmer gleicht aus) — lässt einen bekannten Fehler stehen, der mit dem Blasdruck wächst. Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §7, Probe `…/proben/2026-12-07_S251_schmettern.cpp`.

✅ **LR13 a** (Patrik S251): **Der Zylinder der Schleife trägt die Aufsteilung der ganzen Bohrung: β_eff = 1,2 · ∫ D₀ / D dx über die ganze Bohrung, geteilt durch dasselbe Integral über den Zylinder, je Zuglage oder Griff gerechnet** (Posaune 1,96 in der 1. bis 1,63 in der 7. Lage, Trompete offen 1,50); Belegkraft „Rechnung“. Zielgröße ist das Brassiness-Potential B = (1 / L_ecl) · ∫ D₀ / D dx (Logie 2012 Gl. 2.19): die Conn 88H gibt 0,67 (1. Lage) bis 0,69 (7. Lage) gegen 0,70 (Tenorposaune, Myers u. a. 2010 Abb. 5), die Trompete nach Soares 0,71; im Zylinder allein liegen 0,41–0,51 und 0,57. D₀ ist als kleinster Durchmesser hinter dem Mundstück gelesen (Annahme; mit dem Durchmesser des Zugs 0,77). Gerechnet an der Posaune bei dreifacher Schwelle: Schwerpunkt 471 / 838 / 1090 / 2279 Hz an den Spitzen 2 / 4 / 6 / 8 statt 415 / 619 / 767 / 1222 Hz mit β 1,2. Benannt: über 17 kPa (nicht gespielt) springt die Posaune mit β_eff 1,96 an Spitze 8 in ein tieferes Register; eine Messung des Schwerpunkts über dem Pegel (Myers u. a. 2012) fehlt. Das Alphorn hat B 0,25, unter jedem Instrument bei Myers (Tuben 0,37–0,39) — stützt LR2 a. Kipppunkt: Myers u. a. 2012 liegt vor und der gerechnete Anstieg passt nicht, oder die Lesart von D₀ erweist sich als falsch. Verworfen: b (β 1,2 nur im Zylinder, der Rest als Lücke) — trägt 61–74 % (Posaune) und 80 % (Trompete) der Aufsteilung. Probe `…/proben/2026-12-07_S251_brassiness.py`.

✅ **LR14 a** (Patrik S252, „Alle nach Empfehlung“; **Haltepunkt LR6 geschlossen**): **Der Blasdruck einer Taste ist die Schwelle S des Modells am gestimmten Ton mal einem Faktor — 1,25 im Pianissimo bis 3,4 im Fortissimo, geometrisch über die Expression.** S bestimmt der Stimmer je Taste; das Fortissimo endet spätestens am Ende der Kennlinie (dort kippt der Lauf in ein anderes Schwingungsbild, der Pegel fällt um 5–15 dB); der feste Deckel 14 kPa entfällt. 3,4 ist der Median größter / kleinster Blasdruck bei Velut 2016 Abb. 12.3 gegen Doc u. a. 2023 Tab. I (4,4 / 3,6 / 2,9 / 3,4 / 3,1) und bei Fletcher & Tarnopolsky 1999 Abb. 1 (3,4 / 3,3 / 2,4 / 3,8 / 4,2 / 3,4); 1,25 ist vorläufig und wird mit LR16 a am Einschwingen festgelegt. Das Gefälle des Pegels über den Umfang bleibt, wie gemessen. Gerechnet an Kennlinien je Ton über den Blasdruck (Posaune 1. und 7. Lage, Trompete; 66 Stellen aus 22 Tönen mal pp / mf / ff; Ton über die Lippenfrequenz gehalten, Pegel in 1 m aus dem Fluss am offenen Ende): Stellen ohne stehenden Ton 7 (alle pp, in 2,5–4 s nicht eingeschwungen), Dynamik je Taste 11–21 dB(A), Pegel über den Umfang pp / mf / ff 26 / 25 / 16 dB(K) an der Posaune und 18 / 15 / 13 an der Trompete, Kessel im Fortissimo −5 … −20 kPa. Gegen außen: die Trompete trifft Fletcher & Tarnopolsky am größten Blasdruck auf −4,5 … +0,7 dB(A) in 1 m, am kleinsten liegt sie 2,5–9,5 dB darüber (der Ton setzt im Modell hart ein: schon bei 1,25 · S 72–103 dB(A); gemessene Dynamik 19–37 dB(A) — benannte Lücke). Kipppunkt: soll LP3 a (Spanne ≤ 15 LU) am Blech ohne Ausnahme gelten, braucht es einen Ausgleich im Pegel je Taste, nicht im Blasdruck. Verworfen: b (gemessene Blasdrücke je Instrument) — die Schwelle des Modells ist 0,51- bis 1,45-mal die gemessene, pp liegt an 19 Stellen unter dem ersten stehenden Ton, für ff der Posaune und für das Alphorn ist nichts gemessen; c (gleiche Lautheit je Taste) — der leiseste Ton der höchsten Taste ist lauter als der lauteste der tiefsten, in der 1. Lage der Posaune bleiben −10,5 dB Dynamik; d (heutiger Weg 1,3 … 6 · S, höchstens 14 kPa) — gibt tiefen Tönen mehr als jeder gemessene Spieler (Kessel bis −27 kPa) und nimmt den hohen mit dem Deckel die Dynamik (0 dB an Spitze 10). Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §8.1–§8.3, Proben `…/proben/2026-12-07_S252_kennlinie_schleife.cpp`, `…_wege.py`.

✅ **LR15 a** (Patrik S252): **Das Alphorn bekommt die Lippe nach Doc, Vergez & Hannebicq 2023 Tab. II unverändert** — µ 9 kg/m², Güte 20, Breite 12 mm, Ruhespalt 0,242 mm · (f_L / 235 Hz)^(−0,333); Belegkraft „übertragen“, mit benannter Lücke (**ändert LR9 a**, dessen Kipppunkt greift: mit der Lippe T tragen die Naturtöne 7–9 ihre Tonhöhe nicht). Gerechnet am Kennfeld Blasdruck × Lippenfrequenz (33 Lippenfrequenzen, acht Blasdrücke, 12 s je Lauf, Schwelle S am Ort „Ton an der Schwelle auf n · Fis1“): ±10 Cent sind bei 1,25 · S an allen Naturtönen außer dem zweiten und dritten (−10,2) erreichbar, bei 2 · S an allen außer dem zweiten (mit T an 8 und 10 von 16); S 4,4–10,8 Pa/Hz an den Naturtönen 5–12 (T 9,0–20,2; gemessen an der Trompete 4–8, an der Tenorposaune 8–11); Fortissimo am neunten Naturton 12,8 kPa (T 26,8); leisester Ton der Naturtöne 5–16 86–98 dB(A) (T 96–106). Benannte Abweichung: an den Naturtönen 1–4 liegt die Schwelle bei 0,7–2,0 Pa/Hz, unter der gemessenen Spanne. Tafel der Naturtöne (Herleitung §6.2) und Streckung der Bohrung werden in 34m-7 mit dieser Lippe neu gerechnet; LR11 a hält (der zweite Naturton liegt bei jeder Lippe 42–75 Cent unter der Reihe). Kipppunkt: eine gemessene Schwelle am Alphorn (Auftrag 42), oder die tiefen Töne sprechen im Hörtest zu leicht an. Verworfen: b (T bleibt, die verfehlten Naturtöne und das Fortissimo über 25 kPa als bekannte Abweichungen) — verfehlt acht Töne in der Mitte des Umfangs statt vier am unteren Rand. Herleitung §8.4, Proben `…/proben/2026-12-07_S252_kennlinie_alphorn.cpp`, `…_feld.py`.

✅ **LR16 a** (Patrik S252; **ersetzt S271 durch LR16 a (neu), siehe 34m-8** — Bericht 43 zeigt keinen Überschwinger des Mundrucks): **Der Tonbeginn bekommt einen Zungenstoß — einen kurzen Überschwinger des Blasdrucks, hergeleitet in 34m-8; die Einschwingzeit wird Zielgröße je Instrument.** Größe und Dauer des Stoßes und die Zielwerte kommen aus Quellen (Auftrag 43 an die Werkbank: gemessene Einschwingzeiten von Blechblasinstrumenten, Mundruck am Tonbeginn); danach wird der Faktor für pp aus LR14 a am Einschwingen festgelegt. Gerechnet (Zeit, ab der der Hub im Kessel dauerhaft über dem halben Endwert bleibt; Posaune und Trompete): ohne Anstoß 0,4–3,6 s bei 1,25 · S, 0,1–1,2 s bei 2 · S; bei 1,5 · S mit Anstieg in 20 ms 0,24–1,52 s, in 1 ms 0,12–0,88 s, dazu ein Überschwinger um das Dreifache über 20 ms 0,01–0,31 s (nur ein Anhalt, nichts davon ist gemessen). Am Alphorn ohne Anstoß bei 2 · S 0,3–8,7 s; mit Anstoß nicht gerechnet. Kipppunkt: findet die Werkbank nichts Messbares, bleibt der Stoß eine Annahme mit benannter Lücke und wird am Hörtest gestellt. Verworfen: b (kein Anstoß, Faktor für pp 2,0) — lässt 0,1–1,2 s stehen und kostet Dynamik (zwischen 2 · S und 3,4 · S 6–9 dB). Herleitung §8.2, Ausgabe `…/proben/2026-12-07_S252_anstoss.txt`.

✅ **LR17 a** (Patrik S252, „Alle nach Empfehlung“; **Haltepunkt Umfang**, Posaune): **Die Posaune wird mit den Tasten 34 (B♭1) und 41–74 (F2 … D5) ausgeliefert.** Das Fortissimo einer Taste endet am ersten Abfall ihrer Kennlinie (an C5 bei 3,2 · S); an Cis5 und D5 trägt die Kennlinie bis 2,06 · S (17,6 / 23,8 kPa), die kleinere Dynamik (7,5 / 6,5 dB) ist bekannte Abweichung mit Wert. E2 (40) und 75–77 werden nicht ausgeliefert, mit benannter Lücke: E2 läge im Tal erst bei 1,413 m Zug (Anschlag 1,06 m) und klingt am Anschlag über die Lippe erst ab 2,5 · S mit rund 2 dB Dynamik; 75–77 brauchen 21–99 kPa. Gerechnet (der Zug stimmt: Ton im Tal auf der Taste): 42–72 tragen pp / mf / ff auf ±1 Cent, F2 über die Lippe; Schwelle am gestimmten Ton 0,73–1,08-mal Gilbert Tenor — **der Kipppunkt von LR8 a greift nicht**; Pegel über 41–72 pp / mf / ff 20,5 / 18,1 / 14,5 dB(K); der Pedalton steht mit Zungenstoß bei jeder Stärke; die längere Lage derselben Taste ist 0,8–1,3 dB lauter. Benannt: der Zug steht weiter draußen als am Instrument (B♭2 0,244 m, B♭3 0,141 m), weil die nach außen schlagende Lippe 83–153 Cent über der Spitze spielt. Kipppunkt: ein Lippenmodell, das näher an der Spitze spielt — dann trüge E2 am Anschlag. Verworfen: b (nur 34, 41–72) — streicht zwei Töne, die klingen; c (Zug auf 1,41 m verlängert) — 71 statt 53 cm Auszug ist keine Posaune. Herleitung §9.2, §9.7 (5), Proben `…/proben/2026-12-07_S252_umfang_posaune.cpp`, `…_posaune_raender.cpp`.

✅ **LR18 a** (Patrik S252; Haltepunkt Umfang, Trompete): **Die Trompete bekommt eine vermessene Bohrung einer echten B♭-Trompete mit gemessener Eingangsimpedanz als Zielgröße** (wie die Posaune nach LR7 a). Erster Weg: die Smith-Watkins aus Harrison-Harsley 2018 Abb. 4.15 / 4.16 (S. 130–131) aus den Vektordaten vermessen; zweiter Weg: Auftrag 44 an die Werkbank (OpenWInD / Besson E0925 mit Stimmung, Tournemenne u. a. 2019, Herkunft des Soares-Prototyps). Umfang, Ruhespalt der Lippe (HP5 a) und der Vergleich mit Fletcher werden an dieser Bohrung neu gerechnet; bis dahin gilt die Soares-Bohrung mit Stimmzug nur als Arbeitsstand. Befund: die Bohrung nach Soares (ein Labor-Prototyp, Ventillängen der Vorlage gerechnet) steht nicht in B♭ — Ton im Tal an den Naturtönen 2–6 +181 / +42 / +20 / +66 / +73 Cent, mit 49,8 mm mehr Zylinder +119 / −3 / −48 / +1 / +19; alle 29 Tasten 54–82 tragen dann pp / mf / ff, aber mit untypischen Griffen, einem Sprung von 19,7 / 14,4 / 10,1 dB(A) zwischen H3 und C4, Schwellen bis 2,34-mal Doc Tab. I und 26,5 / 21,3 / 18,9 dB(K) über den Umfang. Nicht gerechnet: der Weg a selbst. Kipppunkt: Abb. 4.15 lässt sich nicht vermessen und die Werkbank findet nichts Belegtes — dann b mit benannter Lücke. Verworfen: b (Soares mit Stimmzug ausliefern, Sprung und Griffe als bekannte Abweichungen) — liefert ein Instrument, das keine B♭-Trompete ist, während jede Zielgröße an einer gemessen ist. Herleitung §9.3, §9.7 (2), (8), Probe `…/proben/2026-12-07_S252_umfang_trompete.cpp`.

✅ **LR19 a** (Patrik S252; Haltepunkt Umfang, Alphorn): **Das Alphorn wird mit den Naturtönen 2–21 (Tasten 42–83) ausgeliefert; die Bohrung wird im mf an der Mitte des klingenden Bereichs gestimmt — Kegel mal 0,9933, 3,457 m ohne Mundstück** (in der Herstellerspanne 3,40–3,47 m; **ändert die Tafel aus LR10 a**, präzisiert LR3 a). Der 1. und der 22. Naturton werden nicht ausgeliefert, mit benannter Lücke (der 1. strahlt bei 46 Hz 28 dB schwächer ab als bei 370 Hz: 58–65 dB(A), Einschwingen 5–12 s, mehr Blasdruck verstimmt ihn; der 22. spricht bei keiner Lippenfrequenz zuerst an). Bekannte Abweichungen mit Wert: der 2. Naturton (LR11 a, −54 … −64 Cent), der 5. und 6. im pp (+15 / +12 Cent, ab rund 1,5–2 · S auf der Reihe). Gerechnet mit der Lippe D: 3, 4, 7–21 tragen pp / mf / ff auf ±10 Cent (der 14. im ff in einem Bereich von 0,9 % der Lippenfrequenz); Haltepunkt LR2 hält an den Spitzen 1–16 und für die Schwelle an 2–21, an 17–20 liegt die Höhe der Modensumme bei −11,3 … −12,3 % (Grenze 10 % — in 34m-7 mit mehr Moden); bis 6 · S kein Ende der Kennlinie; Pegel über die Naturtöne 4–12 rund 20 dB(K). Der Zungenstoß ändert nie, welcher Naturton klingt, verkürzt um den Faktor 2,5–4 und reicht unten nicht (Naturtöne 2–4 im mf 0,9–3,2 s). Kipppunkt: Auftrag 42 bringt gemessene Spieltöne, die zu 3,481 m passen, oder der Faktor für pp muss am Alphorn ohnehin höher liegen. Verworfen: b (3,481 m, an der Schwelle gestimmt) — verfehlt den 3. Naturton (−10 … −12 Cent), den 14. im ff (−16) und die Herstellerspanne um 11 mm. Herleitung §9.4, §9.7 (6), Proben `…/proben/2026-12-07_S252_umfang_alphorn.cpp`, `…_alphorn_kurz.cpp`.

✅ **LR20 a** (Patrik S252; Abstrahlung): **Schleife: Abstrahlfilter fester Länge 512 Takte, zwei Sätze nach Zuglänge bzw. Griff gemischt** (≤ 0,27 dB an den Teiltönen 1–40, ≤ 0,06 dB im bewerteten Pegel; wie `firAus` 0,6–1,8 dB, mit dem einen Satz der Mitte bis 2,6 dB an den Enden des Zugs). **Offenes Ende: eine über den ganzen Bereich gültige Näherung des unbeflanschten Rohrs, Beiwerte an der Quelle nachgelesen** (Silva u. a. 2009; heute Z_c · (ka²/4 + 0,6133 i · ka) ohne Grenze — die Teiltöne liegen bei 2 / 4 / 8 kHz um 1,9 / 6,3 / 11,9 dB (Posaune) zu tief, Schwellen und Gesamtpegel sind unter 2 % und 1 dB berührt). **Alphorn: der Ausgang läuft über Moden bis rund 5 kHz mit Polen aus den Nullstellen des Nenners (C · Z_L + D); das wird vor 34m-7 in einer eigenen Herleitung mit Fable gerechnet**, samt der Frage, ob die falschen Güten (um 1110 Hz 1,5–1,7 statt 40–50, aus der Halbwertsbreite der Spitzen von |Z|) die Kopplung an die Lippe über 1 kHz treffen. Die fehlende Richtwirkung bleibt benannte Lücke: an der gestimmten Trompete liegt das Modell am größten gemessenen Blasdruck 3,5–6,5 dB(A) unter Fletcher & Tarnopolsky 1999; ebenso benannt: die Steigung 8–9 dB je Verdopplung des Blasdrucks gegen gemessene rund 15. Kipppunkt: die Pole aus dem Nenner halten ±0,5 dB nicht — dann b. Verworfen: b (Alphorn mit einem Filter von 4096 Takten vom Fluss der Lippe, 0,16–0,68 dB) — 4352 Multiplikationen je Takt und die falschen Güten bleiben im Kern; c (wie heute) — mehrere dB Fehler im Bereich, den das Schmettern trägt. Herleitung §9.6, §9.7 (3), (7), Proben `…/proben/2026-12-07_S252_abstrahlung_*.cpp`, `…_abschluss_*.cpp`.

✅ **LR21 a** (Patrik S252; Wächter): **Die Instrumente der Klasse 7 bekommen im Wächter `Loop Level LP3 a` eine eigene Grenze von 22 LU** (wie die Harfe nach LP4 a), mit dem Grund „gemessenes Gefälle des Pegels über den Umfang, Fletcher & Tarnopolsky 1999 Abb. 1“ (12 dB(A) am größten, 30 am kleinsten Blasdruck); **die Zeile 34m-9 heißt damit „LP3 a mit der eigenen Grenze der Klasse“**. Der Wert wird in 34m-9 am gebauten Instrument an der Messkette des Wächters (jede dritte Taste, Anschlagstufe −3, Einzelton 500 ms, Momentary-Maximum) bestätigt; gerechnet ist bisher am Dauerton: Posaune 20,5 / 18,1 / 14,5 dB(K) bei pp / mf / ff, Alphorn rund 20 über die Naturtöne 4–12. Kipppunkt: die Trompete mit der Bohrung nach LR18 a liegt deutlich über 22 LU, oder das Gefälle ist beim Spielen zu groß. Verworfen: b (Kurve des Pegels je Taste auf 15 LU) — nimmt ein gemessenes Gefälle weg; die 15 LU haben selbst keine Herleitung. Herleitung §9.7 (9).

✅ **LR22 a** (Patrik S252, „Alle nach Empfehlung“): **Die Trompete wird die Smith-Watkins-B♭-Trompete nach Harrison-Harsley 2018 Abb. 4.15** (PDF S. 152, gedruckt 130; 59 Punkte aus den Vektordaten, 1,3813 m, Maße von J. Chick; Mundstück Kelly Screamer: Kessel Radius 8,67 mm auf 2,04 mm in 12 mm, Rückbohrung auf 4,05 mm bei 87 mm, Mundrohr auf 5,876 mm bei 318 mm, Schallstück bis 63,5 mm), **mit 58,1 mm Stimmzug im mf am Dauerzustand gestimmt** (Bohrung 1,4394 m; erfüllt LR18 a über den ersten Weg). Die Lippe bleibt nach HP5 a (µ 9 kg/m², Güte 20, 12 mm) mit dem Ruhespalt 0,448 mm · (f_L / 246,4 Hz)^(−0,608), an Doc Tab. I an dieser Bohrung bestimmt (4,2–5,6 Pa/Hz; ersetzt das an der Soares-Bohrung bestimmte Gesetz aus der Herleitung §3.2). Zielgröße ist die gemessene Eingangsimpedanz desselben Instruments (Abb. 4.16, Spitzen 1–13: 81,3 … 1504,3 Hz), mit benannter Abweichung der Lage (Rechnung +22 … +36 Cent, Höhe −1 … +16 %, wie die Rechnung der Autorin, die `gemeinsam/Rohr` auf 3–8 Cent trifft). Griffe sind die Standardgriffe; die Ventile sind drei feste Zuglängen (0,0876 / 0,1803 / 0,2786 m, gerechnet), Kombinationen als Summe. Gerechnet je Taste 54–82 am Kennfeld (Schwelle je Lippenfrequenz): ±10 Cent tragen pp 28, mf 28, ff 29 von 29; offene Naturtöne 2–6 im mf +6,2 / −5,4 / 0,0 / −6,5 / +2,2 Cent; Pegel über den Umfang 14,3 / 13,9 / 13,3 dB(K) (Soares 26,5 / 21,3 / 18,9 — die eigene Grenze aus LR21 a braucht die Trompete damit nicht); größter Sprung am Registerwechsel 6,2 dB(A) (Soares 19,7); Fletcher GC am größten Druck −3,6 … −7,5 dB(A). Bekannte Abweichungen mit Wert: H3 mit Griff 123 (+16,9 / +14,1 / +8,7 Cent bei pp / mf / ff), die Schwelle an Ventilkombinationen (C4 1,99, H3 2,74-mal Doc), das flache Lead-Mundstück gegen Docs Bach 1½C. Für 34m-7 benannt: der Bereich der Lippenfrequenz auf ±10 Cent ist 1–3 % breit, das Ende der Kennlinie liegt an Fis4 und G4 bei 4 · S. Auftrag 44 bleibt für gemessene Ventillängen und die Abstrahlimpedanz. Kipppunkt: Auftrag 44 bringt eine B♭-Trompete mit Standardmundstück und gemessenen Ventilen, oder der schmale Bereich trägt den Stimmer nicht. Nicht gerechnet: das Lippengesetz an der im mf gestimmten Bohrung, ein dritter Ventilzug mit Trigger. Verworfen: b (auf Auftrag 44 warten) — der einzige bekannte Kandidat (Besson, 2,07 m) ist vermutlich keine B♭-Trompete; c (Soares mit Stimmzug). Herleitung `../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §10.1, Proben `…/proben/2026-12-07_S252_trompete_sw.py`, `…_trompete_sw.cpp`, `…_trompete_sw2.cpp`.

✅ **LR23 a** (Patrik S252): **Der modale Resonator des Alphorns führt Pole aus der Übertragung 1 / (C · Z_L + D) und komplexe Residuen — 32 Pole bis 1,5 kHz, angepasst bis zum letzten Pol** (passiv: kleinster Realteil der abgetasteten Form bis 24 kHz +0,163 MΩ, Durchgriff +1,00 MΩ; präzisiert LR2 a und LR20 a). Der Kern rechnet je Mode z[k] = e^{p·dt} · z[k−1] + dt · u[k], p = Σ 2 Re(g · z), Durchgriff D = dt · Σ 2 Re g. **Der Ausgang läuft über eine eigene Bank von 125 Moden bis 6 kHz mit komplexen Gewichten und Bandgrenze**, vom Fluss der Lippe getrieben, ohne Rückwirkung (Teiltöne ≤ 0,42 dB, bewerteter Pegel −0,31 dB; im Zeitschritt −0,09 / +0,20 dB(A) gegen die genaue Übertragung). Befund: die Güten aus der Halbwertsbreite der Spitzen von |Z| (`impedanceModes`) sind an den Moden 16–21 1,15- bis 2,4-mal und ab Mode 22 (1002 Hz) 40- bis 83-mal zu klein; mit richtigen Polen und reellen Gewichten sprechen die Naturtöne 8–10 am Tal nicht mehr zuerst an (am Buckel der Schwelle entscheidet die Phase zwischen den Spitzen). Gerechnet mit der Fassung a: Spitzen 1–16 ≤ 1,16 Cent und −8,5 %, 17–22 ≤ 1,36 Cent und −6,0 % (alt −11 … −12 % an 17–20 — der Haltepunkt LR2 hält damit an allen 22), Schwelle B / A 1,03–1,20 an 2–21, Zeitschritt C / B 1,008–1,039. **LR19 a hält:** im Kennfeld bei pp und mf ändert sich kein Naturton 2–21 um mehr als 4,4 Cent oder 0,7 dB, kein Urteil kippt, der Median der Streckung liegt bei −0,7 Cent. Mehr Pole sind nicht passiv (53 bis 2 kHz angepasst: Schwelle 1,006–1,047, Realteil −7700 MΩ bei 2498 Hz) oder ungenauer (1,45 / 1,63). Für 34m-7 benannt: das Schwellenmaß „am Ton in 3 s“ ist am 8. Naturton falsch positiv (12 s nötig); der 1. und 2. Naturton klingen im pp in 12 s nicht. Kipppunkt: der Kern wird im Fortissimo unruhig (nicht gerechnet) oder die Rechenzeit reißt (rund 1260 Multiplikationen je Takt). Verworfen: b (Resonator wie heute, Abweichungen benannt) — trägt nur zufällig, mit Güten, die um den Faktor 40–83 daneben liegen. Herleitung §10.2, Proben `…/proben/2026-12-07_S252_alphorn_pole.cpp`, `…_alphorn_komplex.cpp`.

Vor 34m-7 offen aus 34m-6 (S252): nur noch die Abschlussimpedanz an der Quelle (LR20 a, Auftrag 44); **34m-7 kann beginnen**, der Abschluss wird nachgezogen. **Erledigt S253:** die Beiwerte der Näherung des unbeflanschten Rohrs sind am Seitenbild von Silva u. a. 2008 (arXiv 0811.3625, Fassung von J. Sound Vib. 322, 2009) Tab. 1, S. 12, nachgelesen — a₁ 0,800, a₂ 0,266, a₃ 0,0263, b₁ 0,0599, b₂ 0,238, b₃ −0,0153, b₄ 0,00150, η 0,6133, β 1/2, |R| = (1 + a₁x) / (1 + (β + a₁)x + a₂x² + a₃x³), L/a = η (1 + b₁x) / (1 + b₂x + b₃x² + b₄x³), x = (ka)²; gleich der Probe `…/proben/2026-12-07_S252_abschluss.hpp`; die Tafel gilt für exp(−jωt), der Kern rechnet mit exp(+jωt) und nimmt deshalb R = −|R| e^(−2ikL) (für kleine ka gleich der heutigen Näherung). Auftrag 44 bleibt für gemessene Ventillängen. Für 34m-7 vorgemerkt (ohne Entscheid): der Stimmer bestimmt je Taste die Schwelle am gestimmten Ton und das Ende der Kennlinie als **ersten** Abfall (darüber liegen Inseln); am Alphorn sucht er die Lippenfrequenz im Kennfeld, nicht mit einer Sekante; das Pianissimo stellt er eigens (bei fester Lippe wandert der Ton nahe der Schwelle bis 36 Cent); der Faktor für pp liegt mit Zungenstoß bei 1,05–1,10 statt 1,25 (Dynamik bei 1,10 · S 13–28 dB(A)) und hängt an der Größe des Stoßes aus Auftrag 43 (mit dem Sechsfachen über 20 ms steht jeder Ton innerhalb 0,5 s ab 1,10 · S, mit dem Dreifachen erst bei 1,25 · S); `InstrumentMeasure` bekommt den Pegel in 1 m aus dem Fluss am offenen Ende als Messgröße (gegen das Spektrum des Zeitsignals auf 0,03 dB geprüft); die Moden des Alphorns nach dem Nachführen sortieren; der Hub im Kessel beträgt das 0,8- bis 5-Fache des Blasdrucks.

**Teilplan 34m-7 (Patrik S253, „Alle nach Empfehlung“).** Vorher gegengelesen (S253): die Zahlen aus der Herleitung §9.7
und §10, die in die Tafel gehen, an den Ausgaben der Proben und an den Quellen — Bohrung und gemessene Spitzen der
Smith-Watkins (`…_S252_trompete_sw.txt`), Gesetz des Ruhespalts der Trompete (nachgerechnet: 0,448 mm, Exponent −0,609,
Reste ±6 %), Ventilzüge aus L = 1,4725 m, Doc u. a. 2023 Tab. I (S. 6) und Tab. II (S. 30; das Gesetz der Lippe D trifft
die fünf Werte auf 0,004 mm), Silva u. a. Tab. 1 (oben), Streckung, Pole, Passivität und Kennfeld des Alphorns
(`…_S252_alphorn_komplex.txt`); alles stimmt. Die Rechenfassung 2 ersetzt die Rechenfassung 1 (wie ZB1 a).

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 34m-7a | Bausteine unter `gemeinsam/`: Abschluss nach Silva über den ganzen Bereich (oben); Eingangsglied als Zweitor (h_zz, h_zr, h_tu, h_rr je 512 Takte, Herleitung §2.1); Reflexion fest 2048 Takte und Abstrahlfilter 512 Takte, je zwei Sätze nach Zuglänge bzw. Griff gemischt (LR20 a); modaler Resonator mit Polen aus der Übertragung 1 / (C · Z_L + D), komplexen Residuen und einer Ausgangsbank von 125 Moden mit Bandgrenze (LR23 a, LR24 a; der Ausgang nach LR27 a als Bank und FIR 1024, die Abstrahlung nach LR26 a) | die Schleife trifft die genaue Impedanz auf ±5 Cent und ±10 % (§2.2), der Resonator ist passiv, Spitzen und Schwelle B / A wie §10.2. **Haltepunkt**, falls nicht |
| 34m-7b | Kern Rechenfassung 2: Art des Resonators je Instrument (`loop` / `modal`); Schmettern nach LR12 a (Tiefpass 2 Hz) mit β_eff je Zuglage bzw. Griff nach LR13 a; Lippe je Instrument (LR8 a, HP5 a, LR15 a) mit dem Ruhespalt nach LR25 a; Blasdruck S · 1,25 … 3,4 bis zum Ende der Kennlinie (LR14 a); Bohrungen nach LR7 a, LR22 a, LR19 a; Umfänge nach LR17 a, LR22 a, LR19 a (Alphorn mit der Tafel der Naturtöne aus LR10 a, die übrigen Tasten stumm); Quellen je Wert (QM1 a) | der Kern trifft die Proben an je drei Tönen je Instrument (Ton, Schwelle, Pegel) |
| 34m-7c | Rechenzeit: die Skalarprodukte mit AVX, zur Laufzeit gewählt (wie RK2 a), Bit für Bit gleich wie skalar; Messung mit Taktprobe | ≤ 4,6 % der Echtzeit (RZ7 a: je Ton mit ruhendem oder einzeln bewegtem Zug bzw. Hand). **Haltepunkt**, falls nicht: Glied 256 und Reflexion 1024 (§2.2 / §2.3 halten an den Spitzen ab 2) als Entscheid (Probe skalar 10,5 %) — erledigt S270 |
| 34m-7d | Stimmer neu: je Taste die Schwelle am gestimmten Ton, das Ende der Kennlinie als erster Abfall (neue Kurve), Zug, Griff und Lippe im Dauerzustand bei pp, mf, ff, das Pianissimo eigens; am Alphorn im Kennfeld, nicht mit einer Sekante; Dauer gemessen | die Zahlen aus §9 und §10 halten je Taste ±10 Cent, sonst bekannte Abweichung mit Wert — erledigt S270 (BS2 a) |
| 34m-7e | Messkette in `InstrumentMeasure`: Pegel in 1 m aus dem Fluss am offenen Ende; Schwellenmaß am Ton (Alphorn 12 s); Wächter „jede Taste des Umfangs spricht an“ mit den bekannten Abweichungen mit Wert (Taste 42 nach LR11 a, Naturtöne 5 und 6 im pp, H3 mit Griff 123, Dynamik an Cis5 und D5) | Wächter grün, rot bei absichtlich verstimmten Werten — erledigt S270 (WB1 a) |
| 34m-7f | Messfall `LUMIVIZ_34M_MEASUREMENT=<datei.md>` mit allen Zielgrößen aus 34m-6 je Instrument; `werte/blech_ic.txt` mit Vermerk neu (Journal); IC-Fälle mit Grund angepasst | die Zielgrößen aus 34m-6 am gebauten Kern wie am Prüfstand — erledigt S270 |

Prüfung je Teilschritt nach MT1 a (eng unter Release-clang); am Ende von 34m-7f die engen Fälle unter Testing-MSVC; der
volle Lauf bleibt bei 34m-11. Modell Opus.

✅ **LR24 a** (Patrik S253): **Die Pole und Residuen des Alphorns rechnet `prepare` beim Laden aus der Bohrung**, wie
heute die Filter der Schleife; die Tafel trägt nur die Bohrung und die Zahl der Pole. Grund: die Bohrung bleibt die
einzige Quelle — eine Änderung im Creator führt die Pole mit, eine Tafel kann nicht in sich widersprechen. Kipppunkt:
braucht die Anpassung beim Laden deutlich über eine Sekunde, dann b mit Abdruck der Bohrung als Wächter. Verworfen: b
(der Stimmer legt die Pole als Werteliste in die Tafel) — eine Liste, die nicht zur Bohrung passt, klingt still falsch.

✅ **LR25 a** (Patrik S253): **Der Ruhespalt der Lippe steht als Gesetz H0 = H_ref · (f_L / f_ref)^k in der Tafel — drei
Werte `lipGap`, `lipGapFrequency`, `lipGapExponent`** (ersetzt den festen Wert `lipGap`): Posaune 0,141 m·Hz / f_L
(k = −1, LR8 a), Trompete 0,448 mm bei 246,4 Hz, k = −0,608 (LR22 a), Alphorn 0,242 mm bei 235 Hz, k = −0,333 (LR15 a).
Grund: die Quellen geben das Gesetz, nicht Werte je Taste; es gilt auch zwischen den Tasten (Vibrato, Bend, Fall). Kipppunkt:
greift der Kipppunkt von LR8 a am gestimmten Ton (die Posaune je Taste neu angepasst), dann b. Verworfen: b (gestimmte
Kurve des Ruhespalts je Taste) — schreibt ein belegtes Gesetz in eine Kurve ab und führt eine zweite gestimmte Größe neben
der Lippenfrequenz ein.

✅ **LR26 a** (Patrik S269): **Der Druck in 1 m ist die abgestrahlte Leistung über alle Richtungen: |p| = |U_Ende| ·
√(ρc · Re Z_L / (4π)), mit der Phase des Monopols mal einem minimalphasigen Faktor; für kleine ka ist das der Monopol**
(`radiationFactor` in `gemeinsam/Rohrschleife`, gilt für die Filter fester Länge und den Ausgang des Alphorns). Grund: mit
dem Abschluss nach Silva (LR20 a) geht Z_L gegen Z_c, der Fluss am Ende wird groß, und der Monopol gäbe bei 2 / 4 / 8 kHz
6 / 12 / 18 dB (Posaune) mehr Druck, als das Rohr als Leistung abstrahlt; das FIR 512 trifft das Ziel an den Teiltönen
bis 7 kHz auf 0,23 dB (Posaune) und 0,28 dB (Trompete), der Pegel A eines Tons ändert sich gegen heute um −0,5 … +2,3 dB
(Messfall [2026-12-13_S269_messfall_34m7a.md](../modellierung/lippe-rohr/proben/2026-12-13_S269_messfall_34m7a.md) §3,
§4). Kipppunkt: ist die Zielgröße der Pegel auf der Achse (Fletcher & Tarnopolsky in 34m-7f), kommt eine Richtwirkung
dazu, mit eigener Herleitung. Verworfen: b (Monopol mit dem Fluss nach Silva) — FIR 512 verfehlt um 1,8 / 3,0 dB, Pegel
+0,8 … +12,4 dB.

✅ **LR27 a** (Patrik S269, ändert LR23 a für den Ausgang): **Der Ausgang des Alphorns läuft über eine Bank aus den Polen
bis 6 kHz und ein FIR mit 1024 Takten, gemeinsam an p(1 m)/U angepasst von 30 Hz bis 20 kHz, ohne Bandgrenze**
(`fitOutput`, `TubeOutput` in `gemeinsam/ModalResonator`). Grund: mit dem Abschluss nach Silva strahlt der Becher
über rund 2 kHz breitbandig ab; bis 6 kHz bleiben 113 statt 125 Pole, und keine Fassung der Bank allein (Pole bis
6 / 8 / 10 kHz, angepasst bis 5,2–9,2 kHz) kommt unter 2,2 dB an den Teiltönen bis 5 kHz. Bank und FIR 1024 treffen
0,18 dB bis 12 kHz und 0,02 dB von 12–20 kHz, 1928 Multiplikationen je Takt (FIR 512: 2,6 dB über 5 kHz; 256: bis
40 dB; Messfall §2, §5). Kipppunkt: reißt in 34m-7c die Rechenzeit, ist das FIR der erste Hebel, die Frage kommt mit
gemessener Zeit wieder. Verworfen: b (Bank allein wie LR23 a mit Bandgrenze bei 6 kHz) — 2,2 dB bis 5 kHz, darüber
abgeschnitten. Zu LR24 a (S269 gemessen, Release-clang): Suche der Pole, Residuen und Ausgang zusammen 9,2 s auf einem Thread,
1,16 s auf 11 Threads (Raster und Ziel je Stelle, Normalgleichungen je Block von Zeilen, Cholesky je Block von Spalten
auf Threads — Bit für Bit gleich für jede Zahl der Threads; Messfall `LUMIVIZ_34M7B_LOAD_TIME=1`) — der Kipppunkt
(„deutlich über eine Sekunde“) ist nicht erreicht, LR24 a bleibt.

✅ **LR28 a** (Patrik S269): **In 34m-7b ersetzt die Rechenfassung 2 die Rechenfassung 1 im Kern `lipReed` ganz, und die
Belege werden im selben Schritt umgestellt:** die Abdrücke Bit für Bit gegen IC (`werte/blech_ic.txt`) und der Stimmer
Bit für Bit (BS1 a) entfallen — sie belegten die Übernahme, die mit S247 abgeschlossen ist (Journal J91–J93, Commit);
die IC-Fälle aus `test_blech` werden auf den neuen Kern umgestellt oder mit Grund entfernt; der Prüfstand der
Anblasschwelle liest die Impedanz aus `loopImpedance` bzw. der Modensumme; der Stimmer bleibt rechenfähig, bis
34m-7d ihn ersetzt. 34m-7f schreibt nur noch den Messfall der Zielgrößen und den neuen Abdruck mit Vermerk. Grund: eine
Rechnung, eine Struktur des Spiels, eine Tafel — b (beide Fassungen nebeneinander mit Schalter bis 7f) trüge vier
Schritte lang zwei Bohrungsmodelle und zwei Lippengesetze; Vorbild ZB1 a. Kipppunkt: steht 34m-7b länger auf einem
Haltepunkt, dann b nachträglich.

**34m-7a erledigt S269:** `Termination::Unflanged` (Silva u. a. 2009 Tab. 1) in `gemeinsam/Rohr`; Filter fester Länge
und `radiationFactor` in `gemeinsam/Rohrschleife` (die Filter der Rechenfassung 1 Bit für Bit unverändert); Eingangsglied
und `WaveLoop` in `gemeinsam/Wellenschleife`; Pole aus der Übertragung, komplexe Residuen, `ModalCore`, Ausgang in
`gemeinsam/ModalResonator`; die Bohrungen der drei Instrumente (LR7 a, LR22 a, LR19 a) in `blech/Bohrungen` (aus 34m-7b
vorgezogen). Geprüft in `test_InstrumentModelsBrassParts.cpp`: Schleife gegen die genaue Impedanz Posaune ≤ 2,7 Cent
und 3,4 % (Zug zu, ein Viertel, Mitte, ganz), Trompete ≤ 0,3 Cent und 1,5 % (offen, Mitte, alle Ventile); Alphorn passiv
(+0,14 MΩ), Spitzen 1–22 ≤ 2,6 Cent und 7,5 %, Schwelle B / A 1,02–1,11 und ≤ 1,8 Cent (Ton an derselben Lippenfrequenz
verglichen; die 6,5 Cent im ersten Lauf waren ein Rasterschritt der Täler, mit beiden Abschlüssen); der Haltepunkt
greift nicht.

**34m-7b erledigt S269:** der Kern `lipReed` in Rechenfassung 2 (LR28 a) — `BrassPerformance` mit Tasten und Naturton (LR17 a,
LR22 a, LR19 a, LR10 a), Art des Rohrs (`loop` / `modal`), `SplitBore` aus `blech/Bohrungen`, Ruhespalt als Gesetz
(LR25 a), Blasdruck S · 1,25 … 3,4 bis zum Ende der Kennlinie (LR14 a; neue gestimmte Kurve `blowingEnd`), Schmettern ohne
Gleichanteil (LR12 a) mit β_eff aus dem Brassiness-Potential der Bohrung je Zuglage bzw. Griff (LR13 a: Posaune 1,963 /
1,633, Trompete Smith-Watkins 2,46 offen, 1,85 mit allen Ventilen), Quellen je Wert (QM1 a; acht neue Schlüssel im Register);
die Tafel Rechenfassung 2; `BlowingThreshold` und der Stimmer der Rechenfassung 1 (bis 34m-7d nur rechenfähig) umgestellt.
Geprüft: **der Kern gegen die Analyse an je drei Tönen** — Posaune Spitzen 2 / 4 / 6 Schwelle C/A 1,005–1,032, Ton
+0,5 … +0,7 Cent, Pegel gegen die genaue Übertragung ≤ 0,28 dB; Trompete Spitzen 2 / 4 / 6 C/A 1,001–1,011, +0,5 … +1,1 Cent,
≤ 0,44 dB; Alphorn Naturtöne 4 / 10 / 16 (Schwelle am Ton) C/A 1,057–1,095 (gegen die Modensumme 1,01–1,03 wie §10.2),
+0,6 … +3,0 Cent, ≤ 0,33 dB; die Analyse und der modale Resonator gegen die unabhängige Probe S252 (B / A auf 0,004).
Nebenbefund: unter Testing-MSVC (Toolset 14.38) drei Warnungen C4723 aus `<complex>` beim Übersetzen der neuen Dateien
(am ehesten `ModalResonator.cpp`), Release-clang ohne Warnung; geklärt S270 (unten).

✅ **RZ7 a** (Patrik S270): **Die Grenze von 34m-7c gilt für jeden Ton mit ruhendem oder einzeln bewegtem Zug bzw.
Hand; der schwerste Fall (Kette 8 Noten je s über den Zug mit Harmon und stets bewegter Hand) mit 4,69 % der Echtzeit
ist eine bekannte Abweichung im Bericht; Glied und Reflexion bleiben 512 / 2048.** Grund: b (Glied 256 / Reflexion 1024
nach dem Wortlaut des Haltepunkts) machte das Modell ungenauer (§2.2 / §2.3 halten dann erst ab Spitze 2, der Pedalton
der Posaune litte) für 0,09 Punkte in einer gebauten Extremlage; die Grenze 4,6 % stammt vom einzelnen Ton der
Hammer-Saite im Bass. Kipppunkt: kommen in 34m-7f echte Loops mit schnellen Zugketten und Wah über 4,6 %, ist der nächste
Hebel ein billigerer Weg für den wandernden Zug, nicht b.

**34m-7c erledigt S270** (InstrumentModels 0.40.0; Bericht
[proben/2026-12-13_S270_rechenzeit_34m7c.md](../modellierung/lippe-rohr/proben/2026-12-13_S270_rechenzeit_34m7c.md)):
`gemeinsam/DotProduct` mit 16 Teilsummen fester Reihenfolge (vier AVX-Register; mit einem Register hing AVX an der
Latenz der Addition, Faktor 1,13), `gemeinsam/PoleBank` (Pole und Gewichte als getrennte Felder, vier Lanes) für
`ModalCore` und `TubeOutput` statt `std::complex` mit einer Summe der Reihe nach, die `WaveLoop` mischt bei
ruhendem Zug die Sätze einmal (steht auch die Hand, die Filter ganz: ein Skalarprodukt je Art statt bis zu vier), die
Prüfung auf AVX in `gemeinsam/Avx` (geteilt mit RK2 a); skalar und AVX Bit für Bit gleich, gegen S269 eine andere feste
Reihenfolge der Summen (Rundung in einzelnen Bits). Gemessen auf einem Thread mit Taktprobe (ruhig, 1,09–1,35 ms): mit
AVX Posaune 2,4 % (auch mit zwei bzw. vier Sätzen), mit stets bewegter Hand 3,4 %, Trompete 2,7 %, Alphorn 1,0 % (vorher
5,2 %), der schwerste Fall 4,7 % (RZ7 a). C4723: `solveComplex` eingebettet in `polesFromTransfer` trägt Einträge mit
festem Imaginärteil 0, der Optimierer sieht den Zweig „Divisor null“ von `<complex>` erreichbar; zur Laufzeit ist das
Pivot nie null — unter MSVC nicht eingebettet, die Warnung ist weg.

✅ **BS2 a** (Patrik S270): **Die Schwelle S einer Taste ist die Schwelle der Analyse an der Lippe, mit der die Taste im
mf gestimmt ist; das mf wird im Kennfeld mit der Schwelle an jeder Lippe gesucht, pp und ff mit diesem S fest** (liest
LR14 a „am gestimmten Ton“ wie die Probe `trompete_sw2`, §10.1). Grund: der gestimmte Ton ist der Zustand, in dem die
Taste klingt; der Ort, an dem der Ton an der Schwelle auf der Taste liegt (b, wie die Probe `umfang_posaune`, §9.2),
liegt an den Rändern der Register weit vom Tal — dort wanderte das pp nahe der Schwelle und das ff kippte vor dem Ende
der Kennlinie. Gerechnet über den ganzen Umfang (a / b): Trompete pp / mf / ff auf ±10 Cent 28 / 28 / 29 gegen
27 / 28 / 27 (C4 pp +10,6, Cis4 ff −12,8 unter b), Alphorn 19 / 19 / 19 gegen 17 / 19 / 19, Posaune 35 / 35 / 35 beide;
S beider Weisen je Taste 0,52–1,99 (Trompete), 0,61–2,38 (Alphorn), Median um 1 (Berichte
[a](../modellierung/lippe-rohr/proben/2026-12-13_S270_messfall_34m7d.md),
[b](../modellierung/lippe-rohr/proben/2026-12-13_S270_messfall_34m7d_ort.md)). Kipppunkt: reißt in 34m-7f die Lautheit
über den Umfang (22 LU) unter a an einer Taste, die unter b hält, ist die Schwelle am Ort der stabilere Bezug.

**34m-7d erledigt S270** (InstrumentMeasure 0.17.0, InstrumentModels 0.41.0; Bericht
[proben/2026-12-13_S270_messfall_34m7d.md](../modellierung/lippe-rohr/proben/2026-12-13_S270_messfall_34m7d.md)): der
Stimmer der Rechenfassung 2 ersetzt den aus IC. Je spielbare Taste: Register und Zug bzw. Griff aus der Analyse an der
Impedanz im Kern (Posaune: Gitter von 22 Zuglagen, das Tal auf der Taste, der kürzeste Zug, einmal nachgestellt;
Trompete: die Standardgriffe nach LR22 a, neu `Key::grip` / Wert `fingering`; Alphorn ohne), die Lippe je Stärke im
Kennfeld in Schritten von 0,5 % und zweimal nachgeschärft, S nach BS2 a, das Ende der Kennlinie (`blowingEnd`) als
erster Abfall über dem mf (Ton hält nicht oder −3 dB(A)), darunter ff dort. Ergebnis: Posaune 35 / 35 je Stärke (auch
der Pedalton und Cis5 / D5, die in §9.2 nicht trugen), Trompete 28 / 28 / 29 von 29 — H3 (Griff 123) +15,6 / +12,3 /
+5,2 Cent bekannte Abweichung (§10.1: +16,9 / +14,1 / +8,7), Alphorn 19 / 19 / 19 von 20 — der 2. Naturton bekannte
Abweichung (LR11 a); der 5. und 6. halten jetzt auch im pp. Pegel über den Umfang (tragende Tasten, dB(A)) pp / mf / ff:
Posaune 29,7 / 25,7 / 16,5, Trompete 14,9 / 14,1 / 13,3, Alphorn 24,6 / 24,2 / 27,0. Dauer auf 11 Threads: Posaune 56 s,
Trompete 45 s, Alphorn 45 s.

✅ **WB1 a** (Patrik S270): **Bis zu den `.lvinst` (34m-9) stimmt der Wächter jedes Instrument selbst (`brassTuner`,
rund 2½ min für alle drei) und spielt dann jede Taste bei pp, mf, ff über den Kern; ab 34m-9 prüft er die mitgelieferten
`.lvinst`.** Grund: so prüft er Stimmer und Kern als eine Kette; b (eine Zwischendatei `werte/blech_stimmung.json` mit
Abdruck) prüfte den Stimmer nur, wenn sie neu geschrieben wird, und entfiele mit 34m-9. Kipppunkt: ändern in 34m-8 viele
kurze Schritte nur den Kern, ist b mit Abdruck der bessere Zwischenstand.

**34m-7e erledigt S270** (InstrumentMeasure 0.18.0): die Messkette `InstrumentMeasure/BlechMessung` — Grundton am Ende
eines Laufs, Pegel in 1 m (unbewertet, A, K, Schwerpunkt) am Ausgang des Kerns (seit LR26 a der Druck in 1 m aus der
Leistung; der Wortlaut „aus dem Fluss am offenen Ende“ stammt von vor LR26 a), Schwelle am Ton (am Alphorn 12 s nach
§10.2; der Test 34m-7b ruft sie mit 3 s wie bisher, Werte gleich); der Stimmer misst damit. Der Wächter
(`*34m-7e*`, rund 3 min): je Taste und Stärke steht der Ton auf ±10 Cent und der Pegel steigt pp < mf < ff; bekannte
Abweichungen mit Wert: Alphorn Taste 42 (LR11 a) −57,5 Cent im pp, −70,7 Cent im mf und ff über den Kern, Pegel nicht
steigend; Trompete H3 (Griff 123) +15,6 / +12,3 Cent im pp / mf (ff +5,2 hält); Posaune D5 ff am Ende der Kennlinie
0,5 dB leiser als mf. Cis5 und die Naturtöne 5 und 6 des Alphorns stehen nicht mehr auf der Liste (Cis5 steigt im
Pegel, 5 und 6 halten seit BS2 a). Rot bei verstimmten Werten: die Lippe im mf der Posaune um 5 % höher gibt an allen 35
Tasten einen Befund.

**34m-7f erledigt S270, damit 34m-7** (Messfall
[proben/2026-12-13_S270_messfall_34m.md](../modellierung/lippe-rohr/proben/2026-12-13_S270_messfall_34m.md),
`LUMIVIZ_34M_MEASUREMENT=<datei.md>`, 43 s; Journal J95): `werte/blech_ic.txt` vom Kern neu (49 Abdrücke, 504 Kurvenpunkte,
Bit für Bit; `blech_stimmung_ic.txt` entfällt); der Messfall spielt jede Taste bei pp, mf, ff über den Kern mit der
Stimmung der Datei und misst mit `BlechMessung::measureRun` (neu, geteilt mit Stimmer und Wächter). Am gebauten Kern wie
am Prüfstand: ±10 Cent (Grundton und unabhängig YIN gleich) Posaune 35 / 35 / 35, Trompete 28 / 28 / 29, Alphorn
19 / 19 / 19; kein nicht endlicher Lauf; Lautheit über den Bereich des Prüfstands pp / mf / ff (LK) Posaune 41–72
20,4 / 18,9 / 15,4 LU (§9.2 20,5 / 18,1 / 14,5 dB(K)), Trompete 14,7 / 14,1 / 13,1 (§10.1 14,3 / 13,9 / 13,3), Alphorn
Naturtöne 3–16 23,7 / 23,7 / 24,3 (§9.4 rund 24); Kessel im ff Posaune −14,5 … −5,1 kPa (§9.2 −14 … −5), Trompete
−23,3 … −11,5 (§10.1 −22 … −12); Schwelle gegen Gilbert 0,57–1,30, gegen Doc 0,72–2,79 (die Ränder an Pedalton,
Cis5 / D5, H3 und C4); Einschwingen ohne Anstoß im pp bis 1,8 s (Posaune), 3,0 s (Trompete), 6,7 s (Alphorn).
**Befunde:** (1) Über den ganzen Umfang liegt die Lautheit der Posaune im pp / mf bei 25,8 / 23,1 LU (mit dem Pedalton
und Cis5 / D5, die erst seit 34m-7d tragen) und die des Alphorns bei 23,7–24,3 LU — über der Grenze 22 LU der Klasse
(LR21 a), die im Wächter LP3 a der App gilt (34m-9); gemessen hier als Spanne der K-bewerteten Pegel der tragenden
Tasten, nicht wie LP3 a. Der Kipppunkt von BS2 a greift nicht: unter b lagen die Spannen ebenso darüber (Posaune
28,5 / 25,4 dB(A)). (2) Fletcher GC an der Trompete mit der Lippe im Kennfeld beim gemessenen Druck: C4 / F4 / C5
−6,5 / −3,5 / −5,6 dB(A) (§10.1 −7,5 / −3,6 / −4,0), F5 −14,2 dB — 19,8 kPa liegen dort bei 5,2 · S, hinter dem Ende der
Kennlinie des Modells (4 · S). (3) Die Probe des Bezugs (`referenceProbe`, die Mitte des Umfangs) trifft am Alphorn Taste
62, keine spielbare Taste (Bezug 1) — für 34m-9.

**34m-8 in Arbeit seit S271** — Zuordnung der Spielweisen zu Note und Spur entschieden, LR16 nach Bericht 43 neu zu
rechnen (siehe unten). Das Wah-Wah ist wie im Teilplan eine Spur über die Zeit (Öffnung der Hand 0 … 1, wirkt nur mit
einem Dämpfer mit `restClosed`).

✅ **BW1 a** (Patrik S271): **Fall und Doit werden Artikulationen der Note (Bits neben Palm mute und Legato); sie wirken
am Ende der Note, die eine Kette beendet. Tiefe und Länge sind Werte des Instruments in der Tafel (Gruppe *Blowing*,
Vorgaben 5 Halbtöne und 0,25 s wie IC T3a); `ChainNote` bekommt dafür die Art des Endes (neue Fassung von
`InstrumentCore`).** Grund: ein Fall ist eine Geste der Lippe am Ende der Note — im Kern zieht er nur die Lippe, nicht
den Zug; auf die Spur Pitch gezeichnet (c) bewegte er an der Posaune den Zug mit. b (Tiefe und Länge je Note wie die
Kurve eines Bends) verlangt Werte je Note, für die es keine Messung gibt. Kipppunkt: werden kurze und lange Falls im
selben Stück gebraucht, ist b richtig. Ohne Artikulation Bit für Bit wie 34m-7.

✅ **BW2 a** (Patrik S271): **Growl wird eine Artikulation der Note; der Kern liest sie je Glied der Kette (an und aus
auch innerhalb eines Legatos), das Intervall bleibt ein Wert des Instruments.** Grund: notiert wird ein Growl an der
Note, und das Modell (zweites Ventil vor der Lippe, IC T3c a) kennt nur an und aus mit unbelegter Fläche `growlArea`.
b (Spur 0 … 1, die die Öffnung skaliert, wie die Spur „Vokal“) braucht eine Abbildung auf die Öffnung der Stimmlippen
ohne Quelle. Kipppunkt: belegt eine Quelle die Stärke des Growls über die Zeit, ist b richtig.

✅ **BW3 a** (Patrik S271): **Der Dämpfer ist eine ganzzahlige Schalter-Spur `mute` (0 = offen, 1 … n = Dämpfer der
Liste); der Kern liest sie am Beginn jeder Kette, ein Wechsel mitten in einer Kette wirkt ab der nächsten — der Weg der
Pedale der Harfe (GS12 a, `InstrumentInfo::switchControl`).** Grund: ein Dämpfer ist ein Zustand des Instruments über die
Zeit, nicht eine Eigenschaft der Note; c (Artikulation der Note) erlaubte einen Wechsel von Note zu Note, den kein
Bläser kann; b (je Dämpfer eine `.lvinst`) vervielfacht die Dateien und wechselt im Clip nur über eine zweite Spur.
Folge: die Schalter der Auskunft gelten je Kern — an Alphorn (modaler Resonator) und Trompete (ohne Dämpfer) steht die
Spur ohne Wirkung. Kipppunkt: sollen gedämpfte Instrumente als Vorlagen im Fenster *Instruments* stehen, kommt b dazu.

**Skizze des Editors (gebilligt, Patrik S271):** An einem Instrument, dessen Kern die geblasene Spielweise liest
(`CoreInfo::blownArticulation`), stehen im Kontextmenü der Note die Haken *Fall*, *Doit*, *Growl* (Fall und Doit
schließen sich aus); die Note zeigt dazu die Kürzel „↘“, „↗“, „Gr“. Die Schalter-Spuren des Kerns (`mute`, `wah`) bietet die
Zeile *Lanes* an, auch leer; gezeichnet als Stufen im Bereich der Tafel — `Mute` mit den Namen der Dämpfer (Open und je
Eintrag der Liste `mutes` sein neues Feld `name`: Straight, Cup, Harmon), `Wah` von 0 (zu) bis 1 (offen) in Hundertsteln.
Bisher kannte der Editor bei Schalter-Spuren nur an und aus.

✅ **TB1 a** (Patrik S271): **Der Tonbeginn wird eine eigene Herleitung in einer eigenen Sitzung; der Rest von 34m-8 wird
derweil gebaut.** Grund: Bericht 43 der Werkbank (`../modellierung/lippe-rohr/recherche/2026-12-07_S271_blech_tonbeginn_werkbank.md`)
zeigt keinen Überschwinger des Mundrucks an Blechbläsern und Einschwingzeiten von 10–70 ms, das Modell 0,4–3,6 s — die
Prämisse von LR16 a (S252) ist gefallen. Herleitung `../modellierung/lippe-rohr/2026-12-13_S271_herleitung_tonbeginn.md`
(Untersitzung, Opus 5.5 — Fable stellte die App nicht ein).

✅ **LR16 a (neu, Patrik S271; ersetzt LR16 a aus S252):** **Der Tonbeginn einer Kette ist das Lösen der Zunge: der
Blasdruck springt in 1 ms auf den Druck des Tons, ohne Überschwinger; die Lippe beginnt auf ihrer größten Öffnung im
Dauerzustand derselben Taste und Stärke, Geschwindigkeit null — die Öffnung stimmt der Stimmer als drei Kurven (pp, mf,
ff).** Zielgröße ist der halbe Hub im Schall in Perioden des Tons; am Kern gerechnet (geometrisches Mittel pp / mf / ff)
Posaune 32 / 14 / 9, Trompete 26 / 15 / 15, Alphorn 35 / 22 / 21 Perioden (heute 269 / 94 / 62, 481 / 226 / 226,
509 / 214 / 160); bekannte Abweichung im pp das 2- bis 4-Fache der Messung (Lippe mit einem Freiheitsgrad, σ · τ ≈ 0,2).
Verworfen: b (Überschwinger, Prämisse gefallen, 3- bis 8-mal langsamer), c (Anfangszustand nach Berjamin, überdreht,
unbelegt), d (nur Drucksprung, −30 %). Kipppunkt: eine Quelle zeigt gestoßene Einsätze mit über mehrere Perioden
aufschwingender Lippe (dann d), oder eine Lippe mit zwei Freiheitsgraden bringt σ · τ deutlich über 1. Herleitung §9.

✅ **LR16-1 a** (Patrik S271): **Der Faktor für pp bleibt 1,25 · S, endgültig** (schließt die Vormerkung aus LR14 a); das
langsamere Einschwingen im pp ist bekannte Abweichung nach LR16 a. Verworfen: 1,5 · S und 1,75 · S (erreichen die Messung
nicht, kosten 1,7–5,8 dB Dynamik). Kipppunkt: Spieler blasen im pp gemessen deutlich über der Einsatzschwelle.

✅ **BW4 a** (Patrik S271): **Der Nachklang ist eine gestimmte Kurve je Taste (`releaseTime`), wie ZV11 a an der Zunge: der
Stimmer misst am Kern im pp bis −60 dB unter dem gehaltenen Ton.** Grund: gemessen am Kern (jede dritte Taste, pp / mf /
ff, `../modellierung/lippe-rohr/proben/2026-12-13_S271_ausklang_34m8.md`) Posaune 0,12–0,80 s, Trompete 0,08–0,65 s,
Alphorn 0,14–0,52 s (Taste 42 1,65 s), am längsten im pp und tief. Verworfen: b (ein Wert je Instrument, der längste —
schneidet nicht ab, verlängert fast jeden Ton um ein Vielfaches), c (Ausklang der Bohrung nach einem Stoß, gebaut S271 —
schneidet ab, am Alphorn steht der Ton am Ende noch 28 dB unter der Spitze). Kipppunkt: ändert der Tonbeginn den
Ausklang, misst der Stimmer neu.

✅ **BW5 a** (Patrik S271): **Für Kerne mit dauernder Anregung gibt die App jede Schalter-Spur über die ganze Dauer des Tons in
den Auftrag (Stufen mit Sprüngen, wie gezeichnet); der Kern entscheidet, wann er liest — `mute` am Beginn der Kette, `wah`
und `bellows` laufend; der Name des Tons trägt den Verlauf.** Grund: bisher erreichte eine Schalter-Spur den Kern nur als
Wert am Anschlag — das Wah-Wah verlöre die Bewegung in der Note, der Balg der Zunge seinen Wechsel in der Note. Kerne
ohne dauernde Anregung (Harfe) bleiben Bit für Bit. Verworfen: b (`wah` linear, braucht eine neue Art Spur ohne Beleg
gegen dicht gesetzte Stufen), c (nur am Anschlag). Kipppunkt: klingt das gestufte Wah im Hörtest (34m-10) treppig, ist b
richtig.

✅ **BD1 a** (Patrik S272, „Alle nach Empfehlung“): **Die Anschlagstufe setzt die Stärke am Blech je Taste an ihrer
gemessenen Kurve, wie ZV10 a an der Zunge — gestimmte Kurven `strengthAtLevel2` … `strengthAtLevel20` (die Expression,
bei der die Taste 2, 4 … 20 dB leiser klingt als bei 1), dazwischen linear; Stärke = dieser Wert mal Expression (SK4 a).**
Befund vorher: der Kern las die Stufe nicht, die App gleicht nur den Rest unter einem Schritt aus (`velocityRemainder`) — eine
Note bei −10 dB klang wie ff. Gemessen an allen spielbaren Tasten (`LUMIVIZ_34M8_DYNAMIC_STEP`,
[`proben/2026-12-14_S272_stufe_staerke.md`](../modellierung/lippe-rohr/proben/2026-12-14_S272_stufe_staerke.md)):
Dynamik ff − pp am Dauerton Posaune 6,2 … 14,6 … 18,5 dB, Trompete 8,8 … 10,9 … 12,0 dB, Alphorn 3,6 … 9,3 … 13,4 dB
(kleinste, Median, größte); größter Fehler gegen das Ziel a 0,02 dB, b (mittlere Kurve) 7,2 / 2,1 / 3,6 dB, c (Gerade
1 + Stufe/Dynamik) 3,5 / 1,3 / 1,6 dB; d (nur Pegel, Klang wie ff) an der Posaune bis dreimal so hell wie der Ton
gleichen Pegels. Verworfen: b, c, d. Kipppunkt: zeigen sich die drei Tasten, die unter ff lauter werden (Posaune zwei,
Trompete eine), in 34m-9 als Fehler des Modells und laufen die Kurven danach gerade, ist c richtig.

✅ **BD2 a** (Patrik S272): **Gestimmt wird am Pegel des Dauertons (K-bewertet in 1 m über die letzten 0,6 s, gehalten
wie der Wächter — `sustainedToneLevel`).** Grund: dasselbe Maß wie die Zunge (Momentary am Ende des Haltens) und der Wächter;
die Dynamik bleibt in der Stufe, die Ansprache im Tonbeginn. Verworfen: b (Pegel über die erste Sekunde) — glich das
langsame Einschwingen im pp mit Druck aus (am Alphorn bis 9,7 dB), der gehaltene Ton würde zu laut und zu hell.
Kipppunkt: ein Hörtest zeigt, dass kurze Noten über die Stufe gemischt werden müssen und der Tonbeginn nicht schneller
werden kann.

✅ **BD3 a** (Patrik S272): **Unter der Dynamik der Taste bläst der Kern Stärke 0 und senkt seinen Ausgang um den Rest
(10^((Stufe + Dynamik)/20)); dazu die gestimmte Kurve `dynamicRange` (dB). Die Regel gilt gleich für Blech und Zunge —
gemeinsam unter `InstrumentModels/gemeinsam/Dynamik` (Abbildung) und `InstrumentMeasure/Dynamik` (Messung, bis S272
`measureDynamics` der Zunge).** Ändert ZV10 a in einem Punkt: die letzte Stützstelle der Kurve ist (−Dynamik, 0), nicht die
nächste Stufe darunter. Grund: die Stufe sagt, wie laut die Note ist, an jeder Taste; 20 bis 42 % der Stufen −2 … −20 dB
liegen unter der Dynamik der Taste. Verworfen: b (nur Blech — die Zunge beantwortete dieselbe Frage anders), c (klemmen bei
pp — verfehlt bei −20 dB an Posaune und Alphorn um 6 bis 16 dB). Kipppunkt: an der Zunge war eine Stufe unter der Dynamik
bewusst als „so leise, wie das Instrument kann“ gemeint.

**Rechenzeit mit laufender Expression (S272, ohne Entscheid):** vorher 9,6–10,1 % der Echtzeit unter AVX (über der
Grenze 4,6 %) — `blowingPressure` und `lipAt` lasen je Frame fünf Kurven mit `valueAtNote`; jetzt je Note einmal gelesen, Bit für
Bit derselbe Ton, laufend 1,0–2,6 % (+0,06 Prozentpunkte gegen ruhend). Messfall
[`proben/2026-12-14_S272_rechenzeit_34m8.md`](../modellierung/lippe-rohr/proben/2026-12-14_S272_rechenzeit_34m8.md).

✅ **LR11-1 a** (Patrik S273, „Alle nach Empfehlung“): **Der Kipppunkt von LR11 a greift — die Ursache der zweiten Spitze
des Alphorns wird in einer eigenen Herleitung geklärt (Fable, eigene Sitzung), danach wird LR11 neu vorgelegt; die `.lvinst`
des Alphorns wartet bis dahin, Posaune und Trompete werden in 34m-9 gebaut.** Grund: Bericht 42 der Werkbank
([`recherche/2026-12-07_S273_alphorn_tiefe_naturtoene_werkbank.md`](../modellierung/lippe-rohr/recherche/2026-12-07_S273_alphorn_tiefe_naturtoene_werkbank.md))
— an vier gemessenen Alphörnern (Schneider 1995 S. 39, Stimmgerät) liegt der zweite Naturton −33 … +42 Cent gegen die Töne
4–12, kein systematisches Absinken; das Modell spielt Taste 42 bei −57,5 (pp) / −70,7 (mf, ff) Cent. Unabhängig davon liegt
die zweite Spitze des Modells bei −115 Cent, in Marcinnòs FEM derselben Bohrung bei −25 … −73, am gemessenen Waldhorn
(Watts 2009 Tab. 1) bei −77 / −50 Cent; mit Boutins Grenze (rund +70 Cent über der Spitze) erreicht keine Lippe den Ton.
Zu klären: Mundstück nach Schneider gegen Marcinnò, Streckung, Kegel am Mundrohr; der dritte Naturton (−10 Cent) mit.
Verworfen: b (LR11 a hält, Schneider als Außenwert) — übergeht den Widerspruch zur FEM derselben Bohrung; c (Taste 42
stumm) — streicht einen gespielten Ton. Kipppunkt: erklärt ein belegter Unterschied der Geometrie den Abstand zur FEM, liegt
die Spitze nach den Quellen wirklich so tief (dann b).

✅ **NT1 a** (Patrik S273, „Alle nach Empfehlung“): **Die Skizze der nicht spielbaren Tasten (§6a) gilt für jedes Instrument,
dessen Kern seine spielbaren Tasten nennt** — Alphorn (Naturtöne), Posaune (Lücke 35–40, LR17 a), Trompete; Tasten außerhalb
des Umfangs gleich. Die Probe des Bezugs (`referenceProbe`) nimmt die mittlere spielbare Taste (erledigt die Vormerkung „Taste 62
am Alphorn still“). Verworfen: b (nur das Alphorn, wie LR4 a wörtlich) — ließe sechs stumme Tasten der Posaune unmarkiert.
Kipppunkt: die Lücke der Posaune soll zum Ausprobieren offen bleiben.

✅ **WN1 a** (Patrik S273, „Alle nach Empfehlung“): **Warnungen unter Release-clang über Schalter, nicht über Code:** im
Test-Target `-Wno-c2y-extensions` (nur Clang) und `_CRT_SECURE_NO_WARNINGS`, die Definition auch in `InstrumentMeasure`
(`Samples.cpp`); der Code bleibt bei `std::getenv`. Grund (gemessen S273 an `test_InstrumentModelsReed.cpp`): die Masse der
Warnungen ist `__COUNTER__` aus den Makros von doctest 2.4.12 unter `-Wpedantic` (168 je Datei, seit Clang 22, BU1),
doctest als System-Include hilft nicht (166); `getenv` nur an 61 Stellen, die Definition beseitigt alle. Verworfen: b
(eigener Helfer mit `_dupenv_s`) — machte die Tests an Windows gebunden. Kipppunkt: eine Fassung von doctest schaltet
`__COUNTER__` selbst stumm (dann das External erneuern).

✅ **RT1 a** (Patrik S273, nach Nachrechnung von b): **Der Kern `lipReed` entwirft seine Filter fuer die Rate des Tons**
(`prepareAt`, `preparedAt`: der Satz von `prepare` bei 48 kHz, jede weitere Rate einmal gerechnet und gemerkt); die
Stimmung bleibt die bei 48 kHz. Befund S273: bis dahin entwarf `prepare` fest bei 48 kHz, die Schleife lief aber mit der Rate
der Ausgabe — bei 44,1 kHz sprang die Trompete unter A4 nicht an (LP3 a 29,5 LU), die Posaune klang bis 6,8 dB anders.
Gemessen ([`proben/2026-12-14_S273_rate_blech.md`](../modellierung/lippe-rohr/proben/2026-12-14_S273_rate_blech.md), jede
Taste bei pp / mf / ff, ohne neu zu stimmen): bei 48 kHz Bit fuer Bit wie vorher; Posaune und Trompete bei 44,1 und 96 kHz
hoechstens 3,3 Cent und −0,8 … +1,3 dB gegen 48 kHz; Alphorn bei 44,1 kHz 0,7 Cent. **Bekannte Abweichung:** das Alphorn
bei 96 kHz (23 von 60 Faellen um +30 … +55 Cent oder eine Oktave daneben) — der modale Resonator wird in der Herleitung nach
LR11-1 a mit untersucht, bis dahin wird kein Alphorn ausgeliefert. Verworfen: b (feste Rate 48 kHz mit `Resampler` wie RU1 a)
— die Form ohne feste Rate haelt an den ausgelieferten Instrumenten ohne neu zu stimmen, eine feste Rate verdeckte den
Fehler des modalen Resonators. Kipppunkt: laesst sich der modale Resonator grundsaetzlich nicht fuer jede Rate entwerfen,
bekommt der modale Weg eine feste Rate (eine eigene Frage: die Auskunft gilt je Kern).

✅ **SR2 a** (Patrik S273): **Beim Richten behält eine Schalter-Spur ihren Wert** (endlich, geordnet und gekürzt wie bisher,
nur als Schutz auf −16 … 16, `kSwitchMin` / `kSwitchMax`); gerundet und geklemmt wird beim Lesen nach dem Bereich des
Kerns (`CoreSwitch::von`, `bis`, `integer` — `switchesAtOnset`, `stepsInTone`, `harpDiagramAt`, Editor; alle taten
es schon). Befund S273: `sanitizeTimeLanes` rundete jeden Schalter auf eine ganze Zahl in −1 … 1 (GS12 a) — seit BW3 a / der
Skizze S271 fielen beim Speichern und Laden Cup und Harmon (`mute` 2, 3) auf Straight und jedes halb offene Wah auf zu oder
offen; der Test aus S271 plante ohne `sanitize()`. Verworfen: b (`Loop::sanitize` richtet nach der Auskunft des Instruments) —
das Loop-Modell müsste beim Laden die Instrumente kennen, ein fehlendes oder geändertes Instrument änderte still die Datei.
Kipppunkt: ein Leser nimmt die gerichteten Werte ungeprüft als −1 / 0 / 1.

**34m-10 für Posaune und Trompete (S273, AL1 a, ohne Entscheid):** Loops der Nuancen `trombone`, `trumpet` über
`make_modelled_loops.py` (Noten nur auf spielbaren Tasten, NT1 a; *Techniques* als Instrument-Muster: Normal, Fall, Doit,
Growl, Legato, Vibrato, an der Posaune Straight, Cup, Harmon und Wah über `mute` / `wah`), die Demo `brass_demo`
(`make_brass_loops.py`, *Jazz*: Trompete mit Growl und Fall, Posaune offen mit Crescendo am Clip, dann mit Cup und
Harmon-Wah), Lautstärke nach LV1 a 1,0 (Spitzen −4,1 … −10,6 dBFS); Wächter `*34m-10 Spielweisen des Blechs*` (jede
Weise −4,9 … +3,0 dB gegen Normal, Grenze −40 dB); Hörliste `blech_34m` (34 Klänge, `hoertest/listen/blech_34m`,
`--liste-pruefen` offen: `Hoertest.exe` liegt im Archiv); Creator-Fall an der Posaune (Bild `_trombone`); Fall
`*34m ComputeTime*` über den Weg der App, mit Taktprobe auf CCD2 je Fall das Kleinste aus drei Läufen: ruhig 2,7–3,0 %,
Crescendo 2,8 / 2,9 %, Posaune mit Harmon und Wah 3,8 % (≤ 4,6 %, RZ1-1 a; die Läufe streuen bis 4,9 / 5,6 %). Befund
nebenbei: der Loop `oud` ist seit S260 (16 Bünde) veraltet — ein neuer Lauf des Skripts ändert ihn; nicht übernommen.

**Herleitung zum Alphorn (S273, Seitensitzung Fable, LR11-1 a):**
[`../modellierung/lippe-rohr/2026-12-14_S273_herleitung_alphorn.md`](../modellierung/lippe-rohr/2026-12-14_S273_herleitung_alphorn.md)
— der Fehler bei 96 kHz liegt am Ausgangsfilter, nicht am Resonator (der Kipppunkt von RT1 a greift nicht); die zweite
Spitze stimmt mit Marcinnòs FEM überein (−69,2 gegen −68,1 Cent unter deren Bedingungen), ihre Lage hängt an der Form des
Kessels und am Ort der Verlängerung auf Fis, die keine Quelle festlegt.

✅ **RT2 a** (Patrik S273, „alles nach Empfehlung“): **Das FIR des Ausgangs des modalen Resonators hat eine feste Dauer —
1024 Takte bei 48 kHz (21,3 ms), round(1024 · Rate / 48 000) Takte; Bank und FIR werden bis 0,47 · Rate angepasst.**
Gerechnet (Herleitung §1.3, §1.4): 96 kHz 0,33 dB im Band, 0,00 dB bis 44 kHz, der Ton 2,4 Cent / +0,6 dB an 48 kHz,
Rechenzeit bei 96 kHz das 3,4-Fache (mit AVX rund 3,4 %); bei 48 kHz ändert sich nur der Ausgang über 20 kHz (Abdrücke des
Alphorns neu). Verworfen: b (FIR 1024, Tiefpass über 20 kHz) — im Band bei 96 kHz 2,9 dB, über der Grenze aus LR27 a.
Kipppunkt: 192 kHz in der App (16,7 % ohne AVX) — dann Faltung in Blöcken über die FFT als eigene Frage. Nicht gebaut.

✅ **ZR1 a** (Patrik S273, „alles nach Empfehlung“): **RT3 (Realteil über dem Band der Pole) und LR11-2 (zweiter Naturton,
Kessel als Napf, Verlängerung in Kegel 1) werden erst entschieden, wenn RT3 a, LR11-2 a und RT2 a zusammen durch den Stimmer
gerechnet sind** (±10 Cent je Stärke, steht, Lautheit der Naturtöne 3–16, Schwelle oben) — erster Schritt der nächsten
Sitzung mit Opus; die `.lvinst` des Alphorns bleibt bis dahin zurückgestellt. Grund: an der Bohrung „Napf, gleichmäßig“ hob
RT3 a die Lautheit im pp von 20,0 auf 23,7 LU (über 22 LU, LR21 a), und genau diese Zielgröße trägt LR11-2 a gegen b.
Verworfen: b (jetzt nach der Herleitung entscheiden, im Bau prüfen). Kipppunkt: die Lautheit im pp am Alphorn wäre ohnehin
eine bekannte Abweichung. **Erledigt S274** (Rechnung
[../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md](../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md)):
RT3 a kippt an der Napf-Bohrung; RT3 d und LR11-2 a entschieden.

✅ **RT3 d** (Patrik S274, „Alle nach Empfehlung“): **Die Eingangsimpedanz des modalen Resonators bekommt die Pole bis
6 kHz (`modalPoles` 113, wie die Bank des Ausgangs); darüber ist der Realteil bei jeder Rate das Mittel der genauen
Impedanz vom letzten Pol bis 20 kHz — die Residuen werden an Z − K angepasst, K als reeller Anteil dazugenommen. Danach
wird das Alphorn neu gestimmt.** Gerechnet (ZR1 a) an der Napf-Bohrung: jede Taste steht bei jeder Stärke und bei
44,1 / 48 / 96 kHz (≤ 2,6 Cent, ≤ 0,35 dB gegen 48 kHz), ±10 Cent 18 / 19 / 19 von 20, der 2. Naturton −18 / −20 / −21
Cent, der 21. im pp −25 Cent, Lautheit 3–16 21,2–21,4 LU, Rechenzeit +11 %. Grund: d rechnet die Impedanz so, wie die
Bohrung sie hat (genau bis 5,6 kHz, darüber das Mittel 1,67 MΩ); die besseren Zahlen von b am 2. und 21. Naturton entstehen
aus einem Realteil über 1,5 kHz, der um den Faktor 3 zu niedrig ist. Verworfen: a (32 Pole, darüber 1,369 MΩ — Taste 64 im
pp steht bei keiner Rate), b (32 Pole, fest 0,509 MΩ — ein Zufall der Rate 48 kHz als Zahl), c (der Rest der Abtastung, je
Rate verschieden). Kipppunkte: lässt sich der 21. im pp beim Stimmen nicht auf ±10 Cent bringen, zuerst einen Verlauf über
dem Band rechnen (nicht gerechnet), bevor b in Frage kommt; findet der Hörtest den 2. Naturton zu tief, spricht das gegen
das Modell der Bohrung, nicht für b. **Im Bau widerlegt (S274):** ein fester Rest über dem Band macht die Modensumme nicht
passiv (Re Z_d −0,65 MΩ bei 5,6 kHz, Spitzen bis 12 Cent verschoben; auch RT3 a) — die Zahlen oben stammen von solchen
Modellen ([Proben §4](../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md)). RT3 neu vorgelegt (Lesart e, Hochpass über
dem Band); RT3 d nicht ausgeliefert, abgelöst von RT3 e.

✅ **RT3 e** (Patrik S274, „Ja, e“; löst RT3 d ab): **Die Eingangsimpedanz des modalen Resonators bekommt alle Pole unter
6 kHz (`modalPoles` 117 an der Bohrung nach LR11-2 a); über dem Band trägt sie einen Hochpass K·s/(s + ω_c) mit f_c = ½ ·
letzter Pol (2,9 kHz) — im Kern K als Pol 0 und ein reeller Pol e^{−ω_c·Δt}; K ist bei jeder Rate so, dass der Realteil
über dem Band im Mittel der der genauen Impedanz bis 20 kHz ist. Die Residuen werden an Z − H angepasst, danach wird das
Alphorn neu gestimmt.** Gerechnet ([Proben §4](../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md)): passiv
(kleinster Realteil +0,03 MΩ), Spitzen 1–22 auf 1,1 Cent (heute 3,4), neu gestimmt 20 / 20 / 20 von 20 auf ±10 Cent, der
2. Naturton −3 / 0 / +1 Cent, Lautheit 3–16 19,8–21,5 LU, im Dauerton 59 / 60 bei 44,1 / 48 / 96 kHz. Grund: die einzige
Lesart, die passiv ist und über dem Band den Realteil der Bohrung bei jeder Rate gleich trägt. Verworfen: e mit 32 Polen
(f_c 3 kHz — glättet die Spitzen bis 2,5 MΩ zwischen 1,5 und 6 kHz weg), c (der Rest der Abtastung — ein Zufall der Rate,
um Faktor 3 zu klein, bei 96 kHz halbiert), a und d (nicht passiv), b (bei 48 kHz gleich c). Kipppunkte: steht Taste 66 im
pp im Wächter oder über die App nicht (im Dauerton der Probe streut sie über 5 Cent), wird zuerst die Taste untersucht;
eine Ecke, die aus der Bohrung folgt statt aus der Passivität, ersetzt ½. **Kipppunkt geprüft (S274):** Taste 66 im pp
kippte über den Weg der App nach 2–3 s auf −19 Cent; Ursache im Stimmer (BS3 a), nicht in RT3 e
([Proben §5](../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md)).

✅ **BS3 a** (Patrik S274, „Ja, a“; in der Vorlage ST1, das Kürzel war vergeben): **Der Stimmer prüft die gewählte Stelle
jeder Stärke zusätzlich so, wie die App sie spielt — mit dem Tonbeginn nach LR16 a (die Lippe beginnt auf ihrer gestimmten
Öffnung), dieselbe Dauer; hält sie dort nicht auf ±10 Cent, nimmt er die nächste stehende Stelle des Kennfelds (nach Nähe
zur Taste) und prüft wieder.** Gerechnet: an Taste 66 des Alphorns im pp sitzt die gestimmte Lippe 0,8619 auf der Kante des
Registers (0,862 kippt über die App auf −19 Cent, ab 0,866 hält jede Lippe bis 0,910 über 12 s auf +2 … +8 Cent). Grund:
der Stimmer prüft dann, was ausgeliefert wird; Posaune und Trompete, deren Wächter über die App schon hört, bleiben
Bit für Bit. Verworfen: b (Abstand zur Kante als Faustregel — verschiebt auch Stellen, die über die App halten), c (Taste 66
pp als bekannte Abweichung — ein Fehler des Stimmers als Eigenschaft des Instruments). Kipppunkte: findet der Stimmer an
einer Taste keine Stelle, die über die App hält, liegt der Fehler im Modell; steigt die Stimmzeit über das Doppelte, erst
messen, welcher Teil kostet.

✅ **LA1 a** (Patrik S274, „Alle nach Empfehlung“): **Der Wächter LP3 a meldet am Alphorn 35,4 LU über den Umfang (Grenze
22 LU, LR21 a), im Raster des Wächters unruhig (Taste 54 −34, 66 −13, 72 −21 LUFS). Vor der Auslieferung wird die Ursache
gemessen — Stufe → Stärke je Taste (BD1 a) an den Tasten des Wächters und dieselben Tasten mit 2 s statt 500 ms —, dann
vorgelegt, ob die Datei neu gestimmt, der Wächter angepasst oder eine Abweichung mit Wert festgehalten wird.** Grund: die
Werte widersprechen einander (66 21 LU über 54, 72 wieder 8 LU darunter), das deutet auf Datei oder Weg der Stufe, nicht auf
das Instrument; im Dauerton liegen die Naturtöne 3–16 in 20–21 LU. Verworfen: b (ausliefern mit Wert), c (Grenze ab dem
3. Naturton — verfehlt auch dann: −34 gegen −11 LUFS). Kipppunkt: ist das Alphorn im Dauerton und bei 2 s gleichmäßig und
kippt nur der kurze Ton des Wächters, liegt der Fehler im Maß des Wächters für langsam ansprechende Instrumente — eine
eigene Frage. **Gemessen S274** ([Proben §5](../modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md)): nur der 2.
Naturton hängt an der Dauer (−46,3 → −37,9 LUFS mit 2 s), die übrigen Sprünge sind der eingeschwungene Pegel des Modells;
der Kipppunkt greift nicht.

✅ **LA1-1 a** (Patrik S274, „Ja, a“): **Am Alphorn misst der Wächter LP3 a mit 2 s (es spricht langsam an); die Spanne
27,0 LU wird als bekannte Abweichung mit Wert und Grund festgehalten — rot, wenn sie sich ändert oder unter 22 LU fällt.
Parallel wird eine Quelle zum Schallpegel über die Naturtöne eines Alphorns oder Naturhorns gesucht; mit ihr eine eigene
Grenze für das Alphorn oder eine Frage an das Modell.** Grund: festgehalten wird der eingeschwungene Pegel, nicht das
Einschwingen; der Wächter bleibt scharf. Verworfen: b (Ausnahme mit 35,4 LU bei 500 ms — misst am 2. Naturton das
Einschwingen), c (erst mit Quelle ausliefern). Kipppunkt: zeigt die Quelle ein flaches Gefälle (etwa unter 15 LU über die
Naturtöne 4–19), liegt der Fehler in Abstrahlung oder Bohrung des Modells — dann zurück in die Herleitung vor der
Auslieferung.

✅ **GSB1 a** (Patrik S274, „Alle nach Empfehlung“; nach Patriks Hinweis: „bevor die beiden Volläufe gemacht werden, sollen
Demos sowie volle Stücke recherchiert und erstellt werden“): **Neuer Teilschritt 34m-10b *Ganze Stücke des Blechs* vor
34m-11 nach dem Muster GS (`Spielweisen_Konzept.md` §5): Auftrag an die Werkbank (gemeinfreie Werke und Ausgaben je
Instrument, solo oder mit Begleitung durch ein vorhandenes Instrument mit Kern, mit Merkmalen, die das Instrument zeigen),
Patrik startet; Kandidaten vorlegen, übertragen, fehlende Spielweisen bauen; erst dann 34m-11 mit beiden vollen Läufen.
Dieselbe Reihenfolge gilt für jede künftige Klasse und für 34l.** Grund: echte Musik zeigt, was fehlt (am Fauré die
Pedal-Spur der Harfe über der Zeit, GS12 a), bevor ein voller Lauf (zweimal rund 3 h) es festschreibt. Verworfen: b (nur
selbst gesetzte Demos), c (ganze Stücke nach 34m-11). Kipppunkt: findet die Werkbank für ein Instrument kein gemeinfreies
Stück mit belegter Ausgabe, bekommt es nur die Demo.

**Befund K1 (S275, Patrik an der Hörliste `blech_34m`: „Trompete hoch klingt synthetisch, zu sauber im Dauerton … drei
Töne gleichzeitig … fast wie Piano“):** im ff schwingen 25 von 29 Trompeten- und 23 von 35 Posaunentasten nicht periodisch
(Nebentöne neben jedem Teilton, bis −6 dB), das Alphorn ist sauber; der Stimmer prüft „steht“ nur am Hub des Kessels
([Proben](../modellierung/lippe-rohr/proben/2026-12-14_S275_k1_ff_periodisch.md)). ✅ **K1 a:** Ursache am Kern klären,
„zu sauber“ in einer Herleitung mit Fable; ✅ **K1-1 a:** die Abhilfe im Modell herleiten statt einer Druckgrenze (die
Grenze nähme der Trompete ff − pp 10,2 → 5,7 dB; verworfen: b); bis dahin Wächter `34m-K1` mit den bekannten Abweichungen
(`werte/blech_periodisch.txt`). Herleitung ([Fable, S275](../modellierung/lippe-rohr/2026-12-14_S275_herleitung_ff_periodisch.md)):
Faltung der Stoßfront und eine Stoßregel gegen die Flächenregel in `WaveLoop`, nicht die Lippe.
✅ **SS1 a**, ✅ **AT1 a** bis ✅ **AT4 a** (Patrik S275, Wortlaut in der Herleitung §10): SS1 a → 34m-10c, AT1 a / AT2 a →
34m-10d; AT3 a (Spuren *Atem* = Blasdruck, *Lippe* = Abweichung in Cent, Bit für Bit ohne Punkte, Lungenvolumen in der
Planung) und AT4 a (erst Recherche zu Fluss und Atemstellen, dann Vorbelegung aus den Noten mit Skizze) gelten für alle
Blasinstrumente und bekommen ihren Teilschritt nach einer Vorlage zur Einordnung.

✅ **AT3-1 a** (Patrik S280, „Alle nach Empfehlung“): **Atem und Lippe sind Kern-Linien** — der Kern kündigt sie an
(Name, Bereich, Einheit, Vorgabe), das Muster führt sie beim Namen wie die Schalter, aber als Linie, in der Datei unter
`lines`. Verworfen: b (feste Steuer-Spuren 6 und 7 für alle Instrumente — Wissen einer Klasse im Modell der App).
Kipppunkt: sollen Atem und Lippe als Überlagerung an Clips kommen, bevor es eine zweite Klasse mit Linien gibt.
✅ **AT3-2 a** (geändert durch XB1 a, S296: auf der Stufe in dB)**:** **Stärke für Blasdruck und Lippe = Stufe × Expression × Atem**, Vorgabe Atem = 1 (ohne Punkte genau
heute); Atem trägt die Führung des Spielers (später die Vorbelegung aus AT4), die Expression die Dynamik des Stücks.
Verworfen: b (Expression wird Pegel, sobald Atem Punkte hat), c (Expression gilt dann nicht). Kipppunkt: muss die
Vorbelegung den Atem absolut setzen (leer = kein Druck), dann c.
✅ **AT3-3 a:** In 34m-10e nur die zwei Spuren; **Lungenvolumen und Kraft des Mundstücks kommen mit AT4** nach der Recherche
und mit gemessenem Fluss (der Fluss des Modells liegt um das 0,3- bis 6,5-Fache daneben). Verworfen: b (Anzeige aus dem
Fluss des Modells als Annahme). Kipppunkt: findet die Recherche keinen belastbaren Fluss, kommt AT4 c vor die Anzeige.
✅ **AT4-1 a:** Die Recherche zu Fluss und Atemstellen wird **Auftrag 56 der Werkbank**, geschrieben in S280, gestartet nach
dem 19.12.2026 (Kostengrenze bis dahin); 34m-10e wird inzwischen gebaut. Verworfen: b (eigene Sitzung jetzt). Kipppunkt:
ist 34m-10e früher fertig oder soll AT4 vor dem 19.12. kommen, dann b.
✅ **AT4-1 b** (Patrik S280, nach dem Bau von 34m-10e; löst AT4-1 a ab): **Die Recherche läuft in LumiViz S281 in der Sitzung
selbst**; Auftrag 56 ist zurückgezogen (Guthaben der Werkbank bis zum 19.12. bei 4,55 $, der Auftrag rechnet mit 8 $) und
liegt als Vorlage unter `LumiViz_Research/_alt/zurueckgezogen_2026-12-17/`. Bericht nach
`docs/modellierung/lippe-rohr/recherche/`, gegengelesen am Seitenbild.
✅ **AT3-S a** (Patrik S280, Skizze gebilligt): **Im Instrument-Editor stehen *breath* und *lip* als Haken in der Zeile
*Lanes* nach den Steuer-Spuren und vor den Schaltern des Kerns, im Raster als Linien wie die Expression** (eigene grüne
Farbe), vor dem ersten Punkt gestrichelt die Vorgabe (breath 1, lip 0 Cent); *lip* über den ganzen Bereich ±1200 Cent um
eine Mittellinie bei 0, feine Werte per Doppelklick; Tooltip und Hinweiszeile nennen die Bedeutung (breath: „strength =
velocity × Expression × breath“, lip: „the slide does not follow“).

Teilplan 34m-10f (Patrik S281, „Alle nach Empfehlung“; Grundlage der
[Bericht der Recherche](../modellierung/lippe-rohr/recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md) und die
Rechnung über die ganzen Stücke: Arban 85,6 l in 24 Phrasen, 8 über 3,6 l; Guilmant 138,5 l in 32, 13 darüber; Kühreihen
71,7 l in einer Phrase ohne Lücke):
✅ **AZ1 a:** Eine Atemstelle ist ein **Atemzeichen am Muster** — Stelle und Dauer (Vorgabe 0,3 s nach Fuks), kürzt die
klingende Note davor um diese Zeit und füllt die Lunge; die Noten bleiben, *breath* behält seine Bedeutung (AT3-2 a); neue
Fassung der `.lvloop`. Verworfen: b (*breath* 0 = Stille, ändert AT3-2 a; der nutzbare Bereich schrumpft, weil pp schon
1,25 × Schwelle ist), c (die Vorbelegung kürzt die Noten selbst; die Länge der Partitur ginge verloren). Kipppunkt: werden
Atemstellen auch ohne Lunge als Phrasierung für alle Instrumente gebraucht, ist es dieselbe Angabe für alle Kerne.
✅ **LV1 a:** **Schalter *Lungs* am Muster, Vorgabe aus** (Bit für Bit wie heute); an: Vorrat angezeigt, **der Ton endet bei
leerem Vorrat**; die ganzen Stücke schalten ihn erst nach ihren Atemzeichen ein. Verworfen: b (nur Anzeige — ein Stück, das
niemand atmen kann, klänge weiter), c (immer an — Arban, Guilmant, Kühreihen verstummten an 8, 13, 1 Phrase). Kipppunkt:
soll jedes Blech-Muster atmen, dann c mit einer Vorbelegung beim Öffnen.
✅ **FG1 a:** Der Fluss des Alphorns ist **das Gesetz der Posaune**, als Annahme markiert (Mundstück und Lage am nächsten:
Alphorn 277–740 Hz, gemessen Posaune 114–570 Hz; Kühreihen 0,33 l/s im Mittel). Verworfen: b (Alphorn ohne Lunge bis zu
einer Messung). Kipppunkt: bringen die Texte von Bouhuys Werte zu Horn oder Alphorn, ersetzen sie die Übertragung.
✅ **ST1 a:** Zwei Kanäle mit demselben Muster werden zwei Spieler über eine **Streuung je Vorkommen in der Planung**: je Note
ein fester Versatz der Lippe aus der Saat, SD nach Lage nach Bertsch 1998 S. 4–5 (tief ≈ 15 Cent, Mitte und hoch ≈ 7 Cent),
zuerst am Blech, schaltbar am Muster; Einsatz und Stärke erst mit Quelle. Heute unterscheiden sie sich nur um SD ≈ 2 Cent
([Proben S281](../modellierung/lippe-rohr/proben/2026-12-17_S281_lippe_und_kanaele.md)). Verworfen: b (Versatz als Punkte
der Vorbelegung — gleiche Muster lesen gleiche Punkte), c (später). Kipppunkt: soll es für alle Instrumente gelten, wird es
ein eigener Schritt außerhalb von 34m.
✅ **KR1 a:** Die **Kraft des Mundstücks kommt nicht in 34m-10f** (ändert AT3-3 a): kein Modell liest sie, gemessen ist nur
die Trompete (Kenny 1985, Zahlen aus OCR). Verworfen: b (Anzeige an der Trompete). Kipppunkt: soll die Anzeige der Lehre
dienen, dann b mit gegengelesenem Kenny.
✅ **LB1 a:** Der Befund an der Linie *lip* wird ein **eigener Schritt 34m-10g nach 34m-10f** (Herleitung, Fable-Kandidat nur
mit Freigabe); 34m-10f braucht die Lippe nur in ±15 Cent. Verworfen: b (vorher klären). Kipppunkt: soll *lip* jetzt in
Stücken spielen, dann b.
Nicht in 34m-10f (zur Kenntnis vorgelegt S281): ein Einatemgeräusch an den Atemzeichen — am Blech nicht gemessen.
✅ **FS1 a** (Patrik S281, nach dem Messfall 34m-10f-3, [Probe](../modellierung/lippe-rohr/proben/2026-12-17_S281_lunge_messung.md)):
**Der Fluss folgt der gespielten Dynamik, wie gemessen** — die Tafel pp / mf / ff je Taste (Iowa / TU, heute `STEPS_TRUMPET`
/ `STEPS_TROMBONE` im Schreiber der Stücke) wird ein Kern-Wert mit Quelle; der Pegel einer Note ist ihre Stufe in dB, Expression
und Atem werden über die gestimmten Kurven des Kerns in dB umgerechnet (umgekehrt zu BD1 a), dieser Pegel gegen die Tafel der
Taste gelesen, log Q linear dazwischen; am Alphorn ohne Tafel −21,5 / −9 / 0 dB als Annahme (Mittel der Posaune). Grund: über
die Stärke e des Kerns bekommt eine mf-Note der Trompete nur 27–84 % des gemessenen Flusses (e bei mf 0,006–0,43), Arban 54 statt
86 l Luft. Verworfen: b (Fluss über e, wie in 34m-10f-1 gebaut). Kipppunkt: soll die Lunge dem Druck des Modells folgen (der
Fluss am Spalt aus dem Kern selbst), dann b. Gebaut S281 (34m-10f-3).
✅ **FS1-1 a** (Patrik S281): **Das Muster nennt seinen Maßstab der Dynamik** (`Lungs::massstab`, Datei `dynamicScale` in
`lungs`, Vorgabe 1): der Fluss liest „Pegel / Maßstab“ gegen die Tafel — die notierte Dynamik. Die ganzen Stücke des Blechs
schreiben ihre Stufen als Tafel × 0,5 (AR4 a, GL1 a, KH3 a) und tragen Maßstab 0,5 (`make_whole_pieces.py`, `lungs`).
Gerechnet: ohne Maßstab bliesen sie 86 / 139 / 72 l statt 57 / 112 / 49 l (eine notierte mf-Note läse sich halb mf, halb ff).
Verworfen: b (FS1 a wörtlich, ohne Maßstab). Kipppunkt: verschwindet die Stauchung aus den Stücken, braucht es keinen Maßstab.
✅ **AZ2 a** (Patrik S281): „Breathe from notes“ setzt ein Atemzeichen in einer Phrase **nach der längsten Note, nachdem die
Hälfte des Vorrats verbraucht ist** (bei Gleichstand die spätere; gibt es keine, vor der Note, die nicht mehr reicht). Gerechnet
an den drei Stücken (4 l): auf unter die Hälfte gekürzte Noten 1 / 2 / 5 gegen 2 / 10 / 9 bei „so spät wie möglich“, bis auf
30 ms 0 / 2 / 0 gegen 2 / 8 / 4, bei 0 / 1 / 2 Zeichen mehr. Verworfen: b (so spät wie möglich). Kipppunkt: sollen möglichst
wenige Zeichen gesetzt werden, dann b.
✅ **AZ3 a** (Patrik S281): Der Befehl rechnet **über alle Vorkommen** (alle Clips, alle Wiederholungen) und setzt Zeichen, bis
keines mehr leer wird; ein Zeichen kommt an die Stelle, die das erste leere Vorkommen braucht. Verworfen: b (nur das erste
Vorkommen). Kipppunkt: sollen die Zeichen nur zum ersten Durchgang passen, dann b.
✅ **ST1-1 a** (Patrik S281; präzisiert ST1 a): Die Lippe streut je Note **nach ihrem Teilton** — Bertsch 1998 Tab. 1 (S. 5,
35 Trompeter, klingend F3–F5) gibt die Streuung je Ton, je Teilton gemittelt 2 → 14,0 · 3 → 9,9 · 4 → 7,4 · 5 → 6,7 · 6 →
8,3 Cent (über 6 wie 6, Teilton 1 wie 2). Den Teilton nennt der Kern je Taste: Alphorn der Naturton; Trompete und Posaune
aus Zielton, Grundton des offenen Rohrs (Trompete 116,54 Hz, Posaune 58,27 Hz, Vorgabe neu) und gestimmter Zusatzlänge
`slideExtension` (Teilton = gerundet Zielton / (c / (2 · (L₀ + Zusatz)))). Posaune und Alphorn mit den Werten der Trompete
als Annahme. Verworfen: b (nach der Taste — die Posaune spielte fast überall mit dem Wert des lockersten Trompetentons).
Kipppunkt: ist der Teilton der Posaune aus dem Zug nicht eindeutig, die gestimmte Zuglage; fehlt sie, b für die Posaune.
**Gebaut S282** (34m-10f-5); der Kipppunkt hält nicht an: der Teilton ist aus Grundton und gestimmter Zusatzlänge
eindeutig (Posaune Rest +0,04 … +0,37, Trompete ≤ 0,10).
✅ **ST1-2 a** (Patrik S282; präzisiert ST1-1 a): Bertsch misst die **gespielte** Tonhöhe — von einem Versatz auf *lip*
kommt am Ton je Taste nur ein Anteil an (Posaune 0,31 … 1,1, Trompete 0,09 … 1,5, Alphorn −0,4 … 2,1; Probe
`lippe-rohr/proben/2026-12-17_S282_streuung_messung.md`). Deshalb: der Versatz liegt auf der Lippe, seine SD je Taste ist SD
(Bertsch) / |Anteil|; den Anteil misst der Stimmer je Taste bei mf mit *lip* auf ±10 Cent als gestimmte Kurve
`lipPitchShare` (nach allen übrigen; veraltet mit ihnen, etwa nach 34m-10g), höchstens 50 Cent auf der Lippe
(`kSpreadLipMaxCent`, von Claude: ab rund ±100 Cent springt der Ton). Verworfen: b (Posaune über den Zug — *pitch*
bewegt an Trompete und Alphorn nur die Lippe, gemessen Zeile für Zeile gleich), c (wie gebaut, bekannte Abweichung bis
34m-10g). Kipppunkt: ändert 34m-10g die Lippe grundsätzlich, wird der Anteil von selbst neu gestimmt.
**Gebaut S282**; gespielte SD gegen Bertsch auf 0,8 … 1,25 (direkt gemessen mit ±SD auf der Lippe): Posaune 26 / 26,
Trompete 18 / 22, Alphorn 10 / 16. **Bekannte Abweichungen** (Ursache die Lippe des Kerns, LB1 a, 34m-10g): am Deckel
Trompete 59 / 60 und Alphorn 58 / 61 / 68 (Anteil 0,03 … 0,10, gespielt 0,2 … 0,5 der Soll-SD); Alphorn 64 / 66 zieht die
Lippe gegenläufig (Anteil −0,43); an der Trompete im ff 63 / 66 / 72 nicht linear (+17 Cent Lippe → bis +40 Cent Ton,
gespielt 2,7 … 3,5 der Soll-SD).
✅ **AZ1-S a** (Patrik S281, Skizze gebilligt): **Instrument-Editor eines Kerns mit Fluss** (heute das Blech):
- **Zeile *Breath*** unter der Zeile *Lanes*: Schalter **Lungs** (LV1 a, Vorgabe aus), Schalter **Spread** (ST1 a), Befehl
  **Breathe from notes…** (34m-10f-4) und eine Summe „Lungs 4.0 l · used 3.1 l · 2 empty“ (Vorrat, verbrauchte Luft der
  größten Phrase, Zahl der Stellen mit leerem Vorrat). Der **Vorrat ist eine Zahl am Muster, Vorgabe 4,0 l** (gesetzt, ohne
  eigene Quelle; Bericht S281: Vitalkapazität der Trompeter 5,3–5,7 l, eine Posaunistin bläst je Ton 3,5–3,8 l aus).
- **Spur *Breath marks*** schmal über den Noten: das Atemzeichen als Komma „,“; Klick in die Spur legt eines an, Ziehen
  verschiebt, Doppelklick setzt die Dauer (Vorgabe 0,3 s, neben dem Zeichen angeschrieben), Rechtsklick löscht.
- **Noten:** der von einem Atemzeichen gekürzte Teil der Note davor gestrichelt, die Note selbst bleibt; mit *Lungs* an die
  Note, an der der Vorrat leer wird, rot, ihr stummer Rest gestrichelt.
- **Spur *Lungs*** unter den Noten: der Vorrat je Vorkommen als Linie von 0 bis zum Vorrat (Skala links, Vorrat gestrichelt
  als Obergrenze), steigt an Atemzeichen und Lücken, rot wo leer; Tooltip nennt den Fluss der Note in l/s und den Vorrat am
  Zeiger.
- **Lungs aus:** die Spur *Lungs* ausgegraut, die Zeile zeigt „off – sounds as before“; **Atemzeichen kürzen ihre Note auch
  dann** (AZ1 a: Notation, unabhängig von der Lunge).

Entscheide S283 (Patrik, „Alle nach Empfehlung“; Frage Patrik: einen Schub mehr Luft je Zeit und Einatmen schneller oder
weniger, als Rampe bis fast senkrecht):
✅ **SB1 a:** **Die Linie *breath* reicht über 1 — ein Schub über die geschriebene Dynamik, höchstens ff**; der Fluss der Lunge
folgt; bis 1 Bit für Bit wie heute. Verworfen: b (Umweg über lautere Noten und *breath* < 1 — vermischt Notation und
Spielweise). Kipppunkt: ein hörbar luftigerer Ton bei gleicher Lautstärke ist eine eigene Linie (Atemgeräusch, 34m-10d).
✅ **SB1-1 a** (Patrik S284; Befund S283 beim Bau: das Produkt Stärke × *breath*, gekappt an 1, wirkt ab pp nicht — an Taste 58
hat die Trompete und das Alphorn bei −12 dB die Stärke 0, die pp-Grenze, der Rest als Pegel): **über 1 wirkt der Faktor auf die
Stufe in dB — Stufe + 40 · lg Faktor, höchstens 0 dB (ff); Stärke und Rest neu über die gestimmten Kurven, laufend je
Millisekunde mit laufendem Rest** (Atem 2 = +12 dB, das Spiegelbild von Expression 0,5 = −12 dB). Verworfen: b (Stärke linear zur
ff-Stärke, Rest bleibt — eine pp-Note der Posaune hätte mit Atem 2 ff-Stärke bei −7,4 dB), c (das Produkt, wie in S283 gebaut).
Gebaut S284 (34m-10f-7): `brass::levelWithFactor`; von Claude gesetzt: **der Faktor ist Expression × Atem** wie bisher (die
Planung und das Flussgesetz kennen nur ihn) — Expression 0,5 mit Atem 2 klingt wie ohne beide. Mit Atem 1,5 bei −12 dB Stärke
Posaune 0,68, Trompete 0,57, Alphorn 0,38 (vorher 0,18 / 0 / 0); der Teilstand S283 `.claude/handover/s283_sb1_produkt.patch`
bleibt nur zum Nachlesen.
✅ **EA1 a:** **Ein Atemzeichen trägt eine Menge (Prozent des Vorrats, Vorgabe 100 %), die Füllung läuft als Rampe über seine
Dauer** (kurz = fast senkrecht); Lücken ohne Zeichen füllen weiter ganz; in der Datei ein Tripel `[Step, Dauer, Menge]`,
immer geschrieben. Verworfen: b (dazu eine Höchstgrenze des Einatemflusses — heute unbelegt; ein angenommener Wert um
8 l/s füllte in 0,3 s nur rund 2,4 l, am Kühreihen mit Atmung braucht die größte Phrase 3,9 l). Kipppunkt: belegen die
Texte von Bouhuys einen Einatemfluss, kommt die Grenze dazu. Gebaut S284 (34m-10f-8): `BreathMark {stelle, dauer, menge}`,
`.lvloop` Fassung 23 (ein Paar aus Fassung 22 atmet ganz); von Claude gesetzt: **die Menge kommt zum Vorrat dazu** (Vorrat +
Summe der Mengen × voll, höchstens voll — nicht „bis auf die Menge füllen“; 100 % füllt in beiden Lesarten ganz, Bit für Bit
wie Fassung 22), die kleinste Menge 5 %; die Rampe beginnt nicht vor dem Ende der Note davor; eine Lücke ohne Zeichen springt
in der Spur *Lungs* weiter am Anschlag.
✅ **RF1 a:** SB1 als 34m-10f-7 und EA1 als 34m-10f-8 vor 6e und 6f (die ganzen Stücke werden einmal mit dem fertigen
Modell gerechnet). Verworfen: b (erst 6e / 6f — ein zweiter langer Lauf mit den ganzen Stücken).
✅ **6E-1 a** (Patrik S284, „Alle nach Empfehlung“): **Jedes ganze Stück des Blechs gibt es einmal, und es atmet.** Nach
`make_whole_pieces.py` setzt der Fall „Loop Blech 34m-10f-6e“ (Schreiber `LUMIVIZ_BRASS_WHOLE_BREATH_WRITE=1`) an jedem
Muster eines Instruments, das atmet, *Breathe from notes* mit 4 l und *Lungs* an; Titel und Lautstärke bleiben die des
Python-Schreibers. Der Schritt ist ein Fixpunkt — auf die mitgelieferte Datei angewandt ändert er nichts, läuft der
Python-Schreiber allein, wird der Fall rot. `full/kuehreihen_appenzeller_breath_demo` entfällt (archiviert unter
`E:\archive\LumiViz\entfernt\S284_6e\`), `alphorn_breath_demo` bleibt als kleines Beispiel, Patriks
`…_breath_demo2` bleibt. Gesetzt: Arban 28-mal Einatmen (24 Zeichen an Lücken, 4 in Phrasen), Guilmant 49 (32 / 17),
Kühreihen 15 (1 / 14); keine Note endet leer, keine ist stumm, die größte Phrase 3,83–3,90 l. Spitze Arban −1,200,
Guilmant −1,173 dBFS unverändert, Kühreihen mit 0,5468 −0,265 dBFS, Lautstärke 0,491. Verworfen: b (zwei Dateien je Stück,
ohne und mit Atmung — der Vergleich bleibt über *Lungs* aus im Editor). Kippt, wenn beide Fassungen als feste Dateien
gebraucht werden (Hörliste).
✅ **6E-2 a** (Patrik S284): **In den ganzen Stücken ist *Spread* an** (wie A1 a). Verworfen: b (aus). Kippt, wenn die
bekannten Abweichungen der Streuung (34m-10g) in einem Stück hörbar falsch liegen.

**34m-10g (S286).** Befund und Herleitung: [2026-12-18_S286_herleitung_lippe_biegung.md](../modellierung/lippe-rohr/2026-12-18_S286_herleitung_lippe_biegung.md). Die Lippe des Kerns (ein Freiheitsgrad, nach außen) kann nur über
der Resonanz der Bohrung spielen: unten ist die Resonanz eine Wand (Reichweite = Abstand Ton–Spitze: Posaune 18–237,
Trompete 17–126, Alphorn 0–80 Cent), oben stirbt der Ton, wo die Schwelle den Blasdruck übersteigt. Die bekannten
Abweichungen der Streuung (ST1-2 a) sind dieselbe Ursache. Gemessen geht das Lippen durch die Resonanz nach unten
(Boutin, Smith & Wolfe 2020: rund ein Ganzton ab, ein halber Halbton auf).
✅ **LB1-1 a** (Patrik S286): **Die Lippe bekommt eine zweite Schwingung, die nach innen schlägt** (Cullen, Gilbert &
Campbell 2000 Tab. B: f₂/f₁ 1,17–1,24, Stärke 0,81–2,0, Q₂/Q₁ 0,76–1,68), als neue Rechenfassung, gestuft: Stufe 1 Kern
und Analyse mit Stärke 0 (Bit für Bit), Stufe 2 Stimmen mit Messfall gegen alle Zielgrößen und Haltepunkt, Stufe 3
Instrumente und Bezüge. Verworfen: b (die Lippe bleibt, die Linie bekommt je Taste gestimmte Wände; Reichweite als
bekannte Abweichung), c (Lippe nach Adachi & Sato 1995: an der Trompetenbohrung −530 Cent unter der Spitze bei
unverändertem Pegel, Lücke zwischen den Naturtönen, keine Werte für Posaune und Alphorn).
**Stufe 2 gemessen** (Mediane der Tabelle, Herleitung §7a): Posaune in ihren echten Zuglagen (B♭2, F3, B♭3, D4, F4 in
erster Lage; heute B♭2 mit 0,249 m), *lip* an B♭3 −141 / +80 (gemessen −132 / rund +50), kein Abriss, 0 Fälle über
−40 dB; aber Schwelle halbiert (B♭2 357 statt 793 Pa, gemessen 944), pp → ff 9,3 statt 20,6 dB, Pegel im mf über den
Umfang 31,5 statt 25,9 dB(A), Pedalton 34 spricht nicht an; Trompete nur 7 von 29 Tasten im mf auf ±10 Cent (Resonanzen
der Bohrung 17–126 Cent unter den Zielen); Alphorn 14 von 20.
✅ **LB1-2 a** (Patrik S286, am Haltepunkt): **Die Lippe mit zwei Schwingungen wird zu Ende hergeleitet, bevor
Instrumente geschrieben werden** — Teilschritte 34m-10g-2a bis -2d (Tafel oben), jeder mit eigener Vorlage, dann
34m-10g-3; bis dahin bleibt die Stärke 0, 34m-11 wartet. Verworfen: b (mit einer Schwingung abschließen, Stufe 1 als
Vorarbeit, die zweite Schwingung als späterer Schritt). Kippt nach 2a / 2b, wenn die Ziele der Trompete auch mit
wärmerer Luft und Werten in Cullens Bereich nicht auf ±10 Cent kommen oder die Schwellen der Posaune nicht im 0,8-
bis 1,6-Fachen der Messung liegen — dann b.

**34m-10g-2a (S287).** Herleitung: [2026-12-18_S287_herleitung_luft_resonanzen.md](../modellierung/lippe-rohr/2026-12-18_S287_herleitung_luft_resonanzen.md).
Der Stimmzug der Trompete (58,1 mm, LR22 a) und die Länge des Alphorns (LR19 a, LR11-2 a) waren am Ton der Lippe mit
einer Schwingung gestellt, die 50–130 Cent über der Resonanz spielt; mit 58,1 mm liegt die Trompete 36–59 Cent unter der
gemessenen Impedanz desselben Instruments. Die Luft im Kern war 20 °C; gemessen entspricht die gespielte Bohrung 25,0–28,8 °C
trocken (Boutin u. a. 2013: CO₂ gleicht Wärme und Feuchte weitgehend aus), die Literatur setzt 27 °C an, Braden 2006 und
Harrison-Harsley 2018 rechnen bei 26,85 °C. Nachgerechnet mit zwei Schwingungen (Mediane Cullen): Trompete bei 26,85 °C
und Stimmzug 21 mm 25 / 25 / 25 von 29 gestimmt, alle 29 im mf in der Reichweite von *lip* (S286: 14 / 7 / 5, 16); Alphorn
18 / 19 / 19 von 20 (mit Kegel 1 −15 mm alle 20 erreichbar); Posaune 33 / 33 / 33 von 35, alle erreichbar. a₂ ändert in
Cullens Bereich die Zahl der Tasten nicht, die Schwelle um den Faktor 1,7 (→ 2b). **Der Kipppunkt von LB1-2 a greift
nicht.**
✅ **LF1 a** (Patrik S287, „Alle nach Empfehlung“): **Die Luft in der gespielten Bohrung der Klasse 7 ist trockene Luft
bei 26,85 °C (300 K) mit den Werten nach Benade / Keefe** (c 347,23 m/s, ρ 1,1769 kg/m³, η 1,846·10⁻⁵ Pa·s, γ 1,4017,
Pr 0,7073; Harrison-Harsley 2018 Tab. 2.4), für Posaune, Trompete und Alphorn gleich. Sie ist ein Wert des Instruments
(`BrassPerformance::air`, in der Tafel als Temperatur mit Quelle), nicht die Vorgabe der Struktur; die Ventillängen der
Trompete rechnen mit ihr. Gebaut in S287 das Durchreichen mit unveränderter Luft (20 °C, Bit für Bit); der Wert kommt
mit Rechenfassung 4 in 34m-10g-3. Verworfen: b (20 °C bleibt, Ausgleich über die Länge — Stimmzug 4,9 mm, die Bohrung
20 Cent über der gemessenen Impedanz, Alphorn 3,37–3,38 m unter der Herstellerspanne), c (Gemisch aus Temperatur,
Feuchte, CO₂: drei Annahmen ohne Messung an Trompete und Alphorn für dieselben 20 Cent). Kippt, wenn eine Messung der
Luft in gespielter Trompete oder Alphorn außerhalb 25–29 °C liegt (Gilbert, Ruiz & Gougeon 2006 liegt nicht vor).
✅ **LF2 a** (Patrik S287, „Alle nach Empfehlung“; **ändert LR22 a**): **Der Stimmzug der Trompete wird an der gemessenen
Impedanz gestellt** (Harrison-Harsley 2018 Abb. 4.16, Spitzen 2–6 der offenen Bohrung, gerechnet bei 20 °C, auf −7 … +9
Cent): **21 mm** statt 58,1 mm. **Alphorn:** das Kriterium von LR19 a bleibt (im mf an der Mitte des klingenden Bereichs),
die Länge wird in 34m-10g-3 mit der Lippe mit zwei Schwingungen und der Luft nach LF1 a neu gestellt, in der
Herstellerspanne 3,40–3,47 m und so, dass der zweite Naturton erreichbar bleibt (Stand der Probe 3,407–3,422 m).
**Posaune:** Bohrung unverändert, der Zug stimmt. Verworfen: b (beide am gespielten Ton stellen — versteckt Fehler der
Lippe wieder in der Bohrung; mit 29 / 37 mm 24 / 23 / 22 bzw. 21 / 21 / 20), c (Bohrungen bleiben: 15 / 12 / 12). Kippt,
wenn mit den Lippenwerten aus 2b und dem Stimmer aus 2d bei 21 mm mehr als zwei Tasten der Trompete außerhalb ±10 Cent
bleiben, die ein anderer Stimmzug trüge; wenn die Messtemperatur der Impedanz bekannt wird (1,2 mm je Kelvin); wenn das
Alphorn in der Herstellerspanne den zweiten Naturton nicht erreicht (dann als bekannte Abweichung vorlegen).
Für 2d vorgemerkt: `nearestValley` und das Suchfenster „vom Ort bis zum Tal“ taugen mit zwei Schwingungen nicht (das Tal
liegt am Rand des Fensters; Register an Trompete 71–78 je nach Stimmzug falsch; Stellen unter der Resonanz fehlen:
Trompete 59–62). Für 2b / 2c: Pegel im mf über den Umfang 21–23 statt 14 dB(A) an der Trompete, Schwellen des Alphorns
an 82 / 83 bei 13–18 kPa.

**34m-10g-2b (S288 gerechnet, S289 Herleitung und Entscheid).** Herleitung: [2026-12-18_S288_herleitung_lippenwerte.md](../modellierung/lippe-rohr/2026-12-18_S288_herleitung_lippenwerte.md).
Zielgrößen: Posaune Gilbert, Leblanc & Vergez 2018 Abb. 4 (Tenor, mittlerer Munddruck im piano, Naturtöne 2–8: 944 /
1372 / 1779 / 2333 / 2888 / 3916 / 5109 Pa — **berichtigt** die Herleitung S286 §7a, die für B♭3 / B♭4 1528 / 2890
nannte), Trompete Doc, Vergez & Hannebicq 2023 Tab. I (Schwelle, Register 2–6: 1047 / 1788 / 2477 / 3158 / 4109 Pa);
Streuung zwischen Spielern Faktor 2 (Fletcher & Tarnopolsky 1999: 4 / 7 / 8 Pa/Hz). Cullen, Gilbert & Campbell 2000
Tab. B (am Seitenbild gelesen) unverändert: die Einstellungen 8 / 10 (f_L 209,5 / 216 Hz) geben am vierten Naturton der
Posaune S / Messung 0,71 / 0,69; jede feste Einstellung läuft über die Naturtöne um den Faktor 5–10 auseinander.
Im Zeitschritt an der Bohrung nach LF1 a / LF2 a (gestimmt pp / mf / ff auf ±10 Cent; S / Messung; Pegel im mf über
den Umfang in dB(A); Dynamik pp → ff):

| Fassung | Posaune (35) | Trompete (29) | Alphorn (20) |
|---|---|---|---|
| eine Schwingung (heute) | 35 / 35 / 35; 0,84–1,00; 25,9; 16,6 | 28 / 28 / 29; 0,91–1,07; 14,1; 10,7 | 20 / 20 / 20; –; 35,3; 9,8 |
| **a: ein Gesetz (U)** | 34 / 34 / 34; 0,67–0,81; 35,4; 11,2 | 29 / 29 / 29; 0,67–1,01; 16,5; 7,2 | 18 / 19 / 19; –; 36,5; 9,8 |
| b: Gesetze je Instrument | 34 / 34 / 34; 0,65–0,88; 28,8; 10,9 | 29 / 29 / 29; 0,78–0,92; 18,4; 8,5 | 16 / 16 / 18 oder 15 / 15 / 18; –; 30–34; 9,7 |
| c: Ruhespalt als Hebel | 30 / 32 / 32; 0,76–0,84; 31,3; 9,9 | 27 / 25 / 25; 0,73–0,94; 22,8; 6,4 | 19 / 19 / 19; –; 43,9; 9,7 |
| d: Mediane Cullen fest | 34 / 32 / 33; 0,77–1,34; 32,9; 11,6 | 29 / 29 / 29; 1,05–1,38; 22,8; 8,6 | 15 / 16 / 19; –; 45,8; 9,7 |

*lip* an B♭3 bei allen Fassungen mit zwei Schwingungen −132 … −144 / +67 … +74 Cent (gemessen −132 / rund +50); neben
den Teiltönen über −40 dB an Posaune und Trompete kein Fall, am Alphorn mit U vier im ff.
✅ **LW1 a** (Patrik S289, „Alle nach Empfehlung“; **ändert LR8 a, HP5 a, LR15 a**): **Die Lippe mit zwei Schwingungen
folgt an Posaune, Trompete und Alphorn einem Gesetz über der Lippenfrequenz** — Anker Cullen Tab. B, Einstellungen 8–10,
bei f_L = 210 Hz: µ 16,7 kg/m², Ruhespalt 0,49 mm, Breite 12 mm; **µ und Ruhespalt ∝ f_L^(−0,6)**; Güte 9,5; a₂ 1,1,
f₂/f₁ 1,18, Q₂ = 1,2 · Q₁ (Mediane der Tabelle). Belegkraft: Anker und Mediane „gemessen an künstlichen Lippen,
übertragen“, Exponenten „Rechnung an der Messung“ (kleinste gemeinsame Streuung von S / Messung über Posaune und
Trompete unter 16 Paaren bei Güte 9,5: Mittel 0,73, Faktor 1,09). Die Werte kommen mit Rechenfassung 4 in 34m-10g-3 in
die Tafel; bis dahin bleiben `lipMassAtHz` 0 und die Stärke 0. Verworfen: b (am Alphorn 81–83 nicht erreichbar, die
Trompete mit fester Masse 16,7 weit über Doc), c (Ruhespalt das Zwei- bis Fünffache von Cullens Spalt, Tasten an Posaune
und Trompete fallen), d (Schwelle oben über der Messung, Alphorn oben 60–230 kPa); Güte 10,5 / 12 (S / Messung der
Posaune 0,64–0,68 / 0,57–0,64, Tasten gleich). Kippt: der Exponent des Ruhespalts auf −1, wenn 2c den Pegel über den
Umfang der Posaune mit dem Blasdruck nicht unter die Grenze von LP3 a bringt (−6,6 dB(A) an der Posaune); µ ∝ f^(−0,2)
an der Trompete, wenn Docs Schwelle auf 1,0 getroffen werden soll (0,95–1,10, kostet 5 dB(A) Gefälle); die Güte auf 12,
wenn das Alphorn nach LW2 oben spielbar bleiben soll.
✅ **LW2 a** (Patrik S289, „Alle nach Empfehlung“): **Das Gesetz gilt am Alphorn unverändert; der Umfang nach oben wird
in 34m-10g-2c mit dem Blasdruck entschieden.** Grenze: ein Naturton wird ausgeliefert, wenn sein Blasdruck unter dem
höchsten gemessenen von 25 kPa bleibt (Fletcher & Tarnopolsky 1999 S. 875, stärkster von drei Trompetern); bis dahin
gilt LR19 a. Gerechnet mit U: Schwelle an den Naturtönen 16 / 17 / 18 / 19 / 20 / 21 5,4 / 8,2 / 14,4 / 25,4 / 34,8 /
48,5 kPa (7,2 … 50 Pa/Hz; am Menschen gemessen 4–11 Pa/Hz); Ursache die Bohrung (heute mit einer Schwingung 8,0 / 11,6 /
16,8 kPa an 19–21). Verworfen: b (der Umfang endet jetzt am 16. Naturton — mit Faktoren des Blasdrucks, die 2c noch
ändert), c (eigene Güte 20 am Alphorn: 4,2–10,7 kPa, aber 18 / 18 / 18, Taste 54 fällt, eine Sonderlippe ohne Messung).
Erwartung: 19–21 fallen bei jeder Güte 9,5–12 und jedem Faktor, offen sind 17 und 18.
✅ **LW3 a** (Patrik S289, „Alle nach Empfehlung“; **präzisiert den Kipppunkt von LB1-2 a**): **Gegen die Messung der
Posaune wird der Blasdruck des Kerns im pp verglichen (1,25 · S), nicht die Schwelle S** — Gilbert misst den Druck beim
Spiel im piano. Mit U: S 0,67–0,81, Blasdruck im pp 0,84–1,01 der Messung; **der Kipppunkt greift nicht**, weiter mit
2c. Verworfen: b (S selbst ab 0,8 — Ruhespalt als Hebel oder a₂ 0,81), c (mit einer Schwingung abschließen). Kippt, wenn
2c den Blasdruck im pp nicht in der Nähe von 1,25 · S lässt.
Für 2c vorgemerkt: Dynamik pp → ff 7–12 dB(A) mit jeder Fassung mit zwei Schwingungen; Pegel über den Umfang der Posaune
35,4 dB(A); Alphorn oben nach LW2 a. Für 2d: Pedalton 34 der Posaune, Alphorn 42. Für 34m-10g-3: die Bedeutung von *lip*
(Reichweite an B♭2 nach unten −300 gegen gemessen höchstens −239).

**34m-10g-2c (S290).** Herleitung: [2026-12-18_S290_herleitung_blasdruck.md](../modellierung/lippe-rohr/2026-12-18_S290_herleitung_blasdruck.md).
Neuer Messfall `LUMIVIZ_34M10G2C_MEASUREMENT` (Kennlinie je Taste über 0,6 … 8 · S mit Pegel, Cent, Einschwingen, Fluss,
Schwerpunkt; Dynamik am Dauerton; Einzelton bei Stufe −3 dB nach der Kette von LP3 a am Kern). Neue Zielgrößen: der
gemessene Blasdruck und Luftfluss von leise nach laut (Fréour 2013 Fig. 6.12 / 6.13 Posaune, Fréour u. a. 2010
Trompete) und der Pegel je Ton im pp und ff (TU-Aufnahmen, S276: Posaune im ff über den Umfang 8,4 dB, im pp 20,0 dB,
Dynamik je Taste 16,8 … 32,5 … 37,4 dB; Trompete 10,1 / 22,2 dB, 14,6 … 23,4 … 28,9 dB). Mit LW1 a an der Bohrung nach
LF1 a / LF2 a, Blasdruck 1,25 · S / 3,4 · S:

| Zielgröße | Posaune | Trompete | Alphorn | Posaune mit einer Schwingung |
|---|---|---|---|---|
| Dynamik pp → ff am Dauerton, dB(K) | 6,6 … 9,7 … 13,3 | 4,7 … 7,6 … 13,0 | 4,0 … 9,5 … 10,3 | 7,7 … 14,7 … 18,7 |
| Lautheit über den Umfang, alle / jede dritte Taste | 33,1 / 28,5 LU | 15,2 / 12,1 | 22,4 / 21,0 | 16,4 / 16,3 |
| ff gegen den Verlauf der TU (Spanne der Abweichung) | 31,5 dB | 9,7 | – | 16,6 (bis F4 ±4) |
| Fluss im ff / Messung (tief … hoch) | 0,19 … 1,15 | 0,17 … 0,89 | – | 1,19 … 2,20 |
| gemessener Druck / S: leise; laut | 0,94–1,43; 1,8–3,3 | 1,21–1,48; 2,5 | – | – |

Über 1,5 · S steigt der Pegel um rund 1 dB je dB Blasdruck; unter S steht an den meisten Tasten kein Ton. Gegenfassungen
an der Posaune (Lautheit alle / jede dritte; Fluss im ff): Ruhespalt ∝ 1/f 29,5 / 24,1 LU, unverändert (Trompete S /
Messung 0,42–1,01); Breite 24 mm 29,1 / 26,0; Ruhespalt als Hebel 28,2 / 25,9; zweite Schwingung vom Kessel getrieben
(ohne statischen Anteil; Probe im Kern, wieder entfernt, Patch unter `proben/`) 32,7 / 28,7.
✅ **BF1 a** (Patrik S290, „Alle nach Empfehlung“): **Der Blasdruck bleibt S · 1,25 im Pianissimo bis S · 3,4 im
Fortissimo (LR14 a unverändert), jetzt mit der Schwelle der Lippe mit zwei Schwingungen.** Belegt an drei weiteren
Messungen: leisestes Spiel bei 0,94–1,48 · S, piano bei Gilbert 1,24–1,49 · S (LW3 a hält: 1,25 · S / Gilbert
0,84–1,01), lautestes Spiel 1,8–3,3 · S und 2,5 · S; 3,4 ist der Median der Extreme. Die fehlende Dynamik ist eine
bekannte Abweichung der Lippe (BF3 a), den Rest trägt der Pegel (BD3 a). Verworfen: b (pp 1,10 · S: +1,9 … +3,4 dB,
pp bei 0,74–0,89 von Gilbert, mit der Schwankung nach AT1-1 a in 3–10 % der Zeit unter der Schwelle, Einschwingen
bis 0,30 s), c (pp 1,05 · S: +4,1 … +5,4 dB, unter dem leisesten gemessenen Druck an sieben von neun Stellen, ein
Fünftel der Zeit unter der Schwelle, Einschwingen bis 0,56 s), d (ff fallend mit (f / f_m)^−0,3: Posaune im ff 28,9
statt 32,5 dB(K), Trompete schlechter an ihrer Messung, belegt nur an einem Posaunisten und bei Velut / Doc). Kippt
zu b, wenn die Lippe nach 2e an der Schwelle weich einsetzt und die Schwankung im pp kleiner angesetzt wird; zu d,
wenn ein zweiter Posaunist oder eine Messung am Alphorn den Gang bestätigt.
✅ **BF2 a** (Patrik S290, „Alle nach Empfehlung“; **präzisiert LW2 a, ändert LR19 a**): **Der Blasdruck endet an
Posaune, Trompete und Alphorn bei 25 kPa — das Ende der Kennlinie (`blowingEnd`) liegt höchstens dort, das Fortissimo
wird dort gestimmt. Eine Taste wird ausgeliefert, wenn ihr Pianissimo (1,25 · S) unter 25 kPa liegt.** Mit LW1 a:
Alphorn Naturtöne 2–18 (S an 16 / 17 / 18 / 19 5,4 / 8,2 / 14,4 / 25,4 kPa; am 17. und 18. endet das Fortissimo am
Deckel, Dynamik 10,0 / 4,0 dB; die Tasten 81–83 entfallen), Posaune 74 mit 25 statt 28,1 kPa (−0,7 dB), Trompete
unberührt (höchstens 12,0 kPa). Der Umfang wird mit der endgültigen Lippe (2e) neu abgelesen; gebaut im Stimmer (2d,
heute fester Höchstwert 32 kPa) und in 34m-10g-3. Verworfen: b (auch mf unter dem Deckel: Alphorn 2–17, eine Grenze
ohne Quelle), c (ff unter 25 kPa ohne Deckel: Alphorn 2–16, Posaune 74 entfiele), d (Schwelle höchstens 11 Pa/Hz:
Posaune 73 / 74 entfielen). Kippt zu b, wenn der 18. Naturton im Hörtest nicht brauchbar ist oder eine Messung am
Alphorn kommt.
✅ **BF3 a** (Patrik S290, „Alle nach Empfehlung“; **ergänzt LB1-2 a um den Teilschritt 2e; der Kipppunkt von LW1 a
wird nicht gezogen**): **Fluss und Helligkeit der Lippe mit zwei Schwingungen werden in einem eigenen Teilschritt
34m-10g-2e vor 2d hergeleitet; 2d und 34m-10g-3 warten.** Grund: drei gemessene Größen (Lautheit über den Umfang,
Dynamik, Fluss) zeigen in dieselbe Richtung und stimmten mit einer Schwingung; die Ursache ist eingegrenzt, nicht
gefunden. Fable-Kandidat (Fehlschlag ohne Ursache), nur mit Freigabe für diesen Fall. Verworfen: b (mit LW1 a
weiterbauen, die Posaune mit rund 28,5 LU als bekannte Abweichung, der Bau zweimal), c (Pegelkurve je Taste nach dem
gemessenen ff-Verlauf: richtet eine von drei Größen, verdeckt die Ursache), d (Ruhespalt ∝ 1/f: 29,5 / 24,1 LU,
Schwellen schlechter), e (zurück zu einer Schwingung: an der gemessenen Bohrung der Trompete 11 / 12 / 15 von 29
Tasten). Kippt zu b mit c als Zwischenstand, wenn 2e nach einer Sitzung keine Größe findet — dann steht ein anderes
Lippenmodell (LB1-1 c) mit eigenem Plan zur Frage.
Für 2e und 2d vorgemerkt: die Schwelle der Posaune im zehnten Register (Tasten 73 / 74: 6,4 / 8,3 kPa) liegt über dem
gemessenen Druck bei bequemer Stärke (Fréour: D5 6,03 kPa).

**34m-10g-2e (S291, Fable 5.2 mit Freigabe)** — Herleitung
[2026-12-18_S291_herleitung_fluss_lippe.md](../modellierung/lippe-rohr/2026-12-18_S291_herleitung_fluss_lippe.md).
Befund: mit zwei Schwingungen nach LW1 a öffnet die Lippe in Phase mit dem Druck im Kessel, der Ton sitzt an der
Spitze der Impedanz; die Lippe der Posaune sieht am Grundton 15–27 MΩ (mit einer Schwingung 2,7–10 MΩ), der Kessel
steht bei offener Lippe am Blasdruck, und es fließt, was die Bohrung dabei annimmt. Fläche der Öffnung, Anschlag der
Lippen und Schwenkfluss (Boutin u. a. 2015) ändern das nicht; a₂, f₂/f₁ und Q₂ wirken als eine Familie und verstimmen,
überall angewandt, Trompete und Alphorn (f₂/f₁ 1,5: 16 / 18 / 19 von 29 und 13 / 14 / 14 von 20 Tasten).

✅ **LQ1 a** (Patrik S291, „Alle nach Empfehlung“; **ändert LW1 a**): **Die Stärke der zweiten Schwingung folgt der
Lippenfrequenz: a₂ = 1,1 · (f_L / 185 Hz)², höchstens 1,1; f₂/f₁ 1,18, Q₂ = 1,2 · Q₁, Masse, Ruhespalt und Güte
bleiben.** Belegkraft: angepasst an Lautheit über den Umfang und Stimmung, Richtung nach Newton 2009 (am Menschen
liegt die zweite Resonanz weiter weg und ist schwach). Gerechnet: Posaune 35 / 35 / 35 Tasten mit dem Pedalton,
21,4 / 19,9 LU (LW1 a 33,1 / 28,5), ff gegen die TU 22,7 dB, Dynamik 11,8 dB(K); Trompete unverändert (29 / 29 / 29,
15,2 / 12,1 LU); Alphorn 19 / 20 / 20, 18,1 / 16,7 LU. Bekannte Abweichungen mit Wert: Schwelle der Posaune an den
Tasten 41–47 beim 1,11-Fachen von Gilbert (pp 1,39), der Ton dort 107–155 Cent über der Resonanz, *lip* an den Tasten
54–56 nach unten −32 … −81 Cent, Fluss in der Mittellage 0,24–0,45 von Fréours lautem Spiel, obere Lage im ff 3–16 dB
über dem gemessenen Verlauf. Nachstellen in 34m-10g-2d (Maß 22 LU bei S / Gilbert höchstens 1,0 an B♭2). Verworfen: b
(LW1 a bleibt, Posaune 33,1 LU als bekannte Abweichung), c (schwache Ecke in Cullens Bereich für alle drei: Posaune
32,1 LU, Trompete 20,1 / 17,7 LU), d (je Instrument, Posaune mit f₂/f₁ 1,5: 24,0 LU, hebt das eine Gesetz auf), e (a
mit Masse höchstens 18 kg/m²: 26,3 / 24,8 LU), f (eine Schwingung). Kippt zu b, wenn der Ton an der Resonanz vor der
Lautheit steht (etwa durch 34m-10h); zu d, wenn ein Gesetz je Instrument wieder zulässig ist; zu e mit einem
Zwischenwert, wenn die Schwelle an B♭2 höchstens 1,0 von Gilbert sein muss und 22 LU damit nicht erreichbar sind.
✅ **LQ2 a** (Patrik S291; **präzisiert BF3 a**): **Der Fluss des Kerns wird je Lippenfassung an B♭2 bei 1,4 kPa gegen
0,14–0,25 l/s (Boutin u. a. 2015, sieben Spieler) und an den sieben Tönen bei Fréours bequemer Stärke berichtet, Ziel
das 0,5- bis 1,5-Fache; Fréours lautestes Spiel wird mitberichtet, die Abweichung dort ist bekannt (mit LQ1 a
0,24–0,64).** Verworfen: b (Fréours lautes Spiel als Ziel — nur mit einer Lippe weit über der Resonanz erreichbar), c
(Fluss nur Bericht). Kippt zu b, wenn eine zweite Messung Fréours Fluss bei lautem Spiel bestätigt (Bouhuys 1968 liegt
nicht vor).
BF1 a und BF2 a am Messfall mit dem Gesetz nachgeprüft: beide halten. Für 2d vorgemerkt: der Knick des Gesetzes an den
Tasten 54–56 der Posaune; die obere Lage (66–74) ist im ff in jeder Fassung 3–16 dB zu laut.

**34m-10g-2d (S292, Opus 5.5)** — Herleitung
[2026-12-19_S292_herleitung_stimmer.md](../modellierung/lippe-rohr/2026-12-19_S292_herleitung_stimmer.md). Befund: der Knick
an den Tasten 54–56 kommt vom harten Höchstwert (das Tal der Schwelle liegt auf der Ecke, der Stimmer nimmt das falsche
Register); um das Tal ist die Schwelle fast flach, der Pegel ändert sich um 2–3 LU je 5–10 Cent am Zug.

✅ **NG1 a** (Patrik S292, „Alle nach Empfehlung“; **ändert LQ1 a**): **a₂ = 1,1 · (1 + (155 Hz / f_L)⁶)^(−1/3) — unten wie
1,1 · (f_L / 155 Hz)², rund in den Höchstwert 1,1.** Belegkraft: angepasst. Posaune 35 / 35 / 35, 19,6 / 17,6 LU, S / Gilbert
an B♭2 0,99, *lip* an 54–56 nach unten −137 … −147 Cent; Trompete 29 / 29 / 29, 12,9 / 12,2 LU; Alphorn Naturtöne 2–18 auf
±10 Cent, 17,1 LU. Bekannte Abweichungen mit Wert: Trompete B♭3 beim 1,32-Fachen von Doc (LQ1 a 1,01), Ton der Posaune an
41–46 91–143 Cent über der Spitze. Verworfen: b (150 Hz, weicher gerundet: 19,5 LU, S / Gilbert 1,00), c (LQ1 a bleibt: 21,4 LU,
1,11). Kippt zu b, wenn die Spanne vor der Schwelle zählt; zu c, wenn die Trompete an B♭3 Docs Schwelle halten muss und der
Ast darunter sich im Stimmer nicht bevorzugen lässt.
✅ **NG2 a** (Patrik S292): **Vom Tal der Schwelle aus wird der Zug der Posaune länger gestellt, solange die Schwelle auf der
Taste höchstens 2 % steigt, höchstens bis 30 Cent über die Spitze.** Verworfen: b (im Tal wie bisher: 22,0 LU), c (fest 25 Cent:
S an Taste 74 12,4 statt 8,3 kPa). Kippt zu b, wenn 34m-10h die Bindung aus der Lage genau im Tal rechnet.

**34m-10g-3 (S293, Opus 5.5)** — Bericht [2026-12-20_S293_rechenfassung4.md](../modellierung/lippe-rohr/2026-12-20_S293_rechenfassung4.md). Die
Werte aus LF1 a, LF2 a, LW1 a, BF2 a, NG1 a, NG2 a stehen mit Quelle und Belegkraft in der Tafel, ein Satz für Posaune, Trompete
und Alphorn. Länge des Alphorns nach dem Kriterium von LF2 a 3,400 m (Kegel 1 0,765 m; 115 Pole). Die Schwankung (AT1-1 a) ist an
denselben Aufnahmen neu gestellt: die Lippe mit zwei Schwingungen gibt ihren Versatz nur zum Teil an den Ton weiter, mit den Werten
aus S279 schwankte er an Trompete und Posaune halb so stark wie gemessen. Balance der ganzen Stücke nachgestellt (Posaune +16, Alphorn
+10 dB; GL1 a, KH3 a als Ziel unverändert). Am Seitenbild gelesen: Boutins 1,4 kPa gehören zu einem Spieler, der Bereich des Flusses
0,14–0,25 l/s zu allen Versuchen — in LQ2 a ist „sieben Spieler“ so zu lesen.

✅ **LL1 a** (Patrik 2026-12-20, vorgelegt S293): **Die Zahl der Linie *lip* bleibt die Lippe in Cent gegen ihre gestimmte
Frequenz.** Der Ton folgt ihr nur zum Teil; weiter weg springt er auf den nächsten Naturton. Verworfen: b (die Zahl wird der
gespielte Ton — gilt nur bei mf und in einem engen Bereich, der Wechsel des Naturtons ginge nicht). Kippt zu b, wenn *lip* im
Alltag nur zum Nachstimmen gebraucht wird und 34m-10h die Bindung ohne die Linie löst.
✅ **LL2 a** (Patrik 2026-12-20, vorgelegt S293; ändert SS1-1 a): **Der Pegel der hohen Teiltöne darf gegen die lineare Analyse
an Posaune und Trompete höchstens um die Dämpfung eines Umlaufs bei 6 kHz abweichen, 1,4 dB; am Alphorn 0,6 dB.** Verworfen:
b (die Dämpfung in den Filtern der Schleife ausgleichen, Rechenfassung 5). Kippt zu b, wenn der Hörtest das Blech im ff zu
dumpf findet. Beide mit Zahlen im Bericht §8; am Code ändert keiner etwas.

**34m-10h, Herleitung (S294, Fable 5.2 mit Patriks Freigabe FB1 a)** — [2026-12-20_S294_herleitung_bindung.md](../modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md), Proben `proben/2026-12-20_S294_bindung_*`. Der Kern rechnet eine Kette verbundener Noten schon als einen Ton (IC T2 a), die App gibt ihm am Blech nur nie eine. Mit Rechenfassung 4 wechselt die Kette an Posaune (32 Paare), Trompete (24) und Alphorn (31) bei drei Stärken ohne falschen Ton und ohne Abriss, solange die Lippe springt; gleitet sie in 80 ms, reißt die Posaune in 21 von 48 Läufen der Lippenbindung ab. Gegen Logie 2012 (Horn): Quarte 3. → 4. Teilton 48–74 ms gegen 70–80 gemessen, Oktave 4. → 8. 56–80 gegen 70–100; abwärts schneller als gemessen. Abgeleitet für den Bau: Blasdruck, Stufe und Schub je Glied (`ChainNote::stufe`), Druck über den Wechsel in 200 ms (Logie Abb. 4.3), Ventile gleitend 20 ms (sonst Knack, +27 dB), Zug in der Kette mit der Zeit der Hand T = 2 · √(Weg / 13 m/s²) mittig um den Wechsel (Ekdahl 2001, Kemp u. a. 2015; heute 10,6 m/s), Ketten in der Planung auch ohne Saitensatz; ohne Bindung kein Bit anders. Glissando über den Zug ohne Mulde (≥ −1,4 dB); Lippenglissando geht an der Trompete und am Alphorn aufwärts, in der Tiefe reißt es ab (bekannte Abweichung). Weicher Stoß als Mulde im Blasdruck: 30 / 50 % über 60 ms geben −5 / −12 dB, ohne Messung am Blech (Annahme). **Teilplan 34m-10h-1 bis -6** in der Herleitung §9 (Kern; Bindungsarten; Ketten in der App; Editor nach Skizze; Bindebögen der Stücke und Prüfstein; Abschluss), Schwellen dort. 

✅ **BH1 a** (Patrik S294, „Alle nach Empfehlung“): ***Legato* bindet am Blech ohne Zunge; *Soft tongue* wird eine dritte Artikulation an der Note (`Slur::Soft`, weicher Stoß als Mulde im Blasdruck, Vorgabe 50 % über 60 ms); an der Posaune bekommt auch *Legato* einen leichten Stoß, wo der Zug läuft (Vorgabe 30 %; 0 = ohne); *Slide* ist das Glissando.** Verworfen: b (nur ein Wert des Instruments — Lippenbindung und weich gestoßene Bindung gingen nicht im selben Stück), c (nur die Artikulation — die Posaune schmierte im Legato bis 250 ms offen). Kippt zu b, wenn die weich gestoßene Bindung nie einzeln gesetzt werden soll; zu c, wenn der Hörtest den Stoß der Posaune von selbst störend findet. Die Tiefen sind Annahmen (am Blech nichts gemessen).
✅ **BH2 a** (Patrik S294): **Die Lippe springt in beiden Richtungen auf die gestimmte Lippe der neuen Note; die Dauer des Übergangs ergibt die Rechnung.** Abwärts schneller als gemessen (Logie 2012 Abb. 4.4: rund 80 ms in Stufen), bekannte Abweichung. Verworfen: b (abwärts 10 ms je Teilton: Posaune B♭3 → B♭2 −17,2 statt −5,5 dB), c (20 ms je Teilton: vier Abrisse an der Posaune); beide zeigen die gemessenen Stufen nicht. Kippt zu b, wenn der Hörtest die Bindung abwärts zu hart findet; zu c, wenn die Lippe zwischen den Resonanzen trägt.
✅ **BH3 a** (Patrik S294): **An Trompete und Alphorn ist *Slide* das Lippenglissando über die Naturtöne (*Slide time* je Halbton, Vorgabe 50 ms, wenigstens 25), an der Posaune das Glissando über den Zug (gestimmte Lage, sonst Ausweichlage; reicht er nicht, wie *Legato*); der Abriss abwärts auf Naturtöne unter dem 6. ist bekannte Abweichung mit Wert im Test.** Verworfen: b (nur an der Posaune), c (unter dem 6. Naturton still wie Legato). Kippt zu c, wenn der Abriss im Hörtest als Fehler gehört wird; zu b, wenn *Slide* an Trompete und Alphorn nicht gewünscht ist.

✅ **XB2 a** (Patrik S296, Skizze `skizze_34m-10h-4`, 34m-10h-4): **Im Instrument-Editor steht *Legato* als Bogen je Notenpaar, *Soft tongue*
als Bogen mit Strich und „ST“, *Slide* als Linie mit Pfeil und „SL“; eine Note, die trotz ihrer Artikulation nicht bindet, trägt ein rotes
„!“, der Tooltip nennt den Grund. Das Menü bietet *Bind to the previous note* (*Tongued*, *Legato*, *Soft tongue*, *Slide* — genau eines),
die Tasten L, T, S schalten sie. Im Creator sind die sechs Werte als *Bound notes* stellbar, die ersten stellbaren Werte eines Kerns.**
Gebaut S296: `slursWithReason`, `NoteGrid::setSlurKind`, `ParameterSpec::adjustable`, `CoreType::withoutEffect`, `CoreView`. Dabei
behoben: die Kürzel Gr, ↘, ↗ (Skizze S271) zeichnete der Editor an Blech-Noten nie. Verworfen: b (Creator nur zum Ansehen bis 31g),
c (ein Bogen über die Gruppe).

✅ **XB1 a** (Patrik S296; Befund S295, [Messung](../modellierung/lippe-rohr/proben/2026-12-20_S296_expression_messung.md)): ***Expression* an
Kernen mit dauernder Anregung (Blech, Zunge) wirkt auf der Anschlagstufe in dB — Stufe + 40 · lg Expression, unter der Dynamik der Taste der
Rest als Pegel (BD3 a); *breath* unter 1 ebenso (über 1 schon seit SB1-1 a). Ändert AT3-2 a (Produkt der Stärken).** Grund: nur so folgt die
Lautheit der gezeichneten Kurve und zugleich die Klangfarbe dem Blasdruck; das Produkt wirkt bei mittlerem Anschlag kaum und blendet nie aus.
Gebaut S296: `dynamics::atLevelWithFactor`, `dynamics::levelContour` (beide Kerne), die App legt die Expression in den Ton (`tonesInClip` mit dem
Clip, `expressionInTone`), `plane` legt dort keinen Pegel mehr dahinter. Elf mitgelieferte Loops klingen dunkler im Leisen (Lautheit gegen vorher
höchstens 0,4 LU, gemessen vor dem Bau). Verworfen: b (Produkt wie AT3-2 a), c (Pegel wie bisher).

✅ **BH4 a** (Patrik S297, „Alle nach Empfehlung“; vorgelegt als VZ1; [Protokoll](../modellierung/lippe-rohr/proben/2026-12-20_S297_boegen_messung.md) §3): **Ventile gleiten in
einer Kette 10 ms ab dem Wechsel (`valveTime`, vorher 20 ms).** Mit 20 ms brachen im Leisen 25–27 von 192 Ventilpaaren der Trompete ein, im
Arban 29 von 336 gebundenen Noten; mit 10 ms 5–6 Paare, der Knack des Sprungs bleibt weg. Verworfen: b (5 ms: 1 Paar, im Stück nur zwei
Noten besser, fast ein Sprung), c (20 ms als bekannte Abweichung). Kippt zu b, wenn die 2. Variation im Hörtest noch Löcher hat; ganz,
wenn eine gemessene Laufzeit eines Ventils auftaucht.
✅ **KH7 a** (Patrik S297; vorgelegt als KB1): **Im Kühreihen bindet das Alphorn nach den Silben der Singstimme: Noten auf einer Silbe sind
gebunden, jede neue Silbe wird angestoßen.** Belegt ist die Silbenverteilung im Druck, nicht die Spielweise des Alphorns — Annahme. Verworfen:
b (jede Note gestoßen), c (alles gebunden bis zum Atem). Kippt, wenn eine Quelle zur Spielweise oder der Hörtest dagegen spricht.
✅ **RZ9 a** (Patrik S297): **Die Posaune mit stets laufendem Zug darf bis 5,1 % der Echtzeit brauchen (P6 a: 4,6 %), bekannte Abweichung mit
Wert** (*Legato* 4,9 %, *Slide* 5,0–5,1 % bei vier Wechseln je Sekunde; gehalten 3,4 %). Verworfen: b (den zweiten Filtersatz nur jeden zweiten
Takt rechnen — ändert den Klang bewegter Züge, nicht gemessen). Kippt, wenn ein Stück mit viel *Slide* beim Start spürbar warten lässt.
✅ **KD1 a** (Patrik S298; vorgelegt als DL1, das Kürzel ist seit S157 vergeben): **Patriks eigene Loops `full/kuehreihen_appenzeller_demo2` und
`…_breath_demo2` werden nur in der Gesamtlautstärke gesenkt, damit LV1 a hält: 0,5468 → 0,31 und 0,491 → 0,33; Noten, Kanäle und Mischung
bleiben.** Gemessen −1,30 und −1,34 dBFS (vorher +3,6 und +2,1; Grenze −1). Sie gehen seit TE2 a (S281) mit dem Programm mit.

✅ **BG1 a** (Patrik S285): **Bindung und Glissando am Blech werden ein eigener Teilschritt 34m-10h nach 34m-10g und vor
34m-11.** Befund: der Kern `lipReed` liest `ChainNote::slur` nicht, jede Note setzt mit Zungenstoß neu an; nur *pitch*
bewegt innerhalb einer Note den Zug der Posaune. Die Bindung über die Naturtöne braucht die Lippe aus 34m-10g (heute
120 … 260 Cent der Lippe ohne Ton am Wechsel). Verworfen: b (in 34m-10g mitnehmen — vermischt den Befund mit einer neuen
Funktion), c (nach Stufe 34 für alle Klassen mit dauernder Anregung — die Klasse 7 würde ohne Grundtechnik abgeschlossen,
`Slur` und `HandPath` sind schon allgemein). Kippt zu b, wenn 34m-10g die laufende Umstellung des Zieltons ohnehin baut.

✅ **GSB2 a / GSB3 a / GSB4 a** (Patrik S275, „Alle nach Empfehlung“): Trompete Arban *Fantaisie brillante* (Richault 1861;
am Scan klingend 55–79), Posaune Guilmant *Morceau symphonique* op. 88 (Durand 1902; Pedal-B♭1 = 34 und 41–72), Alphorn ein
rein naturtöniger Kuhreihen aus Wyss / Kuhn / Huber 1826, solo. ✅ **GSB4-1 a:** Nr. 9 „Kühreihen der Appenzeller“, einen
Halbton tiefer, jeder Takt beim Übertragen am Bild bestätigt
([Befund](../modellierung/lippe-rohr/2026-12-14_S275_kuehreihen_naturtoene.md)). Scans unter `…\cmake\quellen\ganze-stuecke\`.

✅ **LR11-2 a** (Patrik S274, „Alle nach Empfehlung“; löst LR11 a ab): **Das Mundstück des Alphorns bekommt den Kessel als
Napf (Schneiders Tiefe 23 mm und Weite 18 mm, Paraboloid, 3,5 cm³; Belegkraft: Form angenommen, Schneider S. 15 nennt sie);
die Verlängerung auf Fis sitzt in Kegel 1 (Länge 3,422 m ohne Mundstück), die übrigen Kegel und der Becher nach Marcinnò
Tab. 3 und Abb. 3b ungestreckt; der 2. Naturton wird ausgeliefert wie jeder andere, LR11 a entfällt.** Gerechnet mit RT3 d:
2. Naturton −18 / −20 / −21 Cent (heute −58,6, im mf und ff steht er nicht), Lautheit 3–16 21,2–21,4 LU (heute 24,0–24,3),
Schwelle am 21. 18,8 kPa (heute 8,8). Grund: in jeder Lesart von RT3 hält a mehr Zielgrößen als b; beide Bohrungen tragen
gleich viele unbelegte Annahmen; Schneider beschreibt die Folgen eines großen Mundstücks so, wie a sie zeigt. Verworfen:
b (LR11 a bleibt — 2. Naturton außerhalb aller vier Hörner Schneiders, Lautheit über 22 LU), c (Napf, Verlängerung an Kegel 4
und Becher — der 5. Naturton +11,8 Cent). Kipppunkte: ein vermessenes Profil eines Alphorn-Mundstücks, kelchförmig und unter
3 cm³ (dann b); eine gemessene Eingangsimpedanz eines Fis-Alphorns; der Hörtest findet die oberen Töne zu schwer.

Abgeleitet (ohne Entscheid, Patrik S246 vorgelegt): Umzug Bit für Bit zuerst (wie ZV1 a, GZ1 a); das Mundstück als Teil
der Bohrung; die Kopplung Lippe–Kessel im selben Takt; der Bezug des Pegels an einem klingenden Ton; die stummen Ränder
erst nach der Rechenfassung 2; die Stabilitätsanalyse als Bezug, der mit dem Zeitschritt nur die Übertragungsmatrix teilt.

**Nicht in 34m** (jede Zeile braucht eine Quelle, die fehlt, oder eine eigene Stufe): Tuba, Horn, Didgeridoo (Bohrung
bzw. Lippe), Halbventil, Stopfen des Horns, die Spur „Vokal“, das Alphorn als Kette von Wellenleitern (LR2 b).

## 6a. Skizze Creator und Editor (34a, gebilligt S174)

✅ **CK1 a** (Patrik S174, „Alle nach Empfehlung“): **die Skizze gilt** — ein Creator für alle Kerne, alles aus der
Parametertafel, kein Code je Klasse (IK2-13 a, IK2-4 a). Gezeichnet mit dem Zeichenwerkzeug, umschaltbar zwischen
Flügel, Vibraphon (Klasse 4), Snare (5), Akkordeon (10) und Gitarre (2); Werte und Gruppen aus den IC-Spielen
(`ToneBarPerformance`, `DrumPerformance`, `ReedPerformance`, `PluckPerformance`, `HammerString`/`Keyboard`) und `modell.md` §2.
✅ **CK2 a** (Patrik S174): **die Kurven bleiben im Creator** — der Kipppunkt von UF12 a (Fenster *Keyboard curves*)
greift nicht: die 22 Kurven des Flügels sind schmale Zeilen in ihren Gruppen, bearbeitet wird eine nach der anderen in
einem Editor; ein Vergleich zweier Kurven geht im Creator (zweite Kurve blass mitgezeichnet). Kippt, wenn Patrik beim
Stimmen regelmäßig mehrere Kurven nebeneinander braucht.

**Zeile *Tuning* eines Instruments des Kerns** (34k-8f-3, Skizze mit dem Zeichenwerkzeug gebilligt S240, ZG2 a): an der Stelle
der Auswahl *Tuning* ein gesperrtes Feld „From core: <Titel des Kerns>“; *Strings*, die Töne der leeren Saiten, *Scale*, ein
neues Feld *Frets* (die Grenze, nur angezeigt) und *Fretless* gesperrt, Tooltip „Set by the core …: tuning, scale and frets come
from its strings. Capo and String choice stay yours.“; *Capo* und *String choice* frei; *Tremolo arm* entfällt (der Kern hat keinen
Hebel). Die Zeile darunter (*Strum*) und *Play as* wie bei jedem Saiteninstrument.

**Creator, Kern-Schicht** (Kopf, Schichten links, Anspielen wie heute):

1. **Signalweg:** *Core* (Name des Instruments) statt *Source*, kein *Envelope* (der Kern rechnet den ganzen Ton);
   *Body* nur, wo der Körper außerhalb des Kerns liegt (Flügel: LumiViz-Boden, Wahl aus den mitgelieferten oder „ohne“,
   UF13 a; Klasse 2: `bodyImpulseResponse`, IK2-10 a); danach *+ Add* und *Level* wie bei jeder Schicht.
2. **Marke *Unmeasured*** neben *Type*, solange der Kern das Kennzeichen „ungemessen“ trägt (Z2 a, IK2-9).
3. **Kasten *Core* gewählt:** Kopf „Core · <Instrument>“ mit Name des Kerns und Tastenumfang; darunter die **Gruppen
   der Tafel**, einklappbar, in der Reihenfolge der Tafel. Darstellung je Art: Zahl → Regler mit Einheit, Wahl → Liste,
   Schalter (Ausstattung) → Haken, Liste von Objekten (Chöre, Felle, Stegmoden) → Zeile mit Kurzform und *Edit...*
   (kleiner Dialog), **Kurve je Note → Zeile mit kleiner Form und Marke der Belegkraft**.
4. **Belegkraft** in vier Marken nach IC `Curve.hpp`: *Measured* (Gemessen), *Source* (Quelle), *Computed* (Rechnung),
   *Open* (Offen); die Herkunft als Text unter dem Kurveneditor.
5. **Kurveneditor** rechts (eine Kurve, die gewählte): über den Tastenumfang des Kerns, Stützpunkte ziehen,
   Doppelklick fügt einen hinzu, Rechtsklick auf eine Taste gibt ihr einen eigenen Wert (HA1 a, als Marke sichtbar),
   *Reset curve*. Ein Kern ohne Kurven (Klasse 5) zeigt dort „one sound for the whole instrument“.
6. **Gestimmte Werte** (IK2-11 a): passen sie nicht mehr zu geänderten Werten, steht über den Gruppen ein Hinweis mit
   dem Namen der Größe und *Retune*; nach dem Stimmen „Tuned values fit“.
7. **Anspielen:** Tastatur „Click a key to hear it“ und darunter die Stufe *Play at* pp −40 … ff 0 dB (Anschlagstufe
   `:a<stufe>`).

**Instrument-Editor:** unter den Noten die **Spuren, die der Kern in seiner Auskunft nennt** (IK2-3 a) — Kurven
(Expression, Pitch, Motor, Balg, Bend, Vibrato), Stufen (Sustain, Sostenuto, Una corda, Dämpferpedal, Wirbel) und
Marken je Note (Schlag der Trommel, gestrichen, *Let ring*); beim Flügel nach der Wahl der Pedale (UF12 a, SF6 a).
Bedienung auffindbar (Zeiger, Griffe, Hinweise; Bilder aus den Tests).

**Nicht spielbare Tasten** (34m-9, Skizze mit dem Zeichenwerkzeug gebilligt S273, LR4 a, NT1 a): gilt für jedes Instrument,
dessen Kern seine spielbaren Tasten nennt; Tasten außerhalb des Umfangs gleich.

- **Creator, Kopf der Kern-Schicht:** „Core <Kern> · natural tones 2–21 on keys F♯2 (42) to B5 (83) · 20 playable keys“ (am
  Alphorn; ohne Naturtöne „keys … to … · N playable keys“). In der Gruppe *Keys* unter *Lowest key* und *Highest key* eine
  Zeile *Playable keys* mit Text (Alphorn: „natural tones only — the other keys stay silent“, mit Info-Zeichen).
- **Creator, Tastatur „Click a key to hear it“:** spielbare Tasten wie heute, am Alphorn mit der Nummer des Naturtons auf
  der Taste; stumme Tasten schraffiert, ein Klick gibt keinen Ton, Tooltip „Not a natural tone of this alphorn“ (allgemein
  „The core does not play this key“).
- **Instrument-Editor:** in der Tastenspalte stumme Tasten grau, spielbare mit der Nummer des Naturtons in Klammern
  („F♯4 (8)“); die Zeilen stummer Tasten im Raster schraffiert. Eine Note dort bleibt erlaubt (Einfügen, Verschieben,
  Transponieren), sie ist **rot umrandet mit „!“** wie die nicht greifbare Note der Harfe (GS15 a), Tooltip „The alphorn
  plays only its natural tones — this note stays silent. Nearest: F♯4 (8) or G♯4 (9)“ (die beiden nächsten spielbaren
  Tasten). Kein stilles Verschieben auf die nächste spielbare Taste (LR4 b verworfen).
- Von mir gesetzt: Wortlaut der Texte, Schraffur als Zeichen für „stumm“, Nummer des Naturtons nur, wo der Kern Naturtöne
  nennt.

**Was die Parametertafel dafür trägt** (für 34c, IK2-4 a ergänzt): je Wert **Gruppe** (Name), **Reihenfolge**
(Gruppe und Wert), **Darstellung** (Regler, Liste, Haken, Kurve, Liste mit Dialog), dazu Einheit, Grenzen, Vorgabe,
Skala der Kurve (lin/log) und Belegkraft/Herkunft; je Kern Tastenumfang, Kennzeichen und die Liste der gestimmten Werte
mit ihren Abhängigkeiten. Die Gruppen folgen den Abschnitten in den IC-Köpfen (etwa `ToneBar.hpp` *Partner*, *Schlaegel*,
*Daempfer*, *Motor*, *Abnahme*, *Bogen*).

## 6b. Stufen 36 bis 40: die fünf Klassen ohne Stufe

Grundlage: der Befund am Ton der fünf Vorlagen
([2026-12-26_S311_befund_fuenf_vorlagen.md](../modellierung/anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md)).

✅ **FK5-1 a** (Patrik S311, „Alle nach Empfehlung“): **Reihenfolge 3 Bogen → 8 Rohrblatt → 9 Luftstrahl → 11 Tonrad → 6 Becken, als
Stufen 36 bis 40.** Die Rechercheaufträge für Klasse 6 (Formen, Dämpfung) gehen schon während Stufe 36 an die Werkbank.
Grund: der Bogen ist unter den gespielten Klassen am weitesten, und nur für ihn liegen Aufnahmen im Archiv; die Klarinette ist
für die Rohre der sicherere Prüfstein als die Blockflöte; die Becken brauchen eine neue Herleitung und Formen, die fehlen.
Verworfen: b (Tonrad zuerst — sein Rechenweg für ganze Clips nützt keiner anderen der vier), c (Rohre zuerst — die meisten ihrer
Instrumente spielen noch nicht). Kippt auf b, wenn Patrik die Orgel zuerst hören will; auf c, wenn sich die Reibung nicht an den
Aufnahmen setzen lässt.

✅ **FK5-2 a** (Patrik S311): **Jede Stufe umfasst alle Instrumente ihrer Klasse.** Sie beginnt mit dem Abholen und Gegenlesen
ihrer zwei Werkbank-Berichte und den Aufträgen für fehlende Maße, dann folgt der Teilplan bis zu Hörliste und Doku. Die
IC-Entscheide der Klasse gelten weiter, Abweichungen werden vorgelegt. Bleiben Maße unauffindbar, wird das Zurückstellen je
Instrument einzeln vorgelegt. Verworfen: b (nur die Instrumente, die heute spielen). Kippt auf b, wenn die Werkbank für Oboe,
Fagott, Querflöte und Altflöte nichts findet.

| Stufe | Klasse | Stand |
|---|---|---|
| 36 | 3 Bogen und Saite | erledigt 2026-12-30 (S323) |
| 37 | 8 Rohrblatt | erledigt 2026-12-31 (S326, [Bericht der Klasse](../modellierung/rohrblatt-rohr/README.md)) |
| 38 | 9 Luftstrahl | in Arbeit seit 2026-12-31 (S327): [Quellen gegengelesen, Lücken benannt](../modellierung/luftstrahl-rohr/2026-12-31_S327_quellen_und_luecken.md); danach als ganzes Stück Mozart, Sinfonie Nr. 40 g-Moll KV 550 (braucht Flöte, Oboen, Fagotte, Hörner; zurückgestellt bis zu den Bläsern, Patrik S322; zuerst das Horn, FL7 a) |
| 39 | 11 Tonrad | offen |
| 40 | 6 Becken und Gong | offen; danach als ganzes Stück Bizet, *Carmen*, Vorspiel mit dem Marsch „Les Toréadors“ (Wunsch Patrik S323; braucht dazu die Holzbläser aus 37 und 38, Hörner und Triangel) |

✅ **FL1 a** (Patrik S327, 2026-12-31), Lücken der Klasse 9: zuerst fünf freie Quellen laden und lesen, dann die Werkbank nur für den Rest. Gelesen: Bastien 2025 druckt keine Maße, Ernoult & Fabre 2017 schließt das Fenster, Dickens 2007 die Querflöte.

✅ **FL2 a** (Patrik S327, 2026-12-31), Rechte: Die veröffentlichten Maße der Pearl PF-661 (Wolfe & Smith 2003, Dickens 2007) stehen mit Quelle im Repo; die gemessenen Impedanzen der UNSW bleiben lokal und werden nicht ausgeliefert.

✅ **FL3 a** (Patrik S327, 2026-12-31): die Aufträge ls21 (Bohrung und Löcher von Blockflöte und Altflöte) und ls22 (Strahl, Blasdruck, Geräusch) laufen beide. Ergebnis: Altblockflöte vollständig vermessen, Altflöte nur als Entwurf, Ersatz für den Tiefpass des Strahls belegt.

✅ **FL4 a** (Patrik S327, 2027-01-01), Rechte: Die Maße der Altblockflöte CL 417 (Pörschmann, Musikmuseet Kopenhagen) stehen mit Quelle im Repo, Zeichnung und Seitenbilder bleiben lokal. **Abgelöst durch FL4-1 a** (Patrik S327, 2027-01-01): Das Museum ist gefragt (Mail vom 2027-01-01). Bis zur Antwort bleiben Maßtabelle, Stimmtabelle und Bericht ls21 lokal unter `…\cmake\samples\Klasse 9 - Luftstrahl-Rohr\Musikmuseet_CL417_Altblockfloete\`; gerechnet wird damit. Fortgeführt mit FL32 a (S331): ohne Antwort bleibt es lokal, neu vorlegen in 38-9.

✅ **FL5 a** (Patrik S327, 2027-01-01): Die Altflöte entsteht aus der Pearl PF-661, alle Maße mal 4/3; Boehms Lochorte sind der Beleg, Kopfstück und Mundloch als Annahme gekennzeichnet. Verworfen: b (zurückstellen), c (Boehms Zahlen, Lücken aus der Querflöte). Kippt auf b, wenn die Altflöte am Prüfstand nicht über ihren Umfang spielt oder deutlich neben den Aufnahmen von Iowa liegt.

**Teilplan 38** (gebilligt mit FL6 a, Patrik S327; Nummern fest). Gefunden — [Quellen und Lücken](../modellierung/luftstrahl-rohr/2026-12-31_S327_quellen_und_luecken.md), [Befund am Ton](../modellierung/anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md), [Bestandsaufnahme](../modellierung/luftstrahl-rohr/2026-12-14_S274_bestandsaufnahme.md):

- **Vorlage:** kein Mund, keine Löcher, ein Strahl mit Tiefpass ohne Quelle. Die Blockflöte trifft 34 von 75 Tönen, die Shakuhachi 7 von 75, Quer- und Altflöte spielen nicht. Nur die Labialpfeife trägt.
- **Belegt:** Bohrung und Löcher von Querflöte, Altblockflöte, Shakuhachi und einer Volksflöte; das Fenster; Blasdruck je Note für Block- und Querflöte.
- **Ersatz statt Quelle:** Anblaskante und Druck der Shakuhachi, Kernspalt und Wind der Labialpfeife, Kopfstück der Altflöte.
- **Offen:** ob der belegte Strahl die falschen Moden bei 2,4 bis 4,3 kHz ohne Tiefpass vermeidet; ob der Strahl den Versatz der Blockflöte wirklich trägt (38-2: nach der Abschätzung ja).
- **Bestand:** Bohrung mit Löchern und Griffen (`common/Tube`, `woodwind/Bores`), Filter je Griff (`woodwind/Pipe`), Spielweisen, Triller und Atmung in der App, Messkette und Stimmer der Klasse 8. `Pipe` nimmt einen Fluss und gibt einen Druck; der Strahl braucht es umgekehrt.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 38-1 | **erledigt 2027-01-01 (S327, FL8 a, FL10 a bis FL13 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_zielgroessen.md)):** Zielgrößen aus Aufnahmen mit der Messkette aus 37-1: Querflöte (TinySOL und Tabelle der TU Berlin liegen im Archiv, dazu Iowa), Altflöte (Iowa), Blockflöte und Orgel (VCSL), Shakuhachi (freie Aufnahmen erst suchen); Lautheit, Teiltöne, Einschwingen, Schwankung, Geräusch, Vibrato. Downloads mit Größe vorher zur Freigabe | Messbericht je Instrument, **Haltepunkt** Schwellen der Klasse |
| 38-2 | **erledigt 2027-01-01 (S327, FL14 a, FL15 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_mund_griffe.md)):** Der Mund als zweites offenes Ende: Fenster nach Ernoult & Fabre, Mundloch mit Lippe, Endkorrektur der Shakuhachi je Griff. Griffe aller Flöten, Abstrahlung aus Mund, offenen Löchern und Ende. Altblockflöte auf a′ = 440 Hz, Altflöte gestreckt, Mensur der Labialpfeife | Resonanzen je Griff gegen Volksflöte, Querflöte (UNSW, lokal), CL 417 und Shakuhachi; Ursache des Versatzes der Blockflöte belegt oder als Abweichung mit Wert; **Haltepunkt** Bohrungen |
| 38-3 | **erledigt 2027-01-01 (S327, FL16 a, FL17 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_pruefstand_strahl.md)).** Prüfstand im Zeitbereich an der Volksflöte, als Probe: zuerst eine veröffentlichte Rechnung nachstellen, dann der Strahl nach der Auslenkung (Fletcher & Thwaites, Price) gegen den Tiefpass der Vorlage; Registerwechsel über den Druck; Bauart des Rohrs mit Rechenzeit | die Nachstellung trifft; die Volksflöte spielt ihre Griffe im gemessenen Register; **Haltepunkt** Strahl und Bauart |
| 38-4 | **erledigt 2027-01-01 (S328 bis S330): Querflöte am gemessenen Druck ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S328_strahl_querfloete.md), FL18 a), Weg der Stärke gerechnet ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S328_weg_der_staerke.md), FL19 a), Ursache der Klangfarbe ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S329_ursache_klangfarbe.md), FL21 a bis FL23 a), Ziele an den Aufnahmen der TU Berlin ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S330_ziele_tu_berlin.md), FL24 a).** Weg der Stärke an Alt-, Quer- und Blockflöte, als Probe: Blasdruck je Note aus den Messungen, an den Querflöten dazu Breite und Länge des Strahls; Tonhöhe über die Stärke, Ansatz | jede Taste spielt bei fünf Stärken ihr Register und hält die Schwellen aus 38-1; **Haltepunkt** Weg der Stärke |
| 38-5 | **erledigt 2027-01-01 (S330, FL25 a, FL26 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S330_pfeife_shakuhachi.md)).** Shakuhachi und Labialpfeife, als Probe: Ersatzwerte setzen und kennzeichnen. Die Pfeife hat festen Wind, ihre Stärke ist der Schweller | wie 38-4; an der Pfeife jede Taste im Register; **Haltepunkt**, falls ein Instrument zurückgestellt werden soll |
| 38-6 | **erledigt 2027-01-01 (S331, FL27 a bis FL29 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S331_geraeusch_ansatz_schwankung.md)).** Anblasgeräusch, Mundtöne beim Einschwingen, Schwankung, an den Aufnahmen gestellt | Rauschanteil und Streuung je Stärke wie in 38-1 |
| 38-7 | **erledigt 2027-01-01 (S331, FL30 a bis FL33 a, [Teilplan](../modellierung/luftstrahl-rohr/2027-01-01_S331_teilplan_kern.md), [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S331_kern_jetpipe.md)):** Kern `jetPipe` unter `InstrumentModels/woodwind/`: Tafel mit Quellen, laufende Anregung (*expression*, *breath*, *lip*, *pitch*, *vibrato*), Stimmer, Wächter „jede Taste spielt ihr Register“, Abdrücke | Zielgrößen am Kern; 44,1 / 48 / 96 kHz; Rechenzeit höchstens 4,6 % der Echtzeit; eng unter beiden Compilern |
| 38-8 | **erledigt 2027-01-01 (S331, FL34 a bis FL38 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S331_spielweisen_probe.md)):** App und Spielweisen: Legato, *Soft tongue*, *Slide*, Staccato, Triller, *Fall*, *Doit*, Vibrato mit dem Atem, Flatterzunge, Kopfbewegung der Shakuhachi (*meri* / *kari*), Schweller und Tremulant der Orgel, Atmung; Flageolett nicht (FL36 a) | Skizze gebilligt; je Spielweise ein Fall durch den Editor |
| 38-9 | **erledigt 2027-01-02 (S331, FL39 a bis FL42 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S331_instrumente_hoerliste.md)):** vier `.lvinst` (`flute`, `alto_flute`, `shakuhachi`, `pipe_organ`), Pegel, Katalog, MIDI-Tabelle, Quellen, Loops der Nuancen, `flutes_demo`, Hörliste `luftstrahl_38`, Handbuch | Leser der Instrumentdateien und Loops grün, Hörliste geprüft |
| 38-9a | **erledigt 2027-01-02 (S331, FL45 a, [Bericht](../modellierung/luftstrahl-rohr/2027-01-02_S331_tonbeginn.md)).** Der Ton spricht vom Anfang der Note an: Stoß der Zunge in der Tonhöhe, Druckanstieg 40 ms | Töne von 120 ms im Median höchstens 4 dB unter dem gehaltenen, jede Taste im Register, keine neue Abweichung |
| 38-10 | **erledigt 2027-01-02 (S331, FL44 a, [Bericht](../modellierung/luftstrahl-rohr/recherche/2027-01-02_S331_ganzes_stueck_floete.md)).** Mozart, Flötenquartett D-Dur KV 285, drei Loops mit Violine, Viola und Cello. KV 550 folgt nach der Stufe und nach dem Horn (FL7 a) | alle Sätze; Spitze LV1 a, Loop-Werte, Klangfassung |
| 38-11 | Abschluss: Bericht der Klasse, Modul-Doku, Sichttest, Journal, Quellpakete; Vorlage `09_luftstrahl_rohr` archiviert | Lauf nach GS19-2 a |

Wie bei RO4 a zieht die Vorlage nicht um; sie bleibt bis 38-11 als Vergleich. Prüfung je Teilschritt nach MT1 a. Modell: Opus; 38-3 ist Fable-Kandidat (Herleitung aus mehreren Quellen, Bauart offen), nur mit Patriks Freigabe für den einzelnen Fall.

✅ **FL6 a** (Patrik S327, 2027-01-01): Der Teilplan 38 gilt, alle fünf Instrumente gehen gemeinsam durch die Schritte, die Vorlage zieht nicht um. Verworfen: b (zuerst die Querflöte allein bis zur Hörliste). Kippt auf b, wenn das Fenster in 38-3 nicht spielt, das Mundloch aber schon.

✅ **FL7 a** (Patrik S327, 2027-01-01): Das Horn wird nach Stufe 38 mit dem Kern des Blechs gebaut, danach folgt KV 550. Verworfen: b (Posaune oder Alphorn spielen die Hornstimmen), c (warten, bis ein Horn ohnehin gebaut wird). Kippt auf c, wenn sich keine Bohrung findet. Stand der Suche ([Bericht lr21](../modellierung/lippe-rohr/recherche/2027-01-01_S327_horn_bohrung_lippe_werkbank_lr21.md)): **Der Kipppunkt greift nicht**, eine Bohrung ist da. Das F-Horn eines Doppelhorns (Schmid 777) steht mit Mundstück und 14 gemessenen Spitzen in Wachter 2008; es lag schon im [zweiten Bericht aus S202](../modellierung/lippe-rohr/recherche/2026-11-16_S202_waldhorn_tuba_grundlagen_werkbank.md). Mit 0,099 m kürzerem Hauptrohr (Ersatz für den Stimmzug) liegt die Rechnung im Mittel auf der Messung, Streuung 14,7 Cent. Ohne Quelle: Ventilzüge, B-Seite, Hörner in B alto und G, Lippe und Blasdruck je Stärke. Zusätzlich offen: der Anhang von Norman 2013, der eine Anmeldung verlangt.

✅ **FL8 a** (Patrik S327, 2027-01-01): Iowa Querflöte und Altflöte, VCSL Altblockflöte und zwei Orgeln, UNSW Shakuhachi geladen, 125 Dateien, 254 MB. Die Klänge der UNSW nennen keine Lizenz: nur lokal messen, auch die Messwerte bleiben lokal.

✅ **FL9 a** (Patrik S327, 2027-01-01): Der Werkbank-Auftrag zum Horn startet erst, wenn Normans Datenanhang vorliegt, dann angepasst. Kippt auf sofort starten, wenn der Anhang gesperrt bleibt. **Überholt:** Der Auftrag ist am 2027-01-01 ohne den Anhang gelaufen und fertig; Normans Daten wären eine zweite Quelle für die Naturhörner.

✅ **FL10 a bis FL13 a** (Patrik S327, 2027-01-01), Schwellen der Klasse, mit Zahlen und Kipppunkten in §9 des Berichts: **FL10** Lautheit um die Ausgleichsgerade 15 / 12 / 3 LU (mf, ff), 18 / 14 / 3 (pp); Neigung Quer- und Altflöte 5 bis 8 LU je Oktave, Blockflöte 7 bis 13, Labialpfeife −3 bis +3; im Wächter LP3 a eigene Grenze 30 LU für die drei Flöten. **FL11** Dynamik Quer- und Altflöte 10 bis 16 LU, Ziel 12. **FL12** Klangfarbe Querflöte 3 dB / 5 dB / 1,22, Altflöte und Blockflöte 6 / 10 / 1,5. **FL13** 85 % der Töne in 150 ms (mf, ff), ohne Vibrato. Nur berichtet: Dynamik der Blockflöte, Klangfarbe der Orgel, an der Shakuhachi Neigung, Dynamik und Klangfarbe. Verworfen: je Frage b und c.

✅ **FL14 a, FL15 a** (Patrik S327, 2027-01-01), Bohrungen der Klasse, mit Zahlen und Kipppunkten in §9 des Berichts zu 38-2: **FL14** eine Luftmasse von 46 mm am Mund der Shakuhachi für alle Griffe statt der Endkorrektur je Griff. **FL15** Labialpfeife nach Töpfers Normalmensur, vier Halbtöne enger, Mund 0,24 des Umfangs, Aufschnitt 0,32 der Mundbreite. Verworfen: FL14 b; FL15 b und c.

✅ **FL16 a, FL17 a** (Patrik S328, 2027-01-01), Strahl und Bauart, mit Zahlen und Kipppunkten in §8 des Berichts zu 38-3: **FL16** Der Strahl folgt der Auslenkung der Luft, Welle 0,35 U, Breite 2 · 2h/5, Quelle · 0,145. **FL17** Reflexion des ganzen Rohrs als FIR, Masse des Mundes als eigener Zustand, Strahl als FIR, 96 kHz. Verworfen: FL16 b bis d; FL17 b und c. **Der Kipppunkt von FL16 a greift an der Breite** ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S328_strahl_querfloete.md)): Mit dem festen Faktor 2 sitzen an der Querflöte 38 von 84 Punkten, mit einer Breite, die mit dem Weg wächst, 59. Die Geschwindigkeit hält. Geändert durch FL18 a.

✅ **FL18 a** (Patrik S328, 2027-01-01), ändert FL16 a: Die halbe Breite des Strahls an der Kante wächst mit dem Weg, b = 2h/5 + 0,08 · W, ein Wert für alle Flöten; Welle 0,35 U und Quelle · 0,145 bleiben. Verworfen: b (0,11, turbulent gemessen), c (fester Faktor je Instrument). Kippt auf b, wenn Shakuhachi und Labialpfeife in 38-5 mit 0,08 ihr Register verfehlen und mit 0,11 halten.

✅ **FL19 a, FL20 a** (Patrik S328, 2027-01-01), Zahlen und Kipppunkte in §7 des [Berichts](../modellierung/luftstrahl-rohr/2027-01-01_S328_weg_der_staerke.md): **FL19** Die Öffnung der Lippen trägt die Stärke; Druck, Länge und Zielen haben je Taste einen festen Wert. An der Blockflöte trägt sie der Druck, im gerechneten Fenster. Verworfen: b (Druck, Öffnung, bewegliches Zielen), c (Druck und Öffnung). Kippt auf b, wenn das Zielen die Ursache aus FL20 ist oder H2 am Kern nur so hält. **FL20** Vor 38-5 ein eigener Teilschritt: die Ursache der zu starken ungeraden Teiltöne im pp herleiten und an der Querflöte prüfen, danach der Weg der Stärke noch einmal. Mit Fable (von Patrik für diesen Schritt freigegeben). Kippt auf b (weiter mit 38-5), wenn Sättigung, gekrümmte Kante und Ort der Mikrofone nichts ergeben.

✅ **FL21 a, FL22 a, FL23 a** (Patrik S329, 2027-01-01), Zahlen und Kipppunkte in §8 des [Berichts](../modellierung/luftstrahl-rohr/2027-01-01_S329_ursache_klangfarbe.md): **FL21**, ändert FL16 a: Der Faktor 0,145 steht auf der Auslenkung des Strahls vor der Sättigung, die Quelle trägt den ganzen Strahl (in den Proben `drive=1 inside=0.145`); der Pegel der modernen Querflöte der TU Berlin ist Zielgröße der Klasse 9. Verworfen: b (Faktor auf der Quelle, 20 dB zu leise). Kippt, wenn die Blockflöte damit ihr Druckfenster verliert. **FL22** Vor 38-5 die Aufnahmen der modernen Querflöte der TU Berlin (32 Mikrofone, nur lokal) messen und die Ziele der Klangfarbe im Mittel über die Richtungen neu setzen; H3 liegt bis dahin im zweiten Register 6 bis 9 dB zu hoch. Verworfen: b (weiter mit 38-5), c (ohne neue Daten weitersuchen). Kippt auf b, wenn die TU-Flöte an H3 dasselbe zeigt wie Iowa und TinySOL. **FL23**, ändert FL19 a: Druck, Öffnung und Zielen laufen mit der Stärke. Verworfen: b (Öffnung allein), c (Zielen fest). Kippt, wenn die Tonhöhe über die Stärke bei fester Lippe damit deutlich läuft. **Der Kipppunkt von FL22 a greift** (S330, [Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S330_ziele_tu_berlin.md)): Im ff des zweiten Registers liegt H3 der TU-Flöte 1,6 dB neben Iowa und TinySOL, das Modell 7 dB darüber. Weiter mit 38-5, H3 als bekannte Abweichung bis zum Kern.

✅ **FL24 a** (Patrik S330, 2027-01-01), ändert die Ziele zu FL12 a, Zahlen in §6 des [Berichts](../modellierung/luftstrahl-rohr/2027-01-01_S330_ziele_tu_berlin.md): Die Klangfarbe der Querflöte wird im mf und ff gegen die TU-Flöte an ihrem Pegel geprüft, im pp gegen die Mitte von Iowa und TinySOL; die Grenzen bleiben. Verworfen: b (Mitte der drei nach dem Namen), c (alte Ziele). Kippt auf b, wenn eine zweite Aufnahme mit vielen Mikrofonen im ff mehr als 3 dB neben der TU-Flöte liegt.

✅ **FL25 a, FL26 a** (Patrik S330, 2027-01-01), Ersatzwerte der Instrumente aus 38-5, Zahlen in §6 des [Berichts](../modellierung/luftstrahl-rohr/2027-01-01_S330_pfeife_shakuhachi.md): **FL25**, ergänzt FL15 a: Kernspalt der Labialpfeife 0,7 mm an C4, je Oktave tiefer mal 2^0,5; Fußdruck 180 Pa an C4, je Oktave höher mal 2^0,55; der Ansatz unter D♯3 ist eine bekannte Abweichung von FL13. Verworfen: b (überall 0,4 mm), c (zurückstellen). Kippt, sobald eine gemessene Reihe vorliegt oder der Bass in der Hörprobe zu träge wirkt. **FL26**, ergänzt FL14 a: offene Mundfläche der Shakuhachi 50 mm²; jedes halbe Loch bekommt je Taste eine eigene Öffnung, gestimmt bei 46 mm Luftmasse, den Rest stellt die Luftmasse. Verworfen: b (die Luftmasse stellt alles), c (78 mm²). Kippt auf b, wenn eine Grifftabelle D♯ und E mit gleicher Deckung nennt; die Fläche, sobald sie gemessen vorliegt. Gebaut wird beides in 38-7.

✅ **FL27 a, FL28 a, FL29 a** (Patrik S331, 2027-01-01), Zahlen und Kipppunkte in §7 des [Berichts](../modellierung/luftstrahl-rohr/2027-01-01_S331_geraeusch_ansatz_schwankung.md): **FL27** Anblasgeräusch als Kraft am Labium, κ · Strahlfläche / Mundfläche · ½ρU², Bandmitte 0,16 · U/W (Pfeife 0,1); κ je Instrument 0,029 / 0,053 / 0,042 / 0,065 / 0,15 (Quer-, Alt-, Blockflöte, Labialpfeife, Shakuhachi). Verworfen: b (ein κ für alle). **FL28** Blockflöte: Druck ±8 % und ein eigener Pegelgang von 0,85 dB. Verworfen: b (nur Druck), c (Druck ±30 %). **FL29** Druckanstieg 100 ms, höchstens 70 Perioden, an Quer-, Altflöte und Shakuhachi; 40 ms an Blockflöte und Pfeife. Verworfen: b (40 ms überall), c (10 ms).

✅ **FL30 a bis FL33 a** (Patrik S331, 2027-01-01), Wortlaut und Kipppunkte in §1 des [Teilplans](../modellierung/luftstrahl-rohr/2027-01-01_S331_teilplan_kern.md): **FL30** Der Kern heißt `jetPipe`. Verworfen: `airJet`, `flute`. **FL31** Schnittfolge 38-7a bis 38-7f, alle Instrumente gemeinsam. Verworfen: die Querflöte allein. **FL32** Die Maße der Blockflöte bleiben lokal, bis das Museum zustimmt; sie läuft als lokaler Prüffall mit und wird vor 38-9 neu vorgelegt. Verworfen: b (Maße jetzt ins Repo), c (Blockflöte ruht). **FL33** Der Kern rechnet mit 96 kHz. Verworfen: b (48 kHz). Die Kipppunkte von FL33 a greifen nicht: höchstens 3,5 % der Echtzeit, das pp der Querflöte hält.

✅ **FL34 a bis FL38 a** (Patrik S331, 2027-01-01), mit der Skizze zu 38-8 gebilligt; Zahlen im [Bericht der Spielweisen](../modellierung/luftstrahl-rohr/2027-01-01_S331_spielweisen_probe.md):

- **FL34 a** Die Flöten bekommen das Menü der Rohrblätter ohne *Slap*, *Subtone* und *Growl*: *Bind to the previous note*, *Staccato*, *Flutter tongue*, *Trill*, *Fall*, *Doit*; dazu die Spuren *Expression*, *Pitch*, *Vibrato*, *breath*, *lip*, Atemzeichen und *Lungs*. Steht eine der drei Artikulationen schon in der Datei, bleibt sie dort und wirkt nicht. Verworfen: das ganze Menü mit rotem „!“. Kippt, wenn Zungenklicks oder Singen ins Instrument gewünscht werden.
- **FL35 a** Das Vibrato bleibt in Cent, die Stärke schwingt im selben Verhältnis mit: ±0,2 bei ±17 Cent. Verworfen: nur der Druck ±10 %; nur die Tonhöhe. Kippt, wenn die schwingende Stärke Töne aus dem Register wirft (gemessen: keiner).
- **FL36 a** Kein Flageolett im Menü: Am Modell klingt es wie der gewöhnliche Griff, das ist eine Grenze des Modells. Verworfen: *Harmonic* 2 bis 4. Kippt, wenn Aufnahmen einen Unterschied der Klangfarbe zeigen.
- **FL37 a** Die Shakuhachi bekommt statt *lip* die Linie *head* in Halbtönen, −2 (*meri*) bis +½ (*kari*). Der Mund trägt, was er sicher hält, den Rest die Tonhöhe des Rohrs; leiser und dunkler wird es nach der Probe. Verworfen: nur der Mund; nur die Tonhöhe. Kippt, wenn eine Aufnahme von *meri* einen anderen Verlauf zeigt.
- **FL38 a** Die Orgel bekommt zwei eigene Spuren für alle Pfeifen des Kanals: *swell* (zu bis offen, Pegel und Höhen) und *tremulant* (aus, an; ein Takt für alle Pfeifen). Rate und Tiefe stehen im Creator. Kein *Expression*, *Pitch*, *Vibrato*, *breath*, *lip*; im Menü steht *Each pipe speaks for itself*. Die Werte sind Annahmen. Verworfen: *Expression* und *Vibrato* wirken als Schweller und Tremulant. Kippt, wenn dieselben Spuren einen Wechsel des Instruments überleben sollen.

✅ **FL39 a bis FL42 a** (Patrik S331, 2027-01-01), Namen und Umfang von 38-9:

- **FL39 a** Die gerechneten Instrumente heißen `flute` „Flute“, `alto_flute` „Alto flute“, `shakuhachi` „Shakuhachi“. Verworfen: `…_modelled`. Kippt, wenn unter „Flute“ der alte Klang bleiben soll.
- **FL40 a** Die früheren Klänge heißen `synth_flute` „Synth Flute“, `sampled_alto_flute` „Sampled Alto Flute“, `sampled_shakuhachi` „Sampled Shakuhachi“ und klingen wie vorher. Verworfen: alle drei `synth_…`. Kippt, wenn Aufnahme und gerechneter Klang nicht unterscheidbar sein müssen.
- **FL41 a** Die Orgel heißt `pipe_organ` „Pipe organ“, `organ` bleibt. *Church Organ* wird beim Import `pipe_organ`, solange alle Noten auf die Tasten 36 bis 96 passen, sonst `organ`. Verworfen: `organ` / `synth_organ`. Kippt, wenn später eine elektrische Orgel gerechnet wird.
- **FL42 a** 38-9 liefert vier Instrumente; die Blockflöte folgt als `recorder` „Recorder“, wenn das Museum zustimmt, bis dahin spielt *Recorder* mit `synth_flute`. Verworfen: b (Zusage liegt vor), c (lokal unter `asset/loop/local/`). Kippt zu b mit einer Zusage, zu c, wenn sie vorher gebraucht wird.

✅ **FL44 a** (Patrik S331, 2027-01-02), [Kandidaten](../modellierung/luftstrahl-rohr/recherche/2027-01-02_S331_ganzes_stueck_floete.md): 38-10 ist Mozarts Quartett D-Dur KV 285 mit allen drei Sätzen, nach Breitkopf & Härtel 1882. Vor der Übertragung werden am Druck der Tonumfang geprüft und die kurzen gestoßenen Töne gezählt. Verworfen: b (Debussy, Sonate für Flöte, Viola und Harfe), c (Bach, BWV 1030), d (Fauré, op. 79). Kippt zu b, wenn die Flöte zu viele kurze gestoßene Töne hat und FL43 offen bleiben soll; zu c, wenn FL43 ohnehin zuerst kommt.

✅ **FL45 a** (Patrik S331, 2027-01-02), entscheidet auch FL43 a: Erst wird die Ursache behoben, aus der kurze gestoßene Flötentöne kaum klingen (38-9a), danach KV 285 übertragen. Im ersten Satz sind nach erster Zählung 384 von 665 gestoßenen Tönen kürzer als 120 ms. Gebaut ist ein Stoß der Zunge in der Tonhöhe (0,5 halbe Strahlbreiten, abgeklungen nach 25 Perioden) mit 40 ms Druckanstieg an allen vier Instrumenten; das ändert FL29 a. Verworfen: b (Mozart zuerst). Kippt, wenn der Ansatz beim Hören zu rein oder zu hart klingt.

**Teilplan 37** (gebilligt mit RO4 a, Patrik S325; Nummern fest). Gefunden — [Quellen und Lücken](../modellierung/rohrblatt-rohr/2026-12-30_S324_quellen_und_luecken.md),
[Befund am Ton](../modellierung/anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md), [Bestandsaufnahme](../modellierung/rohrblatt-rohr/2026-12-14_S274_bestandsaufnahme.md):

- **Vorlage:** kennt keine Tonlöcher und keine Griffe, das Blatt mischt zwei Quellen, die Lippe fehlt. Dynamik 2,2 bis 3,2 LU, Vibrato und Pitch ohne
  Wirkung, die Saxophone kippen in der Tiefe; Oboe und Fagott spielen nicht.
- **Belegt:** Bohrung und Löcher von Klarinette (Debut 2005), Oboe (Nederveen & de Bruijn 1967) und Fagott (Rachor); Blatt mit Lippe am Tenor
  (Muñoz Arancón 2017) und Rohrblatt am Fagott (Grothe 2014); Blasdruck außer am Sopran.
- **Offen:** Verlauf von Lippe und Blattresonanz über die Lage, Schwingung des Oboenrohrblatts.
- **Prüfgröße:** die kleinste lineare Schwelle sagt im oberen Register nicht, welche Mode klingt (an echten Saxophonen gemessen). Das Register prüft
  der Zeitbereich.
- **Bestand:** `Tube`, `ModalResonator`, `WaveLoop`, `Dynamics`, `Fluctuation`, Ketten, laufende Anregung, Messkette des Blechs gibt es.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 37-1 | **erledigt 2026-12-30 (S325, RO5 a bis RO9 a, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S325_zielgroessen.md)):** Zielgrößen aus Aufnahmen aller sechs Instrumente (Iowa, dazu TinySOL, wo vorhanden; Download mit Größe vorher zur Freigabe): Lautheit je Taste und Stärke, Teiltöne je Stärke, Einschwingen, Schwankung, Atemgeräusch, mit derselben Messkette wie später das Modell | Messbericht je Instrument, **Haltepunkt** Schwellen der Klasse |
| 37-2 | **erledigt 2026-12-30 (S325, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S325_tonloecher_griffe.md)):** Tonloch als Glied der Bohrung in `Tube` (offen, geschlossen, Registerloch, Klappe), Griffe als Liste offener Löcher; Klarinette, Oboe und Fagott aus ihren Tabellen, Abstrahlung aus allen offenen Löchern und dem Becher | Impedanz gegen Petersen 2020 (Klarinette), Mamou-Mani (Oboe), Grothe 2014 (Fagott); Stimmung der Moden je Griff im Bericht |
| 37-3 | **erledigt 2026-12-30 (S325, RO10 a bis RO12 a, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S325_loecher_saxophon_fagott.md)):** Dazu aus 37-2: Nebenlöcher, hohe Lage und Dämpfung des Fagotts. Löcher der Saxophone, drei Wege gerechnet: ein Loch je Halbton aus Zeichnung und Rechnung, Anpassung an die Messung (nur mit Erlaubnis der UNSW), wirksame Länge; Sopran und Tenor gegen die Impedanzen der UNSW, Alt gegen die vier veröffentlichten Kurven | Lage, Höhe und f₂/f₁ der ersten drei Moden je Griff im Bericht, **Haltepunkt** Bohrungen |
| 37-4 | **erledigt 2026-12-30 (S325, RO13 a, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S325_pruefstand_zeitbereich.md)):** Prüfstand im Zeitbereich an Klarinette und Tenor, als Probe: Blatt unter der Lippe mit Bahn und Zungenstoß, Rohr je Griff als Modensumme gegen Schleife. Zuerst eine veröffentlichte Rechnung nachstellen, dann messen, welche Mode sich hält | die Nachstellung trifft; Bauart mit Rechenzeit, Ladezeit und Speicher je Griff, **Haltepunkt** Bauart |
| 37-5 | **erledigt 2026-12-30 (S325, RO14 a, RO15 a, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S325_weg_der_staerke.md)), als Probe:** Weg der Stärke und Verlauf über die Lage: Blasdruck nach Fuks & Sundberg, Lippe (Resonanz, Dämpfung, Öffnung) je Note gestimmt, Ansatz. Alle vier Einzelrohrblätter | jede Taste spielt bei fünf Stärken ihr Register und hält die Schwellen aus 37-1; **Haltepunkt** Weg der Stärke |
| 37-6 | **erledigt 2026-12-30 (S326, RO16 a, [Bericht](../modellierung/rohrblatt-rohr/2026-12-30_S326_doppelrohrblatt.md)), als Probe:** Doppelrohrblatt: Kennlinie nach Almeida 2007, Rohr und Hülse als Teil der Bohrung, Satz des Fagotts nach Grothe 2014, für die Oboe übertragen | wie 37-5 für Oboe und Fagott |
| 37-7 | **erledigt 2026-12-31 (S326, RO17 a bis RO21 a, [Teilplan](../modellierung/rohrblatt-rohr/2026-12-30_S326_teilplan_kern.md), [Bericht](../modellierung/rohrblatt-rohr/2026-12-31_S326_stimmer.md)):** Kern `reedPipe` unter `InstrumentModels/woodwind/`: Tafel mit Quellen, laufende Anregung (*expression*, *pitch*, *vibrato*, Lippe), Zufall und Atemgeräusch, Stimmer, Wächter „jede Taste spielt ihr Register“, Abdrücke | Zielgrößen am Kern; 44,1 / 48 / 96 kHz; Rechenzeit höchstens 4,6 % der Echtzeit; eng unter beiden Compilern |
| 37-8 | **erledigt 2026-12-31 (S326, RO22 a bis RO27 a; Berichte [Bindung](../modellierung/rohrblatt-rohr/2026-12-31_S326_bindung.md), [Glissando und Triller](../modellierung/rohrblatt-rohr/2026-12-31_S326_glissando_triller.md), [Zunge und Klang](../modellierung/rohrblatt-rohr/2026-12-31_S326_zunge_klang.md), [Luftfluss](../modellierung/rohrblatt-rohr/2026-12-31_S326_luftfluss.md), [App](../modellierung/rohrblatt-rohr/2026-12-31_S326_app_spielweisen.md)):** App und Spielweisen: Legato über Griffwechsel, *Soft tongue*, Staccato, Bend, Glissando der Klarinette, Triller, Flatterzunge, Growl, Subtone, Slap; Atmung (*Lungs*) wie am Blech | Skizze gebilligt; je Spielweise ein Fall durch den Editor |
| 37-9 | **erledigt 2026-12-31 (S326, RO28 a bis RO30 a; [Bericht](../modellierung/rohrblatt-rohr/2026-12-31_S326_instrumente_hoerliste.md))**. `.lvinst` der sechs Instrumente (Namen vorlegen), Pegel, Katalog, MIDI-Tabelle, Quellen, Loops der Nuancen, Hörliste `rohrblatt_37` | Leser der Instrumentdateien und Loops grün, Hörliste geprüft |
| 37-10 | **erledigt 2026-12-31 (S326, RO31 a, RO32 a; [Bericht](../modellierung/rohrblatt-rohr/recherche/2026-12-31_S326_ganze_stuecke_rohrblatt.md))**. Ein ganzes Stück mit Begleitung für Rohrblätter (Kandidaten mit Ausgabe vorlegen); KV 550 und *Carmen* bleiben bei den Stufen 38 und 40 | alle Sätze; Spitze LV1 a, Loop-Werte, Klangfassung |
| 37-11 | **erledigt 2026-12-31 (S326, J108), damit Stufe 37.** Abschluss: [Bericht der Klasse](../modellierung/rohrblatt-rohr/README.md), Modul-Doku, Sichttest, Journal, Quellpakete; Vorlage `08_rohrblatt_rohr` archiviert | Lauf nach GS19-2 a: Lauf am Stufenende unter Release-clang ohne ganze Stücke: 2403 Fälle (Unit 1176, Integration 794, Referenz 433), 2401 im Lauf grün, die zwei roten danach grün (Bezug der sechs Dateien berichtigt; „Retune on the harp“ allein gefahren); Testing-MSVC die betroffenen Fälle: Unit 1176 / 1176, Loop-Fälle der Integration 479 / 480, Referenz `*37-*` 15 / 15 und `*34m-*` 67 / 67; dort bleibt „Retune on the harp“ an seiner Zeitgrenze rot (allein 3,5 s statt 2 s, bekannt seit S309) |

Wie bei BO1 a wandert die Vorlage nicht Bit für Bit um; sie bleibt bis 37-11 als Vergleich in den Proben. Prüfung je Teilschritt nach MT1 a. Modell: Opus;
37-4 und 37-5 sind Fable-Kandidaten (Herleitung aus mehreren Quellen, Bauart offen), nur mit Patriks Freigabe für den einzelnen Fall.

✅ **RO4 a** (Patrik S325): **Der Teilplan 37 gilt, alle sechs Instrumente gehen gemeinsam durch die Schritte, die Vorlage zieht nicht um.** Grund:
Zylinder und Kegel verlangen vom Rohr Verschiedenes; prüft 37-4 beide zugleich, wird der Kern nur einmal gebaut. Verworfen: b (zuerst nur die
Klarinette bis zur Hörliste), c (zuerst die Vorlage unverändert umziehen). Kippt auf b, wenn die Saxophone in 37-3 oder 37-4 an fehlenden Maßen
hängen bleiben; auf c, wenn Patrik früh etwas Spielbares im Programm will.

✅ **RO5 a** (Patrik S325): **Iowa vor 2012, TinySOL und VCSL (Tenor) laden, 1,45 GB.** Damit ist 37-1 gemessen, 1272 Töne und die Schallleistung der
TU Berlin ([Zielgrößen](../modellierung/rohrblatt-rohr/2026-12-30_S325_zielgroessen.md)).

✅ **RO10 a bis RO12 a** (Patrik S325), Bohrungen, mit Kipppunkten in §6 des [Berichts](../modellierung/rohrblatt-rohr/2026-12-30_S325_loecher_saxophon_fagott.md): **RO10** Löcher der
Saxophone je Halbton aus der Tonhöhe; **RO11** Verlust an geschlossenen Polstern, nach **RO11-1 a** 1,0 % (statt 1,8 %); **RO12** acht gerechnete Löcher am Fagott, Umfang bis F4.

✅ **RO16 a** (Patrik S326), mit Zahlen und Kipppunkt in §6 des [Berichts zu 37-6](../modellierung/rohrblatt-rohr/2026-12-30_S326_doppelrohrblatt.md): das Fagott bekommt Registerlöcher wie beim Spieler,
F♯3 bis G♯3 das oberste Fingerloch halb offen, ab A3 ein Loch im S-Bogen; die Maße sind angenommen. Eingebaut mit 37-7. Verworfen: b (Griffe ohne Registerloch).

✅ **RO17 a, RO18 a, RO19 a** (Patrik S326), mit Kipppunkten im [Teilplan des Kerns](../modellierung/rohrblatt-rohr/2026-12-30_S326_teilplan_kern.md): der Kern heißt `reedPipe`
(„Reed pipe“), rechnet fest bei 48 kHz (abgelöst durch RO20 a) und entsteht in sieben Schritten, die Klangfarbe vor dem Stimmer.

✅ **RO20 a** (Patrik S326), mit Zahlen und Kipppunkt in §4 des [Berichts zu 37-7b](../modellierung/rohrblatt-rohr/2026-12-30_S326_blatt_zeitschritt.md): der Kern rechnet fest bei 96 kHz,
weil bei 48 kHz die Obertöne des schließenden Blatts hörbar zurückfallen. Verworfen: b (48 kHz mit bekannter Abweichung).

✅ **RO21 a** (Patrik S326), mit Zahlen und Kipppunkt in §5 des [Berichts zu 37-7c](../modellierung/rohrblatt-rohr/2026-12-30_S326_klangfarbe_ansatz.md): der weiche Ansatz stößt mit der
Zunge in der Stärke p an, Druck und Lippe wachsen in 60 ms zur Zielstärke. Verworfen: b (Zunge löst bei 90 % des Drucks), c (nur Atem, 50 ms).

✅ **RO22 a** (Patrik S326), mit Zahlen in §3 des [Berichts zu 37-7f](../modellierung/rohrblatt-rohr/2026-12-31_S326_stimmer.md): der weiche Ansatz bleibt wie in RO21 a; das Gleiten
an der Oboe ist eine bekannte Abweichung. Kippt, wenn das Gleiten der Oboe in den Hörproben (37-9) stört. Verworfen: b (Zunge löst bei 90 % des Drucks).

✅ **RO23 a** (Patrik S326), Schnittfolge 37-8. Verworfen: b (je Spielweise ein Schritt durch Kern und App).

| Schritt | Umfang | fertig, wenn |
|---|---|---|
| 37-8a | Bindung im Kern: Legato über Griffwechsel, *Soft tongue* | Tonpaare in drei Stärken landen im richtigen Register, die Rechenzeit hält; sonst **Haltepunkt** |
| 37-8b | Glissando der Klarinette, Bend, Triller, *Fall*, *Doit* | die Tonhöhe folgt dem Ziel; Grenzen je Lage gemessen |
| 37-8c | Staccato, Slap, Flatterzunge, Growl, Subtone | jede ändert den Ton wie gemeint; Ungemessenes ist als angenommen gekennzeichnet |
| 37-8d | Luftfluss und Atmung (*Lungs*) wie am Blech | Vorrat und Atemzeichen wirken |
| 37-8e | App: Planung, Dateifassung, Editor nach der Skizze (RO24 a) | je Spielweise ein Fall durch den Editor |
| 37-8f | Abschluss | beide Compiler, Modul-Doku |

✅ **RO24 a** (Patrik S326), Oberfläche, Skizze gebilligt. Das Kontextmenü des Blechs bleibt: *Bind to the previous note* mit *Tongued*, *Legato* (L), *Soft tongue* (T), *Slide* (S).
Dazu kommen die Gruppe *Tongue and sound* (*Staccato* „•“, *Slap* „Slp“, *Flutter tongue* „Fl“, *Subtone* „Sub“) und die Gruppe *Trill* (*None*, *Half step above* „tr ½“,
*Whole step above* „tr 1“, *Edit trill…* mit *rate* und *start*), danach *Fall* ↘, *Doit* ↗, *Growl* „Gr“ und *Select all*. Jede Spielweise steht als Kürzel in der Note. Die Spuren
*breath* und *lip* liegen unten, *lip* mit eigenem Hinweis „loose −1 · as tuned 0 · firm +1“. Verworfen: Schalter-Spuren.

✅ **RO28 a** (Patrik S326, 2026-12-31), Namen: die Dateien heißen `clarinet`, `soprano_saxophone`, `alto_saxophone`, `tenor_saxophone`, `oboe`, `bassoon`, die Titel *Clarinet*, *Soprano saxophone* und so weiter. Kippt, wenn die Palette die langen Titel abschneidet. Verworfen: b (`soprano_sax` …).

✅ **RO29 a** (Patrik S326), der bisherige Klang `sax` heißt `synth_sax`, „Synth Sax“, und klingt gleich. Kippt, wenn „Sax“ bewusst ein allgemeiner Klang sein soll. Verworfen: b (Name bleibt).

✅ **RO30 a** (Patrik S326), die Aufnahme `alto_sax` heißt `sampled_alto_sax`, „Sampled Alto Sax“. Kippt, wenn Klänge aus Aufnahmen ohne Zusatz bleiben sollen. Verworfen: b (Name bleibt).

✅ **RO31 a** (Patrik S326, 2026-12-31), das ganze Stück für Rohrblätter: Mozart, Trio Es-Dur KV 498, alle drei Sätze mit den gedruckten Wiederholungen, je Satz ein Loop. Grundlage ist der Satz von
Mutopia, Takt für Takt gegen Breitkopf & Härtel 1879 geprüft. Kippt auf b, wenn zuerst ein Saxophon zu hören sein soll. Der zweite Kipppunkt, ein Satz, der stark von der Ausgabe abweicht, ist geprüft: rund
vierzig von 510 Takten sind berichtigt. Verworfen: b (Demersseman, *Fantaisie* op. 32), c (Schumann, *Drei Romanzen* op. 94).

✅ **RO32 a** (Patrik S326), die Klarinette bekommt klingend B5 und C6 im dritten Register, mit Griffen aus einer Quelle, gestimmt und geprüft wie die übrigen Tasten. Verworfen: b (die zwölf Noten eine
Oktave tiefer).

✅ **RO33 a** (Patrik S326, 2026-12-31), Tempo von KV 498: ♪ = 132, ♩ = 135, ♩ = 127, nach dem Median der Aufnahmen mit den gedruckten Wiederholungen. Kippt auf c, wenn ein Hörausschnitt des Rondos rund
105 statt 127 Schläge zeigt; auf b, wenn die historische Fassung Vorbild sein soll. Verworfen: b (Meyer, Mitterer, Cohen 1993: 133 / 134 / 130), c (Rondo ♩ = 105, ohne Wiederholungen gerechnet).

✅ **RO26 a** (Patrik S326, 2026-12-31), Luftfluss: Die Stimmung von Klarinette und Altsaxophon bleibt, bis Fuks 1998 gelesen ist; die 19 und 6 Tasten, an denen der Fluss mit der Stärke fällt, sind
eine bekannte Abweichung. Kippt, wenn Fuks an diesen Lagen einen deutlich steigenden Fluss misst. Verworfen: neu stimmen mit Preis auf fallenden Fluss (kostet Klangfarbe).

✅ **RO27 a** (Patrik S326, 2026-12-31), *Spread* bleibt an den Rohrblättern aus, bis eine gemessene Streuung vorliegt. Verworfen: die Streuung der Trompeter übertragen.

✅ **RO25 a** (Patrik S326), Triller: eine Eigenschaft der Note, Halb- oder Ganzton darüber, Tempo und Beginn einstellbar; der Kern wechselt zwischen den zwei Griffen. Kippt, wenn schnelle
Griffwechsel nicht im Register bleiben (gemessen in 37-8b: 97 % der Triller halten, am Fagott 90 %). Verworfen: b (ein Befehl schreibt Legato-Noten).

✅ **RO14 a und RO15 a** (Patrik S325), mit Zahlen in §1 und §3 und Kipppunkten in §6 des [Berichts zu 37-5](../modellierung/rohrblatt-rohr/2026-12-30_S325_weg_der_staerke.md):
**RO14** die Stärke läuft über Blasdruck und Lippe zugleich, je Taste gestimmt; **RO15** bei offenem Registerloch wird das Rohr dort geteilt und das Loch
mit Strahlverlust gerechnet (ergänzt RO13 a, das für alle anderen Griffe gilt). Verworfen: nur Druck, zusätzlich steiferes Blatt, fester Widerstand im Loch.

✅ **RO13 a** (Patrik S325), Bauart des Rohrs, mit Zahlen in §4 und Kipppunkten in §6 des [Berichts zu 37-4](../modellierung/rohrblatt-rohr/2026-12-30_S325_pruefstand_zeitbereich.md): die Reflexion der ganzen
Bohrung, 2048 Takte, beim Kegel mit der Masse als Zustand. Verworfen: b (Modensumme je Griff).

✅ **RO6 a bis RO9 a** (Patrik S325), Schwellen der Klasse, mit Zahlen und Kipppunkten in §8 des Berichts: **RO6** Lautheit um die Ausgleichsgerade
15 / 12 / 3 LU (mf, ff), 18 / 14 / 3 (pp), Neigung der Klarinette 3 bis 4,5 LU je Oktave, der anderen −1 bis +3; **RO7** Klangfarbe 3 dB / 5 dB / 1,22,
Sopran und Tenor 6 dB / 10 dB / 1,5, H2 der Klarinette mindestens 20 dB unter H3; **RO8** Dynamik Klarinette 22 bis 30 LU, die anderen 12 bis 18;
**RO9** 85 % der Töne in 120 ms (mf, ff).

**Teilplan 36** (gebilligt mit BO1 a, Patrik S311; Nummern fest). Gefunden — Befunde
[Gleitphasen](../modellierung/bogen-saite/2026-12-26_S311_befund_gleitphasen.md) und fünf Vorlagen, Berichte
[bs01](../modellierung/bogen-saite/recherche/2026-12-26_S311_quellen_werkbank_bs01.md) und
[bs11](../modellierung/bogen-saite/recherche/2026-12-26_S311_grundlagen_werkbank_bs11.md):

- **Bewegung:** nur 240 von 507 Tönen spielen Helmholtz (eine Gleitphase je Periode). An der C-Saite des Cellos und an der E- und
  A-Saite des Kontrabasses gibt es bei Expression 1 bis 16 N keine Kraft, die es täte.
- **Saite:** ohne Torsion, ohne Biegesteife, Verlust erster Ordnung; die Schleife zählt Laufzeit falsch, die Stimmung gleicht es
  aus (bs11 §5a), bei 96 kHz bleiben bis 35 Cent.
- **Körper:** Stärken der Moden nur an der Wolfmode des Cellos belegt; keine Abstrahlung, der Ausgang ist die Bewegung am Steg.
- **Bogenführung:** die Vorlage ändert nur Geschwindigkeit und Kraft. Gemessen ändern Spieler vor allem den Abstand zum Steg
  (40 → 20 mm) und die Kraft (0,5 → 2 N), die Geschwindigkeit kaum (Askenfelt 1988, S. 9).
- **Bestand:** `RoundTrip`, `Handweg`, Saitensatz, Ketten, Körper am Steg, `Friction`, `Dynamics` und laufende Anregung gibt es.

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 36-1 | **erledigt 2026-12-26 (S311):** Zahlen für 36-3 und 36-4 gegengelesen, Berichte bs21, bs22, bs23, bg21 abgelegt und teilweise gegengelesen (Funde unter der Tabelle) — Quellen: bs01 und bs11 zu Ende gegenlesen (zuerst die `[OCR]`-Werte, die Saitentabelle, Galluzzo 2003, Woodhouse 2014). Aufträge an die Werkbank, jeder mit Patriks Freigabe: (a) Stoffwerte der thermischen Reibung (Woodhouse 2003, van Walstijn u. a. 2026); (b) Stegadmittanz mit Güte und Stärke für Viola, Cello, Kontrabass, Biegesteife und Torsion ihrer Saiten; (c) Bogenführung je Stärke außerhalb der Violine, Dämpfer, Pizzicato; (d) für Stufe 40 Formen und Dämpfung der Becken | jede benutzte Zahl trägt Seite und Marke; Aufträge geschrieben |
| 36-2 | **erledigt 2026-12-26 (S311, BO2 a bis BO5 a, BO3-1 a, [Bericht](../modellierung/bogen-saite/2026-12-26_S311_zielgroessen.md)):** Zielgrößen aus den Aufnahmen (Iowa, TinySOL, TU-Note, CNSM; Archiv vorher verfügbar machen lassen): Lautheit je Taste und Stärke, Teiltöne je Stärke, Einschwingen, Schwankung, Pizzicato-Abklingen; mit derselben Messkette wie später das Modell. Schwellen der Klasse vorlegen | Messbericht je Instrument, **Haltepunkt** Schwellen |
| 36-3 | **erledigt 2026-12-26 (S312, BO6 a, [Bericht](../modellierung/bogen-saite/2026-12-26_S312_pruefstand_reibung.md)):** Prüfstand Saite ohne Körper, als Probe: Torsion, Biegesteife und Verlust nach Galluzzo Tab. 1, Laufzeit richtig gezählt; darauf die drei Reibgesetze (klassisch, rekonstruiert, thermisch). Zuerst Abb. 3b und 3c der Quelle nachstellen, dann gegen Abb. 3a, Schoonderwaldt Tab. VII und den Ansatz nach Lampis messen | die eigene Rechnung trifft Abb. 3b und 3c; **Haltepunkt** Reibgesetz |
| 36-4 | **erledigt 2026-12-27 (S314, BO7 a bis BO10 a, Berichte [Saiten](../modellierung/bogen-saite/2026-12-27_S313_saiten.md), [Bauart](../modellierung/bogen-saite/2026-12-27_S314_bauart_schleife.md)):** Saiten der vier Instrumente: Zug, Masse, Steife, Verlust, Torsion je Saite mit Quelle; die Saite als Summe ihrer Moden mit dem Bogen an beliebiger Stelle (`InstrumentModels/bow`, BO10 a); laufende Länge ohne Energiepumpen (GW5 a). Das Abklingen mit Körper prüft 36-5 (BO7 a) | Teiltöne ±3 Cent, Abklingen gegen die Zielgröße aus 36-2; Vibrato hin und zurück ohne Pegeländerung je Teilton |
| 36-5 | **in Arbeit seit 2026-12-27 (S315): Violine gebaut** ([Bericht](../modellierung/bogen-saite/2026-12-27_S315_koerper_violine.md); BO11 a: *Stoppani* ist die Violine, *Levaggi* und *Klimke* für das Ensemble; BO12 a, BO12-2 a: Abstrahlung je Band nach Bissinger 2008, über 4 kHz der mittlere Abfall aus TU-Note und Iowa). **Cello gebaut** (S317, [Bericht](../modellierung/bogen-saite/2026-12-28_S317_abstrahlung_cello.md); BO13 a, S316: der Körper von Mansour 2016 wie gemessen; BO14 a: Abstrahlung je Band nach Iowa im ff, TU Berlin nur Gegenprobe). **Viola gebaut** (S317, [Bericht](../modellierung/bogen-saite/2026-12-28_S317_koerper_viola.md); BO15 a: Maestre u. a. 2013, Bezug 1 s/kg an Violine und Cello derselben Abbildung geprüft, Abstrahlung nach Iowa im ff). **Kontrabass gebaut, nicht im Repo** (S317, [Bericht](../modellierung/bogen-saite/2026-12-28_S317_koerper_kontrabass.md); BO16 a: Rohdaten von Rau u. a. 2023, Abstrahlung bis 340 Hz aus deren Mikrofon, darüber nach Iowa im ff; gepusht und ausgeliefert erst, wenn die Lizenz der Daten geklärt ist). **Abklingen gezupfter Töne geklärt und gebaut** (S317, [Bericht](../modellierung/bogen-saite/2026-12-28_S317_abklingen_finger.md); BO17 a: Verlust am Finger). Körper: Violine als Modalfit an CNSM (F-7 a, Weg wie die Gitarre), Abstrahlung an Hörorten; Cello, Viola, Kontrabass nach den Funden aus 36-1 | Wolfton des Cellos an der stärksten Mode des Körpers da (F♯3 bis G3, BO13 a); Lautheit über den Umfang nach 36-2; **Haltepunkt** Körper je Instrument (gemessen, gerechnet oder zurückgestellt) |
| 36-6 | **erledigt 2026-12-28 (S319)**: Weg der Stärke (BO18 a, [Bericht](../modellierung/bogen-saite/2026-12-28_S318_weg_der_staerke.md)), Ansatz, größte Stärke und Bogenwechsel (BO19 a, BO20 a, BO21 a, [Bericht](../modellierung/bogen-saite/2026-12-28_S319_ansatz_bogenwechsel.md)). Bogenführung: Weg der Stärke durch Abstand, Kraft und Geschwindigkeit (F-3 a), Ansatz, Bogenwechsel (F-4 a); Fenster nur mit einer Gleitphase je Periode | jede Taste spielt bei fünf Stärken Helmholtz; Dynamik gegen 36-2; **Haltepunkt** Weg der Stärke |
| 36-7 | **gebaut 2026-12-28 (S319, [Bericht](../modellierung/bogen-saite/2026-12-28_S319_kern_bowedstring.md)); Kraft je Stärke nach BO22 a; Kraftgrenzen nach BO24 a; Abstrahlung der Körper nach BO25 a gebaut (S320, [Bericht](../modellierung/bogen-saite/2026-12-28_S319_abstrahlung_je_band.md)).** Kern `bowedString` unter `InstrumentModels/bow/`: Tafel mit Quellen, laufende Anregung (`continuousExcitation`) mit *expression*, *pitch*, *vibrato*; Kräfte einmal je Note statt je Takt; Stimmer in `InstrumentMeasure`; Wächter „eine Gleitphase je Periode“, Abdrücke, Messfall | Zielgrößen aus 36-2 am Kern; Raten 44,1 / 48 / 96 kHz; Rechenzeit höchstens 4,6 % der Echtzeit; eng unter beiden Compilern |
| 36-8 | **erledigt 2026-12-28 (S321)**, 36-8a bis 36-8g (BO26 a bis BO35 a). App und Spielweisen (F-6 a): Saitensatz ohne Bünde, Legato und Slide als Kette, Strichrichtung, Pizzicato, Spiccato, Tremolo, Col legno, Ponticello, Tasto, Dämpfer; Oberfläche zuerst als Skizze | Skizze gebilligt; je Spielweise ein Fall durch den Editor, Pegel der Spielweisen zueinander gegen 36-2 |
| 36-9 | **erledigt 2026-12-29 (S323)**, das Hören der Liste `ensemble_36` steht aus. Ensemble (F-8 a): Zahl der Stimmen, gestreute Stimmung, Einsätze, Vibrato, Körper | Rechenzeit für acht Stimmen gemessen und vorgelegt |
| 36-10 | **erledigt 2026-12-29 (S323)** (Teilplan unten; offen BO45). `.lvinst` für Violine, Viola, Cello, Kontrabass und Ensemble (der Kontrabass bis zur Antwort von Rau nur lokal auf Patriks Rechner, von `.gitignore` und einem Test aus Repo und Paket gehalten; Wunsch Patrik S322); Namen nach BO41 a bis BO44 a (Patrik S323); Stimmen, Pegel, Katalog, Quellen, Loops der Nuancen, Hörliste `bogen_36` | Leser der Instrumentdateien und Loops grün, Hörliste geprüft |
| 36-11 | **erledigt 2026-12-30 (S323)**, das Hören steht aus: alle vier Sätze gebaut, Tempi nach BO52 a. Ganze Stücke mit Begleitung: Mozart, *Eine kleine Nachtmusik* KV 525 (Wunsch Patrik S322), nach BO49 a bis BO51 a ([Bericht](../modellierung/bogen-saite/recherche/2026-12-29_S323_kv525_ausgaben.md)) | alle vier Sätze; Spitze LV1 a, Loop-Werte, Klangfassung |
| 36-12 | **erledigt 2026-12-30 (S323, J105), damit Stufe 36.** Abschluss: [Bericht der Klasse](../modellierung/bogen-saite/README.md), Modul-Doku, Handbuch, Sichttest, Journal, Quellpakete; Vorlage `03_bogen_saite` archivieren | Lauf nach GS19-2 a: Release-clang ohne ganze Stücke 2340 / 2340 (Unit 1138, Integration 784, Referenz 418; 27 min), Testing-MSVC die betroffenen Fälle (Unit 1138 / 1138, Leser in der Integration 122 / 122, `*36-*` in der Referenz 31 / 31) |

**Funde der vier Berichte aus 36-1** (was gegengelesen ist und was nicht, steht im Kopf je Bericht):

- **Reibung** ([bs21](../modellierung/bogen-saite/recherche/2026-12-26_S311_reibung_kolophonium_werkbank_bs21.md)): zwei vollständige thermische
  Parametersätze für die G-Saite des Cellos, beide gewählt, nicht gemessen; die Stoffwerte aus Woodhouse 2003 bleiben gesperrt.
  **Für 36-3 gibt es offene Messdaten:** Stegkraft über Kraft und Abstand an vier Cello-G-Saiten an starren Enden, bei drei
  Bogengeschwindigkeiten (Zenodo 17782538 und sieben weitere Teile, CC BY 4.0; Saitentyp B geladen in S311, Typ D nicht).
- **Saiten** ([bs22](../modellierung/bogen-saite/recherche/2026-12-26_S311_koerper_saiten_tief_werkbank_bs22.md)): Verlust und Biegesteife aller vier
  Cellosaiten; für die Violine und die Viola Abklingen und Inharmonizität am Instrument; für den Kontrabass keines von beiden.
- **Körper** (bs22): am Kontrabass elf Spitzen der Stegmobilität mit Bezug, die Vorlage ist an der Hauptmode 3,3-mal zu stark;
  am Cello zwei Messungen der Hauptmode, die weit auseinanderliegen; an der **Viola nichts mit Bezug**.
- **Bogenführung** ([bs23](../modellierung/bogen-saite/recherche/2026-12-26_S311_bogenfuehrung_spielweisen_werkbank_bs23.md)): Abstand zum Steg und Kraft
  je Stärke sind außerhalb der Violine **nicht gefunden**; am Cello nur die Geschwindigkeit eines Spielers.
- **Becken**, für Stufe 40 ([bg21](../modellierung/becken-gong/recherche/2026-12-26_S311_becken_formen_daempfung_werkbank_bg21.md)):
  die Vorlage dämpft Rides nach abgelesenen Spektren 2- bis 4-mal zu stark; Profile fehlen für alle fünf Formen.

Prüfung je Teilschritt nach MT1 a. Modell: Opus; 36-3 und 36-6 sind Fable-Kandidaten (die Reibkurve steht in Frage, Herleitung
aus mehreren Quellen), nur mit Patriks Freigabe für den einzelnen Fall.

✅ **BO6 a** (Patrik S312): **Der Kern `bowedString` rechnet die Reibung thermisch-elastoplastisch nach van Walstijn u. a. 2026
(Gl. 8 bis 32, Konstanten Tab. 1), mit einem Kontaktpunkt, implizit je Takt.** Die klassische Kurve bleibt als Vergleich in den
Proben. In 36-7 wird der Löser auf Tempo gebaut und seine Rechenzeit vorgelegt (im Prüfstand 4,6 % der Echtzeit bei 48 kHz allein
für die Reibung). Grund: an der unabhängigen Messung (Zenodo 17782538, G-Saite, starre Enden, echter Bogen, 6400 Striche) trifft
das Gesetz 79 bis 83 % der Punkte, die klassische Kurve 69 bis 77 %, die rekonstruierte 68 bis 76 %; es hat die höchste obere
Grenze, den größten Helmholtz-Bereich aus der Ruhe und folgt dem Gang mit der Bogengeschwindigkeit. Verworfen: b (rekonstruierte
Kurve — aus den Messungen der D-Saite hergeleitet, an der G-Saite die schwächste), c (klassische Kurve — obere Grenze bei der
halben gemessenen Kraft). Kippt auf c, wenn der Löser nicht deutlich unter die Grenze des Kerns kommt; wird unsicher, wenn
Violine und Kontrabass andere Konstanten verlangen (die vorhandenen sind an einer Cello-G-Saite gewählt, nicht gemessen).
**Funde aus 36-3 für 36-4 und 36-5:** Die Rechnungen hinter Abb. 3b bis 3d von Galluzzo u. a. 2017 koppeln die Saite an einen
Cellokörper; die untere Grenze des Helmholtz-Bereichs hängt am Körper, nicht an der Saite (mit starren Enden spielt sie bis
0,1 N). Tab. 1 dort meint mit 758 die Torsions-Grundfrequenz in Hz, nicht m/s. Bei 44,1 bis 60 kHz und Bogenstellen unter 3 %
der Saitenlänge ist die Strecke Bogen–Steg nur 3 bis 7 Takte lang.

✅ **BO7 a, BO8 a** (Patrik S313): Der **Verlust** der Saiten von Violine, Viola und Kontrabass folgt der Regel aus den an starren
Enden gemessenen Cellosaiten (gleiche Güte über der Teiltonnummer), den Rest liefert der Körper in 36-5; kippt, wenn gezupfte Töne
mit Körper mehr als um den Faktor 1,5 neben den Aufnahmen liegen. Die **Steife** der Kontrabass-Saiten kommt aus den gezupften
Iowa-Tönen; kippt bei einer Messung an Spirocore-Saiten. Begründung und Verworfenes:
[Bericht](../modellierung/bogen-saite/2026-12-27_S313_saiten.md) §8. **Fund:** Der gebundene Umlauf-Filter der gezupften Saite hält
über 24 Lagen nicht mit Reihen dritten Grades, mit Grad 4 an beiden Probesaiten (Cello D, Kontrabass G); seit S314
ist der Grad wählbar (`DesignOptions::degree`, Vorgabe 3).

✅ **BO9 a** (Patrik S314): Jede Saite reicht **24 Halbtöne** hoch, die höchste Saite so weit wie die gestrichenen Aufnahmen (Violine E und
Kontrabass G **29**, Viola A und Cello A **27**); die Filtertafel reicht je Saite einen Halbton weiter. Umfang: Violine 55–105, Viola 48–96,
Cello 36–84, Kontrabass 28–72. Kippt je Saite auf 24, wenn die gebundene Tafel auch mit Grad 5 nicht hält. Begründung und Verworfenes:
[Bericht](../modellierung/bogen-saite/2026-12-27_S313_saiten.md) §8.

✅ **BO10 a** (Patrik S314): **Der Kern `bowedString` rechnet die Saite als Summe ihrer Schwingungsmoden**, quer und Torsion, mit dem
Bogen an beliebiger Stelle; die Filtertafel der Streicher ist archiviert. Grund: in der Schleife mit Umlauf-Filter fehlt an 7 der 16
Saiten in hohen Lagen der Platz für den Bogen (4 bis 20 mm). Verworfen: b (auch zwischen Bogen und Steg ein Filter, alle Tafeln neu),
c (Umfang kürzen). Kippt, wenn die Moden mit der thermischen Reibung in 36-7 auch bei 48 kHz über 4,6 % der Echtzeit liegen oder ein Legato
mit Sprung der Länge unnatürlich klingt. Zahlen: [Bericht](../modellierung/bogen-saite/2026-12-27_S314_bauart_schleife.md).

✅ **BO17 a** (Patrik S317, der Kipppunkt von BO7 a war erreicht): **An gegriffenen Tönen steigt η_F um 3,7 · 10⁻³ · Lage^0,52** (Lage =
Tonhöhe durch die der leeren Saite), für alle vier Instrumente gleich; leere Saiten bleiben, ihr Rest gegen Iowa (0,38) ist eine bekannte
Abweichung. Gezupft gegen Iowa 0,74 statt 0,20. Kippt auf den Rest an allen Tönen, wenn eine zweite Aufnahmereihe leere Saiten so schnell
abklingen lässt wie Iowa; auf 6,0 · 10⁻³, wenn eine direkte Messung des Fingers das zeigt. Zahlen und Verworfenes:
[Bericht](../modellierung/bogen-saite/2026-12-28_S317_abklingen_finger.md).

✅ **BO18 a** (Patrik S318, Haltepunkt 36-6): **Die Stärke am Bogen ist v / β:** pp 0,8 · p 1,5 · mf 2,5 · f 4,3 · ff 7,0 m/s. Der Abstand
des Wegs ist 1/7,5 · 1/9,5 · 1/12,5 · 1/15,5 · 1/19,5 der klingenden Länge, für alle vier Instrumente. Die Bogenkraft ist das Doppelte der
kleinsten Helmholtz-Kraft, die der Stimmer je Taste und Stärke bestimmt, an der Kraftgrenze des Instruments das 1,4-Fache (gesetzt:
Violine 3 N, Viola 3,5 N, Cello 4 N, Kontrabass 8 N; Geschwindigkeit höchstens 1 m/s). Hält das nicht, weicht der Bogen auf den
nächstgrößeren Abstand aus und fährt schneller. **ff ist je Taste die größte Stärke, die so hält, höchstens 7,0 m/s; die Stufen darunter
teilen den Bereich bis pp gleichmäßig in dB.** Grund: Askenfelt 1988 (Abstand trägt die Stärke, gleicher Sicherheitsfaktor über der
Mindestkraft, gleicher Bruchteil der Länge bei gegriffenen Tönen); gemessene Kräfte beim 2,0- bis 2,6-Fachen der Mindestkraft des
Modells; an 150 Tasten halten pp bis mf fast überall, ff mit festem Wert nur an 100, Dynamik 17,6 bis 18,9 dB. Verworfen: b (ff fest,
Tasten ohne Helmholtz als bekannte Abweichung), c (nur Geschwindigkeit: 471 statt 690 von 750 Fällen). Kippt auf „erst Kraftgrenzen
klären“, wenn der Stimmer in 36-7 an vielen Tasten unter 14 LU Dynamik misst oder eine Quelle für Viola oder Kontrabass höhere Kräfte
belegt. **Bekannt offen:** H5 ändert sich von pp nach ff nicht (Ziel +1,1 bis +6,6 dB), Vorlage in 36-7 an der Messkette.

✅ **BO19 a** (Patrik S319): **Der Stimmer bestimmt je Taste und Stärke die Beschleunigung des Bogens beim Ansatz**, die auch bei ±10 % Kraft
hält, mit höchstens 0,65 s Anlauf und bei Gleichstand nahe 150 ms. Kraft und Abstand bleiben beim Ansatz gleich. BO4 a halten damit 95 %
der gerechneten Fälle (Violine 98, Viola 97, Cello 99, Kontrabass 87). Kippt auf ein Gesetz aus Kraft, Saitenmasse und Abstand (89 %),
wenn benachbarte Tasten hörbar verschieden ansprechen.

✅ **BO20 a** (Patrik S319, ergänzt BO18 a): **ff ist je Taste die größte Stärke, die hält und nach BO4 a anspricht**, höchstens 7,0 m/s; die
Stufen darunter teilen den Bereich bis pp gleichmäßig in dB. Gegen BO18 a werden 30 von 150 Tasten im ff leiser, 16 davon am Kontrabass.
Kippt, wenn der Kontrabass mit mehr als 8 N besser anspricht; dann zuerst die Kraftgrenze ändern.

✅ **BO21 a** (Patrik S319, führt F-4 a aus): **Beim Bogenwechsel bremst und beschleunigt der Bogen mit der gestimmten Beschleunigung des Ansatzes
gerade durch null**, Kraft und Abstand bleiben gleich. 90 % der Fälle halten danach (Kontrabass 74 %). Kippt auf eine kurz gesenkte Kraft,
wenn der Wechsel in Hörproben als Loch auffällt. Zahlen und Verworfenes zu allen dreien:
[Bericht](../modellierung/bogen-saite/2026-12-28_S319_ansatz_bogenwechsel.md).

✅ **BO22 a** (Patrik S319, ändert BO18 a an der Kraft): **Die Bogenkraft ist in pp, p, mf, f, ff das 1,4-, 1,7-, 2-, 2,8- und 4-Fache der kleinsten
Helmholtz-Kraft; die Kraftgrenzen gelten weiter.** Von pp nach ff kippt der Klang damit um −2,0 / −3,3 / −6,9 / −3,9 dB statt −4,4 / −7,2 / −8,4 /
−6,0 dB (Violine / Viola / Cello / Kontrabass, Ziel 0), die Dynamik steigt an allen vier. Die Werte sind an der Klangfarbe gewählt; an der
Violine trifft das ff die gemessene Kraft (Askenfelt 1988 Abb. 5: 2,6 bis über 3 N, Kern 3,0 statt vorher 1,5 N). Askenfelt findet von piano bis forte aber
einen gleichen Faktor. Verworfen: b (überall das Doppelte), c (dazu ein
weiterer Weg des Abstands). Kippt, wenn eine Kraftmessung über pp bis ff den gleichen Faktor auch an Viola oder Cello zeigt, oder wenn pp
beim Hören unsicher anspricht.

✅ **BO26 a** (Patrik S321, „Alle nach Empfehlung“): **Die Skizze zu 36-8 gilt.** In Worten:

- **Instrument-Editor, Zeile *Lanes*:** *Bow*, Expression, Vibrato, Pitch, *contact*, *mute*.
- **Spur *Bow*** zwischen Taktzeile und Noten, am Ort von *Strum*: je Strich ein Zeichen (⊓ ab, V auf) und eine Linie über seine Dauer; gebundene Noten liegen
  unter einem Strich, Tremolo ist eine Zickzacklinie, Pizzicato hat keinen Strich. Grau von selbst, blau mit Punkt vom Nutzer gesetzt.
- **Spuren `contact`** (*Tasto*, *Ord.*, *Pont.*) **und `mute`** (*Open*, *Mute*) als Schalter mit benannten Stufen, wie der Dämpfer am Blech (BW3 a).
- **Note:** *Legato* als Bogen, *Slide* als Linie mit „SL“ (XB2 a); Kürzel Sp, Tr, CL, Pz; die Nummer der Saite, keine Bundzahl. Ein senkrechter Strich in der Note
  zeigt, wo der Bogen in ihr wechselt.
- **Notenmenü:** *Bowing* (*Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato* mit Taste P; genau eines), *Bind to previous* (*New stroke*, *Legato* L, *Slide* S),
  *Stroke* (*Alternate*, *Down*, *Up*), *String*.
- **Creator:** Gruppe *Playing* als einzige stellbare: Bogenlänge, Vibrato-Rate, Zeit des *Slide*, Tremolo-Rate, Kontaktzeit des Spiccato, Abstand *Tasto* und *Ponticello*,
  Masse des Dämpfers; dazu *Body* und *Play as*. Ohne Quelle (*Open*): Tremolo-Rate, Spiccato, *Ponticello*, *Slide*; die Zahlen der Skizze sind dort Platzhalter.

Verworfen: b (`contact` als Linie). Kippt auf b, wenn die Stufen beim Hören als Sprung auffallen.

✅ **BO27 a** (Patrik S321, bestätigt F-4 a): **Die Strichrichtung wechselt von selbst und ist an der Note setzbar; der Tooltip sagt, dass man noch keinen Unterschied hört.**
Befund: Der Kern liest keine Richtung und beginnt jede Note gleich. Grund: Strichzeichen stehen in den Noten der ganzen Stücke (36-11) und gingen sonst verloren.
Verworfen: b (nur anzeigen). Kippt auf b, wenn die gewählten Stücke keine Strichzeichen tragen.

✅ **BO28 a** (Patrik S321): **An Soloinstrumenten klingen zwei Noten auf Nachbarsaiten als Doppelgriff; drei und vier werden gebrochen, erst die tiefen, dann die zwei hohen
gehalten. Was so nicht geht, trägt das rote „!“ und klingt trotzdem.** Das Ensemble (36-9) ist ausgenommen. Grund: Ein Bogen hält zwei Saiten; der Kern rechnet jede Note mit
eigenem Bogen und hielte sonst alles zugleich. Die Dauer der Brechung hat keine Quelle. Verworfen: b (alles zugleich, ohne Hinweis). Kippt auf b, wenn die Brechung beim
Hören stolpert.

✅ **BO29 a** (Patrik S321, „Alle nach Empfehlung“): **Kraft, Geschwindigkeit und Versatz des Spiccato werden je Taste gestimmt**, die Form des Strichs folgt Guettler &
Askenfelt 1997. Grund: saubere Werte gibt es auf allen neun geprüften Saiten, aber nur an 0,2 bis 4 % der Punkte. Verworfen: b (feste Werte nach Demoucron 2010). Kippt auf b,
wenn die gestimmten Werte weit außerhalb der gemessenen Kräfte liegen.

✅ **BO30 a** (Patrik S321): ***Ponticello* 8 mm vom Steg an der Violine, sonst nach Saitenlänge; mehrere Gleitphasen je Periode sind gewollt, der Wächter gilt dort nicht.**
Verworfen: b (5 mm). Kippt auf b, wenn 8 mm beim Hören zu normal klingt.

✅ **BO31 a** (Patrik S321): **Das Tremolo behält die gemessene Rate; sein Wächter prüft Tonhöhe, Pegel und Rate, nicht die Gleitphasen.** Verworfen: b (in der Tiefe langsamer).
Kippt auf b, wenn die tiefen Töne keine erkennbare Tonhöhe haben.

✅ **BO48 a** (Patrik S323, gebaut): **Das Tremolo schwingt im Sinus mit der mittleren Geschwindigkeit des gewöhnlichen Strichs (Spitze π/2) und seiner Kraft** ([Bericht](../modellierung/bogen-saite/2026-12-29_S323_tremolo_tonhoehe.md)). Verworfen: b (nur die einfache Kraft; leiser, Cello weiter zu tief), c (doppelte Spitze; ohne Herleitung, heller).
Kippt auf c, wenn a beim Hören noch zu tief klingt; klingt a zu rau, ist die Kraft neu zu wählen.

✅ **BO49 a** (Patrik S323): **Alle vier Sätze von KV 525, je Satz ein eigener Loop, mit allen gedruckten Wiederholungen; begonnen wird mit dem 1. Satz.**
Verworfen: b (nur der 1. Satz), c (1. Satz und Menuett). Kippt auf b, wenn der 1. Satz beim Hören zeigt, dass die Instrumente noch nicht tragen.

✅ **BO50 a** (Patrik S323): **Grundlage ist der Satz von Mutopia (Nr. 2230), geprüft Takt für Takt gegen Breitkopf & Härtel 1883, auch Bögen und Dynamik; an unklaren
Stellen entscheidet das Autograph.** Verworfen: b (alles von Hand aus dem Scan), c (Neue Mozart-Ausgabe 1964). Kippt auf b, wenn viele Takte abweichen.
**Abweichung beim Bau (S323):** Beide Scans waren bei IMSLP nicht ladbar. Geprüft ist stattdessen gegen Eulenburg Nr. 218, nach eigenem Vorwort nach derselben Gesamtausgabe,
und an abweichenden Stellen gegen die Stimmen von André nach dem Manuskript.

✅ **BO51 a** (Patrik S323): **Im Repo spielen vier Gruppen (Violinen 1, Violinen 2, Violen, Celli); dazu lokal eine Fassung mit Kontrabässen, eine Oktave unter dem Cello,
wo unter E1 in seiner Lage.** Verworfen: b (vier einzelne Spieler), c (beide Fassungen). Kippt auf b, wenn die Wartezeit stört oder die Gruppen in Läufen verschwimmen.
Gemessen am 1. Satz (S323): der erste Ton nach 1,1 s auf 8 Threads, danach kein Anhalten.

✅ **BO52 a** (Patrik S323): **Die Tempi von KV 525 sind ♩ = 144 / 80 / 132 / 176**, nach Breidenstein 2019 und Aufnahmen mit alten Instrumenten
([Bericht](../modellierung/bogen-saite/recherche/2026-12-29_S323_kv525_ausgaben.md) §5). Verworfen: b (138 / 70 / 132 / 240, Mitte der Aufnahmen bis in die 1950er-Jahre),
c (138 / 80 / 132 / 178, nur alte Instrumente). Kippt auf b oder c, wenn beim Hören das Rondo zu zahm oder der 1. Satz gehetzt klingt.

✅ **BO32 a** (Patrik S321): **Der Cello-Datensatz Zenodo 17207713 (Pàmies-Vilà, CC BY 4.0) wird geladen**, als Vergleich für Col legno. Verworfen: b (*Open* lassen). Kippt auf b,
wenn die Dateiliste keine geschlagenen Töne mit der Stange zeigt.
**Kipppunkt erreicht (S321):** Partitur und Liste der Übungen nennen nur mit der Stange *gestrichene* Töne („col legno: ordinario bowed“). Col legno bleibt *Open*.
Der Datensatz trägt aber sechs Cellisten *molto sul tasto* bis *extreme sul pont* mit der Lage des Bogens (BO33 a).

✅ **BO33 a** (Patrik S321): **Der Datensatz wird ganz geladen (824 MB) und *Tasto* und *Ponticello* daran gemessen, vor 36-8c.** Kipppunkt (Abstand nicht auf wenige
Millimeter bestimmbar) nicht eingetreten. Gemessen am Cello: *sul tasto* 132 mm, *extreme sul ponticello* rund 18 mm vom Steg, übertragen waren 127 und 17 mm; **BO30 a ist damit
bestätigt**. Gegen *ordinario* ist *sul tasto* 3,7 dB leiser bei gleichem Tempo des Bogens, *extreme sul ponticello* verliert 14 dB am Grundton und gewinnt 8 bis 12 dB über 1 kHz
([Bericht](../modellierung/bogen-saite/2026-12-28_S321_tasto_ponticello.md)).

✅ **BO34 a** (Patrik S321, ändert BO30 a): ***Ponticello* 8 mm vom Steg an der Violine, sonst nach Saitenlänge, mit der doppelten Kraft des normalen Orts; die Geschwindigkeit
bleibt.** Grund: Mit einfacher Kraft verlieren 23 bis 35 % der Töne Grundton und tiefe Teiltöne fast ganz und klingen höher als notiert, mit doppelter 6 % (Kontrabass 15 %). Die
doppelte Kraft ist gesetzt. Verworfen: b (Kraft wie am normalen Ort), c (12 mm). Kippt, wenn eine Kraftmessung am Steg etwas anderes zeigt oder *Ponticello* beim Hören zu laut oder zu
normal wirkt. **Befund danach:** Bei lauten Tönen liegt die doppelte Kraft über der größten Bogenkraft des Instruments (Cello bis 8 statt 4 N). Hielte man diese Grenze ein,
sprängen am Cello 10 und am Kontrabass 23 % hoch; gebaut ist ohne Grenze, wie entschieden.

✅ **BO35 a** (Patrik S321): **Das Spiccato hält die größte Bogenkraft des gestrichenen Tons ein; an Cello und Kontrabass bleibt es im ff leiser als das Ziel (−3,6 und −5,8 LU im
Median), als bekannte Abweichung.** Grund: Gemessen sind Spiccato-Kräfte nur an der Violine, bis 3,3 N. Verworfen: b (das 1,5-Fache: −0,5 und −1,4 LU). Kippt auf b, wenn eine Messung an
Cello oder Kontrabass höhere Kräfte zeigt oder das Spiccato dort beim Hören zu leise ist.

✅ **BO36 a** (Patrik S322): **Jede Stimme des Ensembles wird ganz gerechnet, mit eigener Stimmung, eigenem Einsatz, Vibrato und Zufall. Die Kräfte werden je Körper summiert und
gehen einmal durch ihn. Acht Stimmen sind die Vorgabe.** Grund: Nur so ist jede Stimme unabhängig; acht Stimmen kosten 25 bis 51 % der Echtzeit auf einem Kern
([Messung](../modellierung/bogen-saite/2026-12-29_S322_rechenzeit_acht_stimmen.md)). Verworfen: b (höchstens vier gerechnet, die übrigen durch Versatz abgeleitet, rund 15 bis 29 %).
Kippt auf b, wenn Hörproben mit vier Stimmen nicht von acht zu unterscheiden sind oder ein ganzes Stück zu lange lädt.

✅ **BO37 a** (Patrik S322): **Die Verstimmung je Stimme und Note ist normalverteilt mit 10 Cent Standardabweichung, einstellbar.** Grund: Damit wird der Teilton
so breit, wie Mattheij 2010 ihn an ersten Violinen misst ([Bericht](../modellierung/bogen-saite/recherche/2026-12-29_S322_streuung_streichergruppe.md)). Verworfen:
b (gleichverteilt ±12 Cent), c (14 Cent). Kippt auf b, wenn a in den Hörproben verstimmt klingt, auf c, wenn a zu dünn klingt.

✅ **BO38 a** (Patrik S322): **Die Einsätze streuen normalverteilt mit 40 ms um den Schlag, höchstens 100 ms davor oder danach. Der Ton des Ensembles beginnt dafür
100 ms früher.** Grund: Die Gruppe liegt im Mittel auf dem Schlag, gleich wie viele Stimmen sie hat. Verworfen: b (die früheste Stimme liegt auf dem Schlag). Kippt
auf b, wenn sich der Vorlauf an der Naht des Loops nicht sauber lösen lässt.

✅ **BO39 a** (Patrik S322): **Die Violinstimmen verteilen sich reihum auf die drei gemessenen Körper, jeder mit eigenem gestimmtem Bogenweg. Viola, Cello und
Kontrabass spielen alle Stimmen durch ihren einen Körper.** Grund: nutzt alles Gemessene und erfindet nichts. Verworfen: b (zufällig verschobene Moden je Stimme),
c (ein Körper auch an der Violine). Kippt auf b, wenn Viola, Cello oder Kontrabass nach einem vervielfachten Instrument klingen.

✅ **BO40 a** (Patrik S322, Skizze 36-9d): **Die Körper des Ensembles sind im Creator wählbar.** Am Kern steht die Gruppe *Section*
über *Playing*: *Players* 1–16, dazu die Streuung von Stimmung (0–30 Cent), Einsatz (0–80 ms), Rate (0–1,5 Hz) und Breite (0–40 %) des
Vibratos, alles Schieber, mit *Defaults*. Ein Spieler ist das Soloinstrument, die übrigen Regler sind dann grau. Der Kasten *Body* ist
eine Liste: je Körper die Auswahl, wie viele Spieler ihn haben, ob er abgestimmt ist, Entfernen und *+ Add body*; *Retune* stimmt nur,
was nicht mehr passt. Ab zwei Spielern teilen sie sich einen Akkord, nichts wird gebrochen, kein „!“. Verworfen: b (nur die Gruppe
*Section*, die Körper kommen aus der Datei). Kippt auf b, wenn Patrik Ensembles nie selbst zusammenstellt.

✅ **BO41 a** (Patrik S323, nach IK2-8 a): **Das gerechnete Instrument heißt `violin`; die heutige Sägezahn-Violine wird `synth_violin` („Synth Violin“), ihr Klang
bleibt.** Dazu `viola`, `cello`, `double_bass`. Ein Skript zieht die mitgelieferten Loops nach. Der MIDI-Import nimmt für „Violin“, „Viola“, „Cello“ und „Fiddle“ die
gerechneten. Verworfen: b (`bowed_violin` neben der alten `violin`). Kippt, wenn die Violine beim Hören durchfällt: Dann bleibt sie draußen, die alte behält ihren Namen.

✅ **BO42 a** (Patrik S323): **Die Gruppen heißen `violin_section`, `viola_section`, `cello_section`, `double_bass_section`** („Violin section“ …), je acht Spieler. Grund:
das Wort steht schon im Creator (BO40 a). Erste und zweite Violinen nehmen dieselbe Datei. Verworfen: b (`violins`, `violas` …, von `violin` nur um einen Buchstaben
verschieden). Kippt auf b, wenn die Titel in der Palette zu lang sind.

✅ **BO43 b** (Patrik S323, gegen die Empfehlung a): **`strings` wird `synth_strings` („Synth Strings“), der Klang bleibt; `upright_bass` und `pizzicato_violin` behalten
ihre Namen.** Grund: „Strings“ verspricht neben den Gruppen mehr, als drei Sägezähne halten. Das geht über IK2-8 a hinaus, das nur bei gleichem Namen umbenennt. Der
Name `strings` ist damit frei. Verworfen: a (`strings` unverändert).

✅ **BO44 a** (Patrik S323): **Auch Patriks eigene Loops werden nachgezogen, vorher geht eine Kopie ins Archiv.** Grund: Sie klingen dann wie vorher. Vorgelegt waren die vier
Dateien mit `violin`. Verworfen: b (unberührt lassen, der Klang ändert sich).

**Teilplan 36-10** (gebilligt, Patrik S323; Nummern fest):

| Nr. | Inhalt | Fertig, wenn |
|---|---|---|
| 36-10a | **erledigt 2026-12-29 (S323).** Umbenennen nach BO41 a und BO43 b: `violin` → `synth_violin`, `strings` → `synth_strings`; fünf mitgelieferte Loops und Patriks sieben (auch die drei, die nur `strings` nennen), Skripte, Katalog, MIDI-Tabelle, Übersetzung, Tests. Kopien der sieben: `E:\archive\LumiViz\entfernt\S323_36-10a_loops_vor_umbenennung` | Loop-Werte zeigen dieselben Zahlen, nur die Namen sind neu |
| 36-10b | **erledigt 2026-12-29 (S323).** Geschrieben von `test_LoopBow.cpp` (`LUMIVIZ_BOW_INSTRUMENTS_WRITE=1`) aus Vorlage und `werte/bow_path.json`, kein neues Stimmen. LP3 a hält: Spanne 8,0 / 6,9 / 12,8 LU (Violine / Viola / Cello, jede dritte Taste, Anschlagstufe −3); Pegel 1,2937 / 1,5997 / 2,9717. MIDI: 41 Violin, 42 Viola, 43 Cello, 111 Fiddle; Contrabass bleibt bei `synth_strings`. Bekannt (BO17 a): Leere Saiten klingen frei nach, die C-Saite des Cellos über 30 s (−21 dB nach 10 s); die nächste Note auf derselben Saite beendet es. Soloinstrumente `violin`, `viola`, `cello` mit Quellen, Bezug und Pegel; MIDI-Tabelle auf die neuen | Quellen- und Stimm-Wächter grün, Pegel auf ±1 LU; reißt LP3 a (15 LU), Zahlen vorlegen |
| 36-10c | **erledigt 2026-12-29 (S323).** Vom selben Fall geschrieben wie 36-10b, acht Spieler, kein neues Stimmen; jeder Körper der Violinen mit seinem eigenen Weg des Bogens. LP3 a hält: Spanne 9,8 / 6,0 / 10,3 LU (Violinen / Violen / Celli); Pegel 0,8186 / 1,1529 / 2,2733. MIDI: String Ensemble 1 und 2 nehmen je Stimme die höchste Gruppe, die alle ihre Noten spielt; verlässt die Stimme jede Gruppe, bleibt `synth_strings` (ebenso Tremolo Strings und die Synth Strings). Der Test führt vier Stimmen vom Import durch den Loop bis zu den Tönen. Größe `violin_section.lvinst` 1,8 MB (drei Körper), die anderen je 0,55 MB. Gruppen `violin_section` (drei Körper), `viola_section`, `cello_section`, je acht Spieler | wie 36-10b; der MIDI-Import und ein Loop spielen sie |
| 36-10d | **erledigt 2026-12-29 (S323), offen BO45 (Grenze der Lautheitsspanne).** Die Dateien liegen in `asset/loop/local/` (Instrumente, Körper, gestimmter Weg; ignoriert), das Programm liest sie von dort dazu, auch wenn das übrige Mitgelieferte neben der Exe liegt; Tests und Werkzeuge sehen sie nur mit `LUMIVIZ_LOCAL_INSTRUMENTS=1` und laufen deshalb auf jedem Rechner gleich. Der Fall `Instrument sources 36-10d` prüft, was Git verfolgt (Name und Inhalt), was `.gitignore` abweist und was `asset/Asset.cmake` mitgibt; ein Paket zum Weitergeben nennt die Instrumente als fehlend. Geschrieben von `test_LoopBow.cpp` (`LUMIVIZ_LOCAL_BASS_WRITE=1`, `LUMIVIZ_EXTRA_BODIES=<Ordner body>`), kein neues Stimmen. Spanne 18,5 (solo) und 18,8 LU (Gruppe), mit Tönen von 2 s 19,2 und 18,6: über LP3 a (15 LU), unter BO2 a (22 LU). Pegel 11,6829 / 7,7965 an der Probe der Art *Bass* (ab C2). MIDI-Import: Contrabass bleibt bei `synth_strings`. Kontrabass nur lokal: `double_bass`, `double_bass_section` mit ihrem Körper, über `.gitignore` und einen Test aus Repo und Paket gehalten | der Test wird rot, sobald eine der Dateien im Repo oder Paket landet |
| 36-10e | **erledigt 2026-12-29 (S323).** `make_modelled_loops.py` schreibt je Streichinstrument einen Loop der Nuancen: *Notes* (Lage, Stärke, Länge, in Takt 4 ein Arpeggio über die vier Saiten und ein Doppelgriff mit Expression, an der Gruppe drei Töne) und *Techniques* mit zwölf Spielweisen (Arco, Legato, Slide, Spiccato, Tremolo, Col legno, Pizzicato, Tasto, Ponticello, Dämpfer, Vibrato, Doppelgriff). `make_bow_loops.py` schreibt `bowed_strings_demo` (acht Takte, eigene Komposition: vier Takte solo, vier Takte Gruppen, ohne Kontrabass). Die zwei Loops des Kontrabasses liegen in `asset/loop/local/loops/` (`--local`, ignoriert). Der Fall `Modelled loops 36-10e` plant jede Note ohne Hindernis und misst jede Spielweise gegen *Arco*; die Gegenprobe *Arco* gegen *Arco* ist genau null. Lautstärke: `bowed_strings_demo` 0,8203, `cello` 0,6696, die übrigen 1. Col legno (*Open*) ist in diesen Loops an der Violine 32, an der Viola 26, am Cello 19 dB schwächer als *Arco* (Energie auf einen halben Takt). Loops: je Instrument einer mit den Spielweisen, dazu `bowed_strings_demo` für Solo und Gruppe; Lautstärke nach LV1 a | kein Loop über −1 dBFS, Loop-Werte nur mit neuen Zeilen |
| 36-10f | **erledigt 2026-12-29 (S323)** ([Bericht](../modellierung/bogen-saite/2026-12-29_S323_hoerliste_bogen.md)). 115 Klänge, 88 Punkte, davon 27 Paare gegen Aufnahmen (TinySOL, VSCO 2 CE); der Kontrabass als eigene Liste nur am Hörort. Befunde beim Nachmessen, offen: das Tremolo klang 13 bis 37 Cent zu tief (behoben mit BO48 a, [Bericht](../modellierung/bogen-saite/2026-12-29_S323_tremolo_tonhoehe.md); Cello F3 noch −17,5), *Tasto* und *Ponticello* ändern an F4 der Viola und F3 des Cellos wenig. Hörliste `bogen_36`: Lagen, Stärken und Spielweisen je Instrument, gegen Aufnahmen, wo die Lizenz es erlaubt | Prüfung der Liste ohne Fehler |
| 36-10g | **erledigt 2026-12-29 (S323).** Handbuch 1.230.0. Die Quellenliste nannte nur die Quellen der Instrumente, nicht die der Körper; damit fehlte der CNSM-Datensatz (CC BY 4.0), aus dem die drei Violinen stammen. Das Register `instrument_quellen.json` führt jetzt unter `bodies` je Körper seine Quellen (alle 13), `CREDITS.md` nennt sie unter *Resonating bodies*, der Fall `Instrument sources 36-10g` hält das fest. Die bekannten Abweichungen der Klasse stehen gesammelt im [README der Klasse](../modellierung/bogen-saite/README.md). Handbuch, Quellenliste, Berichte, betroffene Fälle unter beiden Compilern | alles grün oder als bekannte Abweichung benannt |

**Teilplan 36-9** (gebilligt, Patrik S322; Nummern fest):

| Nr. | Inhalt | Fertig, wenn |
|---|---|---|
| 36-9a | **erledigt 2026-12-29 (S322, `InstrumentCore` 0.32.0, `InstrumentModels` 0.77.0).** Kern: Vibratorate und Startphase je Stimme setzbar | ohne Angabe Bit für Bit wie vorher |
| 36-9b | **erledigt 2026-12-29 (S322, `InstrumentModels` 0.78.0, `bow/Section.hpp`; noch nicht in der Fabrik).** Am Ton der Violine, 12 Stimmen: Breite des Teiltons ohne Vibrato 32 / 38 Cent, mit 74 / 88 (bei −10 / −15 dB), Pegel der Gruppe wie ein Spieler (Summe / √N). Ensemble rechnen: N Stimmen streuen, Kräfte je Körper summieren (BO36 a, BO37 a). Vibrato je Stimme: Rate mit 0,55 Hz, Breite mit 3 Cent Standardabweichung, gekoppelt (Li u. a. 2017, vier Violinisten); Startphase zufällig (Annahme) | Streuung am Ton nachgemessen, eine Stimme gleich dem Soloinstrument |
| 36-9c | **erledigt 2026-12-29 (S322, `InstrumentCore` 0.33.0, `InstrumentModels` 0.79.0).** Einsatz nach BO38 a: jede Stimme als Ganzes verschoben, jenseits von 100 ms neu gezogen (Standardabweichung dadurch 37,8 ms); am Ton 0 ms neben dem Schlag, Breite 41 ms. Der Mischer spielt den Vorlauf über die Naht (`Sound::lead`); nur der allererste Schlag hat davor keinen Platz und blendet in 256 Frames ein. Körper nach BO39 a: *Levaggi* und *Klimke* in allen fünf Wegen gestimmt (`werte/bow_path.json`); bei gleicher Anschlagstufe −0,7 und −2,0 LU gegen *Stoppani* (Median, je Taste −4,8 bis +2,6), wie gemessen gelassen | Einsätze am Ton gemessen, Weg des Bogens je Körper gestimmt |
| 36-9d | **erledigt 2026-12-29 (S322, BO40 a; `InstrumentCore` 0.34.0, `InstrumentModels` 0.80.0, `AudioCore` 0.2.0).** Datei und Creator: Gruppe *Section* in der Tafel (nicht im Abdruck, nichts wird darauf gestimmt), `.lvinst` Fassung 26 mit `otherBodies` (je Körper nur seine eigenen Werte, `CoreType::perBody`), ein Bezug des Ausgangs für alle, gemessen mit einem Spieler. Der Vorlauf geht durch die App: `Voice::lead` in der Planung, der Spieler wartet um ihn früher, Freeze legt ihn in den Block `lvld` der WAV-Datei, Bounce in `lead` am Wave-Muster (`.lvloop` Fassung 27); der Export eines Clips beginnt weiter auf dem Schlag. `InstrumentTuneTool` stimmt alle Körper | zuerst die Skizze gebilligt, dann gebaut |
| 36-9e | **erledigt 2026-12-29 (S323)** ([Bericht](../modellierung/bogen-saite/2026-12-29_S323_ensemble_hoerproben_ladezeit.md)). Hörliste `ensemble_36` (34 Klänge, 30 Punkte), Ladezeit, Doku. Eine Minute Musik in vier Gruppen zu acht Stimmen ist nach 13 s fertig gerechnet und beginnt nach unter 1 s: Die Ladezeit kippt BO36 a nicht. Ob vier Stimmen wie acht klingen, entscheidet das Hören | Kipppunkte von BO36 a geprüft |

**Teilplan 36-8** (gebilligt, Patrik S321; Nummern fest):

| Nr. | Inhalt | fertig, wenn |
|---|---|---|
| 36-8a | Herleitung und Zahlen der Spielweisen: Spiccato, Tremolo, Col legno, Pizzicato, Dämpfer, *Tasto*, *Ponticello*; was Quellen tragen, was *Open* bleibt; Pegel gegen 36-2 | **erledigt 2026-12-28 (S321), BO29 a bis BO32 a** ([Bericht](../modellierung/bogen-saite/2026-12-28_S321_spielweisen_werte.md)) |
| 36-8b | Kern: Ketten (*Legato*, *Slide*) in einem Strich, Auftrag mit Spielweise und Richtung | **gebaut 2026-12-28 (S321)** ([Bericht](../modellierung/bogen-saite/2026-12-28_S321_gebundene_noten.md)): Helmholtz nach 1080 von 1082 Übergängen, Rechenzeit höchstens 3,0 %; bei großen Sprüngen im *Legato* fällt der Pegel kurz ab |
| 36-8c | Kern: *Tasto* und *Ponticello* (Bogenkraft neu gestimmt), Dämpfer am Steg | **gebaut 2026-12-28 (S321), BO33 a, BO34 a** ([Bericht](../modellierung/bogen-saite/2026-12-28_S321_tasto_ponticello.md)): *Tasto* und Dämpfer halten im Wächter an 96 bis 100 % der Töne |
| 36-8d | Kern: Pizzicato, Spiccato, Tremolo, Col legno | **gebaut 2026-12-28 (S321)** ([Bericht](../modellierung/bogen-saite/2026-12-28_S321_vier_spielweisen.md)): Spiccato je Taste gestimmt (BO29 a), an Cello und Kontrabass leiser als das Ziel, weil die Bogenkraft begrenzt (BO35 a) |
| 36-8e | App: Körper am Steg für diesen Kern, Saitensatz ohne Bünde, Planung der Striche, Doppelgriff und Brechung (BO28 a), Felder in der `.lvloop` | **gebaut 2026-12-28 (S321)**, Einzelheiten unter der Tabelle: Töne der App Abtastwert für Abtastwert gleich dem Kern, Datei hin und zurück |
| 36-8f | Editor nach BO26 a und BO27 a | **gebaut 2026-12-28 (S321)**, Einzelheiten unter der Tabelle: je Spielweise ein Fall durch den Editor, Bild |
| 36-8g | Creator: *Playing*, *Body*, *Play as*; der Stimmer bekommt den Körper | **gebaut 2026-12-28 (S321)**, Einzelheiten unter der Tabelle: Fälle durch den Creator, Bild, Handbuch 1.224.0 |

**36-8e, gebaut** (`loop/BowPlan`, `InstrumentInfo::bow`, `jobAtBridge`; Tests `test_LoopBow`):

- **Auskunft:** Ein Instrument mit gestrichener Saite nennt seine Saiten ohne Bünde (`BowInfo`). `strings` der `.lvinst` bleibt leer, darum gibt es weder Tabs noch
  Griffbilder, *Strum* oder Kapodaster; Sustain und Sostenuto trägt es nicht. Geplant wird je Vorkommen wie am Blech, ein gebundener Zug ist ein Ton.
- **Saite:** die an der Note gesetzte, wenn sie den Ton spielt, sonst die höchste freie, wie der Kern sie wählt; bei Vibrato oder Pitch eine gegriffene vor der leeren.
  Die nächste Note auf derselben Saite beendet das Nachklingen der vorigen.
- **Strich (BO27 a):** jeder Einsatz ein Strich, abwechselnd ab und auf, am Anfang des Musters ab; eine gesetzte Richtung gilt, und der Wechsel zählt von ihr weiter.
  Pizzicato nimmt keinen Strich.
- **Bindung:** *Legato* und *Slide* nur zwischen zwei *Arco*-Noten, die eine gemeinsame Saite haben; sonst beginnt ein neuer Strich.
- **Doppelgriff und Brechung (BO28 a):** zwei Noten auf Nachbarsaiten zugleich; drei als 1 + 2, vier als 2 + 2, die hohen 120 ms später, höchstens nach der halben Dauer
  der kürzesten Note. Beide Hälften liegen unter einem Strich. Die 120 ms sind gesetzt (*Open*).
- **Was nicht geht** klingt trotzdem und trägt seinen Grund (`BowObstacle`): keine Saite spielt den Ton, alle passenden Saiten belegt, mehr als zwei oder nicht benachbarte Saiten,
  Bindung über eine andere Spielweise, ohne gemeinsame Saite oder aus einer verlassenen tiefen Note. Das „!“ dazu zeichnet 36-8f. Nur ein Ton außerhalb des Umfangs bleibt still.
- **Nicht geprüft:** ob die Hand einen Doppelgriff erreicht. Es gibt keine Quelle zur Spanne; die Wahl der Saiten bevorzugt nur nahe Lagen.
- **`.lvloop` Fassung 26:** an der Note Spiccato 2048, Tremolo 4096, Col legno 8192, Pizzicato 16384 (ohne: *Arco*), Strich ab 32768, auf 65536 (ohne: abwechselnd).
- **Noch keine mitgelieferte `.lvinst`** mit diesem Kern; die Tests bauen Violine, Viola und Cello aus den Vorlagen.

**36-8f, gebaut** (`NoteGrid::setBow`, `src/loop/InstrumentEditorBow.cpp`; Tests `test_LoopBow`, Bild mit `LUMIVIZ_EDITOR_BOW_IMAGE`):

- **Spur *Bow*** am Ort von *Strum*, abschaltbar in der Zeile *Lanes*: je Strich ⊓ oder V und eine Linie über seine Dauer, Tremolo als Zickzack, Pizzicato ohne Strich.
  Von selbst gesetzte Striche sind grau, vom Nutzer gesetzte blau mit Punkt. Ein Klick wechselt *Alternate*, *Down*, *Up*; bei einem Doppelgriff für beide Noten.
- **An der Note:** Nummer der Saite (1 = höchste, mit Stecknadel, wenn gesetzt), *Sp*, *Tr*, *CL*, *Pz*, *SL*; Legato als Bogen, Slide als Linie; die hohen Noten eines gebrochenen
  Akkords beginnen sichtbar später. Ein rotes „!“ mit Grund im Tooltip, wo etwas so nicht geht (BO28 a).
- **Menü** *Bowing*, *Bind to previous*, *Stroke*, *String*; Tasten L, S, P. Die Tooltips zum Strich sagen, dass Ab- und Aufstrich noch nicht verschieden klingen (BO27 a).
- **Bogenwechsel in der Note:** ein senkrechter Strich in der Note und zwei Striche in der Spur. Der Kern sagt die Stellen vorher (`CoreType::bowTurnsFrom`, `BowRun::plannedTurns`);
  gespielt wird der Wechsel etwas später, weil der Bogen bremst. **Folge für die Planung:** Der nächste Strich zählt von der Richtung weiter, in der der Bogen zuletzt ging,
  sonst stünden zwei gleiche Striche hintereinander. Das ändert gegen 36-8e nur das Vorzeichen des Tons nach einer solchen Note.
- **`contact` und `mute`** zeigen ihre Stufen als *Tasto*, *Ord.*, *Pont.* und *Open*, *Mute*.
- **Grenze:** Der Editor rechnet die Wechsel mit dem Tempo des Loops und ohne die Expression am Clip; unter einer Tempo-Spur oder mit einer solchen Kurve weicht die Anzeige vom Klang ab.

**36-8g, gebaut** (`CoreView`, `InstrumentCreator`; Tests `test_LoopBow`, Bild mit `LUMIVIZ_CREATOR_BOW_IMAGE`):

- **Gruppe *Playing*** oben und als einzige stellbar (`ParameterTable::onlyAdjustable`), mit *Defaults*: Bogenlänge, *Slide* je Halbton, Abstand *Tasto* und *Ponticello*, Masse des
  Dämpfers, Anteil des *Spiccato* an der Saite, Tremolo, Vibrato. Die übrigen Gruppen sind zu und nur zum Ansehen. Vorgabe ist der Wert des eigenen Instruments, nicht der
  der Violine (`CoreType::defaultFrom`, erkannt an den leeren Saiten).
- **Gegen die Skizze:** Die Abstände stehen als Anteil der Saite in Prozent statt in mm und die Berührung des *Spiccato* als Anteil des Schwungs statt in ms, weil der Kern so rechnet und
  die Länge je Ton eine andere ist.
- **Gestimmt gegen stellbar:** Bogenlänge, *Slide*, *Ponticello*, Tremolo und Vibrato wirken sofort. *Tasto*, Dämpfer und *Spiccato* machen nur ihre eigenen gestimmten Wege alt; *Retune* rechnet nur diese.
- ***Body*:** Ein anderer Körper setzt seine Prüfzahl (`CoreType::setBody`), alles Gestimmte gilt dann als alt, und *Retune* steht auch im Kasten *Body*. Zurück auf den alten Körper passt es wieder.
- **Stimmer:** *Retune* und `InstrumentTuneTool` geben den Körper der Schicht mit. Fehlt seine Datei, wird nicht am starren Steg gestimmt, sondern abgebrochen.
- ***Play as*:** *Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato*, *Legato*, *Slide*. Die gebundenen kommen einen Ganzton von unten; auf den zwei tiefsten Tönen von oben.
- **Grenze:** Ändert sich eine Körperdatei bei gleichem Namen, merkt es der Creator erst bei *Retune*; `InstrumentTuneTool --check` meldet es.

✅ **BO25-1 a** (Patrik S320), gebaut in S321: **`violin_levaggi` und `violin_klimke` bekommen je ihre eigene Berichtigung der Abstrahlung gegen dasselbe Soll wie
`violin_stoppani`.** Verworfen: b (die Werte von Stoppani), c (unverändert). Kippt auf c, wenn die drei Violinen im Ensemble zu ähnlich klingen. Zahlen:
[Bericht](../modellierung/bogen-saite/2026-12-28_S319_abstrahlung_je_band.md) §7.

✅ **BO25 a** (Patrik S319), gebaut in S320 (gemessen 28 von 48 Gruppen, 5 von 12 Reihen): **Die Abstrahlung folgt der Mitte der Sammlungen im ff, mit der gerechneten Stegkraft statt der
geschätzten Ecke; Violine und Viola ab 350 Hz, der Kontrabass über alle Bänder, das Cello bleibt nach BO14 a.** Ändert die Abstrahlung aus BO12 a,
BO12-2 a, BO15 a und BO16 a. Geschätzt halten damit 34 statt 11 von 48 Gruppen BO3 a, bei gleich vielen Reihen in BO2 a (5 von 12). Verworfen: b
(Kontrabass erst ab 350 Hz: 28 und 6), c (nur reflexionsarme Aufnahmen: 30 und 5), d (erst die Aufnahmen der TU Berlin laden). Kippt auf c, wenn die TU
Berlin auch an Viola oder Kontrabass Iowa bestätigt, auf b, wenn einzelne tiefe Basstöne herausstechen. Zahlen:
[Bericht](../modellierung/bogen-saite/2026-12-28_S319_abstrahlung_je_band.md).

✅ **BO24 a** (Patrik S319): **Die Kraftgrenzen bleiben: Cello 4 N, Kontrabass 8 N.** Die 8 N sind eine bekannte Annahme, die Dynamik des
Kontrabasses unter 14 LU eine bekannte Abweichung; nichts neu gestimmt. Verworfen: b (5 und 10 N), c (6 und 12 N); mehr Kraft ändert die Zielgrößen
wenig. Grund: 4 N ist die einzige an einem Cellisten gemessene Kraft; am Kontrabass gibt es nur die Bogenmasse als Anhalt (zwei- bis dreimal die
Violine, übertragen 6 bis 9 N). Kippt, wenn eine Messung am Kontrabass mehr als 8 N oder am Cello mehr als 4 N zeigt, oder wenn das ff beim Hören
zu schwach wirkt. Zahlen: [Bericht](../modellierung/bogen-saite/2026-12-28_S319_kern_bowedstring.md) §5b.

✅ **BO23 a** (Patrik S319, der Kipppunkt von BO18 a war erreicht): **Die Kraftgrenzen von Cello und Kontrabass werden zuerst recherchiert, bis
dahin bleiben 4 und 8 N.** Verworfen: b (6 und 12 N als Annahme). Die Recherche ist da
([bs24](../modellierung/bogen-saite/recherche/2026-12-28_S319_bogenkraft_werkbank_bs24.md)): Cello schwach belegt (4 N Spitze, 5 N Maschine), Kontrabass
keine Zahl; daraus BO24 a. Zahlen zu beiden:
[Bericht](../modellierung/bogen-saite/2026-12-28_S319_kern_bowedstring.md) §5 bis §5b.

✅ **BO1 a** (Patrik S311): **Kein Umzug Bit für Bit.** Der Kern `bowedString` entsteht in 36-7 aus den Ergebnissen von 36-3 bis
36-6; die Vorlage bleibt bis 36-12 als Vergleich in den Proben. Grund: ein Umzug schriebe ein Verhalten fest, das in 53 % der
Töne falsch ist, und Saite, Verlust, Bogenkraft und Ausgang werden ersetzt; die Reibung ist mit den gestrichenen Stäben schon
in LumiViz. Verworfen: b (erst der Umzug mit Prüfsummen, Stimmer und Weg der App). Kippt auf b, wenn Patrik früh etwas
Spielbares im Programm haben will, auch wenn es noch falsch klingt.

## 7. Changelog

| Version | Datum | Änderung |
|---|---|---|
| 0.26.0 | 2026-11-12 | Session 194. §6: PD1 a (Gruppe *Pedals* mit 34k-7 statt 34k-2; Zeilen 34k-2 und 34k-7). |
| 0.27.0 | 2026-11-12 | Session 195. §6: Haltepunkt 34k-4 mit KQ1 a bis KQ5 a (Vorbild und Weg des Körpers je Instrument; Harfe 46 Saiten nach Bell 1988; Gitarre mit Modalfit als drittem Weg zu GZ4 a); Haltepunkt 34k-5 mit KQ6 a (Ersatz-Bauplan für Cembalo, Laute, Oud; erster Fall Oud); erster Fall verfehlt, KQ7 a (Löcher in `InstrumentBody`, dann Oud neu). |
| 0.85.0 | 2026-11-23 | Session 216. §6: KQ68 a (Schale der Harfe als elastisches Bauteil, zuerst als Probe), KQ69 a (gegenseitige Belastung der Öffnungen bleibt Probe bis KQ68). |
| 0.90.0 | 2026-11-26 | Session 222. §6: ZB1 a (Rechenfassung 1 geht mit dem Umstieg in 34k-7d-4), ZU1 a (Quelle des Zupfs je Note genau aus der Frequenzantwort), ZW1 a (Zupfstelle 16 cm fest vom Steg für Gitarre, Laute, Oud); Schnittfolge 34k-7d-1 bis -6. |
| 0.138.0 | 2026-12-06 | Session 246. §6: Teilplan 34m (34m-1 bis 34m-11) nach den Befunden S245 und S246 an der IC-Vorlage der Klasse 7; LR2 a (modaler Resonator für das Alphorn), LR3 a (Bohrung nach den Quellen gestreckt), LR4 a (nur Naturtöne), LR5 a (Lippen mit Quelle, Posaune nach Mattéoli u. a. 2021), LR6 a (Weg der Expression am Haltepunkt in 34m-6); Zeile 34m. |
| 0.139.0 | 2026-12-06 | Session 247. §6: 34m-1 erledigt (Beleg aus der Vorlage, `werte/blech_ic.txt`, Journal J91); Zeile 34m in Arbeit. |
| 0.140.0 | 2026-12-06 | Session 247. §6: 34m-2 erledigt (Kern `lipReed` Bit für Bit, Journal J92). |
| 0.193.0 | 2026-12-26 | Session 311 (Opus 5.6). §6b: Funde der Werkbank-Berichte bs21, bs22, bs23, bg21. |
| 0.194.0 | 2026-12-26 | Session 311 (Opus 5.6). §6b: 36-1 erledigt; 36-2 gemessen, Schwellen BO2 bis BO5 vorgelegt. |
| 0.195.0 | 2026-12-26 | Session 311 (Opus 5.6). §6b: BO2 a bis BO5 a, 36-2 erledigt; Gegenprobe an der TU-Schallleistung, BO3-1 a. |
| 0.256.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-8c erledigt. |
| 0.257.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-8d erledigt; offen RO26 (Luftfluss von Klarinette und Altsaxophon). |
| 0.258.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-8e erledigt; offen RO27 (*Spread* an den Rohrblättern). |
| 0.281.0 | 2027-01-02 | Session 331 (Opus 5.6). §6b: 38-10 erledigt, Mozart KV 285. |
| 0.280.0 | 2027-01-02 | Session 331 (Opus 5.6). §6b: FL44 a, FL45 a; 38-9a erledigt (Tonbeginn der Flöten), 38-10 in Arbeit. |
| 0.279.0 | 2027-01-02 | Session 331 (Opus 5.6). §6b: 38-9 erledigt, vier Instrumente der Klasse 9; FL39 a bis FL42 a. |
| 0.278.0 | 2027-01-01 | Session 331 (Opus 5.6). §6b: 38-8 erledigt, Spielweisen der Flöten und der Orgel in Kern und App; FL34 a bis FL38 a. |
| 0.277.0 | 2027-01-01 | Session 331 (Opus 5.6). §6b: 38-7 erledigt, der Kern `jetPipe` mit Stimmer und Wächtern; FL30 a bis FL33 a. |
| 0.276.0 | 2027-01-01 | Session 331 (Opus 5.6). §6b: 38-6 als Probe gerechnet (Geräusch, Ansatz, Schwankung), FL27 a bis FL32 a; 38-4 und 38-6 erledigt, 38-7 begonnen. |
| 0.275.0 | 2027-01-01 | Session 330 (Opus 5.6). §6b: TU-Aufnahmen der Querflöte gemessen, Kipppunkt von FL22 a greift; FL24 a; 38-5 erledigt, FL25 a, FL26 a. |
| 0.274.0 | 2027-01-01 | Session 329 (Fable 5.2). §6b: Ursache der Klangfarbe, FL21 a bis FL23 a; 38-4 weiter in Arbeit (Ziele an den TU-Aufnahmen). |
| 0.273.0 | 2027-01-01 | Session 328 (Opus 5.6). §6b: FL16 a, FL17 a, FL18 a, 38-3 erledigt; FL19 a, FL20 a; 38-4 in Arbeit, Ursache der Klangfarbe offen. |
| 0.272.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: 38-3 gerechnet, offen FL16, FL17. |
| 0.271.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL14 a, FL15 a, 38-2 erledigt. |
| 0.270.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: 38-2 gebaut, offen FL14, FL15; FL7 a und FL9 a nach dem Bericht lr21 berichtigt. |
| 0.269.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL10 a bis FL13 a, 38-1 erledigt. |
| 0.268.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL8 a, FL9 a; 38-1 gemessen, offen FL10 bis FL13 (Schwellen). |
| 0.267.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL4-1 a, FL6 a (Teilplan 38 gebilligt), FL7 a (Horn vor KV 550). |
| 0.266.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL4 a, FL5 a, Teilplan 38 vorgelegt; offen FL6 (Teilplan), FL7 (Horn für KV 550). |
| 0.265.0 | 2027-01-01 | Session 327 (Opus 5.6). §6b: FL3 a, Aufträge ls21 und ls22 gegengelesen; offen FL4, FL5. |
| 0.264.0 | 2026-12-31 | Session 327 (Opus 5.6). §6b: FL1 a, FL2 a; Querflöte baubar belegt, Fenster der Blockflöte berechenbar. |
| 0.263.0 | 2026-12-31 | Session 327 (Opus 5.6). §6b: Stufe 38 begonnen, Berichte ls01 und ls11 abgeholt und gegengelesen; Zeile der Stufe 37 auf erledigt. |
| 0.262.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-11 und damit Stufe 37 erledigt; RO26 a, RO27 a, RO33 a; nächster Schritt Stufe 38. |
| 0.261.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: RO31 a, RO32 a, 37-10 erledigt. |
| 0.260.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: RO28 a bis RO30 a, 37-9 erledigt. |
| 0.259.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-8f und damit 37-8 erledigt. |
| 0.255.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-8b erledigt, RO25 a gemessen. |
| 0.254.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: RO22 a bis RO25 a, Schnittfolge 37-8, 37-8a erledigt. |
| 0.253.0 | 2026-12-31 | Session 326 (Opus 5.6). §6b: 37-7f und 37-7g und damit 37-7 erledigt. |
| 0.252.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: 37-7e erledigt. |
| 0.251.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: 37-7d erledigt, RO21 a. |
| 0.250.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: 37-7c erledigt, RO21 offen. |
| 0.249.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: 37-7b gebaut, RO20 a (96 kHz statt 48, löst RO18 a ab). |
| 0.248.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: RO17 a bis RO19 a, 37-7a erledigt. |
| 0.247.0 | 2026-12-30 | Session 326 (Opus 5.6). §6b: RO16 a, 37-6 erledigt. |
| 0.246.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: RO14 a, RO15 a, 37-5 erledigt. |
| 0.245.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: RO13 a, 37-4 erledigt. |
| 0.244.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: 37-4 gerechnet, Haltepunkt Bauart mit RO13. |
| 0.243.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: RO10 a, RO11 a, RO11-1 a, RO12 a, 37-3 erledigt. |
| 0.242.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: 37-3 gerechnet, Haltepunkt Bohrungen mit RO10 bis RO12. |
| 0.241.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: 37-2 erledigt; 37-3 übernimmt Nebenlöcher und Dämpfung des Fagotts. |
| 0.240.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: RO6 a bis RO9 a, 37-1 erledigt. |
| 0.239.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: RO5 a; 37-1 gemessen, Schwellen RO6 bis RO9 vorgelegt. |
| 0.238.0 | 2026-12-30 | Session 325 (Opus 5.6). §6b: rb21 und rb22 abgeholt und gegengelesen (RO2 a), Bohrungen von Oboe und Fagott belegt; RO3 a (Messungen geladen); Teilplan 37 gebilligt (RO4 a). |
| 0.237.0 | 2026-12-30 | Session 324 (Opus 5.6). §6b: Stufe 37 begonnen, Berichte rb01 und rb11 abgeholt und gegengelesen; RO1 a (erst laden, dann Aufträge). |
| 0.236.0 | 2026-12-30 | Session 323 (Opus 5.6). §6b: 36-11 und 36-12 erledigt, damit Stufe 36; Vorlage der Klasse 3 archiviert, IC-Hörliste 03 abgelöst. Nächster Schritt Stufe 37 (Rohrblatt). |
| 0.235.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: BO52 a, Tempi von KV 525. |
| 0.234.0 | 2026-12-29 | Session 323 (Opus 5.6). §6: 36-11, Sätze 2 bis 4 von KV 525 gebaut. |
| 0.233.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: BO49 a bis BO51 a, 36-11 mit dem 1. Satz KV 525 begonnen; *Carmen* bei Stufe 40 vorgemerkt. |
| 0.232.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: BO48 a gebaut (Tremolo). |
| 0.231.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: Ursache des zu tiefen Tremolos belegt, BO48 offen. |
| 0.230.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10g erledigt, damit 36-10; Quellen der Körper im Register. |
| 0.229.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10f (Hörliste `bogen_36`) erledigt. |
| 0.228.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10e (Loops der Streichinstrumente) erledigt. |
| 0.227.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10d (Kontrabass nur lokal) erledigt, BO45 offen. |
| 0.226.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10c (Gruppen für Violine, Viola, Cello) erledigt. |
| 0.225.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-10b (Violine, Viola, Cello) erledigt. |
| 0.224.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: Teilplan 36-10a bis 36-10g gebilligt; 36-10a (Umbenennen) erledigt. |
| 0.223.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: BO41 a, BO42 a, BO43 b, BO44 a (Namen der Streichinstrumente). |
| 0.222.0 | 2026-12-29 | Session 323 (Opus 5.6). §6b: 36-9e erledigt (Hörliste `ensemble_36`, Ladezeit), damit 36-9; das Hören steht aus. |
| 0.221.0 | 2026-12-29 | Session 322 (Opus 5.6). §6b: BO40 a, 36-9d gebaut (Gruppe *Section*, mehrere Körper, Vorlauf durch Spieler, Freeze und Bounce). |
| 0.220.0 | 2026-12-29 | Session 322 (Opus 5.6). §6b: 36-9 begonnen, Rechenzeit für acht Stimmen gemessen, BO36 a bis BO39 a, Teilplan 36-9a bis 36-9e, 36-9a bis 36-9c gebaut. |
| 0.219.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: 36-8g gebaut (Creator: *Playing*, *Body*, *Play as*; Stimmer mit Körper), damit 36-8 erledigt. |
| 0.218.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: 36-8f gebaut (Editor: Spur *Bow*, Zeichen an den Noten, Menü, Tasten; Bogenwechsel in der Note). |
| 0.217.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: 36-8e gebaut (App: Körper am Steg, Saiten ohne Bünde, Striche, Doppelgriff, Brechung, `.lvloop` Fassung 26). |
| 0.216.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: 36-8d gebaut (Spiccato, Tremolo, Pizzicato, Col legno), BO35 a. |
| 0.215.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: BO33 a (Cello-Datensatz geladen und gemessen, BO30 a bestätigt), BO34 a (*Ponticello* mit doppelter Kraft), 36-8c gebaut. |
| 0.214.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: 36-8a erledigt (BO29 a bis BO32 a), 36-8b gebaut (gebundene Noten im Kern `bowedString`). Der Kipppunkt von BO32 a ist erreicht, der Datensatz ist nicht geladen. |
| 0.213.0 | 2026-12-28 | Session 321 (Opus 5.6). §6b: BO25-1 a gebaut (`violin_levaggi`, `violin_klimke` mit eigener Berichtigung); BO26 a bis BO28 a (Skizze zu 36-8, Strichrichtung, Mehrklänge), Teilplan 36-8 gebilligt. |
| 0.212.0 | 2026-12-28 | Session 320 (Opus 5.6). §6b: BO25 a gebaut (Körper von Violine, Viola, Kontrabass), am Klang gemessen; BO25-1 a entschieden (die zwei anderen Violinen). |
| 0.211.0 | 2026-12-28 | Session 319 (Opus 5.6). §6b: BO25 a (Abstrahlung der Körper nach der Mitte der Sammlungen), noch nicht gebaut. |
| 0.210.0 | 2026-12-28 | Session 319 (Opus 5.6). §6b: BO22 a (Kraft je Stärke, neu gestimmt), BO23 a (Kraftgrenzen zuerst recherchieren), Bericht bs24 abgelegt und gegengelesen, BO24 a (Kraftgrenzen bleiben). |
| 0.209.0 | 2026-12-28 | Session 319 (Opus 5.6). §6b: 36-7 gebaut (Kern `bowedString`, Stimmer, Wächter, Messfall); Rechenzeit und Raten halten, Klangfarbe (BO3 a) und Dynamik des Kontrabasses nicht. |
| 0.208.0 | 2026-12-28 | Session 319 (Opus 5.6). §6b: BO19 a, BO20 a, BO21 a (Ansatz, größte Stärke, Bogenwechsel), 36-6 erledigt. |
| 0.207.0 | 2026-12-28 | Session 318 (Fable 5.2). §6b: BO18 a, Weg der Stärke am Bogen (36-6, Haltepunkt). |
| 0.206.0 | 2026-12-28 | Session 317 (Opus 5.6). §6b: BO17 a, Verlust am Finger an gegriffenen Tönen, gebaut. |
| 0.205.0 | 2026-12-28 | Session 317 (Opus 5.6). §6b: BO16 a, Körper des Kontrabasses gebaut, wegen der Lizenz nicht im Repo. |
| 0.204.0 | 2026-12-28 | Session 317 (Opus 5.6). §6b: BO15 a, Körper der Viola gebaut. |
| 0.203.0 | 2026-12-28 | Session 317 (Opus 5.6). §6b: BO14 a (Abstrahlung des Cellos nach Iowa im ff), Körper des Cellos gebaut; BO12-2 a ersetzt BO12-1 a (Violinen über 4 kHz). |
| 0.202.0 | 2026-12-27 | Session 316 (Opus 5.6). §6b: BO13 a (Körper des Cellos nach Mansour 2016), das Merkmal „Wolfton an F3“ in 36-5 ersetzt. |
| 0.201.0 | 2026-12-27 | Session 315 (Opus 5.6). §6b: BO11 a, BO12 a, BO12-1 a, 36-5 in Arbeit (Körper der drei Violinen gebaut). |
| 0.200.0 | 2026-12-27 | Session 314 (Opus 5.6). §6b: BO10 a (Saite als Moden), 36-4 erledigt. |
| 0.199.0 | 2026-12-27 | Session 314 (Opus 5.6). §6b: 36-4 — Umlauf-Filter aller 16 Saiten fertig (Kontrabass E Grad 5, sonst Grad 4), zwei Fehler im Entwurf behoben. |
| 0.198.0 | 2026-12-27 | Session 314 (Opus 5.6). §6b: BO9 a (Umfang der 16 Saiten), Grad der Reihen im Umlauf-Entwurf wählbar. |
| 0.197.0 | 2026-12-27 | Session 313 (Opus 5.6). §6b: 36-4 begonnen (BO7 a, BO8 a, Werte der 16 Saiten, Umlauf-Filter an Streichersaiten geprüft). |
| 0.196.0 | 2026-12-26 | Session 312 (Fable 5.2). §6b: 36-3 erledigt (Prüfstand der gestrichenen Saite), BO6 a (Reibung thermisch-elastoplastisch), Funde für 36-4 und 36-5. |
| 0.192.0 | 2026-12-26 | Session 311 (Opus 5.6). §6b neu: FK5-1 a (Reihenfolge der fünf Klassen, Stufen 36 bis 40), FK5-2 a (Umfang je Stufe), Teilplan 36 (Bogen und Saite), BO1 a (kein Umzug der Vorlage). |
| 0.191.0 | 2026-12-22 | Session 304 (Opus 5.6). §5: Register des Cembalos in Körper und Kern gebaut, Messung am Hörort; Oberfläche nach gebilligter Skizze gebaut (SK-RG1 a), `.lvloop` Fassung 25. |
| 0.190.0 | 2026-12-22 | Session 304 (Opus 5.6). §5: RG1 a bis RG3 a — Register des Cembalos als Schalter über der Zeit, zwei Manuale mit Koppel, Kraft und Zupfpunkt des 4′. |
| 0.189.0 | 2026-12-21 | Session 299 (Opus 5.5). §6: 34l erledigt, damit Stufe 34 — Teilplan TP34 a (34l-1 bis -6), VS1 a (eng statt voll: der volle Lauf von S298 lief auf demselben Code). |
| 0.188.0 | 2026-12-20 | Session 298 (Opus 5.5). §6: 34m-11 erledigt, damit 34m — voller Lauf mit `LUMIVIZ_GANZE_STUECKE=1` 2145 / 2145 unter Release-clang und Testing-MSVC (MSVC: „Loop Panel 29d“ im Lauf rot, zeitabhängig seit S276, allein grün). Nächster Schritt 34l. |
| 0.187.0 | 2026-12-20 | Session 298 (Opus 5.5). §6: 34m-11 in Arbeit — Bericht der Klasse 7, Modul-Doku, Quellpakete, IC-Vorlage und Stimmwerkzeug archiviert; KD1 a (Lautstärke zweier eigener Loops); offen der volle Lauf unter beiden Compilern. |
| 0.186.0 | 2026-12-20 | Session 297 (Opus 5.5). §6: 34m-10h-5 und -6 und damit 34m-10h erledigt — Bindebögen von Arban, Guilmant und Kühreihen; BH4 a (Ventile 10 ms), KH7 a (Kühreihen nach Silben), RZ9 a (Posaune mit laufendem Zug bis 5,1 %). Nächster Schritt 34m-11. |
| 0.185.0 | 2026-12-20 | Session 296 (Opus 5.5). §6: XB2 a, 34m-10h-4 gebaut (gebundene Noten im Instrument-Editor, *Bound notes* im Creator); XB1 a gebaut (*Expression* an Blech und Zunge im Ton, auf der Stufe in dB; *breath* unter 1 ebenso, ändert AT3-2 a). Klangfassung 8. Nächster Schritt 34m-10h-5. |
| 0.184.0 | 2026-12-20 | Session 295 (Opus 5.5). §6: 34m-10h-3 gebaut — die App plant Ketten geblasener Noten (`bindungenImMuster`, `toeneImClip`), Lunge, Atemzeichen und Streuung darüber, Artikulation *Soft tongue* (512), `.lvloop` Fassung 24, Klangfassung 7. Befund: die Spur *Expression* erreicht geblasene Kerne nur als Pegel. Nächster Schritt 34m-10h-4 (Skizze). |
| 0.183.0 | 2026-12-20 | Session 295 (Opus 5.5). §6: 34m-10h-2 gebaut — der Kern liest *Legato*, *Soft tongue* (`Bindung::Weich`) und *Slide* nach BH1 a bis BH3 a. Nächster Schritt 34m-10h-3 (App). |
| 0.182.0 | 2026-12-20 | Session 295 (Opus 5.5). §6: 34m-10h-1 gebaut — Blasdruck, Stufe und Schub je Glied der Kette, Ventile 20 ms, Zug mit der Zeit der Hand; die 87 Paare der Herleitung halten jede Schwelle. Nächster Schritt 34m-10h-2. |
| 0.181.0 | 2026-12-20 | Session 294 (Fable 5.2). §6: LL1 a (die Zahl der Linie *lip* bleibt Cent der Lippe), LL2 a (Pegel der hohen Teiltöne bis 1,4 / 0,6 dB, ändert SS1-1 a); 34m-10h hergeleitet (Teilplan 34m-10h-1 bis -6 in der Herleitung), BH1 a (*Legato* ohne Zunge, neue Artikulation *Soft tongue*, Stoß der Posaune von selbst), BH2 a (Lippe springt), BH3 a (*Slide* an fester Bohrung = Lippenglissando). |
| 0.180.0 | 2026-12-20 | Session 293 (Opus 5.5). §6: 34m-10g-3 und damit 34m-10g erledigt — Rechenfassung 4 in Tafel, Vorlagen und den drei Instrumenten, Alphorn 3,400 m, Naturtöne 2–18, Schwankung neu gestellt; vorgelegt LL1 (Linie *lip*), LL2 (Grenze nach SS1-1 a); nächster Schritt 34m-10h. |
| 0.179.0 | 2026-12-19 | Session 292 (Opus 5.5). §6: 34m-10g-2d erledigt — NG1 a (Gesetz für a₂: 155 Hz, rund in 1,1, ändert LQ1 a), NG2 a (Zugregel des Stimmers); Deckel 25 kPa und Register gebaut; nächster Schritt 34m-10g-3. |
| 0.178.0 | 2026-12-18 | Session 291 (Fable 5.2). §6: 34m-10g-2e erledigt — Ursache gemessen (Ton an der Spitze der Impedanz, Kessel gesättigt), LQ1 a (a₂ als Gesetz über der Lippenfrequenz, 1,1 · (f_L / 185 Hz)², höchstens 1,1; ändert LW1 a), LQ2 a (Fluss als Bereich aus Boutin u. a. 2015 und Fréours bequemer Stärke; präzisiert BF3 a); Zeile 2d um das Nachstellen des Gesetzes ergänzt. |
| 0.177.0 | 2026-12-18 | Session 290 (Fable 5.2). §6: 34m-10g-2c erledigt — BF1 a (Blasdruck 1,25 / 3,4 bleibt), BF2 a (Deckel 25 kPa, ausgeliefert was im pp darunter spielt; präzisiert LW2 a, ändert LR19 a), BF3 a (neuer Teilschritt 34m-10g-2e vor 2d: Fluss und Helligkeit der Lippe mit zwei Schwingungen; der Kipppunkt von LW1 a wird nicht gezogen). |
| 0.176.0 | 2026-12-18 | Session 289 (Fable 5.2). §6: 34m-10g-2b erledigt — LW1 a (ein Lippengesetz für Posaune, Trompete, Alphorn: Anker Cullen Tab. B bei 210 Hz, µ und Ruhespalt ∝ f_L^(−0,6), Güte 9,5; ändert LR8 a, HP5 a, LR15 a), LW2 a (Umfang des Alphorns oben in 2c am Blasdruck), LW3 a (Lesart des Kipppunkts von LB1-2 a: Blasdruck im pp gegen die Messung); Berichtigung der gemessenen Schwellen in S286 §7a. |
| 0.175.0 | 2026-12-18 | Session 288 (Fable 5.2). §6: Zeile 34m-10g-2b — in Arbeit (gerechnet, Kandidat U; Herleitung und Vorlage offen). |
| 0.174.0 | 2026-12-18 | Session 287 (Fable 5.2). §6: 34m-10g-2a erledigt — LF1 a (Luft der gespielten Bohrung: trocken 26,85 °C, je Instrument), LF2 a (Stimmzug der Trompete an der gemessenen Impedanz, 21 mm, ändert LR22 a; Länge des Alphorns in 34m-10g-3 neu); Zeile 34m-10g-3 ergänzt; Vormerkungen für 2b – 2d. |
| 0.173.0 | 2026-12-18 | Session 285. §6: BG1 a — neuer Teilschritt 34m-10h (Bindung am Blech: Legato, Lippenbindung, Glissando der Posaune) nach 34m-10g, vor 34m-11. |
| 0.172.0 | 2026-12-18 | Session 286 (Fable 5.2). §6: 34m-10g in Arbeit — Ursache an der Linie *lip* belegt, LB1-1 a (zweite Schwingung der Lippe nach Cullen u. a. 2000), Stufe 1 gebaut, Stufe 2 gemessen, LB1-2 a (Teilschritte 34m-10g-2a bis -2d, 34m-10g-3). |
| 0.171.0 | 2026-12-18 | Session 284. §6: 34m-10f-6f erledigt, damit 34m-10f-6 und 34m-10f; nächster Schritt 34m-10g. |
| 0.170.0 | 2026-12-18 | Session 284. §6: 34m-10f-6e gebaut; Entscheide 6E-1 a (die ganzen Stücke des Blechs atmen selbst, eine Datei je Stück, `full/kuehreihen_appenzeller_breath_demo` entfällt), 6E-2 a (*Spread* an). |
| 0.169.0 | 2026-12-18 | Session 284. §6: 34m-10f-8 gebaut (EA1 a: Atemzeichen mit Menge, die Menge kommt zum Vorrat dazu, Rampe über die Dauer; `.lvloop` Fassung 23). |
| 0.168.0 | 2026-12-18 | Session 284. §6: SB1-1 a entschieden (über 1 ein Schub auf der Stufe in dB, Faktor = Expression × Atem), 34m-10f-7 gebaut. |
| 0.167.0 | 2026-12-17 | Session 283. §6: 34m-10f-6 in Etappen 6a–6f mit Haltepunkten; 6a (Zeile *Breath*), 6b (Spur *Breath marks*), 6c (Spur *Lungs*), 6d (Handbuch 1.209.0) gebaut; Entscheide SB1 a (Schub über *breath* > 1, höchstens ff), EA1 a (Atemzeichen mit Menge, Einatmen als Rampe), RF1 a (34m-10f-7 und -8 vor 6e); SB1-1 offen (Befund: das Produkt wirkt ab pp nicht). |
| 0.166.0 | 2026-12-17 | Session 282. §6: 34m-10f-5 gebaut (ST1-1 a: Teilton je Taste, Streuung nach Bertsch 1998, *Spread* am Muster); Kipppunkt von ST1-1 a gemessen (hält nicht an); ST1-2 a (der Versatz auf der Lippe durch den gestimmten Anteil am gespielten Ton, `lipPitchShare`, höchstens 50 Cent) gebaut. |
| 0.165.0 | 2026-12-17 | Session 281. §6: 34m-10f-4 erledigt; AZ2 a (Zeichen nach der längsten Note in der zweiten Hälfte des Vorrats), AZ3 a (über alle Vorkommen); ST1-1 a (Streuung der Lippe je Note nach dem Teilton, Bertsch 1998 Tab. 1), nicht gebaut. |
| 0.164.0 | 2026-12-17 | Session 281. §6: 34m-10f-1 bis 34m-10f-3 erledigt; FS1 a (Fluss über den Pegel gegen die gespielte Dynamik), FS1-1 a (Maßstab der Dynamik am Muster); TE1 a in der Zeile 10f-2. |
| 0.163.0 | 2026-12-17 | Session 281. §6: Teilplan 34m-10f (10f-1 bis 10f-6) und 34m-10g nach dem Bericht der Recherche; AZ1 a (Atemzeichen am Muster), LV1 a (Schalter *Lungs*, Vorgabe aus), FG1 a (Alphorn mit dem Fluss der Posaune), ST1 a (Streuung je Vorkommen), KR1 a (Kraft des Mundstücks nicht in 10f, ändert AT3-3 a), LB1 a (Befund *lip* als 34m-10g); AZ1-S a (Skizze der Bedienung gebilligt). |
| 0.162.0 | 2026-12-17 | Session 280. §6: AT3-1 a (Kern-Linien), AT3-2 a (Stärke = Stufe × Expression × Atem), AT3-3 a (Lungenvolumen mit AT4), AT4-1 a (Auftrag 56 nach dem 19.12.), danach AT4-1 b (Recherche in S281 in der Sitzung, Auftrag 56 zurückgezogen); AT3-S a (Skizze des Editors); 34m-10e gebaut; Teilschritte 34m-10e-a bis -e und 34m-10f. |
| 0.161.0 | 2026-12-16 | Session 279 (Fortsetzung). §6: 34m-10d-2 und 10d-3 gebaut; AT2-2 a (Ursache des Geräuschs hergeleitet), AT2-3 a (Turbulenz im Kessel als Drucksprung neben dem Fluss am Spalt, ε je Stärke, Feinstimmung bis 2 kHz; ändert AT2-1 a); Messkette als `InstrumentMeasure/Dauerton`; 34m-10d-4 gebaut (Dateien, Loop-Werte, Hörliste mit Saat und Paaren mit / ohne Atem; Kipppunkt SA1 a hält); RZ8 a (Zufall günstiger: langsame Prozesse alle 16 Takte, polares Verfahren). |
| 0.160.0 | 2026-12-16 | Session 279. §6: 34m-10d gemessen (TU und Iowa, Messbericht `../modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`); AT1-1 a (Schwankung je Stärke), AT1-2 a (Trompete mit Stützpunkt mf), AT2-1 a (Rauschen am Spalt durch einen Bandpass mit Mitte K · U, ändert AT2 a), SA1 a (Saat je Vorkommen); PL-10d a: Teilschritte 34m-10d-1 bis -4. |
| 0.159.0 | 2026-12-14 | Session 275. §6: Befund K1 (ff an Trompete und Posaune nicht periodisch), K1 a, K1-1 a, Herleitung mit Fable: SS1 a (Flächenregel und bandbegrenzte Stoßfront in `Wellenschleife`, Rechenfassung 3) → neu 34m-10c; AT1 a / AT2 a (Schwankung und Atemgeräusch erst messen) → neu 34m-10d; AT3 a, AT4 a (Spuren *Atem* / *Lippe*, Vorbelegung aus den Noten) ohne Teilschritt; GSB2 a–GSB4 a, GSB4-1 a (Arban, Guilmant, Kühreihen der Appenzeller). |
| 0.158.0 | 2026-12-14 | Session 274. §6: ZR1 a erledigt (RT3 a, LR11-2 a und RT2 a zusammen durch den Stimmer, RT3 a kippt an der Napf-Bohrung; Lesart mit Polen bis 6 kHz nachgerechnet); RT3 d (Pole der Eingangsimpedanz bis 6 kHz, darüber das Mittel der genauen Re Z) — im Bau nicht passiv, abgelöst von RT3 e (alle Pole unter 6 kHz, Hochpass über dem Band); BS3 a (der Stimmer prüft jede gewählte Stelle über den Weg der App mit dem Tonbeginn); LA1 a (Ursache der Lautheit des Alphorns im Wächter LP3 a vor der Auslieferung); GSB1 a (Teilschritt 34m-10b ganze Stücke des Blechs vor 34m-11); `alphorn.lvinst`, Loops und `alphorn_demo` (34m-9 / 34m-10); 34m-11 und 34l archivieren statt löschen; LR11-2 a (Kessel als Napf, Verlängerung in Kegel 1; löst LR11 a ab). |
| 0.157.0 | 2026-12-14 | Session 273. §6: AL1 a (34m-10 zuerst Posaune und Trompete, das Alphorn nach LR11-1 a), 34m-10 für beide gebaut (Loops, `brass_demo`, Hörliste `blech_34m`, Creator, Rechenzeit); Herleitung zum Alphorn (Seitensitzung), RT2 a (FIR des Ausgangs fester Dauer, bis 0,47 · Rate; nicht gebaut), ZR1 a (RT3 und LR11-2 erst nach gemeinsamer Rechnung); SR2 a (Schalter-Spuren behalten beim Richten ihren Wert; Befund: bis S273 auf −1 … 1 gerundet); LR11-1 a (Kipppunkt von LR11 a greift nach Bericht 42: Ursache der zweiten Spitze des Alphorns in eigener Herleitung, die `.lvinst` des Alphorns wartet), NT1 a (nicht spielbare Tasten für jedes Instrument, dessen Kern sie nennt; Probe des Bezugs an der mittleren spielbaren Taste), WN1 a (Warnungen unter Release-clang über Schalter), RT1 a (Filter des Blechs je Rate; Befund: bis S273 fest 48 kHz); Zeile 34m: 34m-9 in Arbeit. §6a: Skizze der nicht spielbaren Tasten (gebilligt). |
| 0.156.0 | 2026-12-14 | Session 272. §6: 34m-8 in Arbeit — BD1 a (Stufe → Stärke am Blech je Taste, gestimmt), BD2 a (am Pegel des Dauertons), BD3 a (unter der Dynamik der Rest als Pegel, für Blech und Zunge gemeinsam; ändert ZV10 a an der letzten Stützstelle). |
| 0.155.0 | 2026-12-13 | Session 271. §6: 34m-8 in Arbeit — BW1 a (Fall und Doit als Artikulation der Note), BW2 a (Growl als Artikulation der Note), BW3 a (Dämpfer als Schalter-Spur `mute`), TB1 a (Tonbeginn als eigene Herleitung), LR16 a neu (Drucksprung 1 ms, Lippe auf ihrer größten Öffnung; ersetzt LR16 a aus S252), LR16-1 a (pp bleibt 1,25 · S), BW4 a (Nachklang als gestimmte Kurve), BW5 a (Schalter-Spuren über die Zeit für Kerne mit dauernder Anregung). |
| 0.154.0 | 2026-12-13 | Session 270. §6: 34m-7f erledigt, damit 34m-7 (Messfall der Zielgrößen am gebauten Kern wie am Prüfstand, `werte/blech_ic.txt` vom Kern neu, J95); Befunde: Lautheit über den ganzen Umfang an Posaune und Alphorn über 22 LU, Fletcher F5 hinter dem Ende der Kennlinie, Probe des Bezugs am Alphorn still (für 34m-9). |
| 0.153.0 | 2026-12-13 | Session 270. §6: WB1 a (der Wächter stimmt selbst bis zu den `.lvinst`); 34m-7e erledigt (Messkette `BlechMessung`, Wächter „jede Taste spricht an“ mit bekannten Abweichungen, rot bei verstimmter Lippe). |
| 0.152.0 | 2026-12-13 | Session 270. §6: BS2 a (Schwelle einer Taste an der gestimmten mf-Lippe); 34m-7d erledigt (Stimmer der Rechenfassung 2: Kennfeld, Ende der Kennlinie, Standardgriffe der Trompete an den Tasten; Posaune 35, Trompete 28 / 28 / 29, Alphorn 19 je Stärke auf ±10 Cent). |
| 0.151.0 | 2026-12-13 | Session 270. §6: 34m-7c erledigt (Skalarprodukt mit 16 Teilsummen und AVX, `Polbank`, Mischen der Sätze bei ruhendem Zug, `gemeinsam/Avx`; mit AVX 1,0–3,4 % der Echtzeit); RZ7 a (die Grenze je Ton mit ruhendem oder einzeln bewegtem Zug bzw. Hand, der schwerste Fall 4,69 % bekannte Abweichung, Glied und Reflexion bleiben); C4723 geklärt. |
| 0.150.0 | 2026-12-13 | Session 269. §6: 34m-7a erledigt (Bausteine unter `gemeinsam/`, Bohrungen unter `blech/`); LR26 a (Abstrahlung als Leistung über alle Richtungen, minimalphasig), LR27 a (Ausgang des Alphorns aus Bank und FIR 1024, ändert LR23 a); LR24 a hält auf Threads (1,16 s beim Laden); LR28 a (Rechenfassung 2 ersetzt 1 in 34m-7b, Belege im selben Schritt umgestellt); 34m-7b erledigt (Kern `lipReed` Rechenfassung 2, der Kern gegen die Analyse an je drei Tönen). |
| 0.149.0 | 2026-12-07 | Session 253. §6: Teilplan 34m-7 (34m-7a bis 34m-7f) nach dem Gegenlesen der Herleitung §9.7 und §10 an den Ausgaben; LR24 a (Pole des Alphorns in `bereite` aus der Bohrung), LR25 a (Ruhespalt als Gesetz mit drei Werten); Abschlussimpedanz an Silva u. a. Tab. 1 nachgelesen (Beiwerte bestätigt). |
| 0.148.0 | 2026-12-07 | Session 252. §6: 34m-6 (`../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §10): LR22 a (die Trompete wird die Smith-Watkins nach Harrison-Harsley 2018 Abb. 4.15, 58,1 mm Stimmzug, Standardgriffe, neues Gesetz des Ruhespalts), LR23 a (Resonator des Alphorns mit Polen aus der Übertragung und komplexen Residuen, Ausgang über eine Bank von 125 Moden; LR19 a hält); 34m-7 kann beginnen. |
| 0.147.0 | 2026-12-07 | Session 252. §6: 34m-6 Haltepunkt Umfang (`../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §9): LR17 a (Posaune Tasten 34, 41–74), LR18 a (Trompete bekommt eine vermessene B♭-Bohrung, Auftrag 44), LR19 a (Alphorn Naturtöne 2–21, Bohrung 3,457 m, ändert die Tafel aus LR10 a), LR20 a (Abstrahlfilter 512 Takte gemischt, Abschluss über den ganzen Bereich, Ausgang des Alphorns über Moden mit Polen aus dem Nenner — eigene Herleitung vor 34m-7), LR21 a (eigene Grenze 22 LU der Klasse 7 im Wächter LP3 a, ändert die Zeile 34m-9); offen vor 34m-7 und Vormerkungen. |
| 0.146.0 | 2026-12-07 | Session 252. §6: 34m-6 Haltepunkt LR6 geschlossen (`../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §8): LR14 a (Blasdruck = Schwelle des Modells am gestimmten Ton mal 1,25 … 3,4, Deckel 14 kPa entfällt), LR15 a (Alphorn mit der Lippe nach Doc Tab. II unverändert, ändert LR9 a), LR16 a (Zungenstoß am Tonbeginn in 34m-8, Einschwingzeit als Zielgröße, Auftrag 43 an die Werkbank); Vormerkungen für den Haltepunkt Umfang und 34m-7. |
| 0.145.0 | 2026-12-07 | Session 251. §6: 34m-6 Punkte (6) und (7) hergeleitet (`../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §6, §7): LR10 a (Zielton je Taste des Alphorns n · Fis1, gestimmt am Dauerzustand), LR11 a (der zweite Naturton als bekannte Abweichung, Auftrag 42 an die Werkbank), LR12 a (Schmettern ohne den Gleichanteil von p⁺), LR13 a (β_eff nach dem Brassiness-Potential der ganzen Bohrung); Vormerkungen für die Haltepunkte LR6 und Umfang (Naturtöne 7–9, Einschwingen, Hub im Kessel). |
| 0.144.0 | 2026-12-07 | Session 250. §6: 34m-6 in Arbeit — Punkte (1) bis (5) hergeleitet (`../modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`): LR7 a (die Posaune wird die Conn 88H nach Braden 2006 samt Mundstück und Mundrohr; die gemessene Impedanz der 88H wird Zielgröße), LR8 a (Lippe der Posaune: Güte 12, Ruhespalt 0,141 m·Hz / f_L an den Schwellen der Tenorposaune; ändert LR5 a), LR9 a (das Alphorn bekommt die Lippe der Trompete; ändert HP5 a); ohne Entscheid: Mundstück und Mundrohr als Eingangsglied vor dem Zylinder, im selben Takt gelöst; Reflexion mit fester Länge; Verluste des Zylinders folgen dem Zug; Ruhespalt der Trompete je Naturton; Bohrung des Alphorns mit vermessenem Becher; der Haltepunkt LR2 hält (Modensumme mit nicht negativ angepassten Gewichten), der Prüfstand misst am Alphorn am Ton. Offen: (6), (7), Haltepunkte LR6 und Umfang. |
| 0.143.0 | 2026-12-07 | Session 249. §6: 34m-5 erledigt (Quellen gelesen, Bericht 41 der Werkbank abgeholt); HP5 a (Lippe je Instrument: Posaune Mattéoli, Trompete Doc u. a. 2023, Alphorn Mattéoli mit Lücke), HP6 a (Zielgröße der Posaune: Tenor nach Gilbert u. a. 2018). |
| 0.142.0 | 2026-12-07 | Session 248. §6: AS1 a, AS2 a; Zeile 34m-6 (Haltepunkt LR2 mit der Schwelle, Punkt (7) Schmettern an der Schwelle); 34m-4 erledigt: Prüfstand Anblasschwelle (`InstrumentMeasure/Anblasschwelle`, 0.15.0), Ursache am Alphorn an den Spitzen 6–9 benannt (das Filter der Schleife: Phase am Ton) — `../modellierung/lippe-rohr/2026-12-07_S248_pruefstand_anblasschwelle.md`. |
| 0.141.0 | 2026-12-06 | Session 247. §6: BS1 a (der Stimmer gegen IC `stimme` unter MSVC, `Stimmung.inc` nur gemeldet), Zeile 34m-3 danach; 34m-3 erledigt (Journal J93). |
| 0.137.0 | 2026-12-06 | Session 244. §6: 34k-11 erledigt, damit 34k — Bericht der Klasse mit „Luftraum und Steg gegen `korpusImpulsantwort`“, IK2-10 a ergänzt, `InstrumentBody` 0.29.0 in `Solution.json`, Quellpakete, IC-Vorlage der Klasse 2 gelöscht (Commit `0829797b`); voller Lauf 2002 / 2002, 0 Skips unter Release-clang (4387 s) und Testing-MSVC (4965 s), 829 869 Prüfungen. Kopf: nächster Schritt 34m. |
| 0.136.0 | 2026-12-06 | Session 244. §6: Teilplan 34k-10 (10-1 bis 10-7), ZL1 a (Kipppunkt für Harfe und Cembalo), KR1 a, HA1 a; 34k-10 erledigt — Loops der Nuancen der fünf, `plucked_strings_demo` (Folk), Lautstärken nach LV1 a, Hörliste `zupf_34k` (75 Klänge, 64 Punkte, `--liste-pruefen` 0 / 0), Creator-Fall der Laute, Rechenzeit nur Zahlen (Harfe 55 %, Gitarrenakkord 121 %, Lautenakkord 141 % eines Takts); Befund behoben: der Saitenplan setzt die Anschlagstufe (Gitarre, Laute, Oud spielten im Loop jede Note mit Stufe 0); Release-clang 472 Fälle (470 grün, die zwei roten nach der Behebung mit den Lesern der neuen Daten 67 / 67), Testing-MSVC 472 / 472. |
| 0.135.0 | 2026-12-06 | Session 244. §6: 34k-9 erledigt — Laute, Oud, Harfe gestimmt (1056 / 1472 / 211 s auf CCD2), die Tafel des Werkzeugs Bit für Bit gleich `werte/zupf_umlauf.json` (die Harfe wich nur in der Folge ab: `umlaufTafelListe` ordnet seit `InstrumentModels` 0.32.1 nach Taste, Saitentaste, Chor, Saite); Katalog und Credits; Pegel der fünf auf dem Bezug (`level` Gitarre 0,1578, Laute 0,5204, Oud 0,7405, Cembalo 1,6871, Harfe 5,6481), `loop_werte.txt` und `klangfassung.txt` je 15 neue Zeilen; LP4 a (LP3 a mit der Grenze der Harfe aus KQ34 a, ab D2 22 LU: 20,7 LU). |
| 0.134.0 | 2026-12-05 | Session 243. §6: Teilplan 34k-9 (9-1 bis 9-5, Haltepunkt LP3 a), UT1 a (das Werkzeug stimmt die Tafel des Umlauf-Filters, Wächter gegen `werte/zupf_umlauf.json`), QL1 a (Messwerte aus IDMT und Iowa MIS als eigene Messung; 18 Quellen ins Register; Platzhalter für ungelesene Kurven), QL2 a (die Verluste der Metallsaiten der Harfe nennen VCSL und Le Carrou, die TU-Harfe nur Gegenprobe); Stimmlauf nach der Gitarre angehalten (Abschluss S243). |
| 0.133.0 | 2026-12-05 | Session 242. §6: LI3 a bestätigt nach Bericht 40 der Werkbank (Laute und Oud zupfen weiter 4 mm; gleiche Energie und gleiche Kraft am Kern gerechnet und verworfen). |
| 0.132.0 | 2026-12-05 | Session 241. §6: Teilplan 34k-8g (8g-1 Messfall über den Weg der App, 8g-1b Grenze am Abdämpfen, 8g-2 Rechenzeit der Kette, 8g-3 Quellentext, 8g-4 beide Compiler, 8g-5 Doku), alle erledigt; RA1 a (ein Kern mit dem Körper am Steg rechnet nur bis 0,1 s hinter das Ende des Tons); 8e, 8f, 8g und damit 34k-8 erledigt. |
| 0.131.0 | 2026-12-04 | Session 240. §6: Teilplan 34k-8f (8f-1 Editor, 8f-2 Chords, 8f-3 Creator), alle drei gebaut; GR1 a (gerechnete Griffbilder für Laute und Oud bis Bund 12); §6a: Zeile *Tuning* eines Instruments des Kerns (Skizze gebilligt). |
| 0.130.0 | 2026-12-04 | Session 240. §6: Teilplan 34k-8e (8e-1 Saitensatz, 8e-2 Auftrag, 8e-3 Programm), alle drei gebaut; EX1 a (Expression an der Kern-Saite wie an einer Saite ohne Tonabnehmer); 8e in Arbeit, offen der Lauf unter Testing-MSVC (am Ende von 8g), 8f, 8g. |
| 0.129.0 | 2026-12-04 | Session 239. §6: LI1 a geklärt — LI2 a (Sprung der linken Hand an der Stegkraft gemessen), LI3 a (Zupf 4 mm an Laute und Oud, übertragen von der Gitarre), LI4 a (Tempo des Fingers 2,6 m/s; ändert ZG11 a); 8d-6 erledigt, damit 34k-8d; offen 8e–8g. |
| 0.128.0 | 2026-12-04 | Session 238. §6: 8d-5 Up / Down erledigt — UD1 a (*Up level* −40 … 0 dB); 8d-6 in Arbeit — M8d6 a (Messfall), UB1 a (Rechenzeit des Slide), LI1 a (linke Hand an Laute und Oud mit Fable). |
| 0.127.0 | 2026-12-04 | Session 237. §6: GW4 a geklärt (das Umlauffilter behielt beim Umstimmen den Zustand der transponierten Direktform II und pumpte Energie — auch bei Bend und Vibrato aus 34k-8c), GW5 a (Direktform I an Saiten mit wechselnder Lage, das Glied liest im Ring), GW6 a (Verlust je Slide bei 5 ms auf 0,35 dB), GW7 a (Schwellen für glattes Gleiten, Bend und Vibrato); 8d-4 erledigt. |
| 0.126.0 | 2026-12-04 | Session 236. §6: GW1 a (Glocke über die Gleitdauer), GW2 a (wenigstens ein Umlauf, Spitze an der Energie über die Phase), GW3 a (glattes Gleiten je Teilton geprüft), GW4 a (Abweichung der Teiltöne 2–6 zuerst klären, mit Fable); 8d-4 in Arbeit. |
| 0.125.0 | 2026-12-03 | Session 235. §6: ZG11 a (Hammer-on und Tapping am Kern angepasst, 5,3 m/s); 8d-1 bis 8d-3 erledigt, offen 8d-4 bis 8d-6. |
| 0.124.0 | 2026-12-03 | Session 235. §6: Teilplan 34k-8d (8d-1 Palm mute bis 8d-6 Abschluss, die Kipppunkte zuerst), ZG9 a (Saitenlage als eigener Wert in *Articulation*), ZG10 a (Palm mute dämpft alle Saiten des Satzes); 34k-8d in Arbeit. |
| 0.123.0 | 2026-12-03 | Session 234. §6: 34k-8a erledigt — Bericht 39 abgeholt (Saitenlage belegt; Fingertempo, Pull-off, Lage der dämpfenden Hand, Fingerkuppe nicht), ZG8 a (Hammer-on und Tapping aus der Saitenlage mit v = 2 m/s, Pull-off 1,7 mm unter 60°, Slide mit 2 dB je Slide am Saitenende; füllt ZG4 a); nächster Schritt 34k-8d. |
| 0.122.0 | 2026-12-03 | Session 234. §6: 34k-8a in Arbeit — ZG5 a (Flageolett als Projektion auf die Teiltöne mit Knoten, der Rest mit den Moden des Körpers), ZG6 a (Up spiegelt den Winkel, *Up level* als Stärke), ZG7 a (Palm mute als Widerstand über die Auflage der Hand, drei Punkte im Ring); Auftrag 39 an die Werkbank. |
| 0.121.0 | 2026-12-03 | Session 233. §6: ZG4 a (Anregung beim Legato und Verlust des Slide in 34k-8a / 8d). |
| 0.120.0 | 2026-12-03 | Session 233. §6: 34k-8c erledigt — `Handweg` in `InstrumentCore` 0.13.0, Kette am Kern mit `Lagelauf` (`InstrumentModels` 0.26.0); Bend, Slide, Legato am starren Steg am Ziel auf 0,04 Cent wie frisch angeschlagen, Saiten-Schicht und alle Kerne Bit für Bit (J85). |
| 0.119.0 | 2026-12-03 | Session 233. §6: ZG3 b (Weg der Hand in `InstrumentCore`, `Bindung` an der Note, Spur `bend`, *Slide time* und Vibratorate als Werte des Kerns); 34k-8c in Arbeit. |
| 0.118.0 | 2026-12-03 | Session 233. §6: 34k-8b erledigt — `InstrumentCore` 0.12.0 (Spielweise der Note, Saitensatz des Kerns), `pluckedString` mit `fretless` und `saitensatzAus` (`InstrumentModels` 0.25.0); andere Kerne Bit für Bit (J84). |
| 0.117.0 | 2026-12-03 | Session 233. §6: Schnittfolge 34k-8 (8a Herleitung der Artikulationen bis 8g Abschluss); ZG1 a (Up / Down, Palm mute, Harmonic, Tapping am Kern erst hergeleitet), ZG2 a (Saitensatz eines Kern-Instruments aus den Werten des Kerns). |
| 0.116.0 | 2026-12-03 | Session 232. §6: 34k-7f erledigt — Messfall über alle fünf am heutigen Kern (Lautheit hält an Cembalo, Harfe, Gitarre; Laute LH1 a, Oud KQ41 a bekannt; Saite und starrer Steg ≤ 2,1 Cent; Verstimmung durch den Körper nach VG1 b), Prüfung am Stufenende begründet; 34k-7 erledigt, nächster Schritt 34k-8. |
| 0.115.0 | 2026-12-03 | Session 232. §6: RK2 a — Quelle mit Merkwerten je Saite, Moden skalar und mit AVX zur Laufzeit gewählt, Bit für Bit gleich; Cembalo 4,8–5,3 % (T29 9,1 %) bekannte Abweichung. |
| 0.114.0 | 2026-12-03 | Session 232. §6: RK1 a — Schleife der gezupften Saite vektorisiert, Bit für Bit gleich, Rechenzeit vorher / nachher; offen RK2 (Oud, Gitarre, Cembalo über 4,6 %, Aufbau je Note). |
| 0.113.0 | 2026-12-03 | Session 232. §6: LH2 a — Woodhouse 2017 gelesen (Gitarre, Diskantsaiten; nichts je Chor an der Laute), Bass der Laute geschlossen, Spanne bleibt bekannte Abweichung. |
| 0.112.0 | 2026-12-03 | Session 232. §6: Befund zu LH1 a — Saiten der Laute wie Woodhouse & Lynch-Aird 2019 Tab. I / II (Zählung der Chöre), Zupf ohne Messung für alle Tasten gleich, Woodhouse 2017 als offene Quelle; Taste 60 ist die Kopplung des Grundtons an die Deckenmode 264 Hz (Gegenprobe mit der Mode bei 277 Hz). |
| 0.111.0 | 2026-12-03 | Session 232. §6: LK6 a (Dämpfung und Güte der Luft der Laute am Netz des Körpers, ändert LK5 a), Körper der Laute gebaut, Messfall alt gegen neu (Kipppunkt von LK5 a tritt nicht ein), LH1 a (Spanne der Laute 15,4 LU bekannte Abweichung, Bass offen). |
| 0.110.0 | 2026-12-02 | Session 231. §6: LK4 a (Rand als Drehfeder in der Suche), LK5 a (Bauplan der Laute aus der dritten Suche, bekannte Abweichungen; noch nicht gebaut). |
| 0.109.0 | 2026-12-02 | Session 231. §6: LK1 a, LK2 a, LK3 a (Zielgrößen, Suchraum und Luft des Lautenkörpers nach VG1 b). |
| 0.108.0 | 2026-12-02 | Session 231. §6: EK1 a gebaut (Tafel, Bezüge, Abdrücke neu, Journal J83); TL1 a (Teiltöne der Chöre gegen die Rechnung mit dem Filter der Tafel), VK1 a (VL7 a prüft die Wirkung statt der Faktoren). |
| 0.107.0 | 2026-12-02 | Session 231. §6: EK1 a (Feinzug am Grundton: jede Saite über den Zug auf den ersten Teilton mit Steife, alle fünf gleich), VG1 b (Verstimmung des Grundtons bleibt an Gitarre und Oud; Körper der Laute gegen die ganze Kurve von Woodhouse 2021 Abb. 1). |
| 0.106.0 | 2026-12-01 | Session 230. §6: 34k-7f in Arbeit — Messfall `LUMIVIZ_34K_MESSUNG`, Zielgrößen am gebauten Kern, Befund „Harfe mit starrem Steg“ geklärt (Bells ganze Hertz), Prüfung aus GZ9 a an g34; EK1, VG1 offen. |
| 0.105.0 | 2026-12-01 | Session 229. §6: 34k-7e gebaut (RU1 a, BZ1 a, NK1 a; Capo). |
| 0.104.0 | 2026-12-01 | Session 229. §6: HM1 a (Verlust der Metallsaiten der Harfe vor 34k-7e messen), HM2 a (ihre Werte), NK1 a (Ende des Tons am Druck, blockweise), RU1 a (feste Rate des Kerns, Umsetzer in `InstrumentCore`), BZ1 a (`rechneZupfClip` neu als Bezug der Linearität). |
| 0.103.0 | 2026-11-30 | Session 228. §6: PD2 a, PD3 a, PD4 a (Pedale der Harfe: Mitschwingen nach dem Klang, das Diagramm bestimmt die Saite, Tafel je Saite und Stellung); GZ10-1 a bis GZ10-3 a (Lesarten des Tastenstoßes); 34k-7d-6 erledigt (Schnittfolge 34k-7d fertig). |
| 0.102.0 | 2026-11-30 | Session 228. §6: Lautenzug aus 34k-7d-6 gebaut, der Kipppunkt von GZ11 a und ZN1 a tritt nicht ein. |
| 0.101.0 | 2026-11-30 | Session 228. §6: Tastenstoß aus 34k-7d-6 gebaut (Schnittfolge, GZ10 a). |
| 0.100.0 | 2026-11-30 | Session 227. §6: 34k-7d-5 erledigt (Schnittfolge). |
| 0.99.0 | 2026-11-30 | Session 227. §6: DSP1 a (voller Durchgriff zwischen den Stegpunkten, 34k-7d-5), NF1 a (die mitschwingenden Saiten klingen am Notenende frei aus). |
| 0.98.0 | 2026-11-29 | Session 225. §6: VF1 a (der Verlust des Umlauf-Filters direkt angepasst, Tafel Format 2, alle fünf neu) und CE1 a (die Kette je Taste bis 0,3 Cent) mit Ergebnis; SU1 a, GH1 a, UL3 a, UL3-1 a verweisen darauf. |
| 0.97.0 | 2026-11-29 | Session 225. §6: ZI1 a (Quelle und Impedanz der steifen Saite am Steg gelenkig und genau, gebaut); ZT1 a verweist darauf. |
| 0.96.0 | 2026-11-29 | Session 225. §6: GH1 a (das Maß von 34k-7d-4 (d): geglättete Abstrahlung, der Weg des Programms an derselben Kraft), Ergebnis zu SU1 a (die Tafel bei 96 kHz hält überall, die Ausnahme Laute Chor 8.1 entfällt, über 4 kHz ≤ 0,3 dB). |
| 0.95.0 | 2026-11-28 | Session 225. §6: SU1 a (die Saitenschleife bei 96 kHz, der Takt als Parameter von Filter, Tafel und Entwurf; die Tafel neu für 96 kHz); ZT1 a verweist für den Rest des Stegs auf SU1 a. |
| 0.94.0 | 2026-11-28 | Session 225. §6: VB1 a (die Antwort des Bodens mit 20 ms Vorlauf vor t = 0, gebaut), ZT1 a (Überschuss der Stegkraft über 4 kHz: die Quelle ohne den Anteil der Steife an der Impedanz, gebaut; Schwellen von 7d-4 (d) für alle fünf, Zeile `kraftoben`). |
| 0.93.0 | 2026-11-27 | Session 224. §6: VL1 a (Vorlauf der Note im Kern 2 ms, Probe vor 7d-4 (d)); Probe zu VL1 a (verfehlt, Fehler bei Noten über 5,46 s), VL2 a (Neigung minimalphasig), VL3 a (FFT der Quelle nach ihrer Länge, s₀ · Dauer = 8), VL4 a (Ursache des Vorläufers bei Stufe 0 zuerst), Befund zu VL4 a, VL5 a (Bandgrenze der Quelle kausal), VL6 a (Verlust der Saite: zuerst die Quellen), Befund zu VL6 a, VL7 a (Verlust der Saite kausal, Zug und Biegesteife je Saite und Länge angepasst) mit Umsetzung, auf der Geraden ω − i s₀ analytisch fortgesetzt. |
| 0.92.0 | 2026-11-27 | Session 224. §6: ZD1 a (Stärke der Harfe: Form der Gitarre, Neigung gemessen an der VCSL-Harfe), ZD1-1 a (Neigung der Harfe 0), ZD2 a (Laute und Oud wie die Gitarre, übertragen), ZN1 a (Notenende als Dämpfer an der Saite wie der Lautenzug); PK1 a (der Bezug trägt den Pegel der Stegkraft im Band 20 Hz – 20 kHz je Fenster, der Test des Kerns prüft ihn; über das ganze Band nur Meldung; Befund zur statischen Kraft); Befund zu GZ6 a (die Stufe zählte im Bezug doppelt, berichtigt); Prüfung von 7d-4 in der Schnittfolge ergänzt; SR1 a umgesetzt (`KoerperAmSteg`). |
| 0.91.0 | 2026-11-26 | Session 223. §6: SR1 a (Richtung am Steg für Körper ohne Messung: die Annahme nach Scherrer beim Bau des `Steg` aus der Körperdatei). |
| 0.89.0 | 2026-11-24 | Session 220. §6: KQ75 a (Tastenstoß des Cembalos: Penttinen Abb. 6 am Seitenbild nachgelesen, GZ10 a bleibt; der Hörtest trennt Stoß und Saite nicht); Teilplan 34k-7 (34k-7a–f), ZK1 a (Tafel des Umlauf-Filters gestimmt), ZK2 a (Saite und Bund in `KettenNote` schon in 34k-7); 34k-7a, 34k-7b, 34k-7c gebaut; TK1 a, TK2 a (Entwurf bei Rangverlust, Cembalo T73). |
| 0.88.0 | 2026-11-24 | Session 219. §6: KQ73 a (Wölbung des Bodens unter dem Saitenzug als Probe — verworfen), KQ74 a (das Paar der Harfe besaitet nur Bericht, Schwelle ab S(1,2); Rahmen an die Werkbank, KQ70 a ruht). |
| 0.87.0 | 2026-11-23 | Session 218. §6: KQ72 a (die Öffnungen der Harfe aus ihrer Geometrie als Kolben in der Wand; löst KQ63 a und KQ64 a ab). |
| 0.86.0 | 2026-11-23 | Session 217. §6: KQ70 a (Prämisse „Kopplung zu stark“ entfällt, zwei Messzustände, „Wirkung des Besaitens“ als eigene Frage), KQ71 a (Massen- und Strahlungsmatrix der Öffnungen: erst Zielgrößen, dann Bau; löst KQ69 a ab). |
| 0.84.0 | 2026-11-23 | Session 215. §6: KQ61 a–KQ65 a (Bau des Rohrs: Querschnitt als Tabelle, alle Längsmoden bis zur Grenze des Fensters, zwei Güten der Luft, Wächter gegen Bell Kap. 4 mit bekannten Abweichungen, Eigenzerlegung aus `InstrumentCore`), KQ66 a (der statistische Teil ohne Moden mit mehr als halber Luft), KQ67 a (Güten 4,4 / 28 bleiben, 13,8 LU bekannte Abweichung, Ursache der Kopplung mit Fable). |
| 0.83.0 | 2026-11-23 | Session 214. §6: KQ59 a (Luft der Harfe als Rohr mit Öffnungen längs, Bauplan-Fassung 10), KQ60 a (Zielgrößen der Luft: Helmholtz 190 Hz, Bezug der Abstrahlung, Profil von S(1,1)−). |
| 0.82.0 | 2026-11-22 | Session 213. §6: KQ57 a (Lagen der Harfe gegen Bell besaitet), KQ58 a (Kopplung an die Luft zu stark: erst die Ursache an den Quellen, dann das Modell). |
| 0.81.0 | 2026-11-22 | Session 212. §6: KQ55 a (F1–F3 an der vollen Rechnung, Probe mit sechs Hebeln an F3), KQ56 a (Bauplan der Harfe neu mit Fable, Suche an der vollen Rechnung). |
| 0.80.0 | 2026-11-21 | Session 211. §6: KQ53 a (`.lvinstbody` Fassung 6 mit `springShare`), KQ54 a (Abstrahlung der Harfe im Test, Lautheit im Bericht); die Harfe gebaut (F4, Saiten 0,3), Befund Modenraum gegen volle Rechnung. |
| 0.79.0 | 2026-11-21 | Session 211. §6: KQ52 a (Faktor der Saiten der Harfe 0,3; größter Sprung 12,8 LU als bekannte Abweichung), KQ51 a mit dem Wert nachgeführt. |
| 0.78.0 | 2026-11-21 | Session 211. §6: KQ51 a (Harfe in der Fassung F4: Drehfeder 7 000 N bis 0,6 m, Mündung 2,3; größter Sprung 12,2 LU als bekannte Abweichung). |
| 0.77.0 | 2026-11-20 | Session 210. §6: KQ51 offen eingetragen (Fassung der Harfe, vier Fassungen der Feinsuche gegen alle Zielgrößen gerechnet, Empfehlung F4), KQ52 steht aus. |
| 0.76.0 | 2026-11-20 | Session 210. §6: KQ50 a (hebt KQ47 a auf: Boden der Harfe bleibt 10 → 3 mm, Steife im Bass aus einer Drehfeder an den Bassseiten; Eichung mit 12 → 2 mm gerechnet, der Kandidat aus S209 hält nicht). |
| 0.75.0 | 2026-11-20 | Session 210. §6: KQ49 a (Verlust der Punktfedern: eigener Verlustfaktor, die Energie der Federn zählt in der Dämpfung); KQ46 a gebaut (Bauplan-Fassung 9, `pointSprings`). |
| 0.74.0 | 2026-11-19 | Session 209. §6: KQ46 a (der Körper der Harfe ist die besaitete Harfe: Federn an Punkten, Bauplan-Fassung 9), KQ47 a (Bauplan der Harfe: Boden 12 → 2 mm, Bassende eingespannt, Mündung um 2,0, nach neuer Eichung fein suchen), KQ48 a (Abstrahlung an den Saiten 33–22 bekannte Abweichung). |
| 0.73.0 | 2026-11-19 | Session 209. §6: KQ42 a–KQ45 a (Bauplan der Oud neu: Luftmode 139 Hz, Deckenmode 203 Hz, Balkenenden am Rand, Steg, Rosetten; Lagen mit Aufnehmer auf 3 %, Ziel 3 hält, Ziel 2 und KQ36 a bekannte Abweichung). |
| 0.72.0 | 2026-11-19 | Session 208. §6: KQ41 a (Bericht zu Auftrag 35 gegengelesen; Ziel 2 von KQ38 a im Band 1,5–2,0). |
| 0.71.0 | 2026-11-19 | Session 208. §6: KQ39 a (KQ34 a an der Harfe mit Mitschwingen nach GZ8 a), KQ40 a (Harfenkörper: Lage von S(1,1)± und Abstrahlung an den Saiten 33–22 gegen Bell Abb. 7.23 als Ziele, Suche im Bauplan mit Fable). |
| 0.70.0 | 2026-11-19 | Session 207. §6: KQ38 a (Bauplan der Oud: Höhe der Spitze um 203 Hz und Lage der Hauptspitze der Abstrahlung als Ziele, neue Suche nach dem Bericht zu Auftrag 35). |
| 0.69.0 | 2026-11-19 | Session 207. §6: KQ37 a (Oud: bekannte Abweichung bis zur Messgrundlage, Auftrag 35 der Werkbank; Verdacht am Bauplan — Höhen und Formen gegen Abdallah nicht verglichen). |
| 0.68.0 | 2026-11-19 | Session 207. §6: KQ36 a — Laute, Oud, Cembalo gemessen (Laute und Cembalo halten, Oud verfehlt Spanne und größten Sprung). |
| 0.67.0 | 2026-11-19 | Session 207. §6: KQ36 a (KQ34 a am Modell als Leistungsmittel über 16 Hörorte in 2 m; gemessene Körper gegen die TU-Verteilung bei gleicher Zahl Mikrofone). |
| 0.66.0 | 2026-11-18 | Session 206. §6: KQ35-1 a und KQ35-2 a gebaut (`.lvinstbody` Fassung 5, die Gitarre mit `kFitFassung` 4, alle Körper neu geschrieben). |
| 0.65.0 | 2026-11-18 | Session 206. §6: KQ31-1 a gebaut (Bauplan-Fassung 8, die Harfe mit beiden Leisten, alle Körper mit Bauplan neu), KQ29-1 a (Güte der Luft der Harfe 8,5), KQ31-3 a (Überschreitungen von KQ31-2 a als bekannte Abweichungen im Test). |
| 0.64.0 | 2026-11-18 | Session 205. §6: KQ35-1 a (Richtung je Band und Moden parallel zur Decke), KQ35-2 a (die Richtung je Mode in der Körperdatei). |
| 0.63.0 | 2026-11-18 | Session 205. §6: Befund zu KQ35 a, erster Teil (Dichte und Richtung der Gitarre nach Elie, Wirkung auf die Zielgrößen), offen KQ35-1 und KQ35-2. |
| 0.62.0 | 2026-11-18 | Session 205. §6: KQ31-1 a (Bauplan-Fassung 8: Leisten übereinander), KQ31-2 a (die Harfe an den Moden gemessen, das Terzband-Ziel entfällt). |
| 0.61.0 | 2026-11-18 | Session 205. §6: Befund zu KQ31 a (Zugleiste fehlt in der Rechnung; federartiger Untergrund in Bells Messung), offen KQ31-1 und KQ31-2. |
| 0.60.0 | 2026-11-18 | Session 205. §6: Verweis auf das Dokument der Herleitung 34k-6. |
| 0.59.0 | 2026-11-18 | Session 205. §6: die Tafel je Taste mit Körper geprüft (Cembalo 71 / 76 erledigt). |
| 0.58.0 | 2026-11-18 | Session 205. §6: Tafel je Taste für Harfe und Cembalo über den ganzen Umfang mit Thiran 5 (141 von 141 Tasten in 3 Cent); die Ausnahmen aus UL3 a entfallen. |
| 0.57.0 | 2026-11-18 | Session 205. §6: UL3-1 a nachgeschärft (Anpassung bis zur 1,5-fachen Grenze, Verlustfilter auch auf halbem Weg, vier Starts, Prüfung an fremden Stellen); Liste der Ausnahmen nach UL2 a angelegt (Laute Chor 8.1). |
| 0.56.0 | 2026-11-18 | Session 205. §6: Kipppunkt von UL3-1 a geprüft (Einschwingen des Glieds im Slide: Thiran 5 nicht schlechter als Thiran 1). |
| 0.55.0 | 2026-11-18 | Session 205. §6: UL3-1 a (gebrochener Verzug über Thiran 5. Ordnung; Kette je Saite gebunden mit Stützstellen auf halbem Weg und gedämpften Beiwerten). |
| 0.54.0 | 2026-11-17 | Session 204. §6: UL1 a (zählende Teiltöne: Abklingrate ≤ 100 1/s), UL2 a (je Teilton ±3 Cent, Abklingzeit im Faktor nach HW1 a), UL3 a (Umlauf-Filter als Tafel je Taste: Verlust 8. Ordnung mit \|H\| ≤ 1, Biquad-Allpässe für die Steifheit). |
| 0.53.0 | 2026-11-17 | Session 203. §6: KQ35 a (Gitarre: Dichte über 2,2 kHz und zweite Richtung nach Elie, eigener Schritt vor 34k-7 mit Fable). |
| 0.52.0 | 2026-11-17 | Session 203. §6: KQ34 a (Schwellen aus reflexionsarmen Aufnahmen: Harfe ab D2 ≤ 22 LU, mittlerer Sprung ≤ 3 LU). |
| 0.51.0 | 2026-11-17 | Session 203. §6: KQ32 a (Teiltonmessung: zwei Stufen als zwei Komponenten mit Boden), KQ33 a (Schwellen aus GZ14 a an reflexionsarmen Aufnahmen der TU Berlin). |
| 0.50.0 | 2026-11-17 | Session 203. §6: KQ31 a (Harfe: Admittanz ohne Saiten über 200 Hz bis 10 dB unter Bell, Untersuchung als eigener Schritt vor 34k-7 mit Fable). |
| 0.49.0 | 2026-11-17 | Session 203. §6: KQ30 a (Cembalo: Ablösekraft 1,07 N an C4 nach Chadefaux 2013 statt 2 N, Tastenstoß 3,8 statt 7 mN s; Klang unverändert). |
| 0.48.0 | 2026-11-16 | Session 201. §6: KQ29 a (Harfe: Güte der Luft 5,5 statt 16 nach Bells Güten in der Harfe; größter Sprung 13,5 → 11,0 LU, die Spanne bleibt am Diskantende verfehlt). |
| 0.47.0 | 2026-11-16 | Session 201. §6: KQ28 a (Gitarre: Form am Steg an Steg- und Schallkurven gemeinsam, `kFitFassung` 3; der Sprung an den Tasten 81 / 83 war ein Fehler des Fits). |
| 0.46.0 | 2026-11-16 | Session 200. §6: GZ13 a (Ablösekraft des Cembalos −2,8 dB je Oktave), GZ14 a (Spanne ≤ 15 LU — Harfe ab D2 —, mittlerer Sprung ≤ 4 LU, größter ≤ 12 LU; ersetzt die Schwellen aus GZ2 a). |
| 0.45.0 | 2026-11-16 | Session 200. §6: GZ10 a (Tastenstoß 7 mN s bei ff, 10 dB je Stufe; Ablösekraft 2 N), GZ11 a (Lautenzug als Dämpfer am Sattel, 40 N s/m bei 0,5 mm), GZ12 a (ein 8′ je Taste, weitere Register mit 31g). |
| 0.44.0 | 2026-11-16 | Session 200. §6: GZ8 a (Harfe mit Oktaven, Quinten, Quarten; die Rechenzeit-Grenze gilt für eine Saite ohne Mitschwingen), GZ9 a (Haltepunkt Bend bestanden). |
| 0.43.0 | 2026-11-15 | Session 199. §6: GZ5-1 a (über 5 kHz ein Dämpfer aus den Größen des statistischen Teils in der Saitenschleife; am Cembalo gerechnet). |
| 0.42.0 | 2026-11-15 | Session 199. §6: GZ5 a (alle Moden der Körperdatei in der Saitenschleife, Stegkraft aus dem Kern, Faltung in der App), GZ7 a (die App reicht die Moden mit dem Tonauftrag, kein Stegmoden-Werkzeug); Zeile 34k-7. |
| 0.41.0 | 2026-11-15 | Session 199. §6: GZ6 a (Gitarre: die Stufe setzt die Auslenkung und kippt das Spektrum des Zupfs, an Iowa MIS angepasst). |
| 0.40.0 | 2026-11-15 | Session 199. §6: KQ27 a (die Form des Körpers im Kern leitet 34k-6 her, das Stegmoden-Werkzeug aus 34k-5 baut 34k-7; Zeilen 34k-5 und 34k-7); Prüfstand 34k-6 im Frequenzbereich. |
| 0.39.0 | 2026-11-15 | Session 199. §6: Befund der Gitarre über 5 kHz (die Messung trägt bis rund 10 kHz; vier Fassungen gegen die Messung), KQ26 a (statistischer Teil 5–20 kHz mit Größen an der Messung, `kFitFassung` 2); gebaut. |
| 0.38.0 | 2026-11-15 | Session 199. §6: KQ24 a (Abstrahlung der Gitarre gemessen und geteilt bei 1 kHz, ersetzt den Weg aus KQ3 a), KQ25 a (gemessener Körper als `.lvinstbody` Fassung 4 mit Herkunft und Beschreibung `.lvinstbodyfit`); Körper `classical_guitar` gebaut. |
| 0.37.0 | 2026-11-15 | Session 199. §6: Modalfit der Gitarre am Archiv Mores (Steg mit Biegung, Gegenproben am Schall und gegen Wright 1996); KQ23 a (Vorbild g34, Manuel Contreras 1971; Paare an A0 und T1 sind geteilte Pole); offen Abstrahlung, Ablage, zweite Richtung. |
| 0.36.0 | 2026-11-15 | Session 199. §6: KQ22 a (je chromatischer Taste ein Stegpunkt im Bauplan der Harfe, 80 Punkte an 46 Orten, Tasten 25–104); Nebenbefund Laute und Oud (Körper nur an den leeren Saiten, bis 34k-8). |
| 0.35.0 | 2026-11-14 | Session 198. §6: KQ19 a (Ziele der Harfe), KQ20 a (Halt je Randstück, Bauplan Fassung 7), KQ21 a (Diskantkante der Harfe 3·10⁶ N/m², angepasst); Körper `concert_harp`; offen die übrige Ursache am Diskantende und die Taste je Saite. |
| 0.34.0 | 2026-11-14 | Session 198. §6: Berichtigung zu KQ18 a — der Rand der Harfe ist gestützt (Feder 0), die Zuordnung der Formen war um eins versetzt; offen Ziele und Schwelle der Harfe (KQ19). |
| 0.33.0 | 2026-11-13 | Session 198. §6: Kap. 7 von Bell gelesen, Rand des Harfenbodens gerechnet; KQ18 a (Rand im Bauplan: eingespannt oder elastisch mit Drehfeder, Fassung 6, alle Körper neu) und Folgeentscheid (ein Federwert für den ganzen Rand); offen S(2,1), Ziele und Schwelle der Harfe. |
| 0.32.0 | 2026-11-13 | Session 197. §6: Befund an der Harfe (Bell 1988 gelesen: Maße, Öffnungen in der Schale, Tab. 6.1 mit 17 Moden); KQ17 a (Öffnungen des Hohlraums außerhalb der Platte, Bauplan Fassung 5, alle Körper neu); höhere Luftmoden offen. |
| 0.31.0 | 2026-11-13 | Session 197. §6: Befund am Cembalo (keine gemessene Kurve; Boden des Dulcken 1755 in Bader 2025 als Bauplan lesbar); KQ13 a (Körper = Boden des Dulcken, Saiten Taskin), KQ14 a (Dicke als Raster — im Format vorhanden), KQ15 a (Tiefe 20,7 cm, Luftmode als bekannte Abweichung), KQ16 a (Randtasten); Bauplan und Körper des Cembalos unter `asset/`. |
| 0.30.0 | 2026-11-13 | Session 197. §6: Befund an der gemessenen Stegadmittanz der Laute (Woodhouse 2021 Abb. 1) und an der Rauwolf-Zeichnung; KQ11 a (Ziele in Lage und Höhe, mit Stegleiste und Saitenlast), KQ12 a (Form mal 625/677,4); Bauplan und Körper der Laute unter `asset/`. |
| 0.29.0 | 2026-11-13 | Session 196. §6: Befund an der gemessenen Kurve der Oud (Abb. 6), KQ10 a ersetzt KQ9 a (Balken wie gezeichnet, 1,5 mm; Ziele 101 / 203 / 280 / 362 Hz); Bauplan und Körper der Oud unter `asset/`, `.lvinstbody` Fassung 3. |
| 0.28.0 | 2026-11-13 | Session 196. §6: KQ7 a gebaut (Löcher in `InstrumentBody`, Bauplan Fassung 4), zweiter Fall der Oud verfehlt die Schwelle; KQ8 a (erst der Luftraum nach `InstrumentBody`, dann die Oud mit Luftraum gegen die Messung); Luftraum gebaut (F-K1 a), KQ9 a (KQ6 a gilt weiter; Oud mit Luftraum, Balken am Rand, 1,5 mm). |
| 0.25.0 | 2026-11-12 | Session 193. §6: Teilplan 34k (34k-1 bis 34k-11) nach dem Befund S192 und der Gegenprobe S193 an der IC-Vorlage der Klasse 2; GZ1 a (Namen, Bestand bleibt), GZ1-1 a (Spielweisen am Kern, Saitensatz an Laute, Oud und `classical_guitar`), GZ2 a (Umzug als Beleg, dann Rechenfassung 2 mit Quellen), GZ3 a (Mitschwingen je Note), GZ4 a (Steg und Abstrahlung aus einem Körper nach KB1 a; berichtigt IK2-10 a für Klasse 2); Zeile 34k der Übersicht. |
| 0.24.0 | 2026-11-12 | Session 192. §6: 34j-10 erledigt — Stufe 34j fertig (Modul-Doku, Bibliotheken und Quellpakete, Bericht der Klasse, harvest gelöscht, voller Lauf 1888 / 1888 unter beiden Compilern); Journal J75. |
| 0.23.0 | 2026-11-12 | Session 192. §6: 34j-9 erledigt — `free_reeds_demo`, Loops der Nuancen, Hörliste `zunge_34j` (löst IC 10 ab), Creator-Fall, Rechenzeit (Zahlen); Journal J74. |
| 0.22.0 | 2026-11-12 | Session 192. §6: 34j-8 erledigt — die vier Zungeninstrumente als `.lvinst`, gestimmt, Pegel, Katalog, Credits; Journal J73. |
| 0.21.0 | 2026-11-12 | Session 192. §6: ZV12 a erledigt — der Befund „lauter wird dunkler“ war größtenteils ein Messfehler (Teiltöne an der Sollfrequenz), Rest am unteren Diskant vom Ventil; ZV14 a (Kern bleibt, Messung an der gemessenen Tonhöhe, Rest als Befund bis 34j-9). |
| 0.20.0 | 2026-11-12 | Session 192. §6: 34j-7 erledigt — ZV10 a gebaut (Stufe → Stärke je Taste, gestimmt), ZV11 a gebaut nach ZV13 a (neu: `releaseTime` als längster Ausklang über sechs Haltedauern und drei Stärken, −60 dB unter der lautesten Stelle der Note); Journal J72. |
| 0.19.0 | 2026-11-11 | Session 191. §6: 34j-6 erledigt (Kern `freeReed` Rechenfassung 2, Journal J70); ZV8 a (Bend je Taste auf dem Raster 2^(−1/4) mit Grenze), ZV9 a (`pitch` wirkt schon in 34j-6, am Beginn der Note). 34j-7 begonnen (laufender Wind, Journal J71); ZV10 a (Stufe → Stärke je Taste an der gemessenen Kurve), ZV11 a (Nachklang als gestimmte Kurve je Taste), ZV12 a (Befund Helligkeit über dem Druck vor 34j-8 untersuchen). |
| 0.18.0 | 2026-11-11 | Session 190. §6: 34j-4 erledigt (Quellenlage, 28 Arbeiten in der Ablage); ZQ1 a, ZQ2 a (Ablage), ZH1 a (Herleitung aus Ankern und Schwellentheorie, Belegkraft je Wert), ZH2 a (Melodica als Annahme, „ungemessen“), ZH3 a (Amplitude gegen die Messung von 1999); Zielgrößen in Zeile 34j-5 nachgeführt. 34j-5 gerechnet: ZV4 a (Kern-Form bleibt, Rechenfassung 2 ändert die Vorgaben), ZV5 a (Tonhöhe folgt dem Druck; Stimmung ±10 Cent am mittleren Druck), ZV6 a (Bass-Seite 8′ und 4′), ZV7 a (Bend über das Ventil, Kurve und Grenze je Taste aus dem Stimmer). |
| 0.17.0 | 2026-11-11 | Session 188. §6: Teilplan 34j (34j-1 bis 34j-10) nach dem Befund an der IC-Vorlage der Zunge; ZV1 a (Umzug als Beleg, dann Vorgaben je Taste mit Quellen), ZV2 a (ein Winddruck für alle Tasten), ZV3 a (laufender Wind in 34j); Zeile 34j der Übersicht. |
| 0.16.0 | 2026-11-10 | Session 186. §6: LR1 a — Stufe 34m Klasse 7 (Kern `Blech`; Posaune, Trompete, Alphorn) nach 34j und 34k, vor 34l; Kopf auf 0.16.0 (stand noch auf 0.14.0). |
| 0.15.0 | 2026-11-09 | Session 183. LP2 b erledigt: Vermerk im Kopf (WU1 a, WU2 a, KA1 a, CL1 a, CL2 a; Kern `bar` mit `pluckForce`, Abnahmen `slot` und `bridge`; Kern `struckString` mit `stringDiameter`; Rechenfassung 2; Journal J60–J64). |
| 0.14.0 | 2026-11-09 | Session 182. IC aufgelöst (LP2 b): Vermerk im Kopf, Bezug auf die Ablage der IC-Doku, 34j/34k mit Vorlage unter `harvest/`, 34l ohne Auftrag an IC, TP1 a als überholt markiert; Plan des Umzugs `../modellierung/anbindung-ic/Aufloesung_IC_Plan.md` (U0–U7). |
| 0.13.0 | 2026-11-09 | Session 181. §6: Teilplan 34i (34i-1 bis 34i-7), KL1 a (Kern `struckString` ganz, nur das Clavinet ausgeliefert), KL2 a (Namen, `clavinet_modal` bis zu den Hörproben), KL3 a (Körper `pleyel_p131` für Upright und Honky-tonk), KL4 a (Umfang in der Tafel des Flügel-Kerns); Rechenzeit ausgesetzt bis zum Tausch der Kühlung. Dazu im Bau: KL4-1 a (Kurven nur auf den Umfang der Tafel gerichtet), TT1 a (Tafel „Hammer string“), KL3-1 a (Upright ohne Boden, Recherche; 34i-5 entfällt bis zum Fund); 34i-1 bis 34i-4 und 34i-6 gebaut (Journal J53–J59, Bericht `modellierung/hammer-saite/klasse1_ohne_fluegel.md`). |
| 0.12.0 | 2026-11-08 | Session 180. §6: QM1 a gebaut, 34h erledigt. |
| 0.11.0 | 2026-11-08 | Session 179. §6: Teilplan 34h (34h-1 bis 34h-7), TM1 a (Geschwindigkeit nach der Stufe in dB), TM2 a (Spielweisen als Spuren, feste Werte je Kit-Rolle und Drum-Spur), TM3 a (Kit nur Klasse 5), TM4 a (Namen, `synth_conga`). |
| 0.10.0 | 2026-11-08 | Session 178. §6: Teilplan 34g (34g-1 bis 34g-7), KS1 a (Umfang als Wert des Instruments), KS2 a (`partnerAbstrahl` gestimmt, gestimmte Werte in Reihenfolge), KS3 a (Bogen am Vibraphon ganz), KS4 a (Namen, `synth_kalimba`, Steeldrum nicht ausgeliefert); 34g erledigt — Journal J31–J41, elf Abdrücke Bit für Bit wie IC, Rechenzeit höchstens 2,17 % (0,70 × Flügel). Abweichung: die Dateien schreibt ein Test mit dem Schreiber des Programms (Muster `grand_piano`), nicht `InstrumentTuneTool --create`. |
| 0.9.0 | 2026-11-08 | Session 177. §6: Teilplan 34f, WZ1 a (Quellen am Wert, `.lvinst` Fassung 22), WZ2 a (Register `instrument_quellen.json`); 34f erledigt — Journal J27–J30. |
| 0.8.0 | 2026-11-08 | Session 177. §6: Teilplan 34e (34e-1 bis 34e-5), ME1 a (`AudioCore`), ME2 a (`zerlegeSymmetrisch` in den Core), ME3 a (`setzen` mit Beobachter und Startzustand, die Flügel-Suche darüber), ME4 a (Endregel aus IC in beiden LM); 34e erledigt — Journal J19–J26, `salamander_*.txt` unverändert, voller Lauf 1789 / 1789 unter beiden Compilern. |
| 0.7.0 | 2026-11-07 | Session 176. 34d erledigt — der Flügel als Kern `hammerString` in `InstrumentModels`, `.lvinst` Fassung 21, Creator nach FU3 a; Journal J12–J18; Flügel-Bezug `hammer_bezug_windows.txt` Bit für Bit unter beiden Compilern, `Loop Werte` unverändert, Rechenzeit wie 34c, voller Lauf 1770 / 1770. §6: Zeilen 34c/34d nach BK1 a; §5 IK2-2 a Verweis auf den Bezug je Plattform. |
| 0.6.0 | 2026-11-07 | Session 175. §6: KN1 a (Name `InstrumentCore`, `lumi::kern`; Messung `InstrumentMeasure`), KN2 a (34c verschiebt); 34c erledigt — Übernahme-Journal `modellierung/anbindung-ic/Uebernahme_Journal.md` J0–J11, voller Lauf 1765 / 1765 unter beiden Compilern, Wächter unverändert. |
| 0.5.0 | 2026-11-07 | Session 174. §6a neu: Skizze Creator und Editor (34a) gebilligt — CK1 a (ein Creator für alle Kerne aus der Tafel), CK2 a (Kurven im Creator, Kipppunkt UF12 a greift nicht); was die Tafel dafür trägt. §6: TP1 als entschieden vermerkt. |
| 0.4.0 | 2026-11-07 | Session 174. §5a: Auftrag v0.14.0, Befund zu Punkt 3 (Pakete ohne CMake-Beschreibung), Quellpaket mit `SHA256SUMS` (neu, aus TP1 a abgeleitet), Merker PRIVATE für 34c; 34b erledigt (v0.14.0 veröffentlicht, Pin gewechselt, voller Lauf), Merker für 34c aus der Gegenprüfung. |
| 0.3.0 | 2026-11-03 | Session 173. §5 IK2-0 a (drei Schichten) mit Nachprüfung CMakeCraft STATIC; IK2-1 c (Bibliotheken unter `projects/libs/`, IC bezieht sie als Paket); IK2-2 a (reichere Fassung je Baustein, Kern und Messung, Übernahme-Journal, nichts geht verloren); IK2-3 a (`Tonkern`, Frames); IK2-4 a (Fassung 21, Parametertafel); IK2-5 a (E1 a an den Bibliotheken, Bezüge je Plattform); IK2-6 a (4,6 %, Verhältnis zum Flügel als Kennzahl); IK2-7 a (Fundament zuerst, Stufe 32 geht in 34 auf, C/D); IK2-8 a (echte Namen, `synth_` nur bei Kollision); IK2-9 durch Z2 a; CC1 a und §5a (Aufträge an CMakeCraft); IK2-10 a (Bezug als Zahl der Tafel, LUFS, Körper, Stereo); IK2-11 a (gestimmte Werte als Daten mit Abdruck-Wächter); IK2-2-1 a (Korrektur: pocketfft aus IC, neuer und belegt); IK2-12 a (Quellenregister mit Wächter, Recherche bleibt in IC); IK2-13 a (eine Skizze für alle Kerne zuerst); §6 Teilplan Stufe 34 (34a–34l) und TP1 a (Paket als Fassung im IC-Repo). Wortlaut der Vorlage IK2-0 bleibt darunter. |
| 0.2.0 | 2026-11-02 | Session 172. §4 um T2 a, Architektur, Plugins, Messung (M1 a) und Loop-Zahlen ergänzt; §5 M1 a und die Vorlage IK2-0 im Wortlaut (Antwort in S173). |
| 0.1.0 | 2026-11-02 | Session 172. Angelegt: Ziel, Voraussetzungen (Patrik S171), Zielbild Z1 bis Z4 (Patrik S172, je a), Ausgangslage; Entscheide und Teilplan offen. |
