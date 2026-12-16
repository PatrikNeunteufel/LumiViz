# Changelog Session 279 (2026-12-16)

> Posaune, Trompete und Alphorn atmen: jeder Ton schwankt ein wenig in Höhe und Lautstärke wie bei einem Spieler, und
> ein leises Atemgeräusch liegt darunter — gemessen an Aufnahmen und jedes Mal ein wenig anders.

## Neu

- **Schwankung im Dauerton:** Blasdruck und Lippe schwanken langsam und zufällig, so stark wie in Aufnahmen der TU Berlin
  und der Universität Iowa (2–3 Cent, einige Zehntel dB), je Stärke eigens eingestellt.
- **Atemgeräusch:** die Turbulenz der Luft im Mundstück als leises Rauschen mit einer Spitze, die mit der Stärke steigt —
  bei der Trompete um 1–2 kHz, bei der Posaune tiefer. Gegen die Aufnahmen bis 2 kHz auf rund 4 dB getroffen.
- **Jedes Vorkommen klingt anders:** zwei gleiche Noten in einem Loop klingen nicht Bit für Bit gleich, aber bei jedem
  Abspielen, im Freeze und im Export immer gleich.
- **Hörliste des Blechs:** neu mit Atem; dazu je Instrument zwei Vergleiche *mit / ohne Atem*.

## Geändert

- Die Blech-Loops und die ganzen Stücke (Arban, Guilmant, Kühreihen) klingen mit Atem; der Kühreihen ist eine Spur
  leiser (die Spitze bleibt unter −1 dBFS).
- Der Atem kostet rund 0,15 % der Echtzeit je Ton; ein Loop beginnt so schnell wie vorher.

Testing-MSVC: der Satz der Klasse 7 grün (61 / 61).

## Offen / Plan für die nächste Session

1. Die Hörliste des Blechs hören, besonders die Vergleiche mit / ohne Atem.
2. Spuren *Atem* und *Lippe* im Editor (AT3 a / AT4 a); Triller am Blech.
