# Klasse 8, Rohrblatt: Klangfarbe, Ansatz und zweite Resonanz (37-7c)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; dritter Schritt des [Teilplans des Kerns](2026-12-30_S326_teilplan_kern.md).  
> **Stand:** erledigt; RO21 a entschieden (§5).  
> **Code:** `woodwind/Pipe.cpp` (`causalFir`), `common/Tube` (`Bore::openingsCoupled`); Tests `*37-7a*`, `*37-7c*`.  
> **Proben:** `proben/2026-12-30_S326_fagott_blatt_und_aussen.py`; die übrigen lokal unter `.claude/handover/s326/pipe/`.

## Ergebnis

| Frage | Ursache | Stand |
|---|---|---|
| Höhe der zweiten Resonanz, Sopran und Alt bis 16 % daneben | Der Filterentwurf warf das Nachschwingen vor dem Zeitpunkt null weg | **behoben**, an Sopran und Alt höchstens 4,4 % |
| Dritte und vierte Resonanz der Saxophone zu stark | Offene Löcher belasteten sich außen nicht gegenseitig | **zum Teil behoben**, je rund 2 dB schwächer |
| Zweites Register im pp zu hell (Oboe, Fagott) | Die Lippen aus 37-5 und 37-6; andere Lippen treffen das Spektrum | **Aufgabe des Stimmers** (37-7f) |
| Grundton des Fagotts zu stark | Nicht das Rohr: der Weg vom Blatt nach außen stimmt mit Grothes Messung | **bekannte Abweichung**, +4 bis +12 dB |
| Alt im pp, erstes Register zu hell | nicht gefunden; Lippe, Lautstärke und Bahn scheiden aus | **bekannte Abweichung**, H3 bis H10 +6 bis +24 dB |
| H2 der Saxophone im zweiten Register zu stark | nicht gefunden; hängt stark von der Hörrichtung ab | **bekannte Abweichung**, +5 bis +13 dB |
| Ansatz mit dem Atem springt ins falsche Register | Beim langsamen Anstieg setzt die Schwingung mit der kleinsten Schwelle zuerst ein | **geklärt**, Weg in §5 |

Die Schwelle RO7 (Klangfarbe je Register und Stärke) halten jetzt 18 statt 14 von 34 Gruppen, mit unveränderten Lippen.

## 1. Zweite Resonanz

Die Reflexion ist bandbegrenzt und schwingt deshalb auch vor dem Zeitpunkt null. Ein Filter kann das nicht abbilden, der alte Entwurf schnitt es ab. Unter dem Registerloch fehlten
so bis zu 0,02 der Reflexion, bei einem Verlust von nur 0,07 bis 0,10 je Umlauf. `causalFir` legt den abgeschnittenen Teil so auf die ersten zwei Takte, dass Wert und Laufzeit bei
tiefen Frequenzen stimmen.

Größte Abweichung gegen die ganze Bohrung bei 96 kHz, alle Griffe, mit den gekoppelten Löchern aus §2:

| | erstes Register, Resonanzen 1 bis 4 | zweites Register, gespielte Resonanz 2 | vorher |
|---|---|---|---|
| Klarinette | 0,1 Cent, 0,1 % | 0,2 Cent, 2,1 % | 1,7 % |
| Sopran | 0,2 Cent, 1,1 % | 1,1 Cent, 4,4 % | 14,1 % |
| Alt | 0,2 Cent, 0,9 % | 0,3 Cent, 1,7 % | 15,8 % |
| Tenor | 0,3 Cent, 0,8 % | 0,3 Cent, 0,7 % | 5,8 % |
| Oboe | 0,6 Cent, 2,1 % | 0,5 Cent, 1,6 % | 2,2 % |
| Fagott | 2,3 Cent, 4,0 % | 2,0 Cent, 8,8 % | 6,8 % |

- Vor dem Einbau der Kopplung war das Ergebnis bei 96 und 192 kHz praktisch gleich; vorher wechselte das Vorzeichen mit der Rate.
- Die nicht gespielte erste Resonanz im zweiten Register liegt weiter bis 25 % neben der Bohrung (Loch mit den Werten bei 400 Hz).
- Widerlegt: die Stufen des Kegels, das weggelassene Längsglied des Registerlochs, die Filterlängen, die Bezugsmasse.

## 2. Offene Löcher belasten sich gegenseitig

**Fund:** Ohne Kopplung strahlten die Öffnungen der Saxophone zwischen 600 und 2200 Hz bis zum 1,8-Fachen der Leistung ab, die das Rohr aufnahm. Mit ihr sind es bis 1300 Hz
höchstens 0,84. Über 2200 Hz bleibt der Wert an den Saxophonen über 1, weil dort die Formel für den Strahlungswiderstand der Löcher nicht mehr gilt.

Gerechnet ist sie nach Lefebvre, Scavone & Kergomard 2013, Gl. (16): Jede Öffnung wirkt auf die anderen wie eine kleine Quelle im Freien. Höhe der ersten vier Resonanzen gegen die
gemessenen Saxophone der UNSW, Mittel über 14 und 15 Griffe:

| | ohne Kopplung | mit Kopplung |
|---|---|---|
| Sopran | −2,2 / +3,0 / +10,1 / +11,0 dB | −2,5 / +2,2 / +7,7 / +8,5 dB |
| Tenor | −1,2 / +0,6 / +5,7 / +7,4 dB | −1,4 / 0,0 / +3,9 / +5,7 dB |

- **Voller Raum statt Halbraum:** Die Quelle bevorzugt den Halbraum, und der träfe auch hier besser. Der Strahlungswiderstand unserer Löcher steht aber für den vollen Raum. Beides
  gemischt gab das Rohr des Alts Energie ab, 73 von 160 Tönen fielen aus. Ein Umbau beider Teile auf den Halbraum ist nicht versucht.
- **Klang:** Teiltöne ändern sich im Median höchstens um wenige dB, die Tonhöhe um −4 bis 0 Cent (einzelne Töne bis −20).
- **Preis:** 923 statt 932 Töne im Register. Fast alle neuen Ausfälle liegen im pp; die Lippen sind noch die der alten Rechnung.
- **Rechenzeit** unverändert, höchstens 3,7 % der Echtzeit. Ladezeit aller Griffe höchstens 1,9 s (Fagott).
- Vorgabe ist „aus“; das Blech und alle Bohrungen ohne Löcher rechnen wie vorher.

## 3. Klangfarbe

### Hörrichtung

Das Modell mittelt über alle Richtungen, die Aufnahmen haben je ein Mikrofon. Statt an 16 Hörorten ist deshalb die Abstrahlung je Winkel in 2 m gerechnet. Der Überschuss der Saxophone sitzt
bei jedem Ton zwischen 800 und 1300 Hz (Sopran 1000 bis 1700 Hz), also an der Grenzfrequenz der offenen Löcher. Dort hängt der Pegel am stärksten von der Richtung ab.

Mittlere Abweichung über H1 bis H10 im mf und ff, Register 1 / 2:

| | Mittel über alle Richtungen | fest aus 120° |
|---|---|---|
| Sopran (Iowa) | 4,5 / 4,6 dB | 3,4 / 3,4 dB |
| Alt (Iowa) | 3,4 / 2,3 dB | 2,2 / 1,9 dB |
| Alt (TinySOL) | 4,1 / 5,2 dB | 3,9 / 5,2 dB |
| Tenor (VCSL) | 3,1 / 5,0 dB | 2,6 / 3,8 dB |

Der Winkel ist aus neun ausgesucht, nicht belegt; die Zahl der gehaltenen Gruppen ändert er nicht. Er zeigt nur, dass Abweichungen von wenigen dB hier nicht dem Rohr anzulasten sind.

### Fagott: Quelle und Weg getrennt

Grothe 2014 hat den Druck **im** Blatt und außen in 1,5 m gemessen (Abb. 5.17). Die Pegel je Teilton stecken als Graustufen in der Vektorgrafik. Modell minus Messung im mf, Median:

| Register 1 | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 | H9 | H10 |
|---|---|---|---|---|---|---|---|---|---|---|
| im Blatt, gegen den stärksten Teilton | 0 | 0 | −1 | −1 | −2 | −4 | −4 | −3 | −1 | 0 |
| Weg vom Blatt nach außen | 0 | 0 | −1 | 2 | 3 | 0 | 2 | −1 | 1 | −1 |

- **Der Weg nach außen stimmt.** Im zweiten Register ist er an H1 bis H4 auf 2 dB richtig; darüber sind zu wenige Teiltöne gemessen.
- Das Blatt des Modells ist etwas zu dunkel: Schwerpunkt an B♭1 bis A2 rund 290 bis 350 Hz statt 430 bis 460 Hz.
- Der Überschuss am Grundton gegen Iowa und TinySOL (+4 bis +12 dB) bleibt. Grothes Fagott zeigt ihn außen, gemessen an H2 bis H5, nur mit rund 2 dB.

### Reicht eine andere Lippe?

150 zufällige Lippen und Drücke je Taste (halbe bis doppelte Werte). Gezählt sind Töne, die höchstens 2,5 dB neben der heutigen Lautstärke liegen. Mittlere Abweichung des Spektrums:

| pp | heutige Lippe | beste Lippe | H5 bis H9 heute | H5 bis H9 beste |
|---|---|---|---|---|
| Oboe, zweites Register | 11,0 dB | 6,7 dB | +9 bis +18 | 0 bis +4 |
| Fagott, zweites Register | 10,8 dB | 8,3 dB | +9 bis +15 | +2 bis +7 |
| Alt, zweites Register | 11,0 dB | 7,0 dB | −17 bis +3 | −1 bis +5 |
| Alt, **erstes** Register | 11,4 dB | **11,3 dB** | +13 bis +16 | +10 bis +15 |

- **Für den Stimmer:** Die Klangfarbe im pp muss mit in die Suche, vor allem im zweiten Register.
- **Alt im pp, erstes Register:** Auch leisere Töne helfen nicht (bis 20 dB unter ff geprüft). Eine weiche Bahn wie an der Klarinette, die das Blatt früher berührt, ändert nichts.
  Iowa und TinySOL liegen dort selbst 10 bis 20 dB auseinander. Im mf passt derselbe Ton; das Rohr scheidet damit aus.

## 4. Unruhige Töne

Schall zwischen den Teiltönen über der Mithörschwelle: 97 von 923 Tönen, 76 davon über +5 dB; in 37-7b waren es 69. Am stärksten Alt C♯3 in fast jeder Stärke, Fagott C♯2, Oboe C5 und C6.
Woher der Zuwachs kommt, ist nicht untersucht. Der Stimmer muss solche Lippen meiden.

## 5. Ansatz

940 Töne mit den heutigen Lippen, Anteil im richtigen Register:

| Ansatz | Töne | Einschwingen, Median |
|---|---|---|
| Zunge, Druck in 5 ms (wie bisher) | **923** | 46 ms |
| nur Atem, 20 ms / 50 ms | 853 / 807 | 63 / 65 ms |
| nur Atem 50 ms, Lippe anfangs stärker dämpfend oder mit tieferer Resonanz | 818 / 822 | 63 / 64 ms |
| Druck in 50 ms, Zunge löst bei 40 / 70 / **90 %** | 863 / 897 / **921** | 86 / 59 / 51 ms |
| wie 90 %, Zunge löst langsam (10 ms) | 863 | 67 ms |
| Zunge in der Stärke p, wächst in 60 ms zur Zielstärke | **909** | 66 ms |
| Zunge in der Stärke pp, wächst in 60 ms zur Zielstärke | 899 | 78 ms |

**Ursache:** Steigt der Druck langsam, setzt die Schwingung ein, deren Schwelle er zuerst erreicht, und das ist oft das höhere Register. Löst die Zunge schnell bei fast vollem Druck, beginnt der
Ton gleich mit großer Schwingung und bleibt unten. Acht Töne spielen mit keinem dieser Ansätze richtig, sieben davon im pp, dazu Oboe C6 ff; sie brauchen eine andere Lippe.

Dieselben 799 Töne, die mit jedem dieser fünf Ansätze im Register spielen, Einschwingen im Median (30 dB bis 3 dB unter dem Pegel), dazu RO9 (mindestens 85 % der Töne im mf und ff
in 120 ms; ein Ton im falschen Register zählt als verfehlt):

| Ansatz | Töne im Register | pp / mf / ff | RO9: Kl / So / Al / Te / Ob / Fa |
|---|---|---|---|
| Zunge | 923 | 103 / 43 / 25 ms | 97 / 98 / 91 / 94 / 98 / 100 % |
| Zunge löst bei 90 % des Drucks | 921 | 102 / 47 / 30 ms | 97 / 97 / 89 / 94 / 98 / 98 % |
| Zunge in p, wächst in 60 ms | 909 | 103 / 65 / 58 ms | 94 / 95 / 84 / 88 / 94 / 91 % |
| Zunge in p, wächst in 120 ms | 915 | 103 / 78 / 84 ms | 91 / 88 / 84 / 83 / 94 / 100 % |
| nur Atem, 50 ms | 807 | 173 / 73 / 41 ms | 89 / 70 / 80 / 67 / 76 / 69 % |

Die Zunge bei 90 % Druck ist sicher, aber kaum weicher als der gewöhnliche Ansatz. Weich und dabei fast so sicher ist nur das Wachsen aus p. Im pp ändert es nichts, dort ist der
gewöhnliche Ansatz schon langsam. Nicht gemessen ist, ob die Tonhöhe beim Wachsen hörbar gleitet.

✅ **RO21 a** (Patrik S326): Der weiche Ansatz stößt den Ton mit der Zunge in der Stärke p an. Druck und Lippe wachsen danach in 60 ms zur Zielstärke. Im pp und p gleicht er dem
gewöhnlichen Ansatz. Kippt auf b, wenn die Tonhöhe beim Wachsen hörbar gleitet oder nach dem Stimmen weiter Töne aus dem Register springen.
Nachgemessen in 37-7f: nur an der Oboe gleitet es häufiger als beim harten Ansatz; bestätigt mit RO22 a ([Bericht §3](2026-12-31_S326_stimmer.md)).
Verworfen: b (Zunge löst bei 90 % des Drucks), c (nur Atem, 50 ms).

## 6. Was das für den Plan heißt

RO19 a (Klangfarbe vor dem Stimmer) hält: Die belegten Fehler des Rohrs sind behoben, der größte Rest gehört dem Stimmer. Für 37-7f vorgemerkt: Klangfarbe im pp als Ziel, keine
unruhigen Töne, jeder Ton auch mit dem weichen Ansatz im Register.
