# Gegenprobe zu Bericht 54: Tempo der Ballade Op. 23

> **Datum:** 2026-12-21 (S302)  
> **Geprüft:** `../recherche/2026-12-21_S300_ballade_nocturne_tempo_werkbank.md`, Abschnitt Ballade  
> **Messung:** `2026-12-21_S302_gegenprobe_ballade.py`, Mittel mit `2026-12-21_S302_gegenprobe_ballade_auswertung.py`  
> **Stand:** gemessen und an den Ausgaben gelesen; am Loop ist nichts geändert, angehört ist nichts

## Ergebnis

- **Bestätigt:** *Moderato* T. 8–30 bei Cortot 122, Moiseiwitsch 122, Hambourg 181 ♩/min. Hambourg ist kein Zuordnungsfehler.
- **Bestätigt:** Keine der drei gelesenen Ausgaben trägt eine Metronomzahl. Jetzt sind alle Seiten der Ballade gelesen.
- **Zu berichtigen:** Das laufende *Presto* ist schneller als im Bericht. T. 209–239 liegen bei 273 / 293 / 297 ♩/min; die
  249,5–262 des Berichts sind das Mittel einschließlich T. 208 und der Läufe T. 240–251, die alle drei langsamer spielen.
- **Zu berichtigen:** *Largo* 57 / 55–60 / 93 statt 52 / 52 / 79. Der Bericht zählt bei Cortot ab 0,18 s, die Musik beginnt bei 3,1 s.
- **Nicht zu gebrauchen:** die Takttempi des Berichts. Seine DTW drückt Takte zusammen (T. 240–243, T. 1).

## Verfahren

Halbton-Spektrum (20 ms Schritt, 200 ms Fenster) gegen eine Schablone je Sechzehntel aus `asset/loop/ballade_op23.py`, dazu der
Anstieg in den Bändern der neu angeschlagenen Noten. Viterbi über Viertel, Tempostufe (22–620 ♩/min, 7 % je Stufe) und Zeit; ein
Tempowechsel von Viertel zu Viertel kostet. Seite 1 beginnt bei T. 1 mit offenem Ende, Seite 2 beginnt offen und endet bei T. 264.
Mit der Werkbank gemeinsam sind nur die Aufnahmen und die Notendaten.

Die Güte ist die mittlere Korrelation von Spektrum und Schablone. Sie liegt im *Moderato* bei 0,51 / 0,47 / 0,41, in den Läufen bei
0,2–0,4. Wo Noten und Aufnahme sicher nicht zusammengehören (Hambourg, Ende von Seite 1), fällt sie auf 0. **Grenzen:** Die Mittel
über mehrere Takte tragen; ein einzelner Takt ist auf etwa ±10 % ein Anhalt (geschätzt, nicht geeicht). Die Geschwindigkeit der
Überspielung ist nicht korrigiert.

## Mittel je Abschnitt (♩/min)

C = Cortot 1933, M = Moiseiwitsch 1939, H = Hambourg o. J.; in Klammern der Bericht.

| Takte | C | M | H | Median | Urteil |
|---|---|---|---|---|---|
| 1–7 *Largo* | 57,1 (52,3) | 54,6–59,9 (51,9) | 93,3 (78,9) | 57 | berichtigt; bei M ist der Beginn der Musik unsicher (1,1 oder 3,8 s) |
| 8–30 *Moderato* | 122,4 (122,0) | 122,1 (123,6) | 180,5 (182,4) | 122 | bestätigt |
| 31.4–35 *ritenuto*, Kadenz | 101 | 104 | 139 | 104 | trägt |
| 36–39 | 178,7 | 137,4 | 260,9 | 179 | trägt; alle drei beschleunigen (T. 36 130 / 98 / 222, T. 39 228 / 190 / 290) |
| 40–44 *agitato* | 240 (239) | 248 (262) | 299 (293) | 248 | bestätigt |
| 45–62 *sempre più mosso* | 303 (300) | 300 (291) | 327 (328) | 302 | bestätigt |
| 63–64 *calando* | 206 | 181 | 192 | 191 | trägt |
| 65–67.5 *smorz., ritenuto* | 144 | 113 | 138 | 138 | trägt; T. 67 110 / 89 / 100 |
| 68–91 *meno mosso* | 147,9 (148,0) | 193,1 (194,0) | 187,3 (188,2) | 187 | bestätigt; C und H ab T. 81 langsamer |
| 92–93 *rallent.* | 125 | 85 | 122 | 122 | trägt; T. 93 108 / 63 / 103 |
| 94–104 *a tempo* | 145 | — | 194 | 170 | nur zwei Aufnahmen; M hat hier den Seitenwechsel |
| 105.4–105.6 (*rit.* bei Scholtz, Schirmer) | 97 | 153 | 173 | 153 | Anhalt, drei Viertel |
| 106–123 (*ff*, A-Dur) | 211 | 214 | 241 | 214 | trägt; der Bericht mischt es mit T. 94–105 |
| 126–135 *sempre più animato* | 328 (360) | 372 (423) | 432 (—) | 350 aus C, M | H am Seitenanfang, nicht belastbar |
| 136–137 *più vivo* | 319 | 232 | 235 | — | T. 136 321 / 305 / 391, T. 137 fällt bei M und H; kein schnelleres Tempo |
| 138–162 *scherzando* | 307 | 322 | 310 | 310 | trägt; ab T. 158 *leggieramente* kein anderes Tempo |
| 165 | 212 | 247 | 228 | 228 | Anhalt, ein Takt |
| 166–190 (*ff*, Es-Dur) | 170 (169,5) | 224 (223,7) | 255 (252) | 224 | bestätigt; die Spanne ist groß |
| 191 *riten.* | 180 | 173 | — | 176 | H fehlerhaft (T. 191–192 bei 500–600) |
| 192–193 *rallent.* | 113 | 97 | — | 105 | T. 193 84 / 73 |
| 194–205 *meno mosso* | 141 (138) | 149 (153) | 173 (175) | 149 | bestätigt; 194–200 131, 201–204 221 |
| 206 *appassionato* | 122 | 151 | 196 | 151 | Anhalt, ein Takt |
| 207 *poco ritenuto* | 106 | 90 | 110 | 106 | trägt |
| 208–251 *Presto* gesamt | 241,9 (249,5) | 265,7 (258,6) | 281,2 (262,0) | 266 | C und M im Rahmen, H berichtigt |
| 209–239 | 272,5 | 293,1 | 297,1 | 293 | **das Tempo des *Presto*** |
| 240–250.2 (Läufe) | — | — | — | 246 | aus 240–243 (247 / 258 / 282) und 244–250 (194 / 239 / 263) |

**Schluss (Median je Strecke):** 250.3–251 144; 252.1–252.2 80; 252.3–253.2 61; 253.3–253.4 79; 254–255 130; 256.1–256.2 69;
256.3–257.2 51; 257.3–258.2 53–62; 258.3–258.4 90; 259 197; 260–261 282; 262 174; 263 124. Die Güte ist hier mit 0,1–0,4 gering, die drei
Aufnahmen stimmen aber überein. Die Dauer der Schlussfermate T. 264 bleibt **unbestimmt**: Das Ende der Platte ist vom Ausklang nicht zu trennen.

## Notenausgaben

Gerendert mit 110 dpi, alle Seiten der Ballade angesehen: Wessel PDF-S. 202–213, Scholtz PDF-S. 7–20, Schirmer PDF-S. 13–27. Nirgends eine Zahl.
Was sie gegen unsere Daten zeigen:

- ***ritenuto* T. 31:** Alle drei drucken es über die **zweite Takthälfte**, in `ballade_op23.py` steht es bei Schritt 0. Gemessen
  beginnt es ebenfalls dort (31.1–31.3 122, 31.4–31.6 105). Zu prüfen ist das Seitenbild unserer Ausgabe.
- ***a tempo* T. 36** (Scholtz) sowie ***rit.* T. 105 / *a tempo* T. 106** (Scholtz, Schirmer) fehlen in unserer Ausgabe; gespielt wird beides.
- ***poco rit.* T. 137 / *a tempo* T. 138** nur bei Scholtz; Moiseiwitsch und Hambourg spielen es, Cortot nicht.

## Vorschlag

Felder `bpm` in `ballade_op23.py`, `BALLADE_TEMPO = 57`. Wert = Median der Aufnahmen, die an der Stelle tragen; Rampen mit q = 3 und
der gemessenen Dauer (AG6 a), *ritenuto* als festes Tempo. Gemessene Tempi statt Verhältnissen (AG3 a), weil für dieses Stück kein Grundtempo
entschieden ist und jeder Abschnitt sein eigenes hat.

| Takt | `bpm` | Wort | Belegkraft |
|---|---|---|---|
| 1 | `(0, 57)` | *Largo* | mittel, H weit darüber |
| 8 | `(0, 122)` | *Moderato* | hoch |
| 31 | `(12, 104)` | *ritenuto* | hoch |
| 36 | `(0, 130)` | — (*a tempo* Scholtz) | mittel |
| 40 | `(0, 220, 3), (0, 248)` | *agitato* | hoch; die Rampe davor ist in keiner Ausgabe gedruckt |
| 45 | `(0, 302)` | *sempre più mosso* | hoch |
| 63 | `(8, 191)` | *calando* | mittel |
| 65 | `(0, 175)` | *smorz.* | mittel |
| 67 | `(20, 91, 3), (20, 187)` | *ritenuto* / *meno mosso* | mittel / hoch |
| 92 | `(0, 150)` | *rallent.* | mittel |
| 94 | `(0, 88, 3), (0, 170)` | *a tempo* | mittel, zwei Aufnahmen |
| 105 | `(12, 152)` | — (*rit.* Scholtz, Schirmer) | gering |
| 106 | `(0, 214)` | — (*a tempo* Scholtz, Schirmer) | hoch |
| 124 | `(0, 300)` | — | mittel, ungedruckt |
| 126 | `(0, 350)` | *sempre più animato* | mittel, zwei Aufnahmen |
| 136 | kein Eintrag | *più vivo* | gemessen kein schnelleres Tempo |
| 138 | `(0, 310)` | *scherzando* | hoch |
| 158 | kein Eintrag | *leggieramente* | kein Wechsel gemessen |
| 165 | `(0, 228)` | — | gering, ungedruckt |
| 166 | `(0, 223)` | — | mittel |
| 191 | `(0, 180)` | *riten.* | mittel, zwei Aufnahmen |
| 192 | `(0, 157)` | *rallent.* | mittel |
| 194 | `(0, 51, 3), (0, 149)` | *meno mosso* | hoch |
| 207 | `(12, 82)` | *poco ritenuto* | mittel, aus dem Taktmittel 106 bei 151 in der ersten Hälfte |
| 208 | `(0, 293)` | *Presto con fuoco* | hoch |
| 240 | `(0, 246)` | — (Läufe) | mittel, ungedruckt |
| 250 | `(8, 144)` | — (Läufe) | gering |
| 252 | `(0, 80), (8, 61)` | *ritenuto* | mittel |
| 253 | `(8, 79)` | *accelerando* | gering |
| 254 | `(0, 130)` | — (Lauf) | mittel |
| 256 | `(0, 69), (8, 51)` | *ritenuto* | mittel |
| 258 | `(0, 62), (8, 90)` | *poco ritenuto* | gering |
| 259 | `(0, 90)` | Beginn der Rampe | gering |
| 260 | `(0, 282, 3)` | *accelerando* | mittel |
| 262 | `(0, 174)` | — | gering |
| 263 | `(0, 124)` | — | mittel |
| 264 | `(0, 97)` | Fermate | Tafel AG4 a: 124 / 1,28, nicht gemessen |

**Gerechnet mit `Stueck.tempo`** (die Werte im Speicher gesetzt, keine Datei geändert): 77 Punkte, Spielzeit 471,9 s bis zum Ende von
T. 264. Vorläufig mit ♩ = 120 sind es 728 s (1456 Viertel).

## Offen

1. Die ungedruckten Einträge (T. 36–39, 124, 165, 240, 250) sind gemessen, stehen aber in keiner Ausgabe. TP1-7 a nimmt Rubato aus der Spur; ob sie
   hineingehören, ist ein Entscheid.
2. Hambourg liegt im *Largo* und *Moderato* rund 50–60 % über den anderen, ab T. 40 meist nahe bei ihnen. Der Median folgt dort praktisch Cortot und
   Moiseiwitsch.
3. Mikuli, Klindworth und Schlesinger 1836 sind weiter ungelesen.
