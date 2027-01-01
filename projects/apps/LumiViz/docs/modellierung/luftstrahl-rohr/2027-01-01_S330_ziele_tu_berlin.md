# Klasse 9, Luftstrahl: Ziele der Klangfarbe an den Aufnahmen der TU Berlin (38-4, FL22 a)

> **Sitzung:** S330 (2027-01-01), Opus 5.6; letzter Teilschritt von 38-4.  
> **Stand:** gemessen und gerechnet; FL24 a entschieden (§6).  
> **Davor:** [Ursache der Klangfarbe](2027-01-01_S329_ursache_klangfarbe.md) (FL21 a bis FL23 a).  
> **Gebaut:** nichts in den Bibliotheken.

## Ergebnis

- **Der Kipppunkt von FL22 a greift.** Im ff des zweiten Registers zeigt die TU-Flöte im Mittel über 32 Mikrofone dasselbe H3 wie Iowa und TinySOL
  (Abstand +1,6 dB). Das Modell liegt dort 7 bis 9 dB darüber, gegen jeden Zielsatz. H3 ist also ein Fehler des Modells und keiner der Aufnahmen.
- **Beim gleichen Pegel ist das Modell zu hell.** Gegen die TU-Töne im pp liegen H3 und H4 in allen drei Registern 7 bis 13 dB zu hoch. Die Aufnahmen von
  Iowa und TinySOL sind also nicht deshalb reiner, weil sie leiser gespielt wären.
- **Ein einzelner Mikrofonort ist ein schwaches Ziel.** Er verschiebt H3 im Registermittel um −9 bis +5 dB. Die echte Flöte hielte FL12 gegen ihr eigenes
  Richtungsmittel nur an 9 bis 18 von 32 Orten.
- **Gleiche Namen sind nicht gleiche Pegel.** Die TU-Flöte hat von pp nach ff 5,5 bis 9,8 LU, das Modell soll nach FL11 a 12 haben. Ihr pp liegt zwischen pp
  und mf des Modells.
- **Der Weg bleibt `s329/q_t.lst`.** Drei neue Suchen bringen keinen, der mehr Schwellen hält.

## 1. Messung

75 Einzeltöne (36 ff, B3 bis A♯6, und 39 pp, B3 bis D7), 32 Mikrofone in 2,06 m. Je Ton das Fenster der bisherigen Messkette (bis 6 dB unter dem lautesten
Stück), Rahmen von 12 Perioden, Teiltöne 1 bis 30 an der Tonhöhe des Rahmens. Die Leistung ist das Mittel über die Mikrofone: dieselbe Größe rechnet
das Modell.

| Prüfung | Ergebnis |
|---|---|
| bekanntes Signal mit Vibrato | H1 bis H6 auf 0,1 dB |
| Messprogramm der anderen Aufnahmen, 12 Töne, dieselben zwei Mikrofone | H1 bis H4 auf 0,1 dB, H5 bis H8 auf 1,4 dB |
| Schallleistung gegen die Tabelle der TU (A4 ff, deren Fenster) | −0,1 dB |
| Fenster der TU (`SteadyPart`) statt des eigenen, Registermittel H1 bis H4 | bis 1,5 dB |

**Grenzen:** ein Spieler, ein Instrument, kein mf. Die Töne im ff sind kurz (Fenster 0,2 bis 0,6 s) und laufen in der Tonhöhe bis 60 Cent. Im pp liegen H6 bis
H8 im zweiten und H4 bis H8 im dritten Register höchstens 10 dB über dem Rauschen zwischen den Teiltönen; sie sind dort eher Obergrenzen.

## 2. TU-Flöte gegen die bisherigen Ziele

TU minus Mitte von Iowa und TinySOL, Median je Register, dB:

| | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 | daneben (FL12) |
|---|---|---|---|---|---|---|---|---|---|
| Register 1, pp | −1,2 | **+8,3** | +1,2 | **+13,1** | −0,3 | **+7,6** | **+9,7** | +3,1 | 5 mit Schwerpunkt |
| Register 1, ff | +1,6 | −0,9 | +0,2 | **+3,7** | +3,1 | +4,9 | +4,2 | −0,7 | 1 |
| Register 2, pp | 0,0 | +2,1 | **+6,1** | **+5,0** | **+9,2** | **+6,7** | **+7,2** | +4,2 | 5 |
| Register 2, ff | +0,2 | −0,3 | +1,6 | +1,7 | −0,2 | −4,1 | −3,5 | **−5,6** | 1 |
| Register 3, pp | 0,0 | +1,4 | −2,7 | +0,5 | +2,9 | +0,9 | 0,0 | −1,4 | 0 |
| Register 3, ff | 0,0 | +1,1 | −1,5 | +2,7 | −4,8 | +1,2 | −1,5 | +0,8 | 0 |

- **Im ff bestätigt die TU-Flöte die alten Ziele** in allen drei Registern.
- **Im pp ist sie im ersten und zweiten Register heller**, weil sie dort lauter spielt: 5,5 und 6,5 LU unter ihrem ff statt 12.
- **Gegenprobe:** Zwischen pp und ff der TU auf den Pegel des mf gerückt (4,2 LU unter dem ff), liegt sie an H1 bis H3 höchstens 4,6 dB neben dem mf von Iowa
  und TinySOL. Die Zuordnung über den Pegel passt, die über den Namen nicht.

## 3. Was ein einzelner Mikrofonort ausmacht

Registermittel an einem Ort minus Registermittel über alle 32 Orte:

| | H2, 10 bis 90 % der Orte | H3, 10 bis 90 % | Orte, an denen FL12 hält |
|---|---|---|---|
| Register 1, pp / ff | −4,1…+2,9 / −2,5…+1,8 dB | −8,9…+5,3 / −8,1…+2,2 dB | 9 / 11 von 32 |
| Register 2, pp / ff | −2,5…+5,3 / −2,2…+4,2 | −7,6…+2,9 / −7,0…+3,2 | 12 / 12 |
| Register 3, pp / ff | −3,1…+3,7 / −6,3…+3,5 | −4,9…+3,8 / −5,3…+3,4 | 17 / 18 |

Iowa und TinySOL sind je ein Ort. Der mittlere Ort misst H3 um 0,3 bis 2,7 dB zu klein, weil wenige Orte den größten Teil der Leistung tragen. Der
Punkt 3 aus S329 („Ort der Mikrofone nicht ausgeschlossen“) erklärt damit an H3 im Mittel höchstens 3 dB und im ff des zweiten Registers nichts.

## 4. Das Modell

Weg `q_t.lst` aus S329 und drei Nachsuchen von dort aus. „TU am Pegel“ heißt: ff = TU ff, mf = TU auf 4,2 LU unter dem ff gerückt, pp = Iowa und
TinySOL, weil die TU-Flöte so leise nicht spielt. „Mitte der drei“ mittelt Iowa, TinySOL und TU nach dem Namen (mf ohne TU).

| | Schwelle | q_t (S329) | gegen TU am Pegel | dasselbe, Pegel der TU | gegen die Mitte der drei |
|---|---|---|---|---|---|
| Pegelziel im ff an C5 | – | −21 dB | −21 dB | −14,5 dB | −21 dB |
| Töne im Register | 185 | 185 | 185 | 185 | 185 |
| Dynamik pp nach ff, LU | 10–16 | 10,8 | **9,6** | **8,8** | **9,9** |
| Lautheit, Spanne und Sprünge | 5 Stärken | 4 (p nicht) | 4 (mf nicht) | 5 | 4 (p nicht) |
| in 150 ms, mf / ff | 85 % | 89 / 95 | 89 / 92 | 97 / 95 | 89 / 97 |
| Ansatz im pp, Median | – | 158 ms | 158 ms | 80 ms | 158 ms |
| ff gegen die TU, Register 1 / 2 / 3, LU | – | −5 / −7 / −10 | −6 / −7 / −11 | −3 / −4 / −5 | −5 / −7 / −11 |
| H3 im zweiten Register, pp / mf / ff, gegen die alten Ziele | ±3 dB | +8 / +6 / +9 | +9 / +6 / +9 | +15 / +9 / +10 | +10 / +6 / +8 |
| H3 im zweiten Register, ff, gegen die TU | ±3 dB | +7 | +7 | +8 | +7 |
| Gruppen gehalten: alte Ziele / Mitte der drei / TU am Pegel | 9 | 1 / 2 / 1 | 0 / 0 / 3 | 1 / 1 / 1 | 1 / 3 / 1 |
| Werte daneben, ebenso (von 81) | – | 17 / 17 / 20 | 24 / 24 / 18 | 30 / 27 / 35 | 21 / 17 / 22 |

- **Das erste Register im ff hält gegen die TU-Flöte ganz** (kein Wert daneben, an jedem Weg).
- **Der Pegel der TU kostet die Reinheit.** Mit dem Ziel −14,5 dB wird das Modell 2 bis 6 LU lauter, und fast doppelt so viele Werte liegen daneben.

**Beim gleichen Pegel**, Modell minus TU (Weg `q_t`, je Taste zwischen den fünf Stärken):

| TU-Ton | H2 | H3 | H4 | H5 | Tasten |
|---|---|---|---|---|---|
| Register 1, pp | +1,9 | +9,0 | +7,6 | +15,3 | 12 |
| Register 2, pp | +3,2 | +12,3 | +13,3 | +7,5 | 9 |
| Register 3, pp | +0,1 | +8,5 | +9,2 | +12,5 | 7 |

Das ff der TU erreicht das Modell nicht, dort gibt es keinen Vergleich. H2 stimmt, H3 bis H5 sind in jedem Register zu stark; im ersten und zweiten gilt das auch darüber.

## 5. Folge

Nach FL22 a geht es mit b weiter: **38-5**, H3 als bekannte Abweichung bis zum Kern (38-6, 38-7). Dorthin gehört der schärfere Befund: Nicht H3 im pp allein
ist zu stark, sondern H3 bis H5 in allen Registern beim gleichen Pegel, um 7 bis 15 dB. Eine Ursache muss Pegel **und** Reinheit zugleich richten. Der Wirbelverlust
allein tauscht das eine gegen das andere (S329 §4).

## 6. Haltepunkt

✅ **FL24 a** (Patrik S330, 2027-01-01).

**FL24, Ziele der Klangfarbe der Querflöte** (ändert die Ziele zu FL12 a, die Grenzen 3 dB / 5 dB / 1,22 bleiben). Heute: „Teiltöne je Register und Stärke gegen die
Mitte der Sammlungen“, das sind Iowa und TinySOL.

- **a (Empfehlung):** mf und ff gegen die TU-Flöte an ihrem Pegel, pp gegen die Mitte von Iowa und TinySOL.
- **b:** Mitte der drei Sammlungen nach dem Namen der Stärke, mf ohne TU.
- **c:** die alten Ziele bleiben, die TU-Flöte zählt nur als Pegel (FL21 a).

Für a: Das Modell rechnet das Mittel über alle Richtungen, und nur die TU-Aufnahmen messen es, mit geeichtem Pegel. Gegen a spricht, dass die Ziele im mf und ff dann an
einem Spieler und einem Instrument hängen und das mf zwischen zwei gemessenen Stärken gerechnet ist. Das wiegt weniger, weil Iowa und TinySOL das ff bestätigen (§2).
b mittelt im pp Töne, die 6 LU auseinander liegen. c prüft gegen zwei einzelne Orte, an denen auch die echte Flöte meist durchfiele. a kippt
auf b, wenn eine zweite Aufnahme mit vielen Mikrofonen im ff mehr als 3 dB neben der TU-Flöte liegt.

## 7. Nachrechnen

```text
octave-cli -q proben/2027-01-01_S330_tu_export.m <entpackte Aufnahmen> <ordner> <teil> 8     (acht Teile nebeneinander, 5 s)
python proben/2027-01-01_S330_tu_teiltoene.py <ordner> tu_flute.tsv                          (4 s; --test prüft die Kette)
python proben/2027-01-01_S330_tu_mikrofonort.py <ordner>                                     (§3, 5 s)
python proben/2027-01-01_S330_tu_vergleich.py tu_flute.tsv <ausgabe von tune> …              (§2, §4)
python proben/2027-01-01_S330_tu_vergleich.py tu_flute.tsv goals <ordner>                    (Ziele für polish)
```

Die Messwerte (`messwerte_S330/`) liegen nur lokal neben den Aufnahmen und im Archiv (CC BY-NC-SA); hier stehen Abstände. Die Wege der drei Suchen:
`.claude/handover/s330/`. Eine Suche dauert 1,5 bis 3 min.
