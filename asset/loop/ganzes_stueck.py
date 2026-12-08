"""Gemeinsamer Schreiber der ganzen Stuecke unter `modelled_instruments/full/` (Teilplan GS-2, S255;
docs/audio/Spielweisen_Konzept.md §5). Aus `make_fluegel_loops.py` herausgezogen (Nocturne, 31d-9): rechnet
Partiturtakte in Schritte des Loops um und fuehrt Dynamik und Pedal nach N2 a, N3 a, DY1 a; Bruchteile von Schritten
als Versatz nach N1 a. Kein Zufall: zwei Laeufe ergeben dieselbe Datei.

Ein Stueck ist ein dict Takt -> dict mit den Feldern, die `nocturne_op9_2.py` beschreibt: je Stimme eine Liste
(Anfang, Dauer, [Tonnamen], optional ">" fuer einen Akzent), `ped` (Liste (Anfang, 1|0) oder ein Name aus
`Satz.pedalregeln`), `dyn` (Liste (Anfang, Zeichen)), optional `takte` (so viele Loop-Takte belegt der Partiturtakt).
"""

import math
from dataclasses import dataclass, field

TONNAMEN = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# Gabeln: Richtung je Zeichen (DY1 a)
GABELN = {"<": 1, "cresc.": 1, ">": -1, "dim.": -1}


def tonhoehe(name):
    """„Eb5“, „C#6“, „Bbb5“ → MIDI (C4 = 60)."""
    ton, rest, vorzeichen = name[0], name[1:], 0
    while rest and rest[0] in "b#":
        vorzeichen += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + TONNAMEN[ton] + vorzeichen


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

    def grundstufe(self, stelle):
        """Stufe aus den Buchstaben bis `stelle`; sfp = f auf dem Schlag samt Vorschlaegen davor, danach p."""
        stufen = self.satz.stufen
        db = stufen[self.satz.vorgabe]
        for ort, zeichen in self.marken:
            if ort > stelle:
                break
            if zeichen in stufen:
                db = stufen[zeichen]
            elif zeichen == "sfp":
                db = stufen["f"] if stelle - ort < 2 else stufen["p"]
        return db

    def stufe(self, stelle):
        """Mit Gabeln (DY1 a): eine Gabel reicht bis zum naechsten Zeichen, hoechstens bis zum Ende ihres Takts;
        steht dort ein Buchstabe, fuehrt sie gleichmaessig zu seiner Stufe, sonst um `gabel_db` hin."""
        db = self.grundstufe(stelle)
        for i, (ort, zeichen) in enumerate(self.marken):
            if zeichen not in GABELN or ort > stelle:
                continue
            naechste = self.marken[i + 1] if i + 1 < len(self.marken) else None
            ende = min(naechste[0], self.taktende(ort)) if naechste else self.taktende(ort)
            if not ort <= stelle < ende:
                continue
            start = self.grundstufe(ort)
            ziel = start + GABELN[zeichen] * self.satz.gabel_db
            if naechste and naechste[0] == ende and naechste[1] in self.satz.stufen:
                ziel = self.satz.stufen[naechste[1]]
            db = start + (ziel - start) * (stelle - ort) / (ende - ort)
        return db

    def noten(self):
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
                    db = min(0.0, self.stufe(ort) + (self.satz.akzent_db if ">" in zeichen else 0))
                    # "8" im Zeichen: diese Note steht unter 8va (8va mitten im Takt)
                    hoch = 12 * (oktaven + (1 if "8" in zeichen else 0))
                    noten += [note_mit_versatz(ort, dauer, tonhoehe(ton) + hoch, db, stimme) for ton in toene]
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


def spuren(sustain=None):
    """Die Spuren eines Musters, immer alle Felder (Fassung 14)."""
    return {"sustain": sustain or [], "sostenuto": [], "expression": [], "vibrato": [], "pitch": [], "switches": {}}
