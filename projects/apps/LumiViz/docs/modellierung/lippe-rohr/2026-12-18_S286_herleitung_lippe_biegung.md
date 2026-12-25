# Herleitung 34m-10g (LB1 a): die Biegung über die Linie *lip* (Klasse 7)

> **Sitzung:** LumiViz_Session286 (2026-12-18), Fable 5.2, eigene Sitzung mit Patriks Freigabe (S285)  
> **Auftrag:** Schritt 34m-10g: Befund an der Linie *lip* herleiten (Biegung −74 / +74 Cent gegen gemessen −122 / −132
> und wenig nach oben; Ton am Wechsel des Naturtons 0,25–0,75 s weg), die bekannten Abweichungen der Streuung (ST1-2 a)
> mitprüfen, Optionen der Korrektur vorlegen  
> **Befund davor:** [proben/2026-12-17_S281_lippe_und_kanaele.md](proben/2026-12-17_S281_lippe_und_kanaele.md),
> [proben/2026-12-17_S282_streuung_messung.md](proben/2026-12-17_S282_streuung_messung.md)  
> **Proben:** `proben/2026-12-18_S286_lippe_*` (Bau: `2026-12-18_S286_lippe_bau.bat <probe>` gegen die Bibliotheken vom
> Stand `5f0b6d8b`, Objekte und Programme in `%TEMP%\lumiviz_s286_obj`; Aufrufe im Kopf jeder Probe)  
> **Quellen (gelesen am Seitenbild, PDFs unter `…\cmake\quellen\lippe-rohr\`):** Boutin, Smith & Wolfe 2020 (JASA 147,
> 4133–4144); Cullen, Gilbert & Campbell 2000 (Acta Acustica 86, 704–724; HAL hal-00474993); Adachi & Sato 1995
> (ATR TR-H-177, = JASA 99, 1200–1209)  
> **Stand:** Herleitung und Vorlage. Kein Code der Bibliotheken oder Tests geändert; gebaut ist nichts.

## 1. Ergebnis in Kürze

1. **Keine einfache Ursache.** Die Linie kommt ungeklemmt bis ±1200 Cent am Kern an und stellt, wie in AT3 a
   festgelegt, die Lippenfrequenz (und über LR25 a den Ruhespalt). Weder der mitlaufende Ruhespalt noch der Blasdruck
   noch ein verdrängter Fluss der Lippe ändern das Bild (§2).
2. **Die Ursache liegt im Lippenmodell selbst.** Die Lippe des Kerns hat einen Freiheitsgrad und schlägt nach außen.
   Eine solche Lippe kann nur **über** der Resonanz der Bohrung spielen (lineare Theorie; am Kern an 40 Tasten
   nachgemessen, §3). Daraus folgen zwei Wände:
   - **unten die Resonanz der Bohrung.** Der Ton sinkt mit der Lippe, bis er wenige Cent über der Spitze der Impedanz
     steht, und bleibt dort. Wie weit es nach unten geht, ist also der Abstand des gestimmten Tons zur Spitze: an der
     Posaune 18 … 237 Cent, an der Trompete 17 … 126, am Alphorn 0 … 80. B♭3 der Posaune: Spitze 76 Cent unter dem Ton,
     gemessene Reichweite −50 … −72 Cent — das sind die „−74“ aus S281.
   - **oben die Schwelle.** Mit steigender Lippenfrequenz steigt die Schwelle steil; übersteigt sie den Blasdruck,
     stirbt der Ton (+15 … +170 Cent je nach Taste und Stärke). Bis der nächste Naturton anspricht, liegt ein Bereich
     der Lippe von 120 … 260 Cent ohne jede Schwingung — das ist der Ausfall am Wechsel des Naturtons.
3. **Am Original ist es anders herum.** Posaunisten spielen normal knapp über der Resonanz, lippen aber **durch die
   Resonanz hindurch nach unten**: der Bereich liegt etwa symmetrisch um die Spitze der Impedanz, nicht um den
   normalen Ton — „roughly half a semitone“ nach oben, „roughly a tone“ nach unten (Boutin u. a. 2020, S. 4137 und
   Schluss S. 4143). Unter der Resonanz ist die Last träge; das kann ein Ventil mit einem Freiheitsgrad nach außen
   nicht.
4. **Alle bekannten Abweichungen der Streuung (ST1-2 a) sind dieselbe Ursache** (§4): die Deckel (Trompete 59 / 60,
   Alphorn 58 / 61 / 68) sind Tasten, deren Ziel auf oder unter der Spitze liegt (der Ton steht an der unteren Wand,
   Steigung 0,03 … 0,17); gegenläufig (Alphorn 64 / 66) wird es, wo direkt neben der Wand der tiefere Naturton
   anspricht; nicht linear im ff (Trompete 63 / 66 / 72) ist die obere Wand 12 … 25 Cent neben dem gestimmten Ort.
5. **Was die Quellen als Abhilfe nennen, ist gemessen:** die Lippe hat neben der Resonanz nach außen eine zweite, höher
   liegende, die nach innen schlägt; erst beide zusammen erlauben den Ton über **und** unter der Resonanz (Cullen u. a.
   2000, Schluss S. 16–17, Werte Tab. B). Mit den Medianen dieser Tabelle — ohne Anpassung — spielt der Prototyp an
   allen drei Instrumenten stetig durch die Resonanz: Posaune B♭3 +50 / −290 Cent um den Zielton (heute +60 / −55),
   B♭2 +97 / −283 (heute +102 / −146), ohne Lücke zum nächsten Naturton (§5).
6. **Die zweidimensionale Lippe nach Adachi & Sato** spielt an der Trompetenbohrung des Kerns ebenfalls beidseits,
   aber mit den Werten ihrer Tab. I viel zu weit nach unten (−530 Cent unter der Spitze, Pegel dabei unverändert) und
   mit einer Lücke zwischen den Naturtönen (§6).
7. **Folgefrage, falls die zweite Schwingung kommt:** der Ton liegt dann näher an der Resonanz. An der Trompete liegen
   die Ziele heute 17 … 126 Cent über den Spitzen der Bohrung; an F♯4 und C5 endet der Naturton im Prototyp 14 … 24
   Cent über der Spitze, das Ziel ist dort im mf nicht erreichbar. Das ist beim Stimmen zu klären (§5.3).

## 2. Einfache Ursachen (geprüft, keine trifft)

| Kandidat | Prüfung | Ergebnis |
|---|---|---|
| Klemme der Linie | `BrassCore.cpp` Z. 903–908: geklemmt auf ±`kLipCentMax` = 1200 Cent | ungeklemmt im geprüften Bereich |
| Bereich in der Auskunft | `CoreLine{lip, −1200, 1200, 0, cent}` | stimmt mit dem Kern überein |
| Abbildung Linie → Lippe | `Brass.cpp` Z. 268–270: Cent zur Lippenfrequenz f_L = Ziel · gestimmte Lippe · 2^(Cent/1200); der Ruhespalt folgt f_L (LR25 a); der Zug folgt nicht | wie in AT3 a entschieden |
| Ruhespalt folgt nicht (`spaltfest=1`) | Posaune 58: Reichweite −60 … −66 / +49 … +60 (statt −50 … −55 / +48 … +60) | kein Unterschied in der Sache |
| Blasdruck folgt der Lippe (`druckjecent=1`) | Posaune 58: −52 … −61 / +57 … +61 | kein Unterschied |
| Blasdruck × 1,6 | Posaune 58: −74 / +60 … +70 (die Spitze liegt bei −76) | unten bis an die Spitze, nicht darunter |
| verdrängter Fluss der Lippe 2 mm (`schwenk=0.002`) | Posaune 58: −50 … −55 / +47 … +56 | kein Unterschied (Theorie §3.1) |

Die Wege durch die App (Planung, `laneRange`) hat S281 schon mit Ton belegt: der Versatz kommt an.

## 3. Die Ursache: die Lippe nach außen und die zwei Wände

### 3.1 Lineare Theorie

Im Kern (`Brass.cpp`, `simulate`) gilt für die Auslenkung y der Lippe ÿ + (ω_L/Q)·ẏ + ω_L²·y = Δp/µ mit Δp = Druck im
Mund minus Druck im Kessel; der Fluss geht nach Bernoulli durch den Spalt H0 + y. Um das Gleichgewicht linearisiert
(`InstrumentMeasure/Anblasschwelle`) schwingt das System an der Schwelle, wenn

    1/Z(Ω) + B + A·K(Ω) = 0,   K(Ω) = dh/dΔp = (1/µ) / (ω_L² − Ω² + iΩω_L/Q),   A, B > 0.

Der Imaginärteil verlangt Im(1/Z) = −A·Im K. Für die Lippe nach außen ist Im K < 0, also Im(1/Z) > 0: die Bohrung
muss **nachgiebig** wirken (Fluss eilt dem Druck vor), das ist die Seite **über** der Spitze. Der Realteil verlangt
Re K < 0, also Ω > ω_L. Der Ton liegt damit immer über der Lippenfrequenz und über der Resonanz. Unter der Spitze ist
die Last träge (Im(1/Z) < 0) — dort gibt es für diese Lippe keine Lösung, gleich wie tief ω_L gestellt wird.

Ein von der Lippe verdrängter Fluss b·d·ẏ (Boutins „sweeping flow“, bei einem Freiheitsgrad in Phase mit ẏ) dreht K um
einen Winkel zwischen 0 und +90°; die Bedingungen bleiben nur für nachgiebige Last erfüllbar. Er hilft also nicht
(Probe in §2).

### 3.2 Am Kern gemessen (Probe `lippe_kennlinie`, Rohdaten `…_kennlinie_*.txt`, `…_alle_tasten.txt`)

Je Taste und Stärke der gehaltene Ton an der gestimmten Stelle, die Lippe um einen festen Versatz verstellt — einmal von
Anfang an so gespielt („statisch“, 3 s, Alphorn 8 s) und einmal als Rampe (1 s bei 0, dann gleichmäßig, 50 Cent/s);
daneben die Spitzen der Impedanz, die die Lippe im Kern sieht (`loopImpedance`), und die lineare Analyse. Die
vollständige Tafel über 40 Tasten und pp / mf / ff: [proben/2026-12-18_S286_lippe_reichweite.md](proben/2026-12-18_S286_lippe_reichweite.md).
Auszug mf (Cent zum Zielton; „Spitze“ = die Resonanz unter dem Ton):

| Instrument, Taste | Spitze | Reichweite ab (statisch / Rampe) | Reichweite auf (statisch / Rampe) | Steigung um 0 (ab / auf) |
|---|---|---|---|---|
| Posaune 46 (B♭2) | −237 | −146 / −146 | +92 / +102 | 1,03 / 0,97 |
| Posaune 53 (F3) | −110 | −90 / −91 | +66 / +70 | 0,74 / 0,76 |
| Posaune 58 (B♭3) | −76 | −50 / −55 | +48 / +60 | 0,58 / 0,60 |
| Posaune 65 (F4) | −51 | −35 / −37 | +50 / +54 | 0,45 / 0,49 |
| Posaune 74 (D5) | −18 | −16 / −16 | +36 / +42 | 0,32 / 0,38 |
| Trompete 58 (B♭3) | −77 | −55 / −59 | +74 / +78 | 0,79 / 0,87 |
| Trompete 66 (F♯4) | −37 | −30 / −23 | +16 / +43 | 0,40 / 0,53 |
| Trompete 72 (C5) | −58 | −58 / −41 | +29 / +31 | 0,72 / 0,98 |
| Trompete 78 (F♯5) | −35 | −19 / −20 | +45 / +55 | 0,42 / 0,49 |
| Alphorn 54 | −23 | −9 / −10 | +22 / +33 | 0,16 / 0,23 |
| Alphorn 61 | +3 | (Ton steht bei +6) −3 | +18 | 0,03 / 0,04 |
| Alphorn 72 | −27 | −16 … −34 | +22 / +32 | 0,30 / 0,35 |

- Der Ton sinkt bis wenige Cent über die Spitze und bleibt dort (Abstand am Ende 0 … 20 Cent; Posaune 46: 90 Cent, dort
  flacht er vorher ab). Die lineare Analyse sagt denselben Verlauf voraus (Spalten „Analyse“ in `…_kennlinie_*.txt`).
  Gegenprobe `…_band.py` über alle statisch gespielten Töne mit Kesselpegel über 60 dB: im Band unter einer Spitze
  (bis 40 % des Abstands zur nächsttieferen, mehr als 10 Cent darunter) stehen an der Posaune **0 von 1528**, an der
  Trompete 8 von 1154 (Taste 59 im ff 10 … 12 Cent unter der Spitze; vier einzelne Werte im ff an 72 / 75 / 78 / 81
  beim Umspringen), am Alphorn 31 von 598 — sieben einzelne Werte an 58 … 72 beim Umspringen, der Rest ab Taste 76: dort
  sind die Spitzen schwach (7 … 16 MΩ statt 40 … 80) und liegen 85 … 150 Cent auseinander, der Ton folgt der Lippe mit
  Steigung 0,6 … 0,85 durch alle hindurch. Die Wand gibt es also, wo die Resonanzen ausgeprägt sind — an der ganzen
  Posaune, der Trompete und dem Alphorn bis Taste 72. In der Tafel `…_reichweite.md` zählt ein Sprung unter 60 Cent
  als Reichweite mit; die großen Werte ab Alphorn 76 und Trompete 75 im ff sind solche Übergänge.
- Nach oben endet der Ton, wo die Schwelle der Analyse den Blasdruck übersteigt: Posaune 58 mf P = 3655 Pa, Schwelle bei
  +75 Cent 2148 Pa, bei +100 Cent 5800 Pa. Danach bleibt die Lippe stehen (Kessel unter −100 dB), bis der nächste
  Naturton anspricht (Posaune 58: statisch ab +220, in der Rampe erst ab +360 Cent Versatz). Bei 200 Cent/s wie in S281
  sind das 0,6 … 1,3 s ohne eigene Anregung; mit Saat (Schwankung, Strahlrauschen) setzt der neue Ton früher an —
  die 0,25 … 0,75 s aus S281.
- Wo der gestimmte Ton im Fenster zwischen den Wänden liegt, bestimmt allein die Lage der Spitze zum Ziel: an der
  Posaune stellt der Stimmer den Zug so, dass das Tal der Schwelle auf der Taste liegt (die Spitze liegt dann 18 … 237
  Cent darunter); an Trompete und Alphorn liegt die Bohrung fest.

### 3.3 Gegen die Messung

Boutin, Smith & Wolfe 2020 (sieben Spieler, B♭2 in erster Lage, Yamaha YBL 321):

- „The normal playing range is always on the upper (compliant) side of the impedance peak. However, players can lip up a
  little way from the normal range and can lip down over a rather larger pitch range. […] the lipping range is roughly
  symmetrical with respect to the frequency of the (nearly symmetrical) impedance peak.“ (S. 4137)
- Beispiel eines geübten Spielers (Fig. 3): 107,0 Hz gelippt nach unten, 114,8 Hz normal, 119,3 Hz nach oben, also
  −122 / +67 Cent um den normalen Ton; alle Spieler zusammen 100 … 126 Hz (−239 / +161 Cent).
- Schluss (S. 4143): „they are capable of ‚lipping up‘ roughly half a semitone and ‚lipping down‘ roughly a tone. The
  upper and lower limits of the range have similar values of the impedance magnitude, which are about 15 % of the
  magnitude at resonance“. Nach unten endet es nicht mit einem Sprung, sondern die Spieler „ceased to make a periodic
  sound“; gute Spieler können ohne Zug über mehrere Resonanzen gleiten („lip glissando“, S. 4143).
- Der Fluss eilt dem Druck im Mittel um 59° vor (nach oben gelippt) und um 35° (normal) und **hinkt um 55° nach** (nach
  unten gelippt): träge Last, also unter der Resonanz (S. 4140).

Die Angabe „≈ +10 Cent nach oben“ in der Probe S281 liest eine Einzelzahl (F3 auf 175,6 Hz) gegen den Sollton 174,6 Hz;
das Instrument der Messung stand tiefer (B♭2 normal 114,8 statt 116,5 Hz). Maßgeblich ist der Schluss des Aufsatzes:
rund ein halber Halbton.

| Zielgröße | Messung | Kern heute (Posaune B♭2 / B♭3, mf) |
|---|---|---|
| nach unten | −122 (geübt), bis −239 (alle); B♭3 −132; „roughly a tone“ | −146 / −55 |
| nach oben | +67 (geübt), bis +161 (alle); „roughly half a semitone“ | +102 / +60 |
| Lage des Bereichs | etwa symmetrisch um die Spitze, träge Last beim Lippen nach unten | ganz über der Spitze |
| Wechsel des Naturtons | stetig möglich (lip glissando) | 120 … 260 Cent der Lippe ohne Ton |

Dass B♭2 heute fast trifft, liegt nur daran, dass der Zug dort die Spitze 237 Cent unter den Ton stellt.

## 4. Die bekannten Abweichungen der Streuung (ST1-2 a)

Aus der Tafel `…_reichweite.md` (Steigung um 0 = `lipPitchShare`):

| Abweichung (S282) | Lage der Taste | Was geschieht |
|---|---|---|
| Deckel Trompete 59 / 60 | Spitze +3 bzw. −17 Cent zum Ziel; der Ton steht bei +12,5 bzw. +0,3 | Ton an der unteren Wand, Steigung 0,07 … 0,17: 50 Cent auf der Lippe bewegen ihn 4 … 8 Cent |
| Deckel Alphorn 58 / 61 / 68 | Spitze 0, +3, −9 Cent zum Ziel; der Ton steht bei +5 … +6 (58, 61) | ebenso, Steigung 0,03 … 0,10 |
| gegenläufig Alphorn 64 / 66 | Spitze +4 bzw. −3; 12 … 25 Cent unter der gestimmten Lippe spricht der tiefere Naturton an | an der Wand und an der Kante des Registers: Steigung nach unten −0,25 … −2,4 |
| nicht linear Trompete ff 63 / 66 / 72 | die obere Wand liegt im ff 12 … 25 Cent (Lippe) über der gestimmten Stelle | +SD kippt in den Bereich, in dem der Ton springt oder stirbt: Steigung nach oben 0,78 / 3,7 / 14 |

Das Alphorn steht an 58 und 61 sogar 5 … 6 Cent über seinem Ziel, weil das Ziel (n · Fis1, LR10 a) auf der Spitze liegt
und der Ton nicht tiefer kann. Mit `lipPitchShare` lässt sich das nicht stimmen: an der Wand gibt es keinen Versatz der
Lippe, der den Ton senkt.

## 5. Die zweite Schwingung der Lippe (Cullen u. a. 2000)

### 5.1 Quelle

Cullen, Gilbert & Campbell messen die mechanische Antwort künstlicher Lippen an einer Posaune über zwanzig
Einstellungen des Ansatzes. Schluss (S. 16–17 des Manuskripts): die Antwort hat eine Mode nach außen und zwei nach innen;
„with a fixed embouchure, for some slide positions the threshold frequency is above the measured acoustic resonance
frequency, for others the situation is reversed. The one-mass model cannot explain this behaviour.“ Und (S. 16): „A two
mass model coupling the mode with outward striking characteristics, f_L1, to the mode with inward striking
characteristics, f_L2, would allow the threshold frequency to lie above or below the acoustical resonance frequency“.

Tab. B (S. 44) gibt je Einstellung f_L1, Q_L1, 1/µ_L1 (nach außen) und f_L2, Q_L2, 1/µ_L2 (nach innen, negativ):

| Größe | Bereich über die 20 Einstellungen | Median |
|---|---|---|
| f_L2 / f_L1 | 1,169 … 1,239 | 1,18 |
| \|1/µ_L2\| / (1/µ_L1) | 0,81 … 2,0 | 1,1 |
| Q_L2 / Q_L1 | 0,76 … 1,68 | 1,2 |

(f_L1 182 … 237 Hz, Q_L1 7 … 12; die Werte in Fettdruck der Tabelle sind dort zwischen Messungen interpoliert.)

### 5.2 Theorie

Mit der zweiten Mode y₂ (ÿ₂ + (ω₂/Q₂)·ẏ₂ + ω₂²·y₂ = −a₂·Δp/µ, ω₂ = r·ω_L, Spalt H0 + y + y₂) wird

    K(Ω) = K₁(Ω) − a₂·K₂(Ω).

Zwischen den beiden Resonanzen (ω_L < Ω < ω₂) ist Re(−K₁) > 0 und Re(K₂) > 0: der Realteil der Schwellenbedingung ist
für beide erfüllt. Der Imaginärteil hat bei K₁ das Vorzeichen „nachgiebig“, bei K₂ „träge“ — je nachdem, welche Mode am
Ton überwiegt, liegt die Lösung über oder unter der Spitze, und dazwischen geht sie stetig durch die Spitze. Mit r = 1
heben sich beide auf (gleiche Phase, entgegengesetztes Vorzeichen): im Prototyp spricht dann keine Taste an. Die zweite
Resonanz muss also getrennt liegen, wie gemessen. Mit a₂ = 0 ist es das heutige Modell, Takt für Takt.

### 5.3 Prototyp (Probe `lippe_kennlinie` mit `transverse`, `querverh`, `querguete`, `querart`; Rohdaten `…_zweite_mode_*.txt`)

Zeitschritt des Kerns aus den öffentlichen Bausteinen nachgestellt (wie `k1_gemein.hpp` S275), dazu die zweite Mode.
Mit den Medianen aus Tab. B (a₂ = 1,1; r = 1,18; Q₂ = 1,2 · Q), **an der heute gestimmten Lippe, ohne neu zu stimmen**,
mf, Rampe (Ton in Cent zum Ziel je Versatz der Lippe):

| Taste | Ton über den Versatz | Zielton liegt bei | Reichweite um den Zielton | zum nächsten Naturton |
|---|---|---|---|---|
| Posaune 46 (Spitze −237) | stetig von +97 (Versatz +150) bis −283 (−425), dann Sprung auf −314 … −402 | ≈ +35 | **+97 / −283** | +150 → +175: +97 → +342, kein Abriss |
| Posaune 58 (Spitze −76) | stetig von +50 (+100) bis −290 (−475), dann −519 (Naturton darunter) | ≈ +33 | **+50 / −290** | +100 → +125: +50 → +253, kein Abriss |
| Trompete 66 (Spitze −37) | stetig von −32 (−75) bis −224 (−400) | nicht erreicht (das Register endet bei −23) | — | −75 → −50: −32 → +130, kein Abriss |
| Alphorn 61 (Spitze +3) | stetig von +36 (+250) bis −215 (−225) | ≈ +100 | **+36 / −215** | +250 → +275: +36 → +245, kein Abriss |

- Der Ton geht an allen vier stetig durch die Spitze; in keinem Fenster der Rampen fehlt der Ton. Der Pegel des
  abgestrahlten Schalls bleibt über den Bereich innerhalb von 3 … 8 dB (Spalte in Klammern der Rohdaten).
- Pp, mf, ff an Posaune 46 und 58 (mit a₂ = 1, r = 1,15): dieselben Verläufe, Pegel je Stärke wie heute gestaffelt.
- Die zwei Arten, die zweite Mode zu treiben (vom Druck über der Lippe, der schließt, wie Cullen; oder vom Druck im
  Kessel, der öffnet, wie die Bernoulli-Kraft bei Adachi & Sato), geben auf 1 … 4 Cent dieselben Töne.
- Kleinere a₂ schieben den Bereich nach oben: a₂ = 0,5 (r = 1,15) an Posaune 58: +55 / −240 um den Ton bei Versatz 0.

**Was der Prototyp nicht zeigt** und erst der Bau mit neuem Stimmen zeigen kann: Stimmung je Taste auf ±10 Cent,
Lautheit über den Umfang (LP3 a, 22 LU), Dynamik und Stufen (BD1 a – BD3 a), Tonbeginn (LR16 a, 9 … 35 Perioden),
Periodizität im ff (34m-K1, −40 dB), Schwankung und Atemgeräusch (34m-10d-3), Schwelle gegen Gilbert u. a. 2018 (HP6 a),
Rechenzeit (ein zweiter Schwinger je Takt; heute schwerster Fall 4,69 %).

**Trompete.** Mit der zweiten Mode liegt der Ton näher an der Spitze. Die Ziele der Trompete liegen heute 17 … 126 Cent
über den Spitzen der Bohrung (Smith-Watkins nach LR18 a / LR22 a, Ventile als Zylinder, Luft 20 °C); an F♯4 und C5 endet
das Register im Prototyp 14 … 24 Cent über der Spitze, das Ziel (37 bzw. 58 Cent darüber) wird im mf nicht erreicht.
Stellgrößen dafür gibt es drei: a₂ innerhalb des gemessenen Bereichs (0,81 … 2,0; kleiner = höher über der Spitze), die
Temperatur der Luft in der gespielten Bohrung (30 °C statt 20 °C heben alle Spitzen um 29 Cent) und die Lage der
gestimmten Lippe im Register. Welche trägt, ist am Haltepunkt nach dem ersten Stimmen zu entscheiden — nicht vorab.

## 6. Die zweidimensionale Lippe (Adachi & Sato 1995)

Eine Masse, die schwenkt (x, getrieben vom Druck über der Lippe) und sich streckt (y, getrieben vom Druck im
Lippenkanal), mit gleicher Feder in beiden Richtungen, Fluss nach Bernoulli mit Trägheit und Druckrückgewinn, dazu der
von der Lippe verdrängte Fluss (Gl. 1–8; Werte Tab. I: b 7 mm, d 2 mm, Gelenk 4 mm, Ruhelage x 1 mm, y −0,1 … 2 mm je Ton
von Hand, Q 3,0 offen / 0,5 geschlossen, m = 1,5 / ((2π)² f_lip), k = 1,5 f_lip). Die Autoren berichten Töne beidseits
der Resonanz in den Moden 1–3, nur darunter in 4–6 (S. 9).

Probe `lippe_zweid` an der Trompetenbohrung des Kerns (ohne Ventile, p0 2,5 kPa), Rohdaten `…_zweid_adachi.txt`:

| Ruhelage y | Ton an der zweiten Spitze (222,9 Hz) | zum dritten Naturton |
|---|---|---|
| 0,2 mm | stetig von −530 bis +35 Cent zur Spitze, Kesselpegel dabei 64 … 68 dB (kein Abfall zum Rand) | f_lip 249 … 292 Hz kein Ton |
| 0,5 mm | −604 … −50 Cent, kein Ton über der Spitze | bis 420 Hz kein Ton |
| 1,0 mm | −662 … −468 Cent | kein Ton |

Das Modell spielt unter die Resonanz, aber mit den Werten der Quelle zweieinhalbmal so weit wie gemessen und ohne den
gemessenen Abfall zum Rand (15 % der Impedanz); die Ruhelage müsste je Ton gestellt werden, und Werte für Posaune und
Alphorn gibt die Quelle nicht.

## 7. Optionen (Vorlage LB1-1, Entscheid Patrik)

Zielgrößen und Zahlen je Option stehen in der Vorlage im Sitzungsbericht und in Konzept §6 (34m-10g). Kurz:

- **a — zweite Schwingung der Lippe nach Cullen u. a. 2000** (neue Rechenfassung des Kerns `lipReed`; drei Werte je
  Instrument mit Quelle; Analyse und Stimmer um die zweite Mode erweitert; alles neu gestimmt). Mit a₂ = 0 Bit für Bit
  das heutige Modell — der Bau lässt sich stufen, mit Haltepunkt nach dem ersten Stimmen.
- **b — die Lippe bleibt; die Linie *lip* bekommt saubere Wände** (je Taste gestimmte Reichweite, der Ton bleibt an der
  Wand stehen statt zu sterben; Streuung nur innerhalb der Reichweite). Die Reichweite nach unten bleibt 0 … 150 Cent je
  nach Taste, als bekannte Abweichung mit Ursache.
- **c — die Lippe nach Adachi & Sato** (ersetzt die Lippe ganz, mit allen Werten). Nach §6 mit den Werten der Quelle
  weiter von der Messung entfernt als a, und ohne Werte für zwei der drei Instrumente.

## 7a. Nach dem Entscheid LB1-1 a: Stufe 1 und Stufe 2 (S286)

**Stufe 1 (gebaut).** Der Kern `lipReed` (`Brass.cpp`, `simulate`) rechnet die zweite Schwingung
(`BrassPerformance::lipTransverseStrength`, `lipTransverseRatio`, `lipTransverseQFactor`; getrieben vom Druck über der Lippe, der
schließt, wie Cullen), die Analyse (`Anblasschwelle`, `LipLinear::transverse…`) kennt sie; der Stimmer nimmt sie über
`lipFrom` mit. Die Werte stehen noch **nicht** in der Tafel und in keiner Datei. Mit Stärke 0 hält der enge Satz
`*34m-*,*Instrument Stimmen*,*Anblasschwelle*` 80 / 80 unter Release-clang (Abdrücke Bit für Bit, 34m-K1, 34m-10d-3).
Neuer Fall „34m-10g Kern lipReed: die zweite Schwingung …“ (ohne Stärke Bit für Bit; mit ihr spielt die Lippe unter die
Spitze; die Analyse sagt dasselbe).

**Stufe 2 (gemessen, nicht übernommen).** Messfall `LUMIVIZ_34M10G_MEASUREMENT=<datei.md>` (mit `…_QUER=<a2>,<f2/f1>,<Q2/Q1>`,
`…_LIPPE=<µ>,<Q>`, `…_NUR`, `…_TASTEN`): die Vorlage mit der zweiten Schwingung durch `brassTuning`, danach je Taste
Stimmung, Pegel, Reichweite von *lip*, Steigung, Energie neben den Teiltönen. Ergebnisse
`proben/2026-12-18_S286_lippe_messfall_*.md`; die Reichweite mit berichtigten Oktavfehlern der Tonhöhenmessung über
`…_messfall_reichweite.py`. Je Instrument rund 3½ … 6 min auf 11 Threads.

Posaune (35 Tasten; „eine“ = wie heute, „zwei“ = Mediane aus Cullen Tab. B, „zwei, Cullens Lippe“ = dazu µ 17,9 kg/m²,
Q 10 aus derselben Tabelle):

| Zielgröße | Messung / Soll | eine | zwei | zwei, Cullens Lippe |
|---|---|---|---|---|
| Tasten auf ±10 Cent, pp / mf / ff | alle | 35 / 35 / 35 | 34 / 32 / 32 (Pedalton 34 spricht nicht an; 43, 45) | 34 / 32 / 32 (34; 45, 74) |
| Zuglage B♭2 / F3 / B♭3 / D4 / F4 | erste Lage (0 m) | 0,249 / 0,201 / 0,142 / 0,107 / 0,134 m | 0,000 / 0,028 / 0,028 / 0,017 / 0,056 m | 0,000 / 0,025 / 0,027 / 0,012 / 0,053 m |
| Ton zur nächsten Resonanz | „slightly above“ (Boutin: rund +27 Cent) | 18 … 279 Cent darüber (ohne Pedalton) | meist 4 … 21 Cent darüber (B♭2 67; Taste 47 35 darunter) | meist 2 … 12 Cent darüber (dieselben Ausnahmen) |
| *lip* ab / auf B♭2 | −122 … −239 / +67 … +161 | −142 / +81 | −162, dann weiter bis −320 / +204 | −297 / +179 |
| *lip* ab / auf B♭3 | −132 / rund +50 | −63 / +48 | −141 / +80 | −130 / +62 |
| *lip* ab, hohe Lage (ab Taste 66) | keine | −15 … −40, dann der tiefere Naturton | −13 … −39, dann der tiefere Naturton | ebenso |
| Abriss beim Lippen | keiner (lip glissando) | jenseits der Wände bis Taste 69 | keiner bis auf drei Tasten ganz oben (72–74) | ebenso |
| Steigung um 0 (`lipPitchShare`) | — | 0,30 … 1,20 | 0,21 … 0,89, beidseits gleich | 0,18 … 0,70 |
| neben den Teiltönen über −40 dB | 0 | 0 | 0 | 0 |
| Schwelle S, B♭2 / B♭3 / B♭4 (70) | 944 / 1779 / 5109 Pa (Gilbert Tenor, Naturtöne 2 / 4 / 8, Recherche S249 §10; **berichtigt S289** — hier stand 1528 / rund 2890) | 793 / 1773 / 4622 | 357 / 774 / 2369 | 783 / 1798 / 7198 |
| Pegel im mf über den Umfang | LP3 a misst in LU; hier dB(A) als Vergleich | 25,9 dB(A) | 31,5 dB(A) | 32,0 dB(A) |
| pp → ff an B♭2 / B♭3 | Tafel der Dynamik (BD1 a – BD3 a) | 20,6 / 16,9 dB | 9,3 / 8,3 dB | 14,0 / 12,2 dB |

Trompete (29 Tasten): eine 28 / 28 / 29 auf ±10 Cent; zwei **14 / 7 / 5** — die übrigen liegen 10 … 52 Cent unter dem
Ziel, weil der Ton jetzt nahe an der Resonanz steht und die Resonanzen der Bohrung 17 … 126 Cent unter den
Zielen liegen. *lip* ab Median −175 (eine: −47). Sieben Fälle im pp (Tasten 71–77) über −40 dB neben den Teiltönen.

Alphorn (20 Tasten): eine 20 / 20 / 20; zwei 13 / 14 / 14 — 42, 49, 54 liegen 12 … 57 Cent unter dem Ziel (Resonanz
23 … 80 Cent darunter), an 66, 68, 70 wählt der Stimmer das Register darunter. *lip* ab Median −138 (eine: −25); die
Tasten 58, 61, 64 stehen jetzt 0 … 8 Cent unter statt 5 … 7 Cent über dem Ziel.

**Lesart.** Die zweite Schwingung behebt, wofür sie gedacht ist (Reichweite gegen Boutin an B♭2 und B♭3, kein Abriss,
gleichmäßige Steigung), und bringt die Posaune ungefragt in ihre echten Zuglagen. Sie verschiebt aber den Arbeitspunkt
aller Töne an die Resonanz, und daran hängt, was in 34m-6 bis 34m-10 für die Lippe mit einer Schwingung gestimmt wurde:

1. **Lippenwerte.** µ und Q der ersten Schwingung (LR8 a, HP5 a, LR15 a) sind für das Modell mit einer Schwingung an
   gemessene Schwellen angepasst. Mit zwei Schwingungen halbiert sich die Schwelle der Posaune; mit Cullens schwererer
   Lippe stimmt sie unten und läuft oben auf das 2,5-Fache. Cullens Tabelle selbst zeigt 1/µ mit der Lippenfrequenz
   steigend (0,04 → 0,07 m²/kg über 182 → 237 Hz) — ein Gesetz µ über f_L ist der naheliegende Ansatz.
2. **Blasdruck (LR14 a).** pp und ff sind Vielfache der Schwelle des Modells. Mit kleinerer Schwelle sinken die Drücke
   und die Dynamik (B♭2 ff 1,2 kPa statt 2,7 kPa).
3. **Bohrungen gegen die Ziele.** Trompete und die tiefen Naturtöne des Alphorns liegen mit ihren Resonanzen unter den
   Zielen; die Lippe mit einer Schwingung hat das überdeckt. Stellgrößen: die Temperatur der Luft in der gespielten
   Bohrung (heute 20 °C; 30 °C heben alle Resonanzen um 29 Cent), die Bohrung selbst, a₂.
4. **Stimmer.** Wahl des Registers am Alphorn (66 / 68 / 70), Kanten an Posaune 43 / 45, Pedalton 34.

## 8. Was offen bleibt

- Die Bedeutung der Linie *lip* (Cent der Lippe wie heute, oder Cent des gespielten Tons über eine gestimmte Kennlinie)
  ist erst mit dem gewählten Modell sinnvoll zu entscheiden.
- Das gemessene Ende nach unten („ceased to make a periodic sound“ bei rund 15 % der Impedanz) hat der Prototyp nicht
  als Zielgröße geprüft; er spielt bis zum Sprung auf den tieferen Naturton.
- Die Werte in Tab. B stammen von künstlichen Lippen an einer Posaune; für menschliche Lippen und für Trompete und
  Alphorn sind sie eine Übertragung.
