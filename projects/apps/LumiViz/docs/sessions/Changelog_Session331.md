# Changelog Session 331 (2027-01-01 bis 2027-01-02)

> Stufe 38, die Flöten: Querflöte, Altflöte, Shakuhachi und Pfeifenorgel sind im Programm (38-6 bis 38-10). Gehört sind sie noch nicht.

## Neu

- **Vier gerechnete Instrumente:** *Flute*, *Alto flute*, *Shakuhachi* und *Pipe organ*, mit Anblasgeräusch und kleinen Schwankungen
  ([Instrumente](../modellierung/luftstrahl-rohr/2027-01-01_S331_instrumente_hoerliste.md), [Kern `jetPipe`](../modellierung/luftstrahl-rohr/2027-01-01_S331_kern_jetpipe.md)).
- **Spielweisen** im Instrument-Editor: Binden, *Staccato*, *Flutter tongue*, *Trill*, *Fall* und *Doit* an den Flöten, *head* an der Shakuhachi, *swell* und *tremulant* an der Orgel
  ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S331_spielweisen_probe.md)).
- **Loops:** je Instrument einer mit allen Nuancen, dazu `flutes_demo`.
- **Mozart, Flötenquartett KV 285:** alle drei Sätze mit Violine, Viola und Cello, je ein Loop
  ([Übertragung, Tempo, Balance](../modellierung/luftstrahl-rohr/recherche/2027-01-02_S331_ganzes_stueck_floete.md)).

## Geändert

- Die früheren Klänge heißen *Synth Flute*, *Sampled Alto Flute* und *Sampled Shakuhachi* und klingen wie vorher. Die mitgelieferten Loops sind umgestellt.
- Beim Import von MIDI-Dateien spielen *Flute*, *Shakuhachi* und *Church Organ* mit den neuen Instrumenten, solange alle Noten in deren Umfang liegen.

## Behoben

- Kurze gestoßene Töne der neuen Flöten waren kaum zu hören. Ein Ton von 120 ms liegt an der Querflöte jetzt im Median 3 statt 14 dB unter dem gehaltenen
  ([Tonbeginn](../modellierung/luftstrahl-rohr/2027-01-02_S331_tonbeginn.md)).

## Entschieden

- FL27 a bis FL42 a, FL44 a und FL45 a ([Konzept §6b](../audio/Instrumente_IC_Konzept.md)).

## Prüfung

- Unit-Tests 1208 / 1208 unter beiden Compilern; Referenz- und Integrationstests gezielt für alles Geänderte, grün. Kein voller Lauf; er kommt mit dem Abschluss der Stufe.

## Offen / Plan für die nächste Session

- 38-11: Abschluss der Stufe 38 mit dem Bericht der Klasse.
- Bekannte Abweichungen: dritter und vierter Teilton der Querflöte zu stark, tiefe Orgelpfeifen sprechen langsam an.
- Die Altblockflöte folgt, wenn das Museum in Kopenhagen zustimmt.
