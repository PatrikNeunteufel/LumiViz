> **Bericht eines Agenten (S277, KH2 a), unverändert.** Gitarre und Klavier des *Kühreihens der Appenzeller* Nr. 9, PDF-Seiten 29–30; die Takte heißen hier `S<Seite>-<System>-<Takt im System>`, in `asset/loop/kuehreihen_appenzeller.py` steht derselbe Schlüssel im Feld `quelle`. Die Daten wurden geprüft wie im Kopf des Moduls beschrieben.

# t2 — Kühreihen der Appenzeller Nr. 9, PDF-Seiten 29 und 30 (Druckseiten 15, 16)

Gelesen aus `Wyss_Kuhn_Huber_1826_Schweizer_Kuehreihen_Burgdorfer_IMSLP833163.pdf`, gerendert mit 300 dpi. Seite 30
ist im Scan um 0,8° geneigt und wurde vor dem Lesen gerade gedreht. Jeder Takt wurde an einer Lupe gelesen, mit
Notennamen am Rand und einer Vergrößerung von 1,4 bis 3,5. Werkzeuge: `lupe2.py` und `staves.py` in diesem Ordner,
Bilder unter `img/`.

## Systeme

| Seite | System | Takte | Taktart | Besonderheiten |
|---|---|---|---|---|
| 29 | 1 | 8 | 2/4 | Takt 5 mit Fermate, danach Doppelstrich. Takt 8 ist über den Zeilenumbruch geteilt (siehe unten). |
| 29 | 2 | 5 | 2/4 | Beginnt mit der zweiten Hälfte von S29-1-8. |
| 29 | 3 | 12 | 2/4 | Takt 2 mit Fermate. Takte 3–12: Bass und Akkord im Wechsel (Abkürzung), die Gitarre schreibt in den Takten 4–6 und 8–10 nur `./.`. |
| 30 | 1 | 9 | 2/4 | Takt 9 mit Fermate. Takt 7 in der linken Hand eine Ganztaktpause. |
| 30 | 2 | 6 | 2/4 | Takt 1 Ganztaktpause in allen drei Zeilen. Takt 6 ist über den Zeilenumbruch geteilt. |
| 30 | 3 | 5 | 2/4 | Beginnt mit der zweiten Hälfte von S30-2-6. |

Zusammen 45 Takte: 25 auf Seite 29, 20 auf Seite 30. Keine Taktwechsel, keine Vorschläge oder Arpeggien in
Gitarre und Klavier. Zweite Stimmen (`git2`, `rh2`, `lh2`) kommen nicht vor.

## Geteilte Takte (wie mit LumiViz vereinbart)

- **S29-1-8:** Die ersten zwei Achtel stehen am Ende von System 1, die letzten zwei am Anfang von System 2, erst
  danach kommt der Taktstrich. Er wird als ein Takt mit `laenge=8` geführt, die Einträge beider Zeilen zusammen.
  System 2 zählt ab dem ersten Taktstrich mit n=1.
- **S30-2-6:** Gleich behandelt: die erste Hälfte am Ende von System 2, die zweite am Anfang von System 3. System 3
  zählt ab dem ersten Taktstrich.

## Ausgeschrieben

- **Wiederholungszeichen `./.` der Gitarre:**
  - S29-3-4, S29-3-5 und S29-3-6 wiederholen S29-3-3.
  - S29-3-8, S29-3-9 und S29-3-10 wiederholen S29-3-7.
  - Klavier rechts und links sind dort ausgeschrieben gedruckt.
- **Abkürzung „Bass und Akkord als Halbe mit einem Balken verbunden“:** Betrifft die Gitarre in S29-3-3 bis -12,
  S30-1-1, S30-1-2 und S30-3-2, -3. Ausgeschrieben als vier Achtel: Bass, Akkord, Bass, Akkord. Das ist eine Lesart:
  Die Köpfe sind hohl, aber mit einem Balken verbunden. Wörtlich genommen wären es zwei Halbe in einem 2/4-Takt, was
  nicht aufgeht. Das Klavier spielt in denselben Takten Achtel mit Pausen dazwischen, das stützt die Lesart.

## Unsichere Stellen

1. **S29-1-1:**
   - Gelesen: Ais in Gitarre (A#4) und rechter Hand (G4 + A#4). Das Kreuz steht vor dem 2. Achtel und gilt bis
     Taktende, also auch für das 4. Achtel.
   - Deutung: Wechselnote zu H. Die Singstimme hat dazu C#5. Das Kreuz ist an der Lupe deutlich.
   - Möglich wäre, dass nur das 2. Achtel gemeint ist.
2. **S29-1-4, linke Hand, 2. Viertel:**
   - Gelesen: D3.
   - Der Kopf liegt knapp über der Linie, E3 wäre möglich. D3 passt zum D7 der Gitarre.
3. **S30-1-3 bis -6, Gitarre:**
   - Gelesen: G3 und Akkord als zwei Achtel. Sie stehen unter einem kurzen, steilen Balken, der an der Lupe gleich
     dick ist wie der Balken des zweiten Paars.
   - Möglich wäre ein Sechzehntel plus punktiertes Achtel.
4. **S30-1-8, linke Hand, letztes Achtel:**
   - Gelesen: D4. Der Kopf sitzt über der Hilfslinie C4.
   - C4 wäre möglich, wenn der Kopf auf der Linie gemeint ist.
5. **S30-1-9, linke Hand:**
   - Gelesen: Halbe G3 + D4 (hohl, Fermate). Der obere Kopf steht über der Hilfslinie.
   - C4 statt D4 wäre möglich.
6. **S29-3-5, linke Hand, erstes G2:**
   - Gelesen: G2. Es liegt am Rand der Lupe, gelesen nach dem Muster der Nachbartakte und der Übersicht.
7. **S30-2-3 und S30-2-5, rechte Hand:**
   - Gelesen: F#4 + D5, dann G4 + D5, also wie in S30-2-2 und -4. Die Gitarre wechselt zwischen D und D7, die rechte
     Hand nicht. An der Lupe ist es so gedruckt.
8. **S30-3-3, linke Hand, 1. Achtel:**
   - Gelesen: ein einzelner Kopf A3, kein Akkord. G3 ist nicht ganz ausgeschlossen (Kopf an der obersten Linie).
9. **Fermaten:** Ort und Zeile stehen je Takt im Feld `anm`.
   - S29-1-5: Gitarre und linke Hand Schritt 0, rechte Hand und Singstimme Schritt 4.
   - S29-3-2: alle Zeilen Schritt 4.
   - S30-1-9: Gitarre, rechte und linke Hand Schritt 0.

## Kontrolle mit der Singstimme

Alle Takte stehen grob auf G-Dur, D-Dur oder D7 und C-Dur. A7 (A–C#–G) kommt in S29-1-7, S29-2-3 und S29-2-5 vor,
mit C#5 in der Singstimme. Ein Akkord, der nicht dazu passte, ist bei der Kontrolle nicht aufgefallen.

## `pruefe()`

`python t2.py` meldet: 45 Takte, 0 Fehler. Jede Stimme schließt lückenlos an und füllt `laenge`.

Hinweis zum Modul: Wiederkehrende Achtelfolgen werden mit einer kleinen Hilfsfunktion `_achtel(...)` und mit
gemeinsamen Listen (`_G_ABST_GIT` usw.) gebaut. Die Werte in `TAKTE` sind gewöhnliche Listen von
`(anfang, dauer, [töne])`. Mehrere Takte teilen sich dieselben Listenobjekte. Wer sie verändert, kopiert sie vorher.
