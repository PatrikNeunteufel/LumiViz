> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-07_43_blech_tonbeginn` (gestellt in LumiViz S252 zu LR16 a, Teilschritt 34m-8), Lauf 2026-12-07 18:49–19:04, claude-opus-5-5; abgeholt in S271.
> **Unverändert abgelegt in S271** — nur dieser Kopf ist dazugekommen. Die Skripte des Laufs liegen im Ordner gleichen Namens, die gelesenen PDFs unter `…\cmake\quellen\lippe-rohr\` (nach Autor benannt; Hruška 2015 und Li u. a. 2016 aus dem Ergebnisordner von Lauf 42).
>
> **Gegengelesen in S271** (an den Seitenbildern des Laufs und am Seitenbild der abgelegten PDF):
> - **Hruška u. a. 2015 Abb. 4 — stimmt:** Mundruck vor dem Lösen 3,8 → 4,5 kPa (0–0,09 s), danach Schwingung um ein Mittel
>   von rund 4 kPa zwischen 2 und 5,8 kPa, kein Überschwinger des Mittels; die Lippen öffnen ab dem ersten Zyklus voll
>   (rund 2000 px ab 0,10 s); der Schall erreicht den halben Endwert fast sofort. „Initial leap … almost 2 kPa“ passt zum
>   ersten Ausschlag der Schwingung, nicht zu einem Anstieg des Mittels.
> - **Stevenson 2009 Abb. 6.4 (S. 171) — stimmt:** Mundruck ohne Zunge 2,0 → 2,7 kPa über rund 80 ms, also rund 9 Pa/ms;
>   „10Pa/s“ im Text ist verschrieben. Lippenöffnung ab rund 70 ms, volle Amplitude rund 130 ms.
> - **Luce & Clark 1967 S. 1240, Abschn. E — stimmt wörtlich** (am Seitenbild der PDF): „about 50 msec, with an average
>   deviation of about 20 msec, independent of the frequency of the note or the instrument“.
> - Nicht nachgeprüft: Li u. a. 2016 Abb. 4 (Klarinette), Velut 2016 Tab. II (im Lauf am Bild geprüft), Berjamin Tab. 2.
> - Rechte: die Kopie von Luce & Clark (ibew.org.uk) trägt den ASA-Vermerk; sie liegt nur in der privaten Ablage
>   `quellen`, nicht im Repo.

# Bericht: Blechblasinstrumente — Tonbeginn: Einschwingzeit und Mundruck beim Zungenstoß

> **Auftrag:** `auftraege/2026-12-07_43_blech_tonbeginn.md`  
> **Datum:** 2026-12-07  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 12 Websuchen (Suchmaschine; Zusammenfassungen nur als Wegweiser benutzt), 20 Rohabrufe mit `lade.py`
> (12 gelungen, 8 gescheitert), 8 lokale PDFs unter `…\cmake\quellen\lippe-rohr\` gezielt durchsucht, 5 PDFs aus dem
> Ergebnisordner von Lauf 42 gelesen. **Nicht erreicht:** Acta Acustica 2026 (Amann u. a., `aacus250188`, 403), Luce &
> Clark 1967 beim Verlag (403 — der Volltext kam aus einem offenen Archiv, siehe §5), muwidb-Scans `fri_klg_22_014…017`
> (404), Bertsch (IOA, 404), ISMA 2014 „Tonguing on brass instruments“ (404), Fréour 2013 (McGill gab nur die
> Landeseite, kein PDF), Meyer „Akustik und musikalische Aufführungspraxis“ (Buch, nicht im Netz), Melka 1970, Strong &
> Clark 1967, Bouhuys 1965/1968 (nicht offen gefunden). Adachi & Sato 1995 (lokal) hat keine Textebene; OCR war nicht
> verlangt, deshalb nicht gelesen.  
> **Bericht 42** (Alphorn) lag vor und wurde zuerst gelesen; seine Funde (Hruška 2015, Logie 2009, Pégeot 2025, Li 2016)
> sind hier ausgewertet, nicht neu gesucht. Das Alphorn selbst bleibt hier draußen (Lauf 42, Lücke 4: nichts gefunden).

Marken: `[wörtlich]` Wortlaut/Wert aus der Quelle gelesen; `[Ablesung]` eigene Ablesung an einer Abbildung (Bild unter
`seiten/`); `[eigene Rechnung]`, `[eigene Einschätzung]`; `[nur Zusammenfassung]`.

---

## 1. Gemessene Einschwingzeit von Trompete und Posaune (Lücke 1)

**Antwort in einem Satz:** Gemessen steht der Ton an Trompete und Posaune nach **rund 10–70 ms** — Luce & Clark 1967
(≈ 900 Töne, pp / mf / ff, je zwei Orchesterbläser) geben für den Grundton der Trompete ≈ 10 ms unabhängig von Tonhöhe
und Stärke, für die Posaune ≈ 7 Perioden des Grundtons, für alle Blechbläser außer Horn ≈ 50 ± 20 ms; Stevenson 2009
findet mit Kamera und Mundstückdruck „in all cases“ höchstens 50 ms bis zum stehenden Ton.

| Quelle | Stelle | Wert | Instrument / Ton | Stärke | Spieler, Messkette | Definition der Zeit | Marke |
|---|---|---|---|---|---|---|---|
| D. Luce, M. Clark Jr.: „Physical Correlates of Brass-Instrument Tones“, JASA 42 (6), 1967, S. 1232 ff. | S. 1237, Abschn. III.A | „The duration of the transient time of the fundamental is about 10 msec, independent of the frequency and the dynamic marking at which the note was sounded.“ | Trompete, chromatische Skalen | pp, mf, ff | 2 Trompeter („best in their orchestras“), Aufnahme im reflexionsarmen Raum des MIT, zeitabhängige Fourier-Analyse der ersten 11 Teiltöne | Einschwingdauer der Amplitude des Grundtons (keine Schwelle in Prozent genannt) | `[wörtlich]`, am Bild geprüft (`seiten/Luce_Clark_1967_…_S0006_110dpi.png`) |
| dieselben | S. 1238, Abschn. III.B | „The duration of the transient of the fundamental is about seven cycles, independent of the note frequency. For the lowest octave, all components reach full steady-state amplitude within 5–10 cycles of the fundamental. The number of cycles of the fundamental during the rise time of the higher-frequency components increases and tends to 70 msec for notes above 400 cps.“ | Posaune | pp, mf, ff | 2 Posaunisten, wie oben | wie oben, in Perioden | `[wörtlich]`, am Bild geprüft (`…_S0007_110dpi.png`) |
| dieselben | S. 1238, III.A | Blips: Dauer 3–10 ms; „The amplitude and duration of the blip(s) increases by a factor of about 4 as the dynamic marking is changed from pianissimo to fortissimo“ | Trompete | pp → ff | wie oben | – | `[wörtlich]`, Bild geprüft |
| dieselben | S. 1240, III.E (Zusammenfassung ohne Horn) | „The duration of the attack transient during which significant frequency and amplitude changes take place is about 50 msec, with an average deviation of about 20 msec, independent of the frequency of the note or the instrument.“ | Trompete, Posaune, Tuba | alle drei | wie oben | Dauer bedeutender Frequenz- und Amplitudenänderung | `[wörtlich]` aus der Textebene (Spalten sauber getrennt), Seite nicht als Bild geprüft |
| Luce & Clark 1967, umgerechnet | – | 7 Perioden = **60 ms** bei B♭2 (116,5 Hz), **40 ms** bei F3 (174,6 Hz), **20 ms** bei F4 (349 Hz) | Posaune | – | – | – | `[eigene Rechnung]` |
| S. D. F. Stevenson: „Experimental Investigations of Lip Motion in Brass Instrument Playing“, Diss. Edinburgh 2009 | S. 166, Abschn. 5.8 | „The time to reach the steady state regime was, in all cases, no longer than 50ms.“; S. 118: „A typical starting transient on a brass wind instrument has a duration of approximately 50ms.“ | Naturhorn (2,7 m / 5,6 m), Tenor- und Bassposaune; F3, B♭3, B♭4, dazu B♭2 an der Bassposaune (S. 120 f.) | nicht genannt | 6 Bläser (3 Horn, 2 Tenor-, 1 Bassposaune), Hochgeschwindigkeitskamera durchs Glasmundstück, Mundstückmikrofon, Mikrofon am Schalltrichter | Zeit bis zum stehenden Regime | `[wörtlich]` (Textebene, lokal) |
| dieselbe | S. 171, Abb. 6.4 | Lippenschwingung sichtbar ab ≈ 70 ms, volle Amplitude ≈ 130 ms → **≈ 60 ms ≈ 7 Perioden** | Tenorposaune B♭2, 1. Zug | nicht genannt | Spieler DMC, **ohne Zunge** (S. 171: „asked not to articulate the notes … using their tongues“) | von erster sichtbarer Lippenschwingung bis volle Amplitude | `[Ablesung]` (`seiten/Stevenson_2009_…_S0198_110dpi.png`), Raster 50 ms, Ablesung ± 10 ms |
| S. M. Logie: „An Acoustical Study of the Playing Characteristics of Brass Wind Instruments“, Diss. Edinburgh 2012 | S. 35 und 43 | „the time for a transient is typically around 50ms; this was first reported by Luce and Clark [Luce 67]“ | Blech allgemein | – | aus zweiter Hand | – | `[wörtlich]`, Zitat von Luce & Clark |
| V. Hruška, M. Švejda, M. Guštar: „Transients of trumpet tone: basic links between perception and measurements of lips opening surface and pressure in player's mouth“, Vienna Talk 2015 | S. 5, Abb. 4 | Lippen öffnen und schließen ab dem ersten Zyklus voll („Lips are opening and fully closing from the very beginning“ — `[wörtlich]`); Schall: erster Ausschlag bei 0,10 s mit ≈ 2,5 Pa, volle Hüllkurve ≈ 4 Pa bei ≈ 0,17 s; **halber Endwert nach ≲ 10 ms** | Trompete F4 (349 Hz) | mf, „sharp beginning“ | 1 Spieler (semiprofessionell), Glasmundstück, Kamera 12 000 B/s, Mundinnendruck 2000 Hz, Mikrofon 0,5 m | halber Endwert der Schallhüllkurve | `[Ablesung]` (`seiten/Hruska2015_Abb4_300dpi-2.png`) |
| dieselben | S. 5, Abb. 5 und 6 | Lippenöffnung: erste Bewegung 0,12 s, volle Schwingamplitude ≈ 0,155 s → **≈ 35 ms ≈ 12 Perioden**; Schall: Höchstwert ≈ 1,3 Pa bei ≈ 0,27 s, halber Wert ≈ 0,20 s → **≈ 50 ms** nach dem ersten Schall (0,15 s) | Trompete F4 | p, „soft beginning“ | wie oben | halbe Amplitude | `[Ablesung]` (`seiten/Hruska2015_Abb5_6_300dpi-2.png`) |
| G. Evangelista, A. Acquilino: „A wavelet-based method for the estimation of clarity of attack parameters in non-percussive instruments“, DAFx25 | S. 5 f. | Beispiel Trompete mit geräuschhaftem Anstoß: Anstoßdauer 182 ms; „typical well-rated attacks (≤160 ms)“ | Trompete (Datenbank) | – | Tonaufnahmen | Ende des Anstoßes = Harmonische stehen (Wavelet-Trennung, −3 dB) | `[wörtlich]` aus der Textebene, zweispaltig vermischt, nicht am Bild geprüft; andere Definition |

**Tief / mittel / hoch; leise / laut:** Luce & Clark sagen ausdrücklich „unabhängig von der Frequenz und der Stärke“
(Trompete, Grundton) und „unabhängig von der Tonhöhe“ in Perioden (Posaune); eine Tabelle je Ton und Stärke steht im
Aufsatz nicht. Für die Posaune folgt aus „sieben Perioden“: unten (B♭1–B♭2) 60–120 ms, Mitte (F3) 40 ms, oben (F4)
20 ms, die oberen Teiltöne bis 70 ms `[eigene Rechnung]`.

**Nicht gefunden:** Meyer (Tabellen der Einschwingzeiten) — Buch, keine Fundstelle im Netz (Suche „Meyer Einschwingzeit
Trompete Posaune …“); Melka 1970, Strong & Clark 1967 — nicht gesucht über Titel hinaus, kein offener Volltext in den
Treffern; Hirschberg u. a. 1996 — nicht gesucht (Stoßwellen, kein Tonbeginn).

---

## 2. Mundruck über die Zeit am Tonbeginn (Lücke 2)

**Antwort in einem Satz:** An Blechbläsern ist **kein Überschwinger des mittleren Mundrucks** beim Lösen der Zunge
gemessen — an der Trompete (Hruška 2015, ein Spieler) steht der Druck hinter der Zunge schon vor dem Lösen auf dem Wert
des Dauertons (gebaut über ≈ 0,1 s) und sinkt beim Lösen eher leicht ab; einen Überschwinger gibt es gemessen nur an der
Klarinette, bei Akzent und Sforzando (bis ≈ 2,3-fach), und er klingt in Zehntelsekunden ab, nicht in 20 ms.

| Quelle | Stelle | Wert | Instrument, Ton, Stärke | Spieler, Messkette | Marke |
|---|---|---|---|---|---|
| Hruška u. a. 2015 (wie oben) | S. 5, Abb. 4 | Mundinnendruck vor dem Lösen 3,8 → 4,5 kPa (0–0,09 s, gebaut hinter der Zunge); nach dem Lösen Mittel ≈ 3,8–4 kPa mit Schwingung 2–5,8 kPa, dann Mittel ≈ 4,5 kPa ab ≈ 0,3 s; **Verhältnis Spitze vor dem Lösen / Dauerton ≈ 1,0** | Trompete F4, mf, scharfer Anstoß | 1 Spieler, Differenzdruckmesser eigener Bauart, 2000 Hz | `[Ablesung]` (`seiten/Hruska2015_Abb4_300dpi-2.png`) |
| dieselben | S. 5, Text | „Initial leap of mouth pressure is almost 2 kPa (see Fig. 4), then a small attenuation and regular attack transient after brassy crack at the beginning comes.“ | wie oben | wie oben | `[wörtlich]`. Was „leap“ meint, sagen die Autoren nicht; im Bild passt es zum ersten Schwingungsausschlag (≈ 2 kPa unter das Mittel), nicht zu einem Anstieg des Mittels `[eigene Einschätzung]` |
| dieselben | S. 5, Abb. 5, Text | Druck vor dem Einsatz 2,1 → 2,4 kPa über ≈ 0,1 s, nach dem Einsatz Mittel ≈ 2,0 kPa, dann langsam fallend; „Initial ‚blow off‘ of ca. 250 Pa is observed at 0.1s“; „Initial leap of mouth pressure is less than 1 kPa“ | Trompete F4, p, weicher Anstoß | wie oben | `[Ablesung]` / `[wörtlich]` |
| dieselben | S. 6, Abb. 10 | Dreifachzunge: bei „ta“ eine Spitze im Mundruck, bei „ka“ keine: „Without tongue action there is no clear peak in the mouth pressure – it is a master technique to build the peak properly.“ | Trompete F4, mf, Dreifachstaccato | wie oben | `[wörtlich]`; Höhe der Spitze nicht abgelesen (Abb. nicht ausgewertet) |
| Stevenson 2009 | S. 172 f., Abb. 6.4–6.6 | ohne Zunge: Mundruck steigt gleichmäßig bis ≈ 2,5 kPa, wo die Schwingung einsetzt; „During the note the DC component of the mouth pressure remains approximately constant.“; Wechselanteil ≈ 1 kPa, im Einschwingen größer als im Dauerton | Tenorposaune B♭2, F3 (1. und 6. Zug) | Spieler DMC, Drucksensor Sensortechnics HCXM050D6H über Schlauch im Mundwinkel | `[wörtlich]` |
| dieselbe | S. 172 f. | Anstiegsrate „10Pa/s“ (B♭2), „18Pa/s“ (F3, 1. Zug), „10Pa/s“ (6. Zug), Horn ebenfalls „10Pa/s“ | Posaune, Horn F3 | wie oben | `[wörtlich]` — **Einheit vermutlich verschrieben:** Abb. 6.4 zeigt 2,0 → 2,7 kPa über ≈ 80 ms, also ≈ 9 Pa/ms `[Ablesung]`, `seiten/Stevenson_2009_…_S0198_110dpi.png` |
| dieselbe | S. 174 f., Abb. 6.7 | Horn F3 ohne Zunge: Mundruck 1,6 → 2,0 kPa bis zum Einsatz (≈ 75 ms), danach Mittel ≈ 2,2 kPa, kein Überschwinger des Mittels | Horn F3, Spieler JC | wie oben | `[Ablesung]` (`…_S0201_110dpi.png`) |
| W. Li, A. Almeida, J. Smith, J. Wolfe: „How clarinettists articulate: The effect of blowing pressure and tonguing on initial and final transients“, JASA 139 (2), 2016, S. 825–838 | S. 825, Abstract | „Pmouth reaches a higher peak value for accented and sforzando notes, followed by a steady decrease for accented notes or a rapid fall to a lower, nearly steady value for sforzando notes.“ | **Klarinette (Rohrblatt, nicht Blech)**, geschriebenes C5 u. a., mf | 3 Profis, 3 Studenten; Zungenkontakt elektrisch, Mund-, Mundstück-, Fass- und Schalldruck | `[wörtlich]` |
| dieselben | S. 828, Abb. 4 | normal: Spitze ≈ 3,7 kPa, danach ≈ 3,4 kPa (≈ 1,1-fach); Akzent: ≈ 4,3 → ≈ 3,3 kPa über ≈ 1 s (≈ 1,3-fach); Sforzando: ≈ 5 kPa → ≈ 2,2 kPa in ≈ 0,3–0,5 s (≈ 2,3-fach); Anstieg vor dem Lösen ≈ 0,1–0,25 s | Klarinette, C5, Spieler D | wie oben | `[Ablesung]`, Raster 1 kPa / 0,5 s (`seiten/Li_etal_ArticulationEcology_UNSW_S0004_110dpi.png`) |
| dieselben | S. 829 | normal: „Pmouth increases rapidly before the tongue releases the reed at t = 0 … After t = 0, Pmouth continues increasing and then remains almost constant“ | Klarinette | wie oben | `[wörtlich]` |
| dieselben | S. 830 | bei normaler Artikulation beginnt der exponentielle Anstieg des Grundtons in einem Beispiel erst ≈ 40 ms nach dem Lösen — Zunge gelöst **unter** der Schwelle | Klarinette | wie oben | `[wörtlich]` |

**Nicht gefunden:** Bouhuys 1965 / 1968 im Volltext (nur über Fletcher & Tarnopolsky 1999 als Dauerton-Werte, siehe
Bericht 41); Fletcher & Tarnopolsky 1999 hat keine Zeitverläufe des Tonbeginns (Suche „tongu“, „attack“, „starting
transient“, „overshoot“: 0 Treffer); Fréour 2013 (McGill gab nur die Landeseite, `abrufe/Freour_2013_PhD_McGill.pdf`
ist trotz Endung eine HTML-Seite); Amann u. a., Acta Acustica 2026 (Lippenkräfte und Mundruck an 31 Posaunisten, auch
„note onsets“ `[nur Zusammenfassung]`) — 403 beim Rohabruf, in die Ladeliste.

---

## 3. Wie Modelle den Tonbeginn anstoßen (Lücke 3)

**Antwort in einem Satz:** Die gelesenen Zeitschrittmodelle stoßen den Ton nicht mit einer gemessenen Zunge an — Velut
2016 startet aus der Ruhelage mit geglättetem Druckschritt und bekommt **dieselben Sekunden langen Einschwingzeiten wie
LumiViz** (9,7 s bei 1,01 · S, 0,74 s bei 1,23 · S, 0,17 s bei 2,45 · S), Berjamin u. a. 2017 setzen eine gewählte
Anfangsauslenkung und -geschwindigkeit der Lippe, und Stevensons künstlicher Mund ersetzt die Zunge durch einen
Stopfen.

| Quelle | Stelle | Anstoß | gemessen / gewählt | Marke |
|---|---|---|---|---|
| L. Velut: „Contrôle par le musicien des régimes d'oscillation des instruments de la famille des cuivres“, Diss. Aix-Marseille 2016 | S. 62 | „La pression dans la bouche n'est pas une constante, mais une fonction porte régularisée de classe C2. … La simulation est initialisée sur la solution stationnaire du système“ | gewählt (Löser-Gründe, Verweis auf Silva 2009) | `[wörtlich]` |
| derselbe | S. 63, Tableau II | Posaune, fl = 90 Hz, Schwelle 1222 Pa, 2. Regime: t95 = **9,71 s** (1234 Pa = 1,01 · S), **0,74 s** (1500 Pa = 1,23 · S), **0,31 s** (2000 = 1,64 · S), **0,215 s** (2500 = 2,05 · S), **0,168 s** (3000 = 2,45 · S); Re(λ) = 0,286 / 5,559 / 12,026 / 16,09 / 18,851 s⁻¹ | Modell | `[wörtlich]`, am Bild geprüft (`seiten/Velut_2016_…_S0064_110dpi.png`); Vielfache von S `[eigene Rechnung]` |
| derselbe | S. 63 | Definition: „la durée nécessaire pour atteindre 95% de l'amplitude du régime établi“; S. 64: t_transient ≈ ln(A·√(pb − pthresh)) / Re(λ) | Modell | `[wörtlich]` (Formel nur aus Textebene, Wurzel aus dem Satz „proportionnel à la racine“ erschlossen — nicht gegengeprüft) |
| H. Berjamin, B. Lombard, C. Vergez, E. Cottanceau: „Time-domain numerical modeling of brass instruments including nonlinear wave propagation, viscothermal losses, and lips vibration“ (arXiv 1511.04247) | S. 21, Tab. 2 | y0 = 4 · 10⁻³ m, y1 = −4 m/s, yeq = 5 · 10⁻⁴ m, pm = 20 · 10³ Pa (Anfangsöffnung das 8-Fache der Ruhelage) | gewählt: „issued both from different publications [42, 43] and from trial and errors until self-oscillations are obtained“ | `[wörtlich]`, Tabelle am Bild geprüft (`seiten/Berjamin2017_Tab2c_150dpi-21.png`) |
| Stevenson 2009 | S. 177 f., Abb. 6.10–6.12 | künstlicher Mund ohne Zunge: Stopfen gezogen, Pumpe an, Stopfen „rapidly reinserted (by hand)“ → schneller Anstieg, dann langsamer bis ≈ 1–1,5 kPa, wo die Schwingung beginnt | Versuch, Verlauf gemessen, nicht gesteuert | `[wörtlich]` |
| dieselbe | S. 185 | „There is an initial oscillation of the lips which creates an acoustic pulse. … Once it returns to the mouthpiece the oscillation receive acoustical feedback and the oscillation is reinforced.“ | Deutung der Messung | `[wörtlich]` |
| M. Pégeot u. a., Forum Acusticum 2025 (aus Bericht 42) | S. 2887 | „the system transients last few seconds after both parameters are fixed“ (Sopranposaune nahe einer doppelten Hopf-Bifurkation) | Modell | `[wörtlich]` nach Bericht 42 |
| W. Li u. a., „The effect of blowing pressure, lip force and tonguing on transients: a study using a clarinet-playing machine“ (UNSW, `abrufe/Li_etal_ArticulationRobot_UNSW.pdf`) | S. 5 | Blatt kehrt nach dem Lösen der Zunge in ≈ 8 ms in die Ruhelage zurück („returns to its equilibrium position in about 8 ms“; sonst ≈ 17 bzw. 6 ms) | **Rohrblatt**, Spielmaschine, gemessen | `[wörtlich]` aus der Textebene (zweispaltig), Seite nicht als Bild geprüft |

**Nicht gelesen / nicht gefunden:** Adachi & Sato 1995 / 1996 (lokaler Scan ohne Textebene; ATR TR-H-0081 geladen, auch
ohne Textebene) — die Frage nach ihrem Anstoß bleibt offen; Harrison-Harsley 2018 (Suche „initial condition“, „attack“,
„tongu“, „rise time“, „ramp“: kein Treffer zum Tonbeginn); Petiot u. a. 2023 (keine Treffer); Fréour u. a. 2020 und
Willemsen u. a. 2021 nicht durchsucht.

---

## 4. Weitere Instrumente der Klasse (Lücke 4)

| Quelle | Stelle | Wert | Instrument | Marke |
|---|---|---|---|---|
| Luce & Clark 1967 | S. 1239, III.C | „The duration of the transient of the fundamental is about 50 msec, independent of the note frequency and dynamic marking.“ | Tuba | `[wörtlich]` (Textebene) |
| dieselben | S. 1239, III.D | Horn: Blips „lasting for 15–30 msec“; keine Einschwingdauer des Grundtons genannt | Horn | `[wörtlich]` (Textebene) |
| S. Bromage: „Visualisation of the Lip Motion of Brass Instrument Players, and Investigations of an Artificial Mouth as a Tool for Comparative Studies of Instruments“, Diss. Edinburgh 2007 | S. 94–101 | mit Zunge („as clean an attack as possible using the tongue“), forte: Frequenz steht nach ≈ 40 ms (1,8 m) gegen ≈ 80 ms (3,6 m); Amplitude im Mundstück die ersten ≈ 20 ms fast konstant, dann Anstieg nach der Laufzeit (22 ms bzw. 11 ms) | Doppelhorn Paxman 40, F2, F3, F4, C5 | `[wörtlich]` |
| Stevenson 2009 | S. 174, Abb. 6.7 | ohne Zunge: Schwingung ab ≈ 65 ms, volle Amplitude ≈ 100 ms → ≈ 35 ms ≈ 6 Perioden | Horn F3 | `[Ablesung]` |
| Logie u. a., NAG/DAGA 2009 (aus Bericht 42) | S. 891 | Bindung 80–100 ms | Horn | `[wörtlich]` nach Bericht 42 |

Flügelhorn: nichts gefunden (nicht eigens gesucht).

---

## 5. Gelesene Dateien

| Autor(en), Jahr, Titel (erste Seite) | URL / Ort | Datei |
|---|---|---|
| Luce, Clark Jr. 1967, „Physical Correlates of Brass-Instrument Tones“ (JASA 42, 1232) | http://www.ibew.org.uk/dvarch/DV04046.pdf | `abrufe/Luce_Clark_1967_JASA42_BrassTones_ibew_DV04046.pdf` |
| Logie, Bilbao, Chick, Campbell 2010, „The Influence of Transients on the Perceived Playability of Brass Instruments“ (ISMA 2010) | http://www.ibew.org.uk/dvarch/DV01598.pdf | `abrufe/Logie_etal_2010_ISMA_TransientsPlayability_ibew_DV01598.pdf` (nur Einleitung: zitiert Luce & Clark, 50 ms) |
| Evangelista, Acquilino 2025, „A wavelet-based method for the estimation of clarity of attack parameters …“ (DAFx25) | https://dafx.de/paper-archive/2025/DAFx25_paper_25.pdf | `abrufe/DAFx25_paper_25_AttackClarity.pdf` |
| Berjamin, Lombard, Vergez, Cottanceau, „Time-domain numerical modeling of brass instruments …“ (Preprint) | https://arxiv.org/pdf/1511.04247 | `abrufe/Berjamin_etal_2017_TimeDomainBrass_arXiv1511.04247.pdf` |
| Li u. a., Klarinetten-Spielmaschine (UNSW-Nachdruck) | https://www.phys.unsw.edu.au/jw/reprints/LiArticulationRobot.pdf | `abrufe/Li_etal_ArticulationRobot_UNSW.pdf` |
| Wolfe u. a., „Science of articulation“ (UNSW, Kurzfassung, Rohrblatt) | https://newt.phys.unsw.edu.au/jw/reprints/Articulation.pdf | `abrufe/Wolfe_etal_ScienceOfArticulation_UNSW.pdf` (ohne Blech-Treffer) |
| Dannenberg u. a. 1998, „A study of trumpet envelopes“ | https://www.cs.cmu.edu/afs/cs.cmu.edu/Web/People/rbd/papers/tptenv98/tptenv98.htm | `abrufe/Dannenberg_etal_1998_TrumpetEnvelopes.html` (keine Zeiten; nur: „rapid attack, explained by the release of stopped air by the tongue“) |
| ISMA 2017 paper 64 (EMG, Tsukuba), FA 2025 000336 (Mundstückkräfte Posaune) | siehe `abrufe/INDEX.md` | ohne Beitrag zur Frage |
| Hruška, Švejda, Guštar 2015; Li, Almeida, Smith, Wolfe 2016 | aus Lauf 42 | `ergebnisse/2026-12-07_42_alphorn_tiefe_naturtoene/abrufe/ViennaTalk2015_submission35_Attack.pdf`, `…/Li_etal_ArticulationEcology_UNSW.pdf` |
| Stevenson 2009, Bromage 2007, Logie 2012, Velut 2016, Fletcher & Tarnopolsky 1999, Newton 2009, Harrison-Harsley 2018, Petiot u. a. 2023 | lokal `…\cmake\quellen\lippe-rohr\` | – |

Nicht ausgewertet abgelegt: `Adachi_ATR_TR-H-0081.pdf` (keine Textebene), `hal-01468377.pdf` (HTML, 12 kB),
`Freour_2013_PhD_McGill.pdf` (HTML-Landeseite). Alle Abrufe mit Zeit und SHA-256 in `abrufe/INDEX.md`.
Hilfsskripte: `lade.py`, `erste_seiten.py`; Textauszüge `stevenson_kap5a.txt`, `stevenson_kap5_schluss.txt`,
`stevenson_kap6.txt`, `bromage_kap.txt`, `velut_63-64.txt`, `velut_65.txt`, `berjamin_18-24.txt`, `luce1967.txt`.

## 6. Ladeliste (nicht geladen)

| Vorschlag | URL / Fundweg | Wozu |
|---|---|---|
| `Amann_etal_2026_ActaAcustica_TromboneLipForces.pdf` | https://acta-acustica.edpsciences.org/articles/aacus/pdf/2026/01/aacus250188.pdf (offen laut Verlag, Rohabruf 403; über Suche „trombone attack … 31 trombonists Acta Acustica 2026“) | Mundruck und Lippenkräfte beim Tonbeginn, 31 Posaunisten — die einzige gefundene Spur zu Druck am Einsatz an vielen Spielern |
| `Freour_2013_PhD_McGill.pdf` | https://escholarship.mcgill.ca/downloads/n009w562d (liefert HTML; PDF-Link auf der Seite suchen) | Mundruck an Posaune und Trompete mit Sonde |
| `Luce_Clark_1965_AttackTransients_JAES.pdf` | https://aes2.org/publications/elibrary-page/?id=1205 (Konto) | Einschwingdauer aller Orchesterinstrumente, Vergleich |
| `Hruska_ISMA2014_TonguingBrass.pdf` | http://www.conforg.fr/isma2014/cdrom/data/articles/000057.pdf (404; Titel „Tonguing on brass instruments – Highspeed Visualization and Benchmarks of fastest Tempi“, ResearchGate 264516426) | Zungenbewegung am Tonbeginn in ms |
| Meyer, „Akustik und musikalische Aufführungspraxis“ | Buch | Tabellen der Einschwingzeiten |

---

## 7. Ergebnis — die zwei Fragen des Auftrags

**Welche Einschwingzeit gilt gemessen für Trompete und Posaune?**

| | tief | mittel | hoch | leise / laut |
|---|---|---|---|---|
| Trompete | ≈ 10 ms (Grundton) | ≈ 10 ms; F4 mf ≲ 10 ms bis halber Schall, F4 p ≈ 35 ms (Lippen) / ≈ 50 ms (Schall) | ≈ 10 ms | Luce & Clark: unabhängig von pp/mf/ff; Hruška: p langsamer als mf (ein Spieler) |
| Posaune | ≈ 7 Perioden: 60 ms (B♭2), ≈ 120 ms (B♭1) `[eigene Rechnung]`; B♭2 ohne Zunge ≈ 60 ms `[Ablesung]` | ≈ 40 ms (F3) | ≈ 20 ms (F4), obere Teiltöne bis 70 ms | unabhängig von der Tonhöhe in Perioden; Stärke nicht getrennt angegeben |
| alle (ohne Horn) | 50 ± 20 ms bis Frequenz und Amplitude stehen (Luce & Clark); ≤ 50 ms bis zum stehenden Regime (Stevenson, Horn und Posaune) | | | |

Belegkraft: Luce & Clark `[wörtlich]`, 2 Bläser je Instrument, ≈ 900 Töne, Definition ohne Prozentschwelle;
Stevenson `[wörtlich]`, 6 Bläser, Stärke nicht genannt; Hruška `[Ablesung]`, 1 Spieler, Pilotmessung. Zum Vergleich
`[eigene Rechnung]`: LumiViz misst „halber Hub“, eine kürzere Zeit als „Ton steht“ — die gemessenen Werte sind also
eher Obergrenzen für die Zeit bis zum halben Hub. Das Modell ohne Stoß (0,4–3,6 s bei 1,25 · S) liegt damit um den
Faktor 10–100 über der Messung; mit dem geratenen Stoß (0,01–0,31 s bei 1,5 · S) liegt es an den hohen Naturtönen im
gemessenen Bereich, an den tiefen (Posaune 1. Lage n = 1–3: 0,12–0,27 s; 7. Lage n = 2–3: 0,21–0,31 s; Trompete n = 3:
0,15 s — Werte aus `proben/2026-12-07_S252_anstoss.txt`, Spalte 1,5 · S mit Überschwinger 3) noch darüber.

**Ist ein Überschwinger des Mundrucks am Tonbeginn gemessen?** **An Blechbläsern nein.** An der Trompete (Hruška 2015,
1 Spieler, F4) ist der Druck hinter der Zunge vor dem Lösen ≈ der Druck im Dauerton (Verhältnis ≈ 1,0, aufgebaut
über ≈ 0,1 s); nach dem Lösen fällt das Mittel kurz leicht ab. Ohne Zunge (Stevenson, Posaune und Horn) steigt der
Mundruck mit ≈ 5–10 Pa/ms bis zur Schwelle, das Mittel bleibt danach konstant. Gemessen ist ein Überschwinger nur an
der **Klarinette** (Li u. a. 2016): normal ≈ 1,1-fach, Akzent ≈ 1,3-fach, Sforzando ≈ 2,3-fach, Abklingen über
≈ 0,3–1 s `[Ablesung]` — kein Fall mit dem 3-Fachen in 20 ms. Belegkraft: `[Ablesung]` an Abbildungen, je ein bzw.
drei Spieler, Pilotcharakter bei Hruška.

`[eigene Einschätzung]`, ohne Empfehlung: Die Messungen legen den schnellen Einsatz bei den **Lippen** fest, nicht beim
Druck — „Lips are opening and fully closing from the very beginning“ (Hruška), „an initial oscillation of the lips
which creates an acoustic pulse“ (Stevenson); Velut 2016 zeigt, dass ein Modell mit Start aus der Ruhelage dieselben
langen Einschwingzeiten hat wie LumiViz. Ob der Anstoß als Druck oder als Anfangsbedingung der Lippe zu fassen ist,
entscheidet die LumiViz-Sitzung.

## 8. Nicht geliefert, und was die LumiViz-Sitzung prüfen muss

- **Nicht geliefert:** Einschwingzeit je Ton **und** Stärke als Tabelle (keine Quelle hat sie; Meyer nicht
  erreichbar); Mundruck beim Zungenstoß an der Posaune (Amann 2026 gesperrt); Anstoß bei Adachi & Sato (kein Text);
  Werte für das Flügelhorn.
- **Nachprüfen:** (1) Die Ablesungen an Hruška Abb. 4/5 und Li Abb. 4 (Bilder unter `seiten/`); besonders, ob
  Hruškas „initial leap … almost 2 kPa“ den Schwingungsausschlag meint. (2) Stevensons Einheit „Pa/s“ gegen Abb. 6.4.
  (3) Luce & Clark S. 1240 (Zusammenfassung) am Seitenbild — nur aus der Textebene gelesen. (4) Dass die
  Definitionen (Luce: Einschwingen des Grundtons; Stevenson: stehendes Regime; Velut: 95 %; LumiViz: halber Hub) vor
  einem Vergleich angeglichen werden. (5) Der Volltext von Luce & Clark stammt von ibew.org.uk (Kopie mit
  ASA-Vermerk „Redistribution subject to ASA license“) — Ablage nach `quellen` erst nach Prüfung der Rechte.
