# Changelog Session 325 (2026-12-30)

> Stufe 37, die Rohrblattinstrumente: Schritte 37-1 bis 37-5 von elf erledigt. Im Programm ist noch nichts davon zu hören.

## Neu

- **[Zielgrößen](../modellierung/rohrblatt-rohr/2026-12-30_S325_zielgroessen.md) (37-1):** 1272 aufgenommene Töne von sechs Instrumenten gemessen, daraus die
  Schwellen für Lautheit, Klangfarbe, Dynamik und Einschwingen.
- **Bohrungen mit Tonlöchern und Griffen (37-2, 37-3):** Klarinette, Oboe, Fagott, Sopran-, Alt- und Tenorsaxophon in `InstrumentModels` 0.83.0. Berichte:
  [Tonlöcher und Griffe](../modellierung/rohrblatt-rohr/2026-12-30_S325_tonloecher_griffe.md),
  [Saxophone und Fagott](../modellierung/rohrblatt-rohr/2026-12-30_S325_loecher_saxophon_fagott.md).
- **[Prüfstand im Zeitbereich](../modellierung/rohrblatt-rohr/2026-12-30_S325_pruefstand_zeitbereich.md) (37-4)** als Probe.
- **[Weg der Stärke](../modellierung/rohrblatt-rohr/2026-12-30_S325_weg_der_staerke.md) (37-5)** als Probe: Klarinette und Saxophone spielen 644 von 645 Tönen in
  ihrem Register, seit das Registerloch den Verlust des Luftstrahls mitrechnet.

## Entschieden

- RO2 a bis RO13 a und RO11-1 a: Teilplan, Aufnahmen, Schwellen, Bohrungen, Bauart des Rohrs.
- RO14 a: Die Stärke läuft über Blasdruck und Lippe zugleich. RO15 a: Bei offenem Registerloch wird das Rohr dort geteilt. Beides ist noch nicht im Kern gebaut.

## Prüfung

- Unit-Tests 1148 von 1148 unter beiden Compilern nach 37-3. Referenztests nach 37-2 gezielt, danach nicht mehr. Kein voller Lauf. 37-4 und 37-5 ändern keinen Programmcode.

## Offen / Plan für die nächste Session

- 37-6, das Doppelrohrblatt für Oboe und Fagott, danach der Rechenkern (37-7).
- Klangfarbe: erst 10 von 22 Gruppen halten die Schwelle. Der Ansatz mit dem Atem trifft tief unten oft das falsche Register.
