# Befund: Loslass- und Pedalgeräusche aus *Salamander* (Vorarbeit 31f-4)

> **Sitzung:** LumiViz S302, 2026-12-21 (Opus 5.5)  
> **Frage:** Trägt *Salamander* die Geräusche, die UF10 a in 31f vorsieht, mit welchem Pegel, und reicht dafür eine weitere Schicht?  
> **Quelle:** `E:\archive\LumiViz\samples\Salamander\SalamanderGrandPianoV3_48khz24bit` (Alexander Holm, CC BY 3.0), nur gelesen  
> **Stand:** gemessen, nichts gebaut, nichts ins Repo kopiert

## Kurz

- Die Geräusche sind da: 88 Loslassgeräusche (je Taste eines), je zwei Aufnahmen für Pedal ab und auf.
- **Der Pegel gegen den Ton steht nicht in den Aufnahmen.** Die Loslassgeräusche sind hoch ausgesteuert; ihr Abstand zum Ton
  ist eine Einstellung des Aufnehmenden in der SFZ-Datei. UF10 a („ihr Pegel gegen den Ton aus der Aufnahme übernommen“) geht
  nur mit dieser Einstellung als Quelle.
- **Eine weitere Schicht reicht nicht.** Der Kipppunkt von UF10 a ist damit erreicht; der Entscheid steht unten.

## Bestand

Gemessen über alle Dateien der Gruppe: Dauer, höchste Spitze, höchster Pegel in einem Fenster von 50 ms (Effektivwert, Mittel der
Kanäle). Alle Dateien Stereo, 48 kHz, 24 bit.

| Gruppe | Dateien | Größe | Dauer (Median) | Spitze (Median) | Pegel 50 ms (Median) | Was es ist |
|---|---|---|---|---|---|---|
| `rel1` … `rel88` | 88 | 11,5 MB | 0,46 s | −2,3 dBFS | −11,6 dB | Mechanik beim Loslassen, je Taste, eine Stufe |
| `pedalD1`, `pedalD2` | 2 | 3,7 MB | 6,4 / 6,5 s | −21,2 / −27,1 | −27,1 / −34,2 | Pedal ab |
| `pedalU1`, `pedalU2` | 2 | 0,4 MB | 0,70 / 0,56 s | −28,7 / −34,4 | −38,0 / −42,3 | Pedal auf |
| `harmL`, `harmS`, `harmV3` | 69 | 45,9 MB | 2,0–2,8 s | −32 / −41 / −49 | −42 / −51 / −58 | Nachklang der Saiten nach dem Loslassen, je Terz, drei Stufen |

- `harm*` ist kein Geräusch, sondern Klang der Saiten unter dem Dämpfer. Ihn rechnet das Modell (`damper`), dazu käme 31e. Nicht
  übernehmen, sonst steht er doppelt im Klang.
- `pedalD*` ist über Sekunden kaum leiser (`pedalD1`: −29 dB am Anfang, −33 dB nach 1 s, −40 dB nach 4 s). Der Stoß des Pedals regt
  die freien Saiten an; der lange Teil ist vermutlich dieses Mitschwingen (nicht getrennt gemessen). Für das Geräusch allein wäre
  auf rund 0,3–0,5 s zu kürzen.
- Der stärkste Teil eines Loslassgeräuschs liegt im Median 0,13 s hinter dem Dateianfang, der Einsatz (−20 dB unter der Spitze)
  bei 0,06 s.

## Pegel gegen den Ton

Einstellungen der SFZ: Loslassen `volume=-37`, `amp_veltrack=82`, `rt_decay=2`, Auslöser `trigger=release`; Pedal ab `volume=-20`, auf
`volume=-19`, Auslöser der Regler 64; die Töne ohne `volume`.

- **Loslassen gegen den Ton in der stärksten Stufe** (v16; 30 Tasten, jeweils höchster Pegel über 50 ms, mit den −37 dB der SFZ):
  Median −37,5 dB, Spanne −41,2 … −35,1 dB, ohne Gang über die Tastatur.
- **Ohne die SFZ** lägen die Geräusche im Median 0,5 dB unter dem ff-Ton. Das kann nicht der aufgenommene Abstand sein: Die
  Dateien sind verstärkt abgelegt (14 von 88 mit Spitze über −1 dBFS). Der wahre Abstand am Flügel ist hier nicht zu messen.
- **Pedal:** mit der SFZ −47 / −54 dB (ab) und −57 / −61 dB (auf), gegen einen ff-Ton C4 (−10,8 dB) also 36–43 und 46–50 dB darunter.

## Passt das in eine Schicht?

Gelesen in `loop/Instrument.hpp` (`Schicht`), `loop/Rechenkern.hpp` und `loop/Pedalplan.hpp`:

| Bedarf | Heute | Fehlt |
|---|---|---|
| Je Taste eine eigene Aufnahme | Eine Sample-Schicht trägt genau ein Sample (`sample`) und stimmt es nach der Note um | Satz von Samples je Taste, ohne Umstimmen |
| Beginn beim Loslassen | Eine Schicht setzt am Anschlag ein, versetzt um höchstens 1000 ms (`einsatzMs`) | Einsatz am Ende der gehaltenen Dauer |
| Pedalgeräusch beim Treten und Loslassen | Ein Ton gehört zu einer Note | Klänge an den Wechseln der Sustain-Spur, ohne Note |

- **Das Loslassen braucht keinen neuen Zeitpunkt in der Planung.** Die gehaltene Dauer steht schon im Namen des Tons
  (`inst:<name>:<taste>:<ms>`), mit Pedal bis zum Heben. Der Ton kann das Geräusch beim Rechnen selbst an sein Ende setzen.
- **Einschränkung dabei:** Endet eine Note unter dem Pedal, fällt das Geräusch auf das Heben des Pedals statt auf das Heben der
  Taste. Bei zehn gehaltenen Noten klängen dann zehn Geräusche zugleich.
- **Das Pedal braucht eigene Zeitpunkte.** Es hängt am Clip, nicht an der Note.

## Größe im Paket

Gekürzt und mit 16 bit gerechnet (nicht geschrieben): 88 Loslassgeräusche zu 0,46 s 7,7 MB, jede dritte Taste 2,6 MB, vier Pedalgeräusche
zu 0,5 s 0,4 MB. Heute liegen unter `asset/loop/samples` 35 MB.

## Entscheid (Vorlage)

**Titel:** Geräusche des Flügels in 31f-4.

**Ort:** `Spielweisen_Konzept.md`, UF10 a.

**Heutiger Wortlaut:** „Geräusche: Loslassgeräusch der Dämpfer und Pedalgeräusch (auf und ab) als Samples aus Salamander […] an der
Hammer-Saite als eigene Schicht, abschaltbar, ihr Pegel gegen den Ton aus der Aufnahme übernommen.“ Kipppunkt: „auf b [ohne
Geräusche], wenn die Geräusche in der Planung mehr verlangen als eine weitere Schicht (eigene Zeitpunkte beim Loslassen).“

**Problem:** Der Kipppunkt ist erreicht: Eine Schicht trägt weder 88 Samples noch einen Einsatz am Ende noch ein Geräusch ohne Note.
Dazu fehlt der Pegel in den Aufnahmen.

- **a (Empfehlung):** „Die Geräusche kommen als Ausstattung der Tastatur (`keyboard.noises`, ein Satz unter `asset/loop/samples`),
  nicht als Schicht, abschaltbar. Das Loslassgeräusch setzt die Planung an das Ende der Note ohne Pedal, das Pedalgeräusch an jeden
  Wechsel der Sustain-Spur. Pegel nach der SFZ von *Salamander* (Loslassen 37 dB, Pedal 20 und 19 dB unter der Datei; Quelle: Angabe des
  Aufnehmenden), der lange Teil von `pedalD*` abgeschnitten.“
- **b:** „Nur das Loslassgeräusch, beim Rechnen des Tons an sein Ende gesetzt; kein Pedalgeräusch.“
- **c:** „Ohne Geräusche, wie der Kipppunkt sagt.“

*Warum die Empfehlung:* Beide Geräusche entstehen dort, wo die Mechanik sich bewegt, an Taste und Pedal. Der Ort dafür ist die
Tastatur, die auch die Pedale trägt, und die Planung kennt beide Zeitpunkte bereits (`notenMsAn`, die Sustain-Spur). Für b spricht,
dass die Planung unberührt bleibt; es setzt das Geräusch unter Pedal aber an die falsche Stelle, und das Pedalgeräusch, das am
einzelnen Stück am ehesten auffällt, fehlt. Für c spricht der Pegel: Die Geräusche liegen 36–50 dB unter einem ff-Ton, hörbar vor allem
in leisen, freien Stellen. **Kippt auf c**, wenn eine Hörprobe (Nocturne oder Prélude Nr. 4, mit und ohne) den Unterschied nicht zeigt.
**Kippt auf b**, wenn 31e das Pedalgeräusch über die angeregten Saiten schon trägt.

## Nachtrag S303 (2026-12-22): Prototyp zum Kipppunkt von GR2 a

**Urteil Patrik nach der Hörprobe: einbauen, GR2 a bleibt.** Außerhalb des Programms unter die ersten acht Takte der Nocturne Op. 9 Nr. 2 gemischt (43 s, 282 Loslass-, 55 Pedalgeräusche); Hörprobe,
Skripte und Herkunft in `…\cmake\hoerproben\LumiViz\geraeusche_gr2`. 

- **Pegelbezug:** Der Modellflügel liegt im Median 3,85 dB unter *Salamander* (12 Tasten ff gegen v16, höchster Pegel über 50 ms, Spanne
  −8,4 … +0,9 dB). Um so viel sind die Geräusche mit abgesenkt.
- **Gegen das Stück** in den 0,25 s ab dem Geräusch: Loslassen Median −37 dB (höchstens −23), Pedal ab −29 (−23), Pedal auf −39 (−32).
- **Verdeckung, geschätzt** (Schwelle je Frequenzgruppe nach Johnston 1988, Ruhehörschwelle nach Terhardt; Formeln aus dem Gedächtnis, nicht
  an der Quelle geprüft), Anteil der Stellen über der Schwelle:

| Lauteste Sekunde am Ohr | Annahme | Loslassen | Pedal ab | Pedal auf |
|---|---|---|---|---|
| 70 dB SPL | das Stück verdeckt wie ein Ton | 25 % | 54 % | 4 % |
| 70 dB SPL | … wie Rauschen | 0 % | 0 % | 0 % |
| 80 dB SPL | … wie ein Ton | 49 % | 89 % | 52 % |
| 80 dB SPL | … wie Rauschen | 8 % | 18 % | 0 % |

Die Geräusche liegen damit an der Hörschwelle; deshalb entschied die Hörprobe.

## Reichweite

Gemessen sind Pegel und Dauer mit einem eigenen Skript (`wave`, numpy), nicht gehört. Nicht geprüft: die 16-bit-Ausgabe von
*Salamander*, die Lautheit nach R128, das Modell der SFZ für leisere Anschläge (`amp_veltrack`, `rt_decay`).
