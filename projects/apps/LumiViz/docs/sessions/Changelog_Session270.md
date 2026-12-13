# Changelog Session 270 (2026-12-13)

> Posaune, Trompete und Alphorn sind im Rechenkern fertig: schnell genug für das Spiel, gestimmt über ihren ganzen Umfang
> und gegen die Messungen geprüft. Im Programm gibt es sie noch nicht; sie kommen mit den Instrumentdateien.

## Neu (im Rechenkern, noch nicht im Programm)

- Die drei Blechbläser rechnen mit AVX: ein Ton braucht auf einem Kern 1–3,4 % der Echtzeit (das Alphorn vorher 5,2 %).
- Ein Stimmer stellt jede Taste bei pp, mf und ff auf ihren Ton: die Posaune an allen 35 Tasten, die Trompete an 28 bis
  29 von 29 (H3 mit drei Ventilen bleibt wie am echten Instrument zu hoch), das Alphorn an 19 seiner 20 Naturtöne (der
  2. Naturton liegt bauartbedingt tiefer).
- Die Trompete spielt mit den üblichen Griffen der B♭-Trompete.
- Jede Taste wird bei jedem Lauf der Tests gestimmt und gespielt; eine verstimmte Lippe fällt sofort auf.

Release-clang: der enge Satz 37 / 37; Testing-MSVC 39 / 39, beide Compiler Bit für Bit gleich. Kein voller Lauf.

## Offen / Plan für die nächste Session

1. **34m-8** mit Opus: Ausdruck, Vibrato, Tonhöhe und Wah-Wah über die Zeit; Fall, Doit, Growl und Dämpfer als
   Spielweisen — die Zuordnung wird vor dem Bau vorgelegt.
2. Für die Instrumentdateien (34m-9): der Bezug des Alphorns, die Lautheit über den ganzen Umfang an Posaune und
   Alphorn.
3. Nach dem 19.12.: Auftrag 54 und der Nachauftrag zu SPT-6c (Patrik startet).
