# Bogenführung: Ansatz und Bogenwechsel (36-6)

> **Datum:** 2026-12-28 (Session 319, Opus 5.6)  
> **Stand:** entschieden: BO19 a, BO20 a, BO21 a (§6); gebaut wird es im Kern in 36-7  
> **Programme:** `proben/2026-12-28_S319_ansatz.cpp` (Bau `…_S319_ansatz_bau.bat <ordner>`), `proben/2026-12-28_S319_lampis.py`; Laufskripte
> und Ergebnisse lokal unter `.claude/handover/s319/` (`ansatz.py`, `a1_suche.py` bis `a8_spaet.py`)

## 1 Frage

Wie beginnt der Bogen einen Ton, damit er rechtzeitig anspricht, und wie kehrt er um (F-4 a)? Maßstab für den Ansatz ist BO4 a: Die Tonhöhe steht
nach 90 ms oder 18 Perioden (das längere) an 85 % der Töne. Für den Bogenwechsel gibt es keine Schwelle.

## 2 Was gemessen ist

| Aussage | Quelle |
|---|---|
| Bei einfachen Strichen bleibt die Kraft fast gleich, der Bogen beschleunigt etwa gleichmäßig aus der Ruhe; gute Ansätze liegen in einem Keil von Kraft über Beschleunigung | Guettler, nach Mansour 2016 §5.2 |
| Zulässige Beschleunigung umgekehrt proportional zur Masse der schwingenden Saite; die Saite verträgt beim Abbremsen mehr als beim Anfahren | Guettler 2010, S. 81–82 |
| Cello: 1,15–3,5 N und 0,15–3,15 m/s² „commonly used by musicians“ (Angabe der Autoren, nicht gemessen) | Lampis u. a. 2024 (bs23) |
| Umkehr von +50 % auf −50 % der Geschwindigkeit in rund 150 ms, davor und danach flach, eine einzige Beschleunigungsspitze (Cello, zehn Fachspieler) | Verrel u. a. 2013 (bs23, nicht gegengelesen) |
| Beim Wechsel am Frosch vergrößern die Spieler kurz den Abstand zum Steg | Askenfelt 1988, Textebene |

## 3 Das Modell gegen gemessene Ansätze

Lampis u. a. haben eine Cello-G-Saite an starren Enden mit fester Kraft und fester Beschleunigung angestrichen (β = 0,0786, Zenodo 13374477, je
Saite eine Messreihe mit rund 990 Strichen). Messung und Modell laufen durch dieselbe Erkennung. Anteil der Striche, die nach höchstens
20 Perioden Helmholtz spielen, bei 0,4 bis 0,8 m/s²:

| Kraft | Saite A | Saite B | Saite C | Saite D | Modell |
|---|---|---|---|---|---|
| 0,8–1,2 N | 0 % | 8 % | 67 % | 0 % | 8 % |
| 1,2–1,6 N | 17 % | 12 % | 100 % | 25 % | 42 % |
| 1,6–2,0 N | 92 % | 92 % | 100 % | 83 % | 83 % |
| 2,0–2,5 N | 75 % | 100 % | 81 % | 83 % | 100 % |
| 2,5–3,2 N | 100 % | 100 % | 71 % | 96 % | 100 % |

Bei 1,3 bis 1,9 m/s² und 2,5 bis 3,2 N gelingen gemessen 35 / 77 / 67 / 48 %, im Modell 25 %. Über alle Striche sind es gemessen 27 / 41 / 43 / 30 %,
im Modell 24 %. **Das Modell zeigt denselben Keil und ist bei schneller Beschleunigung etwas strenger als die Saiten.** Kraft- und
Beschleunigungsbereich der Messreihen und des Modells sind nicht genau gleich, die Gesamtzahlen deshalb nur grob vergleichbar.

## 4 Der Ansatz

Weg der Stärke nach BO18 a aus S318, jede dritte Taste (150), fünf Stärken: 714 von 750 Fällen; wo 7,0 m/s nicht hielt, ist ff mit 5,5 m/s
gerechnet. Die 36 übrigen hielten schon in S318 bei keinem Versuch, 25 davon bei ff; sie fehlen in allen Anteilen dieses Abschnitts. Die
Tonhöhe ist nach demselben Verfahren gemessen wie an den Aufnahmen in 36-2, hier an der Stegkraft statt am Schall. „Hält“ heißt: BO4 a erfüllt und
danach Helmholtz bis zum Ende.

| Beschleunigung | alle | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|---|
| je Taste und Stärke gestimmt | **95 %** | 98 | 97 | 99 | 87 |
| Gesetz 0,092 · (F / Saitenmasse)^0,75 · β | 89 % | 97 | 93 | 90 | 74 |
| fester Wert je Stärke (0,7 · 1 · 1,4 · 2 · 1,4 m/s²) | 82 % | 87 | 87 | 89 | 63 |
| 1 m/s² wie in S318 | 78 % | 82 | 80 | 82 | 67 |

- **Gestimmt** heißt: zehn Beschleunigungen von 0,5 bis 11 m/s², gewählt nach der eigenen Kraft, den Nachbarn und ±10 % Kraft (an Violine und Viola
  nur bei f und ff), Anlauf höchstens 0,65 s, bei Gleichstand nahe 150 ms. Median 0,7 · 1,0 · 1,4 · 2,0 · 2,0 m/s² von pp bis ff, Anlauf 139 bis 180 ms.
- **Genau eine Gleitphase** innerhalb derselben Zeit, die strengere Forderung, halten 77 %. Vorher gleitet die Saite mehrfach, wie bei echten
  Ansätzen (Guettler & Askenfelt lassen 50 bis 90 ms zu).
- **Abweichungen, die nicht in die Wahl eingingen** (238 Fälle, unverändert 93 %): Kraft ±5 % 86 / 89 %, Tempo ±10 % 89 / 89 %,
  Beschleunigung +10 % 86 %. Am Kontrabass 62 bis 76 % statt 79 %: Dort sind die Fenster schmal und fleckig.
- **Kraftspitze am Anfang** (1,5- und 2,2-fach) und **größerer Anfangsabstand** (1,5- und 2,2-fach) bringen an 16 Probetasten nichts: 61 von 79 Fällen
  mit einer Gleitphase ohne beides, 23 bis 37 mit größerem Abstand (dort an den weiten Abständen nicht gerechnet). Fest bleibende Kraft genügt.
- **Was nicht hält:** 33 Fälle, davon 27 ohne Helmholtz innerhalb des Laufs (0,4 bis 2 s). Sie halten zwar nach langem Einschwingen (S318, bis 3 s),
  sprechen aber nicht an. 23 der 33 liegen am Kontrabass, fast alle bei f und ff.

**Größte Stärke, die hält und anspricht** (Zahl der Tasten je v / β):

| | 7,0 | 5,5 | 4,3 | 2,5 oder weniger |
|---|---|---|---|---|
| Violine | 26 | 5 | 4 | 3 |
| Viola | 24 | 7 | 3 | 3 |
| Cello | 26 | 8 | 2 | 1 |
| Kontrabass | 6 | 13 | 11 | 8 |

**Was die Forderung nach dem Ansprechen gegen BO18 a ändert** (Umfang pp bis ff als 20 · lg(v / β), nicht als Pegel gerechnet; `a9_bo20.py`):

| | leiser geworden | um | Umfang Median, BO18 a → mit Ansprechen | unter 14 dB |
|---|---|---|---|---|
| Violine | 7 von 38 | 2,1–4,7 dB | 18,8 → 18,8 dB | 3 |
| Viola | 5 von 37 | 2,1–6,8 dB | 18,8 → 18,8 dB | 3 |
| Cello | 2 von 37 | 2,1 und 9,1 dB | 18,8 → 18,8 dB | 1 |
| Kontrabass | 16 von 38 | 2,1–8,9 dB | 16,7 → 15,7 dB | 8 |

Für die 25 Tasten ohne ff-Fall ist nach BO18 a 4,3 m/s angenommen. Elf weitere Tasten des Kontrabasses liegen mit 14,6 dB knapp über den 14 LU
aus BO3-1 a. Zwischenwerte (etwa 3,4 m/s) sind nicht gerechnet, der Stimmer findet sie.

## 5 Der Bogenwechsel

Die Geschwindigkeit läuft gerade durch null. 238 Fälle; „hält danach“ heißt Helmholtz bis zum Ende.

| Fassung | hält danach | Violine / Viola / Cello / Kontrabass | Tonhöhe höchstens so lange weg wie BO4 a, danach Helmholtz | Umkehr ±50 %, Median / 90 % |
|---|---|---|---|---|
| **mit der gestimmten Beschleunigung des Ansatzes** | **90 %** | 100 / 92 / 95 / 74 | 70 % | 152 / 246 ms |
| immer 150 ms | 86 % | 100 / 97 / 82 / 66 | 67 % | 150 ms |
| gestimmt, Kraft in der Mitte auf das 0,6-Fache | 84 % | 95 / 88 / 87 / 67 | 75 % | 152 / 246 ms |
| gestimmt, Abstand kurz bis 1,4-fach | 87 % | 93 / 88 / 90 / 74 | 51 % | 152 / 251 ms |
| immer 50 ms | 64 % | 85 / 75 / 52 / 45 | 62 % | 50 ms |

- Die gestimmte Beschleunigung ergibt von selbst die gemessene Dauer der Umkehr. Teilweise ist das eingebaut: Bei Gleichstand bevorzugt die Wahl
  einen Anlauf von 150 ms.
- Der Pegel liegt rund 150 ms lang mehr als 6 dB tiefer, weil der Bogen in dieser Zeit unter der halben Geschwindigkeit fährt. In der Mitte bleibt die
  Saite kurz am Bogen haften. Nachklang von Körper und Raum überbrückt das; gehört hat es niemand.
- Die Kraft kurz zu senken verkürzt die Zeit ohne feste Tonhöhe (36 statt 60 ms), kostet aber an tiefen Saiten Halt.

## 6 Entschieden (Patrik, S319)

- ✅ **BO19 a, Ansatz:** Der Stimmer bestimmt je Taste und Stärke die Beschleunigung, die auch bei ±10 % Kraft hält, mit höchstens 0,65 s Anlauf
  und bei Gleichstand nahe 150 ms. Kraft und Abstand bleiben beim Ansatz gleich. Verworfen: b (Gesetz, 89 %, Kontrabass 74 %), c (fester Wert je
  Stärke, 82 %). Kippt auf b, wenn benachbarte Tasten hörbar verschieden ansprechen.
- ✅ **BO20 a, größte Stärke** (ergänzt BO18 a): ff ist je Taste die größte Stärke, die hält **und nach BO4 a anspricht**, höchstens 7,0 m/s; die
  Stufen darunter teilen den Bereich bis pp gleichmäßig in dB. Verworfen: b (ff bleibt, 20 der 125 gerechneten ff-Fälle ohne rechtzeitiges
  Ansprechen, 12 davon am Kontrabass). Kippt, wenn der Kontrabass mit mehr als 8 N besser anspricht; dann zuerst die Kraftgrenze ändern.
- ✅ **BO21 a, Bogenwechsel** (führt F-4 a aus): Der Bogen bremst und beschleunigt mit der gestimmten Beschleunigung des Ansatzes gerade durch null;
  Kraft und Abstand bleiben gleich. Verworfen: b (immer 150 ms, hält danach 86 %), c (Kraft kurz auf das 0,6-Fache, 84 %). Kippt auf c, wenn der
  Wechsel in Hörproben als Loch auffällt.

**Berichtigung zur Vorlage im Chat:** Dort stand der Verlust von BO20 a gegen 7,0 m/s statt gegen BO18 a (Kontrabass 17,6 auf 14,4 dB, 19 Tasten unter
14; an den übrigen Instrumenten 34 Tasten leiser) und 26 statt 20 Tasten ohne Ansprechen im ff. Richtig sind die Zahlen in §4; der Preis von a ist
kleiner als vorgelegt.

## 7 Grenzen

- Mit der neuen Teilung der Stufen (BO20 a) ist nichts gerechnet: An Tasten mit kleinerem ff liegen p bis f auf anderen Werten als in §4. Das prüft
  der Stimmer in 36-7.
- Gerechnet ist jede dritte Taste, der Wechsel an jedem dritten dieser Fälle. Die Wahl wurde an denselben Läufen getroffen, an denen die 95 % gemessen
  sind; die Abweichungen in §4 zeigen, wie viel davon trägt.
- Der Ton wird an der Stegkraft gemessen, der Körper wirkt nur auf die Saite zurück.
- Auf- und Abstrich sind im Modell gleich; Frosch und Spitze gibt es nicht.
- Die Kraftgrenze des Kontrabasses (8 N) ist gesetzt. Mit mehr Kraft könnte er besser ansprechen (Keil in §3).
