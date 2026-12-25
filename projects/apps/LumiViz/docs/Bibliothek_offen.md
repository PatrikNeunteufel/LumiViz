# Offen für eine Hochschulbibliothek

> Angelegt S155 (2026-10-26). Patrik hat **bis Frühling 2027 keinen Hochschulzugang**; diese Liste sammelt für alle
> Bereiche von LumiViz, was nur über eine Bibliothek (Abo, Fernleihe, Besuch vor Ort) oder einen Kauf zu bekommen ist.
> Neue Einträge unten anhängen, mit Bereich und Anlass.
>
> **Prüfstand der Angaben:** Titel, Zeitschrift, Band, Seiten und DOI der Zeitschriftenartikel aus der Crossref-API
> (`api.crossref.org`, abgerufen S155, 2026-10-26); die Verlagsseiten (Links) folgen aus der DOI. Gelesen ist keiner
> dieser Artikel. Was ohne DOI dasteht, stammt aus den Agentenberichten und ist am Katalog zu prüfen.
> Ablage nach dem Beschaffen: Quellen zur Modellierung unter `…\cmake\quellen\<thema>\` (außerhalb des Repos, seit
> S182; Index `archiv/Index_quellen.md`).

## Wie prüfen

- **J. Acoust. Soc. Am. (JASA)** liegt bei AIP Publishing (`pubs.aip.org`), nicht bei Wiley. Im Katalog der Bibliothek
  nach „Journal of the Acoustical Society of America“ suchen; ist JASA im Abo, sind alle JASA-Artikel unten auf einmal
  frei („Access through your institution“ auf der Verlagsseite).
- Bücher und Tagungsbände über den Katalog bzw. Fernleihe.
- Kein Einzelkauf, solange ein Bibliothekszugang absehbar ist; muss es früher sein, zuerst Weinreich 1977 und
  Hundley 1978.

## Vorrang (S155, nach SQ2 a)

Nach SQ2 a haben Verstimmung, γ, δ und `highDecay` schon Grenzen aus Quellen. **Offen ohne Quelle sind nur `decay`,
`lateDecay` (zwei Stufen je Taste an einem Flügel) und u (ungleicher Stoß).** Danach richtet sich der Vorrang:

1. **Hundley, Benioff, Martin 1978** — der Titel nennt genau das Fehlende (mehrstufiges Abklingen); einziger Kauf, der
   sich vor einem Bibliothekszugang lohnen könnte.
2. **Martin 1947** — Abklingraten über die Tastatur; ergänzt 1.
3. **Weinreich 1977** — Mechanismus, Zahlen nur an wenigen Tönen zu erwarten; die KTH-Vorlesung deckt das Qualitative.
4. **Askenfelt & Jansson III** — einzige Aussicht auf eine Messung zu u.
5. Alles Übrige nur bei Bibliothekszugang (Kirk, Chaigne & Askenfelt II, Conklin, Capleton: die Größen sind schon belegt).

**Bis die Dokumente da sind:** nichts wartet darauf. Gesetzt wird nach SQ2 a mit Faktor 3 bzw. 0…1 für `decay`,
`lateDecay` und u, im Bericht als „ohne Quelle“ benannt. Kommt eine Quelle, werden ihre Zahlen nachgelesen, die Grenzen
in `modellierung/hammer-saite/grenzen.md` und im Konzept nachgetragen und die gesetzten Werte dagegen geprüft — neu
gesetzt wird nur, wo einer außerhalb liegt (Kipppunkt von SQ2 a).

**Spur für später (ungeprüft):** In den Graphen von Connected Papers um Martin 1947 und Kirk 1959 (Screenshots Patrik,
S155) stehen außerdem Schuck & Young 1943 („Observations on the Vibrations of Piano Strings“), Railsback 1938, Young
1952, Fletcher 1962 und 1964, Suzuki 1990, Hall 1986–1988, Cartling 2005, Lattard 1993, Giordano 2015, Hinrichsen 2012.
Nicht gesucht, ob frei; Connected Papers braucht dafür keine Suchen — die Nummer im Link ist die von Semantic Scholar,
deren Schnittstelle (`api.semanticscholar.org/graph/v1/paper/<nummer>/citations|references`) frei abfragbar ist.

## Modellierung — Hammer-Saite (Anlass: S155, SQ1 a, Grenzen beim Setzen)

Recherchen dazu: `modellierung/hammer-saite/recherche/2026-10-25_S153_zweite_polarisation.md` und
`…/2026-10-26_S155_bereich_*.md`.

| Vorrang | Quelle | Verlagsseite | Wofür (Größe in `HammerString`) | Stand |
|---|---|---|---|---|
| 3 | G. Weinreich, „Coupled piano strings“, JASA 62, 1474–1484 (1977) | [10.1121/1.381677](https://doi.org/10.1121/1.381677) | `lateDecay`, Verstimmung, γ/δ, Stoß | Bezahlschranke |
| 1 | Hundley, Benioff, Martin, „Factors contributing to the multiple rate of piano tone decay“, JASA 64, 1303–1309 (1978) | [10.1121/1.382116](https://doi.org/10.1121/1.382116) | `decay`, `lateDecay` | Bezahlschranke |
| 2 | Martin, „Decay Rates of Piano Tones“, JASA 19, 535–541 (1947) | [10.1121/1.1916516](https://doi.org/10.1121/1.1916516) | `decay`, `lateDecay` | Bezahlschranke |
| 5 | Kirk, „Tuning Preferences for Piano Unison Groups“, JASA 31 (1959) | [Artikel S. 1644](https://pubs.aip.org/jasa/article/31/12/1644/600354/Tuning-Preferences-for-Piano-Unison-Groups); Crossref nennt dazu [10.1121/1.1930231](https://doi.org/10.1121/1.1930231) mit S. 1565 (vermutlich der Tagungsauszug) | Verstimmung im Chor | nur Abstract gesehen |
| 5 | Chaigne, Askenfelt, „Numerical simulations of piano strings. II. Comparisons with measurements …“, JASA 95, 1631–1640 (1994) | [10.1121/1.408549](https://doi.org/10.1121/1.408549) | `highDecay` (b1, b3 für C2/C4/C7) | Bezahlschranke; Teil I ([10.1121/1.408459](https://doi.org/10.1121/1.408459)) liegt lokal als Kopie einer Kursseite |
| 5 | Askenfelt, Jansson, „From touch to string vibrations. I: Timing in the grand piano action“, JASA 88, 52–63 (1990) | [10.1121/1.399933](https://doi.org/10.1121/1.399933) | Stoß je Saite | Bezahlschranke |
| 5 | Askenfelt, Jansson, „… II: The motion of the key and hammer“, JASA 90, 2383–2393 (1991) | [10.1121/1.402043](https://doi.org/10.1121/1.402043) | Stoß je Saite | Bezahlschranke |
| 4 | Askenfelt, Jansson, „… III: String motion and spectra“, JASA 93, 2181–2196 (1993) | [10.1121/1.406680](https://doi.org/10.1121/1.406680) | Stoß je Saite | Bezahlschranke |
| 5 | Conklin, „Design and tone in the mechanoacoustic piano. Part I. Piano hammers and tonal effects“, JASA 99, 3286–3296 (1996) | [10.1121/1.414947](https://doi.org/10.1121/1.414947) | Stoß, Hammer | Bezahlschranke |
| 5 | Conklin, „… Part II. Piano structure“, JASA 100, 695–708 (1996) | [10.1121/1.416233](https://doi.org/10.1121/1.416233) | Boden | Bezahlschranke |
| 5 | Conklin, „… Part III. Piano strings and scale design“, JASA 100, 1286–1298 (1996) | [10.1121/1.416017](https://doi.org/10.1121/1.416017) | Saiten | Bezahlschranke |
| 5 | Capleton, „False beats in coupled piano string unisons“, JASA 115, 885–892 (2004) | [10.1121/1.1636461](https://doi.org/10.1121/1.1636461) | Verstimmung | ein Agent zitiert S. 888 — Zugang ungeprüft |
| 5 | Mori, Kishi, Nakamura, ICA 2004 (Kyoto); Naganuma, Nakamura, ISMA 2004 (Nara) | — (online nicht gefunden) | γ, δ an E1 | japanische Tagungsbände |
| 5 | Tanaka, Mizutani, Nagai 1996 (ASA-Tagung) | — (keine DOI gefunden) | γ, δ | nur Abstract |
| 5 | Valette, Cuesta 1993 (Buch, Titel ungeprüft: *Mécanique de la corde vibrante*) | — | `highDecay` | nicht online |
| 5 | Fletcher, Rossing, *The Physics of Musical Instruments*, Kap. 12 | — | alle | Buch |
| 5 | Capleton, *The Physics of Piano Unisons* (Buch, Titel nur aus einer Händlerangabe) | — | Verstimmung | Buch |

## Modellierung — Hammerfilz, Helligkeit je Stärke (Anlass: S187, HS-4 a)

Recherche: `modellierung/hammer-saite/recherche/2026-11-11_S187_helligkeit_je_staerke.md` (§ Reichweite). Angaben aus dem
Agentenbericht, **ohne DOI geprüft** — am Katalog prüfen. Wofür: ein Filzgesetz, das im Diskant mit der Stärke heller wird
und den leisen Anschlag laut genug lässt (Befund `hammer-saite/2026-11-10_S186_befund_leiser_anschlag_diskant.md` §9).

| Vorrang | Quelle | Wofür | Stand |
|---|---|---|---|
| 1 | Stulov, „Experimental and computational studies of piano hammers“, Acta Acustica 91, 1086–1097 (2005) | Herkunft des Satzes je Taste, Messverfahren, Geschwindigkeiten | Bezahlschranke |
| 1 | Giordano & Winans, „Piano hammers and their force compression characteristics: does a power law make sense?“, JASA (2000) | Filzgesetz je Belastungsrate | Bezahlschranke |
| 2 | Russell & Rossing, „Testing the nonlinearity of piano hammers using residual shock spectra“, Acta Acustica (1998) | Spektren je Stärke (online nur Abbildung C6 pp/ff) | Bezahlschranke |
| 2 | Hall & Askenfelt, „Piano string excitation V: Spectra for real hammers and strings“, JASA (1988); Hall, „… VI: Nonlinear modeling“, JASA (1992) | Spektren je Stärke, Kontakt | Bezahlschranke |
| 3 | Giordano & Millis, Stulov 1995/2004/2008, Birkett 2013, Vyasarayani, Birkett & McPhee 2009 | Filz, Stiel | Bezahlschranke bzw. gesperrt |

## Modellierung — Durchschlagende Zunge, Maße je Ton (Anlass: S190, 34j-4)

Recherche: `modellierung/zunge/recherche/2026-11-11_S190_*.md`, Auswertung
`modellierung/zunge/2026-11-11_S190_quellenlage_34j-4.md`. Angaben aus den Agentenberichten und aus `zunge/ic/quellen.md`,
**Titel der Bücher am Katalog prüfen**. Wofür: eine Maßtabelle der Zungen je Ton gibt es öffentlich für kein Instrument
der Klasse 10; die Vorgaben je Taste (34j-5) stützen sich auf wenige Ankerpunkte.

| Vorrang | Quelle | Wofür | Stand |
|---|---|---|---|
| 1 | Richter, G.: *Akustische Probleme bei Akkordeons und Mundharmonikas*, Teil 1 und 2 (Schmülling, 1985) | Zungenmaße, Kanzellen (Kap. 5.3 nach Pomberger u. a. 2021), Aufbiegung, Druck — nach zwei Berichten die ergiebigste Quelle | nur gedruckt |
| 1 | Ricot, Caussé, Misdariis: „Aerodynamic excitation and sound production of blown-closed free reeds without acoustic coupling: The example of the accordion reed“, JASA 117(4), 2279–2290 (2005), DOI 10.1121/1.1852546 | Anregung und Abstrahlung der Akkordeonzunge, Maße des Versuchs | Bezahlschranke; HAL ohne Volltext bzw. gesperrt |
| 1 | Adachi u. a.: „Time-domain simulation of harmonica pitch bending and overblowing“, JASA 159(5), 4191–4203 (2026), DOI 10.1121/10.0043784 | Parametersatz der Mundharmonika, Zungenpaar | Bezahlschranke, kein Preprint gefunden |
| 2 | Llanos-Vázquez, Elejalde-García, Macho-Stadler u. a., Acta Acustica united with Acustica 100 (2014) 375–384; Dissertation Llanos Vázquez (UPV/EHU 2015, Repositorium ADDI) | Akkordeonzungen: Einschwingen, beschwerte Zungen, weitere Töne | Bezahlschranke; Dissertation beim Abruf 404 |
| 2 | Koopman & Cottingham, Reed Organ Society Bulletin 15 (3–4), 17–23 (1997) | Schwelle und Amplitude über Druck an Harmoniumzungen (Primärquelle zu „about 0.2 kPa“) | nicht online |
| 2 | St. Hilaire, Wilson, Beavers: „Aerodynamic excitation of the harmonium reed“, J. Fluid Mech. 49, 803–816 (1971), DOI 10.1017/s0022112071002374 | Schwelle, Trägheit der Anströmung | Bezahlschranke |
| 2 | Milne, H. F.: *The Reed Organ: Its Design and Construction* (1930) | Zungen- und Zellenmaße je Fußlage, Winddruck (archive.org nur Ausleihe, OCR verstümmelt — S. 27–45, 138–149) | Buch |
| 3 | Johnston, Acoustics Australia 15, 69–75 (1987); Braasch & Ahrens 2000; Tonon 2009; Millot 1999 (Dissertation), Millot 2001; Gellerman, *The American Reed Organ*; Benetoux, *The Ins and the Outs of the Accordion* (2002) | Mundharmonika-Bend, Harmonium, Akkordeonbau | nicht erreicht bzw. Buch |

## Modellierung — Harfe, ganze Harfe und gotische Harfe (Anlass: S227, Werkbank Auftrag 36)

Titel, Band, Seiten und DOI aus der Crossref-API (S227, 2026-11-30); frei nach HAL-API und OpenAlex nicht zu finden, nicht gelesen.

| Vorrang | Quelle | Wofür | Stand |
|---|---|---|---|
| 2 | Chomette & Le Carrou: „Operational modal analysis applied to the concert harp“, Mech. Syst. Signal Process. 56–57, 81–91 (2015), DOI 10.1016/j.ymssp.2014.10.011 | Moden der ganzen, gespielten Harfe (KQ70 a) | Bezahlschranke; HAL hal-01460002 nur Eintrag ohne Datei |
| 3 | Daltrop u. a.: „Vibroacoustic characteristics of a gothic harp“, JASA 131(1), 837–843 (2012), DOI 10.1121/1.3651223 | Kasten und Luft einer Harfe, FE-Vergleich | Bezahlschranke |
