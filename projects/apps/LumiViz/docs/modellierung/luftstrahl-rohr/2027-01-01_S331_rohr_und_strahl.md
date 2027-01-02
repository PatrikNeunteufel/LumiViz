# Klasse 9, Luftstrahl: Rohr und Strahl im Kern (38-7a, 38-7b)

> **Sitzung:** S331 (2027-01-01), Opus 5.6; Schritte 38-7a und 38-7b des [Teilplans](2027-01-01_S331_teilplan_kern.md).  
> **Stand:** 38-7a und 38-7b fertig; der Kern rechnet mit 96 kHz (FL33 a, §5).  
> **Code:** `InstrumentModels/woodwind/FlutePipe`, `AirJet`; Tests `*38-7a*`, `*38-7b*`; Probe
> [`2027-01-01_S331_kern_vergleich.cpp`](proben/2027-01-01_S331_kern_vergleich.cpp).

## 1. Ergebnis

- **Rohr (38-7a):** Die Filter treffen die Minima von Mund und Bohrung auf 3 Cent, sind passiv und geben den Schall von Mund, Löchern und Ende zusammen ab.
  Alle 37 Griffe der Querflöte sind in 0,34 s gerechnet, erlaubt waren 3 s: **kein Haltepunkt**.
- **Strahl (38-7b):** Mit demselben Rohr gleicht der Zeitschritt dem Prüfstand: Shakuhachi, Blockflöte und Pfeife auf 0,13 Cent, im Pegel meist unter 0,1 dB
  (größter Abstand 0,65 dB).
- **Der Prüfstand hatte an der Querflöte einen Fehler im Filter** (§3). Die Register bleiben gleich, die Klangfarbe im pp nicht.
- **Rate:** 96 kHz liegt rund dreimal näher am auskonvergierten Ton als 48 kHz. Beide halten 4,6 % der Echtzeit (§4).

## 2. Was gebaut ist

- `FlutePipe`: Im Zeitschritt bleiben die Masse der Luft im Mund und ihre Abstrahlung, alles dahinter ist ein Filter wie beim Rohrblatt (`Pipe`). Gerechnet wird je
  gespieltem Griff. Ein Griff mit offenem Daumenloch als Registerloch wird dort geteilt (`Flute::divides`).
- `AirJet`: Die Antwort des Strahls hängt nur an der Laufzeit T und an b/W. Sie liegt auf einem Raster aus beiden, gefüllt nach Bedarf und für alle Töne gemeinsam.
  Ein bewegter Strahl ist eine Mischung der Nachbarn, jede Millisekunde neu.
- Hinter der Welle folgt ein langer, glatter Rest, bis zu einem Fünftel der Antwort. Kürzen würde den Ton ändern. Ab 2,7 ms teilen sich darum vier Werte einen Beiwert:
  das spart ein Viertel bis ein Drittel der Rechenzeit, der Ton bleibt gleich.
- Die Hilfen zum Bau der Filter (`causalFir` u. a.) sind aus `Pipe.cpp` in `PipeFilterTools.hpp` umgezogen, unverändert; die Fälle 37-7 sind grün.

## 3. Der Fehler im Filter des Prüfstands

`fluteFilter` (S328) bildet die Reflexion hinter dem Mundloch mit `fixedFir`. Was die Bandgrenze vor die Zeit null legt, wird dabei weggeworfen. An der Querflöte ist das
viel, weil die Reflexion hinter dem Mundloch bis zum Ende des Bandes nahe 1 bleibt:

| Abstand zur genauen Reflexion | 100 Hz | 2 kHz | 6 kHz | 15 kHz |
|---|---|---|---|---|
| Prüfstand, 96 kHz | 0,026 | 0,026 | 0,026 | 0,029 |
| Bibliothek, 96 kHz | 0,0001 | 0,0002 | 0,001 | 0,007 |
| Prüfstand, 48 kHz | 0,059 | 0,059 | 0,063 | 0,097 |
| Bibliothek, 48 kHz | 0,0001 | 0,0014 | 0,014 | 0,046 |

Die Bibliothek legt den weggeworfenen Teil auf die ersten zwei Werte (`causalFir`, 37-7c). Damit der Filter nirgends mehr zurückgibt, als er bekommt, wird er dort
nachgestellt, wo er sonst über 1 läge (gemessen 1,03 bei 35 kHz).

**Folgen für S328 bis S331**, alle Tasten bei pp, mf, ff mit denselben Einstellungen, ohne Geräusch:

| | Register | Tonhöhe (Median / größte) | Pegel (Median / größter) | H3 / H4 / H5 / H6 im pp |
|---|---|---|---|---|
| Querflöte | 0 von 111 anders | 2,9 / 8,1 Cent | 1,1 / 4,2 dB | −1,7 / −2,7 / −4,5 / −6,4 dB |
| Altflöte | 0 von 111 anders | 0,4 / 1,1 Cent | 0,2 / 0,7 dB | unter 1 dB |
| Shakuhachi | 0 von 75 anders | 0,0 / 0,1 Cent | 0,0 / 0,7 dB | 0 |

Die Befunde zu Registern und die Entscheide FL16 a bis FL29 a hält das aus. Die **Zahlen** zur Klangfarbe der Querflöte sind im pp zu hell angegeben: H3 bis H6 lagen dort
im Prüfstand 2 bis 6 dB zu hoch (im mf 0,5 bis 2,6 dB). Die bekannte Abweichung zu H3 bis H5 (FL24 a) wird dadurch kleiner, verschwindet aber nicht; 38-7e misst sie am Kern neu.

## 4. Rate

**Register** mit Geräusch und Schwankung nach FL27 a und FL28 a, Einstellungen aus 38-4 und 38-5 (nicht neu gestimmt):

| | 96 kHz: pp / mf / ff | 48 kHz: pp / mf / ff |
|---|---|---|
| Querflöte, je 111 | 100 / 109 / 106 | 110 / 111 / 108 |
| Altflöte, je 74 | 74 / 74 / 74 | 74 / 74 / 73 |
| Shakuhachi, je 75 | 68 / 72 / 72 | 67 / 72 / 73 |
| Blockflöte, 81 | 81 | 81 |
| Pfeife, 122 | 122 | 122 |

**Abstand zu 192 kHz**, Schall außen, ohne Geräusch (Median):

| | Tonhöhe 48 / 96 | Teiltöne unter 4 kHz 48 / 96 | 4 bis 10 kHz 48 / 96 |
|---|---|---|---|
| Querflöte | 2,1 / 0,7 Cent | 0,42 / 0,15 dB | 1,42 / 0,47 dB |
| Altflöte | 1,2 / 0,4 Cent | 0,24 / 0,08 dB | 0,52 / 0,18 dB |
| Shakuhachi | 1,4 / 0,5 Cent | 0,18 / 0,06 dB | 0,52 / 0,19 dB |
| Pfeife | 1,1 / 0,4 Cent | 0,15 / 0,05 dB | 0,51 / 0,18 dB |

Ohne Geräusch verliert 48 kHz gegen 96 kHz an der Altflöte 7 von 111 Tönen, an der Querflöte einen. Gefaltete Anteile entscheiden nicht: Zwischen den Teiltönen liegt bei
beiden Raten im Median −79 bis −87 dB.

**Rechenzeit** für 1 s Ton auf einem Thread, mit Geräusch und Schwankung, ohne das Auslesen für die Rate der Ausgabe:

| | 96 kHz | 48 kHz |
|---|---|---|
| Querflöte | 2,0 % | 0,9 % |
| Blockflöte | 1,8 % | 0,9 % |
| Blockflöte, geteiltes Rohr (schwerster Fall) | 3,0 % | 1,5 % |
| erster Ton überhaupt, Raster noch leer | bis 3,8 % | bis 2,0 % |

## 5. FL33: Rate der Rechnung

Entschieden: **a** (Patrik S331, 2027-01-01).

- **a (Empfehlung):** Der Kern `jetPipe` rechnet immer mit 96 kHz wie `reedPipe` (RO20 a) und gibt in der Rate der Ausgabe aus.
- **b:** Der Kern rechnet mit 48 kHz.

Kipppunkte: nach b, wenn der fertige Kern an einem Instrument über 4,6 % der Echtzeit kommt oder der Stimmer das pp der Querflöte bei 96 kHz nicht hält, bei 48 kHz aber schon.

## 6. Geprüft

Release-clang: alle 1189 Unit-Fälle grün. Testing-MSVC: die 37 Fälle `*37-7*` und `*38-*` grün. Nicht gefahren: Integration und Referenz (kein Aufrufer außerhalb der
Bibliothek geändert; `Pipe.cpp` nur umgezogen).
