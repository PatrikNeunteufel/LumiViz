# Dämpfer je Teilton und Una corda im Diskant (31i-3, 31i-4)

> **Auftrag:** FW2 a, FW3 a, FW5 a (`docs/audio/Spielweisen_Konzept.md` §4.1), Stufe 31i  
> **Datum:** 2026-12-23 (Session 307, Opus 5.6)  
> **Stand:** gerechnet und am Kern gebaut; der Kipppunkt von FW3 a greift, der Umbau ist wieder herausgenommen  
> **Proben:** `proben/2026-12-23_S307_daempfer_gewicht.py` (Modell ohne Kern), `…_daempfer_einbau.py` (der Umbau am Kern, nicht angewendet), `…_daempfer_halbpedal.py`, `…_daempfer_zwischenform.py` (brauchen den Umbau mit Probe-Schaltern)  
> **Messung zum Vergleich:** Lehtonen, Askenfelt, Välimäki 2009, wie in der [Herleitung S305](2026-12-23_S305_herleitung_halbes_pedal.md)

## 1. Ergebnis

1. **Der Dämpfer wirkt weiter auf alle Teiltöne gleich.** Eine Dämpfung nach der Form der Schwingung unter dem Filz macht den
   ganz angelegten Dämpfer an G3 etwas besser, das halbe Pedal an G3 und die Berührung an G2 aber schlechter.
2. **Una corda macht C6 heller, weil der Grundton in eine Nullstelle der Hammerkraft rutscht.** Das ist kein Rechenfehler. Die
   Ursache ist der lange Kontakt des Hammers im Diskant, also dieselbe wie bei HS-4.

## 2. Dämpfer je Teilton

**Modell.** Der Filz ist ein zäher Widerstand, gleichmäßig über seine Länge [a, b] verteilt. Teilton k schwingt dort mit
sin²(kπx); sein Gewicht ist das Mittel davon über [a, b]. Als Bezug dient das kleinste Gewicht. Lage des Filzes: C1 192–290 von
1573 mm, G3 113–184 von 878 mm.

**Ganz angelegt**, Zeit für 60 dB in der Berührung und danach:

| Taste | gemessen | gleich für alle (heute) | mit Gewicht |
|---|---|---|---|
| G3 | 0,32 / 0,38 s | 0,40 / 0,39 s | 0,29 / 0,34 s |
| G2, Berührung | 0,70–0,75 s | 0,60 s | 0,46 s |

An C1 klingt mit Gewicht Teilton 7 langsamer ab als Teilton 8 (0,18 gegen 0,45), wie in der Messung.

**Halbes Pedal an G3**, mittlerer Faktor neben der Messung über sieben Stellungen (1,00 = getroffen):

| Rechnung | Berührung | danach |
|---|---|---|
| gleich für alle, Exponent 2,5 (heute) | **1,23** | **1,16** |
| Gewicht, bester Exponent (3,5) | 1,26 | 1,24 |
| Wurzel des Gewichts | 1,19 | 1,22 |
| Gewicht, das mit dem Pedalweg abnimmt, bester Fall | 1,25 | 1,25 |

Keine Fassung verbessert beide Abschnitte. Mit dem Gewicht fällt auch der Test „S306 halbes Pedal an G3“ (Stufe 7: 0,74 s,
verlangt sind mindestens 1,14 s). FW3 a nennt genau das als Kipppunkt: G2 und G3 liegen schlechter als heute. Es gilt deshalb b.

**Reichweite.** Verglichen sind zwei Tasten eines Flügels. Gerechnet ist nur ein gleichmäßig zäher Filz. Ein vorgespannter Filz, der sich
beim Anheben von einer Seite löst, ist als Kontakt je Saite in S305 gerechnet (rund 100 % der Echtzeit) und hier nicht wiederholt.

## 3. Una corda im Diskant

Gemessen am Kern, Stufe −8 dB, mit dem Fall `InstrumentModels S307 Una corda im Diskant` (`LUMIVIZ_UNA_MEASUREMENT=1`):

| C6 (Taste 84) | ohne | mit Una corda |
|---|---|---|
| Kontaktzeit × Grundfrequenz | 1,11 | 1,23 |
| Kraft des Hammers am Grundton | −43,1 dB | −49,9 dB |

Im Ton fällt der Grundton dadurch um 6,1 dB, Teilton 2 und 3 steigen um 8,6 und 7,9 dB. Der weichere Filz verlängert den Kontakt, wie er
soll. Weil der Kontakt an C6 aber schon länger ist als eine Schwingung des Grundtons, liegt dieser nahe der ersten Nullstelle
des Kraftspektrums. Das Bild ist an den Tasten 78 bis 90 gleich, ab 96 liegt der Grundton hinter der Nullstelle.

Zu ändern ist daran nichts für sich allein. Ein kürzerer Kontakt im Diskant (HS-4) nimmt den Effekt mit weg.
