# Gegenprobe zu Bericht 54: Nocturne cis-Moll op. posth.

> **Datum:** 2026-12-21 (Session 302)  
> **Geprüft:** `../recherche/2026-12-21_S300_ballade_nocturne_tempo_werkbank.md` §5  
> **Skript:** `2026-12-21_S302_gegenprobe_nocturne.py <repo> <wav 11025 Hz mono> [cents] [falsch]` (rund 40 s je Aufnahme)  
> **Ergebnis:** Die Mittel T. 1–31 sind bestätigt. Die Folgerung „ab T. 33 eine andere Fassung“ ist **widerlegt**: alle
> drei spielen den Notentext von Benicke, das ganze Stück ist messbar.

## Verfahren

Unabhängig von den Skripten der Werkbank: Halbtonspektrum (Fenster 186 ms, Schritt 20 ms), dann die beste Folge von
Achteldauern (Viterbi über Zeit und Dauer) zu unseren Noten. Jeder Wechsel der Dauer kostet, an Fermaten fast nichts; ein
Achtel dauert wenigstens 0,14 s, die Folge kann also keinen Takt auf Zehntelsekunden zusammendrücken. Aufnahmen mit den
Stimmungen des Berichts (+10 / +10 / 0 Cent).

Prüfung an einer zweiten Größe (breitbandige Einsätze, ohne Noten): Die Grenzen T. 33, 43, 44, 45, 46 und 64 liegen bei Dumont
und Munteanu höchstens 0,1 s neben einem Einsatz. Bei Jonas (altes Rauschen) sind nur T. 33, 44, 45 und 46 so gestützt.

## Ist es dieselbe Musik ab T. 33?

Ja, aus vier Gründen:

1. **Einsatz-z an den erwarteten Tönen** in T. 33–43: 2,0 bis 8,1, im Mittel wie in T. 1–32.
2. **Kontrolle:** mit T. 33–43 um einen Tritonus falsch fällt die Gesamtsumme bei Dumont von 3246,7 auf 3031,6 und bei Jonas von
   2607,5 auf 2461,0, bei Munteanu von 3396,5 auf 3189,2; bei Dumont um einen Halbton falsch auf 3119,8.
3. **T. 46–63 folgen Takt für Takt** dem Druck (Einsatz-z 1,7 bis 8,3), mit den Läufen zu 18, 35, 11 und 13 Noten.
4. **Die Spielzeit geht auf:** kein Rest, kein gedehnter Takt außer an den Fermaten.

Der Grund des Irrtums ist die Notation, die Musik ist dieselbe: Die 3/4-Takte stehen in Vierteln, ein ganzer Takt dauert aber nur
1,0 s (Jonas, Dumont) bis 1,35 s (Munteanu). Gelesen als ♩ sind das 128–178, also rund das 2,5-Fache des Grundtempos. Die DTW der
Werkbank hatte mit „10–15 s für T. 33–43“ recht; verworfen wurde ein richtiges Ergebnis. Falsch war sie erst ab T. 46.

## Messung (♩/min in unserer Notation)

| Takte | Jonas 1946 | Dumont 2018 | Munteanu 2016 | Bericht 54 (J / D / M) | Urteil |
|---|---|---|---|---|---|
| 1–4 | 62,1 | 51,0 | 32,6 | 58,5 / 51,0 / 32,6 | bestätigt, Jonas 6 % höher |
| 5–15 | 66,9 | 60,6 | 57,3 | 67,1 / 60,2 / 57,2 | bestätigt |
| 16 | 88,2 | 69,0 | 54,8 | 87,9 / 75,0 / 57,3 | bestätigt (Dumont 8 % tiefer) |
| 17–20 | 69,8 | 60,5 | 55,0 | 69,8 / 60,9 / 55,1 | bestätigt |
| **5–20 (Grundtempo)** | **68,7** | **61,0** | **56,5** | — | Median **61** |
| 21–31 *poco più mosso* | 56,8 | 74,7 | 58,0 | 57,0 / 74,4 / 58,2 | bestätigt |
| 5–31 | 63,3 | 65,9 | 57,1 | 63,4 / 65,9 / 57,3 | bestätigt |
| 33–40 (3/4) | 173,1 | 177,8 | 128,1 | nicht bestimmt | neu |
| 41–42 *rallent.* | 120,0 | 140,6 | 98,4 | nicht bestimmt | neu |
| 43 bis A♯3 | 77,9 | 96,8 | 61,9 | nicht bestimmt | neu |
| 44 *Adagio* | 26,9 | 39,3 | 26,6 | nicht bestimmt | neu |
| 46–59 | 65,3 | 66,6 | 58,3 | nicht bestimmt | neu |
| 60 | 61,9 | 51,3 | 54,5 | nicht bestimmt | neu |
| 61 | 66,7 | 62,2 | 59,7 | nicht bestimmt | neu |
| 62 *rall.* | 46,7 | 51,5 | 52,2 | nicht bestimmt | neu |
| 63 | 31,9 | 32,0 | 32,6 | nicht bestimmt | neu, Jonas unsicher |

T. 5 und 6 einzeln: Jonas 47,8 / 76,4, Dumont 55,3 / 62,2, Munteanu 48,0 / 60,9. Der kurze T. 6 bei Dumont (alle Zählzeiten in 0,6 s)
war ein Fehler der Werkbank, wie sie selbst vermutet.

## Fermaten

| Ort | Jonas | Dumont | Munteanu | Befund |
|---|---|---|---|---|
| T. 16, A4 | — | — | — | nicht gedehnt: der Takt ist nicht langsamer als T. 15 und 17 (bei Munteanu 10 %) |
| T. 32, B♯4 bis T. 33 | nicht trennbar | 1,35 s | 1,38 s | unser Viertel dauert das 1,3-Fache des Grundtempos |
| T. 43, A♯3 bis T. 44 | 3,28 s | 2,50 s | 1,22 s | 3,8 / 2,5 / 1,1 Viertel des eigenen Grundtempos |
| T. 45, G♯6 bis zum Auftakt | 3,78 s | 5,76 s | 8,90 s | notiert drei Viertel |
| T. 64 | — | klingt bis über 15 s aus | wenigstens 7 s | Dauer nicht bestimmbar (Verklingen, kein nächster Einsatz) |

## Vorschlag für die Daten

Nach AG3 a / AG6 a: je Aufnahme das Verhältnis zum eigenen Grundtempo (T. 5–20), dann der Median; `(Anfang, Faktor)` ist ein Sprung,
`(Anfang, Faktor, 3)` eine Rampe mit q = 3, deren Mittel dem gemessenen gleicht.

**Grundtempo:** `NOCTURNE_CIS_TEMPO = 61` statt vorläufig 60 (Median von drei Aufnahmen, Spanne 56,5–68,7; keine gedruckte Zahl).

| Takt | `agogik` | Verhältnisse J / D / M | Belegkraft |
|---|---|---|---|
| 1 | `[(0, 0.835)]` | 0,90 / 0,84 / 0,58 | gemessen, Streuung groß |
| 5 | `[(0, 1.0)]` | Bezug | gemessen |
| 21 *poco più mosso* | `[(0, 1.03)]` | 0,83 / 1,23 / 1,03 | schwach: die Spieler sind uneins |
| 32 | `[(0, 1.0), (12, 0.75)]` | – / 0,72 / 0,78 | gemessen an zwei; T. 32.1–3 im Grundtempo ist Annahme |
| 33 | `[(0, 2.52)]` | 2,52 / 2,92 / 2,27 | gemessen, gut |
| 41 *rallent.* | `[(0, 2.52)]` | Anfang der Rampe | – |
| 43 | `[(0, 1.21, 3), (0, 1.13), (8, 0.39)]` | T. 41–42 gegen 33–40: 0,69 / 0,79 / 0,77; dann 1,13 / 1,59 / 1,10; Fermate 0,27 / 0,39 / 0,87 | gemessen, Fermate mit großer Streuung |
| 44 *Adagio* | `[(0, 0.47)]` | 0,39 / 0,65 / 0,47 | gemessen |
| 45 | `[(0, 0.51), (12, 1.0)]` | 0,69 / 0,51 / 0,36; Auftakt 0,78 / 1,14 / 0,92 | gemessen; *a tempo* schon am Auftakt ist Annahme |
| 60 *rallent.* | `[(8, 1.0)]` | Anfang der Rampe | – |
| 61 | `[(0, 0.74, 3), (0, 1.0)]` | T. 60 zweite Hälfte 0,93 / 0,76 / 0,88; T. 61 0,97 / 1,02 / 1,06 | gemessen, schwach (T. 58 ist im Lauf ebenso langsam) |
| 62 *rall.* | `[(0, 1.0)]` | Anfang der Rampe | – |
| 63 | `[(0, 0.65, 3), (0, 0.525)]` | T. 62 0,68 / 0,84 / 0,92; T. 63 0,46 / 0,53 / 0,58 | gemessen |
| 64 | `[(0, 0.78)]` | Tafel AG4 a, Dauer × 1,28 | nicht gemessen |

Die Endwerte 0,74 und 0,65 sind aus dem Mittel gerundet. Gerechnete Spielzeit mit dieser Spur: rund 4:01 bis zum Ende von T. 64. Die
Aufnahmen erreichen T. 64 nach 230 s (Jonas), 219 s (Dumont) und 264 s (Munteanu), der Vorschlag nach rund 236 s.

**Nicht in der Tabelle, weil im Druck kein Wort steht:** Die Wiederkehr T. 46–55 liegt in allen drei Aufnahmen über dem Grundtempo (1,06 /
1,17 / 1,13), T. 56–60 darunter (0,79 / 0,92 / 0,87).

## Zur Lesung unserer Daten

- **T. 17 bestätigt:** D5 (Auflösung) statt D♯5 — in allen drei Aufnahmen liegt D5 27–29 dB über D♯5. Der Vermerk `unsicher` kann weg.
- **T. 32:** gedruckt sind fünf Viertel im 4/4-Takt (B♯4 punktierte Viertel mit Fermate, C♯5 Achtel; links ebenso). Unsere Daten halbieren
  beide auf ein Viertel, der Vermerk dort nennt das. Gespielt dauern beide zusammen 1,35–1,38 s, also 1,4 Viertel des Grundtempos bei
  Dumont. Mit dem Faktor 0,75 stimmt die Dauer so oder so; die Lesung bleibt eine Frage der Notentreue, nicht des Klangs.

## Grenzen

- Drei Aufnahmen, davon eine alte (1946); die Mediane der stark streuenden Stellen (T. 1, 21, 43, 45) sind Wahl der mittleren Aufnahme.
- Einzelne Achtel sind auf rund ±0,05 s genau (Raster 20 ms, Stufen der Dauer 9 %); belastbar sind Takte und Abschnitte.
- Bei Jonas sind T. 1–4, 32, 43–44 und 62–64 am Rauschen unsicher.
- Nicht gehört, nur gemessen.
