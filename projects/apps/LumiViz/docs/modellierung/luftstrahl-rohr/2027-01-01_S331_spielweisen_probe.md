# Klasse 9, Luftstrahl: Spielweisen der Flöten und der Orgel (38-8)

> **Sitzung:** S331 (2027-01-01), Opus 5.6; Schritt 38-8 des Teilplans 38.  
> **Stand:** erledigt. §1 bis §4 sind die Probe vor der Skizze, §5 bis §7 das Gebaute. Entscheide FL34 a bis FL38 a im [Konzept](../../audio/Instrumente_IC_Konzept.md) §6b.  
> **Programme:** [`2027-01-01_S331_spielweisen_probe.cpp`](proben/2027-01-01_S331_spielweisen_probe.cpp) für die Probe, [`2027-01-01_S331_spielweisen_kern.cpp`](proben/2027-01-01_S331_spielweisen_kern.cpp) für §5; ohne Saat.

## 1. Vibrato

Ziel aus [38-1](2027-01-01_S327_zielgroessen.md) §8: Tonhöhe 9 bis 15 Cent, Pegel 1,2 bis 1,8 dB (wirksam), rund 5 Hz. Querflöte, Median über 13 Tasten, mf / f bis ff:

| Was schwingt | Tonhöhe | Pegel | H3 |
|---|---|---|---|
| nur die Tonhöhe, ±17 Cent (heute) | 11,8 Cent | 0,0 / 0,0 dB | 1,5 dB |
| dazu nur der Druck, ±10 % | 14,0 Cent | 0,1 / 0,2 dB | 2,5 / 2,8 dB |
| dazu nur der Druck, ±30 % | 18,6 / 18,1 Cent | 0,6 / 0,6 dB | 6,1 / 7,8 dB |
| dazu die Stärke, ±0,2 | 11,9 Cent | 1,4 / 1,1 dB | 3,5 / 2,8 dB |
| dazu die Stärke, ±0,3 | 11,9 Cent | 2,1 / 1,4 dB | 4,9 / 3,6 dB |

„Stärke“ heißt Druck, Öffnung und Zielen zugleich (FL23 a). Nur so erreicht das Modell den gemessenen Pegel. Der Druck allein bewegt ihn kaum. An der Shakuhachi ist es gleich (Stärke ±0,2: 1,3 / 1,0 dB).

## 2. Flageolett: tiefer gegriffen, höher geblasen

Der Griff der tieferen Note mit dem gestimmten Ansatz der klingenden Note, gegen deren gewöhnlichen Griff, pp / mf / ff:

| | im Register | Tonhöhe | Lautheit |
|---|---|---|---|
| Querflöte, 2. Teilton | 12 / 13 / 13 von 14 | 0 Cent | 0 LU |
| Querflöte, 3. Teilton | 13 / 14 / 14 von 14 | −2 bis −8 Cent | 0 LU |
| Querflöte, 4. Teilton | 8 / 10 / 13 von 13 | −17 bis −25 Cent | −0,4 bis +0,6 LU |
| Altflöte, 3. / 4. Teilton | 12 von 14 / 6 bis 7 von 13 | −8 / −22 Cent | bis +0,9 LU |
| Shakuhachi, 3. Teilton | 5 von 6 | −23 Cent | −27 bis −4 LU |

Der Schwerpunkt der Teiltöne bleibt überall gleich (Faktor 0,99 bis 1,00). Der 2. Teilton **ist** im Median der gewöhnliche Ton: Das zweite Register greift schon so.

## 3. Kopfbewegung der Shakuhachi (*meri*, *kari*)

Der Kopf ändert die Luft am Mund (FL14 a). Masse mal Faktor, sonst nichts, mf, 25 Tasten:

| Masse | klingt nahe der Taste | tiefe / hohe Oktave | Lautheit | Schwerpunkt |
|---|---|---|---|---|
| ×0,5 | 25 | +76 / +64 Cent | +1,5 LU | ×1,12 |
| ×0,7 | 25 | +45 / +37 Cent | +0,8 LU | ×1,02 |
| ×1,4 | 24 | −55 / −40 Cent | −0,9 LU | ×0,97 |
| ×2,0 | 20 | −131 / −87 Cent | −2,4 LU | ×0,91 |
| ×2,8 | 16 | −217 / −134 Cent | −5,0 LU | ×0,80 |

Spieler gehen mit *meri* einen Halbton (*chū*) oder zwei (*dai*) tiefer. Die Richtung stimmt (tiefer, leiser, dunkler), aber ab einem Halbton verliert der Mund allein zu viele Töne. Wird dabei
auch der Weg zur Kante kürzer, hält es noch schlechter (×2,0: 16 von 25).

## 4. Ohne Messwert

- **Flatterzunge:** nur eine Schätzung, „approach 50 Hz“ (Scavone 2005, [ls22](recherche/2026-12-31_S327_strahl_druck_geraeusch_werkbank_ls22.md)); keine Tiefe.
- **Tremulant:** Druck rund 75 % von Spitze zu Spitze, 4 bis 6 Hz, nur aus Zusammenfassungen (Pykett).
- **Schwellkasten:** Pegel und Dämpfung der Höhen ohne Quelle.

## 5. Gebaut: was der Kern misst

Jede zweite Taste, pp / mf / ff. „Hält“ heißt: Die Note klingt am Ende in ihrem Register.

| Spielweise | Querflöte | Altflöte | Shakuhachi |
|---|---|---|---|
| Legato, zehn Intervalle bis ±12 | 480 von 480 | 468 von 468 | 300 von 300 |
| *Soft tongue*, dieselben | 478 von 480 | 468 von 468 | 300 von 300 |
| *Slide* ±7, Triller mit 6 je Sekunde, Flatterzunge | 255 von 255 | 245 von 249 | 165 von 165 |
| Triller mit 4, 6 und 8 je Sekunde | 314 von 324 | 305 von 315 | 216 von 216 (bei 20 ms) |
| Vibrato bis ±60 Cent, alle Tasten | alle | alle | alle |

- **Zeiten:** Lippe und kleine Schritte wechseln in 10 ms. Bei 20 ms halten an Quer- und Altflöte nur rund 93 % der Triller. Was noch fehlt, sind die obersten Tasten bei schnellem Triller.
- **Sprünge der Querflöte:** Der Druck gibt beim gebundenen Sprung 40 ms lang um die Hälfte nach (`slurDip` 0,5). Ohne das blieben von 480 Paaren 22 im falschen Register.
- **Vibrato (FL35 a):** bei ±17 Cent 11,9 Cent und 0,9 bis 1,5 dB wirksam, Ziel 9 bis 15 Cent und 1,2 bis 1,8 dB. Der Kipppunkt greift nicht, kein Ton verlässt sein Register.
- **Kopf der Shakuhachi (FL37 a):** Alle 25 Tasten treffen −2, −1 und +½ Halbtöne auf 15 Cent, bei pp, mf und ff. Der Mund allein trägt bei −1 im Median 45 Cent, den Rest das Rohr. Taste 86
  hält ihr Register mit mehr Luft im Mund nicht, dort geht der ganze Weg über das Rohr. Bei mf kostet −1 rund 3 LU und −2 rund 5 LU; der Zuschlag (`headSoft`, 2 dB je Halbton) ist nicht gemessen.
- **Orgel (FL38 a):** Schweller offen ändert nichts (Bit für Bit), zu senkt er um 20 dB und dämpft die Höhen. Der Tremulant schwingt um 2,8 dB und 40 Cent von Spitze zu Spitze, alle 61 Pfeifen
  behalten ihr Register. Zwei Pfeifen, die zu verschiedenen Zeiten einsetzen, schwingen im selben Takt: Der Ton nennt der Rechnung seinen Beginn im Stück (`:i<ms>` im Tonnamen), nur wenn der
  Tremulant läuft.

## 6. Gebaut: App und Editor

- **Welche Spielweisen ein Instrument kennt, sagt der Kern** (`BlownWays`), nicht mehr die App über zwei Schalter für Blech und Rohrblatt. Editor, Planung und Kürzel lesen dieselbe Auskunft.
- **Menü der Flöten** nach der Skizze (FL34 a), ohne *Slap*, *Subtone*, *Growl*. Stehen sie in der Datei, bleiben sie dort, trennen keine Bindung und wirken nicht.
- **Orgel:** statt der Spielweisen die Zeile *Each pipe speaks for itself*; Spuren *swell* und *tremulant*. Die Kurve am Clip blendet auch eine Orgel aus, sie wirkt dort als Pegel.
- **Lunge:** Die drei Flöten atmen nach ihrem Flussgesetz, Staccato braucht so lange Luft, wie die Zunge sie lässt. Die Orgel hat keine Lunge.
- **Rohrblätter und Blech** sind unverändert; die Abdrücke von `reedPipe` sind Bit für Bit gleich.

## 7. Grenzen

- **Kein Flageolett (FL36 a):** Am Modell klingt es wie der gewöhnliche Griff (§2). Aufnahmen mit einem Unterschied der Klangfarbe würden das ändern.
- **Annahmen ohne Messung:** Tiefe und Tempo der Flatterzunge, alle Werte von Schweller und Tremulant, der Verlust an Lautheit bei *meri*.
- **Im Programm zu hören seit 38-9:** [vier Instrumente, Loops und Hörliste](2027-01-01_S331_instrumente_hoerliste.md), Handbuch §16.

## 8. Prüfung

- **Rechenzeit** eines gehaltenen Tons höchstens 3,5 % der Echtzeit (Orgelpfeife), Flöten bis 2,8 %; erlaubt sind 4,6 %. Ein Griffwechsel rechnet kurz zwei Rohre, das ist darin nicht gemessen.
- **Release-clang:** Unit (1207), Referenz `*38-*`, `*37-*`, `*34d*`, `*34g*`, Integration die Fälle der Flöten, `*Language German*` und die Leser von Editor und Planung (172). Alles grün.
- **Testing-MSVC:** Unit (1207), Referenz `*38-*`, `*37-7*`, `*37-8*`, `*34d*`, Integration dieselben Dateien. Alles grün, die Abdrücke sind unter beiden Compilern gleich.
- **Wächter:** `test_InstrumentMeasureJetPipe.cpp` (`*38-8a*` bis `*38-8c*`), `test_InstrumentModelsJetPipe.cpp` (`*38-8*`), `test_LoopJetPipe.cpp` (jede Spielweise durch den Editor).
- **Nicht gefahren:** die übrige Integration und Referenz. Kein mitgeliefertes Instrument und kein Loop benutzt den Kern.
