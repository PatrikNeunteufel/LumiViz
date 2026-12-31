# Klasse 8, Rohrblatt: Schwankung und Atemgeräusch (37-7e)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; fünfter Schritt des [Teilplans des Kerns](2026-12-30_S326_teilplan_kern.md).  
> **Stand:** erledigt; mit den gestimmten Kurven nachgemessen, dabei der Tenor nachgestellt ([37-7f §4](2026-12-31_S326_stimmer.md)).  
> **Code:** `woodwind/ReedPipe`, `woodwind/Reed`, Gruppe *Breath* in `woodwind/ReedPipeCore` (`InstrumentModels` 0.87.0); Tests `*37-7e*`.  
> **Proben:** `proben/2026-12-30_S326_atem.cpp` (messen, `…_bau.bat`), `…_atem_ziele.py`, `…_atem_schwankung.py`, `…_atem_anpassen.py`.

## Ergebnis

| Prüfung | Ergebnis |
|---|---|
| Schwankung von Tonhöhe und Pegel bis 8 Hz, je Instrument und Stärke | auf Faktor 2 wie gemessen |
| Geräusch zwischen den Teiltönen, 1 bis 4 kHz | auf 8 dB wie gemessen |
| Töne im Register, ohne Zufall / zwei Saaten | 917 / 915 / 912 von 940 |
| Rechenzeit mit Zufall und laufenden Linien | 1,7 bis 2,0 % der Echtzeit, mit geteiltem Rohr 4,1 bis 4,3 % (Grenze 4,6 %) |
| Ohne Saat | jeder Ton Abtastwert für Abtastwert wie ohne diese Werte |

Die Grenzen (Faktor 2, 8 dB) sind die des Blechs (34m-10d-3).

## 1. Die Aufnahmen

1058 gehaltene Töne ohne Vibrato: Iowa (Klarinette, Sopran, Alt, Oboe, Fagott), TinySOL (Klarinette, Alt, Oboe, Fagott), VCSL (Tenor). Gemessen mit derselben Kette wie der Kern
(`InstrumentMeasure/SustainedTone`). Das Fagott von Iowa trägt in der Liste noch das Kennzeichen „mit Vibrato“, das 37-1 §2 widerlegt hat; es zählt hier mit.

**Berichtigung zu 37-1:** Dort schwankt der Pegel der Saxophone von Iowa zwischen 8 und 20 Hz um bis zu 1,1 dB, zehnmal so stark wie bei TinySOL. Das war ein Messfehler: Die
Töne sind hart geschnitten, und das Fenster reichte bis in die Stille. Seit das Fenster an beiden Enden 0,2 s Abstand hält, sind es 0,05 bis 0,13 dB, wie bei TinySOL. Die
Pegelwerte von Iowa in 37-1 §7 sind deshalb zu groß.

Mediane je Sammlung, Schwankung in den Bändern 0–2 / 2–8 / 8–20 Hz:

| Instrument, mf | Sammlung | Tonhöhe [Cent] | Pegel [dB] | Geräusch 1–2 / 2–4 / 4–8 kHz [dB gegen den Ton] |
|---|---|---|---|---|
| Klarinette | Iowa | 1,2 / 0,7 / 0,3 | 0,23 / 0,10 / 0,05 | −46 / −45 / −48 |
| | TinySOL | 2,6 / 0,6 / 0,3 | 0,76 / 0,13 / 0,06 | −45 / −46 / −54 |
| Sopran | Iowa | 2,7 / 0,8 / 0,4 | 0,28 / 0,10 / 0,05 | −50 / −46 / −48 |
| Alt | Iowa | 1,6 / 0,8 / 0,4 | 0,45 / 0,22 / 0,09 | −42 / −40 / −46 |
| | TinySOL | 1,5 / 0,3 / 0,1 | 0,40 / 0,06 / 0,04 | −44 / −42 / −47 |
| Tenor | VCSL | (nachgestimmt) | 0,56 / 0,19 / 0,08 | −41 / −37 / −48 |
| Oboe | Iowa | 1,1 / 1,0 / 0,4 | 0,28 / 0,18 / 0,07 | im Boden der Aufnahme |
| | TinySOL | 1,8 / 0,8 / 0,3 | 0,65 / 0,22 / 0,08 | −46 / −47 / −51 |
| Fagott | Iowa | 1,0 / 1,9 / 0,4 | 0,49 / 0,19 / 0,07 | −52 / −57 / −60 |
| | TinySOL | 1,5 / 0,7 / 0,3 | 0,35 / 0,11 / 0,04 | −48 / −54 / −58 |

pp und ff gibt `atem_ziele.py` aus.

## 2. Was der Kern rechnet

- **Tonhöhe:** ein langsamer Zufall in Cent, über denselben Weg wie *pitch*.
- **Pegel:** ein zweiter, unabhängiger Zufall auf der Stärke, also auf Druck und Lippe zusammen. Nur auf dem Blasdruck wirkt er je Taste sehr ungleich, an der Klarinette
  im mf mit demselben Wert 0,13 bis 1,43 dB statt 0,60 bis 0,86 dB, und verstimmt an der Oboe und am Fagott um bis zu 6 Cent mehr. Dieser Weg ist wieder ausgebaut.
- **Glättung bei 10 Hz:** Ohne sie klingen die Schritte des Zufalls selbst als Rauschen zwischen den Teiltönen.
- **Geräusch:** ein Drucksprung ε · ½ρU² im Mundstück mit der Geschwindigkeit U des Strahls, durch einen Bandpass mit der Mitte K · U.
- **Saat je Vorkommen** wie am Blech (SA1 a): Jede Note klingt etwas anders, dieselbe Stelle bei jedem Abspielen gleich.

Die Werte je Instrument (pp / mf / ff):

| | Tonhöhe [Cent] | Stärke | Ecke [Hz] | ε | K [Hz je m/s] | Q |
|---|---|---|---|---|---|---|
| Klarinette | 2,5 / 3,0 / 3,3 | 0,024 / 0,047 / 0,069 | 0,2 | 0,0012 / 0,0055 / 0,0148 | 4 | 3 |
| Sopran | 1,9 / 3,9 / 3,8 | 0,054 / 0,047 / 0,065 | 0,5 / 0,2 / 0,2 | 0,0030 / 0,0082 / 0,0129 | 9 | 3 |
| Alt | 1,9 / 2,2 / 2,2 | 0,063 / 0,058 / 0,061 | 0,2 / 0,2 / 0,4 | 0,0025 / 0,0114 / 0,0149 | 3 | 0,7 |
| Tenor | 1,9 / 2,2 / 2,2 | 0,063 / 0,055 / 0,051 | 0,5 | 0,0100 / 0,0346 / 0,0230 (seit 37-7f; davor 0,0100 / 0,0146 / 0,0142) | 4 | 3 |
| Oboe | 2,3 / 1,9 / 2,1 | 0,046 / 0,033 / 0,031 | 1 | 0,0097 / 0,0113 / 0,0241 | 14 | 1,4 |
| Fagott | 3,0 / 1,9 / 2,0 | 0,049 / 0,037 / 0,032 | 1 / 1 / 0,5 | 0,0180 / 0,0320 / 0,0339 | 18 | 4 |

**Angenommen am Tenor:** die Schwankung der Tonhöhe (vom Alt, weil VCSL nachträglich gestimmt ist) und alles im pp (dafür gibt es keine Aufnahme). VCSL nennt keine Stärken;
seine zwei Lagen sind als mf und ff genommen.

K und Q sind angepasste Zahlen, keine Aussage über den Strahl: Mehrere Paare liegen im Fehler gleichauf (1,6 bis 4,3 dB). Am Alt ist der Fehler mit 4,3 dB am größten, weil sich
Iowa und TinySOL dort im pp um 13 bis 15 dB widersprechen.

## 3. Grenzen der Prüfung

- **Nur ruhige Tasten:** Mit den ungestimmten Lippen vom Prüfstand sind je nach Instrument und Stärke 6 bis 34 % der Töne schon ohne Zufall unruhig. Angepasst
  und geprüft ist an den ruhigen; der Wächter sucht sie selbst und verlangt mindestens vier von zwölf. Nach 37-7f sollten alle ruhig sein.
- **Über 8 kHz** ist das Geräusch zu schwach: an der Oboe um 9 bis 21 dB, an der Klarinette um 3 bis 20 dB. Angepasst ist nur von 250 Hz bis 8 kHz.
- **Klarinette im pp:** Der Pegel schwankt unter 2 Hz um 1,0 dB, gemessen sind 0,5 und 0,9 dB. Der Ton setzt sich dort auch ohne Zufall noch langsam.
- **Der weiche Ansatz** ist mit Zufall nicht über alle Töne geprüft.

## 4. Offen

- **37-7f:** Schwankung und Geräusch nach dem Stimmen nachmessen; der Wächter soll dann alle Tasten nehmen; weicher Ansatz mit Zufall.
- **Blech:** Die Zielwerte aus S279 stammen zum Teil ebenfalls von Iowa und benutzen dasselbe Fenster. Ob der Fehler aus §1 auch sie trifft, ist nicht geprüft.
