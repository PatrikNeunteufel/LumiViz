# Changelog Session 266 (2026-12-12)

> Ein Loop kann sein Tempo jetzt über der Zeit ändern — im Rechenweg; die Zeile zum Bearbeiten kommt in SPT-5.
> Ohne Tempo-Spur klingt jeder Loop wie vorher, Bit für Bit.

## Neu

- **Tempo-Spur (SPT-3):** ein Loop trägt Punkte mit Tempo über seinem ganzen Arrangement; zwei Punkte an einer Stelle
  sind ein Sprung, dazwischen läuft eine Rampe nach Friberg & Sundberg 1999 mit wählbarer Krümmung (q = 1, 2, 3).
  Schläge, Swing, Tondauern, Pedale, Saiten, Pitch, Vibrato und Expression folgen dem Tempo an ihrer Stelle; der
  Durchlauf und damit die Länge im Composer kommen aus der Spur. `.lvloop` Fassung 20.
- **Echo folgt dem Tempo:** in einer Rampe gleitet die Echo-Zeit mit — die Wiederholungen ändern dabei die Tonhöhe leicht,
  wie beim Bandecho.
- **Wave-Clips mit *Follow tempo* dehnen laufend** nach der Tempo-Spur (SPT3-1 a): die Schläge der Aufnahme bleiben auf
  den Schlägen des Loops, auch in einem *ritardando*.
- **Export:** jeder Durchlauf spielt die Tempo-Spur von vorn; *Play pattern* spielt ein Muster im Tempo an der Stelle
  seines Clips.

## Berichtigt

- Im Spielweisen-Konzept die Dauer eines *poco rall.* mit gerader Rampe: 1,145-fach statt 1,143-fach.
