# Bericht: Belegtes Tempo für Tárregas *Capricho árabe*

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-11_50_tarrega_tempo` (gestellt in LumiViz S262 nach CA2 a), 1 Segment: 2026-12-11 10:38–10:47, claude-opus-5-5, 82 Runden, success, 2.93 USD; Status `fertig`.  
> **Unverändert abgelegt in S263** — nur dieser Kopf ist dazugekommen. Die gelesenen PDFs (Orfeo Tracio 2087, Hummel, Marrington), der Mutopia-Satz, Händler- und Katalogseiten, Seitenbilder und Skripte liegen im Ordner gleichen Namens bei der Werkbank.
>
> **Gegengelesen in S263** (Seitenbilder der Werkbank, Feldinhalte der Abrufe, eigenes Skript):
> - **Orfeo Tracio 2087, S. 1 — stimmt:** Kopf „Al eminente maestro D. Tomás Bretón“, „6ª en ré.“, „Andantino.“, keine Metronomzahl; Wechsel nach C am Ende des dritten Systems ohne Tempowort; Fußzeile „2087.“.
> - **Hummel Tab. II — stimmt:** „Cherubini — *Andantino* — ♩ = 76 — 2/4“; „Nicolo — *Andantino* — ♩. = 52 — 6/8“ (umgerechnet ♩ = 78). **Tab. I — stimmt:** im C „für gemässigte“ Viertel 60 … 110 (langsame: Achtel 50 … 110).
> - **Europadisc — stimmt:** `"Capricho árabe (1)","duration":"PT3M14S"` (Fortea), `"Capricho árabe (2)","duration":"PT5M0S"` (Robledo) als Feldinhalt der Spurliste.
> - **Taktzahl:** die eigene Übertragung `asset/loop/capricho_arabe.py` (gegen A. y T. 357) hat ebenfalls 73 Takte, 12 + 61, und zählt **281 Viertel** (Einleitung 37, ein freier Lauf belegt 4/3 Takt) statt 280 — die Mittelwerte der Zeilen 3–4 ändern sich darum um unter 0,5 %.
> - **Nicht geprüft:** Marringtons Wortlaut (S. 3, 8, 11, 13), die DAHR-Angaben (nur Zusammenfassung), die Plattennummer 2087 bei IMSLP #24145.

> **Auftrag:** `auftraege/2026-12-11_50_tarrega_tempo.md`  
> **Datum:** 2026-12-11  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 13 Websuchen (12 normal, 1 erweitert); rohe Abrufe mit curl/Python: 4 Dokumente gelesen (Marrington 2021, Orfeo-Tracio-Ausgabe, Hummel, Mutopia-Satz), dazu 10 Katalog-, Such- und Händlerseiten (alle unter `abrufe/`, siehe `abrufe/INDEX.md`). **Nicht erreicht** (Werkzeug-Sperre, nicht umgangen): IMSLP-Dateien (Bot-Prüfung), DAHR/UCSB (403/405), Library of Congress (403), Gallica-SRU (403), datos.bne.es (403). Pujols *Tárrega. Ensayo biográfico* (1960) und der Artikel von Fernández Prieto (La Soga 2018) liegen nirgends frei; nicht gelesen.

## Antwort in einem Satz

**Für das Thema ist kein Wert belegt — nicht gefunden.** Keine gelesene Ausgabe aus Tárregas Umfeld druckt eine Metronomzahl (geprüft: Orfeo Tracio, Madrid, Platte 2087, nur „Andantino.“). Die Spanne der Funde reicht von ♩ ≈ 56 bis ♩ ≈ 87 als *Mittelwert über das ganze Stück* aus zwei Spieldauern früher Aufnahmen; diese Zahl ist schwach, weil Kürzungen, Pausen und Fermaten unbekannt sind. Dazu kommen ♩ = 76 und 78 für „Andantino“ aus zwei fremden Werken bei Hummel (Wien, um 1828/38): ein Wort-Beleg aus anderem Ort und anderer Zeit, kein Beleg für Tárrega. Das vorläufige ♩ = 60 liegt innerhalb der Aufnahmen-Spanne, aber unter den beiden Andantino-Beispielen Hummels.

## Tabelle der Funde

Rasterweite: entfällt (keine Rasterwerte, alle Zahlen gedruckt oder aus Dauer und Taktzahl gerechnet).

| # | Quelle (Autor, Titel, Jahr, Seite / Datei) | Art | Abschnitt | Wert ♩/min | Rechnung / Verfahren | Marke |
|---|---|---|---|---|---|---|
| 1 | Tárrega, *Capricho árabe. Serenata para guitarra*, Madrid: Orfeo Tracio, Platte 2087, o. J. (Katalog: „[between 1900 and 1909?]“), S. 1–2; `abrufe/Tarrega_OrfeoTracio_2087_CaprichoArabe.pdf` | gedruckte Angabe | Einleitung (3/4) | — | gedruckt nur „Andantino.“, **keine Metronomzahl**; am Wechsel nach C (Takt 13) keine neue Angabe | [wörtlich] (Seitenbild S. 1, Ausschnitt `seiten/OT_S1_kopf-1.png`) |
| 2 | dieselbe | gedruckte Angabe | Thema (C) | — | keine Zahl; im Lauf „acel.“, „a tempo.“ (S. 2) | [wörtlich] (Seitenbild S. 2) |
| 3 | Daniel Fortea, Aufnahme Regal DK-8569 (um 1932–36), Überspielung Doremi DHR-7996 Vol. 12, Spur 6 „Capricho Árabe (1)“, Dauer 3:14; Dauer aus `abrufe/europadisc_doremi_vol12.html` | Messung (Mittelwert) | ganzes Stück | **≈ 87** | 280 Viertel ÷ 194 s × 60 = 86,6 | Dauer [wörtlich] (Händlerliste); Tempo [eigene Rechnung], **schwach** |
| 4 | Josefina Robledo, Aufnahme (Jahr, Label unbekannt), Doremi DHR-7996 Vol. 12, Spur 19 „Capricho Árabe (2)“, Dauer 5:00; dieselbe Datei | Messung (Mittelwert) | ganzes Stück | **≈ 56** | 280 Viertel ÷ 300 s × 60 = 56,0 | Dauer [wörtlich] (Händlerliste); Tempo [eigene Rechnung], **schwach** |
| 5 | J. N. Hummel, *Ausführliche theoretisch-practische Anweisung zum Piano-Forte-Spiel*, „Zweite Auflage“, Wien: Tobias Haslinger, T.H. 5201; S. 457 (PDF-S. 477), Tab. II „Benennung der Bewegungen“; `abrufe/Hummel_1828_Anweisung.pdf` | gedruckte MM (fremdes Werk) | Wort „Andantino“ | **76** | Zeile „Cherubini — *Andantino* — ♩ = 76 — 2/4“ | [wörtlich] (Seitenbild, Ausschnitt `seiten/Hummel_S477_TabII_Andantino-477.png`) |
| 6 | dieselbe, gleiche Tabelle | gedruckte MM (fremdes Werk) | Wort „Andantino“ | **78** | Zeile „Nicolo — *Andantino* — ♩. = 52 — 6/8“; ♩. = 52 → ♪ = 156 → ♩ = 78 | Angabe [wörtlich] (`seiten/Hummel_S477_TabII_Nicolo-477.png`); Umrechnung [eigene Rechnung] |
| 7 | dieselbe, S. 456 (PDF-S. 476), Tab. I „im C, ₵, 2/4“ | gedruckte Spanne | „gemässigte“ Zeitmaße in C | **60–110** | Klasse „für gemässigte“: Viertelnoten 60 … 110 | [wörtlich] (Seitenbild, Ausschnitt `seiten/Hummel_S476_TabI_C-476.png`) |

**Taktzahl für Zeile 3–4** [eigene Rechnung]: Mutopia-Satz Nr. 1951 (Glen Larsen 2014, Quelle laut Kopf „Valencia: Antich y Tena … From Boije 827“), `abrufe/Mutopia_1951_capricho-arabe.ly`, mit `takte_zaehlen.py` gezählt (Taktstrich-Prüfungen der Oberstimme, Wiederholungsblöcke doppelt): **73 Takte = 12 im 3/4 + 61 im C** → 12 × 3 + 61 × 4 = **280 Viertel**. Die 12 Takte Einleitung stimmen mit dem Auftrag überein (Thema ab Takt 13). Nicht gegen die Erstausgabe Takt für Takt geprüft.

**Warum Zeile 3–4 schwach sind:**
- Es ist ein Mittel über das ganze Stück einschließlich Einleitung (eigenes Tempo, harm. Akkorde), Fermaten (Takte mit `\fermata` im Satz), „rit.“, „molto rit.“ und der Stille vor und nach der Spur. Das Thema selbst läge eher **über** dem Mittel.
- Ob die Aufnahmen vollständig sind, ist unbekannt. Marrington (S. 3 des PDF) [wörtlich]: „Typically a 10-inch 78 rpm disc held about three minutes of music per side, while the 12-inch held slightly more at around four minutes per side“. Forteas 3:14 auf einer Plattenseite passt zu einer gekürzten oder gedrängten Fassung. Marrington, Anm. 22 (S. 13 des PDF) [wörtlich] zu Forteas *Elegía* auf derselben Platte: „The time constraints of the 78 rpm format are evident however in what appears to be a rather quick tempo for the mournful Elegia“.
- Robledos 5:00 passt nicht auf eine 78er-Seite. Jahr, Träger und Herkunft der Aufnahme sind unbekannt; das Doremi-Booklet war nicht zu erreichen.
- Beide Dauern stehen nur in einer Händler-Spurliste (Europadisc), nicht in einer Diskographie.

## Zu 1 — Metronomzahlen in Ausgaben aus Tárregas Umfeld

- **Orfeo Tracio, Madrid, Platte 2087** (Scan der Gaylord Music Library, Washington University, archive.org `b33384228`, Lizenz-Feld „publicdomain/mark/1.0“): Kopf „Al eminente maestro D. Tomás Bretón“, „CAPRICHO ÁRABE / SERENATA PARA GUITARRA / POR / D. FRANCISCO TÁRREGA“, „Propiedad.“, „Precio fijo 2'50 Ptas.“, „6ª en ré.“, „Andantino.“ [wörtlich, Seitenbild S. 1]. Keine Metronomzahl; Takt C ohne Tempowort; S. 2 „acel.“, „a tempo.“ [wörtlich, Seitenbild S. 2]. Der Katalog datiert „[between 1900 and 1909?]“ [wörtlich, Metadaten]. Orfeo Tracio ist eher eine Firma der 1920er/30er Jahre; das spricht gegen die Katalogdatierung [eigene Einschätzung, nicht geprüft].
- **Auffällig** [eigene Einschätzung]: IMSLP führt #24145 als „Reprinted Vienna: Haslinger, n.d. Plate 2087.“ [wörtlich, `abrufe/imslp_capricho_arabe.html`]. Dieselbe Plattennummer 2087 trägt die Orfeo-Tracio-Ausgabe [wörtlich, Fußzeile „2087.“ S. 1–2]. Möglicherweise ist #24145 ein Orfeo-Tracio-Druck, nicht Haslinger. Das sollte die LumiViz-Sitzung prüfen, sobald die Datei vorliegt.
- **Weitere Fassungen auf IMSLP** (nicht gelesen, Bot-Prüfung): #44647 Antich y Tena A.y.T. 357 (die Vorlage), #24145 (s. o.), #266946 „Hamburg: Manuscript, 28 August 1914“, Kopist G. Meier [wörtlich, IMSLP-Seite] → Ladeliste.
- **Fortea, Pujol, Llobet, Robledo, Alier, UME:** in keiner Suche eine Ausgabe des *Capricho árabe* mit Metronomzahl gefunden. In der Gaylord-Sammlung liegen Fortea-Revisionen anderer Tárrega-Stücke (z. B. *Jota*, `b33393321`), zum *Capricho* nur die Orfeo-Tracio-Ausgabe [Feldinhalt, `abrufe/archiveorg_suche_gaylord_capricho.html`]. **Nicht gefunden** — gesucht: Websuche (span./engl.), archive.org-Volltextkatalog, IMSLP-Werkseite; BNE-Katalog gesperrt.
- Eine Websuche nannte eine moderne Verkaufsausgabe (Musicnotes) mit „♩ = 48“ und eine BPM-Seite mit 101 [nur Zusammenfassung]. Beides ist nach dem Auftrag kein Beleg; nicht gelesen, nicht in der Tabelle.

## Zu 2 — Frühe Aufnahmen bis etwa 1940

| Spieler | Jahr | Label / Matrize / Platte | Herkunft | Marke |
|---|---|---|---|---|
| Daniel Fortea (Schüler Tárregas) | „between approximately 1932 and 1936“ | Regal DK-8569 („features Tárrega's ubiquitous Capricho Arabe backed by Fortea's Elegía“) | Marrington 2021, S. 11 des PDF | [wörtlich] |
| Juan Parras del Moral | „sometime in the mid-late 1920s“ | Regal, „violeta“-Etikett; Nummer zum *Capricho* nicht genannt | Marrington 2021, S. 10 | [wörtlich] |
| Víctor Doreste & Ignacio Rodríguez (Duo-Bearbeitung) | 1920er/30er | Regal DK 8004 | Marrington 2021, S. 11 | [wörtlich] |
| Josefina Robledo (Schülerin Tárregas) | unbekannt | unbekannt; Doremi DHR-7996 Spur 19, 5:00 | Europadisc-Spurliste | [wörtlich] (Händlerliste) |
| Ezequiel Cuevas | Mai 1928 | Brunswick, Matrize HV547 | DAHR (gesperrt) | [nur Zusammenfassung] |
| Francisco Salinas | Juni 1929 | Victor, Matrize XVE-53158 | DAHR (gesperrt) | [nur Zusammenfassung] |
| Julio Martínez Oyanguren | Sept. 1931 | Victor, Matrize BAVE-60971, Victor 37085 | DAHR (gesperrt) | [nur Zusammenfassung] |
| Francis L. Díaz | ? | Victor, Matrize BVE-57509 | DAHR (gesperrt) | [nur Zusammenfassung] |
| Vicente Gómez | ? | Decca, Matrize L 13023 („Capricho arabe (Sarabande)“) | DAHR (gesperrt) | [nur Zusammenfassung] |

- **Keine gemeinfreie Audiodatei gefunden.** archive.org (zwei Suchen, `abrufe/archiveorg_suche*.json`) zeigt nur moderne Aufnahmen. LoC (National Jukebox) und Gallica waren gesperrt. Die Doremi-CD ist kommerziell; die Hörproben auf der Händlerseite sind nicht frei lizenziert und wurden nicht verwendet. **Keine Messung am Klang**; die Geschwindigkeit der Überspielung (78 U/min) ist für keine Aufnahme bekannt.
- Einen Odeon-Titel „Capricho árabe“ von 1924 nennt eine Zusammenfassung als Werk von Agustín Barrios, nicht von Tárrega [nur Zusammenfassung] — ausgeschlossen.
- Marrington, S. 8 [wörtlich]: Llobet „did not record original pieces by his teacher Tárrega“ — eine Llobet-Aufnahme des *Capricho* ist danach nicht zu erwarten.

## Zu 3 — Literatur zum Vortrag

**Nicht gefunden.** Pujol 1960 ist urheberrechtlich geschützt und nicht frei im Netz. Websuchen nach Wortlaut (span./engl.) brachten keine Stelle zum Tempo des *Capricho*. Fernández Prieto, „El Capricho árabe de Francisco Tárrega: evocación y realidad“, *La Soga*, 9. 7. 2018, ist nur als Literaturangabe in Wikipedia belegt [nur Zusammenfassung]; der Text war über die Suche nicht zu finden.

## Zu 4 — „Andantino“ als Metronomzahl im 19. Jahrhundert

- Hummel, Tab. II (Zeilen 5–6 oben): die beiden „Andantino“-Beispiele mit Zahl ergeben **♩ = 76** (Cherubini, 2/4) und **♩ = 78** (Nicolo, 6/8, umgerechnet). In derselben Tabelle steht „Andante“ bei Viotti ♪ = 52 (3/8), bei Paer ♩. = 50 und ♪ = 120 (6/8) [wörtlich, Seitenbild]: Die Tabelle zeigt Beispiele aus Werken, keine Definition — das Wort deckt bei Hummel keine feste Spanne.
- Hummel, Tab. I: „gemässigte“ Zeitmaße in C = Viertel 60–110 [wörtlich]. Das ist die Klasse, in die ein Andantino fällt [eigene Einschätzung]; Hummel ordnet die Wörter nicht ausdrücklich zu.
- **Abweichung vom Auftrag:** Mälzels eigene Tabelle und ein spanisches Lehrwerk der Zeit (etwa Eslava) wurden nicht gefunden beziehungsweise nicht gelesen. Hummel ist Wien, Klavier, 1828 (Erstauflage; gelesen wurde die „Zweite Auflage“, Jahr nicht auf dem Titelblatt) — für Valencia um 1890 nur ein schwacher Anhalt.

## Je gelesenem Dokument (Regel 12)

| Angaben wie auf der ersten Seite | URL | Datei |
|---|---|---|
| Marrington, Mark (2021): „The Classical Guitar in the Early Period of Recording: Spain“. In: *Recording the Classical Guitar*. Routledge (Repository-Fassung RaY, York St John) | https://ray.yorksj.ac.uk/id/eprint/6296/1/Chapter%202%20-%20The%20Classical%20Guitar%20in%20the%20Early%20Period%20of%20Recording%20-%20Spain.pdf | `abrufe/Marrington_kap2_spain.pdf` |
| „Capricho árabe / Serenata para guitarra por D. Francisco Tárrega“, Orfeo Tracio, Platte 2087 (ohne Titelblatt; Kopf S. 1) | https://archive.org/download/b33384228/b33384228.pdf | `abrufe/Tarrega_OrfeoTracio_2087_CaprichoArabe.pdf` |
| J. N. Hummel: *Ausführliche theoretisch-practische Anweisung zum Piano-Forte-Spiel …* Zweite Auflage. Wien, bei Tobias Haslinger (T.H. 5201) | https://archive.org/download/ausfhrlichetheor00humm/ausfhrlichetheor00humm.pdf | `abrufe/Hummel_1828_Anweisung.pdf` |
| Mutopia 1951, „Capricho Árabe“, Satz Glen Larsen 2014, CC BY-SA 4.0 (LilyPond-Quelltext) | https://www.mutopiaproject.org/ftp/TarregaF/capricho-arabe/capricho-arabe.ly | `abrufe/Mutopia_1951_capricho-arabe.ly` |

Hilfsskripte: `holen.py` (rohes Lesen mit Ablage), `auszug.py`, `takte_zaehlen.py`, `pruefsummen.py`; Seitenbilder unter `seiten/`.

## Ladeliste (nicht geladen — IMSLP-Bot-Prüfung)

| Vorschlag Dateiname | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Tarrega_Haslinger2087_CaprichoArabe.pdf` | https://imslp.org/wiki/Special:ImagefromIndex/24145 | 0,25 MB, 5 S. | Public Domain (IMSLP) | prüfen, ob Metronomzahl; ob „Haslinger“ oder Orfeo Tracio (Platte 2087) |
| `Meier_1914_CaprichoArabe_MS.pdf` | https://imslp.org/wiki/Special:ImagefromIndex/266946 | 1,14 MB, 3 S. | Public Domain (IMSLP) | Abschrift Hamburg 1914 — Metronomzahl? |
| (Tonträger) Doremi DHR-7996, *Segovia and his Contemporaries* Vol. 12 | Handel | — | kommerziell | Fortea (Regal DK-8569) und Robledo am Klang messen; Booklet für Jahr/Matrize Robledo |

## Was nicht geliefert ist / was die LumiViz-Sitzung prüfen muss

- **Kein belegter Wert für das Thema und keiner für die Einleitung.** Alle Punkte 1–3 ergaben keine gedruckte oder gemessene Zahl aus Tárregas Umfeld.
- Die Messung am Klang (Takte über gemessener Dauer) fehlt, weil keine frei lizenzierte Aufnahme vor 1940 zu erreichen war. Den stärksten Beleg gäbe Forteas Regal DK-8569: ein direkter Schüler, elektrische Aufnahme. Dafür braucht es die Doremi-CD oder eine Archivkopie, und es ist zu prüfen, ob die Aufnahme gekürzt ist.
- DAHR-Einträge (Daten, Laufzeiten) im Browser von Hand öffnen; hier gesperrt, Angaben nur aus Zusammenfassungen.
- Die IMSLP-Dateien #24145 und #266946 auf eine Metronomzahl durchsehen. Die Plattennummer 2087 (Haslinger oder Orfeo Tracio) klären.
- Die Taktzahl 73 (12 + 61) stammt aus dem Mutopia-Satz und ist nicht Takt für Takt gegen A.y.T. 357 geprüft.
