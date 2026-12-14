# Kuhreihen 1826 gegen die Naturtöne des Alphorns (GSB4 a, S275)

> **Session:** LumiViz_Session275_2026-12-14 (Opus 5.5)  
> **Quelle:** Wyss / Kuhn / Huber, *Sammlung von Schweizer-Kühreihen und Volksliedern*, 4. Aufl., Bern: Burgdorfer 1826,
> IMSLP #833163, 118 Seiten — `…\cmake\quellen\ganze-stuecke\Wyss_Kuhn_Huber_1826_Schweizer_Kuehreihen_Burgdorfer_IMSLP833163.pdf`  
> **Frage:** Braucht ein Kuhreihen nur Töne, die das Alphorn spielt — Naturtöne 2–21 über Fis1, Tasten 42, 49, 54, 58, 61,
> 64, 66, 68, 70, 72–74, 76–83 (LR10 a, LR19 a)?

## Vorgehen

1. Inhaltsverzeichnis (PDF-Seite 14) gelesen: Kuhreihen sind Nr. 1–9, 11, 13–19, 63–69. Druckseite = PDF-Seite − 14.
2. Vorauswahl mit Audiveris 5.11.0 (PDF-Seiten 15–53 und 102–106, 300 dpi): Oberstimme des obersten Systems, für jede
   Transposition die Zahl der Töne außerhalb der Naturtöne (der 7. und 14. als B, der 11. als F oder Fis, der 13. als As
   oder A, der 21. als E oder F). **Die Vorauswahl trägt nicht als Beleg:** Audiveris verliert Töne, liest Stücke ohne
   Taktstriche (Viotti) gar nicht und meldete Nr. 63 als naturtönig, obwohl sie es nicht ist. Werkzeug:
   Scratchpad `kuh_omr.py` (nicht im Repo).
3. Die Kandidaten am Bild gelesen (250 dpi, Singstimme).

## Befund je Kandidat (am Bild)

| Nr. | Titel | Tonart | Ergebnis |
|---|---|---|---|
| 69 | Kühreihen von Viotti (S. 92) | C, ohne Takt | **nein** — Abstieg D5–H4–G4: H4 liegt über C2 zwischen dem 7. (B4) und 8. Naturton (C5) |
| 63 | Appenzeller Kühreihen (S. 88; Weigls *Schweizerfamilie*) | C, mit Fis als Fa | **nein** — die Melodie reicht D4–A5 mit voller Tonleiter (A4, H4, D4); keine Lage der Naturtöne 2–21 fasst das |
| 4 | Kühreihen der Siebenthaler, andere Melodie (S. 7–8) | G | **fast** — D4, G4, A4, H4, C5/Cis5 (Fa), D5, E5 = Naturtöne 6, 8–13 über G1; aber ein C4 auf „Siebethal——“ (S. 8, zwischen dem 5. und 6. Naturton) und wohl ein Fis4 auf „Niese“ |
| 9 | Kühreihen der Appenzeller, „Wänder i hä … Loba“ (S. 13–18) | G, Takte 2/4, 12/8, C | **ja, soweit gelesen** — Singstimme G4–E5, Auftakte D4, das Fa als C5 und Cis5 (beide der 11. Naturton): Naturtöne 6, 8–13 über G1; S. 13 bei 250 dpi Ton für Ton, S. 14–18 bei 100 dpi — Takt für Takt beim Übertragen bestätigen |

Transposition für das Alphorn: G1 → Fis1, also einen Halbton tiefer; G4 → Taste 66 (8. Naturton), E5 → 74 (13.),
D4 → 61 (6.), C5 und Cis5 → 72 (11.).

✅ **GSB4-1 a** (Patrik S275): **Nr. 9 wird das Alphorn-Stück, ganz und solo, einen Halbton tiefer; jeder Takt wird beim
Übertragen am Bild in voller Auflösung bestätigt, ein fremder Ton wird mit Ort vorgelegt, bevor etwas geändert wird.**
Verworfen: b (Nr. 4 mit versetztem C4 — eine Bearbeitung). Kippt, wenn Nr. 9 mehr als zwei, drei fremde Töne zeigt.

## Nicht geprüft

Nr. 1–3, 5–6, 8, 11, 13–19, 64–68 nicht am Bild (die Vorauswahl zeigt dort fremde Töne, ist aber nicht verlässlich);
Tarenne 1813 nicht geöffnet. Die Begleitung (Klavier) bleibt nach GSB4 a weg.
