# Klasse 9: Prüfstand im Zeitbereich, der Strahl (38-3)

> **Datum:** 2027-01-01 (Session 327, Opus)  
> **Typ:** Messbericht mit Haltepunkt **Strahl und Bauart** (FL16 a, FL17 a, entschieden S328)  
> **Proben:** [Nachstellung](proben/2027-01-01_S327_terrien_nachstellung.cpp), [Strahl an der Volksflöte](proben/2027-01-01_S327_strahl_volksfloete.cpp),
> [Tafel der Blockflöte](proben/2027-01-01_S327_blockfloete_tafel.py); Bau mit `proben/2027-01-01_S327_strahl_bau.bat <quelle> <ziel.exe>`  
> **Davor:** [Mund, Bohrungen und Griffe](2027-01-01_S327_mund_griffe.md) (38-2)

## 1. Ergebnis

- **Die veröffentlichte Rechnung ist nachgestellt** (Terrien u. a. 2014): gleiche Frequenz, gleiche Schwelle, gleiche Amplitude (§2).
- **Der Strahl muss der Auslenkung der Luft folgen, nicht ihrer Schnelle.** Dann hebt mehr Druck das Register in der richtigen Reihenfolge, und die
  falschen hohen Töne der Vorlage bleiben aus, ohne Tiefpass und ohne den Resonator auf drei bis fünf Moden zu kürzen.
- **Mit drei Werten aus Messungen spielen beide Prüfinstrumente:** alle 17 Griffe der Volksflöte in ihrem Register, und alle 27 Töne einer
  Altblockflöte, wenn der Druck um höchstens 40 % vom gemessenen abweichen darf. Genau am gemessenen Druck sind es 18 von 27.
- **Rechenzeit:** 1,3 bis 1,7 % der Echtzeit bei 96 kHz.

## 2. Nachstellung

Terrien, Vergez, de la Cuadra und Fabre 2014, arXiv 1402.3143, Gl. (4), (5), (10), (11), Tab. 1 und 2, am Seitenbild gelesen. Fünf Moden einer
Flauta de Chinos, Runge-Kutta vierter Ordnung bei 22 · 44,1 kHz wie dort.

| Größe | Quelle | Nachstellung |
|---|---|---|
| Frequenz im periodischen Bereich | 188,4 Hz | 188,2 bis 188,8 Hz |
| Schwelle zum schwebenden Klang | 35,6 m/s (Stabilitätsrechnung), 34,2 m/s (Rampe) | zwischen 35,4 und 35,6 m/s (fest); Rampe zwischen 35,7 und 35,1 m/s |
| Schwebung an der Schwelle | 26,4 Hz | 22,1 Hz bei 35,6 m/s |
| Schwebung bei 39 m/s | 8,6 Hz | 9,5 Hz |
| Schnelle bei 39 und 33 m/s | rund 2,8 und 1,7 m/s (abgelesen) | 2,89 und 1,64 bis 1,77 m/s |

**Beifang:** Das gelingt nur, wenn die erste Mode schon mit mindestens 0,5 m/s schwingt. Aus der Stille springt dasselbe Modell auf 1560 Hz, über
alle fünf Moden hinaus. Die Autoren nennen ihr Modell selbst empfindlich für den Anfangszustand. Für einen Kern, der Töne aus der Stille
beginnt, ist dieser Strahl ungeeignet.

## 3. Der Aufbau

- **Rohr:** Bohrung mit Löchern aus 38-2 als Reflexion (FIR, 2048 Takte je 48 kHz). Gegen die 3D-Rechnung der Autoren der Volksflöte −1 bis +8 Cent.
  Die Filter treffen die Bohrung bis 5 kHz auf 0,2 Cent. Ausnahme ist eine Stelle um 2,02 kHz an fünf Griffen: dort lief die Suche an den Rand
  ihres Fensters. Diese Stelle ist nicht einzeln geprüft.
- **Mund:** die Luftmasse als eigener Zustand (Trapezregel), parallel dazu der Widerstand, mit dem sie wie eine kleine Quelle abstrahlt.
- **Quelle:** K · d/dt tanh((η − y₀)/b), dazu der Verlust am Labium nach Verge. Gelöst im selben Takt mit einer Wurzel, ohne Iteration.
- **Strahl:** ein FIR von der Schnelle im Mund zur Auslenkung η am Labium. Alle Fassungen laufen durch denselben Code:

| Fassung | Weg von der Schnelle zur Auslenkung |
|---|---|
| Vorlage | h/U · e^(350 W), Laufzeit W/(0,4 U), Tiefpass bei 0,1 U/W |
| Schnelle | dasselbe ohne Tiefpass, Wachstum 0,4/h (Terrien) |
| Auslenkung | (1 − e^(μW) · e^(−iωW/c)) / (iω): die Luft im Mund trägt den Strahl mit, die Welle beginnt am Spalt dagegen (Fletcher & Thwaites 1979 Gl. 14 bis 16 und 37, Price u. a. 2015 Gl. 7, 8) |

## 4. Zwei Prüfungen

**Volksflöte** (Rucz & Kégl-Tourneix 2026): 17 Griffe, je 20 Drücke von 50 bis 6400 Pa, jeder Ton aus der Stille. Gezählt sind die Griffe mit einem
Fenster, in dem der Ton im Register der Quelle sitzt (±90 Cent). Der Druck ist dort nicht gemessen.

**Altblockflöte CL 417** (Maße und Töne nur lokal, FL4-1 a): Die Zeichnung nennt zu jedem Ton den Druck. Das ist die schärfere Prüfung: tief spielt
sie bei θ ≈ 10 im ersten Register, hoch bei θ ≈ 5 im zweiten (θ = Strahlgeschwindigkeit / (Frequenz · W)).

| Strahl | Volksflöte: Griffe | Blockflöte: am gemessenen Druck | bei 0,7- bis 1,4-fachem Druck | Blockflöte, Cent gegen gespielt (Register 1 / 2) |
|---|---|---|---|---|
| Vorlage | 17, aber alle zehn Töne der Register 2 und 3 nur bei θ 2 bis 3 | 0 von 27 | 3 | — |
| Schnelle | 10 | 16 | 17 | −66 / −53 |
| Auslenkung, c und μ nach Fletcher & Thwaites, b = 2h/5 | 15 | 1 | 7 | −79 / — |
| dasselbe, b verdoppelt, Quelle · 0,145 | 15 | 16 | 16 | −58 / −35 |
| Auslenkung, c = 0,30 U, b verdoppelt, Quelle · 0,145 | 16 | 19 | 25 | −37 / −27 |
| **Auslenkung, c = 0,35 U, b verdoppelt, Quelle · 0,145** | **17** | **18** | **27** | **−30 / −17** |
| Auslenkung, c = 0,40 U, b verdoppelt, Quelle · 0,145 | 17 | 15 | 22 | −25 / −8 |
| Auslenkung, c = 0,35 U, b verdoppelt, Quelle · 1 | 17 | 20 | 25 | −7 / −16 |

**Woher die drei Werte kommen**

| Wert | gewählt | Beleg |
|---|---|---|
| Geschwindigkeit der Welle c | 0,35 U | gemessen 0,4 (laminar) und 0,3 (turbulent), fast unabhängig von der Frequenz (de la Cuadra u. a. 2008); 0,3 bis 0,6 (Bastien u. a. 2025). **Innerhalb dieser Spanne angepasst** |
| Halbe Breite b am Labium | 2 · 2h/5 | Fletcher & Thwaites 1979 Fig. 9 messen das 1,75- und 2,25-Fache von 2h/5 |
| Stärke der Quelle | 0,145 | Price u. a. 2015, gemessen an einem Blockflötenkopf; die Autoren erklären den Faktor nicht |

**Tonhöhe der Volksflöte** in der Mitte des Fensters, gegen die Resonanz: +1 bis +17 Cent, gemessen −8 bis +32. Mit Quelle · 1 zieht der Strahl das
zweite Register um +9 bis +37 Cent hoch, gemessen sind dort −2 bis +7. Das spricht für den Faktor 0,145.

**Registerwechsel an A4** (gewählter Satz, Druck in Stufen): hinauf zwischen 540 und 605 Pa (θ 10,9 bis 11,5), zurück zwischen 340 und 300 Pa (θ 8,6
bis 8,1). Blanc u. a. 2010 nennen 7 < θ < 17 als üblichen Bereich, Auvray u. a. 2015 rechnen den Sprung bei 16 und zurück bei 12.

## 5. Geprüft und verworfen

- **Der Verlust des kleinen Strahls am halb offenen Daumenloch** (bei den Rohrblättern nötig, RO15 a): an der Blockflöte ändert er nichts. Mit und ohne
  Verlust, mit geteiltem und ungeteiltem Rohr kommen gleich viele Töne.
- **Das Daumenloch anders weit** (Durchmesser 1 bis 6 mm): mit dem Satz nach Fletcher & Thwaites bleibt das zweite Register in allen Fällen stumm.
- **Die Welle nach Fletcher & Thwaites um 20 bis 60 % schneller:** höchstens 20 von 27 Tönen.
- **Ein größerer Versatz y₀** (0,1 bis 0,4 mm) verschiebt die Register kaum.

## 6. Bauart

Gerechnet mit c = 0,30 U, b verdoppelt, Quelle · 0,145:

| Bauart | Rechenzeit | Blockflöte (am Druck / 0,7- bis 1,4-fach) | Tonhöhe der Volksflöte gegen 192 kHz |
|---|---|---|---|
| ganzes Rohr, 48 kHz | 0,64 % | 19 / 24 | bis 5 Cent tiefer |
| **ganzes Rohr, 96 kHz** | 1,3 bis 1,7 % | 19 / 25 | bis 2 Cent tiefer |
| ganzes Rohr, 192 kHz | 6,0 % | 19 / 25 | — |
| am Daumenloch geteilt, 96 kHz | nicht gemessen | 19 / 25 | — |

Mit dem gewählten Satz (c = 0,35 U): 17 / 26 bei 48 kHz, 18 / 27 bei 96 kHz; die Volksflöte spielt bei beiden 17 von 17.

Die Blockflötenzahlen der drei ersten Zeilen sind mit geteiltem Rohr im zweiten Register gerechnet; ungeteilt kommt bei 96 kHz dasselbe heraus. Kürzere
Filter verstimmen die Resonanzen (1024 Takte 2,6 Cent, 512 Takte 13,8 Cent) und sparen fast nichts. Die Zeiten sind der beste von fünf Läufen ohne
Taktprobe; Budget der Klasse ist 4,6 %.

## 7. Grenzen

- Die Geschwindigkeit der Welle ist an denselben zwei Instrumenten gewählt, an denen geprüft wurde. Eine dritte, unabhängige Prüfung ist die Querflöte
  in 38-4.
- Die Blockflöte klingt 30 (erstes) und 17 Cent (zweites Register) zu tief. Der Abstand der Register ist damit von 51 (Resonanz allein, 38-2) auf
  13 Cent geschrumpft; der Rest ist über die Länge zu stimmen.
- Die geraden Teiltöne sind mit y₀ = 0,1 mm schwach (zweiter Teilton um −30 bis −60 dB). Mit 0,4 mm liegt er an der Volksflöte bei −21 bis −44 dB. Das
  gehört zum Klang je Stärke in 38-4.
- Die höchsten Griffe der Volksflöte brauchen viel Druck (C♯7 6400 Pa). Ihr Aufschnitt ist mit 6,4 mm lang; gleiches θ verlangt Druck mit dem Quadrat
  der Länge.
- Der Druck ist in Stufen mit 10 ms Übergang geändert. Laufende Kurven (Crescendo, Vibrato) sind nicht geprüft.
- Die Ising-Zahl aus 38-2 ist weiter nicht an einer Quelle geprüft.

## 8. Haltepunkt

✅ **FL16 a und FL17 a** (Patrik S328, 2027-01-01). Der Kipppunkt von FL16 a greift an der Breite des Strahls, nicht an seiner Geschwindigkeit:
[Strahl an der Querflöte](2027-01-01_S328_strahl_querfloete.md), geändert durch FL18 a.

### FL16 — Welcher Strahl treibt die Flöten?

- **Ort:** der neue Kern der Klasse 9 (ab 38-6); heute `harvest/…/09_luftstrahl_rohr/Luftstrahl.cpp`, Zeilen 147 bis 151.
- **Heutiger Wortlaut:** „die Antwort des Strahls faellt bei hohen Frequenzen ab: erster Ordnung bei f_j = 0,1·U_j/W (offen; ohne sie schwang das Modell auf Moden um 3 kHz)“.
- **Problem:** Der Tiefpass hat keine Quelle, und mit ihm spielt die Blockflöte am gemessenen Druck keinen einzigen Ton im richtigen Register.
- **a (Empfehlung):** Der Strahl folgt der Auslenkung (Fletcher & Thwaites, Price), Welle 0,35 U, Breite 2 · 2h/5, Quelle · 0,145.
- **b:** wie a, aber Geschwindigkeit der Welle ganz nach Fletcher & Thwaites, ohne angepassten Wert.
- **c:** Der Strahl folgt der Schnelle ohne Tiefpass, wie in den veröffentlichten Modellen.
- **d:** Der Strahl der Vorlage mit Tiefpass.

**Warum die Empfehlung:** Nur a spielt beide Instrumente: 17 von 17 Griffen und 27 von 27 Tönen bei höchstens 40 % Abweichung im Druck. b kommt auf 15 und
16, c auf 10 und 17, d auf 17 (zehn davon in einem falschen Regime) und 3. Für b spricht, dass nichts angepasst ist. Das wiegt weniger, weil die
Messungen (0,3 bis 0,4, fast unabhängig von der Frequenz) der Formel widersprechen und das zweite Register der Blockflöte mit ihr fehlt. a kippt, wenn
die Querflöte in 38-4 mit denselben drei Werten ihre Register am gemessenen Druck nicht spielt; dann wird die Geschwindigkeit je Instrument belegt
oder neu hergeleitet.

### FL17 — Welche Bauart bekommt das Rohr?

- **Ort:** wie FL16; Vorbild `woodwind/Pipe` der Klasse 8.
- **Heutiger Wortlaut:** zehn Moden bei 48 kHz (`Luftstrahl.cpp`, `rohrModen`).
- **Problem:** Zehn Moden reichen an tiefen Tönen nicht bis in die hohen Teiltöne, und die Kürzung wirkt selbst wie ein Filter.
- **a (Empfehlung):** Reflexion des ganzen Rohrs als FIR, die Masse des Mundes als eigener Zustand, der Strahl als FIR, 96 kHz.
- **b:** dasselbe bei 48 kHz.
- **c:** zusätzlich am kleinen Loch geteilt, wie bei den Rohrblättern.

**Warum die Empfehlung:** a liegt mit 1,3 bis 1,7 % weit unter dem Budget von 4,6 % und trifft 192 kHz auf 2 Cent. b spart gut die Hälfte, kostet aber einen
Ton der Blockflöte und bis 5 Cent; außerdem rechnen die Rohrblätter wegen gespiegelter Teiltöne bei 96 kHz (RO20 a), und der Strahl ist ebenso
nichtlinear. c brachte an der Blockflöte nichts. a kippt auf c, wenn in 38-4 oder 38-5 ein Instrument mit kleinem Oktavloch ohne diesen Verlust sein
Register nicht hält.
