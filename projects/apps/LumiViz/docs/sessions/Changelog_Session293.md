# Changelog Session 293 (2026-12-19 / 20)

> Posaune, Trompete und Alphorn spielen jetzt mit der neuen Lippe. Der Ton lässt sich mit der Lippe auch nach unten biegen, die
> Trompete stimmt an allen Tasten, und das Alphorn klingt über seinen Umfang gleichmäßiger. Jeder Ton des Blechs ist neu.

## Neu

- Rechenfassung 4 des Kerns `lipReed`: die Lippe mit zwei Schwingungen, ein Satz Werte für alle drei Instrumente, dazu die warme
  Luft der gespielten Bohrung — 13 neue Werte in der Tafel, jeder mit Quelle und Belegkraft.
- Hörliste `alphorn_lippe_34m10g`: 16 Paare am Alphorn, alte gegen neue Lippe (13 Töne, drei Loops, darunter `Alphorn_PN_edit`).
- Messfälle: Vergleich zweier Fassungen am Alphorn (`LUMIVIZ_LIPPE_VERGLEICH_…`), Töne, die in den Stücken von ihrer Taste kippen
  (`LUMIVIZ_KIPPER_MESSUNG`), Probewerte der Schwankung (`LUMIVIZ_BLECH_ATEM_PROBE`).
- Bericht `docs/modellierung/lippe-rohr/2026-12-20_S293_rechenfassung4.md`.

## Geändert

- **Alphorn:** 3,400 m lang (vorher 3,422) und nur noch die Naturtöne 2–18; die Tasten A5, A♯5 und B5 bleiben stumm (BF2 a).
  Lautheit über den Umfang 15,9 LU statt 27,0 — die bekannte Abweichung entfällt.
- **Trompete:** Stimmzug 21 mm, alle 29 Tasten auf ±10 Cent, auch H3.
- **Schwankung im Ton** an allen drei neu gestellt, gegen dieselben Aufnahmen wie in S279.
- **Ganze Stücke:** Posaune im Guilmant +16 statt +14 dB, Alphorn im Kühreihen +10 statt +12 dB — das Verhältnis zur Begleitung
  bleibt wie entschieden; Lautstärken nachgezogen.
- `alphorn.lvloop`: zwei Noten, weil die Taste 83 entfällt.
- Handbuch 1.212.0: wie weit der Ton der Linie *lip* folgt und wo er auf den nächsten Naturton springt.
- `InstrumentModels` 0.57.0, `InstrumentMeasure` 0.30.0, Konzept 0.180.0, Journal 0.37.0, Offene Punkte 1.546.0.

## Befund

- Mit den alten Werten schwankte der Ton der neuen Lippe nur halb so stark wie in den Aufnahmen.
- In den Stücken kippt kein Ton auf einen falschen Naturton (1986 Töne gemessen).
- Mit Dämpfer spricht die Posaune an einzelnen Tönen nicht an (B♭4 und B♭3 im pp, F3 im pp und mf).

## Offen / Plan für die nächste Session

- Zwei Entscheide: LL1 (was eine Zahl auf der Linie *lip* bedeutet), LL2 (wie weit die hohen Teiltöne abweichen dürfen).
- 34m-10h: Bindung am Blech. Danach 34m-11 mit dem vollen Lauf.
