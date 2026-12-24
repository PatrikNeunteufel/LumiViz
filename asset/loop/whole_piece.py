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

TONNAMEN = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# Gabeln: Richtung je Zeichen (DY1 a)
GABELN = {"<": 1, "cresc.": 1, ">": -1, "dim.": -1}

# Artikulationen einer Note (`Spielweise.hpp`): Let ring, Harmonic (GS-5-7); Legato, Slide (GS-4, Gitarre)
LET_RING, HARMONIC, LEGATO, SLIDE = 2, 8, 16, 32
# 34m-10h (BH1 a, Blech): gebunden mit weichem Stoss der Zunge
SOFT_TONGUE = 512

# Flageolett am Bund (GS-4): so viele Halbtoene ueber der leeren Saite klingt der Teilton (Bund 12: 2., 7: 3., 5: 4.)
FLAGEOLETT_BUND = {12: 12, 7: 19, 19: 19, 5: 24, 4: 28}

# Pedale der Harfe (GS12 a): die Schalter-Spuren C D E F G A H, je −1 ♭ / 0 ♮ / +1 ♯; ein Wechsel heisst wie in der
# Ausgabe („Ré♭ Fa♮“, ein „♮“ allein gilt dem zuletzt genannten Pedal)
HARFEN_PEDALE = ("pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB")
_SILBEN = {"Do": 0, "Ré": 1, "Mi": 2, "Fa": 3, "Sol": 4, "La": 5, "Si": 6}
_STELLUNG = {"♭": -1, "♮": 0, "♯": 1}
_STAMM = (0, 2, 4, 5, 7, 9, 11)


def pedalwechsel(text, letzte=None):
    """„Ré♭ Fa♮“ → [(1, −1), (3, 0)] (Pedal 0 … 6, Stellung); „♮“ allein gilt `letzte`."""
    teile = [(_SILBEN[s], _STELLUNG[z]) for s, z in re.findall(r"(Do|Ré|Mi|Fa|Sol|La|Si)([♭♮♯])", text)]
    if not teile and text.strip() == "♮" and letzte is not None:
        teile = [(letzte, 0)]
    return teile


def spielbar_unter(hoehe, diagramm):
    """Gibt eine Saite unter dem Diagramm die Tonhoehe (Tonklasse)?"""
    return any((_STAMM[i] + diagramm[i]) % 12 == hoehe % 12 for i in range(7))


def tonhoehe(name):
    """„Eb5“, „C#6“, „Bbb5“ → MIDI (C4 = 60)."""
    ton, rest, vorzeichen = name[0], name[1:], 0
    while rest and rest[0] in "b#":
        vorzeichen += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + TONNAMEN[ton] + vorzeichen


def barre_bei(liste, schritt):
    """Der Bund des Barrés an `schritt` im Takt (Liste (Schritt, Bund), Bund 0 = Ende); 0 = keines."""
    bund = 0
    for s, b in liste:
        if s <= schritt + 1e-9:
            bund = b
    return bund


def saite_in_lage(hoehe, offen, bund, belegt=()):
    """CA1 a: die Saite (Stelle von der tiefsten an), auf der `hoehe` (geschrieben) im Bund `bund` … `bund`+4 liegt;
    `offen` die leeren Saiten geschrieben von der hoechsten an, `belegt` die Saiten der uebrigen Toene des Akkords.
    Zwei moeglich: der tiefere Bund. −1 = keine (das Programm waehlt)."""
    kandidaten = [(hoehe - o, len(offen) - 1 - i) for i, o in enumerate(offen)
                  if bund <= hoehe - o <= bund + 4 and len(offen) - 1 - i not in belegt]
    return min(kandidaten)[1] if kandidaten else -1


def note_mit_versatz(ort, dauer, hoehe, db, stimme, saite=-1, art=0, bend=None):
    """Eine Zeile der Fassung 14: Bruchteile als Schritt + Versatz des Anfangs, Laenge + Versatz des Endes (N1 a);
    die Staerke als Faktor der Anschlagstufe (N2 a)."""
    schritt = math.floor(ort + 1e-9)
    laenge = max(1, math.ceil(dauer - 1e-9))
    return [schritt, laenge, hoehe, round(10 ** (db / 20), 4), saite, art, bend or [], stimme,
            round(ort - schritt, 6), round(dauer - laenge, 6)]


@dataclass
class Satz:
    """Was ein Stueck neben seinen Takten braucht."""
    takt: int  # Schritte je Partiturtakt
    auftakt: int  # Schritt des Auftakts in Takt 0, er liegt im Loop bei 0 (N7 a); 0 ohne Auftakt
    stufen: dict  # Zeichen -> dB der Anschlagstufe (N2 a)
    vorgabe: str  # Stufe vor dem ersten Zeichen
    stimmen: dict  # Feld im Takt -> Nummer der Stimme (N5 a)
    akzent_db: float = 4.0
    gabel_db: float = 4.0  # eine Gabel ohne Buchstaben an ihrem Ende fuehrt so weit hin (DY1 a)
    pedalregeln: dict = field(default_factory=dict)  # Name -> Liste (Anfang, 1|0) im Takt
    # GS-5-7 (GS14 a): jede Note mit *Let ring* (die Harfe: klingt bis zum naechsten Zupf ihrer Saite)
    let_ring: bool = False
    # GS-4 (Gitarre): die leeren Saiten in geschriebener Hoehe, von der hoechsten (Saite 1) an. Ist die Liste gesetzt,
    # gelten die Zeichen der Gitarre (`capricho_arabe.py`): `s1` … Saite je Ton, `L` Legato, `G` Slide, `o<bund>`
    # Flageolett an der leeren Saite der geschriebenen Hoehe; sonst die der Harfe ("o" = Oktav-Flageolett).
    saiten_geschrieben: tuple = ()
    # so viele Oktaven klingt das Stueck unter der Schrift (Gitarre: 1)
    oktaven_tiefer: int = 0
    # Schritte des Loops je Schritt der Daten (die Daten in Sechzehnteln, der Loop feiner, damit Vorschlaege einen
    # eigenen Schritt haben — die Planung fasst Noten eines Schritts zu einem Anschlag zusammen)
    feinheit: int = 1
    # CA1 a (S262): ohne Kreis in einem Barré (`barre` = Liste (Schritt, Bund) je Takt, Bund 0 = Ende) die Saite, die den
    # Ton im Bund n … n+4 greift; ohne Barré oder ohne passende Saite waehlt das Programm
    saite_aus_barre: bool = False
    # DT2 a (S276, Blech): eine Tafel je Taste (MIDI -> Zeichen -> dB); eine Note nimmt die Tafel ihrer Taste, Tasten
    # ohne Eintrag die feste `stufen`. Leer = wie vorher, Bit fuer Bit.
    stufen_je_taste: dict = field(default_factory=dict)
    # 34m-10h-5 (S297, Blech): das Feld der Stimme, der die Boegen (`bogen`) gelten; leer = keine Boegen
    bogen_an: str = ""


class Stueck:
    """Rechnet die Partiturtakte in Schritte des Loops um und fuehrt Dynamik und Pedal nach N2 a, N3 a, DY1 a."""

    def __init__(self, takte, satz):
        self.takte = takte
        self.satz = satz
        self.anfang, ort = {}, 0
        for t in sorted(takte):
            self.anfang[t] = ort
            ort += takte[t].get("takte", 1) * satz.takt
        self.ende = ort - satz.auftakt
        self.marken = [(self.stelle(t, s), z) for t in sorted(takte) for s, z in takte[t]["dyn"]]

    def stelle(self, takt, schritt):
        return self.anfang[takt] + schritt - self.satz.auftakt

    def taktende(self, stelle):
        for t in sorted(self.takte):
            ende = self.stelle(t, 0) + self.takte[t].get("takte", 1) * self.satz.takt
            if ende > stelle:
                return ende
        return self.ende

    def tempo(self, bpm):
        """Die Tempo-Spur aus den Feldern `bpm` (SPT-6a): Liste von dicts wie `tempoAlsJson` (Stelle in Schritten des
        Loops, BPM, q). Vor dem ersten Punkt gilt `bpm` (das Feld BPM des Loops). Ein Sprung legt zwei Punkte an eine
        Stelle: das Tempo davor (es gilt bis hierher, eine Gerade gleicher Hoehe) und das neue. Ein Tempo am ersten
        Takt nach dem Auftakt gilt mit dem Auftakt (er gehoert zur Phrase), also ab 0."""
        punkte, jetzt = [], bpm
        for t in sorted(self.takte):
            eintraege = [(e, 1.0) for e in self.takte[t].get("bpm", [])]
            eintraege += [(e, bpm) for e in self.takte[t].get("agogik", [])]
            for eintrag, mal in eintraege:
                anfang, wert = eintrag[0], round(float(eintrag[1]) * mal, 4)
                stelle = max(0, self.stelle(t, anfang)) * self.satz.feinheit
                if self.satz.auftakt and t == 1 and anfang == 0 and not punkte:
                    stelle = 0
                if len(eintrag) > 2:  # Rampe: endet hier, beginnt am Punkt davor (dessen q traegt die Form)
                    if not punkte:
                        raise ValueError(f"Takt {t}: eine Rampe braucht einen Punkt davor")
                    punkte[-1]["q"] = int(eintrag[2])
                    punkte.append({"position": stelle, "bpm": wert, "q": 3})
                elif wert == jetzt:  # nur ein Punkt: hier beginnt eine Rampe
                    if not (punkte and punkte[-1]["position"] == stelle and punkte[-1]["bpm"] == wert):
                        punkte.append({"position": stelle, "bpm": wert, "q": 3})
                else:
                    if stelle > 0 or punkte:
                        punkte.append({"position": stelle, "bpm": jetzt, "q": 3})
                    punkte.append({"position": stelle, "bpm": wert, "q": 3})
                jetzt = wert
        return punkte

    def tafel(self, hoehe=None):
        """Die Tafel der Taste `hoehe` (DT2 a), sonst die feste."""
        return self.satz.stufen_je_taste.get(hoehe, self.satz.stufen)

    def grundstufe(self, stelle, hoehe=None):
        """Stufe aus den Buchstaben bis `stelle`; sfp = f auf dem Schlag samt Vorschlaegen davor, danach p."""
        stufen = self.tafel(hoehe)
        db = stufen[self.satz.vorgabe]
        for ort, zeichen in self.marken:
            if ort > stelle:
                break
            if zeichen in stufen:
                db = stufen[zeichen]
            elif zeichen == "sfp":
                db = stufen["f"] if stelle - ort < 2 else stufen["p"]
        return db

    def stufe(self, stelle, hoehe=None):
        """Mit Gabeln (DY1 a): eine Gabel reicht bis zum naechsten Zeichen, hoechstens bis zum Ende ihres Takts;
        steht dort ein Buchstabe, fuehrt sie gleichmaessig zu seiner Stufe, sonst um `gabel_db` hin. sfz (S276): eine
        Note, die am Zeichen beginnt, klingt mindestens f und einen Akzent ueber ihrer Umgebung; danach gilt wieder die
        Stufe davor."""
        stufen = self.tafel(hoehe)
        db = self.grundstufe(stelle, hoehe)
        for i, (ort, zeichen) in enumerate(self.marken):
            if zeichen not in GABELN or ort > stelle:
                continue
            naechste = self.marken[i + 1] if i + 1 < len(self.marken) else None
            ende = min(naechste[0], self.taktende(ort)) if naechste else self.taktende(ort)
            if not ort <= stelle < ende:
                continue
            start = self.grundstufe(ort, hoehe)
            ziel = start + GABELN[zeichen] * self.satz.gabel_db
            if naechste and naechste[0] == ende and naechste[1] in stufen:
                ziel = stufen[naechste[1]]
            db = start + (ziel - start) * (stelle - ort) / (ende - ort)
        if any(z == "sfz" and abs(stelle - ort) < 0.5 for ort, z in self.marken):
            db = max(stufen["f"], db + self.satz.akzent_db)
        return db

    def noten(self):
        if self.satz.saiten_geschrieben:
            return self.noten_gitarre()
        noten = []
        for t in sorted(self.takte):
            for feld_, stimme in self.satz.stimmen.items():
                # `8va` = {Feld: Oktaven}: so viele Oktaven hoeher klingt, was geschrieben ist (Faure, GS-5)
                oktaven = self.takte[t].get("8va", {}).get(feld_, 0)
                for eintrag in self.takte[t].get(feld_, []):
                    anfang, dauer, toene = eintrag[:3]
                    ort = self.stelle(t, anfang)
                    # viertes Feld: Zeichen als Text — ">" Akzent (Nocturne), "o" Flageolett (Faure, GS-5)
                    zeichen = eintrag[3] if len(eintrag) > 3 else ""
                    # "8" im Zeichen: diese Note steht unter 8va (8va mitten im Takt); "o": geschrieben ist die Saite,
                    # die Note traegt *Harmonic* in klingender Hoehe, eine Oktave hoeher (GS13 a, GS-5-7)
                    flageolett = "o" in zeichen
                    hoch = 12 * (oktaven + (1 if "8" in zeichen else 0) + (1 if flageolett else 0))
                    art = (LET_RING if self.satz.let_ring else 0) | (HARMONIC if flageolett else 0)
                    for ton in toene:
                        hoehe = tonhoehe(ton) + hoch
                        # die Stufe je Note an ihrer Taste (DT2 a); ohne Tafel je Taste gleich fuer alle Toene
                        db = min(0.0, self.stufe(ort, hoehe) + (self.satz.akzent_db if ">" in zeichen else 0))
                        noten.append(note_mit_versatz(ort, dauer, hoehe, db, stimme, art=art))
        noten.sort(key=lambda n: (n[0], n[8], n[2]))
        if self.satz.bogen_an:
            self.binde(noten, self.satz.stimmen[self.satz.bogen_an])
        return noten

    def binde(self, noten, stimme):
        """Die Boegen an die Noten der einstimmigen `stimme` (34m-10h-5). Ein Bogen, dessen Ende keine Note trifft oder unter
        dem eine Pause liegt, ist ein Lesefehler und bricht ab."""
        reihe = sorted((n for n in noten if n[7] == stimme), key=lambda n: n[0] + n[8])
        for t in sorted(self.takte):
            for bogen in self.takte[t].get("bogen", []):
                von = self.stelle(t, bogen[0])
                bis = self.stelle(t + (bogen[2] if len(bogen) > 2 else 0), bogen[1])
                weich = len(bogen) > 3 and bogen[3] == "t"
                gebunden = [i for i, n in enumerate(reihe) if von + 1e-3 < n[0] + n[8] < bis + 1e-3]
                if not gebunden or gebunden[0] == 0 or abs(reihe[gebunden[-1]][0] + reihe[gebunden[-1]][8] - bis) > 1e-3:
                    raise ValueError(f"Takt {t}: Bogen {bogen} endet auf keiner Note")
                for i in gebunden:
                    vorige, note = reihe[i - 1], reihe[i]
                    if abs(vorige[0] + vorige[8] + vorige[1] + vorige[9] - note[0] - note[8]) > 1e-3:
                        raise ValueError(f"Takt {t}: unter dem Bogen {bogen} liegt eine Pause vor Schritt {note[0]}")
                    note[5] |= SOFT_TONGUE if weich or note[2] == vorige[2] else LEGATO

    def noten_gitarre(self):
        """Die Zeichen der Gitarre (GS-4): Saite je Ton (`s1` … in der Reihenfolge der Toene), `L` / `G` an der Note,
        die von der vorigen derselben Saite her gebunden ist / gleitet, `o<bund>` Flageolett — geschrieben die leere
        Saite, klingend ihr Teilton, die Saite aus der geschriebenen Hoehe. Saite 1 ist die hoechste; im Loop zaehlt
        die Saite von der tiefsten an (Stelle in `Saitensatz::leer`). Ohne Zeichen waehlt das Programm die Saite."""
        offen = [tonhoehe(t) for t in self.satz.saiten_geschrieben]
        anzahl, tiefer, fein = len(offen), 12 * self.satz.oktaven_tiefer, self.satz.feinheit
        noten = []
        for t in sorted(self.takte):
            for feld_, stimme in self.satz.stimmen.items():
                for eintrag in self.takte[t].get(feld_, []):
                    anfang, dauer, toene = eintrag[:3]
                    zeichen = (eintrag[3] if len(eintrag) > 3 else "").split()
                    ort = self.stelle(t, anfang)
                    db = min(0.0, self.stufe(ort) + (self.satz.akzent_db if ">" in zeichen else 0))
                    saiten = [int(z[1:]) for z in zeichen if re.fullmatch(r"s\d", z)]
                    bund = next((int(z[1:]) for z in zeichen if re.fullmatch(r"o\d+", z)), None)
                    art = (LEGATO if "L" in zeichen else 0) | (SLIDE if "G" in zeichen else 0)
                    lage = barre_bei(self.takte[t].get("barre", []), anfang) if self.satz.saite_aus_barre else 0
                    belegt = [anzahl - s for s in saiten]
                    for k, ton in enumerate(toene):
                        hoehe, saite, art_ton = tonhoehe(ton), -1, art
                        if k < len(saiten):
                            saite = anzahl - saiten[k]
                        elif lage > 0 and not art and bund is None:
                            saite = saite_in_lage(hoehe, offen, lage, belegt)
                            if saite >= 0:
                                belegt.append(saite)
                        if bund is not None:
                            saite = anzahl - 1 - offen.index(hoehe)  # geschrieben ist die leere Saite
                            hoehe += FLAGEOLETT_BUND[bund]
                            art_ton |= HARMONIC
                        noten.append(note_mit_versatz(ort * fein, dauer * fein, hoehe - tiefer, db, stimme, saite=saite,
                                                      art=art_ton))
        noten.sort(key=lambda n: (n[0], n[8], n[2]))
        return noten

    def pedal(self):
        punkte = []
        for t in sorted(self.takte):
            ped = self.takte[t].get("ped", [])
            if isinstance(ped, str):
                ped = self.satz.pedalregeln[ped]
            punkte += [(self.stelle(t, s), w) for s, w in ped]
        return [[float(ort), float(w)] for ort, w in sorted(p for p in punkte if p[0] >= 0)]

    def harfenpedale(self, start, ergaenzt=None):
        """Die Pedal-Spur der Harfe (GS12 a, GS12-1 a): am Anfang das Diagramm `start` (C … H), dann die Wechsel aus
        `ped` (gedruckt) und `ergaenzt` (Takt -> Liste (Anfang, Pedal); die Daten-Datei traegt den Vermerk, GS15-1 a)
        an ihrer Stelle. Zurueck die Schalter-Spuren {Name: [[Stelle, Stellung], ...]}; mehrere Wechsel eines Pedals an
        derselben Stelle: der letzte."""
        wechsel = []
        for t in sorted(self.takte):
            letzte = None
            for s, text in self.takte[t].get("ped", []):
                for pedal, stellung in pedalwechsel(text, letzte):
                    wechsel.append((self.stelle(t, s), pedal, stellung))
                    letzte = pedal
            for s, text in (ergaenzt or {}).get(t, []):
                wechsel += [(self.stelle(t, s), p, w) for p, w in pedalwechsel(text)]
        spuren_ = {name: [[0.0, float(start[i])]] for i, name in enumerate(HARFEN_PEDALE)}
        for stelle, pedal, stellung in sorted(wechsel, key=lambda w: w[0]):  # stabil: gedruckt vor ergaenzt
            punkte = spuren_[HARFEN_PEDALE[pedal]]
            if abs(punkte[-1][0] - stelle) < 1e-9:
                punkte[-1][1] = float(stellung)
            else:
                punkte.append([float(stelle), float(stellung)])
        return spuren_

    def unspielbar(self, pedale):
        """Die Noten (Takt, Ton geschrieben), die unter der Pedal-Spur an ihrem Anfang keine Saite haben — leer, wenn
        jede spielbar ist (ein Flageolett zaehlt mit seiner Saite, der geschriebenen Hoehe)."""
        fehlt = []
        for t in sorted(self.takte):
            for feld_ in self.satz.stimmen:
                for eintrag in self.takte[t].get(feld_, []):
                    ort = self.stelle(t, eintrag[0])
                    diagramm = [next(w for s, w in reversed(pedale[n]) if s <= ort + 1e-9) for n in HARFEN_PEDALE]
                    fehlt += [(t, ton) for ton in eintrag[2] if not spielbar_unter(tonhoehe(ton), diagramm)]
        return fehlt


def spuren(sustain=None, switches=None):
    """Die Spuren eines Musters, immer alle Felder (Fassung 14)."""
    return {"sustain": sustain or [], "sostenuto": [], "expression": [], "vibrato": [], "pitch": [],
            "switches": switches or {}}
