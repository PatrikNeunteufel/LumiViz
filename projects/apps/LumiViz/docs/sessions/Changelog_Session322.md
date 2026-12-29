# Changelog Session 322 (2026-12-28 bis 2026-12-29)

> Gestrichene Saiten können jetzt als Ensemble spielen: 1 bis 16 Spieler mit gestreuter Stimmung, gestreuten Einsätzen und eigenem Vibrato, einstellbar im Instrument-Creator. Ein fertiges Streichinstrument liegt noch nicht bei.

## Neu

- **Ensemble im Kern (36-9a bis 36-9c):** Jede Stimme wird ganz gerechnet, die Kräfte werden je Körper summiert. Die Einsätze streuen um den Schlag, der Ton beginnt dafür bis zu 100 ms früher. Violinstimmen verteilen sich reihum auf die drei gemessenen Körper.
- **Instrument-Creator (36-9d):** Gruppe *Section* über *Playing*; im Kasten *Body* eine Liste von bis zu acht Körpern mit Zahl der Spieler und Stand der Abstimmung. *Retune* und `InstrumentTuneTool` stimmen nur, was nicht mehr passt.
- **Akkorde:** Ab zwei Spielern teilt sich das Ensemble die Noten; nichts wird gebrochen, kein „!“.
- **Vorlauf in der App:** Spieler, Freeze und Bounce erhalten die Einsätze vor dem Schlag. Der Export eines Clips beginnt weiter auf dem Schlag.

## Geändert

- `.lvinst` Fassung 26, `.lvloop` Fassung 27. `InstrumentCore` 0.34.0, `InstrumentModels` 0.80.0, `AudioCore` 0.2.0. Benutzerhandbuch 1.225.0.

## Behoben

- Die Streuung der Stimmen hing an einer Reihenfolge der Auswertung, die C++ nicht festlegt (36-9b).

## Entschieden

- BO36 a bis BO40 a ([Konzept](../audio/Instrumente_IC_Konzept.md) §6b).

## Bekannte Abweichungen

- Der allererste Schlag nach dem Start hat keinen Platz für den Vorlauf; zu frühe Stimmen blenden dort kurz ein.
- Bei vielen Spielern steht das Fenster des Creators nach einer Änderung etwa eine Sekunde, während die Bilder rechnen.

## Prüfung

- Unit 1136 / 1136 unter beiden Compilern; Bogen-Referenz und die betroffenen Integrationsfälle grün (MSVC 132 / 132). Klangwerte der mitgelieferten Dateien unverändert. Ganze Stücke nicht gefahren, kein voller Lauf.

## Offen / Plan für die nächste Session

- 36-9e: Hörproben vier gegen acht Stimmen, Ladezeit, Doku. Danach 36-10, die mitgelieferten Streichinstrumente.
- Der Klang ist nicht gehört.
