# Englische Codebasis — Glossar

> **Version:** 1.0.0  
> **Datum:** 2026-12-23 (Session 308)  
> **Typ:** Glossar zum [Plan](Englische_Codebasis_Plan.md), Schritt A1  
> **Status:** freigegeben von Patrik am 2026-12-23  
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
