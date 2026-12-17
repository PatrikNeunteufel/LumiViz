# Proben S281: die Linie *lip* am Ton, zwei Kanäle mit demselben Muster

> **Sitzung:** LumiViz S281, 2026-12-17 (Anlass: Patriks Loops `trumpet_experiment` und `kuehreihen_appenzeller_demo2`)  
> **Rechenweg:** wie die App — `LumiViz.UnitTests` (Release-clang, Stand `9b129cff`), Fall „Loop Werte: ein Loop als WAV“
> mit `LUMIVIZ_LOOP_WAV`; ausgewertet je 25 ms (Pegel, Grundton über die Autokorrelation)  
> **Probe-Loops und Skripte:** nur im Scratchpad der Sitzung (`mach_lippenrampe.py`, `mach_kanalpaar.py`,
> `analyse_trp.py`, `vergleiche_paar.py`), nicht archiviert — aus den Angaben unten neu zu bauen

## 1. *lip* über einen gehaltenen Ton

Ein Ton von 8 s, *breath* ohne Punkte (1), Anschlag 1; *lip* 1 s bei 0, dann in 6 s gleichmäßig auf −1200 bzw. +1200 Cent.

| Instrument, Ton | Richtung | Tonhöhe, solange der Ton hält | Ton reißt ab bei *lip* | danach |
|---|---|---|---|---|
| Posaune B♭3 (233 Hz) | ab | −30 / −56 / −65 / −74 Cent bei −50 / −150 / −200 / −350 | ≈ −400 … −450 | F3 (−495 … −576 Cent), bei ≈ −1050 wieder Abriss, dann B♭2 (−1190) |
| Posaune B♭3 | auf | +31 / +74 Cent bei +50 / +100 | ≈ +150 | D4 (+340 … +420), F4 (+665 … +750), B♭4 (+950 … +1170) |
| Trompete F♯4 (370 Hz) | ab | −19 / −31 / −38 Cent bei −50 / −200 / −350 | ≈ −400 | C♯4 (−525 … −540), ab ≈ −1050 still bis zum Ende |
| Trompete F♯4 | auf | +46 Cent bei +50 | ≈ +100 | A♯4 (+360 … +425), C♯5 (+690 … +750), F♯5 (+960 … +1190) |

An jedem Wechsel des Naturtons ist der Ton **0,25 bis 0,75 s weg** (Pegel −50 bis −55 dBFS, nur Atemgeräusch), dann
setzt der neue Naturton ein.

**Gegen die Messung:** Boutin, Smith & Wolfe 2020 (JASA 147, 4133–4144; S. 4137 und Fig. 3 auf S. 4138; Posaune, mehrere Spieler): Lippen nach
unten von 114,8 auf 107,0 Hz (B♭2, −122 Cent) und von B♭3 auf 216 Hz (−132 Cent); nach oben „a little way“ (F3 auf
175,6 Hz, rund +10 Cent). Das Modell biegt die Posaune nach unten nur etwa halb so weit (−74 Cent) und nach oben weiter
(+74 Cent). **Bekannte Abweichung, Ursache nicht untersucht.** Am Original reißt der Ton zwischen zwei Naturtönen nicht
für eine halbe Sekunde ab (Lippenbindung); dazu am Modell nichts gemessen außer dieser Probe.

In `trumpet_experiment` (Noten zu 0,5 s, *breath* je Note von 1 auf 0, *lip* bis ±1200 Cent) endet so jeder Ton nach
0,12–0,15 s, sobald *lip* etwa −450 Cent erreicht (auch bei *breath* 0,82); ab etwa +350 Cent spielt die Trompete den
nächsthöheren Naturton. *breath* 0 ist pp-Druck (1,25 × Schwelle, LR14 a), nicht Stille: das Atemgeräusch bleibt bei
−55 … −69 dBFS, 35–40 dB unter dem Ton.

## 2. Zwei Kanäle mit demselben Muster

Ein Ton von 2 s (F♯4, Anschlag 0,5754), Kanal 1 und Kanal 4 auf demselben Muster; gerechnet nur Kanal 1, nur Kanal 4,
beide. Ausgewertet 0,4–1,9 s.

| | Pegel k1 / k4 / beide | mittlere Tonhöhe k4 − k1 | Abstand k4 − k1 über die Zeit | Korrelation k1 / k4 |
|---|---|---|---|---|
| Alphorn | −23,4 / −22,9 / −17,2 dB (+6,2) | −0,2 Cent | SD 1,9 Cent, höchstens 6,3 | 0,988 |
| Trompete | −30,7 / −30,1 / −27,2 dB (+3,5) | +0,3 Cent | SD 1,8 Cent, höchstens 4,0 | 0,040 |

Die Saat je Vorkommen (SA1 a, aus Kennung des Kanals und Anfang des Clips) gibt jedem Kanal nur eine eigene Schwankung
(34m-10d, SD rund 2 Cent). Intonation, Einsatz, Stärke und Klang sind gleich; am Alphorn laufen beide fast in Phase und
summieren sich wie ein lauteres Instrument.

In `kuehreihen_appenzeller_demo2` (Patrik): K1 und K4 spielen dasselbe Muster `Alphorn`, K5 und K6 dasselbe Muster
`trombone` — eine Kopie von `Alphorn` (734 Noten, gleiche Höhen und Zeiten); 15 Noten (MIDI 77, 78) liegen über dem
Umfang der Posaune (bis 74) und bleiben still. Spitze vor dem Begrenzer +3,1 dBFS (Betrag 1,43, um 3:15–3:40).
