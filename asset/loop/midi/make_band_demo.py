"""Schreibt `band_demo.mid`: sechzehn Takte fuer Band als Beispiel fuer den MIDI-Import
(S301, Stufe 35e; docs/audio/Loop_Konzept.md §4r).

    python asset/loop/midi/make_band_demo.py

Eigene Komposition, fuer LumiViz geschrieben: keine fremde Melodie, keine fremde Aufnahme, keine
fremde Datei. Nach Rechnung gesetzt, nicht nach Gehoer. Kein Zufall: zwei Laeufe ergeben dieselben
Bytes. Die Datei traegt, was der Import zeigen soll:

  - fuenf Spuren mit Programmnummern (General MIDI), Schlagzeug auf Kanal 10
  - Zeiten wie gespielt: die meisten Noten liegen ein paar Millisekunden neben dem Raster
  - Sustain (E-Piano), Pitch Bend und Expression (Saxophon), Volume und Pan
  - ein Ritardando am Ende (Tempowechsel), der letzte Takt im 2/4 (Wechsel der Taktart)
  - eine Triole der Toms (liegt nicht auf den Sechzehnteln) und ein Crash-Becken
"""

from pathlib import Path

TICKS = 480          # je Viertel
TAKT = 4 * TICKS
EP, BASS, SAX, STREICHER, DRUMS = 0, 1, 2, 3, 9

# D-Moll, G, C, A7 — Grundton des Basses und der Griff des E-Pianos
FOLGE = [(38, (53, 57, 60, 64)), (31, (53, 57, 59, 64)), (36, (52, 55, 59, 62)), (33, (55, 61, 65))]
STREICHER_GRIFFE = [(62, 69), (62, 67), (64, 67), (61, 67)]

# Saxophon: Takt (ab 0), Schlag, Dauer in Schlaegen, Tonhoehe
MELODIE = [
    (4, 0.5, 0.5, 69), (4, 1, 0.5, 72), (4, 1.5, 1.25, 74), (4, 3, 0.5, 72), (4, 3.5, 0.5, 69),
    (5, 0, 1.75, 71), (5, 2, 0.5, 69), (5, 2.5, 1.25, 67),
    (6, 0.5, 0.5, 64), (6, 1, 0.5, 67), (6, 1.5, 1.25, 71), (6, 3, 0.75, 74),
    (7, 0, 1.75, 73), (7, 2, 0.5, 70), (7, 2.5, 1.25, 69),
    (8, 0, 0.5, 74), (8, 0.5, 0.5, 77), (8, 1, 0.5, 76), (8, 1.5, 1.25, 74), (8, 3, 0.75, 69),
    (9, 0, 0.5, 71), (9, 0.5, 0.5, 74), (9, 1, 1.75, 76), (9, 3, 0.75, 74),
    (10, 0, 3, 76),
    (11, 0.5, 0.5, 79), (11, 1, 0.5, 76), (11, 1.5, 1.25, 73), (11, 3, 0.75, 70),
    (12, 0, 1.75, 69), (12, 2, 0.5, 74), (12, 2.5, 1.25, 77),
    (13, 0, 1.25, 76), (13, 1.5, 0.5, 74), (13, 2, 1.75, 71),
    (14, 0, 0.5, 67), (14, 0.5, 0.5, 71), (14, 1, 0.9, 74), (14, 2, 0.75, 76), (14, 3, 0.75, 74),
    (15, 0, 1.9, 72),
]


def spielend(i, weite, versatz=0):
    """Ein paar Ticks neben dem Schlag, bei jedem Lauf dieselben."""
    return versatz + (i * 7919 % (2 * weite + 1)) - weite


class Spur:
    def __init__(self, name):
        self.name = name
        self.ereignisse = []

    def dazu(self, tick, *bytes_):
        self.ereignisse.append((max(0, round(tick)), bytes(bytes_)))

    def note(self, kanal, tick, dauer, hoehe, staerke):
        self.dazu(tick, 0x90 | kanal, hoehe, staerke)
        self.dazu(max(0, round(tick)) + max(1, round(dauer)), 0x80 | kanal, hoehe, 0)

    def biegung(self, kanal, tick, wert):
        self.dazu(tick, 0xE0 | kanal, (wert + 8192) & 0x7F, (wert + 8192) >> 7)

    def alsbytes(self):
        name = self.name.encode("ascii")
        aus = bytearray(b"\x00\xff\x03" + bytes([len(name)]) + name)
        jetzt = 0
        # bei gleicher Zeit zuerst, was endet: eine wiederholte Taste beginnt sonst, bevor sie losgelassen ist
        for tick, daten in sorted(self.ereignisse, key=lambda e: (e[0], e[1][0] & 0xF0 != 0x80)):
            aus += laenge(tick - jetzt) + daten
            jetzt = tick
        aus += b"\x00\xff\x2f\x00"
        return b"MTrk" + len(aus).to_bytes(4, "big") + bytes(aus)


def laenge(wert):
    teile = [wert & 0x7F]
    while wert := wert >> 7:
        teile.insert(0, wert & 0x7F | 0x80)
    return bytes(teile)


def dirigent():
    s = Spur("Band demo")
    s.dazu(0, 0xFF, 0x58, 4, 4, 2, 24, 8)
    s.dazu(15 * TAKT, 0xFF, 0x58, 4, 2, 2, 24, 8)
    tempi = [(0, 96)] + [(14 * TAKT + i * TICKS, bpm) for i, bpm in enumerate((92, 86, 78, 68, 60))]
    for tick, bpm in tempi:
        s.dazu(tick, 0xFF, 0x51, 3, *round(60_000_000 / bpm).to_bytes(3, "big"))
    return s


def e_piano():
    s = Spur("E-Piano")
    s.dazu(0, 0xC0 | EP, 4)
    s.dazu(0, 0xB0 | EP, 7, 76)
    s.dazu(0, 0xB0 | EP, 10, 48)
    n = 0
    for takt in range(16):
        griff = FOLGE[takt % 4][1] if takt < 15 else (52, 55, 59, 62)
        if takt == 14:
            griff = (52, 55, 59, 62)
        t0 = takt * TAKT
        s.dazu(t0 + 40, 0xB0 | EP, 64, 127)
        s.dazu(t0 + (TAKT if takt < 15 else 2 * TICKS) - 20, 0xB0 | EP, 64, 0)
        schlaege = [(0, 1.25, 78), (1.5, 0.4, 62), (2.5, 1.2, 70)] if takt < 15 else [(0, 1.9, 74)]
        for schlag, dauer, staerke in schlaege:
            for stimme, hoehe in enumerate(griff):
                n += 1
                s.note(EP, t0 + schlag * TICKS + spielend(n, 7, 4), dauer * TICKS, hoehe, staerke + 3 * stimme)
    return s


def bass():
    s = Spur("Bass")
    s.dazu(0, 0xC0 | BASS, 33)
    s.dazu(0, 0xB0 | BASS, 7, 84)
    n = 0
    for takt in range(16):
        t0 = takt * TAKT
        grund = FOLGE[takt % 4][0] if takt < 14 else 36
        naechster = FOLGE[(takt + 1) % 4][0] if takt < 13 else 36
        if takt == 15:
            s.note(BASS, t0, 1.9 * TICKS, 36, 96)
            break
        for schlag, dauer, hoehe, staerke in ((0, 1.3, grund, 100), (1.5, 0.4, grund, 78), (2, 1.3, grund + 7, 92),
                                              (3.5, 0.45, naechster + 1, 82)):
            n += 1
            s.note(BASS, t0 + schlag * TICKS + spielend(n, 5), dauer * TICKS, hoehe, staerke)
    return s


def saxophon():
    s = Spur("Saxophone")
    s.dazu(0, 0xC0 | SAX, 66)
    s.dazu(0, 0xB0 | SAX, 7, 127)  # die Melodie steht vorn (gemessen S301, rund 5 dB ueber dem Bass)
    s.dazu(0, 0xB0 | SAX, 10, 74)
    s.dazu(0, 0xB0 | SAX, 11, 100)
    for i, (takt, schlag, dauer, hoehe) in enumerate(MELODIE):
        # etwas hinter dem Schlag, wie ein Solist
        t0 = takt * TAKT + schlag * TICKS + spielend(i, 6, 14)
        s.note(SAX, t0, dauer * TICKS - 24, hoehe, 96 + 9 * (dauer >= 1) + (i * 5) % 7)
        if dauer < 1.2:
            continue
        # lange Toene: von unten hineingeschliffen (die Vorgabe des Bends sind zwei Halbtoene), dann ein Schweller
        for k in range(9):
            s.biegung(SAX, t0 + k * 10, -4096 + 512 * k)
        for k in range(17):
            bogen = 1 - abs(k / 16 - 0.55) / 0.55
            s.dazu(t0 + dauer * TICKS * k / 18, 0xB0 | SAX, 11, round(88 + 39 * max(0.0, bogen)))
        s.dazu(t0 + dauer * TICKS, 0xB0 | SAX, 11, 100)
    return s


def streicher():
    s = Spur("Strings")
    s.dazu(0, 0xC0 | STREICHER, 48)
    s.dazu(0, 0xB0 | STREICHER, 7, 68)
    for takt in range(8, 16):
        griff = STREICHER_GRIFFE[takt % 4] if takt < 14 else (64, 67)
        for j, hoehe in enumerate(griff):
            s.note(STREICHER, takt * TAKT + spielend(takt * 2 + j, 6), (TAKT if takt < 15 else 2 * TICKS) - 30, hoehe, 72)
    return s


def schlagzeug():
    s = Spur("Drums")
    s.dazu(0, 0xB0 | DRUMS, 7, 92)
    kick, rim, snare, hat, offen, crash = 36, 37, 38, 42, 46, 49
    kurz = TICKS // 8

    def schlag(takt, beat, taste, staerke):
        s.note(DRUMS, takt * TAKT + round(beat * TICKS), kurz, taste, staerke)

    for takt in range(15):
        for beat in (0, 2.5) if takt % 2 == 0 else (0, 1.75, 2.5):
            schlag(takt, beat, kick, 104 if beat == 0 else 88)
        for beat in (1, 3):
            if takt == 11 and beat == 3:
                continue  # dort die Triole
            schlag(takt, beat, rim if takt < 4 else snare, 96)
        for achtel in range(8):
            if takt == 11 and achtel >= 6:
                break
            auf = takt % 4 == 3 and achtel == 7
            schlag(takt, achtel / 2, offen if auf else hat, 84 if achtel % 2 == 0 else 62)
    for i, tom in enumerate((45, 43, 41)):
        schlag(11, 3 + i / 3, tom, 92 + 6 * i)
    for takt in (4, 8, 12, 15):
        schlag(takt, 0, crash, 100)
    schlag(15, 0, kick, 104)
    return s


def main():
    spuren = [dirigent(), e_piano(), bass(), saxophon(), streicher(), schlagzeug()]
    kopf = b"MThd" + (6).to_bytes(4, "big") + (1).to_bytes(2, "big") + len(spuren).to_bytes(2, "big") + TICKS.to_bytes(2, "big")
    ziel = Path(__file__).resolve().parent / "band_demo.mid"
    ziel.write_bytes(kopf + b"".join(s.alsbytes() for s in spuren))
    print(ziel.name, ziel.stat().st_size, "Bytes")


if __name__ == "__main__":
    main()
