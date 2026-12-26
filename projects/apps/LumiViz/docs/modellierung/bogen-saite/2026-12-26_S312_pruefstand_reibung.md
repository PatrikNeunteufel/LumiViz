# Prüfstand der gestrichenen Saite: Saite, drei Reibgesetze (36-3)

> **Datum:** 2026-12-26 (Session 312, Fable 5.2)  
> **Stand:** gerechnet; Abb. 3b und 3c der Quelle getroffen; **BO6 a entschieden (Patrik S312): thermisch-elastoplastisch**  
> **Programme:** `proben/2026-12-26_S312_pruefstand.cpp` (gebaut mit `…_pruefstand_bau.bat`), Auswertung `proben/2026-12-26_S312_*.py`  
> **Zahlen:** [Vergleiche](proben/2026-12-26_S312_vergleiche.txt), [Raster](proben/2026-12-26_S312_raster_klassen.txt),
> [Abb. 3 gelesen](proben/2026-12-26_S312_abb3_gelesen.txt), [Körper](proben/2026-12-26_S312_koerper_cello.txt)

Quellen: Galluzzo, Woodhouse, Mansour 2017 (GWM17); Mansour 2016 (Dissertation); van Walstijn u. a. 2026 (vW26); Galluzzo 2003;
Schoonderwaldt u. a. 2008. Formeln und Tabellen sind am Seitenbild gelesen.

## 1 Was der Prüfstand rechnet

- **Saite:** Schnellewellen zwischen Bogenpunkt und den Enden. Die Reflexionsfilter folgen der steifen, gedämpften Saite
  (Dispersion aus T, m, EI; Güte je Frequenz aus η_F, η_B, η_A). Torsion läuft als eigenes Wellenpaar mit fester Güte. Am
  Bogenpunkt gilt v = v_h + f · (1/2Z₀ + 1/2Z_T).
- **Reibung:** klassische Kurve (GWM17 Gl. 1) und rekonstruierte Kurve (Gl. 2), beide mit Friedlander-Hysterese; dazu das
  thermisch-elastoplastische Gesetz nach vW26 (Gl. 8 bis 32, Tab. 1), implizit je Takt, mit **einem** Kontaktpunkt.
- **Steg:** starr oder mit einem Körper aus 55 Moden (§2, Punkt 2).
- **Zwei Abläufe:** (A) wie die Quelle: Start aus der Helmholtz-Bewegung, 2 s halten, die letzten 0,25 s werten. (B) wie die
  Messung in vW26: Bogen aus der Ruhe, gleichmäßig beschleunigt, dann konstant, 1,5 s.
- **Schwingungsform:** aus der Stegkraft, nach der Beschreibung in Galluzzo 2003 §4.2.3 nachgebaut (`…_regime.py`): Glätten über
  β · T₀, Rücksprünge je Periode zählen, Periodizität aus der Autokorrelation. Dieselbe Auswertung taugt für Messdaten.

## 2 Funde an den Quellen

1. **GWM17 Tab. 1 nennt „Torsional wave speed 758 m/s“. Gemeint ist die Torsions-Grundfrequenz 758 Hz.** Mansour 2016 S. 70 gibt für
   die Nylon-D-Saite c_R/c_T = 5,14, also 5,14 · 146,8 = 755 Hz, und schreibt in Kap. 3.3.1 „758 Hz … to the fundamental frequency“.
2. **Die Rechnungen hinter Abb. 3b bis 3d koppeln die Saite an einen Cellokörper** (GWM17 S. 4; Mansour 2016 S. 49: 67 Moden bis
   2 kHz, 166 statistische bis 7 kHz, nicht tabelliert; es ist Mansours Cello, nicht das der Messung, S. 171). Mit starren Enden
   liegt die Mindestkraft nach Mansour „well below the limit of the grid“. Abb. 2.13a der Dissertation ist eine Vektorgrafik und
   enthält die Admittanz des Modells als Linienzug mit 1813 Punkten. Daran sind 55 Moden angepasst (`…_koerper_fit.py`): Fehler
   im Betrag im Mittel 0,5 dB, höchstens 3,1 dB.
3. **Abb. 10 von vW26 liegt nicht auf einem regelmäßigen Kraftraster** (je Strich die gemittelte gemessene Kraft). Ein Vergleich
   Punkt für Punkt geht nur mit den Messdaten selbst (Zenodo 17782538, §5); die Grenzlinien aus bs21 sind die gröbere Probe.
4. **vW26 rechnet mit vier Kontaktpunkten über 10 mm Bogenbreite, der Prüfstand mit einem.** Am Fall der Abb. 6 (β 0,075, 2,15 N)
   spielt die Saite Helmholtz wie dort; die Spitzentemperatur ist 56 °C statt 66 °C, f/f_b am größten Gleiten 0,42 statt 0,57.
5. **Die rekonstruierte Kurve stammt aus den Messungen, gegen die Abb. 3a sie prüft** (erster Rücksprung am selben Prüfstand,
   GWM17 S. 5). Die Konstanten des thermischen Gesetzes sind an den Messungen der G-Saite gewählt (vW26 Tab. 1). Unabhängig
   ist also jeweils nur der Vergleich über Kreuz.

## 3 Saite ohne Bogen

Gegen f_n = n f₀ √(1 + B n²) und die Güte nach Tab. 1 (D-Saite) und vW26 Tab. 1 (G-Saite, η_F und η_B getauscht):

| Prüfung | Tonhöhe | Güte |
|---|---|---|
| Schleife (Frequenzgang der Filter), D-Saite, β 0,02 / 0,09 / 0,18, 44,1 / 48 / 96 kHz, Teiltöne bis 13,7 kHz | höchstens 0,006 Cent | höchstens 0,8 % |
| Schleife, G-Saite, β 0,075, 48 und 96 kHz, bis 6,7 kHz | höchstens 0,006 Cent | höchstens 0,6 % |
| am gerechneten Ton (Kraftstoß, 8 s), D-Saite, Teiltöne 1 bis 15, 48 und 96 kHz | höchstens 0,004 Cent | höchstens 0,5 % |
| Torsion, Schleife, Moden 1 bis 10 | höchstens 0,8 Cent | höchstens 0,7 % |

Am Ton lassen sich nur Teiltöne messen, die länger als 0,1 s klingen; darüber gilt die Schleife. Bei 44,1 bis 60 kHz und β unter
0,03 ist die Strecke Bogen–Steg nur 3 bis 7 Takte lang: mit starrem Steg bleibt die Schleife genau, mit Körper wird das kurze
Filter nicht mehr passiv (Betrag bis 1,07). Läufe mit Körper rechnen deshalb bei 192 kHz.

## 4 Abb. 3b und 3c nachgestellt

D-Saite, v_B 0,05 m/s, 20 × 20 Punkte (β 0,02 bis 0,18, 0,1 bis 3 N), Ablauf A. Die Abbildung ist Zeichen für Zeichen aus dem
Seitenbild gelesen (`…_abb3_lesen.py`; je Teilbild 17 bis 21 Zeichen liegen unter der roten Linie und zählen nicht). Gezählt wird in
drei Gruppen: Helmholtz, S-Bewegung, alles andere.

| Rechnung | gegen | gleiche Gruppe | Helmholtz in beiden / in einem (Jaccard) |
|---|---|---|---|
| klassisch, **Körper**, 192 kHz | Abb. 3b | **89,7 %** | 0,86 |
| klassisch, starr, 60 kHz | Abb. 3b | 78,1 % | 0,70 |
| rekonstruiert, **Körper**, 192 kHz | Abb. 3c | **85,6 %** | 0,82 |
| rekonstruiert, starr, 60 kHz | Abb. 3c | 55,2 % | 0,48 |
| Kreuzprobe: klassisch, Körper | Abb. 3c | 55,5 % | 0,41 |
| Kreuzprobe: rekonstruiert, Körper | Abb. 3b | 58,0 % | 0,50 |

- **Mit starren Enden stimmt nur die obere Grenze** (samt den Säulen der S-Bewegung in 3c). Unten spielt die Saite bis 0,1 N
  Helmholtz, mit rundem Knick. Die untere Grenze der Abbildungen kommt vom Körper.
- **Mit Körper liegen beide Grenzen im Mittel einen Rasterschritt (20 %) unter der Abbildung.** Der Rest: der Körper ist an einer
  gezeichneten Kurve angepasst, die Regime-Erkennung ist nachgebaut, die Quelle rechnet bei 60 kHz.
- Was die Quelle „dauerndes Gleiten“ nennt, heißt hier meist „nicht einzuordnen“ oder Mehrfachgleiten; das fällt in dieselbe Gruppe.

## 5 Die drei Gesetze gegen Messungen und Zielgrößen

| Zielgröße | klassisch | rekonstruiert | thermisch |
|---|---|---|---|
| D-Saite am Cello, Messung Abb. 3a (Stab statt Bogen), gleiche Gruppe | 42,3 % | 74,4 % | 67,4 bis 68,7 % |
| dieselbe Messung, Rechnungen der Quelle (Abb. 3b / 3c / 3d) | 48,5 % | 75,9 % | 74,9 % (ihr thermisches Gesetz) |
| G-Saite, starre Enden, Messlinien vW26, 40 × 40, β unter 0,15, Helmholtz ja oder nein gleich | 74,1 % | 63,1 % | **82,9 %** |
| obere Grenze, Rechnung durch Messlinie (Median) | 0,44 | 0,24 | 0,63 |
| untere Grenze, Rechnung durch Messlinie (Median) | 1,76 | 1,70 | 1,61 |
| Anteil Helmholtz aus der Ruhe (β unter 0,15, 0,2 bis 6,5 N) | 28 % | 18 % | 37 % |
| untere Grenze bei 0,05 / 0,1 / 0,2 m/s, auf β 0,1 umgerechnet | 0,20 / 0,41 / 0,86 N | 0,24 / 0,40 / 1,36 N | 0,21 / 0,30 / 0,69 N |
| Einsatz innerhalb 184 ms (18 Perioden, BO4 a), Anstrich 0,5 m/s²: Punkte von 400 | 35 | 0 | 35 |
| dasselbe, Anstrich 2 m/s² | 16 | 0 | 27 |
| gleiche Gruppe bei 44,1 / 48 / 96 kHz wie bei 192 kHz | 89 / 90 / 91 % | 95 / 94 / 94 % | 94 / 94 / 96 % |
| Rechenzeit der Reibung bei 48 kHz, ein Thread (Saite allein 1,8 %) | 0,2 % | unter 0,1 % | 4,6 % |

**Punkt für Punkt gegen die Messdaten Zenodo 17782538** (G-Saite Typ B, starre Enden, Bogen am Roboterarm; 4 × 1600 Striche,
[Ausgabe](proben/2026-12-26_S312_zenodo_vergleich.txt)). Je Strich β, die gemittelte gemessene Kraft und der gemessene Verlauf
des Bogens; Messung und Rechnung laufen durch dieselbe Regime-Erkennung. Gleiche Gruppe, dahinter Jaccard für Helmholtz:

| Bogen (Ordner) | Helmholtz gemessen | klassisch | rekonstruiert | thermisch |
|---|---|---|---|---|
| 0,05 m/s (`v1`) | 51,7 % | 68,8 % · 0,50 | 70,6 % · 0,52 | **80,4 % · 0,67** |
| 0,10 m/s (`v2`) | 42,7 % | 68,9 % · 0,45 | 67,5 % · 0,31 | **80,1 % · 0,60** |
| 0,15 m/s (`v4`) | 36,5 % | 71,2 % · 0,43 | 68,3 % · 0,19 | **79,3 % · 0,55** |
| 0,20 m/s (`v3`) | 26,1 % | 76,8 % · 0,37 | 76,0 % · 0,17 | **83,1 % · 0,49** |
| Helmholtz in der Rechnung, 0,05 / 0,1 / 0,15 / 0,2 m/s | | 37 / 33 / 30 / 20 % | 33 / 15 / 8 / 5 % | 42 / 32 / 28 / 18 % |

- Alle drei Gesetze spielen an weniger Punkten Helmholtz als die Messung. Das thermische folgt dem Gang mit der
  Bogengeschwindigkeit, die rekonstruierte Kurve bricht mit ihr ein.
- Einsatz an den Punkten, die in Messung und Rechnung Helmholtz erreichen (Median, vom Beginn der Bogenbewegung): gemessen
  0,37 bis 1,0 s, thermisch 0,25 bis 0,47 s, klassisch 0,33 bis 0,53 s, rekonstruiert 0,41 bis 1,14 s. Der Bogen beschleunigt in
  der Messung langsam (0,08 bis 0,43 m/s², aus dem Verlauf gelesen).
- Die Saite der Rechnung ist die G-Saite aus vW26 Tab. 1, die gemessene ist Typ B mit hoher Spannung (Grundton gemessen 98,2
  bis 98,8 Hz, gerechnet 97,9 Hz). Ihre Werte sind nicht eingesetzt.
- Die Ordner tragen andere Geschwindigkeiten als die Beschreibung des Datensatzes: `v1` 0,05, `v2` 0,10, `v3` 0,20, `v4` 0,15 m/s
  (aus der Spalte der Bogengeschwindigkeit).

- **D-Saite:** Der Körper der Rechnung ist Mansours Cello, die Messung lief an einem anderen. Die drei Varianten des thermischen
  Gesetzes (mit und ohne Bogenhaar, Kontaktbreite 10 und 1 mm) liegen zwischen 62 und 69 %.
- **G-Saite:** Ablauf B mit 0,5 m/s² bis 0,1 m/s. Über β 0,15 misst man S-Bewegung; dort stimmt keines der drei (46 bis 58 %).
  Die Messlinien sind von den Autoren „approximate“ gezogen.
- **Bogengeschwindigkeit:** Gemessen hängt die Mindestkraft zwischen 5 und 20 cm/s nicht an ihr (Schoonderwaldt u. a. 2008,
  S. 619). Die Reibkurven verdoppeln sie mit der Geschwindigkeit, wie Schelleng es sagt. Das thermische Gesetz steigt von 5 auf
  10 cm/s um das 1,5-Fache, von 10 auf 20 cm/s um das 2,3-Fache. Keines trifft die Messung, das thermische liegt am nächsten.
- **Einsatz:** Zeit vom ersten Gleiten, bis jedes Fenster von 8 Perioden Helmholtz zeigt. Im Median dauert es an den Punkten,
  die Helmholtz erreichen, 28 bis 52 Perioden (klassisch, thermisch) und 89 bis 92 (rekonstruiert). Das Raster deckt die ganze
  Ebene aus β und Kraft; ein Spieler wählt Kraft und Beschleunigung passend. Die Zahl taugt zum Vergleich der Gesetze, nicht
  als Urteil gegen BO4 a.
- **Rechenzeit:** Der thermische Löser braucht je Takt 5,6 Auswertungen der Kopplung und 26 innere Schritte; er ist nicht
  auf Tempo gebaut. Die Grenze des Kerns in 36-7 ist 4,6 % für alles.

## 6 Was nicht geprüft ist

- **Messdaten Zenodo 17782538:** nur dieser eine Teil (Saitentyp B); die Werte der gemessenen Saite sind nicht eingesetzt, und
  der Vergleich läuft bei 48 kHz mit einem Kontaktpunkt. Das Archiv wird gestreamt, nicht entpackt (`…_zenodo_verdichten.py`,
  17 min).
- **Ansatz nach Lampis** (Zenodo 13374477, im Archiv) und Guettler-Diagramme (Kraft über Beschleunigung): nicht gerechnet.
- **Schoonderwaldt Tab. VII in Zahlen** (Violine D, c_lower 0,69 mN): nur die Abhängigkeit von der Bogengeschwindigkeit ist
  geprüft, an der G-Saite; eine Violinsaite ist nicht gerechnet.
- **Bogenbreite:** ein Kontaktpunkt. Der Unterschied zur Rechnung in vW26 (§2, Punkt 4) ist nicht aufgelöst.
- **Stoffwerte:** die Konstanten des thermischen Gesetzes sind gewählt, nicht gemessen (bs21); andere Saiten als G sind
  damit nicht belegt.
- **Runde Helmholtz-Bewegung bei kleinem β:** die Erkennung nimmt sie nach dem Hub, nicht nach der Stufengröße.

## 7 Entscheid BO6

✅ **BO6 a** (Patrik S312): **Der Kern `bowedString` rechnet die Reibung thermisch-elastoplastisch nach van Walstijn u. a. 2026
(Gl. 8 bis 32, Konstanten Tab. 1), mit einem Kontaktpunkt, implizit je Takt.** Die klassische Kurve bleibt als Vergleich in den
Proben. In 36-7 wird der Löser auf Tempo gebaut und seine Rechenzeit vorgelegt (heute 4,6 % der Echtzeit bei 48 kHz allein für
die Reibung). Grund: an der unabhängigen Messung (G-Saite, starre Enden, echter Bogen, 6400 Striche) trifft das Gesetz 79 bis
83 % der Punkte, die klassische Kurve 69 bis 77 %, die rekonstruierte 68 bis 76 %; es hat die höchste obere Grenze, den größten
Helmholtz-Bereich aus der Ruhe und folgt dem Gang mit der Bogengeschwindigkeit. Verworfen: b (rekonstruierte Kurve — aus den
Messungen der D-Saite hergeleitet, an der G-Saite die schwächste, bricht mit der Bogengeschwindigkeit ein), c (klassische Kurve
— obere Grenze bei der halben gemessenen Kraft). Kippt auf c, wenn der Löser nicht deutlich unter die Grenze des Kerns kommt;
wird unsicher, wenn Violine und Kontrabass andere Konstanten verlangen (die vorhandenen sind an einer Cello-G-Saite gewählt).
Der Eintrag im Konzept §6b steht aus (Übersicht S311).
