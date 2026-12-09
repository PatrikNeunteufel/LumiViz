# Bericht: Wie hoch wird der höchste Chor einer arabischen Oud gespielt?

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-09_49_oud_umfang` (gestellt in LumiViz S259 nach GS7-3 a), 1 Segment: 2026-12-09 23:40–23:51, claude-opus-5-5, 91 Runden, success, 3.88 USD; Status `fertig`.
> **Unverändert abgelegt in S259** — nur dieser Kopf ist dazugekommen. PDFs (Abdoun 2011, Alwan 2023, Ṣawāfān), Seitenbilder (al-Khulaʿī, Alwan, Ṣawāfān), Downings FoMRHI-Beitrag, Webseiten, Skripte und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank.
>
> **Gegengelesen in S259:**
> - **al-Khulaʿī, *al-Mūsīqī al-sharqī*, gedruckt S. 51 (Seitenbild) — stimmt:** die Kirdān-Spalte der Tafel summiert mit dem Nachsatz „وجواب النوا ٢٠ مليمترا بعد جواب التيك حجاز“ zu 210 mm auf 640 mm (6,9 Halbtöne); ein Abstand ist mit „x“ unleserlich und als 10 mm gesetzt — an ihm hängt die Summe.
> - **Shaheen (Afropop) — stimmt:** „Mine, for example, the highest would be C.“ und „… reaching up to the rosette with very, very difficult runs.“ stehen in der abgelegten Seite.
> - **Downing, FoMRHI Comm. 1936 — stimmt:** „… with the seventh fret position (Western equal temperament) at the neck joint“ steht im ausgezogenen Text.
> - **Nicht gegengelesen:** Alwan 2023 und Ṣawāfān (nur über die Seitenbilder des Berichts), Abdoun 2011 (Textlayer), die Lage der Rosette (gerechnet aus einer historischen Proportion, nicht gemessen).

> **Auftrag:** `auftraege/2026-12-09_49_oud_umfang.md`  
> **Datum:** 2026-12-09  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 11 Websuchen (`WebSearch`; eine davon „extended“) und rund 25 rohe Abrufe mit Python bzw. `curl` (`holen.py`, Ablage unter `abrufe/` mit `abrufe/INDEX.md`). `WebFetch` wurde nicht benutzt. Aus Lauf 45 wiederverwendet: al-Khulaʿī (PDF und archive.org-OCR) und dessen Kontaktbogen.  
> **Nicht erreicht:** Mike's Oud Forums (`mikeouds.com` und der Spiegel `arabicouds.com`: DNS-Fehler bei Python und `curl`), maqamworld.com (HTTP 500), Bustans PDF und der Methodenauszug bei Woodbrass (HTTP 404), mandolincafe (HTTP 403), soundfly und oudforguitarists (HTTP 403/406), zwei Aufsätze bei journals.ekb.eg (HTTP 429). Jamil Bashirs Schule *al-ʿŪd wa-ṭarīqat tadrīsih* (1961) ist frei nirgends gefunden; die Ausgabe von 2006 bei noor-book ist als geschützt gekennzeichnet `[nur Zusammenfassung]`.

## Antwort in einem Satz

**Gewöhnlich wird der höchste Chor bis zur Quinte über der leeren Saite gespielt (7 Halbtöne, am Halsansatz). Belegt ist das mit einer Grifftabelle der ägyptischen Methode um 1904 und mit Maßen, die den Halsansatz einheitlich an die Quinte legen, nicht an die Quarte. Äußerstenfalls spielen Virtuosen bis an die Rosette. Das wären nach einer historischen Proportion rund 16 Halbtöne; die Zahl ist nur gerechnet, am modernen Instrument nicht gemessen. Der „gewöhnliche“ Wert ist fest, der „äußerste“ ist nur eingegrenzt.** Die 12 im Modell trifft keine der beiden Grenzen. C#5 und D5 (13 und 14 Halbtöne) liegen über dem gewöhnlichen Griffbereich, aber innerhalb dessen, was Shaheen und die irakische Schule beschreiben (Einzelheiten unten).

## 1. Halsansatz und Griffbrett auf der Decke

**Antwort:** Alle gefundenen Maße legen den Halsansatz an **ein Drittel der Mensur**, also an die **Quinte (7,02 Halbtöne)**. Für „an der Quarte“ (L/4, 150 mm bei 600 mm Mensur) gibt es in diesem Lauf **keinen Beleg**. Wie weit das Griffbrett auf die Decke reicht, ist **nicht gemessen gefunden**. Gefunden ist nur eine Proportion für die Lage der Rosette.

| Quelle | Angabe | Halbtöne am Halsansatz `[eigene Rechnung]` |
|---|---|---|
| al-Kindī (9. Jh.), in der englischen Übersetzung bei Wikipedia „Oud“ | „And the neck must be one third of the length [of the speaking strings] and it is: ten fingers. Remains the vibrating body: twenty fingers.“ `[wörtlich, Sekundärquelle Wikipedia]` (`abrufe/Wikipedia_Oud.html`) | 7,02 |
| Downing, FoMRHI Comm. 1936 (Ibn al-Ṭaḥḥān, 14. Jh.) | „The string length of the Ibn al-Tahhan oud is 36 ‘isba’ with a neck length of 12 ‘isba’ … with the seventh fret position (Western equal temperament) at the neck joint.“ `[wörtlich]` (`abrufe/Downing_FoMRHI_Comm1936.doc`, Text ausgezogen in `Downing_FoMRHI_Comm1936.txt`) | 7,02 |
| Ṣawāfān, BA-Arbeit an der An-Najah-Universität (2016/17), gedruckt S. 17 | „الرقبة أو العنق طولها عشرون سنتيمترا … ويبلغ طول الواحد ستين سنتيمترا“ (Hals 20 cm, Saite 60 cm; Korpus 50 cm lang, 37 cm breit) `[wörtlich, am Seitenbild geprüft]` (`seiten/najah_fef5_S0023_110dpi.png`) | 7,02 |
| Thomann *Arabic Oud Deluxe CE/WN* und *Turkish Oud Walnut SP/WN* | „Body length: 49 cm … Fingerboard length: 19.5 cm Scale length: 58.5 cm Fingerboard width: 38 – 56 mm“ `[wörtlich, Händlerangabe]` (`abrufe/thomann_arabic_oud_deluxe_ce_wn.html`, `…turkish_oud_walnut_sp_wn.html`) | 7,02, wenn die 19,5 cm Sattel bis Ansatz meinen. Dafür spricht die Breite von 56 mm, die am Ansatz liegt; ein Beweis ist das nicht. |
| Thomann *Arabian Oud De Luxe* | „Scale approx. 61.5 cm … Body length approx. 51.5 cm Total length approx. 84 cm“ `[wörtlich]` (`abrufe/thomann_arabian_oud_de_luxe.html`) | ohne Halslänge nicht rechenbar |
| al-Khulaʿī, *al-Mūsīqī al-sharqī* (um 1904), Zeichnung gedruckt S. 50 | Halszeichnung „عفق نغمات وأنصاف العود على الطريقة المصرية“: Die Kirdān-Linie führt über das Halsende hinaus auf „صدر العود“ (Decke), dort steht als letzte Marke „جواب النوا“ `[eigene Lesung der Zeichnung]` (`seiten/Khulai_1904_musiqi_sharqi_S0054_110dpi.png`, Ausschnitt `…_ausschnitt_hals-054.png`) | Jawāb al-Nawā = Quinte über Kirdān; nach der Zeichnung am oder knapp hinter dem Halsansatz |

Dazu eine Angabe, die nur aus einer Suchzusammenfassung stammt: Forenbeiträge auf mikeouds.com sagen „they meet the body at the fifth (i.e. where the 7th fret would be)“ und „A standard arabic oud neck should be about 20cm long (60cm scale)“ `[nur Zusammenfassung]`. Die Seite war nicht erreichbar.

**Rosette und Griffbrett auf der Decke:** Downing: „the distance from the neck joint of the oud to the center of the sound hole is equal to the distance from the bridge to the center of the sound hole which is – in turn – the length from the nut to the neck joint. These are the classical proportions still found on ouds to this day.“ `[wörtlich]`. Den Durchmesser nennt er nur für die Maler-Laute („about one unit“, die Einheit ist ein Viertel der Deckenbreite); für die Oud nimmt er dieselben Verhältnisse nur an („it is possible that … proportionally identical“) `[wörtlich]`. Daraus folgt `[eigene Rechnung, rechnung.py]`: Die Mitte der Rosette liegt bei 2L/3 vom Sattel (19 Halbtöne), ihr oberer Rand bei etwa 2L/3 − L/18 = 367 mm bei 600 mm Mensur, das sind **16,4 Halbtöne**. Diese Zahl hängt an einer historischen Proportion und an einem nur übertragenen Durchmesser; eine Messung an einer modernen arabischen Oud fehlt.

Abstände je Halbton bei 600 mm Mensur `[eigene Rechnung, gleichstufig]`: 7 HT 199,5 mm · 12 HT 300,0 mm · 13 HT 316,8 mm · 14 HT 332,7 mm · 15 HT 347,7 mm · 16 HT 361,9 mm.

## 2. Höchster gespielter Ton auf dem höchsten Chor

**a) Ägyptische Methode um 1904, gewöhnlicher Griffbereich: bis zur Quinte.** Muḥammad Kāmil al-Khulaʿī, *al-Mūsīqī al-sharqī*, 1. Aufl. (Kairo, um 1904/05; Datierung nach Bericht 45). Gedruckt S. 50: Mensur „٦٤ أربعة وستون سنتيمترا أي ٦٤٠ ستمائة وأربعون مليمترا — وهذا القياس هو المصطلح عليه عند المجيدين في التوقيع على العود“ (64 cm, das unter guten Spielern übliche Maß) `[wörtlich, am Seitenbild]`. Gedruckt S. 51, „جدول المقادير“: je Saite (Yakāh, ʿUshayrān, Dūkāh, Nawā, Kirdān) die Töne mit Abstand in mm. Auf dem **Kirdān**, der höchsten Saite und im Verhältnis zu den unteren Saiten derselbe Chor wie das C4 des Modells, reicht die Tabelle von Shāhnāz bis „جواب التيك حجاز“; darunter steht „وجواب النوا ٢٠ مليمترا بعد جواب التيك حجاز“ `[wörtlich, am Seitenbild]` (`seiten/Khulai_1904_musiqi_sharqi_S0055_110dpi.png`). Die Abstände addieren sich zu **210 mm auf 640 mm = 6,88 Halbtöne** `[eigene Rechnung]`; gleichstufig läge die Quinte bei 212,9 mm. Die Zwischenwerte der Tabelle sind grob (in 10-mm-Schritten, Muḥayyar etwa bei 1,7 statt 2 Halbtönen). Nur der Endpunkt passt gut. Die unteren Saiten reichen in der Tabelle jeweils bis knapp unter den Ton der nächsthöheren leeren Saite (erste Lage). Die Ausgabe hat **fünf Chöre** (keinen hohen F-Chor).

**b) Irakische Schule (Šarīf Muḥyī ad-Dīn Ḥaydar, Jamil Bashir), Virtuosenpraxis: mehr als drei Oktaven.** Raad Adnan Alwan, „Jamil Bashir’s Performance Style of Playing Oud“, *Journal of Tikrit University for Humanities* 30 (9) (2023), S. 364–380, CC BY 4.0. Auf S. 368, nach al-Lū, Nabīl (2016, S. 212): „توسع المساحة الصوتية في آلة العود، بعد استخدام جميع أصابع اليد اليسرى للوصول إلى أكثر من ثلاثة دواوين (أوكتاف)، كذلك جاءت إضافة الوتر السادس والذي ينصب قرار الراست أو قرار الدوكاه متسعاً آخر مضافاً إلى المساحات الصوتية للأصوات الغليظة.“ `[wörtlich, am Seitenbild]` (`seiten/jtuh_2782_6163_S0005_100dpi.png`). Danach erweiterte diese Schule den Umfang nach oben mit der linken Hand, also durch Lagenspiel, und setzte den sechsten Chor **unten** an. Auf derselben Seite: Ḥaydar übernahm vom Cello die Spreiztechnik der Finger auf dem Hals `[wörtlich, Umschreibung]`. Gerechnet `[eigene Rechnung]`: Drei Oktaven ab einem tiefsten C2 enden bei C5, also 12 Halbtöne über dem C4-Chor. „Mehr als drei“ heißt dann **über 12 Halbtöne** auf dem höchsten Chor. Wie viel mehr, sagt die Stelle nicht. Der tiefste Ton der gemeinten Stimmung ist dort nicht genannt.

**c) Simon Shaheen (Afropop, Interview Februar 2003, veröffentlicht 27.07.2023).** Shaheen über seine eigene Oud, deren höchster Chor C ist („Mine, for example, the highest would be C.“) und über sein Stück *Blue Flame*: „It’s all over the finger board and the face of the oud, reaching up to the rosette with very, very difficult runs.“ `[wörtlich]` (`abrufe/afropop_shaheen_interview.html`). Damit spielt er auf einer Oud mit C als höchstem Chor **bis an die Rosette**. Nach Abschnitt 1 wären das etwa 16 Halbtöne `[eigene Rechnung, Geometrie nicht gemessen]`. Er nennt das ausdrücklich „very, very difficult“.

**d) Abdoun 2011** (Seifed-Din Shehadeh Abdoun, *The Oud Across Arabic Culture (Bilād al-Shām, Iraq, and Egypt)*, Diss. University of Maryland). Gedruckt S. 99: „The easiest way for the oud player to stay on pitch is playing in the first position: that is, the position in which the sābābeh (index finger) will naturally fall one whole step up from the nut.“ Gedruckt S. 99–100: „the six-course oud of Mũnir Bāshir, for example, was able to produce a wider range that could run up to three octaves effortlessly.“ Gedruckt S. 85: „allowing the performer to run effortlessly up to three diwān (octaves)“ `[wörtlich, pdftotext; Umschrift der Diakritika im Textlayer beschädigt]`. Eine Zahl für den höchsten Chor nennt Abdoun nicht.

**e) Weitere Fundstücke, schwach:**
- musicalnotata.blogspot.com (Lehrblog, 2026): Der Umfang reiche „حوالي ثلاثة ديوانات“ ab „مي (قرار بوسليك)“ `[wörtlich, Blog]`. Gerechnet würde das bei einer Oud mit C4 als höchstem Chor ungefähr bis E5 reichen, also 16 Halbtöne über dem C-Chor. Ob mit „mi“ E2 gemeint ist, sagt die Stelle nicht `[eigene Einschätzung]`.
- Shaul Bustan, *How to Write for Oud*: zur 11-saitigen Oud (C2 … C4) **keine** obere Grenze. Für die 13-saitige Oud (bis G4) steht „Very high range, D5 to A6“ `[wörtlich]` (`abrufe/shaulbustan_oud.html`). Ob das klingend oder notiert gemeint ist, bleibt offen: Bustan schreibt selbst „written notes sound an octave lower“. **Nicht verwertet.**
- MaqamWorld und AramcoWorld „about 3 octaves“ `[nur Zusammenfassung]`.

**Gewöhnlich gegen Ausnahme:** Als gewöhnlich lässt sich die erste Lage einschließlich des Griffs bis an den Halsansatz belegen (al-Khulaʿī: bis zur Quinte; Abdoun: erste Lage „the easiest way“). Als Ausnahme gilt das Spiel auf der Decke bis an die Rosette (Shaheen: „very, very difficult“; irakische Schule: „mehr als drei Oktaven“ als ihr besonderes Merkmal). Eine Schule mit Lagen über die Oktave hinaus und mit benannter höchster Note ist **nicht gefunden**.

## 3. Höherer Chor (F4) und Lagenspiel auf dem C-Chor

Shaheen, ebd. `[wörtlich]`:

> „In the Arabic tuning, they sometimes add a higher string. Mine, for example, the highest would be C. Many musicians add the F, which is the fourth above. […] I notice that in many instances musicians add the F string because of [lack of] technical abilities. Instead of playing on the fingerboard of the oud, instead of using different positions up and down, they would rather stay in one position and then use the F string. They prefer to stay in one position and play the higher notes on the F.“

> „But for me, adding the F string does two things. First, it limits the technical abilities of the player, as far as covering the fingerboard of the oud. And two, this string absorbs the players into one, two, maximum three maqam (scales).“

Zu Muḥammad al-Qaṣabjī („Mohamed El Kassagbi“): „he was one of those who, later in the ‘40s and '50s, was responsible for adding the high string to widen the range of his oud, but he wasn’t captivated by it.“ `[wörtlich]`

**Folgerung** `[eigene Einschätzung]`: Ist ein F4-Chor vorhanden, werden die Töne über F4 nach Shaheen überwiegend auf diesem Chor in einer Lage gegriffen, nicht auf dem C-Chor über die Oktave. Für eine Oud **ohne** F4-Chor, wie im Modell, gilt dagegen die Praxis von Shaheen und der irakischen Schule: Lagenspiel auf dem C-Chor bis an die Rosette. Die irakische Schule setzte den sechsten Chor tief an (Alwan 2023, oben). Eine Zahl, bis wohin Spieler mit F4-Chor den C-Chor greifen, ist **nicht gefunden**.

## Gelesene Dokumente

| Datei | Autor(en), Jahr, Titel (wie auf der ersten Seite) | URL |
|---|---|---|
| `abrufe/afropop_shaheen_interview.html` | Banning Eyre: „Simon Shaheen discusses the history and art of the oud“, Afropop Worldwide, 27.07.2023 (Interview Februar 2003) | https://afropop.org/articles/simon-shaheen-discusses-the-history-and-art-of-the-oud |
| `abrufe/umd_oud.pdf` | Seifed-Din Shehadeh Abdoun: *The Oud Across Arabic Culture (Bilād al-Shām, Iraq, and Egypt)*, Diss. University of Maryland, 2011 (Abstract-Seite als Bild geprüft) | https://drum.lib.umd.edu/bitstreams/1a600bdd-0c89-4100-aad9-7c487a383960/download |
| `abrufe/jtuh_2782_6163.pdf` | Raad Adnan Alwan: „Jamil Bashir’s Performance Style of Playing Oud“, *J. Tikrit Univ. for Humanities* 30 (9), 2023, 364–380, CC BY 4.0 (S. 1 als Bild) | https://jtuh.org/index.php/jtuh/article/download/2782/6163/20280 |
| `abrufe/najah_fef5.pdf` | محمد شهير لطفي صوفان: *أشهر عازفي العود في فلسطين*, BA-Arbeit, An-Najah National University, 2016–2017 (S. 1 als Bild) | https://repository.najah.edu/bitstreams/fef5e39b-2375-4167-b0c1-cbac82f4069b/download |
| `abrufe/Downing_FoMRHI_Comm1936.doc` | John Downing, FoMRHI Comm. 1936 (Bulletin 118); Titel nicht ausgezogen, nur der Text über das Python-Skript `doc_text.py` | https://www.fomrhi.org/vanilla/fomrhi/uploads/bulletins/Fomrhi-118/Comm%201936.doc |
| (Lauf 45) `…/2026-12-08_45_oud_arabische_noten/abrufe/Khulai_1904_musiqi_sharqi.pdf` | Muḥammad Kāmil al-Khulaʿī: *al-Mūsīqī al-sharqī*, 1. Aufl. (Titel nach Bericht 45); PDF-S. 54–55 = gedruckt S. 50–51 | https://archive.org/details/20250404_20250404_0354 |
| `abrufe/Wikipedia_Oud.html`, `abrufe/ubc_phys341_oud.html`, `abrufe/shaulbustan_oud.html`, `abrufe/musicalnotata_lektion1.html`, `abrufe/thomann_*.html` | Webseiten, Abrufzeit in `abrufe/INDEX.md` | siehe INDEX |
| `abrufe/najah_8e94.pdf`, `abrufe/pan_21_paper_oud.pdf` | geladen, ohne Ertrag: Das zweite ist ein Aufsatz über eine *trapezförmige Violine* (Archives of Acoustics 39/4, 2014), keine Oud | siehe INDEX |

Die UBC-Kursseite (Studierendenwiki) nennt nach den Ikhwān al-Ṣafāʾ „the neck is one quarter of the length“ der **Gesamtlänge** und „If the neck measured only twenty cm (its approximate length today)“ `[wörtlich, schwache Quelle]`. Bei 80 cm Gesamtlänge widerspricht das al-Kindīs Drittel der Saitenlänge nicht.

## Abweichungen und Grenzen

- Die Lage der Rosette ist **nicht gemessen**. Sie folgt aus Downings Proportion für eine Oud des 14. Jahrhunderts; den Durchmesser hat er von der Maler-Laute übertragen. Downing behauptet, dieselben Proportionen fänden sich bis heute, belegt das an der gelesenen Stelle aber nicht.
- Al-Khulaʿīs Tabelle beschreibt eine **fünfchörige** Oud mit 640 mm Mensur, keine sechschörige mit 600 mm. Übertragen ist nur das Verhältnis, die Quinte über der leeren Saite.
- Al-Khulaʿīs Tabelle zeigt, **welche Töne die Methode nennt**. Dass niemand höher spielte, folgt daraus nicht.
- Die Stellen aus Abdoun stammen aus dem Textlayer und sind nicht als Bild geprüft. Die Zitate aus al-Khulaʿī, Alwan und Ṣawāfān sind am Seitenbild gelesen.

## Ladeliste (nicht geladen)

| Vorschlag | URL | Vermerk | wozu |
|---|---|---|---|
| `Bustan_2024_How_to_write_for_Oud.pdf` | https://shaulbustan.com/wp-content/uploads/2024/11/How-to-write-for-Oud-Shaul-Bustan.pdf | HTTP 404; nach der Websuche gibt es das PDF | Notenbeispiele zur Frage, ob „D5 to A6“ klingend oder notiert gemeint ist |
| — | journals.ekb.eg, Artikel 137072 und jfma 444333 | HTTP 429 | Analysen zu Jamil Bashir; möglicherweise mit Tonumfang einzelner Stücke |
| — | mikeouds.com, Threads 14104, 12273, 16212, 11186 | DNS-Fehler | Wortlaut der Bauerangaben „neck 20 cm / 60 cm scale“, „meet the body at the fifth“, Geometrie der Rosette |
| — | Jamil Bashir, *al-ʿŪd wa-ṭarīqat tadrīsih* (1961/2006) | geschützt | Lehrwerk mit Lagen; benennt vermutlich den höchsten geübten Ton |

## Was nicht geliefert ist und was die LumiViz-Sitzung prüfen muss

1. **Nicht geliefert:** eine gemessene Lage der Rosette bzw. des Griffbrettendes an einer modernen arabischen Oud mit 600 mm Mensur, außerdem eine Schule oder Partitur, die einen Ton über C5 auf dem C-Chor ausdrücklich notiert. Die Obergrenze „etwa 16 Halbtöne“ ist deshalb **nicht entschieden**, nur eingegrenzt: über 12 nach der irakischen Schule, an der Rosette nach Shaheen.
2. Ob das Modell für ein Stück, das eine Oktave tiefer gelegt ist und auf dem C-Chor bis 14 Halbtöne reicht, die Virtuosengrenze nimmt (bis an die Rosette) oder die gewöhnliche (7). Nach den Funden liegen 13 und 14 nicht im gewöhnlichen Griffbereich einer Methode um 1904, wohl aber innerhalb dessen, was Shaheen beschreibt.
3. Den Halsansatz an der **Quinte** gegen die Annahme „an der Quarte“ im Auftrag prüfen. Alle fünf Maßquellen geben L/3.
4. Al-Khulaʿīs Tabelle (`seiten/Khulai_1904_musiqi_sharqi_S0055_110dpi.png`) selbst gegenlesen, vor allem den mit „x“ unleserlichen Abstand bei Jawāb al-Būsalīk. Er ist hier als 10 mm angesetzt; die Summe von 210 mm hängt daran.
