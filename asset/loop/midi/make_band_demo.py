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
BAR = 4 * TICKS
EP, BASS, SAX, STRINGS, DRUMS = 0, 1, 2, 3, 9

# D-Moll, G, C, A7 — Grundton des Basses und der Griff des E-Pianos
SEQUENCE = [(38, (53, 57, 60, 64)), (31, (53, 57, 59, 64)), (36, (52, 55, 59, 62)), (33, (55, 61, 65))]
STRINGS_GRIPS = [(62, 69), (62, 67), (64, 67), (61, 67)]

# Saxophon: Takt (ab 0), Schlag, Dauer in Schlaegen, Tonhoehe
MELODY = [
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


def playing(i, extent, offset=0):
    """Ein paar Ticks neben dem Schlag, bei jedem Lauf dieselben."""
    return offset + (i * 7919 % (2 * extent + 1)) - extent


class Lane:
    def __init__(self, name):
        self.name = name
        self.events = []

    def add(self, tick, *bytes_):
        self.events.append((max(0, round(tick)), bytes(bytes_)))

    def note(self, channel, tick, duration, rise, strength):
        self.add(tick, 0x90 | channel, rise, strength)
        self.add(max(0, round(tick)) + max(1, round(duration)), 0x80 | channel, rise, 0)

    def bend(self, channel, tick, number_value):
        self.add(tick, 0xE0 | channel, (number_value + 8192) & 0x7F, (number_value + 8192) >> 7)

    def alsbytes(self):
        name = self.name.encode("ascii")
        result = bytearray(b"\x00\xff\x03" + bytes([len(name)]) + name)
        now = 0
        # bei gleicher Zeit zuerst, was endet: eine wiederholte Taste beginnt sonst, bevor sie losgelassen ist
        for tick, data in sorted(self.events, key=lambda e: (e[0], e[1][0] & 0xF0 != 0x80)):
            result += length(tick - now) + data
            now = tick
        result += b"\x00\xff\x2f\x00"
        return b"MTrk" + len(result).to_bytes(4, "big") + bytes(result)


def length(number_value):
    parts = [number_value & 0x7F]
    while number_value := number_value >> 7:
        parts.insert(0, number_value & 0x7F | 0x80)
    return bytes(parts)


def conductor():
    s = Lane("Band demo")
    s.add(0, 0xFF, 0x58, 4, 4, 2, 24, 8)
    s.add(15 * BAR, 0xFF, 0x58, 4, 2, 2, 24, 8)
    tempi = [(0, 96)] + [(14 * BAR + i * TICKS, bpm) for i, bpm in enumerate((92, 86, 78, 68, 60))]
    for tick, bpm in tempi:
        s.add(tick, 0xFF, 0x51, 3, *round(60_000_000 / bpm).to_bytes(3, "big"))
    return s


def e_piano():
    s = Lane("E-Piano")
    s.add(0, 0xC0 | EP, 4)
    s.add(0, 0xB0 | EP, 7, 76)
    s.add(0, 0xB0 | EP, 10, 48)
    n = 0
    for bar in range(16):
        grip = SEQUENCE[bar % 4][1] if bar < 15 else (52, 55, 59, 62)
        if bar == 14:
            grip = (52, 55, 59, 62)
        t0 = bar * BAR
        s.add(t0 + 40, 0xB0 | EP, 64, 127)
        s.add(t0 + (BAR if bar < 15 else 2 * TICKS) - 20, 0xB0 | EP, 64, 0)
        beats = [(0, 1.25, 78), (1.5, 0.4, 62), (2.5, 1.2, 70)] if bar < 15 else [(0, 1.9, 74)]
        for strike, duration, strength in beats:
            for voice, rise in enumerate(grip):
                n += 1
                s.note(EP, t0 + strike * TICKS + playing(n, 7, 4), duration * TICKS, rise, strength + 3 * voice)
    return s


def bass():
    s = Lane("Bass")
    s.add(0, 0xC0 | BASS, 33)
    s.add(0, 0xB0 | BASS, 7, 84)
    n = 0
    for bar in range(16):
        t0 = bar * BAR
        reason = SEQUENCE[bar % 4][0] if bar < 14 else 36
        next_ = SEQUENCE[(bar + 1) % 4][0] if bar < 13 else 36
        if bar == 15:
            s.note(BASS, t0, 1.9 * TICKS, 36, 96)
            break
        for strike, duration, rise, strength in ((0, 1.3, reason, 100), (1.5, 0.4, reason, 78), (2, 1.3, reason + 7, 92),
                                              (3.5, 0.45, next_ + 1, 82)):
            n += 1
            s.note(BASS, t0 + strike * TICKS + playing(n, 5), duration * TICKS, rise, strength)
    return s


def saxophone():
    s = Lane("Saxophone")
    s.add(0, 0xC0 | SAX, 66)
    s.add(0, 0xB0 | SAX, 7, 127)  # die Melodie steht vorn (gemessen S301, rund 5 dB ueber dem Bass)
    s.add(0, 0xB0 | SAX, 10, 74)
    s.add(0, 0xB0 | SAX, 11, 100)
    for i, (bar, strike, duration, rise) in enumerate(MELODY):
        # etwas hinter dem Schlag, wie ein Solist
        t0 = bar * BAR + strike * TICKS + playing(i, 6, 14)
        s.note(SAX, t0, duration * TICKS - 24, rise, 96 + 9 * (duration >= 1) + (i * 5) % 7)
        if duration < 1.2:
            continue
        # lange Toene: von unten hineingeschliffen (die Vorgabe des Bends sind zwei Halbtoene), dann ein Schweller
        for k in range(9):
            s.bend(SAX, t0 + k * 10, -4096 + 512 * k)
        for k in range(17):
            bow = 1 - abs(k / 16 - 0.55) / 0.55
            s.add(t0 + duration * TICKS * k / 18, 0xB0 | SAX, 11, round(88 + 39 * max(0.0, bow)))
        s.add(t0 + duration * TICKS, 0xB0 | SAX, 11, 100)
    return s


def strings():
    s = Lane("Strings")
    s.add(0, 0xC0 | STRINGS, 48)
    s.add(0, 0xB0 | STRINGS, 7, 68)
    for bar in range(8, 16):
        grip = STRINGS_GRIPS[bar % 4] if bar < 14 else (64, 67)
        for j, rise in enumerate(grip):
            s.note(STRINGS, bar * BAR + playing(bar * 2 + j, 6), (BAR if bar < 15 else 2 * TICKS) - 30, rise, 72)
    return s


def drums():
    s = Lane("Drums")
    s.add(0, 0xB0 | DRUMS, 7, 92)
    kick, rim, snare, has, open_, crash = 36, 37, 38, 42, 46, 49
    brief = TICKS // 8

    def strike(bar, beat, piano_key, strength):
        s.note(DRUMS, bar * BAR + round(beat * TICKS), brief, piano_key, strength)

    for bar in range(15):
        for beat in (0, 2.5) if bar % 2 == 0 else (0, 1.75, 2.5):
            strike(bar, beat, kick, 104 if beat == 0 else 88)
        for beat in (1, 3):
            if bar == 11 and beat == 3:
                continue  # dort die Triole
            strike(bar, beat, rim if bar < 4 else snare, 96)
        for eighth in range(8):
            if bar == 11 and eighth >= 6:
                break
            is_open = bar % 4 == 3 and eighth == 7
            strike(bar, eighth / 2, open_ if is_open else has, 84 if eighth % 2 == 0 else 62)
    for i, tom in enumerate((45, 43, 41)):
        strike(11, 3 + i / 3, tom, 92 + 6 * i)
    for bar in (4, 8, 12, 15):
        strike(bar, 0, crash, 100)
    strike(15, 0, kick, 104)
    return s


def main():
    lane_list = [conductor(), e_piano(), bass(), saxophone(), strings(), drums()]
    header = b"MThd" + (6).to_bytes(4, "big") + (1).to_bytes(2, "big") + len(lane_list).to_bytes(2, "big") + TICKS.to_bytes(2, "big")
    target_path = Path(__file__).resolve().parent / "band_demo.mid"
    target_path.write_bytes(header + b"".join(s.alsbytes() for s in lane_list))
    print(target_path.name, target_path.stat().st_size, "Bytes")


if __name__ == "__main__":
    main()
