# Bericht: Belegtes Tempo für den Nihâvend Peşrev von Büyük Osmân Bey (Devr-i kebîr)

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-11_51_pesrev_tempo` (gestellt in LumiViz S263 nach PS1 a), 1 Segment: 2026-12-11 17:17–17:25, claude-opus-5-5, 81 Runden, success, 2.87 USD; Status `fertig`.  
> **Unverändert abgelegt in S264** — nur dieser Kopf ist dazugekommen. Die gelesenen Seiten (Lavignac/Yekta 1922, Notenblatt Üsküdar Mûsikî Cemiyeti), Suchergebnisse und Skripte liegen im Ordner gleichen Namens bei der Werkbank.
>
> **Gegengelesen in S264** (Seitenbilder, eigene Rechnung):
> - **Yekta 1922, S. 3049 — stimmt:** „(𝅗𝅥 = 40)“ über „14/2“ am Ausschnitt `Yekta_1922_Lavignac_S3049_MM_Ausschnitt2.jpg`; der Scan der ganzen Seite (`…/page/n578_w1500.jpg`) fehlte im Ordner der Werkbank, wurde nachgeladen, SHA-256 `239b4c50…e51f` gleich dem Index.
> - **Usûl-Zeile — deckt sich:** Yektas 2e forme „d d t d t d t d t t d t d t“ in derselben Folge der Grundschläge wie `USUL` in `asset/loop/nihavend_pesrev.py` (Düm 0, 2, 6, 8 …, Tek 4, 7 … in Vierteln); die CMO-Zeile trägt zusätzliche Zwischenschläge.
> - **Dichte der Melodie — ähnlich:** bei Yekta wie in CMO 11.54 überwiegend Achtel mit einzelnen Sechzehnteln (am Bild, nicht gezählt).
> - **Nicht geprüft:** der Wortlaut zur Messung bei Yekta (S. 3035/3036, nur OCR), die DAHR-Angaben (Columbia E4430, nur Zusammenfassung), der Vermerk des Üsküdar-Blatts.
> - **Entscheid:** PS1-1 a (♩ = 80, Patrik S264).

> **Auftrag:** `auftraege/2026-12-11_51_pesrev_tempo.md`  
> **Datum:** 2026-12-11  
> **Modell:** claude-opus-5-5 (Lauf LVR über `start.ps1`)  
> **Reichweite:** 17 Websuchen (16 standard, 1 extended); 20 Rohabrufe mit `curl` (davon 4 Seitenscans und 2 Bildausschnitte
> des Internet Archive, 1 OCR-Volltext, 3 archive.org-Suchen). **Nicht erreicht:** Corpus Musicae Ottomanicae
> (Bot-Prüfung, auch der Kritische Bericht zu 11.54), ITS 36 bei opendata.uni-halle.de (Bot-Prüfung „Anubis“),
> UCSB Discography of American Historical Recordings (HTTP 403), zwei Abstracts der Uni Münster (HTTP 404),
> Darülelhan-Scans der Universität Istanbul (83 MB, über der Grenze von 40 MB), academia.edu (Anmeldung).
> Suphi Ezgi, Sadettin Arel, Hüseyin Sadettin: kein frei zugänglicher Scan gefunden.

## Antwort in einem Satz

**Am besten belegt ist 𝅗𝅥 = 40, also ♩ = 80 Viertel je Minute (ein Umlauf von 14 Halben = 21,0 s): die gedruckte
Metronomzahl, die Rauf Yekta 1922 für einen Peşrev im Devr-i kebîr in genau der Notierung der CMO-Ausgabe (14/2, Halbe
als Zählzeit) angibt — fest als Beleg für die Gattung und das Usul im Istanbul um 1900–1920, aber nicht für diesen
Peşrev selbst; für das Stück von Osmân Bey wurde keine Metronomzahl und keine Messung gefunden.**

## Tabelle der Funde

Werte in Vierteln je Minute in den Notenwerten der CMO-Transkription (14/2, „1 = 𝅗𝅥“, Umlauf = 14 Halbe = 28 Viertel).

| # | Quelle | Art | Bezug | Wert der Quelle | ♩/min (CMO-Notenwerte) | Rechnung / Verfahren | Marke |
|---|---|---|---|---|---|---|---|
| 1 | Rauf Yekta Bey, „La musique turque“, in: Lavignac/La Laurencie (Hg.), *Encyclopédie de la musique et dictionnaire du Conservatoire*, 1re partie, t. V, Paris: Delagrave [1922], **S. 3049**, Abschn. XXVI „Rythme Dévri-Québir (2e forme)“; Beispiel *Péchrev*, Mode Hidjaz-Achiran, „Musique du Dr Soubhi Zuhdi Bey“ (Fußnote: Titel *Aglayoroum*) — Datei `abrufe/Yekta_1922_Lavignac_S3049_n578.jpg`, Ausschnitt `…_MM_Ausschnitt2.jpg` | gedruckte MM | **anderer Peşrev, gleiches Usul, gleiche Notierung** (Takt 14/2) | „(𝅗𝅥 = 40)“ | **80** | Halbe = 40 → Viertel = 80; Umlauf 14 × 1,5 s = 21,0 s; 2,86 Umläufe/min | [wörtlich] (am Scan gelesen, Notenkopf hohl und Taktzahl 14/2 im vergrößerten Ausschnitt geprüft) |
| 2 | dieselbe, **S. 3048**, Abschn. XXV „Rythme Dévri-Québir“ (1re forme, 14/4); Beispiel *ʿAïin*, Mode Nuhufte, Chéyda Hafiz — `abrufe/Yekta_1922_Lavignac_S3048_n577.jpg` | gedruckte MM | Usul allgemein, **andere Form** (nach Yekta nur im Mevlevî-Âyin) | „(♩ = 66)“ in 14/4 | nicht übertragbar | Umlauf 14 Viertel = 12,7 s; die 14/4-Form ist nicht die Peşrev-Form der CMO-Ausgabe | [wörtlich] |
| 3 | dieselbe, **S. 3043**, Abschn. XIX „Rythme Fahté“ (10/4); Beispiel *Péchrev*, Mode Huzzam, Tatar Gazi-Guiray Khan — `abrufe/Yekta_1922_Lavignac_S3043_n572.jpg` | gedruckte MM | anderer Peşrev, **anderes Usul** | „(♩ = 44)“ in 10/4 | nicht übertragbar | Umlauf 10 Viertel = 13,6 s; Melodie in Sechzehnteln, andere Notierungsstufe | [wörtlich] |
| 4 | Notenblatt „Nihâvend Peşrev“, Tanburi Büyük Osman Bey, Üsküdar Mûsikî Cemiyeti Neşriyâtı (Emin Ongan), Satz Dr. Semra Özgün, 12.11.2000 — `abrufe/Ongan_UskudarMC_NihavendPesrev_OsmanBey.pdf` | Ausgabe ohne MM | **Peşrev selbst** (Fasıl-Fassung) | keine Metronomzahl; Takt 28/4 | — | Seite 1 als Bild geprüft; Textebene ebenfalls ohne Zahl | [wörtlich] |
| 5 | Forumsbeitrag (mikeouds.com) zu Dede Salih Efendis Acemaşiran-Peşrev im Devr-i kebîr, ♩ = 92 | Angabe einer Ausgabe aus zweiter Hand | anderer Peşrev | ♩ = 92 (Notierung unbekannt) | — | Forum, laut Auftrag **kein Beleg**; nur als Hinweis | [nur Zusammenfassung] |

Spanne der Funde mit gleichem Bezug (Peşrev im Devr-i kebîr, 14/2): nur ein Wert, ♩ = 80. Mit dem nicht übertragbaren
Material (Funde 2, 3) gibt es keine sinnvolle gemeinsame Spanne in CMO-Notenwerten.

## Zu den Punkten des Auftrags

### 1. Tempo des Usul Devr-i kebîr in der Literatur

**Rauf Yekta 1922 (Lavignac)** — gelesen im OCR-Volltext (`Lavignac_1922_Encyclopedie_v5_djvu.txt`) und an den Scans
der Seiten 3043, 3048, 3049.

- Yekta unterscheidet zwei Formen des Devr-i kebîr. Die erste (14/4) sei „exclusivement employée dans les « ʿAïin » des
  derviches tourneurs“ (S. 3048) [wörtlich, Scan S. 3048]; die zweite steht im Takt **14/2** mit der Folge
  „d d t d t d t d t t d t d t“ über Halben und Vierteln (S. 3049) [wörtlich, Scan S. 3049; die Silbenfolge am Scan
  abgelesen, nicht gegen die CMO-Usulzeile verglichen].
- Als Beispiel der zweiten Form steht ein Peşrev mit der Angabe „(𝅗𝅥 = 40)“. Einleitender Satz: „Le *Péchrev*, sorte
  d'introduction musicale aux concerts classiques orientaux, dont nous ne donnons ci-après que la première partie, est
  une des œuvres les plus brillantes de mon ami le Dr Soubhi Bey […]“ (S. 3049) [wörtlich, Scan; im OCR-Text Zeilen
  95373–95375]. Soubhi Zuhdi Bey ist Suphi Ezgi (1869–1962) [eigene Einschätzung, Gleichsetzung nicht an einer Quelle
  geprüft].
- Was die Metronomzahlen bei Yekta sind, sagt er selbst an einer anderen Stelle (Rythme Mandra, S. 3035/3036): „J'ai
  voulu, comme pour les autres morceaux, préciser le mouvement de cet air […] j'ai mesuré le temps qui s'écoule pendant
  l'exécution d'une mesure“ [wörtlich, OCR-Text Zeilen 93287–93297; nicht am Scan gegengelesen]. Die Zahlen sind also
  die Angabe des Autors zum Vortrag seiner Zeit („préciser le mouvement“), an einer Stelle ausdrücklich gemessen — nicht
  Verlagszusätze.
- Notierung: Yekta notiert die Peşrev-Form genau wie die CMO-Ausgabe (14/2, Halbe als Zählschlag), die Melodie bewegt
  sich wie dort überwiegend in Achteln und Sechzehnteln [eigene Einschätzung am Scan]. Die Zahl lässt sich deshalb ohne
  Umrechnung der Notenwerte übertragen: **𝅗𝅥 = 40 ⇒ ♩ = 80**, Umlauf 21 s [eigene Rechnung].

**Suphi Ezgi, *Nazarî, Amelî Türk Musikisi* (1933–1953); Sadettin Arel; Hüseyin Sadettin (Arel):** kein frei
zugänglicher Scan gefunden (Suchen auf Türkisch und Englisch; Treffer nur Sekundärliteratur auf dergipark.org.tr ohne
Metronomzahl). Nicht gefunden.

**TDV İslâm Ansiklopedisi, Art. „Devr-i kebîr“:** nach der Suchzusammenfassung 28 Zeitwerte, vor allem in Peşrevs;
keine Tempoangabe gesehen [nur Zusammenfassung; Seite nicht abgerufen].

### 2. Metronomzahlen in anderen Ausgaben

- **CMO1-I/11.54** (Pelen): laut Auftrag ohne MM; Kritischer Bericht wegen Bot-Prüfung nicht lesbar.
- **Üsküdar Mûsikî Cemiyeti** (Ongan/Özgün 2000, Fund 4): ohne MM, Takt 28/4; Vermerk am Fuß: „Peşrev piyasada meydan
  fasıllarında çalındığı gibi notaya alınmıştır. Maksat, icrada birlik temin etmektir. Aslı yukarıda yazıldığı gibi
  değildir.“ [wörtlich nach der Textebene des PDF; die dort verlorenen türkischen Sonderzeichen ı, ş, ğ selbst
  ergänzt, die Seite mit dem Vermerk nicht als Bild angesehen] — die Fassung weicht nach eigener
  Angabe vom Original ab.
- **Darülelhan Külliyatı / *Türk Musikisi Klasikleri* (İstanbul Konservatuvarı, ab 1924):** Scans liegen bei der
  Universität Istanbul (`darulelhan10.pdf` … `darulelhan13.pdf`), Größe 83,5 MB je Heft (für Nr. 12 per `curl -I`
  geprüft) — über der Grenze, nicht geladen; ob es Notenhefte oder die Zeitschrift *Darülelhan Mecmuası* sind, ist
  ungeprüft. Ob dieser Peşrev darin steht: nicht gefunden.
- Weitere CMO-Ausgaben mit Tempoangabe: wegen Bot-Prüfung nicht prüfbar. Laut Suchzusammenfassung sieht der
  Arbeitsablauf des CMO-Wikis eine Tempoangabe im Notensatz vor [nur Zusammenfassung].

### 3. Frühe Aufnahmen bis etwa 1940

- **Columbia E4430, Matrize 58773, „Osman Bey pesrefi“, Instrumentaltrio (unbekannt), November 1917** — nach der
  Suchzusammenfassung der DAHR (UCSB) [nur Zusammenfassung; die Seite antwortet mit HTTP 403]. Makam und ob Büyük Osmân
  Bey gemeint ist, unbekannt.
- **Tanburi Cemil Bey:** Aufnahmen für Orfeon ab etwa 1907/1910 sind in der Literatur belegt (Katalog bei Erhan Özden,
  dergipark) [nur Zusammenfassung]; eine Aufnahme dieses Peşrev oder eines Devr-i-kebîr-Peşrev mit Matrize wurde nicht
  gefunden.
- **archive.org:** drei Suchen (Peşrev-Schreibweisen in Audio; Sammlungen `georgeblood`/`78rpm`; Cemil Bey) ergaben keine
  gemeinfreie Aufnahme vor 1940 mit nachweisbarer Herkunft (`abrufe/archive_suche_*.json`). **Keine Messung möglich.**

### 4. Spannen aus der Fachliteratur

- **Beşiroğlu & Baysal, „How to Transcribe and Analyze Usûl and Tempo of the Ottoman Peşrev, 18th–19th Centuries“**, in:
  Helvacı/Olley/Jäger (Hg.), *Rhythmic Cycles and Structures in the Art Music of the Middle East* (Istanbuler Texte und
  Studien 36), Würzburg: Ergon 2017, ab S. 177 — die einschlägigste Quelle, frei unter CC BY-NC 4.0 bei der ULB Halle,
  aber hinter Bot-Prüfung [nur Zusammenfassung]. → Ladeliste.
- **Olley, „Rhythmic Augmentation and the Transformation of the Ottoman Peşrev, 18th–19th Centuries“** (im selben Band):
  behandelt die Verdopplung der Usul (14/4 → 28/4) und die Verlangsamung im 18./19. Jh. (These von Owen Wright) [nur
  Zusammenfassung].
- In einer Suchzusammenfassung steht, Minas Bžškean (Bzhshkean) gebe für den Peşrev im frühen 19. Jh. „q = 60“ an
  [nur Zusammenfassung; Quelle nicht ermittelt, Notenwert und Notierungsstufe unbekannt — **nicht verwendbar**].

## Einordnung (für die LumiViz-Sitzung)

- ♩ = 80 ist eine **Übertragung**: gleiches Usul, gleiche Notierung, gleiche Gattung, gleiche Zeit und Stadt (Istanbul,
  Peşrev-Praxis um 1900–1920; Osmân Bey † 1885, Yektas Text erschien 1922) [eigene Einschätzung]. Nicht belegt ist, dass
  gerade dieser Peşrev so gespielt wurde.
- Abweichung zum vorläufigen Wert: ♩ = 100 ergibt einen Umlauf von 16,8 s, ♩ = 80 einen von 21,0 s (−20 % Tempo)
  [eigene Rechnung].
- Unsicherheiten, die den Wert verschieben könnten: (a) die Notierungsstufe der Hampartsum-Handschrift (TR-Iüne 214-12)
  gegenüber Yektas Beispiel ist nur über die CMO-Angabe „14, 1 = 𝅗𝅥“ gleichgesetzt, die Dichte der Melodie nicht gezählt;
  (b) ein einzelner Wert, keine Streuung; (c) die These einer Verlangsamung im 19. Jh. (Wright/Olley) — ob ein Stück von
  1850–1880 um 1920 anders gespielt wurde, ist offen.

## Was nicht geliefert ist

- Keine Metronomzahl und keine Messung **dieses** Peşrev.
- Keine Angaben aus Ezgi, Arel, Hüseyin Sadettin, Darülelhan-Heften, Beşiroğlu & Baysal (nicht erreicht).
- Keine gemessene frühe Aufnahme.

## Was die LumiViz-Sitzung selbst prüfen sollte

1. Am Scan S. 3049 (`abrufe/Yekta_1922_Lavignac_S3049_n578.jpg`) die Usulzeile Yektas (2e forme) gegen die Usulzeile der
   CMO-Ausgabe (Düm/Tek-Folge in `asset/loop/nihavend_pesrev.py`) halten: deckt sich die Lage der Schläge, ist die
   Übertragung der Zahl auch rhythmisch gesichert.
2. Die Dichte der Melodie (Anteil Sechzehntel je Halbe) bei Yekta S. 3049 und in CMO 11.54 vergleichen.
3. Aus der Ladeliste Beşiroğlu & Baysal (ITS 36) holen — dort sind Tempoangaben zum Peşrev im 18./19. Jh. zu erwarten.

## Ladeliste (gesperrt oder zu groß)

| Dateiname (Vorschlag) | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Helvaci_Olley_Jaeger_2017_ITS36_Rhythmic_cycles.pdf` | https://opendata.uni-halle.de/bitstream/1981185920/117853/1/ITS_36_Rhythmic_cycles.pdf | unbekannt | CC BY-NC 4.0 (laut Suchzusammenfassung); Bot-Prüfung Anubis | Beşiroğlu & Baysal (Usul und Tempo im Peşrev), Olley (Augmentation) |
| `Pelen_2023_CMO1-I_11.54_Critical_report.pdf` | https://corpus-musicae-ottomanicae.de/servlets/MCRFileNodeServlet/cmo_derivate_00001133/CMO1-I%2011.54_Critical_report.pdf | unbekannt | CC BY-SA 4.0; Bot-Prüfung | Tempo- oder Aufführungshinweise des Herausgebers (liegt laut `nihavend_pesrev.py` schon unter `cmake\quellen\ganze-stuecke\`) |
| `Darulelhan_12.pdf` (und 10, 11, 13) | https://cdn.istanbul.edu.tr/statics/osmanlimuzigi.istanbul.edu.tr/wp-content/uploads/2020/darulelhan12.pdf | 83,5 MB | frei abrufbar, Lizenz nicht geprüft; über 40 MB | prüfen, ob Notenhefte mit MM oder die Zeitschrift |
| `Lavignac_1922_Encyclopedie_I-5.pdf` | https://archive.org/download/encyclopdiedel05lavi/encyclopdiedel05lavi.pdf | 87,6 MB | gemeinfrei; über 40 MB | vollständiger Band (die gelesenen Seiten liegen als Bilder unter `abrufe/`) |
| — | https://adp.library.ucsb.edu/index.php/matrix/refer/2000089288 | — | HTTP 403 | Columbia 58773 „Osman Bey pesrefi“ (1917): Makam, Spieler |

## Gelesene Quellen (für die Ablage)

| Autor, Jahr, Titel (wie auf der Seite) | URL | Datei unter `abrufe/` |
|---|---|---|
| Rauf Yekta Bey, „La musique turque“, in: *Encyclopédie de la musique et dictionnaire du Conservatoire*, Première partie, Histoire de la musique [t. V], Paris: Delagrave [1922]; Seitenkopf „Histoire de la musique — La musique turque“ | https://archive.org/details/encyclopdiedel05lavi | `Lavignac_1922_Encyclopedie_v5_djvu.txt`, `Yekta_1922_Lavignac_S3043_n572.jpg`, `…_S3048_n577.jpg`, `…_S3049_n578.jpg`, `…_S3049_MM_Ausschnitt2.jpg` |
| „Nihâvend Peşrev“, Usûlü: Devrikebir, Tanburi Büyük Osman Bey; Emin Ongan, Üsküdar Mûsikî Cemiyeti Neşriyâtı; Dr. Semra Özgün 12.11.2000 | https://uskudarmusikicemiyeti.com/wp-content/uploads/2024/04/nihavendperevv1_tanburibykosmanbey_rc2d.pdf | `Ongan_UskudarMC_NihavendPesrev_OsmanBey.pdf` |

Hinweise zur Ablage: Das Jahr des Bandes ist im archive.org-Katalog mit 1913 angegeben (Erscheinen der Reihe); der
Band mit Yektas Beitrag wird in der Literatur mit 1922 zitiert (Cambridge-Verweis laut Suchzusammenfassung: Bd. 1,
S. 2945–3064) [nur Zusammenfassung]. Die Datei `Yekta_1922_Lavignac_S3049_leaf579.jpg` zeigt in Wahrheit S. 3050;
die Fehlnamen sind in `abrufe/INDEX.md` vermerkt.
