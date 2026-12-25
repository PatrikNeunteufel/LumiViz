# Englische Codebasis — Glossar

> **Version:** 1.1.0  
> **Datum:** 2026-12-23 (Session 308)  
> **Typ:** Glossar zum [Plan](Englische_Codebasis_Plan.md), Schritt A1  
> **Status:** §1 bis §10 freigegeben von Patrik am 2026-12-23, §11 und §12 ergänzt von der Cloud-Sitzung am 2026-12-24  
> **Sprache:** Deutsch

Ein deutscher Begriff bekommt überall dasselbe englische Wort. Die Liste deckt die häufigen Wortteile der Bezeichner und Dateinamen ab. Den
Rest leitet die Cloud-Sitzung in B0 nach den Regeln unten ab und ergänzt damit die Namenstabelle; sie fragt danach nicht mehr nach.

## 1. Regeln

1. **Was in der Oberfläche oder in einem Dateiformat schon englisch heißt, gibt das Wort vor.** *Lanes*, *Core tracks*, `coreParams`,
   `velocity`, *Signal path* gelten auch im Code.
2. **Übersetzt wird der ganze Name, nicht Wort für Wort:** `saitenImLoop` → `stringsInLoop`, `kGrenzeNachEndeS` → `kLimitAfterEndS`.
   Einheiten am Ende (`Ms`, `Hz`, `Db`) bleiben.
3. **Mehrzahl** ist die englische Mehrzahl des Eintrags. Verben stehen in der Grundform: `setzeX` → `setX`, `hatX` → `hasX`, `istX` → `isX`.
4. **Zusammenstoß im selben Bereich** (Schlüsselwort, Methode von Qt, zweiter Begriff mit demselben Wort): Der Name wird genauer, nie
   abgekürzt und nie nummeriert, etwa `string` → `stringIndex`.
5. **Bemerkung geht vor:** Steht dort eine andere Bedeutung, entscheidet der Zusammenhang.
6. **Eigennamen, Formelzeichen und Verweise** bleiben: `Bensa`, `f0`, `B`, `KQ18`, `S216`.
7. Abkürzungen wie `ic`, `lv` oder `pp`/`mf`/`ff` bleiben.

## 2. Namensräume und Ordner

| Heute | Neu | Heute | Neu |
|---|---|---|---|
| `lumi::kern` | `lumi::core_models` | `lumi::messung` | `lumi::measure` |
| `lumi::koerper` | `lumi::body` | `lumi::paket`, `paket/` | `lumi::package`, `package/` |
| `kern::hammer`, `hammer/` | `hammer` (bleibt) | `kern::zupf`, `zupf/` | `pluck` |
| `kern::stab`, `stab/` | `tonebar` | `kern::trommel`, `trommel/` | `drum` |
| `kern::zunge`, `zunge/` | `reed` | `kern::blech`, `blech/` | `brass` |
| `kern::saite`, `saite/` | `struckstring` | `gemeinsam/` | `common/` |
| `lumi::werkzeug` | `lumi::tool` | `modelltest`, `papp` | `modeltest`, `fake` |

`lumi::kern` heißt nicht `lumi::core`, weil es diesen Namensraum in der App schon gibt.

## 3. Zum Durchsehen — hier gab es mehr als eine gute Wahl

| Begriff | Vorschlag | Verworfen, weil |
|---|---|---|
| Kern | `core` | `kernel` ist das übliche Wort für einen Rechenkern, aber Dateien und Oberfläche sagen schon `core` |
| Saite | `string`, als Typ nie allein | `wire` ist eindeutiger, stimmt aber nicht für Darm und Nylon |
| Spur | `lane`, bei Drums `track` | folgt der Oberfläche |
| Stab / Takt | `toneBar` / `bar` | beide hießen sonst `bar` |
| Ton / Klang / Note | `tone` / `sound` / `note` | `sound` für beides verwischt, dass ein Klang mehrere Töne hat |
| Stufe / Pegel | `velocityLevel`, `step` / `level` | beide hießen sonst `level` |
| Anschlag / Einsatz | `stroke` / `onset` | `attack` ist schon die Phase der Hüllkurve |
| Vorgabe / Vorlage | `defaultValue`, `defaults` / `template`, bei Instrumenten `preset` | `default` und `template` sind Schlüsselwörter |
| Spieler (Loop) | `LoopPlayer` | `Player` gibt es schon |
| Beleg / Abdruck | `evidence` / `fingerprint` | folgt den Dateiformaten |

## 4. Musik und Loop

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| ton, toene | tone | der gerechnete Ton; die notierte Note bleibt note |
| klang, klaenge | sound | was eine Spur, ein Kit oder ein Instrument spielt |
| note, noten | note |  |
| spur, spuren | lane | über der Zeit (Expression, Pitch, Pedal), wie *Lanes* in der Oberfläche; Drum-Spur = track |
| zeitspur, zeitspuren | time lane |  |
| kanal, kanaele | channel |  |
| muster | pattern |  |
| takt, takte | bar | der Klangstab heißt deshalb toneBar |
| schlag, schlaege | beat | im Takt; Hammer- oder Trommelschlag = strike |
| schritt, schritte | step |  |
| raster | grid |  |
| gitter | lattice | nur Rechengitter |
| taktachse | barRuler |  |
| achse, achsen | axis | Bedienelement; Zeitachse = timeline |
| zeitachse | timeline |  |
| tempoachse | tempoMap |  |
| durchlauf | pass | ein Durchgang des Loops |
| schleife, schleifen | loop |  |
| runde | round |  |
| spieler | loopPlayer | audio/Player gibt es schon |
| spielweise | articulation | zusammen mit Artikulation |
| spielart | playingStyle |  |
| artikulationen | articulations |  |
| bindung, bindungen | slur | zwischen Noten; FeldBindung = fieldBinding |
| kette, ketten | chain |  |
| griff | grip | Hand am Instrument; Mausgriff = handle |
| griffbild | chordDiagram |  |
| akkord | chord |  |
| lage | placement | Lage der Hand = handPosition |
| tonhoehe, tonhoehen | pitch |  |
| grundton | fundamental |  |
| teilton, teiltoene | partial |  |
| oktave, oktaven | octave |  |
| halbton, halbtoene | semitone |  |
| stimmung | tuning |  |
| verstimmung | detune |  |
| stimmer | tuner |  |
| gestimmt, gestimmte | tuned |  |
| stimme, stimmen | voice |  |
| satz | set | Satz von Werten; Textsatz = sentence |
| stufe, stufen | step | Anschlagstufe = velocityLevel, auch kurz als Stufe |
| anschlag, anschlaege | stroke | Up/Down an der Saite; Beginn der Note = onset; Hammer = strike |
| anschlagstufe | velocityLevel |  |
| ausdruck | expression |  |
| vorkommen | occurrence |  |
| wiederholung, wiederholungen, wiederholen, wiederhol | repeat |  |
| viertel | quarter |  |
| strich | tick | am Lineal; Bogenstrich = bowStroke |
| bogen | arc | Zeichnung; Bindebogen = slur; Streichbogen = bow |
| griffbrett | fretboard |  |
| genre | genre |  |
| lautstaerke | volume |  |
| lautheit | loudness |  |
| pegel | level |  |
| umfang | keyRange | Umfang eines Instruments; sonst extent |
| grundpegel | baseLevel |  |
| klangfassung | soundRevision |  |
| klangerzeuger | soundGenerator |  |
| tonspeicher | toneCache |  |
| tonauftrag | toneJob |  |
| tonfuehrung | audioRouting |  |
| tonstand | toneState |  |
| baustein | effectBlock | im Signal path |
| signalweg, signalwegs | signalPath |  |
| geraeusch, geraeusche | noise | Mechanik; Rauschen = whiteNoise |
| rauschen | whiteNoise |  |
| hall | reverb |  |
| verzerrung, verzerrer | distortion |  |
| dehner | timeStretcher |  |
| mithoeren | monitor |  |
| vorhoeren, vorhoer | preview |  |
| mitlaufen | followPlayhead |  |
| aufnahme | recording |  |
| klaviatur, tastatur | keyboard |  |
| pedal | pedal |  |
| atem | breath |  |
| lunge, lungen | lungs |  |
| vorrat | airSupply |  |
| einsatz | onset |  |
| auftakt | pickupBar |  |

## 5. Instrumente und Physik

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| kern, kerne | core | wie coreParams und *Core tracks* |
| saite, saiten | string | als Typ nie allein: StringModel, StringSpec; Variablen stringIndex, wire nie |
| saitensatz | stringSet |  |
| saitenwahl | stringChoice |  |
| chor, choere | course | Laute, Klavier; nie choir |
| bund, buende | fret |  |
| steg | bridge |  |
| sattel | nut |  |
| bruecke, bruecken | bridging | falls nicht der Steg |
| abnehmer | pickup |  |
| korpus, koerper | body |  |
| resonanzboden | soundboard |  |
| boden | soundboard |  |
| decke | topPlate |  |
| platte, platten | plate |  |
| leiste, leisten | rib | am Resonanzboden; Bedienleiste = bar |
| balken | beam |  |
| stab | toneBar | Klangstab von Marimba, Vibraphon, Kalimba |
| trommel | drum |  |
| fell | membrane |  |
| zunge, zungen | reed |  |
| blech | brass |  |
| rohr | tube |  |
| bohrung | bore |  |
| kessel | cup |  |
| lippe, lippen | lip |  |
| becher | bell |  |
| zug, zuege | slide | Posaune; Lautenzug = buffStop; Saitenzug = tension; Mausziehen = drag |
| hammer | hammer |  |
| filz | felt |  |
| schlaegel | mallet |  |
| zupf, zupfer | pluck |  |
| daempfer | damper |  |
| daempfung | damping |  |
| ungedaempft | undamped |  |
| gedaempft | damped |  |
| mitschwingen | sympatheticResonance |  |
| schwingung, schwingungen | oscillation |  |
| schwebung | beating |  |
| umlauf | roundTrip |  |
| wellenleiter | waveguide |  |
| welle, wellen | wave |  |
| wellenform | waveform |  |
| kurvenform | waveShape |  |
| mode, moden | mode |  |
| antwort | response |  |
| abstrahlung | radiation |  |
| kopplung, koppel | coupling |  |
| verlust | loss |  |
| guete | qFactor |  |
| dichte | density |  |
| masse | mass |  |
| kraft, kraefte | force |  |
| druck | pressure |  |
| fluss | flow |  |
| luft | air |  |
| hohlraum | cavity |  |
| oeffnung | opening |  |
| energie | energy |  |
| leistung | power |  |
| periode | period |  |
| verstaerkung | gain |  |
| schnitt | cut |  |
| durchmesser | diameter |  |
| abschluss | termination |  |
| loch, loecher | hole |  |
| rand | rim | in der Oberfläche border |
| feder | spring |  |
| biegung | bend |  |
| steife | stiffness |  |
| auslenkung | displacement |  |
| kontakt | contact |  |
| anregung | excitation |  |
| abklingen | decay |  |
| ausklang | releaseTail |  |
| anstieg | rise |  |
| abfall | falloff |  |
| huelle, huellen | envelope |  |
| einschwingen | attackTransient |  |
| dauerton | sustainedTone |  |
| impedanz | impedance |  |
| resonanz | resonance |  |
| volumen | volumeM3 | Rauminhalt, nicht Lautstärke |
| holz | wood |  |
| glas | glass |  |
| fluegel | grandPiano |  |
| klavier | piano |  |
| harfe, harfen | harp |  |
| hebel | lever | Vibratohebel = tremoloArm |
| finger | finger |  |
| netz | mesh |  |
| abgriff | tap |  |
| hoerort, hoerorte | listeningPoint |  |
| bauplan | buildPlan |  |
| werkstoff | material |  |
| mensur | scaleLength |  |
| bespannt | strung |  |
| rueckwirkung | backReaction |  |
| ueberabtastung | oversampling |  |

## 6. Rechnen und Messen

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| wert, werte | value |  |
| zahl, zahlen | number |  |
| anzahl | count |  |
| nummer | index | wo es eine Stelle zählt; sonst number |
| ganzzahl | integer |  |
| kommazahl | decimal |  |
| komplex | complex |  |
| summe, summen | sum |  |
| betrag | magnitude |  |
| faktor | factor |  |
| anteil | share |  |
| teil, teile | part |  |
| nenner | denominator |  |
| wurzel | root |  |
| winkel | angle |  |
| gerade, geraden | straightLine | das Wort „gerade“ = just |
| quadrat | square |  |
| kurve, kurven | curve |  |
| punkt, punkte, punkten | point |  |
| stelle, stellen | position | Ort in Zeit oder Reihe; Nachkommastelle = digit |
| abstand, abstaende | distance |  |
| spanne | span |  |
| versatz | offset |  |
| verzug | delay |  |
| vorlauf | preRoll |  |
| nachklang | tail |  |
| laenge, laengen | length |  |
| breite | width |  |
| hoehe, hoehen | height |  |
| tiefe | depth |  |
| dicke | thickness |  |
| groesse, groessen | size | Messgröße = quantity |
| flaeche | area | gezeichnete Fläche = canvas |
| weite | extent |  |
| richtung | direction |  |
| steigung | slope |  |
| gewicht, gewichte | weight |  |
| mittel | mean |  |
| median | median |  |
| spitze, spitzen | peak |  |
| grenze, grenzen | limit |  |
| schwelle, schwellen | threshold |  |
| toleranz | tolerance |  |
| abweichung, abweichungen | deviation |  |
| streuung, streu | spread |  |
| schwankung | fluctuation |  |
| zufall | random |  |
| saat | seed |  |
| verhaeltnis | ratio |  |
| prozent | percent |  |
| einheit | unit |  |
| messung, messungen | measurement |  |
| gemessen | measured |  |
| messfall | measurementCase |  |
| messkette | measurementChain |  |
| auswertung, auswertungen | evaluation |  |
| bewertung | rating |  |
| bezug | reference |  |
| referenz | reference |  |
| vergleich | comparison |  |
| abgleich | matching |  |
| rechnung | calculation |  |
| rechenzeit | computeTime |  |
| rechenfassung | algorithmVersion |  |
| gesetz | law |  |
| struktur, strukturen | structure |  |
| statistik | statistics |  |
| suche | search |  |
| kandidat, kandidaten | candidate |  |
| residuen | residuals |  |
| iterationen | iterations |  |
| beiwert, beiwerte | coefficient |  |
| eigenloeser | eigenSolver |  |
| eigenzerlegung | eigenDecomposition |  |
| ausgleich | leastSquares |  |
| glied, glieder | term |  |
| tiefpass | lowPass |  |
| hochpass | highPass |  |
| frequenz, frequenzen | frequency |  |
| band, baender | band |  |
| skala | scale |  |
| drehung | rotation |  |
| diagonale | diagonal |  |
| ebene, ebenen | plane | Zeichenebene = layer |
| zylinder | cylinder |  |
| dreieck | triangle |  |
| rechteck | rectangle |  |
| ecke, ecken | corner |  |
| kante, kanten | edge |  |
| mitte | center |  |
| staerke, staerken | strength |  |
| menge | amount |  |
| raum | space |  |
| weg | path | Dateipfad = filePath; Signalweg = signalPath |
| strecke | stretch |  |
| ort, orte | place |  |
| stille, ruhe | silence | Ruhe der Saite = rest |
| profil | profile |  |
| logarithmisch | logarithmic |  |
| gerundet | rounded |  |
| verteilung | distribution |  |
| schwerpunkt | centroid |  |
| messwerte | measuredValues |  |

## 7. Daten und Ablauf

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| datei, dateien | file |  |
| ordner | folder |  |
| pfad, pfade | path |  |
| wurzelordner | rootFolder |  |
| endung | extension |  |
| inhalt | content |  |
| daten | data |  |
| eintrag, eintraege | entry |  |
| liste, listen | list |  |
| reihe, reihen | series | Effektreihe = chain; Notenreihe = row |
| tabelle | table |  |
| tafel | table | Parametertafel = parameterTable |
| zeile, zeilen | line | Text; in der Oberfläche row |
| spalte, spalten | column |  |
| feld, felder | field |  |
| zelle | cell |  |
| schluessel | key |  |
| taste, tasten | key | Klavier und Tastatur; Schlüssel einer Datei auch key, im selben Bereich fileKey |
| kennung, kennungen | id |  |
| name, namen | name |  |
| nennung | soundRef | Text wie inst:… oder lib:…; allgemein ref |
| verweis | link | Verweis auf einen Klang = soundRef |
| angabe, angaben | spec |  |
| auskunft | info |  |
| vorgabe, vorgaben | defaultValue | default allein ist Schlüsselwort |
| vorlage, vorlagen | template | Vorlage eines Instruments = preset; template allein ist Schlüsselwort |
| fassung | version | Dateiformat = formatVersion |
| abdruck | fingerprint |  |
| herkunft | origin |  |
| quelle, quellen | source |  |
| beleg | evidence |  |
| belegkraft | evidenceLevel |  |
| hinweis | hint |  |
| meldung, meldungen | message |  |
| bericht | report |  |
| befund, befunde | finding |  |
| fehler | error |  |
| grund | reason |  |
| frage | question | im Dialog prompt |
| antwortzeit | responseTime |  |
| ergebnis | result |  |
| zustand | state |  |
| stand | status | Fassung eines Inhalts = revision |
| sitzung | session |  |
| umgebung | environment |  |
| einstellung, einstellungen | settings |  |
| option, optionen | options |  |
| auftrag | job |  |
| ablauf | procedure |  |
| lauf, laeufe, laufe | run |  |
| abbruch | cancel |  |
| fortschritt | progress |  |
| warteschlange | queue |  |
| speicher | memory | Zwischenspeicher = cache |
| ablage | store |  |
| sammlung | collection |  |
| puffer | buffer |  |
| block, bloecke | block |  |
| abschnitt, abschnitte | section |  |
| ausschnitt | excerpt |  |
| bereich, bereiche | range | Wertebereich; Bereich der Daten = area |
| teilung | division |  |
| kopie | copy |  |
| paket | package |  |
| archiv | archive |  |
| austausch | exchange |  |
| sicherung | backup |  |
| sperre | lock |  |
| faden | thread |  |
| uhr | clock |  |
| zeit, zeiten | time |  |
| dauer | duration |  |
| sekunde, sekunden | seconds |  |
| beginn, anfang | start |  |
| ende, enden | end |  |
| folge | sequence |  |
| ordnung | order | Ordnung eines Filters; Reihenfolge ebenso |
| reihenfolge | order |  |
| gruppe, gruppen | group |  |
| art, arten | kind |  |
| klasse | class | class allein ist Schlüsselwort; Instrumentenklasse = family |
| rolle, rollen | role |  |
| knoten | node |  |
| baum | tree |  |
| eltern | parent |  |
| stamm | trunk |  |
| kontext | context |  |
| vertrag | contract |  |
| beobachter | observer |  |
| dienst, dienste | service |  |
| erzeuger | producer |  |
| erzeugung | creation |  |
| fabrik | factory |  |
| treffer | match |  |
| marke, marken | marker |  |
| merker | flag | gemerkte Datei = memo |
| zaehler | counter |  |
| zeiger | pointer | Mauszeiger = cursor |
| haken | checkBox | gesetzt = checked; an der Kurve hook |
| vorsatz | prefix |  |
| wahl, auswahl | selection |  |
| wechsel | change |  |
| aenderung, aenderungen | change |  |
| uebergang | transition |  |
| sprung, spruenge | jump |  |
| verlauf | course | zeitlicher Verlauf = contour; Farbverlauf = gradient; Chronik = history |
| umrechnung | conversion |  |
| umsetzung | implementation | MIDI = conversion |
| umsetzer | resampler |  |
| skript | script |  |
| schrift | font |  |
| zeichen | character |  |
| text, texte | text |  |
| worte, wort | word |  |
| titel | title |  |
| gestalt | layout |  |
| nutzer, benutzer | user |  |
| anwendung | application |  |
| programm | program |  |
| werkzeug | tool |  |
| steuerung, steuer | controller |  |
| bedienung | operation |  |
| regel | rule |  |
| regelwerk | ruleset |  |
| probe | probe |  |
| waechter | guard |  |
| ziel, ziele | target |  |
| komposition | composition |  |
| stueck, stuecke | piece | Musik; Ausschnitt eines Clips = segment |
| vorschlag | suggestion |  |
| aktion | action |  |
| fall, faelle | case |  |
| eingang | input |  |
| ausgang | output |  |
| eingabe, eingaben | input |  |
| seite | page | Rand = side |
| ereignis | event |  |
| wiedergabe | playback |  |
| latenz | latency |  |
| abruf | fetch |  |
| argumente | arguments |  |
| aufzaehlung | enumeration |  |
| hilfe | helper |  |
| beschreibung | description |  |
| leser | reader |  |
| nutzung | usage |  |
| bau | build |  |
| instanz | instance |  |
| abnahme | acceptance | am Instrument pickupPoint |
| beispiel | example |  |
| aufruf, aufrufe | call |  |
| kuerzel | shortcut |  |
| unterschied | difference |  |
| versuch | attempt |  |
| geraet | device |  |
| verbindung | connection |  |
| objekt | object |  |
| laufzeit | runtime |  |
| protokoll | log |  |
| projekt | project |  |
| platz, plaetze | slot |  |
| stapel | batch |  |
| warnung | warning |  |
| kosten | cost |  |
| sichttest | sichttest | Name des Werkzeugs, bleibt |
| hoertest | hoertest | Name des Werkzeugs, bleibt |
| wirkung | effect | Einfluss; Klangeffekt = effect |
| effekt, effekte | effect |  |
| instrument, instrumente | instrument |  |
| paar, paare | pair |  |
| huelse | wrapper |  |
| pappe, papp | fake |  |

## 8. Oberfläche und Bild

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| fenster | window |  |
| ansicht | view |  |
| anzeige | display |  |
| bild, bilder | image | im Zeitablauf frame |
| bildquelle | imageSource |  |
| zeichnung | drawing |  |
| flaechenbild | canvasImage |  |
| knopf, knoepfe | button |  |
| regler | control | Schieberegler = slider |
| schalter | switchControl | switch allein ist Schlüsselwort |
| schieber | slider |  |
| menue | menu |  |
| kasten, kaesten | box |  |
| rahmen | frame |  |
| farbe, farben | color |  |
| farbreihe, farbreihen | colorSeries |  |
| linie, linien | line |  |
| form, formen | shape |  |
| kontur, konturen | contour |  |
| schicht, schichten | layer |  |
| blende, blenden | fade |  |
| ueberlagerung | overlay |  |
| ueberlappung | overlap |  |
| anker | anchor |  |
| geste | gesture |  |
| rechtsklick | rightClick |  |
| klick | click |  |
| leuchte | indicatorLight |  |
| vorschau | preview |  |
| rueckfrage | confirmation |  |
| zeichenform | drawShape |  |
| masken, maske | mask |  |
| schatten | shadow |  |
| kamera | camera |  |
| geometrie | geometry |  |
| darstellung | rendering |  |
| umriss | outline |  |
| muellkorb, papierkorb | trash |  |
| favorit, favoriten | favorite |  |
| bearbeitung | editing |  |

## 9. Verben in Funktionsnamen

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| setze, setzen | set |  |
| hole, holen | get |  |
| lies, lesen | read |  |
| schreibe, schreiben | write |  |
| lade, laden | load |  |
| speichere, speichern | save |  |
| rechne, rechnen | compute |  |
| baue | build |  |
| zeige, zeigen | show |  |
| zeichne | draw |  |
| finde | find |  |
| waehle | select |  |
| pruefe | check |  |
| messe, miss | measure |  |
| melde | report | an Beobachter notify |
| starte | start |  |
| beende | finish |  |
| halte, halten | hold |  |
| warte, warten | wait |  |
| fuege | add | einfügen = insert |
| einfuegen | insert |  |
| entferne | remove |  |
| loesche, loeschen | delete | delete allein ist Schlüsselwort: deleteX |
| leere, leeren | clear |  |
| aendere | change |  |
| verschiebe, verschieben | move |  |
| kopiere | copy |  |
| nimm, nehmen | take |  |
| uebernimm | apply | vom anderen Objekt adopt |
| erzeuge | create |  |
| bereite | prepare |  |
| fuelle | fill |  |
| oeffne, oeffnen | open |  |
| schliesse | close |  |
| schalte | toggle |  |
| markiere | mark |  |
| merke, merken | remember |  |
| folge (dem), folgt | follow |  |
| sortiere, sortiert | sort |  |
| zaehle | count |  |
| runde auf | roundUp |  |
| umbenennen | rename |  |
| ersetze, ersetzen | replace |  |
| importiere | import |  |
| exportiere | export |  |
| fuehre, fuehrt | lead | führe aus = execute |
| haenge | attach | anhängen = append |
| loese | solve | lösen einer Verbindung = detach |
| bearbeiten | edit |  |
| abbrechen | cancel |  |
| rueckgaengig | undo |  |
| gleiten | glide |  |
| ausblenden | hide |  |

## 10. Eigenschaften und Füllwörter

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| ist, sind | is |  |
| hat | has |  |
| darf | may |  |
| mit | with |  |
| ohne | without |  |
| von, vom | from | von … bis = from … to; Besitz = of |
| bis | to |  |
| zu, zum, zur | to |  |
| nach | after | Ziel = to |
| vor | before |  |
| vorher | before |  |
| nachher | after |  |
| bei, beim | at |  |
| auf | on |  |
| aus | from | Zustand = off |
| an | on | Ort = at |
| in, im | in |  |
| fuer | for | for allein ist Schlüsselwort |
| je | per |  |
| und | and | nur im Wortinnern |
| nur | only |  |
| nicht | not | nur im Wortinnern |
| kein, keine, keiner | no |  |
| alle, alles | all |  |
| ein, eins, einer | one |  |
| erste, erster, erstes | first |  |
| letzte, letzter | last |  |
| naechste, naechster | next |  |
| vorige | previous |  |
| zweite, zweiter | second |  |
| neu, neuer | new | new allein ist Schlüsselwort |
| alt | old |  |
| jetzt | now |  |
| zuletzt | mostRecent |  |
| gleich, gleiche | same |  |
| eigen, eigene, eigener, eigenes | own |  |
| beste, bester | best |  |
| groesste, groesster | largest |  |
| kleinster | smallest |  |
| hoechste, hoechstens | max |  |
| mindestens | min |  |
| oben | top |  |
| unten | bottom |  |
| links | left |  |
| rechts | right |  |
| vorn | front |  |
| hinten | back |  |
| innen, innere | inner |  |
| aussen | outer |  |
| leer | empty |  |
| voll | full |  |
| offen, offene | open |  |
| fertig | done |  |
| bereit | ready |  |
| laut | loud |  |
| leise, leiser | soft |  |
| hoch | high |  |
| tief | low |  |
| weich | soft | im selben Bereich wie leise: smooth |
| halb | half |  |
| roh | raw |  |
| gesamt | total |  |
| einzeln, einzel | single |  |
| doppelt | double |  |
| spaet | late |  |
| frueh | early |  |
| quer | transverse |  |
| laengs | longitudinal |  |
| senkrecht | vertical |  |
| waagrecht | horizontal |  |
| gueltig | valid |  |
| ungueltig | invalid |  |
| sichtbar | visible |  |
| bekannt | known |  |
| gewaehlt, gewaehlte, gewaehlter | selected |  |
| geaendert | changed |  |
| gelesen | read |  |
| geladen | loaded |  |
| gesetzt | isSet |  |
| gespeichert | saved |  |
| gefunden | found |  |
| gemeldet | reported |  |
| gehalten | held |  |
| gezeigt | shown |  |
| gespielt | played |  |
| mitgeliefert, mitgelieferte | bundled | wie *Bundled Data* in der Oberfläche |
| eingefroren | frozen |  |
| geplant | planned |  |
| verlangt | requested |  |
| fehlt, fehlend | missing |  |
| laeuft, laufend, laufender, laufenden, laufendes | running |  |
| zusatz | extra |  |
| zurueck, rueck | back |  |
| ueber | above | Thema = about |
| unter | below |  |
| zwischen | between |  |
| durch | through |  |
| gegen | against |  |
| neben | beside |  |
| seit | since |  |
| allein | alone |  |
| hier | here |  |
| beide | both |  |
| andere, anderer | other |  |
| drei | three |  |
| vier | four |  |
| falsch | wrong |  |
| genau | exact |  |
| weiter | further |  |
| aktiv, aktive | active |  |
| aktuell | current |  |
| vorhanden | present |  |
| erlaubt | allowed |  |
| erkannt | detected |  |
| bearbeitet | edited |  |
| berechnet, gerechnet | computed |  |
| geprueft | checked |  |
| gemerkt, gemerkte | remembered |  |
| gezeichnet | drawn |  |
| gebunden, gebundene | slurred |  |
| markiert, markierte | marked |  |
| belegt | occupied | mit Quelle = sourced |
| kaputt | broken |  |
| verworfen | discarded |  |
| veraltet, veraltete | stale |  |
| eindeutig | unique |  |
| moeglich | possible |  |
| frei, freie, freier | free |  |
| viele | many |  |
| mehr | more |  |
| spaeter | later |  |
| bisher | soFar |  |
| blau | blue |  |
| gruen | green |  |
| rot | red |  |
| spielt, klingt | isPlaying |  |
| wartet | isWaiting |  |
| steht | isStopped | „steht im …“ = exists |
| passt | fits |  |
| trifft | hits |  |
| haelt | holds |  |
| behalten | keep |  |

## 11. Ergänzt in B0

Von der Cloud-Sitzung nach §1 entschieden; deckt die Wortteile, die in mindestens drei Bezeichnern vorkommen.

| Deutsch | Englisch | Bemerkung |
|---|---|---|
| der, die, das, des, den | of | im Namen meist weglassen |
| kopf | header | Kopf einer Datei oder Zeile; Tonabnehmerkopf = head |
| songtext | lyrics |  |
| spiel | performance | gespielter Vortrag; Luft im Spalt = clearance |
| fest, feste, fester | fixed |  |
| richte | align | richte ein = setUp; Werte richten = sanitize |
| soll | expected | Zielwert = target; Vergleich im Test = expected |
| zwei | two |  |
| mitschwing | sympathetic |  |
| ganz, ganze | whole |  |
| stoss, stoesse | impulse |  |
| spiele, spielen | play |  |
| typ, typen | type |  |
| grad | degrees | Winkel; Ordnung = degree |
| lege | place | lege ab = store; lege an = create |
| glatt | smooth |  |
| gitarre, gitarren | guitar |  |
| modell | model |  |
| lang, lange | long | long allein ist Schlüsselwort: longText, longRun |
| dynamik | dynamics |  |
| fein, feinste | fine | feinste = finest |
| pedale | pedals |  |
| diskant | treble |  |
| sicht | view |  |
| lese | read |  |
| wie | as | wieOft = howOften |
| stimm | tuning | vocal bei Gesang |
| spektrum | spectrum |  |
| mess | measurement |  |
| ziehe, zieh | drag | ab = subtract, an = tighten |
| schiebe, schieben | slide | Maus = drag |
| farb | color |  |
| kurz | short | short allein ist Schlüsselwort: brief |
| knick | kink |  |
| gesehen | seen |  |
| gut | good |  |
| flageolett | flageolet |  |
| posaune | trombone |  |
| such, suchen | search |  |
| zerlege | split |  |
| stumm | muted |  |
| gleit | glide |  |
| traeger | carrier | Halter = holder; Balken = beam |
| mal | times |  |
| kueh | kueh | Kühreihen, Eigenname |
| harmonische | harmonic |  |
| rang | rank |  |
| kreis | circle |  |
| trompete | trumpet |  |
| alte, alter | old |  |
| spalt | gap |  |
| fremd, fremde | foreign |  |
| davor | before |  |
| wunsch | request |  |
| hell | bright |  |
| pruef, pruefung | check |  |
| gross | large |  |
| samen | seed |  |
| spielweisen | articulations |  |
| haupt | main |  |
| vergiss | forget |  |
| aktualisiere | update |  |
| ausblend, ausblende | fadeOut |  |
| einblend, einblende | fadeIn |  |
| loslassen | release |  |
| geber | provider |  |
| vorab | ahead |  |
| scheibe | slice |  |
| hoerbar | audible |  |
| vokal | vowel |  |
| proben | probes |  |
| klein | small | small ist ein Makro von Windows: tiny oder genauer |
| spielbar, spielbare | playable |  |
| gezogen | dragged | barre = dragged; Saite = pulled |
| griffe | grips | Mausgriffe = handles |
| schlagzeug | drums |  |
| springe | jump |  |
| nennt | names |  |
| beginne, beginnt | begin |  |
| lief | wasRunning |  |
| beenden | quit | Aktion beenden = finish |
| zuerst | first |  |
| hinzu | added |  |
| traegt | carries |  |
| gesungen | sung |  |
| erbe | inherited |  |
| effektiv | effective |  |
| vorwaerts | forward |  |
| rueckwaerts | backward |  |
| abo | subscription |  |
| federn | springs |  |
| luftraum | airCavity |  |
| gemeinsam | shared |  |
| weit | wide | Entfernung = far |
| anlauf | startUp |  |
| schwarz | black |  |
| weiss | white |  |
| kadenz | cadence |  |
| runden | rounds | Rechnen = rounding |
| strahl | jet |  |
| grob | coarse |  |
| teppich | noiseFloor |  |
| laute | lute |  |
| mische, misch, mischung | mix |  |
| mischer | mixer |  |
| dekodierer | decoder |  |
| dekodier | decode |  |
| endungen | extensions |  |
| wiederaufnahme | resume |  |
| meldet | reports |  |
| bearbeite | edit |  |
| vorbereitet | prepared |  |
| vorbereitung | preparation |  |
| nahe | near |  |
| getroffen | hit |  |
| kamm | comb |  |
| glaetten, glaette | smooth |  |
| maus | mouse |  |
| mindest | minimum |  |
| vergleichs, vergleiche | comparison |  |
| runter | down |  |
| rausch | noise |  |
| uebertragung | transfer |  |
| steig | rise |  |
| untergrenze | lowerLimit |  |
| obergrenze | upperLimit |  |
| entwirf | design |  |
| entwurf | design |  |
| skalar | scalar |  |
| abw | deviation |  |
| fuell, fuellen | fill |  |
| rendere | render |  |
| luecke, luecken | gap |  |
| stern | star |  |
| diagramm | diagram |  |
| nimmt | takes |  |
| stahl | steel |  |
| drehfeder | torsionSpring |  |
| ergaenze | complete | Liste ergänzen = add |
| achtel | eighth |  |
| tiefster, tiefst | lowest |  |
| hoechster, hoechst | highest |  |
| folgen | follow |  |
| meine | mine |  |
| vergeben | taken |  |
| medien | media |  |
| modus | mode |  |
| gewaehltes | selected |  |
| wende | apply | wende an = apply |
| ordne | arrange | zuordnen = assign |
| wieder | again | stelle wieder her = restore |
| versetze | shift |  |
| huell | envelope |  |
| nichts | nothing |  |
| erledigt | done |  |
| oktav | octave |  |
| geklickt | clicked |  |
| ausgabe | output |  |
| streifen | strip |  |
| sichern | save |  |
| geblasen | blown |  |
| bindet, binde | slurs, slur | Daten = bind |
| benenne | rename | erstmals = name |
| stegpunkt, stegpunkte | bridgePoint |  |
| durchlaeufe | passes |  |
| schon | already |  |
| saege | sawtooth |  |
| klassik | classical |  |
| tonhoehenverlauf | pitchContour |  |
| rampe | ramp |  |
| zehntel | tenths |  |
| namens | name |  |
| bildschirm | screen |  |
| periodisch | periodic |  |
| neigung | tilt |  |
| deckel | cap |  |
| zugabe | extra |  |
| klangfarbe | timbre |  |
| hoerschwellen | hearingThresholds |  |
| mobilitaet | mobility |  |
| krag | overhang |  |
| hinweise | hints |  |
| klassen | classes | Instrumente = families |
| liest | reads |  |
| erst | first |  |
| bewegt | moved |  |
| halbe | half |  |
| mund | mouth |  |
| rippe, rippen | rib |  |
| lagen | placements |  |
| sechs | six |  |
| tiefer | lower |  |
| hoeher | higher |  |
| massstab | scale |  |
| faser | grain |  |
| hin | there |  |
| ungemessen | unmeasured |  |
| gehoert | belongsTo |  |
| naturton | naturalTone |  |
| linke | left |  |
| techniken | techniques |  |
| vorschlaege | suggestions |  |
| dauern | durations |  |
| schneide | cut |  |
| liegt | lies |  |
| fund | find | Substantiv = foundItem oder match |
| anspielen | audition |  |
| signatur | signature |  |
| seitenweise | pageWise |  |
| flaechen | areas |  |
| familie | family |  |
| verzoegerung | delay |  |
| uebernehme | apply |  |
| fehlgeschlagen | failed |  |
| fragen | ask |  |
| abfragen | queries |  |
| zeichnen | draw |  |
| gelegt | placed |  |
| gewechselt | changed |  |
| arbeit | work |  |
| messen | measure |  |
| schliessen | close |  |
| stoppe | stop |  |
| ruht | isResting |  |
| auch | also |  |
| verwirf | discard |  |
| abgeloest | replaced |  |
| frisch | fresh |  |
| klicke | click |  |
| voraus | ahead |  |
| drehe | rotate |  |
| zeitraum | timeSpan |  |
| formanten | formants |  |
| loescht | deletes |  |
| fehlende | missing |  |
| entfernen | remove |  |
| nahtlos | seamless |  |
| grau | gray |  |
| noch | still |  |
| anschlagart | strokeKind |  |
| ziffer | digit |  |
| atmet | breathes |  |
| gleitet | glides |  |
| greifbar | grabbable |  |
| rechen | compute |  |
| kuerzeste | shortest |  |
| laengste, laengster | longest |  |
| auslassen | skip |  |
| laufende | running |  |
| platzhalter | placeholder |  |
| vermerk | note | genauer: remark |
| bewegung | motion |  |
| hinter | behind |  |
| flach | flat |  |
| normiere | normalize |  |
| kolben | piston |  |
| gezupft | plucked |  |
| bewerte | rate |  |
| aufgabe | task |  |
| ventile, ventil | valve |  |
| hart | hard |  |
| momentan | momentary |  |
| kegel | cone |  |
| wirbel | tuningPeg | Trommel = roll |
| loeser | solver |  |
| spannung | tension |  |
| belag | padding |  |
| reflexion | reflection |  |
| abstrahl | radiation |  |
| kausal, kausaler | causal |  |
| angepasst | fitted |  |
| vierfuss | fourFoot |  |
| saitenlage | stringAction |  |
| formate | formats | Seitenverhältnis = aspects |
| urteil | verdict |  |
| zweit | second |  |
| gebaut | built |  |
| variation | variation |  |
| deckung | coverage |  |
| literale | literals |  |
| untergrund | background |  |
| pruefbar | checkable |  |
| nachfolger | successor |  |
| rumpf | body | einer Funktion; kollidiert mit Korpus: codeBody |
| stempel | stamp |  |
| karte, karten | card |  |
| aspekt | aspect |  |
| sammeln | collect |  |
| sammlungen | collections |  |
| seiten | pages | Rand = sides |
| danach | after |  |
| schnappschuss | snapshot |  |
| mikrofon | microphone |  |
| gegriffen | fretted |  |
| figur | figure |  |
| aufwaerts | upward |  |
| abwaerts | downward |  |
| melodie | melody |  |
| akzent | accent |  |
| geschrieben | written |  |
| abb | figure | Abbildung einer Quelle |
| gew | weight |  |
| bleibt, bleiben | stays |  |
| zusammen | together |  |
| schall | sound | genauer: soundPressure, soundField |
| oeffnungen | openings |  |
| muendung | mouthOpening |  |
| nachbar | neighbor |  |
| katalog | catalog |  |
| groesstes | largest |  |
| gekappt | truncated |  |
| floete | flute |  |
| anders | different |  |
| pauke | timpani |  |
| akkordeon | accordion |  |
| einsaetze | onsets |  |
| geholt | fetched |  |
| ersatz | fallback |  |
| importierte | imported |  |
| aktuelle, aktuellen, aktueller | current |  |
| sperrliste | blockList |  |
| dateiname | fileName |  |
| funktion | function |  |
| begrenze | clamp |  |
| geraete | devices |  |
| abspielbares | playable |  |
| abspielstelle | playhead |  |
| abspiel | playback |  |
| immer | always |  |
| wanduhr | wallClock |  |
| anlegen | create |  |
| ausser | except |  |
| schalten | toggle |  |
| ziehbar | draggable |  |
| exportieren | export | exportX, export ist Schlüsselwort |
| brich | abort |  |
| bearbeitbar | editable |  |
| anfasser | handle |  |
| misst | measures |  |
| wenn | when | if ist Schlüsselwort |
| selbst | self |  |
| leinwand | canvas |  |
| sicher | safe | stelle sicher = ensure |
| aktionen | actions |  |
| diese | these |  |
| parkplatz | parkingSlot |  |
| gemischt | mixed |  |
| ersetzt | replaced |  |
| verschiebung | shift |  |
| erkenne, erkennen | detect |  |
| dupliziere | duplicate |  |
| leucht | glow |  |
| klicks | clicks |  |
| tonkern | toneCore |  |
| klingende | sounding |  |
| hysterese | hysteresis |  |
| korrektur | correction |  |
| verbinde | connect |  |
| verbunden | connected |  |
| beendet | finished |  |
| kopieren | copy |  |
| verfahren | method |  |
| geloescht | deleted |  |
| gleitend | sliding |  |
| einmal | once |  |
| abgebrochen | cancelled |  |
| enthalten | contained |  |
| stift | pen |  |
| angefangen | started |  |
| wiederherstellen | restore |  |
| weggefallen | dropped |  |
| gespiegelt | mirrored |  |
| referenzton | referenceTone |  |
| legende | legend |  |
| artikulations | articulation |  |
| bindungs | slur |  |
| manuale, manual | manuals |  |
| bibliothek | library |  |
| abgegeben | handedOver |  |
| taktart | timeSignature |  |
| vorrang | priority |  |
| laedt | isLoading |  |
| raeume, raeume auf | cleanUp | Räume = rooms |
| verlange | request |  |
| dateiwahl | fileChoice |  |
| schaetzung | estimate |  |
| packe | pack |  |
| gelaufen | elapsed |  |
| letztes | last |  |
| senke | sink |  |
| tonform | toneShape |  |
| sich | — | weglassen |
| oder | or | or ist Schlüsselwort, nur im Wortinnern |
| hochwasser | highWater |  |
| beruehrt | touched |  |
| komponenten | components |  |
| woerter | words |  |
| sektion | section |  |
| befehl | command |  |
| lautester | loudest |  |
| kleinste | smallest |  |
| gibt | exists | gibtX = hasX |
| versuche | attempts |  |
| abtastung | sampling |  |
| mehrfach | multiple |  |
| differenz | difference |  |
| naechstes | next | räumlich = nearest |
| antworten | responses |  |
| geschlossen | closed |  |
| logik | logic |  |
| schub | thrust | genauer nach Zusammenhang |
| wand | wall |  |
| verdichte | condense |  |
| empfaenger | receiver |  |
| rund | round |  |
| attrappe | dummy |  |
| puls | pulse |  |
| dicht | dense | dicht verschlossen = sealed |
| getappt | tapped |  |
| lauter | louder |  |
| faktoren | factors |  |
| direkt, direkte | direct |  |
| aufwand | effort |  |
| gesteuert | controlled |  |
| endlich | finite |  |
| mittlere, mittlerer | mean | räumlich = middle |
| schwer | heavy |  |
| mundstueck | mouthpiece |  |
| stimmzug | tuningSlide |  |
| hub | stroke | genauer: lift |
| ruhig | quiet |  |
| wahr | true | true ist Schlüsselwort: trueValue |
| widerstand | resistance |  |
| schlimmst | worst |  |
| exakt | exact |  |
| faltung | convolution |  |
| kaputter | broken |  |
| admittanz | admittance |  |
| baeuche | antinodes |  |
| gestuetzt | supported |  |
| reifen | hoop |  |
| lautenzug | buffStop |  |
| zusage | guarantee |  |
| wellenzahl | wavenumber |  |
| netzgeber | meshProvider |  |
| zwangskanten | constraintEdges |  |
| akustisch | acoustic |  |
| kurvig | curved |  |
| musik | music |  |
| neustart | restart |  |
| rueckseite | backSide |  |
| ansatz | approach | Bläser = embouchure; Bogen = attack |
| leitwert | conductance |  |
| saitenlast | stringLoad |  |
| passiv | passive |  |
| rundung | rounding |  |
| toleranzen | tolerances |  |
| eigenfrequenz | naturalFrequency |  |
| lager | support | Vorrat = stock |
| verhaeltnisse | ratios |  |
| durchgriff | passThrough |  |
| bremsung | braking |  |
| abkling | decay |  |
| tangente | tangent |  |
| tastendruck | aftertouch | Messung am Klavichord = keyPressure |
| hochlauf | runUp |  |
| chors | course |  |
| zupfort | pluckPoint |  |
| harfensaite | harpString |  |
| kuenstler | artist |  |
| einbrenn | burnIn |  |
| messlauf | measurementRun |  |
| griffbrettrand | fretboardEdge |  |
| naht | seam |  |
| nahtstelle | seam |  |
| schwelle | threshold |  |
| belege | evidence | Textbelege; Hörbeleg = audioProof |
| kennlinie | characteristicCurve |  |
| einspeisung | drive |  |
| umlaufzeit | roundTripTime |  |
| eigenform | modeShape |  |
| wirkungsgrad | efficiency |  |
| chor (Zunge) | rank | Register des Akkordeons; sonst course |
| setzen (Messung) | fitting | `messung::setzen` → `measure::fitting` |
| boden (Messung) | floor | noiseFloor; der hölzerne = soundboard |
| takt (Abtastung) | tick | Schritt einer Rechenschleife |
| stoss (Blech) | tonguing |  |
| daempfer (Blech) | mute |  |
| zerlege (Text) | parse | `parseTone`; Zahlen zerlegen = split, Matrizen = decompose |
| festhalten (Clip) | pin | im Composer |

Namensräume: `messung` → `measure`, `papp` → `fake`, `modelltest` → `modeltest`, `mitgeliefert` → `bundled`, `datensicherung` → `databackup`,
`shadervorlagen` → `shadertemplates`, `feldtabelle` → `fieldtable`, `parambaum` → `paramtree`, `suchordner` → `searchfolders`, `zufall` →
`randomness`, `saat` → `seed`, `dynamik` → `dynamics`, `umlauf` → `roundtrip`. Skripte hängen an Namen, die sonst eine Funktion von Python
verdeckten, einen Unterstrich an (`list_`).

## 12. Fachwörter in der deutschen Oberfläche

Die Einträge stehen in `projects/apps/LumiViz/language/lumiviz_de.ts`. Was in beiden Sprachen gleich lautet, führt `tools/lang/same_ok.txt` mit
Grund.

| Englisch | In der deutschen Oberfläche | Bemerkung |
|---|---|---|
| Loop, Clip, Take | bleibt englisch | Musiksprache |
| Sample, Kit | bleibt englisch |  |
| Mute, Solo, Pan, Gain, Limiter | bleibt englisch | Mischpult |
| Pitch, Bend, Vibrato, Expression | bleibt englisch | Spielweisen und Spuren; *Pitch* einer Kamera heißt Neigung |
| Attack, Decay, Sustain, Release | bleibt englisch | Hüllkurve; das Pedal heißt ebenfalls Sustain |
| Drive, Feedback, Sidechain | bleibt englisch | Effekte im Clip |
| Swing, Strum, Slide, Growl, Fall, Doit | bleibt englisch | Spielanweisungen |
| Preset, Playlist, Player, Visualizer | bleibt englisch |  |
| Beat | bleibt englisch | in der Bildseite; im Takt der Schlag |
| Frame, Shader, Mesh, Warp, Blend | bleibt englisch | Bildtechnik |
| Namen der Effekte und Module | bleibt englisch | SuperScope, Set Render Mode …; sie stehen so in AVS, MilkDrop und den Dateien |
| Namen von Presets, Farbverläufen, Vorlagen | bleibt englisch | sie stehen in den Dateien und gelten als Eigennamen |
| Namen eigener Dinge | bleibt, wie eingegeben |  |
| Akkordnamen, Rollen eines Kits | bleibt englisch | Werte der Dateien (`kick`, `hat`, `m7`) |
| Publish | Weitergeben |  |
| Track | Spur | bei einer Audiodatei die Nummer |
| Layer | Schicht | im Instrument; in Milkdrop die Ebene |
| Level | Pegel |  |
| Strength | Stärke |  |
| Effect Chain | Effektkette |  |
| Lyrics | Songtext |  |
| Gradient | Verlauf |  |
| Settings | Einstellungen |  |
| Core | Kern | gerechnetes Instrument |
