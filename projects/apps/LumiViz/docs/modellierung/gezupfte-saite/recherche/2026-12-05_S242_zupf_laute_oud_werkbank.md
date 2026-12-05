> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-05_40_zupf_laute_oud` (gestellt in LumiViz S241 nach LI3 a), 1 Segment: 2026-12-05 17:44–17:57, claude-opus-5-5, 99 Runden, success, 4.53 USD; Status `fertig`.  
> **Unverändert abgelegt in S242** — nur dieser Kopf ist dazugekommen. Hilfsskripte (`rechnung.py`), Textauszüge, Seitenbilder und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank; neue PDFs für `…\cmake\quellen` gibt es nicht (die geladenen Arbeiten zu Tanbur, Bağlama und Bassgitarre tragen für die Frage nichts).
>
> **Gegengelesen in S242** (an den Seitenbildern des Berichts):
> - **Chadefaux u. a. 2012, S. 852 — stimmt wörtlich:** „D_tr = 4 mm and V_tr = 2 m/s“, Extremwerte 0,5 mm / 0,2 m/s und 7 mm / 5 m/s, potentielle und kinetische Energie „~1 and ~0.4 mJ“. S. 849: Kraft des Fingers „up to 15 N“, Plektrum 1,5 N — stimmt. S. 848: die Energie nach Gl. (5) / (6) über die ganze Saite.
> - **Die Zahlen dieser Seite passen untereinander nicht:** an der Saite D♭2 (260 N, 0,975 m) geben 4 mm statisch wenigstens 4T/L · d = 4,3 N und 8,5 mJ (Zupf in der Mitte; bei 0,38 L 4,5 N und 9,1 mJ), nicht 1 mJ; 15 N gäben 13 mm, mehr als der größte genannte Wert 7 mm. Der Bericht nennt die Abweichung der Energie (§5), nicht die der Kraft. Zu den 4 mm passt dagegen der Bezugswert F_max = 5 N des Modells von 2013. Die 4 mm der Harfe sind damit als Mittelwert belegt, die Deutung „Harfe und Gitarre teilen die Auslenkung“ steht auf einer Saite und einer nicht aufgeklärten Seite.
> - **Chadefaux u. a. 2013, S. 2451 — stimmt:** „F_max ∈ [1; 10] N; Ref = 5 N“, die Schwellenkraft „the harpist applies to the string“, linearer Zusammenhang zwischen F_max und D_ts (Gl. 16). Modellannahme, keine Messung über Saiten.
> - **Woodhouse & Lynch-Aird 2019, S. 517 — stimmt:** Gl. (9) F_p ≈ 4Tδ/L, Gl. (10) γ ≈ 4T/L. Die Stelle beschreibt eine Eigenschaft der Saite („important to harpists“), nicht, was ein Spieler festhält; „ein Spieler spürt also den Zug“ ist die Lesart des Berichts.
> - **Witmer 2018** (Rohabruf): „feel equal“, „barely budge“, „3.1kg“ stehen im Text. Die Traktate meinen gleichen Zug der Chöre untereinander, nicht die Kraft gegen ein anderes Instrument.
> - **Chadefaux 2012 (Dissertation) S. 120:** der Satz zur „position de la corde dans la tessiture“ steht im Textauszug; nicht am Seitenbild geprüft.
> - **Nicht gegengelesen:** die türkischen Arbeiten (Değirmenli, Karataş, Uludağ, Ziyagil), İnanlı & Altınsoy 2018, Watson 1988 (nur Abstract), Cuzzucoli & Lombardo 1997 (nur Zusammenfassung).
>
> **Vom Bericht an LumiViz gestellte Fragen (S242 geprüft):**
> - **`winkelGrad`** ist der Winkel gegen die Senkrechte der Decke (`Schleife.cpp`: senkrecht cos, parallel sin). Bei 30° stehen 87 % der Auslenkung senkrecht, nicht die Hälfte — der Abgleich mit der Saitenlage in §5 gilt also fast ungekürzt: 8,4 mm geben an der Laute am 9. Bund 4,0 mm senkrecht (Saitenlage 2,8 … 4,5 mm), 5,8 mm geben 2,8 mm, 4 mm geben 1,9 mm; an der Oud 8,1 mm 3,2 mm (3,5 … 4,0 mm).
> - **Die Wahl *Pluck by force*** rechnet genau die Formel aus §5 (`Zupf.cpp`: d = F · x · (L − x) / (T · L), punktförmig, statisch, an der gegriffenen Länge mit dem Zug der ersten Saite des Chors).
>
> **Folgen für LumiViz (S242, zur Entscheidung — LI3 neu):** die drei Übertragungen (gleiche Auslenkung, Energie, Kraft) sind am Kern gegen die linke Hand und die Lautheit über den Umfang gerechnet: `../proben/2026-12-05_S242_li3_optionen.md`.

# Bericht: Laute und Oud — Auslenkung oder Kraft des Zupfs (Fingerkuppe, Risha)

> **Auftrag:** `auftraege/2026-12-05_40_zupf_laute_oud.md`  
> **Datum:** 2026-12-05  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 17 Websuchen (Englisch, Türkisch, Arabisch, Chinesisch, Japanisch); 23 rohe Abrufe mit `curl` (alle unter
> `abrufe/`, Liste in `abrufe/INDEX.md`). Davon **gesperrt** und nicht umgangen: quod.lib.umich.edu (Cloudflare, zweimal),
> jhss.scholasticahq.com (zweimal), escholarship.org, hal.science / hal.sorbonne-universite.fr (Bot-Prüfung, dreimal),
> sam.ensam.eu (HTTP 403); die NIU-Arbeit (Watson 1988) gab statt des PDF eine HTML-Seite zurück. Die Seite bei Taylor &
> Francis (5 KB) wurde nicht ausgewertet, vermutlich eine Sperrseite. Lokal gelesen: Chadefaux u. a. 2012 (JASA), Chadefaux 2012
> (Dissertation), Chadefaux u. a. 2013 (JASA), Chadefaux u. a. 2013 (SMAC), Woodhouse & Lynch-Aird 2019, Değirmenli 2017 und 2023,
> Ziyagil 2021, İnanlı & Altınsoy 2018, Abdallah u. a. 2026, Evangelista & Eckerholm 2008, Pérez-Carrillo 2019 (nur Suche).
> Die Suchwege aus S195, S202, S208 und S234 wurden nicht wiederholt.

## Kurz

- **Gemessen ist für Laute und Oud weiterhin nichts:** weder Auslenkung noch Kraft noch Tempo beim Loslassen, weder mit der
  Fingerkuppe noch mit der Risha.
- **Keine gefundene Arbeit misst denselben Spieler an Saiten verschiedenen Zugs** so, dass sich sagen ließe, ob er die Auslenkung
  oder die Kraft festhält. Chadefaux (2012, Dissertation S. 120) nennt genau das als offene Frage.
- **Was es gibt, spricht für die Kraft und nicht für die Auslenkung**, aber nur als Modellannahme oder Lehrmeinung. Das
  Harfenmodell von Chadefaux u. a. 2013 setzt die Kraft F_max als Steuergröße des Spielers. Firths „feel“ nach Woodhouse &
  Lynch-Aird 2019 ist Kraft je Auslenkung (≈ 4T/L): Ein Spieler spürt also den Zug. Die Lautentraktate wollen, dass die Saiten
  „sich für die Finger gleich anfühlen“ (nach Witmer 2018). Bei der Risha legen Biegesteife des Plektrums und Überdeckung die
  Kraft beim Abgleiten mechanisch fest (Cembalo als Gegenbeispiel, eigene Einschätzung).
- **Eigene Rechnung mit den Saiten aus `Saiten.cpp`:** Laute und Oud tragen im Median 31–32 N gegen 66 N an der Gitarre. Hält der
  Spieler die Kraft der Gitarre (2,2 N bei 4 mm), lenkt er Laute und Oud 16 cm vor dem Steg um **8,4 mm** (Laute) bzw. **8,1 mm**
  (Oud) aus, im Median. Gleiche Energie ergäbe **5,8 / 5,7 mm**, gleiche Auslenkung die heutigen **4 mm**.

---

## 0. Zahlen aus dem LumiViz-Repo (nur gelesen)

| Instrument | Mensur | Zug je Saite (nach `Saiten.cpp`) | `auslenkung` heute | Saitenlage |
|---|---|---|---|---|
| Gitarre | 0,650 m | 53,4 … 73,9 N, Mittel 66,5 N (Woodhouse u. a. 2012 Tab. I) | 4 mm (Pavlidou 1997 nach Scherrer 2013) | 3,7 … 2,9 mm am 12. Bund |
| Laute | 0,625 m | 24,2 … 45,5 N, Median 31,3 N (aus Durchmesser und Werkstoff, Woodhouse & Lynch-Aird 2019 Tab. II) | 4 mm (LI3 a, übertragen) | 4,5 … 2,8 mm am 9. Bund |
| Oud | 0,60 m | 28,0 … 39,6 N, Median 31,8 N (D'Addario EJ95A) | 4 mm (LI3 a, übertragen) | 4,0 … 3,5 mm am Halsansatz |

Zug ohne die Biegekorrektur aus `gestimmtAmZug` gerechnet (`rechnung.py`); der Unterschied liegt unter 0,1 N. `[eigene Rechnung]`

---

## 1. Welche Größe hält ein Spieler über Saiten verschiedenen Zugs fest?

**Antwort in einem Satz:** Gemessen ist es für kein Instrument. Die einzigen Aussagen dazu sind Modellannahmen (Kraft als
Steuergröße beim Harfenzupf), eine Kennzahl aus der Saitenwahl („feel“ = Kraft je Auslenkung) und Lehrmeinungen der
Lautentraktate („gleiches Gefühl“). Sie alle weisen auf die Kraft und keine auf die Auslenkung.

| Quelle (Titel wie auf S. 1) | Seite | Wert / Aussage | Instrument, Saite | Ort, Stärke | gemessen? | Marke |
|---|---|---|---|---|---|---|
| Chadefaux, Le Carrou, Fabre, Daudet 2012, „Experimentally-based description of harp plucking“, JASA 131 | S. 846, Tab. I | Bahn **nur an einer Saite** gemessen: „The trajectory study is performed on D♭2.“ Die vier D♭-Saiten (86 / 129 / 168 / 260 N) nur für Zupfort und Grenzfrequenz | Konzertharfe, Darm, Zug genannt | mezzo-forte | gemessen | [wörtlich], Seitenbild `seiten/Chadefaux_etal_2012_HarpPluckingDescript_S0003_110dpi.png` |
| ebd. | S. 852 | Mittel „D_tr = 4 mm and V_tr = 2 m/s“; Extremwerte 0,5 mm / 0,2 m/s und 7 mm / 5 m/s | D♭2: 260 N, 97,5 cm, 1,96 mm Darm | Zupfort ≈ 0,38 L (Abb. 7), mezzo-forte | gemessen | [wörtlich], `…_S0009_110dpi.png` |
| ebd. | S. 849 | Kraft des Fingers „up to 15 N“, aus den Bahnen gerechnet; Plektrum am Cembalo 1,5 N | D♭2 | mf | gerechnet aus Messung | [wörtlich], `…_S0006_110dpi.png` |
| ebd. | S. 850 | „the data presented in this paper are restricted to one string … the players may adjust their plucking, resulting in different phase durations according to the string played“ | — | — | Vermutung der Autoren | [wörtlich], `…_S0007_110dpi.png` |
| ebd. | S. 851, Abb. 7 | Zupfort steigt leicht mit der Saitenlänge: Gipfel bei R ≈ 0,33 (D♭5) bis ≈ 0,38 (D♭3, D♭2), 290 Zupfe, 9 Harfenisten | vier Saiten wie oben | — | gemessen | Ablesung an der Abbildung (Gipfel der Histogramme, Raster 0,05) `…_S0008_110dpi.png` |
| Chadefaux 2012, „Musician / instrument interaction : the case of the concert harp“ (Dissertation, UPMC; tel-00828314) | PDF-S. 131 = S. 120 | Als **Ausblick**: die Entwicklung der Zupftechnik „avec le matériau, la géométrie ou encore la position de la corde dans la tessiture de l'instrument“ | — | — | nicht untersucht | [wörtlich], `chadefaux_these_s131.txt` |
| ebd. | PDF-S. 25 = S. 14 | „la combinaison entre la tension et le point auquel le pincement s'effectue va définir l'effort que le musicien devra produire“; Harfe zwischen einem Drittel und der Hälfte gezupft „du fait de leur tension élevée“, die meisten anderen Saiteninstrumente bei 1/8 … 1/12 | allgemein | — | Aussage, nicht gemessen | [wörtlich], `chadefaux_these_s25.txt` |
| Chadefaux, Le Carrou, Fabre 2013, „A model of harp plucking“, JASA 133 | PDF-S. 2 und S. 2451 (PDF-S. 8) | Modell: Gleiten beginnt, wenn die Scherkraft „reaches a threshold force F_max, controlled by the harpist“; Steuergrößen „F_max, δ_s, γ“; Spanne F_max 1 … 10 N, Bezug 5 N; „D_ts is mostly governed by F_max“ | Harfe | Zupf bei L/3 | **Modellannahme**, Spanne aus früheren Schätzungen | [wörtlich], `seiten/Chadefaux_etal_2013_ModelHarpPlucking_JA_S0008_110dpi.png` |
| Woodhouse & Lynch-Aird 2019, „Choosing strings for plucked musical instruments“, Acta Acustica 105 | S. 517, Gl. (9)–(10) | Firths „feel“: „the plucking force necessary to produce a given initial displacement“, F_p ≈ 4Tδ/L, γ = F_p/δ ≈ 4T/L; PDF-S. 10 (nur Textebene, nicht am Bild geprüft): gleicher Zug heißt „automatically means ‚equal feel‘“ | allgemein, Zupf in der Mitte | — | Kennzahl, nicht gemessen | [wörtlich], Formel am Seitenbild geprüft `seiten/Woodhouse_LynchAird_2019_ChoosingStrings_S0002_120dpi.png` |
| Chadefaux, Pothrat, Le Carrou 2020, „Stringing and dynamics effects on forearm muscular activity during harp playing“, CMBBE (Abstract) | — | „the plucking force is directly related to the strings' tension“; Saitenwerkstoff und Dynamik bestimmen die Muskelaktivität | Harfe, verschiedene Besaitung | — | gemessen (EMG), Zahlen zu Kraft oder Auslenkung **nicht gelesen** | [Werkzeug]: Abstract aus der HAL-Schnittstelle `abrufe/hal_api_cmbbe2020.json`; Volltext gesperrt |
| Chadefaux, Pothrat, Shayegan, Le Carrou 2023, „Forearm muscles activity of harp players“, CMBBE, doi 10.1080/10255842.2023.2258252 | — | gleicher Abstract-Wortlaut | wie oben | — | wie oben | [Werkzeug], `abrufe/hal_api_04261156.json`; Volltext gesperrt |
| Chadefaux, Le Carrou, Le Conte, Castellengo 2013, „Harpsichord plectrum–string interaction“, SMAC 2013 | S. 158, Tab. 1–2 | **Gegenbeispiel (Mechanik):** Auslenkung beim Loslassen y_s = 0,71 mm (langsam) / 0,90 mm (schnell), x_s 0,27 / 0,28 mm; nur eine Saite | Cembalo, 47,5 cm, **85,7 N**, Delrin-Kiel 3,5 mm | Taste langsam / schnell | gemessen | [wörtlich], `seiten/Chadefaux_LeCarrou_LeConte_Castellengo_2_S0004_120dpi.png` |
| Watson 1988, „Transverse and longitudinal forces of a string on the guitar bridge“ (NIU, Master) | Abstract | Querkraft am Steg 0 … 3 N bei Auslenkung 0 … 4 mm, Saite 628–658 mm; Exponent der Längskraft „varied with tension“ | Gitarre, Nylon, mechanischer Zupf | 0–4 mm | gemessen, **kein Spieler** | [wörtlich] Abstract in `abrufe/niu_thesis6519.html`; PDF nicht erhalten |
| Cuzzucoli & Lombardo 1997, „Physical model of the plucking process in the classical guitar“, ICMC | — | „between 1 mm (piano) and 5 mm (forte), corresponding to forces of 1 N to 5 N“ | Gitarre | — | Modell, empirisch | **[nur Zusammenfassung]**; Volltext hinter Cloudflare |
| Witmer 2018, „The Can of Norms: Expanding the Modern Lute Plucking Technique“ (Research Catalogue, Abschnitt 5) | Abschn. 5.1 | „many lute treatises suggest that strings should feel equal to the fingers during playing“; heute 4,2–4,4 kg im 1. Chor, Peruffo 3 kg je Saite; bei hohem Zug „the strings will barely budge“ | Renaissance- und Barocklaute | — | Lehrmeinung aus zweiter Hand | [wörtlich], `abrufe/researchcatalogue_298192_406652.html` |

**Pavlidou 1997, Taylor 1978:** nicht im Volltext. Unter dem Titel „The string-finger interaction in the classical guitar:
theoretical model and experiments“ gibt es nur einen Eintrag beim Institute of Acoustics (Proc. IOA 19 Teil 5, „Request
publication“) `[nur Zusammenfassung]`. Gitarre mit Saiten normalen und hohen Zugs, dieselben Spieler: nicht gefunden
(Suche „normal tension vs high tension … plucking amplitude or force“, erweitert). Plektrum an Gitarre oder Mandoline mit Kraft
in Newton: nicht gefunden. Es gibt einen Plektrum-Roboter mit Kunststoff-Plektren (arXiv 2606.24356, `abrufe/arxiv_2606.24356_PluckTrajectoryGuitar.pdf`),
aber ohne Kraft und ohne Spieler.

---

## 2. Oud und Instrumente mit Plektrum aus Horn, Feder oder Kunststoff

**Antwort in einem Satz:** Für Risha, mızrap, bachi, Pipa, Bouzouki, Mandoline und Qanun ist weder Kraft noch Auslenkung noch
Tempo beim Loslassen gemessen. Die türkischen Arbeiten regen die Saite mit einem Gerät „bei gleicher Geschwindigkeit und gleichem
Winkel“ an und nennen beides nicht in Zahlen. Eine stellt ausdrücklich fest, dass die Schulwerke zur Kraft nichts sagen.

| Quelle (Titel wie auf S. 1) | Seite | Angabe | Instrument | Marke |
|---|---|---|---|---|
| Değirmenli 2023, „Titreşim ve Ses Yayınım Analizleri Kullanılarak Telli Çalgılardaki Tınısal Niteliklerin İncelenmesi: Ud Örneği“, idil 104 | S. 529 | ein Gerät, das die Saite „sabit bir açıda ve hızda mızrapla“ anregt; Mikrofon in 30 cm. **Weder Winkel noch Tempo noch Kraft in Zahlen** | Oud (10 Instrumente), leere Saiten | [wörtlich], `degirmenli2023_s5-6.txt` |
| Değirmenli 2017, „Türk Müziği Telli Çalgılarının Akustik Analizlerinde Kullanılan Yöntemler“, GU J Sci Part C 5(2) | S. 24–26 | „kuvvet“ nur für Hammer und Shaker (FRF), nicht für den Anschlag | Saz, Tanbur, Kanun | [wörtlich], Suche über `pdf_suche.py` |
| Karataş & Değirmenli 2024, „Tanburda farklı materyallerden üretilen mızrapların çalgının akustik özelliklerine etkilerinin incelenmesi“, Rast Müzikoloji Dergisi 12(2) | S. 103, 105 | Servomotor unter Arduino, „sabit hız ve açıda vuruş“; Plektren aus Schildpatt, Delrin, Galalith, Katalin, Knochen, Mikarta. Delrin, Knochen und Mikarta lauter als Schildpatt, Katalin und Galalith leiser. **Tempo und Winkel ohne Zahl** | Tanbur | [wörtlich], `abrufe/dergipark_3725898_TanburMizrap_Rast.pdf`, `tanbur_s1.txt` |
| Uludağ 2025, „Bağlama İcrasında Mızrabın Vuruş Bölgeleri ve Vuruş Açılarının Akustik Açıdan İncelenmesi“, Yegah Müzikoloji Dergisi 8(2) | S. 3 | „Mızrabın tele vuruşta uygulanması gereken kuvvet ve elde edilebilecek tını ile alakalı bilgiler de bu metotlarda yer almamaktadır.“ (Über die Kraft beim Anschlag sagen die Schulwerke nichts.) | Bağlama | [wörtlich], `abrufe/dergipark_4651765.pdf`, `uludag_s3.txt` |
| ebd. | S. 9–10 | Anschlagzonen 6,4 / 10,7 / **16 cm** vom Steg (1/5, 1/3, 1/2 der Strecke Steg–Griffbrett), sieben Winkel; Kraft nicht gemessen | Bağlama, Korpus 40 cm | [wörtlich] |
| Ziyagil 2021, „Türk Müziğinin Telli Çalgılarından Ud'un Ses Oluşumu ve Yapısal Özellikleri Bağlamında İncelenmesi“, Motif Akademi Halkbilimi Dergisi 14(35) | S. 1061 ff. | mızrap nur beschreibend, keine Zahl zum Anschlag | Oud | [wörtlich] (Suche) |
| İnanlı & Altınsoy 2018, „Vibroacoustics of the Oud“, DAGA | S. 923 | Impulshammer, kein Zupf mit Risha | Oud | [wörtlich] (Suche) |

**Pipa, Shamisen, Qanun, Bouzouki, Mandoline:** nicht gefunden. Gesucht wurde „琵琶 弹奏 力度 测量 …“, „三味線 撥 打弦 力 計測 …“
und „plectrum string interaction … mandolin OR pipa OR shamisen …“. Fürs Shamisen gibt es Bewegungsmessungen des bachi
(Bewegungserfassung, Muskelaktivität; IPSJ 2017), ohne Kraft am Saitenkontakt `[nur Zusammenfassung]`. Arabische Suche
„ريشة العود قوة النقر …“: nichts Einschlägiges.

**Risha als Mechanik (eigene Einschätzung):** Beim Plektrum endet das Haften, wenn die Saite über die Spitze gleitet. Die Kraft
in diesem Augenblick legen Biegesteife, freie Länge und Überdeckung des Plektrums fest. Am Cembalo zeigt sich das als kleine
Auslenkung (0,7–0,9 mm bei 85,7 N, Tab. oben). Die Risha wird zwischen den Fingern mit „around 1cm protruding“ gehalten
(arabinstruments, schon in S208/S234). Kürzere Überstände erlauben „harder and stronger“ (oudforguitarists, S234). Für eine
Risha ist deshalb eher die **Kraft** beim Abgleiten die Größe, die Hand und Plektrum gemeinsam festlegen, als die Auslenkung.
Eine Messung dazu gibt es nicht.

---

## 3. Laute und verwandte Instrumente mit Darmsaiten, Fingerkuppe

**Antwort in einem Satz:** Für Renaissance- und Barocklaute, Theorbe, Vihuela, Barockgitarre und Harfen mit Darmsaiten ist am
Spieler nichts gemessen. Es gibt nur Praxisforschung ohne Instrumente (Witmer 2018: Daumen außen, Ruheanschlag des Daumens,
niedrigerer Zug) und die eine Harfensaite von Chadefaux.

| Quelle | Angabe | Marke |
|---|---|---|
| Witmer 2018 (Research Catalogue 298192, Abschn. 5.1) | Daumen außen: alle Finger zupfen „much closer to the bridge“; Ruheanschlag des Daumens historisch die Regel, „tirando was rarely used for plucking the lute with the thumb“; eigener Satz mit „highest string tension of 3.1kg“ im 1. und 2. Chor | [wörtlich], `abrufe/researchcatalogue_298192_406652.html` |
| Chadefaux u. a. 2012, S. 852 | Harfe (Darm, 260 N): Mittel 4 mm, 2 m/s; Daumen, Zeige- und Ringfinger unterscheiden sich im Zupfort um höchstens 1 % (S. 851) | [wörtlich] |

Hochgeschwindigkeitsvideo an Laute oder Theorbe mit abgelesenen Zahlen: nicht gefunden (Suche „lute plucking thumb fingertip
string displacement measurement gut strings high-speed“). Daumen innen und außen als Zahl: nicht gefunden.

---

## 4. Indirekt: Schwingweite, Stegkraft, Schalldruck an Laute oder Oud

**Antwort in einem Satz:** Keine Quelle nennt an Laute oder Oud Stärke, Ort und Messkette so, dass sich eine Auslenkung
zurückrechnen ließe. Değirmenli 2023 nimmt mit einem Gerät in 30 cm auf, ohne Pegel in Pa und ohne Anschlagwerte.

Nicht gefunden: Schalldruck oder Stegkraft bei genannter Stärke an Laute oder Oud. Die Bassgitarre (Mustonen u. a. 2014, ISMA,
`abrufe/Mustonen_etal_2014_BassGuitarLineScan_ISMA.pdf`, Saite 86,5 cm, Fingerzupf 9 cm vom Steg) zeigt Bahnen nur am
Messpunkt, ohne Auslenkung am Zupfort im Text; für die Frage taugt sie nicht.

---

## 5. Eigene Rechnung: was „laut“ an Laute und Oud je nach übertragener Größe heißt

Statisch, punktförmig, kleine Auslenkung: k = T·L / (x·(L−x)), F = k·d, x = 0,16 m vom Steg (Formel aus dem Auftrag). Bezug ist die
Gitarre mit 4 mm, also **F = 2,20 N im Mittel der sechs Saiten** (1,77 … 2,45 N). Skript: `rechnung.py`. `[eigene Rechnung]`

| übertragene Größe | Gitarre | Laute (Median, Spanne über 15 Saiten) | Oud (Median, Spanne über 11 Saiten) |
|---|---|---|---|
| Steifigkeit am Zupfort k | 443 … 613 N/m, Mittel 550 | 263 N/m (203 … 382) | 271 N/m (239 … 337) |
| **gleiche Auslenkung** (heute) | 4 mm | 4,0 mm → Kraft 1,05 N (0,81 … 1,53) | 4,0 mm → Kraft 1,08 N (0,96 … 1,35) |
| **gleiche Kraft** 2,20 N | 4 mm | **8,4 mm** (5,8 … 10,8) | **8,1 mm** (6,5 … 9,2) |
| **gleiche Energie** ½·k·d² ≈ 4,4 mJ | 4 mm | **5,8 mm** | **5,7 mm** |

Folgen für die Querkraft am Steg (≈ T·d/x, ohne Körper), gegen die Gitarre bei 4 mm, Mittelzug 66,5 N gegen Median 31,3 / 31,8 N:
bei gleicher Auslenkung **−6,5 dB** (Laute) / **−6,4 dB** (Oud); bei gleicher Kraft ≈ **0 dB** (−0,1 / −0,25 dB, nur über den Faktor
(L−x)/L); bei gleicher Energie ≈ **−3,3 dB**. `[eigene Rechnung]`

Gegen die linke Hand (Saitenlage), nur geometrisch, bei Auslenkung senkrecht zur Decke und Dreiecksform:

- **Laute:** 8,4 mm bei 16 cm geben am 9. Bund (0,372 m vom Steg) 4,6 mm; 5,8 mm geben 3,2 mm; 4 mm geben 2,2 mm. Die
  Saitenlage dort ist 2,8 … 4,5 mm.
- **Oud:** 8,1 mm geben am Halsansatz (≈ 0,40 m vom Steg) 3,7 mm; die Saitenlage dort ist 3,5 … 4,0 mm.

Ist `winkelGrad = 30°` der Winkel gegen die Decke (nicht geprüft), halbiert sich der senkrechte Anteil. Dann stößt auch 8,4 mm
nicht an. `[eigene Rechnung]`

Gegenprobe Harfe D♭2 (260 N, 0,975 m, Zupf bei 0,38 L): 4 mm geben 4,5 N statisch und 9,1 mJ. Chadefaux u. a. 2012 nennen für
dieselben Mittelwerte „~1 … mJ“ potentielle Energie (S. 852). Die Abweichung um den Faktor 9 ist nicht aufgeklärt; vielleicht
rechnen sie die Energie anders, etwa am Messpunkt statt am Zupfort. Die gemessene Kraft „up to 15 N“ liegt über den 4,5 N. Die
Gegenprobe zeigt: Spieler bringen an einer Saite mit 260 N mehrere Newton auf. Die 4 mm der Harfe entsprechen also einer viel
größeren Kraft als die 4 mm der Gitarre (2,2 N). Harfe und Gitarre teilen damit die Auslenkung, nicht die Kraft. Das ist der
einzige Vergleich zweier gemessener Instrumente, und er spricht **gegen** „gleiche Kraft über Instrumente“.
`[eigene Rechnung / eigene Einschätzung]`

---

## 6. Antwort auf die Schlussfrage

**Welche Auslenkung bei 16 cm (oder welche Kraft) gehört für „laut“ an Laute und Oud?** Gemessen: keine. Die Belegkraft jeder Zahl
hängt allein an der Annahme, welche Größe sich überträgt:

- gleiche Auslenkung: **4 mm** (Laute 1,05 N, Oud 1,08 N);
- gleiche Energie: **5,8 mm** (Laute) / **5,7 mm** (Oud);
- gleiche Kraft: **8,4 mm** (Laute) / **8,1 mm** (Oud) bei 2,2 N.

**Auslenkung oder Kraft, was lässt sich übertragen?** Fachlich ist keine der beiden Größen belegt. Die Lage der Hinweise:

1. **Für die Kraft:**
   - Das einzige ausgearbeitete Modell des Fingerzupfs (Chadefaux u. a. 2013) setzt die Kraft F_max als Steuergröße des
     Spielers, und die Auslenkung folgt daraus.
   - Was Spieler am Zug spüren, ist Kraft je Auslenkung (Firth nach Woodhouse & Lynch-Aird 2019).
   - Die Lautentraktate verlangen „gleiches Gefühl“ der Saiten (nach Witmer 2018).
   - Bei der Risha begrenzt das Plektrum mechanisch die Kraft beim Abgleiten.
2. **Für die Auslenkung:** Harfe (260 N) und Gitarre (≈ 66 N) zeigen bei „mf“ bzw. „strong“ dieselben 4 mm, trotz vierfachem Zug.
   Die Harfenisten bringen dafür mehr Kraft auf (gemessen bis 15 N), sie halten also *nicht* die Kraft der Gitarre. Die
   Einschränkungen: verschiedene Spieler, verschiedene Stärken (mf gegen „strong“), der Zupfort ein Drittel der Länge gegen ein
   Viertel, eine einzige Harfensaite.
3. **Zwischen beiden** liegt die Energie, mit 5,7–5,8 mm. Keine Quelle nennt sie als Steuergröße.

Meine Einschätzung `[eigene Einschätzung]`: Für die **Oud mit Risha** ist die Kraft die physikalisch richtigere Größe, weil das
Plektrum sie beim Abgleiten mitbestimmt. Für die **Laute mit Fingerkuppe** spricht die Lehrmeinung („gleiches Gefühl“) ebenfalls
für die Kraft. Der Vergleich Harfe–Gitarre zeigt aber, dass Spieler über Instrumente hinweg nicht einfach dieselbe Kraft
aufbringen: Sie passen sich dem Instrument an, und die gemessenen Auslenkungen liegen bei beiden Instrumenten um 4 mm. Ein Wert
zwischen 4 und 8 mm ist daher nicht ausgeschlossen. Die Belege reichen nicht, um die gleiche Kraft über die gleiche Auslenkung
zu stellen. Sie reichen aber, um die gleiche Auslenkung **nicht** als belegt zu führen. Die heutigen 4 mm sind eine Übertragung
ohne Prüfung, wie bisher.

---

## 7. Abweichungen und offene Punkte

**Nicht geliefert:**

- Messungen an Laute oder Oud: keine gefunden.
- Messungen desselben Spielers an Saiten verschiedenen Zugs: keine gefunden.
- Pavlidou 1997, Taylor 1978, Cuzzucoli & Lombardo 1997/1999: nicht im Volltext.
- Chadefaux u. a. 2020/2023 (Harfe, Besaitung und Muskelaktivität): nur der Abstract. Der Volltext könnte Zahlen zu Saiten
  verschiedenen Werkstoffs und Zugs enthalten und ist die vielversprechendste offene Quelle für Lücke 1.
- Pipa, Shamisen, Qanun, Bouzouki, Mandoline: nichts.

**Muss die LumiViz-Sitzung selbst prüfen:**

- Was `winkelGrad` in LumiViz bedeutet (Winkel gegen die Decke oder gegen die Senkrechte); davon hängt der Abgleich mit der
  Saitenlage in §5 ab.
- Ob die Formel in §5 das ist, was das Modell bei der Wahl `force` tut (punktförmig, statisch, ohne Breite 7,5 mm).
- Die Energie-Abweichung Faktor 9 bei Chadefaux 2012 (§5), falls die Harfenwerte weiter gebraucht werden.
- Ob die Laute mit gleicher Kraft gegen die Gitarre zu laut würde: Die Stegkraft wäre dann gleich (≈ 0 dB), die Abstrahlung
  hängt am Körper; das liegt außerhalb dieses Auftrags.

**Abweichungen:** Werte aus Abbildungen nur in einem Fall abgelesen (Chadefaux 2012 Abb. 7, Gipfel der Histogramme, Raster
0,05; kein Pixelverfahren). Die Zugwerte in §0 sind ohne Biegekorrektur gerechnet.

## Ladeliste (nicht geladen, gesperrt oder nicht frei)

| Vorschlag Dateiname | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Chadefaux_Pothrat_LeCarrou_2020_StringingForearmHarp_CMBBE.pdf` | https://hal.science/hal-04466322/file/IBHGC_CMBBE_2020_CHADEFAUX.pdf | ? | HAL, Bot-Prüfung | Lücke 1: Saiten verschiedenen Werkstoffs/Zugs, dieselben Spieler |
| `Chadefaux_etal_2023_ForearmHarpPlayers_CMBBE.pdf` | https://hal.sorbonne-universite.fr/hal-04261156/file/Manuscript_With_Author_Details_Final.pdf | ? | HAL, Bot-Prüfung | wie oben, ausführlich |
| `Cuzzucoli_Lombardo_1997_PluckingProcessGuitar_ICMC.pdf` | https://quod.lib.umich.edu/i/icmc/bbp2372.1997.049 | ? | Michigan Publishing, Cloudflare | 1–5 mm ↔ 1–5 N im Wortlaut |
| `Watson_1988_ForcesGuitarBridge_NIU.pdf` | https://huskiecommons.lib.niu.edu/cgi/viewcontent.cgi?article=7518&context=allgraduate-thesesdissertations | 1,4 MB | frei laut Seite, curl bekam HTML | Stegkraft gegen Auslenkung je Zug |
| `LeCarrou_etal_2014_StringMotionOpticalForks_JSV333.pdf` | ResearchGate (Seydoux) | ? | ResearchGate, nicht versucht | Messverfahren für mehrere Saiten |
| `Carral_PluckingTheString_Guitar.pdf` | ResearchGate (Carral) | ? | ResearchGate, nicht versucht | Gitarrenzupf, möglicherweise Kraft |
| Değirmenli 2014 (Master) und 2018 (Dissertation), Ud | YÖK Tez Merkezi | ? | Zugang nicht geprüft | Kenndaten des mızrap-Geräts (Tempo, Winkel) |
| Pavlidou 1997 (Dissertation, Cardiff) | — | — | nicht online gefunden | Gitarre, Auslenkung, Winkel |

## Abgelegte Dateien

- `abrufe/` mit `INDEX.md`: Rohabrufe. Darunter liegen Sperrseiten unter PDF-Namen: `Watson_1988_…pdf`,
  `Cuzzucoli_Lombardo_1997_…pdf`, `Hendrix_jhss_…pdf`, `escholarship_…pdf`, `Chadefaux_…CMBBE.pdf`, `Chadefaux_etal_hal-04261156.pdf`.
  Sie sind kein Beleg und wurden nur behalten, weil nach den Regeln nichts gelöscht wird.
- Gelesene PDFs aus dem Netz:
  - Mustonen, Kartofelev, Stulov, Välimäki 2014, „Experimental Verification of Pickup Nonlinearity“, ISMA 2014,
    `abrufe/Mustonen_etal_2014_BassGuitarLineScan_ISMA.pdf`, https://www.tud.ttu.ee/web/dmitri.kartofelev/publications/isma2014_M.pdf.
  - Uludağ 2025, `abrufe/dergipark_4651765.pdf`, https://dergipark.org.tr/en/download/article-file/4651765.
  - Karataş & Değirmenli 2024, `abrufe/dergipark_3725898_TanburMizrap_Rast.pdf`,
    https://dergipark.org.tr/en/download/article-file/3725898.
  - Pluta, Jasiński, Tokarczyk, Grygiel 2025, „The effect of micro-changes in the pluck trajectory on the sound of an acoustic
    guitar“, Vibrations in Physical Systems 36(2), `abrufe/arxiv_2606.24356_PluckTrajectoryGuitar.pdf`,
    https://arxiv.org/pdf/2606.24356 (Plektrum-Roboter; nur durchsucht).
- `seiten/`: Seitenbilder (Chadefaux 2012 S. 3–9, Chadefaux 2013 S. 8–9, Chadefaux SMAC 2013 S. 4, Woodhouse & Lynch-Aird 2019
  S. 2). Die PDFs liegen lokal unter `…\cmake\quellen\gezupfte-saite\`.
- `rechnung.py` (§0, §5), `laden.py` (Rohabruf mit Index) und `titel.py` (Titel von S. 1); Textauszüge `chadefaux_these_s25.txt`, `chadefaux_these_s131.txt`
  (Windows-1252), `degirmenli2023_s5-6.txt`, `tanbur_s1.txt`, `uludag_s3.txt`.
