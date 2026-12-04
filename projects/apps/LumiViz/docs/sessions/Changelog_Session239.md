# Changelog Session 239 (2026-12-04)

> Diese Sitzung hat geklärt, warum die linke Hand an Laute und Oud viel zu laut war, und damit 34k-8d-6 und die ganze Stufe
> 34k-8d abgeschlossen. Es war kein Fehler im Kern: das Maß trug nicht, und der Zupf an Laute und Oud war ohne Quelle halb so
> groß angesetzt wie an der Gitarre.

## Entschieden

- **LI2 a:** der Sprung nach Hammer-on und Pull-off wird an der Stegkraft gemessen (0–40 ms nach gegen 10 ms vor dem Wechsel,
  im Band ab 20 Hz), nicht mehr am geglätteten Hörort.
- **LI3 a:** Laute und Oud zupfen bei voller Stärke mit 4 mm, dem gemessenen Wert der Gitarre (übertragen); bisher 2 mm ohne
  Quelle. Dazu ein Auftrag an die Werkbank (Entwurf, noch nicht angelegt).
- **LI4 a:** das Tempo des Fingers bei Hammer-on und Tapping ist 2,6 m/s (bisher 5,3 m/s), an der Stegkraft angepasst; ändert
  ZG11 a.

## Befunde

- Der geglättete Hörort rechnet die Abstrahlung ohne Phase; seine Antwort reicht vor den Stoß. Das Fenster 10 ms vor einem
  Wechsel enthält dort schon Energie der neuen Quelle (Laute 53, 7 → 9: −9,9 statt −21,1 dB).
- Ohne jede Quelle streut der Sprung am Hörort je Saite um −14,6 … +10,4 dB (Laute), an der Stegkraft um −4,3 … −0,4 dB: am
  Hörort misst er, wie verschieden der Körper alte und neue Note abstrahlt.
- Die Quellen der linken Hand stehen in Millimetern (Saitenlage, Pull-off 1,7 mm), der alte Ton trägt die Auslenkung des
  Zupfs. An der Stegkraft lag der Hammer-on mit 2 mm bei +8,0 dB (Laute) und +12,2 dB (Oud), die Gitarre bei +3,2 dB; mit 4 mm
  bei +2,9 und +6,5 dB.
- An der Stegkraft wirkt das Tempo des Fingers deutlich (2 → 8 m/s: +2,5 → +6,0 dB), am geglätteten Hörort kaum (+1,3 dB). Der
  Median trifft die gemessene Untergrenze +3,3 dB bei 2,6 m/s (+3,36 dB).
- Eine Rampe des Saitenendes von der Dauer einer Periode löscht die Teiltöne (1 m/s, Laute 67: −33,9 dB an der Stegkraft).
- Mit den neuen Vorgaben (Stegkraft, je drei Saiten): Hammer-on Gitarre / Laute / Oud +2,0 / +1,8 / +3,9 dB, Pull-off +3,2 /
  +2,1 / +3,7 dB. Über dem Zupf bleibt das Tapping am Basschor der Oud (+3,6 LU im Messfall 8d-6), an der Laute knapp (+0,5 LU).

## Neu

- Messfall `LUMIVIZ_LI1_MESSUNG=<datei.md>` (mit `LUMIVIZ_LI1_TEIL=2` an Stegkraft und genauem Hörort je Tempo, `=3` mit
  Zupf 4 mm und der Steghöhe der Gitarre): zerlegt die linke Hand je Saite.
- `glatterHoerort(…, glatt = false)` in den Tests: der Druck mit der genauen, kausalen Übertragung der Moden.
- Messdateien unter `docs/modellierung/gezupfte-saite/proben/`: `2026-12-04_S239_linke_hand_zerlegt.md`,
  `…_linke_hand_stegkraft.md`, `…_linke_hand_zupf4mm.md` (Stand vor den Entscheiden), `…_linke_hand_nach_li4.md` und
  `…_artikulationen_messfall.md` (Stand danach).
- Journal J86 (Artikulationen am Kern, 34k-8d).

## Geändert

- Vorlagen `lute` und `oud`: Auslenkung 4 statt 2 mm. Der Ausgang ist auf den Bezug normiert, der gezupfte Ton bleibt gleich;
  Hammer-on, Pull-off und Tapping liegen gegen den Zupf halb so hoch.
- `legatoSpeed` und `tapSpeed` 2,6 statt 5,3 m/s: Ketten mit Hammer-on und getippte Noten klingen anders.
- `werte/zupf_pruefstand.txt` und `zupf_mitschwingen.txt` (nur die Blöcke von Laute und Oud, +6,02 dB),
  `zupf_artikulationen.txt` (dazu die sechs Tapping-Fälle der Gitarre).
- Der Fall „34k-8d-3 Sprung …“, die Spalte *Sprung* des Messfalls 8d-6 und der Messfall `LUMIVIZ_8D6_HAND` messen an der
  Stegkraft.
- `InstrumentModels` 0.31.0.
- Konzept 0.129.0, Herleitung der gezupften Saite 1.22.0 (§10a), Offene Punkte 1.469.0, Übernahme-Journal 0.27.0, Modul-Doku
  `InstrumentModels` 0.31.0.

## Tests

- Enger Filter unter Release-clang 169 / 169 und Testing-MSVC 169 / 169 (228 037 Prüfungen); kein voller Lauf, keine
  Rechenzeit; 1986 Cases.
