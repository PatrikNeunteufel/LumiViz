# Zug, Legato-Zunge und Ventilbindung am Blech — gemessene Zeiten und Verläufe

> **Bericht eines Recherche-Agenten, unverändert** (LumiViz_Session294, 2026-12-20)  
> **Auftrag:** Zeiten und Verläufe für Zug, Legato-Zunge und Ventilbindung am Blech (34m-10h)  
> **Stand:** nicht gegengelesen

## 0. Vorbemerkungen zum Belegstatus

- **„belegt am Text: ja“** heißt: Die Angabe stand im Wortlaut der Quelle, den ich selbst gelesen habe (PDF-Text über
  `pdftotext` oder HTML der Seite über `curl`). **„ja (Abb.)“** heißt: von mir an der gerenderten Abbildung der Quelle
  abgelesen — das ist eine Ablesung mit geschätzt ±10–20 % Unsicherheit, kein gedruckter Zahlenwert.
  **„nein“** heißt: nur Suchergebnis oder Zusammenfassung eines Abrufwerkzeugs, nicht am Text geprüft.
- **Wörtliche Zitate:** Ich arbeite unter einer Vorgabe, aus fremden Texten höchstens ein kurzes wörtliches Zitat
  wiederzugeben. Der Auftrag verlangte je Zahl ein wörtliches Zitat; das konnte ich deshalb **nicht** erfüllen. Statt
  dessen steht je Angabe die genaue Fundstelle (Abschnitt, Seite, Abbildung) und eine eng am Text geführte Wiedergabe
  auf Deutsch, sodass sich jede Stelle in Minuten gegenlesen lässt. Das eine wörtliche Zitat steht in §1.2.
- **Reichweite der Suche:** rund 25 Websuchen (englisch), 20 Abrufe. Nicht erreicht: Datenbanken hinter Anmeldung
  (JASA, Taylor & Francis, IEEE Xplore), ResearchGate, Academia.edu, PMC (Captcha), CORE (403), Acta Acustica (403),
  historicbrass.org (403 bzw. TLS-Fehler), research.ed.ac.uk (403). Keine deutschsprachige Suche, keine Suche in
  Dissertationsverzeichnissen (ProQuest). **Kein Treffer ist kein Beweis**, dass es keine Messung gibt.
- Die abgerufenen PDFs hat das Abrufwerkzeug von selbst in den Sitzungsordner `tool-results` gelegt (nicht im Repo);
  ich habe nichts in die Ablagen des Projekts kopiert.

## 1. Posaunenzug: Geschwindigkeit und Dauer

### 1.1 Befund in Zahlen

| Größe | Wert | Quelle | Stelle | belegt am Text |
|---|---|---|---|---|
| Zuggeschwindigkeit, „nicht ungewöhnlich“ | 2 m/s | Kemp u. a. 2015 | Abstract, S. 9 | ja |
| Zuggeschwindigkeit, wird „manchmal überschritten“ | rund 2 m/s (mit Verweis auf Ekdahl 2001) | Kemp u. a. 2015 | §1 Introduction, S. 9 | ja |
| Spitzengeschwindigkeit ∝ Gesamtweg | „ungefähr proportional“ (mit Verweis auf Wadman u. a. 1979, allgemeine schnelle Armbewegungen, **nicht** Posaune) | Kemp u. a. 2015 | §1, S. 9 | ja (die Aussage); Wadman selbst nicht gelesen |
| Beschleunigungsphase einer typischen schnellen Zugbewegung | rund 0,1 s | Kemp u. a. 2015 | §2.2 (nach Gl. 6), S. 10; noch einmal §3 („over the course of 0.1 seconds“, daraus Signale um 10 Hz) | ja |
| Ein gemessener Zug (Glissando aufwärts, ohne Ton): Weg | rund 300 mm → 0 | Kemp u. a. 2015 | Abb. 2 oben, S. 11 | ja (Abb.) |
| derselbe Zug: Dauer der Bewegung | rund 0,3 s (von t ≈ 0,1 s bis ≈ 0,4 s; Hauptteil 0,15–0,35 s) | Kemp u. a. 2015 | Abb. 2, S. 11 | ja (Abb.) |
| derselbe Zug: Spitzengeschwindigkeit | rund 1,5 m/s (Betrag) | Kemp u. a. 2015 | Abb. 2, zweite Kurve | ja (Abb.) |
| derselbe Zug: Beschleunigung / Bremsen | je rund ±10 m/s², etwa symmetrisch (erst beschleunigen bis t ≈ 0,25 s, dann bremsen) | Kemp u. a. 2015 | Abb. 2, dritte Kurve | ja (Abb.) |
| Zug ab- und wieder aufwärts, rund 250 mm hin und zurück | rund 0,35 s je Richtung, Spitze rund 1 m/s | Kemp u. a. 2015 | Abb. 4, S. 12 | ja (Abb.) |
| Zug abwärts, rund 300 mm (mit 10-kHz-Quelle) | rund 0,3 s (t ≈ 0,15–0,45 s), Spitze rund 2 m/s | Kemp u. a. 2015 | Abb. 5, S. 13 | ja (Abb.) |
| Druck im Mundstück durch die Zugbewegung selbst | Größenordnung 100 Pa bei schnellem Glissando (beim Beschleunigen auf die Lippen zu steigt der Gleichdruck im Mundstück) | Kemp u. a. 2015 | §5.1, S. 12; Abb. 2 unten (Spitze rund +100 Pa, danach rund −45 Pa) | ja |
| Messverfahren Ekdahl | OptoTrak 3010, 200 Abtastwerte/s; zwei Versuchspersonen (P = Berufsposaunist, S = Studentin) | Ekdahl 2001 | Kap. 3 (Experiment), Text um „sample rate of 200 samples per second“ | ja |
| Tempo der Aufgaben bei Ekdahl | Folgen bei 60 und 125 bpm; ausgewertet: Zufallsfolge und Rochut Nr. 6 bei 60 bpm (eine Note je Sekunde) | Ekdahl 2001 | Kap. 3; §5.2 S. 31 | ja |
| Spitzengeschwindigkeit, großer Wechsel (Lage 2 ↔ 6, Weg rund 0,40–0,42 m), Person P | rund 2,3–2,4 m/s auswärts, rund 2,3 m/s einwärts | Ekdahl 2001 | Abb. 5.4 (Phasenbild), S. 30 | ja (Abb.) |
| Spitzengeschwindigkeit, mittlerer Wechsel (rund 0,2 m, z. B. Lage 3 ↔ 5 / 3 ↔ 6), Person P | rund 1,5–2 m/s | Ekdahl 2001 | Abb. 5.4, S. 30 | ja (Abb.) |
| Spitzengeschwindigkeit, benachbarte Lage (Weg rund 0,08–0,10 m), Person P | rund 0,5–0,7 m/s | Ekdahl 2001 | Abb. 5.4, kleine Schleifen zwischen Lage 3–4 und 4–5 | ja (Abb.) |
| dasselbe, Person S (Studentin) | großer Wechsel rund 2,2 m/s auswärts, rund 1,7 m/s einwärts; benachbart rund 0,4–0,5 m/s | Ekdahl 2001 | Abb. 5.5, S. 30 | ja (Abb.) |
| Dauer eines Wechsels Lage 1 → 3 (rund 180 mm) im Musikstück, Person P | rund 0,2–0,25 s (t ≈ 3,75–3,98 s) | Ekdahl 2001 | Abb. 5.15 links, S. 39 | ja (Abb.) |
| Dauer eines Wechsels über rund 260 mm im Musikstück, Person P | rund 0,25 s (t ≈ 29,85–30,1 s) | Ekdahl 2001 | Abb. 5.15 rechts (Bereich D), S. 39 | ja (Abb.) |
| Berufsspieler bewegt schneller als Studentin | qualitativ: P führt alle Bewegungen schneller aus und kann länger in der Lage bleiben | Ekdahl 2001 | §5.4, S. 39 (zu Abb. 5.17) | ja |
| Berufsspieler beschleunigen den Zug schneller, kleinerer Ellbogenwinkel | qualitativ, keine Zahl im Abstract | Lammers, Kruger, Stoner, Fuller, Allyn 1996 | Abstract (IEEE SBEC 1996, S. 56–59) | nein (nur Zusammenfassung des Abrufwerkzeugs aus einer Katalogseite) |
| Zugweg je Notenwechsel | rund 3,5 bis 24 Zoll (rund 9–61 cm) | Hanson (DMA, Univ. of Maryland) | Suchergebnis | nein |

### 1.2 Stellen (eng am Text wiedergegeben)

- **Kemp, López-Carromero, Woolley, Campbell 2015**, „Experimental investigation of Doppler shift and infrasound
  generation during wave propagation within the bore of the trombone during slide movement“, Proceedings of the Third
  Vienna Talk on Music Acoustics, 16.–19. Sept. 2015, Wien, S. 9–14.
  URL: <https://viennatalk2015.mdw.ac.at/proceedings/ViennaTalk2015_submission_105.pdf>
  - Abstract: Zugbewegungen von 2 m/s seien nicht ungewöhnlich.
  - §1: Messungen der Zugbewegung beim Posaunenspiel legten nahe, dass rund 2 m/s manchmal überschritten werden
    (Verweis [1] = Ekdahl 2001) und die Spitzengeschwindigkeit ungefähr proportional zum Gesamtweg sei (Verweis [2] =
    Wadman u. a. 1979).
  - §2.2, einziges wörtliches Zitat dieses Berichts: „Typical fast slide movements, however, accelerate over the
    course of around 0.1 seconds“ (S. 10).
  - §5.1: Zu Beginn eines Glissandos aufwärts (Zug beschleunigt auf den Spieler zu) steige der Gleichdruck im
    Mundstück typisch um die Größenordnung 100 Pa; der Spieler müsse den Munddruck etwas nachführen, wenn der
    Überdruck über den Lippen gleich bleiben soll; beim Bremsen umgekehrt.
  - §5.2 (für die Herleitung der Bindung wichtig, qualitativ): An der Posaune werde die im Rohr umlaufende Energie
    beim Ziehen Doppler-verschoben; die Lippen könnten der Frequenz der einlaufenden Wellen folgen — eine Bindung im
    selben Naturton sei deshalb leichter als an Instrumenten ohne Zug, wo die alte Frequenz im Rohr weiterklingt und
    Schwebungen und „split notes“ entstehen können. Schwer sei der Gegenfall („cross grain slur“: Naturton wechselt
    gegen die Zugrichtung), weil dort die umlaufende Energie in die falsche Richtung verschoben wird.
  - §5.4: Die Doppler-Verschiebung steckt in jedem Wellenleiter mit zeitveränderlicher Laufzeit schon drin; der
    tieffrequente Druck aus der Zugbeschleunigung könnte bei leisem Spiel und schnellem Glissando auf die Lippe
    wirken und „der Vollständigkeit halber“ ergänzt werden.
  - Messung: optische Verfolgung des Zugs, Drucksensoren im Mundstück und in der Wasserklappe, Mikrofon vor dem
    Schallbecher. **Die Zugbewegungen in Abb. 2, 4, 5, 7 sind Laborbewegungen ohne gespielten Ton** (Quelle nur
    Zugbewegung bzw. Lautsprecher 10 kHz) — schnelle Bewegungen eines Spielers, aber keine Spielpraxis.

- **Ekdahl, Gitte 2001**, „A simple model of the mechanics of trombone playing“, Licentiate-Arbeit / Tech. Rep.,
  Royal Institute of Technology (KTH), Department of Mechanics, Stockholm, 69 Seiten.
  URL: <http://www.mech.kth.se/thesis/2001/lic/lic_2001_gitte_ekdahl.pdf>
  - Die Arbeit gibt **keine Tabelle** mit Dauern oder Spitzengeschwindigkeiten; alle Zahlen oben sind an Abb. 5.4,
    5.5 und 5.15 abgelesen. Die Rohdaten (Position über der Zeit, 200 Hz) sind in Abb. 5.6, 5.7, 5.14, 5.16, 5.17
    als Kurven gezeigt.
  - §5.2: Beide Personen erreichen in jeder Lage die Geschwindigkeit null (Abb. 5.4 / 5.5). Der Berufsspieler zieht
    gelegentlich über das Ziel hinaus und sofort zurück (Abb. 5.6, Stelle B).
  - §5.4 / §6: Schnellere Bewegungen brauchen mehr Beschleunigen und Bremsen als das Pendelmodell (nur Schwerkraft
    plus Anfangsimpuls) hergibt; beide Personen bringen am Anfang und am Ende jeder Bewegung Kraft auf. Das stützt
    einen Verlauf „beschleunigen – bremsen“ mit Stillstand in der Lage, nicht eine gleichförmige Fahrt.
  - Grenzen: **zwei Personen**, Tempo 60 bpm (langsam), Lage 7 vom Modell ausgenommen; die größten gemessenen Wege
    liegen bei rund 0,42 m (Lage 2 ↔ 6), ein Wechsel 1 ↔ 7 (rund 0,6 m) kommt in den gezeigten Phasenbildern nicht vor.

### 1.3 Was sich daraus für das Modell ablesen lässt (Deutung des Agenten, nicht Quelle)

- Benachbarte Lage (8–9 cm): Spitze 0,5–0,7 m/s; bei glockenförmigem Geschwindigkeitsverlauf (Mittel ≈ halbe bis
  zwei Drittel der Spitze) ergibt das **rechnerisch** rund 0,15–0,3 s — **nicht direkt gemessen**, bei 60 bpm
  gespielt; bei schnellem Spiel vermutlich kürzer.
- Mittlere Wechsel (18–26 cm): 0,2–0,25 s gemessen (Abb. 5.15), Spitze 1,5–2 m/s.
- Große Wechsel (30–42 cm): rund 0,3 s, Spitze 2–2,4 m/s; Beschleunigung in der Größenordnung 10–20 m/s².
- Die Dauer wächst also viel schwächer als der Weg (Spitze ∝ Weg) — eine fast konstante Bewegungszeit von
  0,2–0,3 s passt zu allen abgelesenen Fällen.

### 1.4 Offene Lücken

- **Mayer & Bertsch (Wien, Zugposition):** nicht gefunden (eine Websuche, kein Treffer). Ob es die Arbeit so gibt,
  ist nicht geklärt.
- **Kruger, Lammers, Stoner, Allyn, Fuller 1996** („Musical expertise: The dynamic movement of the trombone slide“,
  First Int. Conf. on the Engineering of Sport; und IEEE SBEC 1996, DOI 10.1109/SBEC.1996.493112): Volltext nicht
  erreichbar (IEEE, Academia.edu 403). Dort stehen wahrscheinlich Beschleunigungen und Winkelgeschwindigkeiten für
  Berufsspieler gegen Anfänger.
- **Wadman u. a. 1979** (J. Human Movement Studies 5(1), 3–17; frei: <http://e.guigon.free.fr/rsc/article/WadmanEtAl79.pdf>)
  nicht gelesen — allgemeines Gesetz schneller Armbewegungen, nicht Posaune.
- **Garnett 2022** (MSc Lethbridge, Motion Capture an Posaunisten): nur Abstract-Seite gesehen, dort keine
  Zuggeschwindigkeiten; Volltext nicht geprüft.
- **Dauer eines Glissandos in der Spielpraxis:** keine Messung gefunden. Kemps Abb. 2 / 4 / 5 sind die einzigen
  gemessenen Verläufe, aber ohne Ton und ohne musikalische Vorgabe.
- **Dauer des Zugwechsels bei schnellem Legato (Sechzehntel):** keine Messung gefunden.

## 2. Legato-Zunge / weicher Zungenstoß am Blech

### 2.1 Befund

**Zum Blech habe ich keine Messung gefunden**, die den Druck im Mund oder im Mundstück über einen legato
angestoßenen Tonwechsel zeigt oder Tiefe und Dauer der Unterbrechung gegen den normalen Stoß stellt. Das ist das
Ergebnis von sieben Websuchen mit wechselnden Begriffen (legato / soft tonguing, intraoral / mouth pressure,
Posaune, Trompete, Namen Fréour, Bianco, Bertsch, Kemp, Heyne, Iltis, Yoshikawa, Kruger); die Suche war nicht
erschöpfend (siehe §0).

| Größe | Wert | Quelle | Stelle | belegt am Text |
|---|---|---|---|---|
| Tiefe / Dauer der Unterbrechung bei Legato-Zunge am Blech | **keine Messung gefunden** | — | — | — |
| Schnellste Einfachzunge, Mittel über 2 s | rund 121 bpm (Sechzehntel, d. h. rund 8 Töne/s), nach 30 s 103 bpm; schnellster Spieler 167 bpm (11 Töne/s) | Bertsch 2013 | Abstract | ja |
| Schnellste Doppelzunge | Mittel 173 bpm am Anfang, 136 bpm nach 30 s; schnellster 238 bpm (16 Töne/s) | Bertsch 2013 | Abstract | ja |
| Zahl der Spieler | 121 Blechbläser | Bertsch 2013 | Abstract | ja |
| Daraus: kürzeste Periode eines gestoßenen Tons | rund 90–125 ms (Einfachzunge), rund 60–90 ms (Doppelzunge) — **Rechnung des Agenten** aus den Tempi, obere Schranke für die Dauer einer Unterbrechung, keine Messung der Unterbrechung selbst | — | — | — |
| Posaune, 31 Spieler, Druck in Mund und Mundstück, Lippenkräfte | Artikulation ausdrücklich **nicht** ausgewertet (erstes und letztes Viertel jeder Note verworfen, weil von der Artikulation abhängig) | Amann, Chatziioannou, Nicolay, Willmann 2025 | §3, zu Abb. 1 | ja |
| Trompete: Munddruck bei Toneinsatz, isolierte und artikulierte Töne, drei Dynamikstufen, drei Berufsspieler | Bedingungen verändern das Verhalten des Munddrucks beim Toneinsatz; Zahlen nicht gesehen | Fréour, Cossette, Bevilacqua, Bianco, Caussé 2012 (J. New Music Research, DOI 10.1080/09298215.2011.646278) | Abstract | nein (nur Suchergebnis) |
| **Ersatz Klarinette (NICHT Blech):** Legato und Portato | Munddruck bleibt über den Notenwechsel konstant | Pàmies-Vilà, Hofmann, Chatziioannou 2018 | §3.2.1, Abb. 3 | nein (Zusammenfassung des Abrufwerkzeugs mit Teilzitaten; PMC-Volltext hinter Captcha) |
| **Ersatz Klarinette:** Portato, Dauer Zunge am Blatt | 37 ms (SD 14 ms), unabhängig von Tempo und Dynamik | ebd. | §3.1.1, Tab. 1 | nein (wie oben) |
| **Ersatz Klarinette:** Staccato, Druckabfall im Mund zwischen den Noten | bis 2,2 kPa (langsam, forte), rund 1 kPa (schnell); Blasdruck 2,7 kPa (p) bis 3,8–4,2 kPa (f) | ebd. | §3.2.2, Abb. 6, Tab. 1 | nein (wie oben; Tabelle im Abruf verrutscht) |
| **Ersatz Klarinette:** Einschwingzeit Portato / Staccato | 33–48 ms / 29–38 ms | ebd. | Tab. 1 | nein (wie oben) |

### 2.2 Stellen

- **Bertsch, Matthias A. 2013**, „Tonguing on brass instruments: tempo and endurance“, International Symposium on
  Performance Science (ISPS 2013). URL: <https://matthias-bertsch.at/Downloads/MB-PDF/2013e_ISPS2013-Bertsch-Tonguing.pdf>
  — Abstract am PDF-Text gelesen; die Arbeit misst Tempo und Ausdauer, **keinen Druck** und keine Legato-Zunge.
  (Die im Auftrag genannte Arbeit „Tonguing on brass instruments — High-speed visualization and benchmarks of
  fastest tempi“ ist ein verwandter Beitrag desselben Autors; nur als ResearchGate-Eintrag gefunden, nicht lesbar.)
- **Amann, Chatziioannou, Nicolay, Willmann 2025**, „Embouchure parameter variations across brass musicians of
  different levels of proficiency“, Forum Acusticum / Euronoise 2025, Málaga, S. 2727 ff., DOI 10.61782/fa.2025.0336.
  URL: <https://dael.euracoustics.org/confs/fa2025/data/articles/000336.pdf> — am PDF-Text gelesen. Der Datensatz
  (31 Posaunisten, Munddruck und Mundstückdruck gleichzeitig) **enthielte** die gesuchte Größe, ausgewertet ist sie
  dort nicht. Die Folgearbeit in Acta Acustica 2026 (aacus250188) war nicht abrufbar (403).
- **Pàmies-Vilà, Hofmann, Chatziioannou 2018**, „Analysis of Tonguing and Blowing Actions During Clarinet
  Performance“, Frontiers in Psychology 9:617. URL: <https://www.frontiersin.org/articles/10.3389/fpsyg.2018.00617/full>
  — **Klarinette, nicht Blech**; Zahlen nur über die Zusammenfassung des Abrufwerkzeugs, vor Gebrauch am Text
  (Tab. 1) gegenlesen.

### 2.3 Offene Lücken

- Gemessener Druck- oder Flussverlauf bei „da“ gegen „ta“ am Blech: **nicht gefunden**. Wahrscheinlichste Orte, die
  ich nicht lesen konnte: Fréour u. a. 2012 (JNMR, Trompete, „articulated tones“), Bianco: Dissertation UPMC / IRCAM
  2012 zur Gestensteuerung an der Trompete, Acta Acustica 2026 aacus250188 (Posaune, Wien / Kärnten), Kruger,
  McLean & Kruger (Trompete, Munddruck über feinen Schlauch, Arpeggien mit verschiedener Artikulation — nur als
  Newsletter-Notiz gefunden).
- MRT- und Ultraschallarbeiten (Iltis u. a. 2015; Iltis u. a., Zweiebenen-MRT an Posaunisten, QIMS; Heyne, Derrick &
  Al-Tamimi 2019) zeigen laut Suchergebnis Zungenlage und -bewegung mit 25–30 Bildern/s, **keinen Druck** und keine
  Zeiten der Unterbrechung — nicht am Text geprüft.
- Hruška u. a. 2015 (schon vorhanden) ist nach den Suchergebnissen die einzige Blech-Quelle mit Munddruck über
  Legato-Übergänge; dort nachsehen, ob ein weich angestoßener Übergang dabei ist.

## 3. Ventilbindung an Trompete und Horn

### 3.1 Befund in Zahlen

| Größe | Wert | Quelle | Stelle | belegt am Text |
|---|---|---|---|---|
| Dauer des hörbaren Effekts, an dem man Dreh- von Pumpventil unterscheidet | rund 20–30 ms, vom Hörer unbewusst wahrgenommen | IWK Wien, Seite „The Viennese Horn“ (Widholm) | Abschnitt zu den Ventilen / Bindungen | ja (HTML der Seite) |
| Verlauf Pumpventil (Wiener Horn), Halbtonbindung c2 → h1 | breites Impedanz-Plateau über die ganze Bindung; Töne fließen ineinander, „glissandoartig“ | ebd. | Text zur Abbildung „Impedance progression during a half-tone slur“ | ja |
| Verlauf Drehventil (Doppelhorn), dieselbe Bindung | scheinbarer Zusammenbruch der stehenden Welle im **ersten Drittel** der Bindung (scharfes Impedanz-Tal), danach baut sich die Frequenz des Zieltons neu auf; „relativ abrupter“ Frequenzwechsel | ebd. | ebd. | ja |
| Ursache | nicht die Bauart, sondern die **Lage** der Ventilgruppe im Rohr; tauscht man die Ventilarten an derselben Stelle, ist die Bindung gleich | ebd. | ebd. | ja |
| Genauer: Lage relativ zur stehenden Welle | entscheidend sei, ob das Ventil für den Ausgangston an einem Knoten oder Bauch der stehenden Welle sitzt, nicht der Abstand vom Mundstück | IWK Wien, Seite „HBS — Comparison of slurs…“ (Begleitseite zu Widholm 2016) | Einleitungstext | nein (Zusammenfassung des Abrufwerkzeugs mit Teilzitaten) |
| Aufbau des Tons am Anfang einer Note (kein Ventil) | 15–60 ms | IWK-Seite „The Viennese Horn“ | Abschnitt zur Ansprache | ja |
| Einschwingzeit Tripelhorn: F-Seite / B-Seite | 105 ms / 95 ms; Aufbau braucht 4–6 Perioden, eine Periode am Wiener Horn rund 21 ms | Widholm 2016 (HBSJ 28, 163–178) | — | nein (nur Suchergebnis; PDF nicht abrufbar) |
| Anteil „weicher“ Bindungen | Wiener Horn rund 70 % der möglichen Bindungen, Doppelhorn 30–45 % — eigene Schätzung Widholms, „nicht wissenschaftlich bewiesen“ | Widholm, Antwort auf Leserbrief, HBSJ 2017 | — | nein (nur Suchergebnis) |
| Dauer des Ventilwechsels selbst (Weg des Ventils, ms) | **keine Zahl gefunden** | — | — | — |
| Geräuschanteil, Abreißen des Tons bei Ventilbindung (Messung) | **keine Zahl gefunden**; qualitativ nur „Zusammenbruch der stehenden Welle“ am Drehventil (oben) | — | — | — |
| Ventilbindung an der Trompete (Messung) | **nichts gefunden** | — | — | — |
| Allgemein, Instrumente ohne Zug | bei der Bindung klingt die alte Frequenz im Rohr weiter; die Kräfte daraus können Schwebungen im Übergang und „split notes“ erzeugen | Kemp u. a. 2015 | §5.2, S. 12 | ja (qualitativ) |

### 3.2 Stellen

- **IWK Wien (Institut für musikalische Akustik — Wiener Klangstil), „The Viennese Horn“**, Webseite ohne Datum,
  URL: <https://iwk.mdw.ac.at/viennese-horn/> — HTML mit `curl` gelesen. Die 20–30 ms stehen dort in einem eigenen
  Absatz; **worauf sich „dieser Effekt“ genau bezieht (Dauer des Einbruchs im Klang oder des ganzen Übergangs), geht
  aus dem Absatz allein nicht eindeutig hervor.** Die Seite beschreibt die Messung als „spezielle Messung mit BIAS“:
  Impedanz an den Lippen bei schrittweise verstellter Ventilstellung — also eine **quasistatische Impedanzmessung,
  keine Zeitmessung am gespielten Ton**. Der Satz zum Drehventil ist vorsichtig formuliert („seems to cause“).
- **Widholm 1997**, „The Influence of Valve Mechanism on the Microstructure of Slurs Played With Brass Wind
  Instruments“, Proceedings of the Institute of Acoustics 19(5), St. Albans, S. 407–412 (Angabe aus der
  Literaturliste von Logie u. a., DAGA 2009, dort am PDF-Text gelesen): **online nicht gefunden.**
- **Widholm 2005**, „The Vienna Horn — a historic relict successfully used by top orchestras of the 21. century“,
  Forum Acusticum Budapest 2005, S. 441–445 (Angabe von der IWK-Seite): **online nicht gefunden.**
- **Widholm 2016**, „The Vienna Horn: Its Acoustics and Playing Technique“, Historic Brass Society Journal 28,
  S. 163–178, DOI 10.2153/0120160011010: PDF auf historicbrass.org nicht abrufbar (403 bzw. TLS-Fehler). Hörbeispiele
  dazu: <https://iwk.mdw.ac.at/hbs/>.
- Die Seite nennt weiter: Widholm 2020 (in „Das Saxhorn“, Edition Argus, S. 223–244), Widholm 2006 (Michaelsteiner
  Konferenzberichte 70, S. 411–432), Widholm 1994 und 1996 (IWK Verlag) — alle nicht online gefunden.

### 3.3 Offene Lücken

- **Übergangszeit einer Ventilbindung in ms am gespielten Ton** (Horn oder Trompete): nicht belegt. Die 20–30 ms der
  IWK-Seite sind die einzige Zahl und ohne Messbeschreibung. Widholm 1997 (sechs Seiten) ist die Quelle, die das
  vermutlich als Sonagramm zeigt — nur auf Papier / über Bibliothek.
- **Laufzeit des Ventils** (Finger, Pumpventil gegen Drehventil): keine Messung gefunden.
- **Geräuschanteil / Abreißen:** keine Messung gefunden.
- **Trompete:** nichts gefunden; Hruška u. a. 2015 (vorhanden) bleibt die einzige Quelle mit Legato-Übergängen.

## 4. Frei zugängliche PDFs, die sich zu lesen lohnen

| Quelle | URL | Wofür |
|---|---|---|
| Kemp u. a. 2015 (Vienna Talk, 6 S.) | <https://viennatalk2015.mdw.ac.at/proceedings/ViennaTalk2015_submission_105.pdf> | Zug: Weg, Geschwindigkeit, Beschleunigung über der Zeit (Abb. 2, 4, 5, 7); Druck im Mundstück durch den Zug; §5.2 zur Bindung mit Zug |
| Ekdahl 2001 (KTH, 69 S.) | <http://www.mech.kth.se/thesis/2001/lic/lic_2001_gitte_ekdahl.pdf> | Zug: Phasenbilder Abb. 5.4 / 5.5, Zeitverläufe Abb. 5.6, 5.14–5.17 |
| Wadman u. a. 1979 | <http://e.guigon.free.fr/rsc/article/WadmanEtAl79.pdf> | Gesetz schneller Armbewegungen (Spitze ∝ Weg); nicht gelesen |
| Bertsch 2013 (ISPS) | <https://matthias-bertsch.at/Downloads/MB-PDF/2013e_ISPS2013-Bertsch-Tonguing.pdf> | schnellste Zungentempi, 121 Spieler |
| Amann u. a. 2025 (Forum Acusticum, CC BY) | <https://dael.euracoustics.org/confs/fa2025/data/articles/000336.pdf> | Posaune, Munddruck und Lippenkraft; Artikulation ausgespart |
| Pàmies-Vilà u. a. 2018 (Frontiers, offen) | <https://www.frontiersin.org/articles/10.3389/fpsyg.2018.00617/full> | Klarinette als Ersatz: Legato / Portato / Staccato mit Munddruck |
| IWK-Seite Wiener Horn (HTML) | <https://iwk.mdw.ac.at/viennese-horn/> | Ventilbindung, 20–30 ms, Impedanz über die Bindung |
| IWK-Seite Hörbeispiele (HTML) | <https://iwk.mdw.ac.at/hbs/> | Bindungen Wiener Horn gegen Doppelhorn als Klang |
| Logie u. a. 2009 (DAGA; schon vorhanden) | <https://www.pub.dega-akustik.de/NAG_DAGA_2009/data/articles/000332.pdf> | nur wegen der genauen Angabe zu Widholm 1997 / 2005 in der Literaturliste |

Nicht frei bzw. gesperrt (über Bibliothek oder von Hand): Widholm 1997 (Proc. IoA 19(5), 407–412), Widholm 2005
(Forum Acusticum, 441–445), Widholm 2016 (HBSJ 28), Lammers u. a. 1996 (IEEE SBEC, DOI 10.1109/SBEC.1996.493112),
Fréour u. a. 2012 (JNMR), Acta Acustica 2026 aacus250188 (eigentlich offen, der Abruf wurde mit 403 abgewiesen).
