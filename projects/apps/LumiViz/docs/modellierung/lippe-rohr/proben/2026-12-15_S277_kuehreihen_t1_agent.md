> **Bericht eines Agenten (S277, KH2 a), unverändert.** Gitarre und Klavier des *Kühreihens der Appenzeller* Nr. 9, PDF-Seiten 27–28; die Takte heißen hier `S<Seite>-<System>-<Takt im System>`, in `asset/loop/kuehreihen_appenzeller.py` steht derselbe Schlüssel im Feld `quelle`. Die Daten wurden geprüft wie im Kopf des Moduls beschrieben.

# t1: Kühreihen der Appenzeller Nr. 9, PDF-Seiten 27 und 28 (Druckseiten 13 und 14)

Gelesen: Gitarre (Zeile 1, notiert im Violinschlüssel), Klavier rechts (Zeile 3) und links (Zeile 4). Die Singstimme
wurde nur zur Kontrolle von Rhythmus und Harmonie angesehen. Vorgehen: Seiten mit 300 dpi, automatische Kopferkennung
(`kopf.py`) nur als Vorauswahl, jeder Takt an Lupen (`lupe.py`, Ausschnitte von 2–4 Takten, einzelne Zeilen 1,5- bis
2,2-fach mit Skala der Linien) entschieden.

## Systeme

| Seite | System | Takte | Taktart | Besonderheiten |
|---|---|---|---|---|
| 27 | 1 | 7 | 2/4 | T. 1 Takt-Pause (Singstimme allein); T. 5 Halbe (D7); T. 6 Fermate, Doppelstrich |
| 27 | 2 | 7 | 2/4 | durchgehend Wechselbass G–D mit Achtelakkorden |
| 27 | 3 | 9 | 2/4 | T. 2, 6, 7 Viertel + Viertelpause; T. 8 Fermate, Doppelstrich |
| 28 | 1 | 7 | 2/4 | T. 2 Terzen abwärts; T. 5 Fermate; T. 6 Takt-Pause |
| 28 | 2 | 8 | 2/4 | T. 3 Terzen (Gitarre) / Sexten (rechts); T. 6 Fermate (Halbe), Doppelstrich |
| 28 | 3 | 6 | 2/4 | T. 5–6 chromatisches A#4 |

Zusammen 44 Takte (Seite 27: 23, Seite 28: 21). Kein Taktwechsel auf diesen Seiten. **Kein Takt ist über einen
Zeilenumbruch geteilt** — alle sechs Systeme enden mit einem Taktstrich (Seite 28 System 3: in der Gitarre zusätzlich ein
Schrägstrich neben dem Taktstrich, wohl Kustos; Klavierzeilen mit Taktstrich). Keine Wiederholungszeichen für Takte
(∕.) auf diesen Seiten.

## Unsichere Lesarten

1. **S27-2-1, S27-2-5, S27-3-5, Gitarre Schritt 2:** nur G5 gedruckt (Hals vom Balken zum G5, keine Köpfe G4/B4). So
   übernommen; in den Nachbartakten steht an derselben Stelle G4 B4 G5 — möglicherweise Druckauslassung.
2. **S28-3-5 und S28-3-6, Gitarre und Klavier rechts:** Kreuz vor A4 nur beim 2. Achtel; nach der Regel des Auftrags
   (gilt bis Taktende) auch beim 4. Achtel A#4 geschrieben. Möglich ist A4 (Kreuz 1826 nur für die eine Note gemeint);
   die Singstimme hat C#5 nur in der ersten Triole, in der zweiten C5.
3. **S28-2-6, Klavier rechts (Fermate, Halbe):** zwei eng gesetzte Köpfe, als G4 B4 gelesen; A4 C5 wäre nach der Lage
   möglich, passt aber nicht zum G-Dur-Schluss (Gitarre G3, links G3 D4, Singstimme G4).
4. **S28-2-5, Klavier links:** Halbe G3 B3 gelesen (keine Hilfslinie, daher nicht C4); leicht unsicher.
5. **S28-1-4, Klavier rechts, 1. Akkord:** D5 sicher, B4 darunter klein — leicht unsicher.
6. **S27-2-4 (und weitere „Loba“-Takte):** Singstimme punktiert, Begleitung als gerade Achtel gedruckt (Achtelfähnchen,
   Achtelpausen); die Akkorde stehen nur optisch unter den Sechzehnteln. Als gerade Achtel gelesen.
7. **S27-3-5, Klavier links:** hinter der ersten Achtelpause ein Punkt — als Fleck gewertet.
8. **S27-3-8, Gitarre:** kleiner Fleck am linken Ende des Balkens G3–G4, kein Notenkopf.

## Ausgeschrieben / Notationsfragen

- Wechselbass-Takte (Bass, Akkord, Bass, Akkord unter einem Balken) als vier Achtel nacheinander.
- Fermaten in `anm` mit Schritt und Zeile: S27-1-6, S27-3-8, S28-1-5, S28-2-6.
- Doppelstriche nach S27-1-6, S27-3-8, S28-2-6.
- Keine Haltebögen, keine zweiten Stimmen (die Oktave G2 G3 links in S28-3-5/6 hängt an einem Hals, als Akkord).

## Kontrolle

Harmonie gegen die Singstimme: alle Takte G-Dur, D-Dur bzw. D7 (Gitarre A4 C5 F#5 über D4, Klavier F#4 A4 / C4 F#4 A4),
in S28-1-2 / S28-2-3 absteigende Terzen D–C–B–A über G, in S28-3-5/6 die chromatische Nebennote A#4. Kein Akkord ausserhalb.

`pruefe()` läuft sauber: 44 Takte, 0 Fehler.
