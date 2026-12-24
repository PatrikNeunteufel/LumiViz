"""Gemeinsamer Schreiber der ganzen Stuecke unter `modelled_instruments/full/` (Teilplan GS-2, S255;
docs/audio/Spielweisen_Konzept.md §5). Aus `make_grand_piano_loops.py` herausgezogen (Nocturne, 31d-9): rechnet
Partiturtakte in Schritte des Loops um und fuehrt Dynamik und Pedal nach N2 a, N3 a, DY1 a; Bruchteile von Schritten
als Versatz nach N1 a. Kein Zufall: zwei Laeufe ergeben dieselbe Datei.

Ein Stueck ist ein dict Takt -> dict mit den Feldern, die `nocturne_op9_2.py` beschreibt: je Stimme eine Liste
(Anfang, Dauer, [Tonnamen], optional ">" fuer einen Akzent), `ped` (Liste (Anfang, 1|0) oder ein Name aus
`Satz.pedalregeln`), `dyn` (Liste (Anfang, Zeichen)), optional `takte` (so viele Loop-Takte belegt der Partiturtakt).

Seit SPT-6a (S267) die Tempo-Spur: `bpm` = Liste (Anfang, BPM) — ein Sprung auf dieses Tempo — oder (Anfang, BPM, q) —
eine Rampe vom Punkt davor bis hierher nach Friberg & Sundberg mit diesem q (TP1-1 a). Belegt sein muss jeder Wert
(AG1 a); Worte wie *rit.* bleiben unter `tempo`. `Stueck.tempo` macht daraus die Punkte der `.lvloop` (`tempo`).
Seit SPT-6b `agogik` = dieselben Eintraege mit einem Faktor statt BPM: Faktor mal Grundtempo (das Feld BPM des Loops),
nach AG3 a (Verhaeltnisse zum Grundtempo) und AG6 a; in einem Takt erst `bpm`, dann `agogik`, je in Listenfolge. Ein
Sprung auf das Tempo, das schon gilt, legt nur einen Punkt (den Anfang einer Rampe).

Seit GS-5-7 (S259) fuer die Harfe (Faure): `ped` sind dort die Pedalwechsel der Ausgabe als Text („Ré♭ Fa♮“), die
`harfenpedale` mit dem Diagramm am Anfang und den ergaenzten Wechseln der Daten-Datei zur Pedal-Spur (Schalter-Spuren
`pedalC` … `pedalB`) macht; `unspielbar` prueft, dass jede Note eine Saite hat. Eine Note mit dem Zeichen "o" (Flageolett,
geschrieben die Saite) traegt *Harmonic* in klingender Hoehe; `Satz.let_ring` setzt *Let ring* an jede Note.

Seit 34m-10h-5 (S297) fuer das Blech: `bogen` = Liste (Anfang, Ende[, so viele Takte weiter[, "t"]]) je Takt — die Noten
nach der ersten bis zur letzten unter dem Bogen binden ohne Zunge (*Legato*), eine Wiederholung desselben Tons stoesst
weich an (*Soft tongue*): ohne Stoss gaebe es sie nicht. "t" (Bogen mit Strichen oder Punkten) stoesst jede weich an. Die
Boegen gelten der Stimme `Satz.bogen_an`.
"""

import math
import re
from dataclasses import dataclass, field

TONE_NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# Gabeln: Richtung je Zeichen (DY1 a)
HAIRPINS = {"<": 1, "cresc.": 1, ">": -1, "dim.": -1}

# Artikulationen einer Note (`Spielweise.hpp`): Let ring, Harmonic (GS-5-7); Legato, Slide (GS-4, Gitarre)
LET_RING, HARMONIC, LEGATO, SLIDE = 2, 8, 16, 32
# 34m-10h (BH1 a, Blech): gebunden mit weichem Stoss der Zunge
SOFT_TONGUE = 512

# Flageolett am Bund (GS-4): so viele Halbtoene ueber der leeren Saite klingt der Teilton (Bund 12: 2., 7: 3., 5: 4.)
FLAGEOLET_FRET = {12: 12, 7: 19, 19: 19, 5: 24, 4: 28}

# Pedale der Harfe (GS12 a): die Schalter-Spuren C D E F G A H, je −1 ♭ / 0 ♮ / +1 ♯; ein Wechsel heisst wie in der
# Ausgabe („Ré♭ Fa♮“, ein „♮“ allein gilt dem zuletzt genannten Pedal)
HARP_PEDALS = ("pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB")
_SYLLABLES = {"Do": 0, "Ré": 1, "Mi": 2, "Fa": 3, "Sol": 4, "La": 5, "Si": 6}
_PEDAL_POSITION = {"♭": -1, "♮": 0, "♯": 1}
_NATURALS = (0, 2, 4, 5, 7, 9, 11)


def pedal_change(text, last=None):
    """„Ré♭ Fa♮“ → [(1, −1), (3, 0)] (Pedal 0 … 6, Stellung); „♮“ allein gilt `letzte`."""
    parts = [(_SYLLABLES[s], _PEDAL_POSITION[z]) for s, z in re.findall(r"(Do|Ré|Mi|Fa|Sol|La|Si)([♭♮♯])", text)]
    if not parts and text.strip() == "♮" and last is not None:
        parts = [(last, 0)]
    return parts


def playable_below(rise, diagram):
    """Gibt eine Saite unter dem Diagramm die Tonhoehe (Tonklasse)?"""
    return any((_NATURALS[i] + diagram[i]) % 12 == rise % 12 for i in range(7))


def pitch(name):
    """„Eb5“, „C#6“, „Bbb5“ → MIDI (C4 = 60)."""
    tone, rest, sign = name[0], name[1:], 0
    while rest and rest[0] in "b#":
        sign += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + TONE_NAMES[tone] + sign


def barre_at(list_, step):
    """Der Bund des Barrés an `schritt` im Takt (Liste (Schritt, Bund), Bund 0 = Ende); 0 = keines."""
    fret = 0
    for s, b in list_:
        if s <= step + 1e-9:
            fret = b
    return fret


def string_in_placement(rise, open_, fret, occupied=()):
    """CA1 a: die Saite (Stelle von der tiefsten an), auf der `hoehe` (geschrieben) im Bund `bund` … `bund`+4 liegt;
    `offen` die leeren Saiten geschrieben von der hoechsten an, `belegt` die Saiten der uebrigen Toene des Akkords.
    Zwei moeglich: der tiefere Bund. −1 = keine (das Programm waehlt)."""
    candidates = [(rise - o, len(open_) - 1 - i) for i, o in enumerate(open_)
                  if fret <= rise - o <= fret + 4 and len(open_) - 1 - i not in occupied]
    return min(candidates)[1] if candidates else -1


def note_with_offset(place, duration, rise, db, voice, string_index=-1, art=0, bend=None):
    """Eine Zeile der Fassung 14: Bruchteile als Schritt + Versatz des Anfangs, Laenge + Versatz des Endes (N1 a);
    die Staerke als Faktor der Anschlagstufe (N2 a)."""
    step = math.floor(place + 1e-9)
    length = max(1, math.ceil(duration - 1e-9))
    return [step, length, rise, round(10 ** (db / 20), 4), string_index, art, bend or [], voice,
            round(place - step, 6), round(duration - length, 6)]


@dataclass
class PieceSet:
    """Was ein Stueck neben seinen Takten braucht."""
    bar: int  # Schritte je Partiturtakt
    pickup_bar: int  # Schritt des Auftakts in Takt 0, er liegt im Loop bei 0 (N7 a); 0 ohne Auftakt
    levels: dict  # Zeichen -> dB der Anschlagstufe (N2 a)
    default_value: str  # Stufe vor dem ersten Zeichen
    voices: dict  # Feld im Takt -> Nummer der Stimme (N5 a)
    accent_db: float = 4.0
    gabel_db: float = 4.0  # eine Gabel ohne Buchstaben an ihrem Ende fuehrt so weit hin (DY1 a)
    pedal_rules: dict = field(default_factory=dict)  # Name -> Liste (Anfang, 1|0) im Takt
    # GS-5-7 (GS14 a): jede Note mit *Let ring* (die Harfe: klingt bis zum naechsten Zupf ihrer Saite)
    let_ring: bool = False
    # GS-4 (Gitarre): die leeren Saiten in geschriebener Hoehe, von der hoechsten (Saite 1) an. Ist die Liste gesetzt,
    # gelten die Zeichen der Gitarre (`capricho_arabe.py`): `s1` … Saite je Ton, `L` Legato, `G` Slide, `o<bund>`
    # Flageolett an der leeren Saite der geschriebenen Hoehe; sonst die der Harfe ("o" = Oktav-Flageolett).
    strings_written: tuple = ()
    # so viele Oktaven klingt das Stueck unter der Schrift (Gitarre: 1)
    octaves_lower: int = 0
    # Schritte des Loops je Schritt der Daten (die Daten in Sechzehnteln, der Loop feiner, damit Vorschlaege einen
    # eigenen Schritt haben — die Planung fasst Noten eines Schritts zu einem Anschlag zusammen)
    fineness: int = 1
    # CA1 a (S262): ohne Kreis in einem Barré (`barre` = Liste (Schritt, Bund) je Takt, Bund 0 = Ende) die Saite, die den
    # Ton im Bund n … n+4 greift; ohne Barré oder ohne passende Saite waehlt das Programm
    string_from_barre: bool = False
    # DT2 a (S276, Blech): eine Tafel je Taste (MIDI -> Zeichen -> dB); eine Note nimmt die Tafel ihrer Taste, Tasten
    # ohne Eintrag die feste `stufen`. Leer = wie vorher, Bit fuer Bit.
    steps_per_key: dict = field(default_factory=dict)
    # 34m-10h-5 (S297, Blech): das Feld der Stimme, der die Boegen (`bogen`) gelten; leer = keine Boegen
    slur_at: str = ""


class Piece:
    """Rechnet die Partiturtakte in Schritte des Loops um und fuehrt Dynamik und Pedal nach N2 a, N3 a, DY1 a."""

    def __init__(self, bars, set_):
        self.bars = bars
        self.set_ = set_
        self.beginning, place = {}, 0
        for t in sorted(bars):
            self.beginning[t] = place
            place += bars[t].get("takte", 1) * set_.bar
        self.end = place - set_.pickup_bar
        self.markers = [(self.position(t, s), z) for t in sorted(bars) for s, z in bars[t]["dyn"]]

    def position(self, bar, step):
        return self.beginning[bar] + step - self.set_.pickup_bar

    def bar_end(self, position):
        for t in sorted(self.bars):
            end = self.position(t, 0) + self.bars[t].get("takte", 1) * self.set_.bar
            if end > position:
                return end
        return self.end

    def tempo(self, bpm):
        """Die Tempo-Spur aus den Feldern `bpm` (SPT-6a): Liste von dicts wie `tempoAlsJson` (Stelle in Schritten des
        Loops, BPM, q). Vor dem ersten Punkt gilt `bpm` (das Feld BPM des Loops). Ein Sprung legt zwei Punkte an eine
        Stelle: das Tempo davor (es gilt bis hierher, eine Gerade gleicher Hoehe) und das neue. Ein Tempo am ersten
        Takt nach dem Auftakt gilt mit dem Auftakt (er gehoert zur Phrase), also ab 0."""
        points, now = [], bpm
        for t in sorted(self.bars):
            entries = [(e, 1.0) for e in self.bars[t].get("bpm", [])]
            entries += [(e, bpm) for e in self.bars[t].get("agogik", [])]
            for entry, times in entries:
                beginning, number_value = entry[0], round(float(entry[1]) * times, 4)
                position = max(0, self.position(t, beginning)) * self.set_.fineness
                if self.set_.pickup_bar and t == 1 and beginning == 0 and not points:
                    position = 0
                if len(entry) > 2:  # Rampe: endet hier, beginnt am Punkt davor (dessen q traegt die Form)
                    if not points:
                        raise ValueError(f"Bar {t}: a ramp needs a point before it")
                    points[-1]["q"] = int(entry[2])
                    points.append({"position": position, "bpm": number_value, "q": 3})
                elif number_value == now:  # nur ein Punkt: hier beginnt eine Rampe
                    if not (points and points[-1]["position"] == position and points[-1]["bpm"] == number_value):
                        points.append({"position": position, "bpm": number_value, "q": 3})
                else:
                    if position > 0 or points:
                        points.append({"position": position, "bpm": now, "q": 3})
                    points.append({"position": position, "bpm": number_value, "q": 3})
                now = number_value
        return points

    def parameter_table(self, rise=None):
        """Die Tafel der Taste `hoehe` (DT2 a), sonst die feste."""
        return self.set_.steps_per_key.get(rise, self.set_.levels)

    def base_step(self, position, rise=None):
        """Stufe aus den Buchstaben bis `stelle`; sfp = f auf dem Schlag samt Vorschlaegen davor, danach p."""
        levels = self.parameter_table(rise)
        db = levels[self.set_.default_value]
        for place, character in self.markers:
            if place > position:
                break
            if character in levels:
                db = levels[character]
            elif character == "sfp":
                db = levels["f"] if position - place < 2 else levels["p"]
        return db

    def velocity_level(self, position, rise=None):
        """Mit Gabeln (DY1 a): eine Gabel reicht bis zum naechsten Zeichen, hoechstens bis zum Ende ihres Takts;
        steht dort ein Buchstabe, fuehrt sie gleichmaessig zu seiner Stufe, sonst um `gabel_db` hin. sfz (S276): eine
        Note, die am Zeichen beginnt, klingt mindestens f und einen Akzent ueber ihrer Umgebung; danach gilt wieder die
        Stufe davor."""
        levels = self.parameter_table(rise)
        db = self.base_step(position, rise)
        for i, (place, character) in enumerate(self.markers):
            if character not in HAIRPINS or place > position:
                continue
            next_ = self.markers[i + 1] if i + 1 < len(self.markers) else None
            end = min(next_[0], self.bar_end(place)) if next_ else self.bar_end(place)
            if not place <= position < end:
                continue
            start = self.base_step(place, rise)
            target_path = start + HAIRPINS[character] * self.set_.gabel_db
            if next_ and next_[0] == end and next_[1] in levels:
                target_path = levels[next_[1]]
            db = start + (target_path - start) * (position - place) / (end - place)
        if any(z == "sfz" and abs(position - place) < 0.5 for place, z in self.markers):
            db = max(levels["f"], db + self.set_.accent_db)
        return db

    def notes(self):
        if self.set_.strings_written:
            return self.guitar_notes()
        notes = []
        for t in sorted(self.bars):
            for field_, voice in self.set_.voices.items():
                # `8va` = {Feld: Oktaven}: so viele Oktaven hoeher klingt, was geschrieben ist (Faure, GS-5)
                octaves = self.bars[t].get("8va", {}).get(field_, 0)
                for entry in self.bars[t].get(field_, []):
                    beginning, duration, tones = entry[:3]
                    place = self.position(t, beginning)
                    # viertes Feld: Zeichen als Text — ">" Akzent (Nocturne), "o" Flageolett (Faure, GS-5)
                    character = entry[3] if len(entry) > 3 else ""
                    # "8" im Zeichen: diese Note steht unter 8va (8va mitten im Takt); "o": geschrieben ist die Saite,
                    # die Note traegt *Harmonic* in klingender Hoehe, eine Oktave hoeher (GS13 a, GS-5-7)
                    flageolet = "o" in character
                    high = 12 * (octaves + (1 if "8" in character else 0) + (1 if flageolet else 0))
                    art = (LET_RING if self.set_.let_ring else 0) | (HARMONIC if flageolet else 0)
                    for tone in tones:
                        rise = pitch(tone) + high
                        # die Stufe je Note an ihrer Taste (DT2 a); ohne Tafel je Taste gleich fuer alle Toene
                        db = min(0.0, self.velocity_level(place, rise) + (self.set_.accent_db if ">" in character else 0))
                        notes.append(note_with_offset(place, duration, rise, db, voice, art=art))
        notes.sort(key=lambda n: (n[0], n[8], n[2]))
        if self.set_.slur_at:
            self.bind(notes, self.set_.voices[self.set_.slur_at])
        return notes

    def bind(self, notes, voice):
        """Die Boegen an die Noten der einstimmigen `stimme` (34m-10h-5). Ein Bogen, dessen Ende keine Note trifft oder unter
        dem eine Pause liegt, ist ein Lesefehler und bricht ab."""
        series = sorted((n for n in notes if n[7] == voice), key=lambda n: n[0] + n[8])
        for t in sorted(self.bars):
            for bow in self.bars[t].get("bogen", []):
                from_ = self.position(t, bow[0])
                to = self.position(t + (bow[2] if len(bow) > 2 else 0), bow[1])
                soft = len(bow) > 3 and bow[3] == "t"
                slurred = [i for i, n in enumerate(series) if from_ + 1e-3 < n[0] + n[8] < to + 1e-3]
                if not slurred or slurred[0] == 0 or abs(series[slurred[-1]][0] + series[slurred[-1]][8] - to) > 1e-3:
                    raise ValueError(f"Bar {t}: slur {bow} does not end on a note")
                for i in slurred:
                    previous, note = series[i - 1], series[i]
                    if abs(previous[0] + previous[8] + previous[1] + previous[9] - note[0] - note[8]) > 1e-3:
                        raise ValueError(f"Bar {t}: under the slur {bow} there is a rest before step {note[0]}")
                    note[5] |= SOFT_TONGUE if soft or note[2] == previous[2] else LEGATO

    def guitar_notes(self):
        """Die Zeichen der Gitarre (GS-4): Saite je Ton (`s1` … in der Reihenfolge der Toene), `L` / `G` an der Note,
        die von der vorigen derselben Saite her gebunden ist / gleitet, `o<bund>` Flageolett — geschrieben die leere
        Saite, klingend ihr Teilton, die Saite aus der geschriebenen Hoehe. Saite 1 ist die hoechste; im Loop zaehlt
        die Saite von der tiefsten an (Stelle in `Saitensatz::leer`). Ohne Zeichen waehlt das Programm die Saite."""
        open_ = [pitch(t) for t in self.set_.strings_written]
        count, lower, fine = len(open_), 12 * self.set_.octaves_lower, self.set_.fineness
        notes = []
        for t in sorted(self.bars):
            for field_, voice in self.set_.voices.items():
                for entry in self.bars[t].get(field_, []):
                    beginning, duration, tones = entry[:3]
                    character = (entry[3] if len(entry) > 3 else "").split()
                    place = self.position(t, beginning)
                    db = min(0.0, self.velocity_level(place) + (self.set_.accent_db if ">" in character else 0))
                    strings = [int(z[1:]) for z in character if re.fullmatch(r"s\d", z)]
                    fret = next((int(z[1:]) for z in character if re.fullmatch(r"o\d+", z)), None)
                    art = (LEGATO if "L" in character else 0) | (SLIDE if "G" in character else 0)
                    placement = barre_at(self.bars[t].get("barre", []), beginning) if self.set_.string_from_barre else 0
                    occupied = [count - s for s in strings]
                    for k, tone in enumerate(tones):
                        rise, string_index, tone_kind = pitch(tone), -1, art
                        if k < len(strings):
                            string_index = count - strings[k]
                        elif placement > 0 and not art and fret is None:
                            string_index = string_in_placement(rise, open_, placement, occupied)
                            if string_index >= 0:
                                occupied.append(string_index)
                        if fret is not None:
                            string_index = count - 1 - open_.index(rise)  # geschrieben ist die leere Saite
                            rise += FLAGEOLET_FRET[fret]
                            tone_kind |= HARMONIC
                        notes.append(note_with_offset(place * fine, duration * fine, rise - lower, db, voice, string_index=string_index,
                                                      art=tone_kind))
        notes.sort(key=lambda n: (n[0], n[8], n[2]))
        return notes

    def pedal(self):
        points = []
        for t in sorted(self.bars):
            ped = self.bars[t].get("ped", [])
            if isinstance(ped, str):
                ped = self.set_.pedal_rules[ped]
            points += [(self.position(t, s), w) for s, w in ped]
        return [[float(place), float(w)] for place, w in sorted(p for p in points if p[0] >= 0)]

    def harp_pedals(self, start, added=None):
        """Die Pedal-Spur der Harfe (GS12 a, GS12-1 a): am Anfang das Diagramm `start` (C … H), dann die Wechsel aus
        `ped` (gedruckt) und `ergaenzt` (Takt -> Liste (Anfang, Pedal); die Daten-Datei traegt den Vermerk, GS15-1 a)
        an ihrer Stelle. Zurueck die Schalter-Spuren {Name: [[Stelle, Stellung], ...]}; mehrere Wechsel eines Pedals an
        derselben Stelle: der letzte."""
        changes = []
        for t in sorted(self.bars):
            last = None
            for s, text in self.bars[t].get("ped", []):
                for pedal, pedal_position in pedal_change(text, last):
                    changes.append((self.position(t, s), pedal, pedal_position))
                    last = pedal
            for s, text in (added or {}).get(t, []):
                changes += [(self.position(t, s), p, w) for p, w in pedal_change(text)]
        lanes_ = {name: [[0.0, float(start[i])]] for i, name in enumerate(HARP_PEDALS)}
        for position, pedal, pedal_position in sorted(changes, key=lambda w: w[0]):  # stabil: gedruckt vor ergaenzt
            points = lanes_[HARP_PEDALS[pedal]]
            if abs(points[-1][0] - position) < 1e-9:
                points[-1][1] = float(pedal_position)
            else:
                points.append([float(position), float(pedal_position)])
        return lanes_

    def unplayable(self, pedals):
        """Die Noten (Takt, Ton geschrieben), die unter der Pedal-Spur an ihrem Anfang keine Saite haben — leer, wenn
        jede spielbar ist (ein Flageolett zaehlt mit seiner Saite, der geschriebenen Hoehe)."""
        missing = []
        for t in sorted(self.bars):
            for field_ in self.set_.voices:
                for entry in self.bars[t].get(field_, []):
                    place = self.position(t, entry[0])
                    diagram = [next(w for s, w in reversed(pedals[n]) if s <= place + 1e-9) for n in HARP_PEDALS]
                    missing += [(t, tone) for tone in entry[2] if not playable_below(pitch(tone), diagram)]
        return missing


def lane_list(sustain=None, switches=None):
    """Die Spuren eines Musters, immer alle Felder (Fassung 14)."""
    return {"sustain": sustain or [], "sostenuto": [], "expression": [], "vibrato": [], "pitch": [],
            "switches": switches or {}}
