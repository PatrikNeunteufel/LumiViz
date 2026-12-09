# Bericht: Arabisches Instrumentalstück für Oud mit freier Notenquelle

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-08_45_oud_arabische_noten` (gestellt in LumiViz S255 nach GS7-1 a), 1 Segment: 2026-12-09 17:03–17:22, claude-opus-5-5, 134 Runden, success, 5.77 USD; Status `fertig`.
> **Unverändert abgelegt in S259** — nur dieser Kopf ist dazugekommen. Das PDF Yafil Nr. 23, die Seitenbilder des Kongressbands 1933, Kontaktbögen, Skripte und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank.
>
> **Gegengelesen in S259** (an den Seitenbildern des Berichts):
> - **Yafil Nr. 23, Titelseite (PDF-S. 1) — stimmt:** „Répertoire de musique arabe et maure … recueillie par M. Edmond-Nathan Yafil sous la direction de M. Jules Rouanet … N° 23. Touchiat Remel Maia, Ouverture de la Nouba de Grenade du Mode Remel Maïa“, Verlag Yafil, 16 Rue Bruce, Alger; Druck C. G. Röder, Paris; Vorbehalt „Tous droits d'exécution …“.
> - **Erste Notenseite (PDF-S. 5, gedruckt 5 / 23) — stimmt:** 4/8, „M. M. ♪ = 160“, zweisystemig „Piano“ mit „Rythme d'accompagnement“ und „simile“; Nr. 1 hat 18 Takte (mit Volta 1 und 2) wie gezählt.
> - **Nicht gegengelesen:** die Taktzahlen von Nr. 2–5, die Todesjahre (nur IMSLP), Kongressband 1933 und d'Erlanger Bd. 5 nur über den Bericht.

> **Auftrag:** `auftraege/2026-12-08_45_oud_arabische_noten.md`  
> **Datum:** 2026-12-09  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 6 Websuchen (`WebSearch`, „standard“); rund 45 rohe Abrufe mit `curl`/Python (archive.org-Such- und Metadaten-API, NYU/ACO-Viewer und IIIF-Bilddienst, ACO-Katalog, IMSLP-API, Wikimedia-Commons-API, Zenodo-API, GitHub-API, zwei Fachartikel der Université Antonine); dazu 870 Seitenbilder (500 px) und 130 Seitenbilder (1100 px) des Kairoer Kongressbands über IIIF. `WebFetch` stand nicht zur Verfügung, alles ist roh gelesen und unter `abrufe/` abgelegt (`abrufe/INDEX.md`).  
> **Nicht erreicht:** Gallica (nach Auftrag nicht versucht, gesperrt gemeldet); HathiTrust-Katalogsuche (HTTP 403); die französische Fassung des *Recueil* (1934) nirgends frei gefunden; d'Erlanger Bd. 6 (1959) nirgends online gefunden; Wikimedia Commons nur teilweise (HTTP 429 nach einigen Suchen); MuseScore nicht durchsucht.

## Ergebnis in einem Satz

**Empfohlen wird die *Touchiat Remel Maïa* (Ouvertüre der Nūba im Modus Raml al-Māya) in der Ausgabe *Répertoire de musique arabe et maure*, Nr. 23, gesammelt von Edmond-Nathan Yafil (1874–1928) unter der Leitung von Jules Rouanet (1858–1944), Algier, Yafil (zwischen 1904 und 1923).** Das Stück ist überliefert, alle an der Ausgabe Beteiligten starben vor 1956, und die Noten sind gleichstufig ohne Vierteltöne. Es ist allerdings ein **maghrebinisches** (algerisch-andalusisches) Instrumentalstück im Klaviersatz, kein Stück aus dem Repertoire des Maschrek (Samāʿī, Bashraf, Longa). Für den Maschrek hat dieser Lauf **keine** Ausgabe gefunden, die alle fünf Bedingungen erfüllt (Einzelheiten unten).

## Fundtabelle

| Feld | Touchiat Remel Maïa (Yafil Nr. 23) |
|---|---|
| Stück | *Touchiat Remel Maïa* – „Ouverture de la Nouba de Grenade du Mode Remel Maïa“ `[wörtlich]` (Titelseite, PDF-S. 1) |
| Gattung | Touchia = instrumentale Ouvertüre der Nūba: „La Touchiat est l'ouverture instrumentale qui se joue dès le commencement de la nouba“ `[wörtlich]` (Rouanet, Einführung, PDF-S. 4) |
| Maqām / Modus | Raml al-Māya (*Remel Maïa*). Leiter nach der Ausgabe: „la, si, do, ré, mi, fa♯, sol, la“ (auf *maïa*) bzw. „ré, mi, fa, sol, la, si, do, ré“ (auf *remel*) `[wörtlich]` (PDF-S. 4). Vorzeichnung ein ♯ (fis). |
| Īqāʿ | Takt 4/8, M. M. ♪ = 160; unter Nr. 1 ein notierter „Rythme d'accompagnement“ (zwei Zeilen, dann „simile“) `[wörtlich]` (PDF-S. 5). Einen Namen für den Rhythmus nennt die Ausgabe nicht. |
| Komponist | überliefert (Nūba-Repertoire); Rouanet: „transcrites avec la plus rigoureuse exactitude d'après les versions que nous ont données les meilleurs musiciens Algériens“ `[wörtlich]` (PDF-S. 4) |
| Ausgabe | *Répertoire de musique arabe et maure. Collection de Mélodies, Ouvertures, Noubet, Chansons, Préludes, etc.* „recueillie par M. Edmond-Nathan Yafil sous la direction de M. Jules Rouanet, Ancien Directeur de l'École de Musique du Petit Athénée d'Alger“, „N° 23“, „chez l'Éditeur M. N. E. Yafil, 16, Rue Bruce Alger“, Druck „Imp. C. G. Röder, Paris“ `[wörtlich]` (Titelseite und PDF-S. 4). Erscheinungsjahr: Katalog „[between 1904 and 1923]“ `[wörtlich]` (archive.org-Metadaten `b10638246`); die Rückseite zählt die Première série Nr. 1–22 auf und kündigt die vollständige Nūba Remel Maïa „en souscription“ an `[wörtlich]` (PDF-S. 12). |
| Beteiligte mit Todesjahr | Edmond-Nathan Yafil † Okt. 1928 `[wörtlich]` (IMSLP-Personenseite: „Died Year=1928 \| Died Month=10“); Jules Rouanet † Juni 1944 `[wörtlich]` (IMSLP-Personenseite „Died Year=1944“; das IMSLP-Werkblatt führt ihn als „Editor={{LinkEd\|Jules\|Rouanet\|1858\|1944}}“). Stecher/Notensetzer nicht genannt; der Zeichner des farbigen Titelrahmens signiert unleserlich (betrifft nur den Rahmen, nicht die Noten). |
| Seite und Scan | https://archive.org/details/b10638246 (Gaylord Music Library, Washington University in St. Louis; gescannt nur Bd. 23–28); PDF: https://archive.org/download/b10638246/b10638246_23.pdf → abgelegt als `abrufe/Yafil_Repertoire_23_Touchiat_remel_maia.pdf` (12 Seiten) |
| Rechtevermerk / Lizenz | archive.org: `licenseurl` „http://creativecommons.org/publicdomain/mark/1.0/“ `[wörtlich]` (Metadatenfeld). Auf dem Druck selbst der historische Vorbehalt: „Tous droits d'exécution, reproduction, transcription, arrangements sont réservés pour tous les pays.“ `[wörtlich]` (Titelseite). Folgerung, keine Rechtsauskunft: Werk überliefert, beide genannten Beteiligten vor 1956 gestorben → nach EU-Frist (Leben + 70) frei seit 1999 bzw. 2015 `[eigene Rechnung]`. |
| Zahl der Takte | **165 notierte Takte** in fünf Abschnitten: Nr. 1 = 18, Nr. 2 = 17, Nr. 3 = 17, Nr. 4 = 38, Nr. 5 = 75 `[eigene Rechnung]`, gezählt an Seitenbildern mit 75 dpi, Volta-Takte einzeln mitgezählt, Wiederholungen nicht ausgeschrieben. Nr. 1, 2, 3 und der Anfang von Nr. 5 tragen Wiederholungszeichen. Unsicherheit ±1 Takt je Abschnitt (Auflösung). |
| Töne außerhalb der Gleichstufung | **0.** Die Ausgabe steht in westlicher Notation ohne Zeichen für Viertel- oder Dreivierteltöne `[wörtlich]` (alle Notenseiten PDF-S. 5–11 angesehen). Chromatische Töne außerhalb der Vorzeichnung, alle gleichstufig darstellbar: cis (häufig, in allen Abschnitten), b (Nr. 4, PDF-S. 8 Zeile 3; Nr. 5, PDF-S. 10 Zeile 2), dazu Auflösungszeichen auf c in Nr. 5 `[eigene Rechnung]`, nicht je Note ausgezählt. Rouanet bezeugt einen Streit über fa/fa♯ in diesem Modus (Gegner meinten, „que les chanteurs Arabes doivent se tromper et faire les fa naturel et non les fa♯“) `[wörtlich]` (PDF-S. 4): die Stufe f/fis ist in der Praxis strittig, die Ausgabe schreibt fis. |
| Vollständigkeit | Fünf Abschnitte (Nr. 1–5), Schluss „rall. e senza tempo“ mit Fermate und Schlussstrich `[wörtlich]` (PDF-S. 11). Die Gliederung Khānāt/Taslīm gibt es in dieser Gattung nicht; die Ausgabe bringt das Stück als Ganzes. |
| Klaviersatz | Zweisystemig „Piano“. Rouanet: „Nous n'avons donc recherché ni adaptation de cette musique au sens musical moderne, ni harmonisation, ni orchestration plus ou moins savantes. […] tous les instruments jouant à l'unisson, par le rythme d'accompagnement donné par les divers instruments de percussion.“ `[wörtlich]` (Vorwort, PDF-S. 3). Die linke Hand bringt Bass-Oktaven und Quinten im Rhythmus; zu übertragen ist die **rechte Hand** (die Melodie). |
| Bilder | Titelseite: `seiten/Yafil_Repertoire_23_Touchiat_remel_maia_S0001_80dpi.png` (PDF-S. 1); erste Notenseite: `seiten/Yafil_Repertoire_23_Touchiat_remel_maia_S0005_75dpi.png` (PDF-S. 5, gedruckt S. 5); Vorwort S0003, Einführung S0004, alle Notenseiten S0005–S0011, Verlagsliste S0012 |
| Belegkraft | Titel, Gattung, Modus, Takt, Rechtevermerk: `[wörtlich]` aus dem abgelegten PDF. Todesjahre: `[wörtlich]` aus IMSLP-Feldern (Sekundärquelle; die Websuche nennt dieselben Jahre `[nur Zusammenfassung]`). Taktzahl und Vorzeichen: `[eigene Rechnung]`. |

**Prüfung der fünf Bedingungen**

1. **Werk:** überliefert/anonym. ✔
2. **Ausgabe:** gemeinfrei — Yafil † 1928, Rouanet † 1944, also beide vor 1956; Public Domain Mark am Scan. ✔ (Folgerung, keine Rechtsauskunft.)
3. **Gattung:** Instrumentalstück (Ouvertüre der Nūba) — ✔ nach der Ausgabe. **Einschränkung:** Die Ausgabe sagt nur „tous les instruments jouant à l'unisson“. Dass die Oud in diesem Ensemble mitspielt, sagt sie an den gelesenen Stellen **nicht**; in der algerischen Praxis sind das ʿūd ʿarbī und die kwītra, nicht die sechschörige Oud des Maschrek `[eigene Einschätzung, nicht belegt]`. Auf der Oud C–F–A–D–G–C ist der Umfang der rechten Hand spielbar (etwa e¹ bis cis³ abgelesen; eine Oktave tiefer gelegt passt er in den Umfang ab c) `[eigene Einschätzung]`.
4. **Maqām:** gleichstufig ohne Vierteltöne (0 Viertel- oder Dreivierteltöne in der Notation). ✔
5. **Vollständigkeit:** ganzes Stück, 165 notierte Takte, Takt 4/8. ✔ (Khānāt/Taslīm entfallen, siehe oben.)

**Was offen bleibt:** Ob ein maghrebinisches Stück den Entscheid GS7-1 a („ein arabisches Instrumentalstück“ neben dem osmanischen Peşrev) erfüllt, muss die LumiViz-Sitzung entscheiden; die Bedingung 3 des Auftrags nennt nur Gattungen des Maschrek.

## Antworten je Lücke

### 1. Recueil des Kongresses von Kairo 1932

**Antwort:** In der **arabischen** Fassung des Kongressbands (1933) stehen **keine vollständig notierten Instrumentalstücke**. Notiert sind nur Rhythmen (Īqāʿāt), viele davon mit kurzen **Gesangsbeispielen** (Muwashshaḥāt), sowie Maqām-Leitern. Die französische Fassung (1934) wurde nicht gelesen.

- **Gelesene Ausgabe:** Titelseite „المملكة المصرية – وزارة المعارف العمومية – كتاب مؤتمر الموسيقى العربية المشمول برعاية حضرة صاحب الجلالة الملك فؤاد الأول المنعقد بمدينة القاهرة في سنة ١٣٥٠ه – سنة ١٩٣٢م – المطبعة الأميرية بالقاهرة ١٩٣٣“ `[wörtlich]` (Scan 7: `seiten/kongress1933_s007.jpg`). NYU Arabic Collections Online, Anbieter Columbia University Libraries: https://sites.dlib.nyu.edu/viewer/books/columbia_aco003841/1, Handle https://hdl.handle.net/2333.1/jh9w14bh. Rechtevermerk: „NYU believes the materials displayed on this site are all in the public domain. However, if you believe that you are the copyright owner of any material displayed here, please see our takedown policy“ `[wörtlich]` (`abrufe/nyu_59232.html`). 902 Scans (Doppelseiten), das PDF wäre 74 MB oder 382 MB groß und überschreitet damit die 40 MB; gelesen wurde deshalb über IIIF.
- **Suchweg:** Kontaktbögen der Scans 33–902 (`kontakt/`), dazu Scans 437–567 in 1100 px. Die Scans 1–32 lieferten bei Breite 500 px den Fehler HTTP 400; die Scans 3 und 7 sind mit anderer Größenangabe gelesen. Ergebnis der Bögen: Text und Tabellen bis Scan 371; **Rhythmusteil Scan 373–567**; **Maqām-Leitern Scan 569–631**; Text 633–745; Instrumentenfotos ab 747 `[eigene Einschätzung, aus den Kontaktbögen]`.
- **Melodiebeispiele, im Wortlaut gesehen:** Scan 447 „(B) Rythmes avec exemples mélodiques“, erstes Beispiel „El Arbaa walichroun (Warqa alal ghonssoun) Mowachaha maqam Iraq 48/4“; Scan 449 „El Chanbar (Zalatil Atrahou anna) Mowachaha Maqam bayati“; Scan 471 „Communications sur les Rythmes employés en Syrie et spécialement à Alep … avec des exemples de mélodies composées sur ces rythmes, par : Mr. Aly Darwiche“, daneben „El Samaï El Sarabande (Ya man laïbat) Mowachaha maqam Rast 3/8“; Scan 507 und 541 weitere Muwashshaḥāt; Scan 559 „Rythmes employés en Tunisie, au Maroc et en Algérie“ (nur Rhythmusbilder) `[wörtlich]`. Auf Scan 471 auch die Legende „Lire les notes de gauche à droite“ und Zeichen für „demi-dièze“ und „demi-bémol“ `[wörtlich]`.
- **Wer notiert hat:** für den syrischen Teil „Mr. Aly Darwiche“ (ʿAlī al-Darwīsh) `[wörtlich]` (Scan 471). Sein Todesjahr ist in diesem Lauf **nicht belegt**.
- **Reichweite:** Nur die Scans 447, 449, 471, 507, 541 und 559 sind in lesbarer Auflösung angesehen, die übrigen Notenseiten nur auf Kontaktbögen. Ein Bashraf oder Samāʿī als Instrumentalstück ist dort nicht aufgefallen. Weil nicht jeder Titel gelesen wurde, ist das kein Beweis. Für die französische Fassung des *Recueil* (1934) gab es keinen freien Abruf: archive.org (Suche über Titel) ohne Treffer, HathiTrust-Katalog HTTP 403, Google Books nicht versucht.

### 2. d'Erlanger, *La musique arabe*, Bd. 5 und 6

**Antwort:** Bd. 5 (1949) ist auf archive.org nur als **Upload von Nutzern ohne Lizenzangabe** vorhanden. Er enthält je Modus eine Leiter und ein notiertes **Taqsīm**. Bd. 6 (1959) wurde nirgends gefunden. Die Bände erschienen nach d'Erlangers Tod; ihre Veröffentlichung führte **Mannūbī al-Snūsī (1901–1966)** weiter, der **nach 1956** starb. Ein gemeinfreier Status nach Leben + 70 ist damit nicht belegbar.

- Bd. 5, Titelseite nach der OCR: „BARON RODOLPHE D'ERLANGER / LA MUSIQUE ARABE / TOME CINQUIÈME / Essai de codification des règles usuelles de la musique arabe moderne. — Echelle générale des sons — Système modal — / PARIS / LIBRAIRIE ORIENTALISTE PAUL GEUTHNER / 12, RUE VAVIN, VIe / 1949“ `[Werkzeug: OCR von archive.org]` (`abrufe/archiveorg_la-musique-arabe_Tome5_djvu.txt`). Je Modus „ANALYSE DU MODE“, „MOUVEMENT MÉLODIQUE“ und ein „Taqsim en: …“ (Beispiel: „1 — Tagsim en: YAK-GAH“) `[Werkzeug: OCR]`. In der OCR steht kein Rechtevermerk und kein Name eines Mitarbeiters; die Titelseite wurde nicht als Bild geprüft.
- Uploads: https://archive.org/details/la-musique-arabe (Bd. 1, 2, 3, 5; Uploader-Feld eine Privatadresse, keine `licenseurl`) und https://archive.org/details/la-musique-arabe-erlanger (dieselben Bände, keine `licenseurl`) `[wörtlich]` (Metadaten-API). Bd. 6 ist in keinem der beiden enthalten.
- Mitarbeiter: „C'est donc grâce à Mannūbi Snūsī, deuxième secrétaire du baron Rodolphe d'Erlanger qui a poursuivi la publication des volumes de La musique arabe …“ `[wörtlich, pdftotext]` (Ghrab 2018, gedruckt S. 153, Fn. 6). „Mannūbī al-Snūsī (1901-1966), un ancien élève du Collège Alaoui …“ `[wörtlich, pdftotext]` (Ben Abderrazak 2018, gedruckt S. 130). Im Anhang von Bd. 5 stehen Biografien von „Iskandar Šalfūn, ʿAlī al-Darwīš, Aḥmad al-Wāfī et Ḵmayyis al-Ṭarnān“ `[wörtlich, pdftotext]` (Ben Abderrazak 2018, S. 124). Wer die Notenbeispiele in Bd. 5/6 notiert hat, sagen die gelesenen Stellen **nicht**; die Todesjahre der vier Musiker sind in diesem Lauf **nicht belegt**.
- **§ 70 UrhG:** Gilt eine Notation in Bd. 5/6 als *wissenschaftliche Ausgabe* eines gemeinfreien Werks, liefe der Schutz 25 Jahre nach Erscheinen ab, für Bd. 5 also 1974, für Bd. 6 1984 `[eigene Rechnung; Folgerung, keine Rechtsauskunft]`. Das trägt nur, wenn das notierte Stück selbst gemeinfrei ist. Bei den Taqsīm in Bd. 5 handelt es sich um notierte Improvisationen, deren Urheber nicht festgestellt ist; ohne dessen Namen bleibt die Frage offen. Der Text des § 70 wurde in diesem Lauf nicht gelesen; die 25 Jahre stammen aus dem Auftrag.

### 3. Notendrucke vor etwa 1935

**Antwort:** Tauglich ist **Yafil/Rouanet, *Répertoire de musique arabe et maure*** (siehe Fundtabelle). Al-Khulaʿī (1904) enthält nur Gesangsstücke in Noten. Für Laffage (1906) mit Bashraf-Übertragungen gibt es keinen freien Scan.

- **Muḥammad Kāmil al-Khulaʿī, *Kitāb al-mūsīqī al-sharqī*** (Kairo, um 1904/05), Lebensdaten „1879-1938“ `[nur Zusammenfassung]` (Katalog der ARCE-Bibliothek, über die Websuche: https://library.arce.org/portal/Record/24171/Details). Scan: https://archive.org/details/20250404_20250404_0354, Titel „الموسيقى الشرقي - كامل الخلعي - الطبعة الأولى“, Upload eines Nutzers **ohne Lizenzangabe** `[wörtlich]` (Metadaten), abgelegt als `abrufe/Khulai_1904_musiqi_sharqi.pdf` (232 Seiten). Noten stehen nur auf **PDF-S. 226–230** (Kontaktbogen `kontakt/khulai-*.png`). Auf S. 226 „موشح حجاز أصول يورك سماعي – تلحين كامل أفندي الخلعي“, S. 227 die Fortsetzung, S. 229 „تلحين كامل أفندي الخلعي“, alles Gesang mit Silben unter den Noten `[wörtlich]` (`seiten/Khulai_1904_musiqi_sharqi_S0226…S0230_110dpi.png`). Darunter ist **kein Instrumentalstück**. Der Vermerk „مكتوب بالنوتة“ (in Noten geschrieben) im Text meint eigene Kompositionen des Autors `[Werkzeug: OCR, S. 1940/1960 der Textdatei]`.
- **Antonin Laffage, *La musique arabe, ses chants et ses instruments*** (1906). Der erste Band enthält „nombreuses transcriptions musicales de pièces instrumentales du répertoire traditionnel citadin turco-arabo-andalous (šġul, bašraf)“, der zweite „22 airs turcs (šarqī), des marches, des bašraf“ aus Tripolis `[wörtlich]` (Ben Abderrazak 2018, gedruckt S. 126–127, als Bild gelesen). Laffage † 1926: „Quatre années après le décès de Laffage (1926)“ `[wörtlich, pdftotext]` (ebd., S. 140). Einen **freien Scan nicht gefunden** (Websuche; archive.org über Name und Titel ohne Treffer). Laut Ben Abderrazak sind die Klaviersätze teils „harmonisés“ `[wörtlich]` (S. 126; bezieht sich dort auf die Hymnen).
- **Arabic Collections Online, Kategorie „Music and Books on Music“:** alle 37 Titel aufgelistet (`abrufe/aco_kategorie/`). Notendrucke vor 1935 mit Instrumentalstücken sind nicht darunter; vor 1935 nur Jasab 1885 (geistliche Lieder), Jawharī 1914 (Theorie) und der Kongressband 1933 `[wörtlich]` (Katalogfelder).
- **IMSLP:** Die Titelsuche nach „Bashraf“, „Samai“, „Muwashshah“, „Darwish“ und „Cemil“ ergab null Treffer. Gefunden wurden die Yafil-Sammlung (Nr. 2–22 in Auswahl, „Copyright=Public Domain“, Sibley-Scan) und Salvador-Daniel `[wörtlich]` (IMSLP-API).
- **Nicht durchsucht:** Mishāqa, Sayed Darwish, al-ʿAqqād, al-ʿAryān, al-Shawwā und Muḥammad ʿUthmān als einzelne Drucke; AUB und die Bibliothèque nationale du Liban. Begründung: das Budget ging an die Prüfung des Yafil-Fundes.

### 4. Offen lizenzierte moderne Ausgaben

**Antwort:** Keine taugliche gefunden.

- IMSLP, Bearbeitungen von Şafak Alıcıoğlu (*Kürdilihicazkar Longa* von Kemani Sebuh, *Nihavent Longa*, *Rast Peşrev* von Tatyos): „Copyright=Creative Commons Attribution-NonCommercial-ShareAlike 4.0“ bzw. „…NonCommercial 3.0“ `[wörtlich]` (Wikitext über die IMSLP-API) → **NC, ausgeschlossen**; dazu osmanisch und Streichersatz.
- Zenodo, „Arab-Andalusian music corpus“ (https://zenodo.org/records/1291776): Lizenzfeld `cc-by-nc-4.0` `[Werkzeug: Zenodo-API]` → **ausgeschlossen**. „miguelgc96/arab_andalusian: First release …“ (https://zenodo.org/records/1929908): Lizenzfeld `other-open`, „The scores were transcribed [by] the musicologist Amin Chaachoo“ `[Werkzeug: Zenodo-API]`. Die Lizenz ist **ungeklärt**, das GitHub-Repo unter diesem Namen antwortet mit 404; marokkanisches Repertoire, Bearbeiter lebt.
- Wikimedia Commons (Suche im Datei- und Kategorienraum nach samai, longa, bashraf, سماعي, بشرف, لونجا): nur Fehltreffer; abgebrochen mit HTTP 429.
- MuseScore: nicht durchsucht.

### 5. Samāʿīs osmanischer Herkunft in freier arabischer Ausgabe

Nicht weiter verfolgt, weil Lücke 3 einen Fund ergab. **Ein Hinweis für die LumiViz-Sitzung:** Auf Zenodo trägt „Turkish maqam music symbolic data (SymbTr v3.0)“ (https://zenodo.org/records/15470412, Karaosmanoğlu) das Lizenzfeld `cc-by-4.0` `[Werkzeug: Zenodo-API]`. Der Auftrag führt SymbTr als CC BY-NC-SA. Dieser Widerspruch ist nicht aufgelöst: Der Lizenztext des Datensatzes selbst wurde nicht gelesen, und die Partituren sind Bearbeitungen.

## Gelesene PDFs

| PDF | Autor(en), Jahr, Titel | URL | Ablage |
|---|---|---|---|
| Yafil Nr. 23 | E.-N. Yafil (Sammler), J. Rouanet (Leitung): *Répertoire de musique arabe et maure*, N° 23 *Touchiat Remel Maïa* (Titelseite, Bild geprüft) | https://archive.org/download/b10638246/b10638246_23.pdf | `abrufe/Yafil_Repertoire_23_Touchiat_remel_maia.pdf` |
| al-Khulaʿī | Muḥammad Kāmil al-Khulaʿī: *al-Mūsīqī al-sharqī*, 1. Aufl. (Titel nach dem archive.org-Eintrag; die Titelseite des Scans wurde nur auf dem Kontaktbogen gesehen) | https://archive.org/details/20250404_20250404_0354 | `abrufe/Khulai_1904_musiqi_sharqi.pdf` |
| Ben Abderrazak | Mohamed Saifallah Ben Abderrazak: „La contribution d'Antonin Laffage à la musicologie francophone du monde arabe“, *Revue des traditions musicales* no 12 (2018) (erste Seite nach pdftotext; S. 126–127 als Bild) | https://ua.edu.lb/Library/Assets/Gallery/AntonineUniversity/rtm-12-2018-benabderrazzak-la-contribution-d-antonin-laffage.pdf | `abrufe/Benabderrazzak_2018_Laffage.pdf` |
| Ghrab | Autorname nur nach Dateiname/URL „Ghrab“; Titel nach URL „Le baron d'Erlanger“, *Revue des traditions musicales* no 12 (2018); die erste Seite wurde nicht als Bild geprüft | https://ua.edu.lb/Library/Assets/Gallery/AntonineUniversity/rtm-12-2018-ghrab-le-baron-d-erlanger.pdf | `abrufe/Ghrab_2018_baron_erlanger.pdf` |

Der Kongressband 1933 ist nicht als PDF geladen (74 MB, über der Grenze), sondern als Seitenbilder: `abrufe/aco003841_500px/` (870 Bilder und ein daraus gebautes Bild-PDF) und `abrufe/aco003841_1100px/` (130 Bilder), je mit `SHA256SUMS`.

## Ladeliste (nicht geladen)

| Vorschlag Dateiname | URL | Größe | Lizenz/Vermerk | wozu |
|---|---|---|---|---|
| `Kongress_1933_kitab_mutamar_lo.pdf` | http://mc.dlib.nyu.edu/files/books/columbia_aco003841/columbia_aco003841_lo.pdf | 74,47 MB | „NYU believes … public domain“ | ganzer Band zum Gegenlesen des Rhythmusteils (über 40 MB, deshalb nicht geladen) |
| `Yafil_Repertoire_IMSLP_Nr2-22.pdf` (17 Hefte) | https://imslp.org/wiki/Répertoire_de_musique_arabe_et_maure_(Yafil,_Edmond-Nathan) | je 8–14 Seiten | IMSLP „Public Domain“ | weitere Touchiat zum Vergleich: Nr. 5 *remel*, 11 *ghribt h'assine*, 17 *ghrib*, 19 *maïa*, 22 *sika*; Nr. 2 *Bane Cheraff*, „Extrait de la touchiat du mode maïa“ (Verlagsliste, PDF-S. 12) |
| — | Laffage 1906, kein freier Scan gefunden | — | Laffage † 1926 | Bashraf aus Tunis und Tripolis; Fundweg: Gallica (gesperrt) oder CMAM Ennejma Ezzahra |
| — | d'Erlanger Bd. 6 (1959) | — | nicht gefunden | Bashraf und Samāʿī im Notenteil; Rechte offen (Snūsī † 1966) |

## Liste der Abweichungen und Grenzen dieses Laufs

- Takte und Vorzeichen der Touchia sind an Bildern mit 75 dpi gezählt, nicht Note für Note ausgeschrieben. Die Zahl „0 Vierteltöne“ folgt daraus, dass die Notation keine Zeichen dafür hat, nicht aus einer Zählung der Töne.
- Den Kongressband habe ich überwiegend auf Kontaktbögen durchgesehen. Titel einzelner Melodiebeispiele können übersehen sein.
- d'Erlanger Bd. 5 kenne ich nur aus der OCR von archive.org; Titelseite und Rechtevermerk sind nicht als Bild geprüft.

## Was die LumiViz-Sitzung selbst prüfen muss

1. Ob eine **algerische Touchia** den Entscheid GS7-1 a erfüllt („arabisches Instrumentalstück“), oder ob ein Stück aus dem Maschrek verlangt ist. Dafür fehlt bisher eine Ausgabe, die alle Bedingungen erfüllt.
2. Ob die **rechte Hand** des Klaviersatzes als Oud-Stimme übernommen wird, in welcher Oktave, und ob der Bass ganz entfällt.
3. Die Taktzahlen je Abschnitt an `seiten/…_S0005` bis `…_S0011` nachzählen; ebenso die Wiederholungen (Nr. 1, 2, 3 und der Anfang von Nr. 5).
4. Die Todesjahre von Yafil und Rouanet an einer Primärquelle prüfen; bisher belegt sind sie über IMSLP und einen Artikeltitel auf turath.crasc.dz („Jules Rouanet (1858-1944)“, `[nur Zusammenfassung]`).
5. Den Widerspruch beim Lizenzfeld von SymbTr v3.0 klären (`cc-by-4.0` auf Zenodo gegen NC im Auftrag).
