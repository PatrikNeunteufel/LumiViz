# Warum das Tremolo zu tief klingt

> **Datum:** 2026-12-29 (Session 323, Opus 5.6)  
> **Stand:** Ursache belegt, Abhilfe nach BO48 a gebaut (§7)  
> **Programme:** `proben/2026-12-29_S323_tremolo.cpp`, `…_tremolo_bau.bat`, `…_tremolo.py` (Teile `ursache`, `abhilfe`, `pruefung`, `aufnahmen`, `klang`)  
> **Ausgaben:** `proben/2026-12-29_S323_tremolo_<teil>.txt`

## 1 Ergebnis

**Der Bogen drückt für seine Geschwindigkeit zu stark.** Zu viel Kraft verzögert das Losreißen der Saite, die Periode wird länger und der Ton tiefer. Zwei gesetzte Größen wirken zusammen:

- `tremoloForce` 2: die doppelte Kraft des gewöhnlichen Strichs. Sie wurde in 36-8a am Kern gewählt, weil damit mehr Perioden genau eine Gleitphase haben; gemessen ist sie nicht.
- Die Geschwindigkeit schwingt im Sinus, und ihre **Spitze** ist die Geschwindigkeit des gewöhnlichen Strichs. Im Mittel ist der Bogen damit um den Faktor 2/π zu langsam, an der Wende steht er, die Kraft bleibt.

Aufgefallen ist es nicht, weil der Wächter aus 36-8d nur verlangt, dass der Median unter 25 Cent liegt.

## 2 Wie gemessen wurde

Tonhöhe durch Autokorrelation in Fenstern von 35 ms (tief: fünf Perioden), je Ton der Median. Modell und Aufnahme mit derselben Messung. Die Probe rechnet mit den Bausteinen des Kerns, dem gestimmten Weg und dem Körper.
Sie trifft den Befund der [Hörliste](2026-12-29_S323_hoerliste_bogen.md) an Violine C5 (−27 gegen −28 Cent) und Viola F4 (−14 gegen −13); am Cello F3 gibt sie −23 statt −37 Cent. Dieser Unterschied ist nicht geklärt; die Hörliste hat Schwankung und eine
Anschlagstufe von −9 dB, die Probe nicht.

## 3 Aufnahmen (VSCO 2 CE, 113 Tremolo-Dateien)

Tremolo gegen andere Stricharten derselben Taste und Gruppe, Median in Cent:

| Gruppe | Tasten | Median | Spanne |
|---|---|---|---|
| Violine solo | 14 | −0,2 | −4,3 bis +3,2 |
| Violinen | 11 | −0,8 | −11,5 bis +3,4 |
| Bratschen | 12 | −1,5 | −9,2 bis +2,7 |
| Celli | 13 | −2,6 | −5,5 bis +13,2 |
| Kontrabass solo | 8 | **−13,0** | −29,9 bis +11,8 |

Am Kontrabass klingt auch die Aufnahme zu tief. Es sind acht Tasten eines Spielers mit großer Streuung.
Pegel und Helligkeit geben kein Ziel her: Tremolo gegen gehaltene Töne liegt je nach Gruppe und Stufe zwischen −14 und +10 LU, VSCO nennt keine Aussteuerung.

## 4 Ursache, mit Gegenproben

Median über zwölf Töne je Instrument in mf, Cent:

| Fassung | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|
| gewöhnlicher Strich | +0,3 | +1,5 | −1,9 | +3,7 |
| gewöhnlicher Strich, Kraft 2 | −8,8 | −7,8 | −9,6 | −4,5 |
| **Tremolo heute, Kraft 2** | **−17,3** | **−14,7** | **−23,2** | **−26,6** |
| Tremolo, Kraft 1 | −2,9 | −1,3 | −11,1 | −8,3 |
| Tremolo, Kraft 0,5 | +0,3 | +4,1 | −2,5 | +0,4 |
| Kraft 2, folgt der Geschwindigkeit | −10,2 | −9,5 | −15,1 | −13,9 |
| Kraft 2, Geschwindigkeit fast rechteckig | −10,1 | −5,8 | −13,6 | −8,9 |
| Kraft 2, halbe Rate | −15,8 | −14,1 | −21,0 | −12,8 |
| Kraft 2, ohne Torsion | −19,9 | −16,0 | −21,0 | −20,9 |

- Die Abweichung wächst mit der Kraft und verschwindet mit ihr. Auch der gewöhnliche Strich wird mit doppelter Kraft tief.
- Um die Wende (kleine Geschwindigkeit) ist der Ton tiefer als in der Mitte des Strichs: Violine −23 gegen −14, Cello −31 gegen −19.
- Rate und Torsion erklären es nicht.

## 5 Abhilfen

Geprüft an anderen Tasten als bei der Suche: 16 Töne mal fünf Stärken je Instrument. Reihenfolge Violine / Viola / Cello / Kontrabass.

| Fassung | Median, Cent | Töne über 10 Cent | LU gegen gewöhnlichen Strich | Helligkeit gegen gewöhnlichen Strich | Anteil mit einer Gleitphase |
|---|---|---|---|---|---|
| heute: Spitze 1, Kraft 2 | −13,8 / −13,8 / −12,3 / −13,8 | 61 / 54 / 53 / 49 % | −2,6 / −2,5 / −3,0 / −3,1 | 1,09 / 1,19 / 1,23 / 1,30 | 0,37 / 0,30 / 0,22 / 0,12 |
| Spitze 1, Kraft 1 | −3,0 / −0,7 / −6,6 / −5,5 | 17 / 10 / 33 / 28 % | −4,4 / −4,5 / −4,9 / −5,9 | 1,08 / 1,16 / 1,21 / 1,33 | 0,25 / 0,26 / 0,13 / 0,07 |
| Spitze 1, Kraft 0,7 | −1,6 / +0,8 / −3,0 / −1,1 | 3 / 1 / 10 / 10 % | −6,4 / −5,9 / −6,9 / −8,0 | 1,09 / 1,19 / 1,24 / 1,40 | 0,14 / 0,15 / 0,07 / 0,05 |
| **Spitze π/2, Kraft 1** | **−0,9 / +1,1 / −2,5 / 0,0** | **4 / 1 / 7 / 11 %** | **−1,5 / −1,8 / −3,0 / −4,4** | 1,10 / 1,20 / 1,30 / 1,51 | 0,16 / 0,15 / 0,07 / 0,04 |
| Spitze 2, Kraft 1 | 0,0 / +1,9 / −0,9 / +2,3 | 1 / 4 / 0 / 10 % | −0,2 / −0,4 / −2,5 / −3,7 | 1,14 / 1,23 / 1,41 / 1,51 | 0,11 / 0,11 / 0,04 / 0,04 |

Die Schwankung des Pegels im Strich bleibt bei allen Fassungen auf 1 dB gleich (Violine 8, Viola 9 bis 10, Cello und Kontrabass 6 dB; Aufnahmen 6 bis 12 dB).

**Preis jeder Abhilfe:** Noch weniger Perioden haben genau eine Gleitphase, der Ton kann rauer sein. Nach BO31 a ist das beim Tremolo kein Ziel.

## 6 Grenzen (vor dem Bau)

- Nichts gehört.
- Gerechnet ohne die langsame Schwankung und ohne den Weg der App; nach einem Umbau ist am Kern und an der Hörliste nachzumessen.
- An Cello F3 bleiben mit der empfohlenen Fassung −7 (mf) und −10 Cent (f).

## 7 Gebaut (BO48 a)

Der Bogen schwingt im Sinus mit der **mittleren** Geschwindigkeit des gewöhnlichen Strichs (Spitze π/2), die Kraft ist die des gewöhnlichen Strichs (`tremoloForce` 1). Gestimmt werden musste nichts neu: kein gestimmter Wert hängt am Tremolo.

**Am Kern**, alle Töne des Wächters in drei Stärken, Violine (drei Körper), Viola, Cello: Betrag der Abweichung im Median 1 bis 4 Cent, 90 % der Töne unter 4 bis 11. Der Wächter verlangt jetzt höchstens 8 und 15 Cent statt 25 im Median; die alte Fassung mit 12 bis 14 Cent wäre damit rot. Pegel gegen *Arco* in ff −1,1 bis −4,9 LU.

**Über den Weg der App**, Klänge der Hörliste in mf (Autokorrelation, Median in Cent):

| Klang | vorher | jetzt | Aufnahme |
|---|---|---|---|
| Violine C5 | −28 | +0,8 | +0,5 |
| Viola F4 | −13 | +1,2 | – |
| Cello F3 | −37 | **−17,5** | – |
| Violinen C5 | – | +3,8 | −0,6 |
| Violen C5 | – | +6,1 | −0,9 |
| Celli C4 | −24 | +1,7 | −0,7 |
| Kontrabass C2 | – | −2,7 | −12,6 |
| Kontrabässe C2 | – | +10,4 | – |

**Offen: Cello F3.** Der Ton liegt einen Halbton unter dem Wolfton (F♯3 bis G3). Auch das Pizzicato, ganz ohne Bogen, liegt dort bei −9 Cent, das Spiccato bei −10. Das spricht für den Körper als zweite Ursache; geprüft ist es nicht.
