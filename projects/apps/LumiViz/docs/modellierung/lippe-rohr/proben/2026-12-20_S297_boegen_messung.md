# 34m-10h-5 (S297): Bindebögen der drei ganzen Stücke — Lesung und Messung

> **Entschieden (Patrik, 2026-12-20, „Alle nach Empfehlung“):** BH4 a (Ventile 10 ms, §3), KH7 a (Kühreihen nach den Silben), RZ9 a
> (Posaune mit laufendem Zug bis 5,1 %, §5). Die Messungen in §2 bis §5 stehen auf dem Stand davor (Ventile 20 ms); danach §6.

> **Sitzung:** LumiViz_Session297 (2026-12-20)  
> **Stücke:** Arban *Fantaisie brillante* (Trompete), Guilmant *Morceau symphonique* (Posaune), Kühreihen der Appenzeller (Alphorn)  
> **Rechenweg:** `LUMIVIZ_LOOP_WAV` (Klänge wie im Programm, Test-Exe Release-clang auf dem Stand von S296), je Stück nur das
> Solo bzw. nur die Begleitung, Lautstärke 0,125, ohne Limiter; „gestoßen“ ist dieselbe Datei ohne die Bits der Bindung  
> **Tonhöhe:** je Note aus der Autokorrelation über 40–100 % ihrer Dauer (`2026-12-20_S297_tonhoehe.py`)  
> **Herleitung:** [../2026-12-20_S294_herleitung_bindung.md](../2026-12-20_S294_herleitung_bindung.md) §9

## 1. Was gelesen ist

| Stück | Quelle | Noten im Loop | *Legato* | *Soft tongue* | Atemzeichen | davon in einem Bogen |
|---|---|---|---|---|---|---|
| Arban | Richault 1861, Stimme S. 11–12 | 1546 | 336 | 0 | 28 | 0 |
| Guilmant | Durand 1902, Stimme S. 2–3, gegen die Partitur | 541 | 177 | 3 | 49 | 0 |
| Kühreihen | Bern 1826, S. 13–18 | 734 | 344 | 20 | 17 | 1 |

- Ein Bogen mit Strichen oder Punkten steht in keiner der drei Stimmen. *Soft tongue* kommt nur aus der Regel des Schreibers: ein Ton,
  der sich unter einem Bogen wiederholt, wird weich neu angestoßen (ohne Stoß gäbe es ihn nicht).
- **Haltebögen im Arban:** 26 Noten standen seit S276 als eigene, neu angestoßene Noten in den Daten; sie sind jetzt mit der
  vorigen eine Note (`HALTEN`).
- **Berichtigte Töne** (S276 / S277 anders gelesen): Guilmant Takt 4 letztes Achtel Ges4; Arban (klingend) Takt 38 A3, Takt 70 B4 (♭),
  Takte 100 und 127 A–Cis–E; Kühreihen erster Ton der Takte 5, 25 und 76 Fis5.
- **Kühreihen:** Die Vorlage ist eine Singstimme. Gedruckt sind keine Spielbögen: Die Bogen mit „3“ sind Triolenklammern, der eine ohne
  Ziffer (Takt 31) deckt sich mit einer Silbe. Belegt ist die Silbenverteilung (Fähnchen gegen Balken, Striche nach „Lo“).

## 2. Schwellen der Herleitung

| Stück | Fassung | gekippt | Solo − Begleitung Median / 10 % / 90 % | entschieden | Spitze |
|---|---|---|---|---|---|
| Arban | gestoßen | 8 | +3,6 / −5,1 / +7,6 dB | +4,3 / −4,4 / +8,6 (AR4 a) | −1,20 dBFS |
| Arban | gebunden | 11 | +3,6 / −5,4 / +7,5 | | −1,20 |
| Guilmant | gestoßen | 0 | +3,7 / −3,5 / +9,0 | +3,8 / −3,5 / +11,0 (GL1 a) | −1,20 |
| Guilmant | gebunden | 0 | +3,5 / −3,6 / +9,0 | | −1,20 |
| Kühreihen | gestoßen | 0 | +3,9 / +2,8 / +7,0 | +4,2 / +1,7 / +8,3 (KH3 a) | −2,02 |
| Kühreihen | Silben gebunden | 0 | +3,9 / +2,5 / +6,7 | | −2,16 |
| Kühreihen | alles gebunden | 1 | +3,7 / +2,4 / +6,7 | | −2,29 |

„Gekippt“ zählt hier jede Note, auch die unter 120 ms. Die Töne des Arban, die zählen, sind keine falschen Töne, sondern fast stumme:
sie liegen 13 bis 31 dB unter dem Median des Stücks (−37,7 dB); alle bis auf einen dauern rund 100 ms.

## 3. Befund: kurze Bindungen mit Ventil brechen im Leisen ein

Im Arban verlieren 29 von 336 gebundenen Noten mehr als 6 dB gegen die gestoßene Fassung, 26 davon unter den 99 Noten mit rund 96 ms (die
2. Variation bei ♩ = 156); bis −25 dB, der Ton steht oft erst nach 100–200 ms. Streuung und Schwankung sind nicht die Ursache, auch
nicht die Dauer: ohne sie und im halben Tempo bleibt es (8–10 von 50 im Ausschnitt). Im ff tritt es nicht auf. Es ist die **Ventilzeit**
(`valveTime`, 20 ms). Alle 192 Paare der Trompete bis zur großen Terz (Tasten 55–80), ohne Zufall:

| Stufe, erste Note | Ventil | Mulde Median / 10 % / tiefste | über 60 ms mehr als 6 dB darunter | längste | größter Schritt am Wechsel |
|---|---|---|---|---|---|
| −10 dB, 100 ms | 5 ms | −4,7 / −11,1 / −15,8 dB | 1 | 65 ms | +12,4 dB |
| | 10 ms | −6,0 / −12,7 / −19,0 | 5 | 80 | +10,8 |
| | 15 ms | −7,4 / −15,2 / −21,5 | 18 | 105 | +7,9 |
| | **20 ms (heute)** | −7,6 / −15,9 / −26,4 | **27** | 115 | +7,9 |
| | 30 ms | −7,9 / −16,1 / −31,7 | 29 | 150 | +7,9 |
| −10 dB, 600 ms | 5 / 10 / 15 / 20 / 30 ms | tiefste −15,0 / −21,1 / −21,0 / −29,0 / −29,7 | 1 / 6 / 16 / 25 / 28 | 65 / 100 / 110 / 130 / 145 | +11,9 / +10,8 / +9,0 / +8,7 / +8,6 |
| −5 dB, 100 ms | 5 / 10 / 15 / 20 / 30 ms | tiefste −12,5 / −12,6 / −15,1 / −21,2 / −18,3 | 0 / 0 / 0 / 2 / 4 | 55 / 55 / 60 / 75 / 80 | +11,8 / +14,6 / +14,5 / +14,1 / +13,7 |
| −5 dB, 600 ms | 5 / 10 / 15 / 20 / 30 ms | tiefste −11,7 / −12,9 / −14,6 / −18,4 / −18,2 | 0 / 0 / 0 / 2 / 4 | 50 / 55 / 60 / 65 / 80 | +12,3 / +14,3 / +15,6 / +14,5 / +13,6 |

Am ganzen Arban gegen die gestoßene Fassung: 20 ms — 29 Noten unter −6 dB (5 % bei −14,5 dB), 10 ms — 17 (−5,1), 5 ms — 15 (−3,5).

Die Herleitung S294 §6 hatte den Einbruch nicht gesehen: unter ihren 24 Paaren der Trompete fehlen die betroffenen (72 → 70, 75 → 74,
66 → 64, 57 → 60 …). Ihre eigene Tabelle zeigt 10 ms aber schon in keiner Größe schlechter als 20 ms (Schritt +14,5 / +9,2 gegen
+19,2 / +10,4 dB, Mulde −3,5 gegen −5,3 dB); der Knack des Sprungs (+26,9 dB) ist ab 5 ms weg. Die 20–30 ms der Quelle (IWK Wien)
sind die Dauer des *hörbaren Effekts* an der Bindung, nicht die Laufzeit des Ventils; für sie ist keine Zahl gefunden.

*Soft tongue* (50 %, 60 ms) bricht an derselben Stelle viel stärker ein: bei 96 ms liegen 37–39 von 50 Noten mehr als 6 dB darunter. In den
Stücken kommt sie an der Trompete nicht vor.

## 4. Der Triller im Guilmant, Takt 154

Als Kette gebundener Noten D4–Es4 (72, 96 und 144 ms je Note) kehrt der Ton nie zum D4 zurück: er bleibt 30 bis 100 Cent über
dem Es4, weil der Zug mit der Zeit der Hand dem Wechsel nicht folgt und die Lippe allein springt. Der Triller bleibt deshalb ein
gehaltenes D4 mit gebundenem Nachschlag (Lesart S276). Ein Lippentriller bräuchte eine feste Lage des Zugs über die ganze Kette.

## 5. Kipper, Prüfstein, Rechenzeit

- **Kipper-Messfall** (`LUMIVIZ_KIPPER_MESSUNG`, seit S297 mit den gebundenen Noten, je Abschnitt der Kette ab 120 ms): 0 gekippt in
  `alphorn_breath_demo` (30 Noten, 14 gebunden), `brass_demo` (46), Arban (689 gemessen, 236 gebunden), Guilmant (536 / 178 gebunden einschließlich der
  *Soft tongue*), Kühreihen (729 / 361).
- **Prüfstein:** eine Kopie von `Alphorn_PN_edit_lip_F4` mit allen Noten gebunden (die Wiederholung weich, am Atemzeichen neu): alle Töne auf ihrer Taste
  (±2 Cent; die Note mit der Linie *lip* −100 bei −49), Mulde höchstens −6,5 dB, gebunden steht jeder Ton binnen 20 ms.
- **Rechenzeit der Posaune** (`34m-10h-2 Rechenzeit`, Release-clang, CCD2, sechs Läufe, drei davon neben der Taktprobe, keine
  Drosselung): gehalten 3,3–3,4 %, *Legato* mit vier Wechseln je Sekunde 4,86–4,96 %, *Slide* 4,95–5,08 % der Echtzeit (Grenze P6 a: 4,6 %).
  Trompete 3,8 %, Alphorn 2,1–2,4 %.

## 6. Nach den Entscheiden (Ventile 10 ms)

- Wächter `34m-10h-5 … (BH4 a)`: 6 von 192 Paaren brechen ein (57 → 59, 59 → 55, 60 → 64, 74 → 78, 76 → 78, 77 → 79; 65–95 ms), Mulde Median −5,7,
  tiefste −21,6 dB. Die 24 Paare der Trompete aus S294: Mulde Median −0,5, tiefste −4,8 dB (S295 mit 20 ms: −7,4), Sprung höchstens +14,5 dB
  (+19,2), an nach höchstens 33 ms.
- Arban: 0 von 689 gemessenen Noten gekippt. Spitzen: Arban −1,20, Guilmant −1,20, Kühreihen −1,20 dBFS (Lautstärke 0,5299 → 0,5921).
- Hörliste `boegen_34m10h5`: 15 Paare gebunden gegen gestoßen, blind, nur die Solostimmen (`LUMIVIZ_BOEGEN_LISTE=<hoerort>`).
