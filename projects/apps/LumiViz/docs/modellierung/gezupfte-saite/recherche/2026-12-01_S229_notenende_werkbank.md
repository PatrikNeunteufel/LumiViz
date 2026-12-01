> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-30_37_notenende_abdaempfen` (gestellt in LumiViz S228 nach WA1 a), 1 Segment: 2026-11-30 21:44–21:59, claude-opus-5-5, 118 Runden, success, 5.27 USD; Status `fertig`.  
> **Unverändert abgelegt in S229** — nur dieser Kopf ist dazugekommen. Hilfsskripte und Liste der Abrufe liegen im Ordner gleichen Namens, die neuen PDFs unter `…\cmake\quellen\gezupfte-saite\`.
>
> **Gegengelesen in S229** (Le Carrou u. a. 2009 PDF 9, 19 und Abb. 2, Laurson u. a. 2001 S. 47, Law PDF 5, Chadefaux 2012 S. 102 / 103 am Seitenbild; Le Carrou S. 10–17 und 24–27, Välimäki u. a. 2004 S. 939 / 945 als Text):
> - **Le Carrou, Tab. I, II und Wortlaut — stimmen.** Die Einheit der Dämpfungsfaktoren ist belegt: Gl. (9) der Quelle schreibt A e^(δt) cos(2π f t), mit f in Hz also 1/s (Punkt 1 in §8 ist damit erledigt). T60 = 33 s und 63 s stehen. Tab. II nennt zu Fall (7) (Saite 38 gestoppt) nur 123,30 Hz, zu Fall (8) (Saite 42 gestoppt) nur 123,09 Hz — 0,21 gehört zu Saite 38, 0,11 zu Saite 42, wie im Bericht.
> - **Le Carrou, Abb. 2 (3) — der Sprung ist etwas größer als im Bericht:** oben von rund 0,16 auf 0,06 m/s², unten von rund 0,13 auf 0,07, das sind −5 bis −9 dB (Bericht: 0,20 → 0,10, −6 dB). Danach Schwebung bis rund 0,07. Der Befund bleibt: gestoppt wird nur der Anteil der gezupften Saite.
> - **Falsch im Bericht — Laurson Abb. 8 (G4, Antwort zu 2, §7):** die Bildunterschrift ordnet durchgezogen dem 1., strichpunktiert dem 2., gestrichelt dem 3. Teilton zu. Beim Pizzicato liegt der 1. Teilton bei 0,95 s auf rund −16 dB (≈ 18 dB/s), der **2. auf rund −45 dB (≈ 50 dB/s)**, nicht auf −12 bis −14 dB; der 3. fällt von −10 auf −55 dB in 0,3 s (≈ 160 dB/s, wie im Bericht). Die Aussage „höhere Teiltöne fallen schneller“ wird dadurch deutlicher, sie ist über drei Teiltöne stetig.
> - **Law, Chadefaux (Tab. 7.1), Välimäki — stimmen.** Welcher Teil der Nachklang-Stelle bei Välimäki S. 939 den Zupf meint: der Satz beschreibt, was der Zupf anregt, nicht, was nach dem Dämpfen bleibt; dass die hohen Moden der Basssaiten vom Dämpfer nicht ganz gedämpft werden, steht wörtlich da.
> - **Nicht gegengelesen:** Pakarinen 2005, Zollner, Bilbao u. a., die Lute-Liste, Canton & Overlach, Hugill, Music Mark, Zuckermann, Sorli, die Ladeliste.
>
> **Folgen für LumiViz (S229, zur Entscheidung):**
> - **NF1 a** (freie Saiten klingen aus) wird von Le Carrou u. a. 2009 am Instrument bestätigt; der Kipppunkt (Höreindruck, Rechenzeit) ist davon nicht berührt.
> - **ZN1 a:** keine der fünf Zeiten ist ersetzbar; alle bleiben Annahmen. Ein für alle Teiltöne gleicher Abfall ist an Cembalo (Wortlaut) und Gitarre (Pizzicato, nicht Notenende) nicht, was die Quellen zeigen; Zahlen für das Notenende fehlen.
> - **Neu, nicht im Bericht:** die Restkomponenten sind eine Obergrenze für den Verlust der Metallsaiten 38 und 42 der Harfe (0,21 und 0,11 1/s bei 123 Hz). Das Modell setzt dort η_A = 1,1 1/s (übertragen von umsponnenen Gitarrensaiten) und rechnet 0,57 und 0,58 1/s, also 2,7- und 5,3-mal so viel: T60 12 statt 33 und 63 s. Rechnung `../proben/2026-12-01_S229_harfe_metallsaiten_verlust.py` / `.txt`.

# Bericht 37 — Notenende der gezupften Instrumente: womit und wie schnell eine Saite abgedämpft wird

> **Auftrag:** `auftraege/2026-11-30_37_notenende_abdaempfen.md`  
> **Datum:** 2026-11-30  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 16 Websuchen (davon 6 „extended“), 20 Rohabrufe mit `curl` (Liste mit SHA-256 in `abrufe/INDEX.md`),
> 15 lokale PDFs unter `…\cmake\quellen\gezupfte-saite\` durchsucht (`pdf_suche.py`), 13 Seiten als Bild gelesen.
> **Nicht erreicht:** Erkut u. a. 2000 (AES 108, Preprint 5114; die TKK-Adresse liefert nur eine HTML-Seite, die AES-Bibliothek
> ist bezahlpflichtig), Law Teil II zur Regulierung der Dämpfer (*Harpsichord & Fortepiano*, nicht frei gefunden), Salzedo
> *Modern Study of the Harp* und Lehrwerke für Gitarre, Laute und Oud im Wortlaut, alle Tonaufnahmen (nicht geladen, Auftrag).

**Kurz vorweg:** Für keine der fünf Zeiten (Cembalo 60 ms, Harfe 150 ms, Gitarre/Laute/Oud 80 ms) wurde eine gemessene Zeit bis
−60 dB gefunden. Gefunden sind: ein **gemessener Verlauf beim Stoppen einer Harfensaite** (Le Carrou u. a. 2009) mit dem
klaren Befund, dass der Pegel am Boden nur um 6–12 dB fällt, solange die anderen Saiten frei sind; **Belege gegen einen
für alle Teiltöne gleichen Abfall** (Välimäki u. a. 2004, Laurson u. a. 2001); **Fingerwerte mit Einheit** (Chadefaux 2012);
Wortlaut zur Regulierung des Cembalofilzes und zur Spielpraxis von Harfe und Laute. Für das Cembalo liegt eine freie
Messgrundlage vor (VCSL, fünf Cembali mit eigenen Ordnern `Releases`) — ausgewertet ist sie nicht (Ladeliste §6).

Marken: `[wörtlich]` = in der abgelegten Datei gelesen (Seite genannt); `[Werkzeug]`; `[nur Zusammenfassung]`;
`[eigene Rechnung]`; `[eigene Einschätzung]`; `[abgelesen]` = Wert aus einer Abbildung, Verfahren dabei.

---

## 1. Cembalo

### 1.1 Tabelle

| Nr. | Quelle (wie auf S. 1) | Stelle | Angabe / Wert | Lage | Marke |
|---|---|---|---|---|---|
| C1 | N. H. Fletcher, *Harpsichord and Clavichord* (Kap. 8 in Rossing (Hg.), *The Science of String Instruments*, 2010), lokal `Fletcher_Beebe_2010_HarpsichordClavichord_Kap8.pdf` | S. 126 (PDF-S. 4) | „Each jack also has a protruding felt damper that normally rests in contact with the wire and so inhibits its vibration.“ … „the felt damper stifles the vibration so that the sound ceases in a fraction of a second.“ — **keine Zahl** | alle | [wörtlich] (Textebene) |
| C2 | V. Välimäki, H. Penttinen, J. Knif, M. Laurson, C. Erkut, „Sound Synthesis of the Harpsichord Using a Computationally Efficient Physical Model“, *EURASIP JASP* 2004:7, 934–948; lokal `Valimaki_etal_2004_HarpsichordSynthesis_EURASIP.pdf` | S. 936 | „The jack rests on a string, but there is a small piece of felt (called the damper) between them.“ … „When the key is released, the jack falls back and the damper comes in contact with the string with the objective to dampen its vibrations.“ | alle | [wörtlich] (Textebene) |
| C3 | dto. | S. 945 | „it is known that the nonideal functioning of the damper is related to the nodal points of the strings, which coincide with the locations of the damper. The ripply loss filter allows the imitation of this effect.“ — Teiltöne mit Knoten am Filz werden **nicht** gedämpft | alle | [wörtlich] (Textebene) |
| C4 | dto. | S. 939 | Nachklang nach dem Dämpfen kommt aus „the part of the string that lies behind the bridge, the high modes of the low strings that the dampers cannot perfectly attenuate, and the highest octave of the 4′ register strings“; Saitenstücke hinter dem Steg 6–20 cm; T60 der Antwort am Steg ≈ 0,5 s (unter 350 Hz) und ≈ 4,5 s (350–1000 Hz) | Bass (hohe Teiltöne), 4′ oberste Oktave ohne Dämpfer | [wörtlich] (Textebene) |
| C5 | dto. | S. 936 / S. 939 | Loslassgeräusch als Aufnahme je Note-off; gewonnen, indem man den Ton ganz ausklingen lässt und dann loslässt; Pegel **nicht angegeben** (schon in S202 festgehalten) | alle | [wörtlich] |
| C6 | H. Penttinen, „On the Dynamics of the Harpsichord and its Synthesis“, DAFx-06; lokal `Penttinen_2006_DynamicsHarpsichordSynthesis_DAFx06.pdf` | S. 1 | „When the key is released, a spring mechanism prevents a repluck to occur. Moreover, a damper comes in contact with the string and dampens it.“ — keine Zeit | alle | [wörtlich] (Textebene) |
| C7 | C.-Y. J. Perng, Diss. Stanford 2012; lokal `Perng_2012_HarpsichordPlectrumStringInteraction_Diss.pdf` | S. 9 | „A damper, usually made out of felt, effectively terminates any small string vibrations from the unavoidable contact between the plectrum and the string when the jack returns to its rest position.“ — der Filz dämpft auch den Vorbeigang des Kiels; Pegel nicht angegeben | alle | [wörtlich] (Textebene) |
| C8 | D. Law, „Harpsichord Building — Preparing the Action for Voicing“ (Zeitschrift nicht auf der Seite; gedruckt S. 98 ff.), `abrufe/BHS_oJ_HarpsichordBuilding_Voicing.pdf` | PDF-S. 4 | Dämpfer „mostly using a thin hard felt, known as 'bushing cloth' or a rather thicker -woven cloth called boxcloth“; Schlitz im Springer neben der Zunge, knapp unter der Höhe des Kiels | alle | [wörtlich] (Seite als Bild gelesen) |
| C9 | dto. | PDF-S. 5 | Einstellregel: „The correct cut is achieved when, the jack being replaced, the string can be moved away from the jack horizontally without the jack dropping vertically appreciably. The note must of course damp (when played) immediately the jack returns.“ Breite der Streifen: „fin. wide“ (Bruch in der Textebene unleserlich) | alle | [wörtlich] (Seite als Bild gelesen) |
| C10 | Zuckermann Harpsichords, Produktseite „Damper Felt“, `abrufe/zhi_damper_felt.html` | Feld *Description* | „Standard : T: 0.060” (1.5mm); W: 5/16” (8mm). For both wooden and plastic jacks. Thick : T: 0.079” (2mm); W: 5/16” (8mm). For plastic jacks.“ | alle | [wörtlich] |
| C11 | Sorli, „Maintaining Sorli Harpsichords“, `abrufe/lautenwerk_sorli_maintaining.html` | Abschnitt Dämpfer | Dämpfer sollen die Saite nicht seitlich wegdrücken; zu hoch = dämpft nicht, zu tief = Ton repetiert nicht; „some … damping, others allow a little resonance“ (Satz in der Datei zerteilt) | alle | [wörtlich] (HTML, Satzteile) |
| C12 | MacRitchie & Nuti 2015, lokal | S. 4–5 | Dämpfer „made of cloth“; 123 von 128 Tönen „on the basis of a clean attack and release“ gewählt — keine Ausklangzahl | — | [wörtlich] (Textebene) |
| C13 | VCSL (Versilian Community Sample Library), Dateibaum `abrufe/vcsl_tree.json` | Ordner | eigene Ordner `Releases` für fünf Cembali: English (Normal 28, Lute 26), Flemish (High 26, Low 28), French 28, Italian 31, Unk 61 Dateien; Dateien 0,11–0,56 MB (English/Normal) | ganzer Umfang | [wörtlich] (Dateiliste); Inhalt **nicht geprüft** |

**Gesucht und nicht gefunden:** Ausklang nach dem Loslassen als Zahl (dB/s, Zeit bis −20/−40/−60 dB) je Lage; Andruck des
Filzes; Verzug zwischen Loslassen und Aufsetzen; Pegel des Vorbeigangs des Kiels. Suchwege: lokal Fletcher, Välimäki,
Penttinen, Perng, MacRitchie & Nuti, Law 2008, Chadefaux u. a. 2013 (SMAC), Roy u. a. 2015, Bader u. a. 2025 (Begriffe
damper, damping, release, felt, note-off, key-up, muted, étouffoir, return); Netz: „harpsichord damper release decay time
measurement“, „harpsichord damper regulation felt … decay ms“, „harpsichord damper decay after the key is released partials“,
„piano damper … T60“. Ein Forumsbeitrag nennt „about 5 milliseconds“ zwischen Vorbeigang des Kiels und Aufsetzen des Filzes
— `[nur Zusammenfassung]`, anekdotisch, nicht gelesen (forum.vital.audio).

**Antwort:** Das Cembalo dämpft mit einem Streifen aus hartem Filz oder Tuch (1,5–2 mm dick, 8 mm breit) im Springer, der
beim Rückfall auf die Saite fällt und laut Bauanleitung „immediately“ dämpfen soll; eine gemessene Zeit gibt es in keiner
erreichten Quelle — belegt ist aber, dass der Filz **nicht alle Teiltöne gleich** dämpft (Knoten am Filz, hohe Teiltöne der
Basssaiten, Saitenstücke hinter dem Steg).

### 1.2 Mitschwingen am Cembalo (gehört zu Lücke 4)

Law (C8/C9, PDF-S. 5) `[wörtlich]`: Beim traditionellen Schnitt unter 45° liegt der Filz eines abgeschalteten Registers
nicht auf; beim „square“-Schnitt hängt er immer auf der Saite. „The beautiful sympathetic vibrations from an undamped, unplayed
row of strings produced by the older method of damping is lost, however. I prefer the traditional way“. Dazu Välimäki
(C4): oberste Oktave des 4′ ohne Dämpfer. **Folge** `[eigene Einschätzung]`: Am Cembalo schwingen am Notenende ungespielte,
abgeschaltete Register und die Stücke hinter dem Steg weiter — das passt zu NF1 a.

---

## 2. Gitarre, Laute, Oud

| Nr. | Quelle (wie auf S. 1) | Stelle | Angabe / Wert | Instrument | Marke |
|---|---|---|---|---|---|
| G1 | M. Laurson, C. Erkut, V. Välimäki, M. Kuuskankare, „Methods for Modeling Realistic Playing in Acoustic Guitar Synthesis“, *Computer Music Journal* 25:3 (2001), 38–49, `abrufe/Laurson_etal_2001_RealisticPlayingGuitar_CMJ25.pdf` | S. 46 | Berühren teilt die Saite „into two portions and constitutes a common lossy boundary condition for each part. The vibration of the string dies out very rapidly due to the losses.“ | Gitarre | [wörtlich] (Seite als Bild) |
| G2 | dto. | S. 46 | Synthese: „Just before the string is re-plucked, the gain of the loop filter of the current string is lowered to zero in a very short time (typically around 10 msec).“ Die Zeiten der Parameter „are based on our previous observations from analyzed examples“; dazu eigene Dämpfungssignale je Berührungsort, „used when playing in a staccato style where the player dampens the strings with the right-hand fingers“ — **Synthesewahl, keine Messung bis −60 dB** | Gitarre | [wörtlich] |
| G3 | dto. | S. 47, Abb. 8 | Pizzicato (Daumen zupft, Handballen dämpft während des Tons) gegen normal: „The overall decay rates increase significantly for the pizzicato case, and the figure suggests an additional frequency-dependent decay rate increase for higher harmonics.“ | Gitarre | [wörtlich] |
| G4 | dto., Abb. 8 | S. 47; Bild `seiten/Laurson_etal_2001_RealisticPlayingGuitar_S0010_130dpi.png` | Pizzicato: 1. und 2. Teilton ≈ −12 bis −14 dB bei 0,95 s (≈ 13–15 dB/s); 3. Teilton −20 dB bei ≈ 0,05 s, −40 dB bei ≈ 0,2 s, ≈ −60 dB bei ≈ 0,38 s (≈ 160 dB/s). Normal: alle drei 0 bis −13 dB in 1 s. Ton und Saite nicht genannt | Gitarre | [abgelesen]: Raster 0,1 s und 5 dB (oben) / 20 dB (unten), Genauigkeit ≈ ±0,02 s, ±3 dB |
| G5 | M. Laurson, V. Välimäki, H. Penttinen, „Simulating Idiomatic Playing Styles in a Classical Guitar Synthesizer: Rasgueado as a Case Study“, DAFx-10, `abrufe/Laurson_Valimaki_Penttinen_2010_IdiomaticGuitar_DAFx10.pdf` | S. 3 | „we had to adjust the amplitude envelope that simulates the damping when the player touches a string that is already vibrating. In normal playing style the envelope … [has] to have decreased to 90% of its full value before the synthesis model is excited again. This way the string is only partially damped“ (Satz in der Textebene zerteilt); Schluss: die Dämpfung durch die Nägel „should“ genauer analysiert werden | Gitarre | [wörtlich] (Textebene, zerteilt) |
| G6 | J. Pakarinen, „Physical Modeling of Flageolet Tones in String Instruments“, EUSIPCO 2005 (Zenodo 38949, CC BY 4.0), `abrufe/Pakarinen_2005_FlageoletTones_EUSIPCO.pdf` | S. 1 | „The string damper representing the player's finger is implemented as a wave digital (WD) resistor.“ Werte nur normiert (Widerstand 0 … 0,51 bei Teilimpedanzen 0,5) | Gitarre | [wörtlich] (Textebene) |
| G7 | M. Zollner, *Physics of the Electric Guitar*, Kap. 7.7.5 „Damping by finger, hand and capo“ (Übers. 2019), `abrufe/Zollner_2020_PhysicsElectricGuitar_Kap7-7-5_FingerHandCapoDamping.pdf` | S. 7-84, Abb. 7.82 | Kapodaster/greifende Hand am Hals senken T30 „especially in the high-frequency range“; „The sound changes caused by the plucking/picking hand and fretting hand will dominate compared to most damping mechanisms due to bearing of the string.“ — betrifft den **gehaltenen** Ton, nicht das Notenende | E-Gitarre | [wörtlich] (Seite als Bild) |
| G8 | C. Wilke, Beitrag „Re: Damping overspun strings“, Lute-Liste, 24.02.2013, `abrufe/lutelist_msg42044.html` | Text | „There is period evidence for the employment of bass damping technique. A staccato symbol (a dash above the notes) is found in later ornament tables, specifically the "Falckenhagen" Nuremberg table …“; die Bässe seien nur mit der rechten Hand zu dämpfen; „In the tables, there is no explanation of how to actually execute this damping“ | Laute (Barock, 13 Chöre) | [wörtlich] (Sekundär, Forum) |
| G9 | Lute-Liste (Suchergebnis zu Radolt 1701, „Etoufement“: Saite zupfen und gleich mit einem anderen Finger stoppen) | — | in `abrufe/lutelist_msg42045.html` abgelegt, Wortlaut **nicht** nachgelesen | Laute | [nur Zusammenfassung] |

**Bezug, nicht wiederholt:** Bericht S134 (24c), §4.2–4.3 hat am Datensatz IDMT gemessen, dass beim leichten Auflegen eines
Fingers (Flageolett) die Moden ohne Knoten am Finger **330–720 dB/s** (≈ 4–6 dB je Periode) fallen, und dass ein Punktdämpfer
die Moden mit Knoten am Finger nicht berührt. Umgerechnet `[eigene Rechnung]`: −60 dB nach **83–182 ms** — für eine leichte
Berührung, nicht für ein festes Abdämpfen.

**Gesucht und nicht gefunden:** Zeit bis −20/−40/−60 dB beim Anheben des Greiffingers, beim Auflegen der rechten Hand, beim
*étouffé*/*apagado* des Daumens; Rest der leeren Saite nach dem Anheben (Flageolett, Ton der leeren Saite) als Messung;
irgendeine Angabe für das Oud. Suchwege: Netz „guitar note release damping finger lift decay time synthesis Erkut Laurson
Penttinen“, „guitar staccato muted note offset decay time measured“, „lute technique damping … oud muting“; Erkut u. a. 2000
(behandelt laut Abstract „damping regimes“ `[nur Zusammenfassung]`) nicht erreichbar; lokal Woodhouse u. a. 2012, Ducceschi u.
a. 2026, Scherrer 2013 (Begriffe finger, damp, mute, release, note off).

**Antwort:** Gemessene Zeiten für das Ende einer Gitarren-, Lauten- oder Oudnote wurden nicht gefunden; belegt ist nur, dass
eine dämpfende Hand die höheren Teiltöne deutlich schneller nimmt als die tiefen (Laurson 2001, Abb. 8: 3. Teilton
≈ 160 dB/s, 1./2. Teilton ≈ 15 dB/s) und dass Synthesen aus der Aalto-Gruppe die Saite vor einem neuen Zupf in ≈ 10 ms
stumm schalten.

---

## 3. Harfe

| Nr. | Quelle (wie auf S. 1) | Stelle | Angabe / Wert | Lage | Marke |
|---|---|---|---|---|---|
| H1 | J.-L. Le Carrou, F. Gautier, R. Badeau, „Sympathetic string modes in the concert harp“, *Acta Acustica u. Acustica* 95 (2009), 744–752 (Autorenfassung); lokal `LeCarrou_Gautier_Badeau_2009_SympatheticModesHarp_ActaAcust95.pdf` | S. 8 (PDF-S. 9), Tab. I | Saite 31 (C♭3, 123,5 Hz) gezupft; „The string is stopped by the harp player a few seconds after the plucking of string 31.“ Fälle: (3) nur Saite 31 gestoppt, (4) Saiten 24, 31, 35, 38, 42 gestoppt, (5)–(8) Saite 31 und je eine weitere | C♭3 | [wörtlich] (Seite als Bild) |
| H2 | dto. | S. 8 | „These signals highlight a fact well-known by the harpists: the stopping of a string plucked does not necessarily imply a fast decrease of the sound level. Indeed, as shown in configurations (3), (5), (6), (7) and (8), the end signal amplitude is of the same order of magnitude that in the free-strings configuration.“ | C♭3 | [wörtlich] (Seite als Bild) |
| H3 | dto., Abb. 2 (3) | S. 9; Bilder `seiten/LeCarrou_Gautier_Badeau_2009_Sympathetic_S0010_130dpi.png`, Ausschnitt `seiten/LeCarrou2009_Abb2_Konf3_4_400dpi-10.png` | nur Saite 31 gestoppt bei ≈ 3,05 s: Hüllkurve 0,20 → ≈ 0,10 m/s² in ≲ 0,1 s (≈ −6 dB); danach Schwebung zwischen ≈ 0,01 und ≈ 0,065 m/s² (≈ −26 … −10 dB unter dem Pegel vor dem Stoppen) bis 8 s | Beschleunigung am Boden | [abgelesen]: lineare Achse, 1 Pixel ≈ 17 ms und ≈ 0,004 m/s² im Ausschnitt (400 dpi); unter ≈ −25 dB nicht lesbar |
| H4 | dto., Abb. 2 (4) | wie H3 | alle fünf beteiligten Saiten gestoppt bei ≈ 3,35 s: 0,08 → ≈ 0,02 m/s² in ≈ 0,1 s (≈ −12 dB), unter die Lesegrenze ≈ 0,005 m/s² (≈ −24 dB) bei ≈ 4,0–4,3 s, also ≥ 24 dB in ≈ 0,7–0,9 s | Boden | [abgelesen], wie H3 |
| H5 | dto., Tab. II | S. 18 (PDF-S. 19) | Komponenten im 1. Teilton nach dem Stoppen von Saite 31 (Fall 3): 123,35 Hz, Dämpfungsfaktor −0,11 ± 0,01; 123,09 Hz, −0,21 ± 0,01. Frei (Fall 1): 123,49 Hz −0,68; Fall (4): keine Komponente. Fall (7) ohne 123,09 Hz, Fall (8) ohne 123,35 Hz | C♭3 | [wörtlich] (Seite als Bild); Einheit auf der Seite nicht genannt, s⁻¹ aus dem Zusammenhang |
| H6 | aus H5 | — | T60 = 6,91/|δ|: Restkomponenten **33 s** (0,21) und **63 s** (0,11); Saite 31 frei **10 s** (0,68) | C♭3 | [eigene Rechnung]; Einheit s⁻¹ angenommen |
| H7 | S. Canton, M. Overlach, „Muffling“, composingforharp.com, `abrufe/composingforharp_muffling.pdf` | S. 1 | „Harp strings resonate and fade naturally unless they are muffled. Muffling is a deliberate action and takes time!“ — „Without specific directions from the composer, harpists will muffle or let the strings vibrate, depending on their own taste and opinion.“ — „Harpists will muffle staccato notes automatically“ — „The muffled string(s) stops sounding. Be aware that their resonance can live on elsewhere on the harp!“ — „Muffling single strings takes time and requires precision“ | — | [wörtlich] |
| H8 | A. Hugill, *The Orchestra: A User's Manual*, Harfe, Hand-Techniken, `abrufe/hugill_harp_techniques.html` | Zeile „damping“ | „stopping the string vibration with the flesh of the hand“ (Fr. *sons étouffés*) — „When this is not specified, it is assumed that the note will die away naturally. … It is possible to damp some notes in a chord but allow others to ring on.“ | — | [wörtlich] |
| H9 | Music Mark, *A Common Approach*, Harfe B4, `abrufe/musicmark_harp_b4.html` | Text | „Damp where required and practise playing with a flat palm and étouffez thumbs“; „how the flat of the hand makes contact with the strings in order to muffle“ | — | [wörtlich] |
| H10 | D. Chadefaux, Diss. „Musician / instrument interaction: the case of the concert harp“, UPMC 2012, `abrufe/Chadefaux_2012_InteractionMusicienHarpe_These.pdf` | S. 3, S. 52 | Kontrolle des Spielers beschränkt sich auf den Zupf, „à laquelle vient éventuellement s'ajouter l'étouffement de la note“; Messprotokoll: Töne achtmal, „damping the vibration between each“ — **keine Zeit** | — | [wörtlich] (Textebene) |

**Gesucht und nicht gefunden:** Zeit bis −60 dB der gezupften Saite allein beim *étouffé*; wie viele Saiten die Handfläche
erfasst (als Zahl). Suchwege: Netz „harp étouffé damping … measurement“, „harp technique damping bass strings … laissez vibrer“,
HAL-Suche Chadefaux (Dissertation, 5 Seiten ohne Textebene, nicht mit OCR durchsucht); lokal Le Carrou 2009, Chadefaux u. a.
2012 (Begriffe damp, decay, harpist, felt, étouff, palm, mute).

**Antwort:** Die Harfenistin stoppt mit Fingern oder flacher Hand; ohne Anweisung klingt eine Note in der Regel aus, kurze
Noten dämpft sie von sich aus, sonst nach Geschmack — und gemessen (Le Carrou 2009) fällt der Pegel am Boden beim Stoppen
nur der gezupften Saite in ≲ 0,1 s um ≈ 6 dB und bleibt dann über Sekunden 10–26 dB darunter, weil die tieferen Saiten
(Teiltöne der Saiten 38 und 42) mitschwingen; erst wenn alle fünf beteiligten Saiten gestoppt sind, fällt er ≥ 24 dB in
weniger als 1 s.

---

## 4. Die mitschwingenden Saiten am Notenende

| Nr. | Quelle | Stelle | Angabe | Instrument | Marke |
|---|---|---|---|---|---|
| M1 | Le Carrou u. a. 2009 | H5/H6 | Restkomponenten nach dem Stoppen der gezupften Saite: T60 ≈ 33 s und ≈ 63 s, getragen von Saite 38 (C♭2, 2. Teilton) und Saite 42 (F♭1, 3. Teilton) | Harfe | [wörtlich] + [eigene Rechnung] |
| M2 | Canton & Overlach | H7 | „their resonance can live on elsewhere on the harp!“ | Harfe | [wörtlich] |
| M3 | Law, PDF-S. 5 | §1.2 | ungespielte, nicht gedämpfte Register schwingen mit („beautiful sympathetic vibrations“) | Cembalo | [wörtlich] |
| M4 | Välimäki u. a. 2004, S. 939 | C4 | Stücke hinter dem Steg und 4′-Oberoktave ohne Dämpfer klingen nach | Cembalo | [wörtlich] |
| M5 | Wilke (Lute-Liste) | G8 | ohne Abdämpfen der Bässe „a muddy campanella mess“; wie oft gedämpft wurde, „does not prove how regularly“ | Laute | [wörtlich] (Forum) |

**Gesucht und nicht gefunden:** gemessene Nachklangzeiten ungedämpfter leerer Saiten nach einer kurzen Note an Gitarre,
Laute, Oud; Regeln, wann Gitarristen leere Bässe dämpfen (Lehrwerke nicht erreicht). Die Zahlen aus S227
(`2026-11-30_S227_freie_saiten.txt`: Gitarre 5,3 s, Harfe 7,8 s) sind LumiViz-Rechnungen, kein Beleg von außen.

**Antwort:** Gemessen ist nur die Harfe: dort bleiben die Moden der mitschwingenden tieferen Saiten nach dem Stoppen mit
T60 von 30–60 s am Boden; Spieler dämpfen sie, wenn die Musik es verlangt (Staccato, Zeichen *étouffez*), sonst nicht —
NF1 a (die freien Saiten klingen aus) widerspricht keiner gefundenen Quelle.

---

## 5. Modelle von Finger und Filz

| Nr. | Quelle | Stelle | Modell und Werte | Marke |
|---|---|---|---|---|
| F1 | Chadefaux 2012 (Diss.) | S. 96, Gl. (7.6)–(7.9) | Finger als Feder k_f und Dämpfer c_f in Reihe zur Saite: k_f(δu) = k_f^a δu, c_f(δu) = c_f^a e^{c_f^b δu} (Modell LE, als beste Wahl bezeichnet) | [wörtlich] (Seite als Bild) |
| F2 | dto. | S. 103, Tab. 7.1 | Harfenistinnen P1–P8: k_f^a = 294–1785 N·m⁻², **c_f^a = 351–1867 N·s·m⁻¹**, c_f^b = 6–216 m⁻¹; Roboterfinger (Silikon) k_f^a 311–350 N·m⁻², c_f^a 675–1093 N·s·m⁻¹ | [wörtlich] (Seite als Bild) |
| F3 | Chadefaux 2012 | S. 12 | Wellenwiderstand der Bezugssaite (Saite 30 der Harfe) „Zcref = 0.80 kg/s“ | [wörtlich] (Textebene) |
| F4 | aus F2, F3 | — | c_f^a / Z0 ≈ 440–2300: der zupfende Finger ist gegenüber der Saite ein **sehr steifer** Dämpfer (vgl. GZ11 a mit R/Z0 = 100–370) | [eigene Rechnung] |
| F5 | Perng 2012 (lokal) | S. 127, Gl. (5.5) | „f(t) = −k_spring x − R_damp v“ (Polster am Sattel); Werte nicht genannt (schon in S202) | [wörtlich] |
| F6 | S. Bilbao, A. Torin, „Numerical Simulation of String/Barrier Collisions: The Fretboard“, DAFx-14, `abrufe/Bilbao_Torin_2014_StringBarrierFretboard_DAFx14.pdf` | S. 3, S. 7 | greifender Finger als Masse mit Kollision nach Hunt & Crossley (K_f, α_f, Verlust β_f); Beispiel: „the finger is of mass 5 × 10−3 kg, and approaches the string with velocity 3 m/s“; K_f, β_f im gelesenen Text ohne Zahl | [wörtlich] (Textebene) |
| F7 | S. Bilbao u. a., „Real-Time Guitar Synthesis“, DAFx-24, `abrufe/Bilbao_etal_2024_RealTimeGuitarSynthesis_DAFx24.pdf` | S. 3 | Finger: Masse M_FG, Kraft K_FG[u − w]^α; im gelesenen Text **ohne Verlust** am Finger | [wörtlich] (Textebene) |
| F8 | Pakarinen 2005 | S. 1, S. 4 | Finger als WD-Widerstand am Punkt; Werte normiert | [wörtlich] |
| F9 | Laurson 2001 / Välimäki 2004 | G2, C3 | Synthesen ohne Dämpfer in der Schleife: Schleifenverstärkung in ≈ 10 ms auf null (Gitarre); „ripply loss filter“ für den Filz (Cembalo) | [wörtlich] |

**Abweichung, ausdrücklich:** F1/F2 beschreiben den **zupfenden** Finger während des Haftens (Eindrückung in Zupfrichtung),
nicht einen ruhig aufgelegten, dämpfenden Finger. Ob die Werte für das Abdämpfen gelten, sagt die Quelle nicht.

**Gesucht und nicht gefunden:** Widerstand, Feder und Ort eines Cembalofilzes oder einer dämpfenden Hand in N·s/m und N/m;
gemessene Kontaktgrößen eines Klavierdämpfers (Suche „piano damper modelling felt string contact stiffness damping coefficient
measured“ ohne Treffer mit Zahlen).

**Antwort:** Mit Einheit belegt sind nur der zupfende Finger an der Harfe (c_f ≈ 0,35–1,9 kN·s/m, Feder k_f^a·δu) und die
Masse eines greifenden Fingers in einer Simulation (5 g); für Filz und dämpfende Hand gibt es in den erreichten Quellen nur die
Modellform (Feder + Dämpfer am Punkt), keine Werte.

---

## 6. Ladeliste freier Aufnahmen (nichts geladen)

| Sammlung | Inhalt | Lizenz | Datei / Ort | Größe | wozu |
|---|---|---|---|---|---|
| VCSL, `Chordophones/Zithers/Harpsichord, English/Releases/Normal/` | 28 Dateien `ZuckermannKitHarpsi_Normal_Rel_<Taste>_rr1.wav` | CC0 (laut S195; im Baum nicht nachgelesen) | github.com/sgossner/VCSL | 0,11–0,56 MB je Datei (A#0 0,56 MB; C2 0,11 MB) | Ausklang nach dem Loslassen je Lage; Teiltöne getrennt |
| VCSL, `…/Harpsichord, English/Releases/Lute/` | 26 Dateien | wie oben | wie oben | nicht einzeln gelistet | Lautenzug + Loslassen |
| VCSL, `…/Harpsichord, Flemish/Releases/High` und `/Low` | 26 + 28 | wie oben | wie oben | – | zweites Instrument |
| VCSL, `…/Harpsichord, French/Releases`, `…/Italian/Releases/stop1`, `…/Unk/Releases` | 28 / 31 / 61 | wie oben | wie oben | – | drei weitere Instrumente |

Ob die Dateien `Rel` nur das Geräusch nach dem Ausklingen oder das Abdämpfen eines klingenden Tons enthalten, ist **nicht
geprüft** (nur Dateinamen gelesen). Für Gitarre, Laute, Oud und Harfe wurde in VCSL keine Datei mit Hinweis auf Dämpfen
(rel, damp, mute, stacc, stop, short) gefunden (`vcsl_liste.py`). Andere Sammlungen mit abgedämpften Einzeltönen: **nicht
gefunden** (nicht gezielt gesucht über VCSL hinaus; S195/S202 führen weitere Sammlungen).

---

## 7. Die fünf Zeiten — was sich ersetzen lässt

| Zeit heute | ersetzbar? | durch | Belegkraft |
|---|---|---|---|
| Cembalo 60 ms | **nein** | — keine gemessene Zeit; „ceases in a fraction of a second“ (C1), „immediately“ (C9) widersprechen 60 ms nicht | qualitativ [wörtlich] |
| Harfe 150 ms | **nein, als Zahl** | — für die gezupfte Saite allein ist keine Zeit gemessen; am Boden fällt der Pegel beim Stoppen einer Saite in ≲ 0,1 s um ≈ 6 dB, bei fünf gestoppten Saiten ≥ 24 dB in 0,7–0,9 s (H3, H4) | [abgelesen] |
| Gitarre 80 ms | **nein** | — Synthese: ≈ 10 ms bis null vor einem neuen Zupf (G2, keine Messung); leichte Berührung aus S134: 83–182 ms bis −60 dB | [wörtlich] / [eigene Rechnung] |
| Laute 80 ms | **nein** | — keine Quelle | — |
| Oud 80 ms | **nein** | — keine Quelle | — |

**Abfall gleich für alle Teiltöne?** **Widerlegt** für die Instrumente, zu denen etwas gefunden wurde:

- Cembalo: der Filz dämpft die Teiltöne mit Knoten an seiner Stelle nicht, die hohen Teiltöne der Basssaiten nur
  unvollständig (Välimäki u. a. 2004, S. 945 und S. 939) `[wörtlich]`.
- Gitarre: eine dämpfende Hand nimmt höhere Teiltöne schneller (Laurson u. a. 2001, S. 47 und Abb. 8: 3. Teilton
  ≈ 160 dB/s gegen ≈ 15 dB/s beim 1. und 2.) `[wörtlich]` / `[abgelesen]` — gemessen am Pizzicato (dämpfen während des Tons),
  nicht am Notenende.
- Harfe: keine Teiltonangabe gefunden.

`[eigene Einschätzung]` Dass ein Dämpfer am Punkt nicht alle Teiltöne gleich nimmt, ergibt auch die Rechnung zu GZ11 a in S202
(§3.3, Zusatzdämpfung unter f_c ∝ ω²); die gefundenen Quellen bestätigen die Richtung, liefern aber keine Zahl für das
Notenende.

---

## 8. Offen und was die LumiViz-Sitzung selbst prüfen muss

**Verlangt, nicht geliefert:** Ausklang des Cembalos als Zahl je Lage; Verzug Loslassen–Aufsetzen; Ton beim Vorbeigang des
Kiels; Andruck des Filzes; Zeiten für Gitarre/Laute/Oud (Finger heben, Hand auflegen, *étouffé*/*apagado*) und was an der leeren
Saite bleibt; Zeit der gezupften Harfensaite allein; Nachklangzeiten freier Saiten an Gitarre, Laute, Oud; Werte für Filz oder
dämpfende Hand in N·s/m.

**Selbst nachprüfen:**

1. Le Carrou 2009, Tab. II: Einheit der Dämpfungsfaktoren (s⁻¹ angenommen) im Methodenteil (S. 12–17) nachlesen; davon hängen
   T60 = 33 s / 63 s ab.
2. Le Carrou 2009, Abb. 2: Werte H3/H4 sind von einer linearen Achse abgelesen; unter ≈ −25 dB ist nichts lesbar.
3. Laurson 2001, Abb. 8: welcher Ton und welche Saite — die Seite sagt es nicht.
4. VCSL `Releases`: zuerst eine Datei je Lage anhören oder ansehen, ob sie einen klingenden Ton abdämpft; erst dann taugen sie
   zur Messung der 60 ms.
5. Law, Voicing-Artikel: Zeitschrift, Jahr und Verhältnis zu `Law_2008_HarpsichordRegulation_HFP13-1.pdf` (Teil I) klären;
   die Streifenbreite „fin.“ ist in der Datei unleserlich.
6. `abrufe/Erkut_etal_2000_ParameterExtractionClassicalGuitar_AES108.pdf` ist **kein PDF**, sondern die HTML-Antwort der
   TKK-Adresse; der Name täuscht (nicht gelöscht, Regel).
7. Chadefaux 2012, Tab. 7.1: Einheit N·m⁻² für k_f^a folgt aus k_f = k_f^a δu; dass die Werte für einen dämpfenden Finger nicht
   gelten müssen, steht unter §5.

## Abgelegt

- `abrufe/` — 20 Rohabrufe, `INDEX.md` mit URL, Zeit, Größe, SHA-256 (`index_schreiben.py`).
- `seiten/` — Le Carrou 2009 S. 10 (130 dpi) und Ausschnitt Abb. 2 (3)/(4) (400 dpi); Laurson 2001 S. 10 (130 dpi).
- `vcsl_liste.py` — Liste der VCSL-Ordner und Dateinamen; `ausschnitt.py` — nicht benutzt (PIL fehlt), stattdessen
  `pdftoppm -x -y -W -H`.

Lokal gelesen (nicht neu abgelegt): Fletcher 2010 Kap. 8, Välimäki u. a. 2004, Penttinen 2006, Perng 2012, MacRitchie & Nuti
2015, Law 2008, Le Carrou u. a. 2009, Chadefaux u. a. 2012 — alle unter `…\cmake\quellen\gezupfte-saite\`.
