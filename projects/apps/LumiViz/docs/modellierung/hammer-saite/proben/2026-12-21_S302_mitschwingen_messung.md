# Mitschwingen des Flügels: zwei Wege gemessen (31e-1)

> **Datum:** 2026-12-21 (S302, Agent A, Opus 5.5)  
> **Auftrag:** Messteil von Stufe 31e nach UF9 a (`docs/audio/Spielweisen_Konzept.md` §4.1)  
> **Probe:** `2026-12-21_S302_mitschwingen_probe.cpp`, Daten aus `…_daten.py`, Bau mit `…_bau.bat`  
> **Status:** Messung, kein Entscheid; am Programm ist nichts geändert

## Ergebnis

- **Nach dem Kriterium von UF9 a gilt die Summe.** Direkt in jeden Ton gerechnet braucht das Mitschwingen das
  5,0- bis 5,9-Fache der heutigen Rechenzeit (erlaubt ist das Doppelte).
- **Die Summe** braucht das 1,22- bis 1,39-Fache, rund 0,06 s je Sekunde Klang auf einem Thread (bis 2 kHz), und das
  1,06-Fache an Speicher. Sie rechnet jeden Stegpunkt einzeln, ohne eine Faltung je Taste.
- **Offen ist die Stärke der Kopplung.** Aus dem gerechneten Körper ohne freie Größe genommen klingt das Mitschwingen so laut
  wie das Stück selbst (+0,2 dB). Das ist zu viel, und die Ursache ist belegt (unten).

## Was gerechnet wird

Einseitig nach Bank, Zambon & Fontana 2010, ohne Rückwirkung (UF8 a), aber mit dem Körper je Stegpunkt:

1. Die Stegkraft einer Taste regt die Moden des Körpers an ihrem Stegpunkt an (Steinway D, `amStegpunkt`).
2. Die Moden geben die Auslenkung an jedem der 88 Stegpunkte. Der Anteil der eigenen Kraft an der eigenen Saite wird
   abgezogen, denn der Ton trägt ihn schon.
3. Jede offene Saite schwingt mit ihren eigenen Chor-Moden (`hammerTeiltonModen`), angeregt am bewegten Ende.
4. Ihre Stegkraft geht durch dieselben Moden des Körpers zu den zwei Hörorten.

Offen ist eine Saite, solange das Pedal getreten oder ihre Taste gehalten ist, ab Taste 89 immer. Gerechnet wird bei 6 kHz bis
2 kHz (210 Moden des Körpers, 2023 der Saiten) oder bei 12 kHz bis 5 kHz (820 und 4621).

**Belegkraft:** Moden, Formen und Abstrahlung gerechnet; Saiten und Abklingen aus den Kurven des Flügels (gemessen oder mit
Quelle); die Kopplung folgt aus beidem und ist an keiner Aufnahme mit Pedal geprüft.

**Falle für den Bau:** Am bewegten Ende zählt je Teilton ω² / (ω_k² − ω²), nicht ω_k² / (ω_k² − ω²). Mit der zweiten Form
trägt jeder Teilton einen statischen Anteil; über 88 Saiten in gleicher Phase lag das Mitschwingen 18 dB **über** dem Stück.

## Stück und Bedingungen

Nocturne Op. 9 Nr. 2 (`nocturne_demo.lvloop`), Pedal zu 52 % der Zeit getreten, 59 Pedalfenster. Gemessen sind die ersten
10 und 30 s, das Tempo fest (die Tempo-Spur ist nicht gelesen). Ein Thread, Release-Schalter mit Clang; die Probe selbst mit AVX2.
Andere Läufe belasteten den Rechner, die absoluten Zeiten schwanken deshalb bis zum Dreifachen; die Verhältnisse sind je Lauf
am selben Stand gemessen und halten.

## Rechenzeit, Speicher, erster Ton

| 30 s Ausschnitt, bis 2 kHz | heute | in jeden Ton, direkt | in jeden Ton, gemerkte Antworten | Summe |
|---|---|---|---|---|
| Rechenzeit gegen heute | 1 | 5,5 / 5,9 / 5,9 | 1,07–1,08, dazu einmal 0,22 s je Taste | 1,28 / 1,22 / 1,39 |
| s je s Klang (ruhigster Lauf) | 0,27 | 1,50 | 0,30 | 0,06 dazu |
| Speicher gegen heute | 1 | 1,58 | 1,19 | 1,06 |
| erster Ton | 0,07 s | 0,22–0,34 s | rund 0,3 s (geschätzt) | nicht gemessen |
| gehaltene Tasten | – | ja | nein | ja |

Bis 5 kHz (10 s): Summe 2,8-fach (0,47 s je s Klang), in jeden Ton direkt 23-fach. Der Pegel des Mitschwingens ist dabei
derselbe (−9,3 gegen −9,4 dB): über 2 kHz trägt es in der Energie fast nichts.

**Verschiedene Töne im ganzen Stück** (1287 Noten; Speicher nach der Länge der Probe, 48 kHz stereo):

| Name trägt | Töne | Speicher |
|---|---|---|
| wie heute (Taste, Stufe, Haltezeit) | 506 | 830 MB |
| dazu die Pedalfenster über dem Ton | 644 | 986 MB |
| dazu die gehaltenen übrigen Tasten | 1138 | 1534 MB |

In jeden Ton voll eingerechnet läge das Stück über 1 GB, der Rückfrage aus UF9 a. Als zusätzliche Schicht bei 6 kHz neben dem
unveränderten Ton kostet es nur rund ein Fünftel mehr.

## Prüfungen

- **Linear:** Die Summe der Einzeltöne trifft den Bus auf −45 bis −67 dB (einfache Genauigkeit; ein nach dem Ende des Tons
  abgeschnittener Rest).
- **Körper:** Die Quellen durch den modalen Körper gegen die Faltung der App: −0,5 dB (der Rest liegt über 2 kHz).
- **Boden je Stegpunkt bei der Summe:** geht, über die Moden des Körpers statt einer Faltung je Taste. Die vorgemerkte Näherung
  mit gemitteltem Boden ist nicht nötig.
- **Gehaltene Tasten außer dem Pedal:** Ihr Anteil liegt 11 bis 21 dB unter dem ganzen Mitschwingen.
- **Gemerkte Antworten:** Bei dauernd getretenem Pedal treffen sie die Summe auf −33 dB. Mit wechselndem Pedal bleiben −8,5 dB
  Fehler (Pegel −0,4 dB). Mehr Lagen für den Dämpfer ändern daran nichts. Vermutete, nicht belegte Ursache: Das Pedal schneidet
  hier die Kraft statt der Auslenkung, der Nachklang des Körpers an der Kante fehlt.

## Die Stärke der Kopplung

Der Körper gibt auch den Verlust jeder Saite am Steg. Er müsste in den gemessenen Abklingzeiten enthalten sein, also kleiner sein
als ihr ganzer Verlust. An Teilton 1 passt das meist (in 1/s, Körper gegen Kurven: Taste 57 1,82 / 1,73, 69 1,06 / 1,21,
81 2,57 / 2,42), nicht aber an 93 (7,9 / 1,8). **Über alle 1143 Teiltöne bis 2 kHz liegt er bei 20 % darüber, im Höchstfall
23-fach.** Dort nimmt die mitschwingende Saite mehr auf, als sie nach ihrem Abklingen darf, und ohne Rückwirkung bremst sie
nichts.

| Kopplung (30 s) | Mitschwingen gegen das Stück |
|---|---|
| aus dem Körper, ohne Grenze | +0,2 dB |
| je Teilton begrenzt: Verlust am Steg höchstens der ganze Verlust der ersten Stufe | −7,5 dB |
| je Teilton begrenzt: höchstens erste minus zweite Stufe | −16,7 dB |

Die dritte Fassung lässt die Bass-Saiten bis Taste 37 und die meisten bis 48 ganz stumm, weil die Kurven dort keinen Unterschied
der Stufen am Steg tragen; sie ist deshalb als Maß ungeeignet. Die zweite ist die schwächste Annahme, die keine Saite über ihren
gemessenen Verlust hinaus koppelt. Sie bleibt eine obere Schranke, kein Messwert.

## Nicht gemessen

- Der Klang ist nicht gehört und an keiner Aufnahme mit und ohne Pedal geprüft; *Salamander* gibt dafür nichts her.
- Kein Lauf im Programm: weder Tonspeicher noch Ton-Threads noch Audio-Callback; „Zeit bis zum ersten Ton“ der Summe offen.
- Die Tempo-Spur, das ganze Stück am Ton, halbes Pedal, die Zeit der Dämpfer (Pedal hier im Raster von 21 ms).
- Der statistische Teil des Körpers über 5 kHz und die Steife der weggelassenen Moden über der Grenze.
