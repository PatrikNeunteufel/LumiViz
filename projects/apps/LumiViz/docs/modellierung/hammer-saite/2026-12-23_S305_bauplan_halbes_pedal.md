# Bauplan: halbes Pedal an der Hammer-Saite (HP7-2 a, HP7-3 a, HP7-4 a)

> **Auftrag:** Stufe 31f, letzter offener Teil; Entscheide Patrik 2026-12-23 (S305)  
> **Grundlage:** [Herleitung](2026-12-23_S305_herleitung_halbes_pedal.md)  
> **Für:** eine Opus-Sitzung; der Plan enthält keine offenen Urteile. Was hier „gesetzt“ heißt, ist entschieden oder von Claude festgelegt und so benannt.  
> **Stand:** gebaut 2026-12-23 (S306); Schritt 3 abweichend: die 60 dB fallen über alle Stücke zusammen, nicht im langsamsten

## Regel

- u ist der Wert der Spur *Sustain* (HP7-3 a): 0 ganz gedämpft, 1 frei, auf 16 Stufen gerundet (u = Stufe / 16, Stufe 0 … 16).
- Liegt der Dämpfer einer Saite an (Taste los, nicht vom Sostenuto gehalten, Taste unter `undampedFrom`), gilt je Mode mit ihrer
  eigenen Rate σ und der Rate des Dämpfers σ_D (Kurve `damper`, wie heute):
  σ_neu = σ + (max(σ, σ_D) − σ) · g(u).
- g(u) = (1 − u)^2,5 im Nachklingen, g(u) = (1 − u) in der Berührung (HP7-2 a).
- Die Berührung dauert 0,16 s (`kTouchS`, gemessen an G3, für alle Tasten übernommen: Annahme). Sie beginnt, wenn der
  Dämpfer aus der freien Stellung auf die Saite kommt: beim Loslassen der Taste mit u < 1, und wenn u von 1 auf einen Wert
  unter 1 fällt, während die Taste los ist. Ein Wechsel zwischen zwei Stufen unter 1 beginnt keine Berührung (von Claude gesetzt).
- Mit u = 0 gilt g = 1 in beiden Abschnitten: der Ton rechnet Bit für Bit wie heute. Mit u = 1 ist g = 0: frei.
- Die Höhe in mm (0,9 bis 1,35 mm) kommt in der Rechnung nicht vor; sie steht nur in der Doku.

## Schritte

1. **Kern, Schnittstelle** (`InstrumentModels/hammer/HammerTone.hpp`): `HammerStrike` bekommt `std::vector<DamperPoint> daempfer`
   mit `{std::int64_t fromFrame; int stufe;}` (Stufe 0 … 16, aufsteigend nach `fromFrame`, der erste Punkt bei `hold` oder
   davor). Leer heißt wie heute: ab `hold` Stufe 0. Konstanten `kDamperSteps = 16`, `kDamperExponent = 2.5`,
   `kTouchS = 0.16`.
2. **Kern, Rechnung** (`HammerTone.cpp`): aus `hold` und `damper` eine Folge von Stücken `{fromFrame, g}` bilden (Berührung und
   Nachklingen nach der Regel oben; gleiche g hintereinander zusammenlegen). Die zwei freien Schleifen (mit Längskraft,
   ohne) nehmen je Stück den Pol exp((−σ_neu + iΩ)·Δt) statt `pol` / `poleDamper`; der Pol wird je Mode beim Eintritt in ein
   Stück gerechnet. Für g = 1 muss derselbe Ausdruck wie heute stehen (`std::min(λ.real(), −σ_D)`), für g = 0 `pol`.
3. **Kern, Länge** (`hammerTail`): der Nachklang rechnet mit dem langsamsten Stück nach `hold` (kleinstes g); mit leerem
   `damper` wie heute.
4. **Adapter** (`HammerCore.cpp`): eine Linie des Kerns `damper` (Bereich 0 … 1, Vorgabe 0) anmelden, wie die Linien *breath* und
   *lip* des Blechs (`CoreInfo::lines`), und ihre Punkte aus dem Auftrag in `HammerStrike::daempfer` umsetzen (Zeit in
   Frames, Wert auf Stufen gerundet). Die Linie erscheint nicht als eigene Spur im Editor: ihre Quelle ist die Spur *Sustain*
   (Schritt 5).
5. **Planung** (`loop/PedalPlan.cpp`, `toneInClip` und seine Aufrufer): für ein Instrument, dessen Auskunft die Linie `damper`
   trägt, den Verlauf von *Sustain* über den Ton lesen (`lineInTone` mit der Spur *Sustain*, vom Ende der Note bis zum Ende des
   Tons, in ms ab Anschlag, auf 16 Stufen; eine Rampe wird zu Stufen an den Stellen, an denen sie eine halbe Stufe kreuzt).
   - Nimmt der Verlauf nach dem Ende der Note nur die Stufen 0 und 16 an, bleibt alles wie heute (`heldUntil`, `heldMs`,
     derselbe Name).
   - Sonst: `hold` ist das Ende der Note oder das Ende des Sostenuto (wie `heldUntil` ohne den Zweig *Sustain*); der Verlauf
     geht als Linie in den Auftrag und mit dem Schreiber der Kern-Linien in den Namen des Tons. Der Ton gilt je Vorkommen
     (`playsPerOccurrence`), sein Ende folgt aus Schritt 3.
   - `kPedalThreshold` bleibt für Synth-Schichten (SK6 a), Sostenuto, Una corda und die Geräusche.
6. **Mitschwingen, Kern** (`hammer/SympatheticResonance.hpp`): `OpenStretch` bekommt `int stufe = 16`. Eine Saite in einer Strecke mit
   Stufe s rechnet mit σ + (max(σ, σ_D) − σ) · (1 − s/16)^2,5; ohne Berührung (von Claude gesetzt: die mitschwingende Saite ist
   beim Kommen des Dämpfers kaum ausgelenkt). Stufe 16 rechnet Bit für Bit wie heute.
7. **Mitschwingen, App** (`loop/SympatheticResonance.cpp`, `Pedalplan`): neben `sustainPressed` eine Funktion `sustainSteps`, die die
   Strecken mit Stufe über 0 liefert, an jedem Stufenwechsel geteilt. Das Fenster öffnet ab Stufe 1 (HP7-4 a). Die Grenze von 4 s
   mit 1 s Überblendung (MS1-4 a) bleibt; ein Stufenwechsel ist eine harte Grenze wie ein Tritt.
8. **Tests** (`LumiViz.UnitTests`, `test_InstrumentModelsHammerPedal`):
   - Stufe 0 als Linie gibt Bit für Bit den Ton ohne Linie; Stufe 16 den freien Ton.
   - G3, Stufe −8, 1 s gehalten: die Zeit für 60 dB ab 0,2 s nach dem Loslassen wächst über die Stufen 0, 4, 8, 12, 16 streng;
     an den Stufen 7, 10, 12 liegt sie innerhalb von Faktor 1,5 der Messung (1,71 s, 3,18 s, 6,47 s an den Schritten 6, 8, 10 von
     13; Werte und Messweise in `proben/2026-12-23_S305_halbpedal_abklingzeiten.py`). Gemessen mit `S305_CENT`-freier Vorgabe,
     Pegel ohne Gleichanteil.
   - Die Berührung: der Pegel fällt in den ersten 0,16 s schneller als danach (Stufe 8).
   - `test_InstrumentModelsMitschwingen`: Stufe 16 wie heute; Stufe 8 klingt schneller aus als Stufe 16.
   - `LumiViz.IntegrationTests`, `test_LoopPedal`: eine Spur *Sustain* mit 0 und 1 gibt dieselben Tonnamen wie vor dem Bau; eine
     mit 0,5 gibt einen Namen mit Verlauf; eine Rampe gibt Stufen.
9. **Wächter:** `*Loop Values*` und `*Klangfassung*` ohne ganze Stücke; ändert sich ein Wert bei gleichen Eingaben, `kSoundRevision`
   erhöhen und `klangfassung.txt` neu (Regel im Steckbrief). Die Flügel-Loops mit `LUMIVIZ_WHOLE_PIECES=1` nur, wenn sich ohne
   sie etwas geändert hat.
10. **Rechenzeit (P6 a):** `*31b-3 ComputeTime*` dreimal allein unter Release-clang nach der Taktprobe, im Bass höchstens 4,6 %;
    dazu ein Ton mit zehn Stücken. Wartezeit: `s304/warte.ps1` an einem Stück, dessen *Sustain* auf 0,5 gesetzt ist (Kopie des
    Prélude Nr. 15, nicht mitgeliefert), unter 3 s; liegt sie darüber, den Wert melden und nicht am Mitschwingen drehen.
11. **Beispiel und Hören:** ein Loop `half_pedal_demo` (G3 und ein Akkord, je mit *Sustain* 0 / 0,25 / 0,5 / 0,75 / 1), Schreiber
    unter `asset/loop/`, in `Asset.cmake`, `test_LoopModelled` und den Katalog; drei Paare in die Hörliste `stufe_31h` (ohne,
    halbes, ganzes Pedal an G3), danach `Hoertest.exe --liste-pruefen`.
12. **Doku:** `modell.md` §7 (Regel, Herkunft) und §10 (die Zeile „Das halbe Pedal fehlt“ entfällt; neu: Bass und Diskant
    übertragen, Dauer der Berührung ein Messwert, Teiltöne nach ihrer Form unter dem Filz nicht gerechnet); Modul-Doku des Kerns;
    Benutzerhandbuch (Spur *Sustain* am Flügel stufenlos); `Sichttest_Stufe31.md` um einen Punkt; Spielweisen_Konzept (31f
    erledigt), Offene_Punkte, Changelog, Handover. Nach 31i vormerken: Kurve `damper` gegen 0,38 s (G3) und 0,5–0,7 s (G2),
    Gewicht je Teilton.

## Fertig, wenn

Die Tests aus Schritt 8 unter beiden Compilern grün sind, die Wächter aus Schritt 9 halten, die Rechenzeit gemeldet ist und das
Beispiel im Programm spielt. Testumfang nach GS19-2 a: `UnitTests` ganz, `IntegrationTests` und `ReferenceTests` gezielt nach den
Lesern von `toneInClip`, `heldUntil` und `OpenStretch`.
