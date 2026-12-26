# Modell der Hammer-Saite (Stand Stufe 31i, S310)

> **Typ:** eigene Ausarbeitung — was LumiViz rechnet, mit Gleichungen und der Herkunft jeder Größe.
> **Entscheide und Begründungen:** `docs/audio/Spielweisen_Konzept.md` §4.1 (HS1 a, HA1 a–HA4 a, HK1 a, HK2 a,
> HT1 a–HT6 a). **Code:** seit S175 der Kern `hammerString` in `projects/libs/InstrumentModels` (`hammer/HammerSaite`,
> `hammer/HammerTon`, `hammer/Mitschwingen`), in der App `loop/Koerper`, `loop/Mitschwingen`, `loop/Geraeusche`.
> **Tests:** `test_LoopHammerSaite`, `test_LoopHammerTon`, `test_InstrumentModelsHammerPedal`,
> `test_InstrumentModelsMitschwingen`, `test_LoopMitschwingen`, `test_LoopGeraeusche`.
> „Vorläufig“ heißt: ohne Beleg gesetzt, die Messung an *Salamander* (Stufe 31d) setzt es.

## 1. Überblick

Modal nach Bank, Zambon & Fontana 2010 (*A Modal-Based Real-Time Piano Synthesizer*, IEEE TASLP 18(4)): je Teilton
der Saite gedämpfte Resonatoren, angestoßen von einem nichtlinearen Filzhammer, abgenommen als Kraft am Steg. Der
Chor (zwei oder drei Saiten je Taste) als gekoppelte Moden; die Längsschwingung als Spannung und Längsmoden; der
Dämpfer beim Loslassen. Ein Ton wird vorab gerechnet (je Taste, Dauer, Stufe einmal) und liegt dann im Tonspeicher.
Die Kraft am Steg klingt durch den Resonanzboden (§7a), die ungedämpften Saiten schwingen mit (§7b), dazu kommen die
Geräusche der Mechanik (§7c).

## 2. Größen über die Tastatur

Jede Größe ist eine Kurve aus Stützpunkten an Tasten (MIDI 21–108), in ihrer Skala monoton kubisch interpoliert
(HK1 a); eine Taste kann abweichen.

| Größe (Datei) | Skala | Vorgabe, Herkunft |
|---|---|---|
| Inharmonizität B (`inharmonicity`) | log | bis D♯2 gemessen an *Salamander* (Yamaha C5), durch das Modell hindurch (31d-4); darüber Rigaud, David & Daudet 2011, Gl. 4/5 (Diskant s_T = 9,26·10⁻², y_T = −13,64) |
| Abklingzeit 1. Stufe (`decay`) | log | an *Salamander* durch das Modell hindurch: bis 48 aus 31d-4, ab 51 aus der Suche 31i-1 (FW1-1 a, S310) |
| Abklingzeit 2. Stufe (`lateDecay`) | log | bis 48 vorläufig dreimal `decay`, ab 51 aus der Suche 31i-1, zusammen mit der zweiten Schwingungsebene (§5) und dem ungleichen Stoß (FW1-1 a) |
| Hohe Teiltöne (`highDecay`) | log | gemessen an *Salamander* (T60 bei 10·f1 zu T60 bei f1): Bass um 0,95, C4 0,64, Diskant 0,02–0,04 (31d-4) |
| Saiten im Chor (`strings`) | linear, gerundet | vorläufig 1 bis F♯1, 2 bis C3, 3 darüber |
| Verstimmung (`detune`) | linear | gemessen an *Salamander* an der Schwebung der Teiltöne 1–3, durch das Modell hindurch, ab C♯2 (zwei Saiten): 0,6–5 Cent (31d-4); im hohen Diskant ohne Treffer, interpoliert |
| Hammermasse, Exponent, Steife, Hysterese, Relaxation (`hammerMass`, `hammerExponent`, `hammerStiffness`, `hammerHysteresis`, `hammerRelaxation`) | linear, linear, log, linear, log | Masse, p, τ nach Stulov & Kartofelev 2009, Gl. 9 (HU3-1 c, S159): m = 11,074 − 0,074·n + 10⁻⁴·n² g, p = 3,7 + 0,015·n, τ = (2,72 − 0,02·n + 9·10⁻⁵·n²) µs, n = MIDI − 20. ε und Q0 nach Kartofelev & Stulov 2014, Gl. 5 und 7 (HS-3 a, S187): ε = 0,9894 + 8,8·10⁻⁵·n, F0 = 15 500·e^(0,059·n) N/mm^p, Q0 = F0·(1 − ε) — bis S187 stand der Druckfehler von 2009 (n² mit Minus) in ε. Davor (HT2 a) RT-0425 Gl. 2–4 ohne R_H — der Hammer wurde mit der Stärke kaum heller und war über Taste 71 extrapoliert weich (Befund S159) |
| Anschlagstelle (`strikePosition`) | linear | 0,12 der Länge ab Agraffe (RT-0425 Anhang A) |
| Dämpfer (`damper`) | log | 0,8 s an A0, 0,60 s an G2, 0,38 s an G3, 0,2 s ab F♯6; G2 und G3 nach Lehtonen u. a. 2009, die Enden geschätzt (FW2 a, S310); `undampedFrom` 89 aus der SFZ von *Salamander* |
| Länge, Masse je m (`stringLength`, `stringMass`) | log | RT-0425 Anhang A, µ = ρπd²/4 (HT1 a) |
| Längsverhältnis (`longitudinalRatio`) | linear | RT-0425 Anhang A, √(EA/T0), E = 2,02·10¹¹ Pa |
| Winkel am Steg (`bridgeAngle`) | linear | gemessen an *Salamander* an den Phantomteiltönen bis A2, durch das Modell hindurch (31d-4): 0,7–4,4°, an MIDI 33 die Grenze 10° (auffällig); darüber 4,4° |
| Zweite Ebene (`polarizationAngle`, `polarizationDetune`, `horizontalRatio`) | linear | offen: 0, die zweite Ebene ist aus (31d-7 A, P3-1 a) |
| Ungleicher Stoß (`strikeUnevennessSoft`, `strikeUnevennessLoud`) | linear | offen: 0, der Hammer trifft alle Saiten gleich (US4 a) |

Abgeleitet: f0 = f_Taste/√(1+B) (der erste Teilton liegt auf der Tonhöhe); T0 = 4L²f0²µ; ES = µ(2L·f_l0)².

## 3. Saite

Teilton k: f_k = k·f0·√(1 + B·k²), bis 0,45·fs (höchstens 400). Abklingen (Bank 2010, Gl. 7, in der Form von
`highDecay`): σ_k = σ_1·(1 + h·((f_k/f_1)² − 1)) mit σ_1 = ln 1000 / `decay` und h = (1/`highDecay` − 1)/99.

Jede Mode ist ein komplexer Zustand c mit Pol p = e^(λΔt) nach der Impulsinvarianz (Bank 2010, Gl. 10–11):
c ← p·(c + K·F·Δt); die Auslenkung der Mode ist Im c. Eingang K = (b0/ω_k)·g·sin(kπ x_H), b0 = 2/(Lµ) (Gl. 4c);
ein Takt Verzögerung — keine verzögerungsfreie Schleife mit dem Hammer.

Ausgang (Kraft am Steg, Gl. 16): F_b = cos α · Σ_k (kπT0/L)·Y_k, Y_k die Summe der Auslenkungen über die Saiten des
Chors.

## 4. Hammer

Masse m_H mit dem Filz nach Stulov (HU3-1 c, S159; Stulov & Kartofelev 2009, Gl. 2):
F = F0·[Φ(t) − (ε/τ)·∫₀ᵗ Φ(ξ)·e^(−(t−ξ)/τ) dξ] mit Φ = (Δy[mm])₊^p und F0 = Q0/(1 − ε) — bei langsamer Last
F = Q0·Φ (Gl. 4), beim schnellen Laden härter, beim Entlasten weicher (Hysterese); das Integral als Rekursion über
den feinen Schritt (Φ je Schritt konstant: I ← I·e^(−Δt/τ) + Φ·τ·(1 − e^(−Δt/τ))), F nie unter null; mit ε = 0 die
Feder F = Q0·Φ wie vor S159 (Bank 2010, Gl. 12). Der feine Schritt teilt den Takt durch 32 (HS-3 a: mit ε nahe 1 muss er
unter τ liegen; 8-fach lag an C8 bis 15 dB daneben). Δy = y_H − y_S,
y_S = Σ_k sin(kπ x_H)·Y_k / N (der Hammer trifft N Saiten, die sich während des Kontakts gemeinsam bewegen).
Geschwindigkeit beim Anschlag v = 5 m/s · 10^(Stufe/20) (HK2 a, HT6 a). Der Kontakt läuft achtfach feiner, bis der
Hammer 1 ms frei ist (höchstens 30 ms).

## 5. Chor: gekoppelte Moden (HT3 a)

*Herleitung (Claude, S146 — Weinreichs Arbeit selbst nicht gelesen; das Bild nach Banks Zusammenfassung,
Dissertation 2006, Kap. 4.2):*

Teilton k, Saite j = 1…N mit der komplexen Amplitude a_j, ihrer Kreisfrequenz ω_j = ω_k·2^(c_j/1200) (c_j die
Verstimmung: bei zwei Saiten ±c/2, bei drei −c/2, 0, +c/2 — `detune` ist der Abstand der äußeren) und dem eigenen
Verlust σ_s. Der Steg nimmt eine Kraft auf, die von allen Saiten zugleich kommt, und dämpft jede mit dem Verlust σ_b
auf ihre Summe:

    da/dt = A·a,  A = diag(iω_j − σ_s) − σ_b·J  (J: N×N, lauter Einsen)

Bei gleichen Frequenzen hat A den Eigenwert iω − σ_s − N·σ_b für die Gleichlage (Vektor aus Einsen) und iω − σ_s
(N − 1-fach) für die Gegenlagen. Die beiden Stufen sind damit σ_früh = σ_s + N·σ_b und σ_spät = σ_s: aus `decay` und
`lateDecay` folgen σ_s = σ_spät und σ_b = (σ_früh − σ_spät)/N (je σ = ln 1000 / T60). Mit einer Saite gilt nur
`decay`. Der Hammer stößt jede Saite mit F/N an (die Saiten bewegen sich während des Kontakts gemeinsam, der Hammer
sieht ihre Masse N·Lµ), am Steg zählt die Summe: mit A = VΛV⁻¹ ist die Antwort am Steg
1ᵀ·e^(At)·1/N = Σ_m g_m·e^(λ_m t), g_m = (1ᵀv_m)(w_mᵀ1)/N — je Teilton N komplexe Moden. Ohne Verstimmung ist g = 1
auf der Gleichlage und 0 auf den Gegenlagen: keine zweite Stufe — erst die Verstimmung legt Energie hinein. Über die
Teiltöne bleibt das Verhältnis σ_spät/σ_früh fest (von Claude gesetzt, vorläufig bis 31d).

*Rechnung:* A ist eine Diagonale minus eine Störung vom Rang eins; die Eigenwerte sind die Nullstellen von
R(z) = Q(z) + σ_b·Q′(z) mit Q(z) = Π (z − d_j) (seit 31d-7 löst der allgemeine Eigenlöser `decomposeSmall`). Der Eigenvektor ist v = (D − λ)⁻¹·1; A ist
komplex symmetrisch, also ist der linke vᵀ, und g = (1ᵀv)²/(N·vᵀv).

*Zweite Ebene* (31d-7, P2 a): jede Saite schwingt in zwei Eigenrichtungen, um γ gegen die Senkrechte gedreht und um δ
verstimmt; der Steg nimmt senkrecht σ_V auf, waagrecht σ_H = h·σ_V. Gebaut, mit den Vorgaben aus.

*Una corda* (31f, UF11 a): mit getretenem linken Pedal trifft der Hammer N − 1 Saiten und sieht nur deren Masse; die freie
Saite wird über den Steg angeregt und trägt den längeren Nachklang. Eine Einzelsaite klingt unverändert. Der Filz bleibt
derselbe — die Literatur nennt keinen Zahlenwert ([Recherche](recherche/2026-12-21_S302_halbpedal_unacorda.md)).

## 6. Längsschwingung (31b-2, HT4 a)

Nach Bank 2010, Abschnitt V: die gleichmäßige Spannung T(t) − T0 = ES·π²/(4L²)·Σ n²·y_n² (Gl. 26) und K Längsmoden
(f_l,k = k·f_l0 bis 0,45·fs) mit ihrer dynamischen Antwort (Gl. 27, 28), angeregt von Paaren der Quermoden
(Gl. 22b; die Kraft von Mode 3 für die ungeraden, die von Mode 4 für die geraden). Im Chor bewegt sich jede Saite
mit Y/N (von Claude so genähert). Quermoden in die Produkte nur bis fs/4 (kein Aliasing). Abklingzeit der Längsmoden
ein Zehntel von `decay` („an order of a magnitude lower“, Bank, Diss. 2006, S. 80). Hochpass 20 Hz gegen den
Gleichanteil der Spannung (von Claude). Am Steg mit sin α (Chabassier, Joly & Chaigne 2013, Gl. 21). Gerechnet,
bis die Spannung 100 dB unter ihrer Spitze liegt (höchstens 10 s).

## 7. Dämpfer und Länge des Tons

Beim Loslassen (Taste unter `undampedFrom`) wird jeder Pol auf σ = max(σ, ln 1000 / `damper`) gesetzt — der
Dämpfer verkürzt die Abklingzeiten (Bank 2010, S. 12). Die Länge des Tons: gehalten plus Nachklang bis −60 dB unter
dem Dämpfer bzw. ohne Dämpfer bis −60 dB der zweiten Stufe, höchstens 30 s; am Ende 5 ms ausgeblendet. Ausgabe
in Einheiten von 200 N (`kHammerForceReference`, von Claude; der Pegel des Instruments steht in der Datei).

**Halbes Pedal** (HP7-2 a, HP7-3 a, S306). Der Dämpfer steht zwischen „liegt ganz an“ (u = 0) und „frei“ (u = 1), in 16
Stufen; u ist der Wert der Spur *Sustain*. Mit σ_D = ln 1000 / `damper` gilt je Pol

σ(u) = σ + (max(σ, σ_D) − σ) · g(u), g = 1 − u in der Berührung, danach g = (1 − u)^2,5.

Die Berührung dauert 0,16 s; sie beginnt, wenn die Taste losgelassen wird und das Pedal nicht ganz getreten ist, und wenn
das ganz getretene Pedal nachlässt. Ein Wechsel zwischen zwei Stufen beginnt keine neue. Bei u = 0 und u = 1 rechnet der Ton
Bit für Bit wie ohne halbes Pedal. Exponent und Dauer der Berührung sind an G3 nach Lehtonen, Askenfelt und Välimäki 2009, Abb. 3, gesetzt
([Herleitung](2026-12-23_S305_herleitung_halbes_pedal.md)). Die Länge des Tons folgt den Stufen: 60 dB über alle Abschnitte
zusammen.

## 7a. Resonanzboden (31c)

Die Kraft am Steg wird mit der Antwort des Bodens am Stegpunkt der Taste gefaltet, gehört an zwei Orten darüber. Der Boden
ist eine Körperdatei (`lib:steinway_d`), vorab aus einem Bauplan gerechnet: Moden der Platte mit Rippen und Stegen, Dämpfung
je Werkstoff, Abstrahlung nach Rayleigh, oben ein statistischer Teil (`../koerper/`, Modul-Doku `InstrumentBody`). Die zwei
gedachten Glasflügel (UF14 a) unterscheiden sich nur im Körper: `lib:steinway_d_glass`, `lib:steinway_d_glass_same_mass`.

**Der Boden ist bespannt** (LT2 a, S307): die Datei trägt den blanken Boden, die Saiten geben jeder Mode den Verlust
Δη_n = Σᵢ Nᵢ·Z₀ᵢ·φₙ(i)² / ωₙ dazu, mit der Wellenimpedanz Z₀ = 2·µ·L·f₁ (zusammen 589 kg/s). Kein Wert ist angepasst.

**Der Boden bremst die Saite** (LT2 a, ändert UF8 a): je Teilton verliert sie über den Steg α = 2·f₁·N·Z₀·Re Y(f). Die gemessenen
Abklingzeiten enthalten das im Mittel schon; auf den Verlust am Steg kommt deshalb nur die Abweichung vom Median über ±3 Tasten und
±6 Halbtöne, nach unten höchstens bis zum inneren Verlust der Saite
([Herleitung und Messung](2026-12-23_S307_lautheitsspruenge_am_boden.md)).

## 7b. Mitschwingen (31e, UF8 a, UF9 a, MS1 a, MS2 a)

Alle Saiten, deren Dämpfer gehoben ist (Sustain-Pedal, gehaltene Taste, ab `undampedFrom` immer), werden von der Bewegung des
Bodens angeregt und klingen durch ihn. Einseitig nach Bank, Zambon & Fontana 2010: das Mitschwingen wirkt nicht auf den Ton
zurück. Gerechnet auf der Summe der Töne je Pedalfenster, bei 6 kHz bis 2 kHz; ein Fenster
ist höchstens 4 s lang, seine Stücke überblenden 1 s (MS1-4 a). Die Kopplung ist je Teilton höchstens der ganze
Verlust der ersten Stufe — eine obere Schranke ([Messung](proben/2026-12-21_S302_mitschwingen_messung.md),
[Bau](proben/2026-12-21_S302_mitschwingen_bau.md)). Mit halbem Pedal öffnet das Fenster ab der ersten Stufe, und jede
mitschwingende Saite trägt den Zusatz des Dämpfers mal (1 − u)^2,5 (HP7-4 a).

## 7c. Geräusche der Mechanik (GR2 a)

Nicht gerechnet, sondern aufgenommen (*Salamander*): das Loslassen jeder Taste und das Treten und Loslassen des
Sustain-Pedals, als eigene Klänge neben den Tönen ([Befund](2026-12-21_S302_befund_geraeusche.md)).

## 8. Anschlagstärke (HA3 a, HK2 a, HT6 a)

laut der Note ∝ Hammergeschwindigkeit; Stufe = round(20·lg laut / 1 dB) auf −40 … 0, im Namen des Tons `:a<stufe>`;
der Rest laut / 10^(Stufe/20) ist Pegel am Schlag. Die Planung erfährt den Hammer über die Auskunft `InstrumentLookup`
(HT5 a).

## 9. Geprüft (Release-clang, S146)

E1 fällt in 3 s um 8,14 dB (soll 8,14); Teiltöne 5, 10, 15 auf 1 Cent nach B; ff gegen pp heller (Teilton 8 zum
Grundton −21 gegen −32 dB); zwei Stufen mit Verstimmung (C4 13,6 → 2,5 dB/s); Dämpfer; Phantomteilton wächst mit ES
(+18 dB bei neunfachem ES); Auslenkung gegen Chabassier Tab. IV 0,4 … 0,6 der Tabelle; Rechenzeit 2,3 % der
Echtzeit im Bass, 1,1 % in der Mitte.

## 9a. Geprüft mit dem Hammer nach Stulov (Release-clang, S159, HU3-1 c)

Kontaktzeit mf / ff: A0 6,6 / 5,4 ms, C2 3,6 / 2,9, C4 2,3 / 1,8, C6 1,40 / 1,09, G7 1,05 / 0,71, C8 0,86 / 0,52 (am
Flügel „about 4 ms in the bass to less than 1 ms in the highest treble“, Askenfelt & Jansson, KTH). Helligkeit je
Stärke (dB Teilton n gegen Grundton je dB Pegel, n = 2 … 8): C4 0,32 / 0,27 / 0,64 / 0,87 / 1,12 / 1,98 / 2,72
(*Salamander* 0,20 / 0,25 / 0,69 / 0,98 / 0,97 / 1,65 / 1,92), C6 0,38 / 0,78 / 1,08 / 1,11 / 1,09 / 2,50 / 3,65
(*Salamander* 1,17 / 0,73 / 2,18 / 1,48 / 1,53 / 1,81 / 2,55) — mit RT-0425 an C6 0,3 bei allen n. Auslenkung gegen
Chabassier Tab. IV 0,32 … 0,74 der Tabelle (vorher 0,36 … 0,74).

## 10. Bekannte Grenzen

- **Die zweite Ebene kostet Rechenzeit** (S310, ruhiger Rechner, 4 s Ton, Anteil an der Echtzeit eines Kerns): Taste 60 6,7 % statt 2,3 %,
  Taste 72 3,4 % statt 0,9 %. Der Bass rechnet ohne sie wie vorher (21: 3,7 %, 40: 4,8 %).
- **Der Winkel am Steg trifft an Taste 33 nicht:** er steht an seiner Grenze von 10°, die Phantome bleiben 14 dB zu schwach; der Test hält die
  Abweichung fest.
- Die Rückwirkung des Bodens ist erste Ordnung und ändert nur das Abklingen, nicht die Tonhöhe; die Saiten heben die tiefen
  Bodenmoden nicht an (gemessen rund 20 Hz). Das Mitschwingen bremst den Ton nicht (UF8 a).
- Halbes Pedal: gemessen ist G3; Bass und Diskant rechnen mit demselben Gesetz, übertragen. Die Dauer der Berührung (0,16 s)
  ist ein einzelner Messwert. Im Bass wachsen hohe Teiltöne in der Messung an (Kipppunkt von HP7-2 a), im Modell nicht.
- **Die Lautheit springt von Taste zu Taste** (S307): im Median 1,4 LU gegen das Mittel der beiden
  Nachbarn, an Taste 75 5,3 LU (S310; vor LT2 a 14 LU); direkt von Taste zu Taste höchstens 7,7 LU (75 → 76; mit den Kurven aus 31d-4 11,1);
  *Salamander* liegt bei höchstens 5 LU, gemessen auf jeder dritten Taste ([Bericht](2026-12-23_S307_lautheitsspruenge_am_boden.md) §7).
- **Der Dämpfer wirkt auf alle Teiltöne gleich** (FW3 b, S307). Ein Filz dämpft in Wirklichkeit je nach der Form der Schwingung
  unter ihm: an C1 klingt Teilton 7 länger als Teilton 8 (rund doppelt so lang). Gerechnet verbessert das G3 ganz angelegt und
  verschlechtert das halbe Pedal ([Rechnung](2026-12-23_S307_daempfer_je_teilton_und_una_corda.md)).
- An Taste 55 klingt die Saite mit Una corda in der 3. Sekunde 0,5 dB leiser statt lauter als ohne (60: +2,9, 72: +6,4 dB); mit den
  Kurven aus 31d-4 lag auch sie darüber. Dort überwiegt der ungleiche Stoß der Suche (S310).
- Unter Taste 51 gelten noch die Kurven aus 31d-4 ohne zweite Ebene (FW1-1 a): die Suche trifft dort besser, springt aber von Taste
  zu Taste.
- **Una corda macht die Tasten 78 bis 90 heller statt dunkler.** Der Hammer liegt dort länger an als eine Schwingung des
  Grundtons, und der weichere Filz schiebt diesen in die Nullstelle der Hammerkraft (C6: Grundton −6,1 dB, Teilton 2 und 3
  +8,6 / +7,9 dB). Folge des Kontakts im Diskant, wie der nächste Punkt.
- **Die Helligkeit je Stärke im Diskant** weicht ab Taste 66 von *Salamander* ab: leise zu hell, laut zu dunkel (HS-4; braucht
  Quellen aus `Bibliothek_offen.md`, Abschnitt S187).
- **Direktschall** (Energie der ersten 5 ms gegen die folgenden bis 50 ms): im Modell −3,6 bis +9,9 dB, bei *Salamander* −30,6 bis +4,5 dB. Das
  Modell rechnet keinen Raum; ob das die Ursache ist, ist nicht geprüft (SB1 a, FW5 a).
- Hammer ohne Schaft; Chor-Näherung (gemeinsame Bewegung beim Kontakt); Längsschwingung je Saite
  mit Y/N.
- Viele Vorgaben vorläufig (Tabelle in §2); die Auslenkung liegt unter Chabassiers Werten (Ursache offen).
