"""Liest eine Standard-MIDI-Datei (Format 0 oder 1) und gibt die Noten je Takt in der Form der ganzen Stuecke aus
(Teilplan GS-3, S255; Entscheid GS6 a: ein gemeinfreier Mutopia-Satz ist die Grundlage der Tonhoehen und Dauern,
Takt fuer Takt gegen die Erstausgabe geprueft). Kein fremdes Paket — nur die Teile der Norm, die ein Mutopia-Satz
benutzt (Noten, Tempo, Takt, laufender Status, SysEx und Meta ueberspringen).

    python asset/loop/midi_takte.py <datei.mid> <schritte je Viertel> [<auftakt in Vierteln>] > <ausgabe.py>

Schreibt ein Python-Modul `TAKTE = {takt: dict(<stimme>=[(anfang, dauer, [toene]), ...], ped=[], dyn=[])}`; die
Stimmen heissen nach den Spuren (`spur1`, `spur2`, ...). Gleichzeitige Toene gleicher Dauer in einer Spur werden ein
Akkord. Toene, die ueber den Takt reichen, bleiben im Takt ihres Anfangs mit voller Dauer (wie in der Nocturne).
Takt 0 ist der Auftakt, falls einer angegeben ist. Dynamik und Pedal fehlen im MIDI eines Mutopia-Satzes (der
`Dynamic_performer` ist dort entfernt) — sie kommen von Hand aus der Erstausgabe.
"""

import sys
from collections import defaultdict

# Namen mit b (die Ragtimes stehen in b-Tonarten); das MIDI kennt keine Schreibweise, gegen die Ausgabe zaehlt der Ton
NAMEN = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def tonname(midi):
    return f"{NAMEN[midi % 12]}{midi // 12 - 1}"


def varlen(daten, i):
    wert = 0
    while True:
        b = daten[i]
        i += 1
        wert = (wert << 7) | (b & 0x7F)
        if not b & 0x80:
            return wert, i


def lies(pfad):
    """-> (ticks je Viertel, Liste der Spuren mit (start, ende, hoehe)), Taktangaben [(tick, zaehler, nenner)]."""
    daten = open(pfad, "rb").read()
    assert daten[:4] == b"MThd"
    teilung = int.from_bytes(daten[12:14], "big")
    assert not teilung & 0x8000, "SMPTE-Zeit nicht unterstuetzt"
    i, spuren, takte = 14, [], []
    while i < len(daten):
        art, laenge = daten[i:i + 4], int.from_bytes(daten[i + 4:i + 8], "big")
        j, ende_spur = i + 8, i + 8 + laenge
        i = ende_spur
        if art != b"MTrk":
            continue
        tick, status, offen, noten = 0, 0, {}, []
        while j < ende_spur:
            delta, j = varlen(daten, j)
            tick += delta
            b = daten[j]
            if b == 0xFF:
                typ = daten[j + 1]
                l, k = varlen(daten, j + 2)
                if typ == 0x58:
                    takte.append((tick, daten[k], 2 ** daten[k + 1]))
                j = k + l
                continue
            if b in (0xF0, 0xF7):
                l, k = varlen(daten, j + 1)
                j = k + l
                continue
            if b & 0x80:
                status, j = b, j + 1
            hoch = status & 0xF0
            if hoch in (0x80, 0x90):
                hoehe, staerke = daten[j], daten[j + 1]
                j += 2
                if hoch == 0x90 and staerke > 0:
                    offen.setdefault((status & 0x0F, hoehe), []).append(tick)
                else:
                    starts = offen.get((status & 0x0F, hoehe))
                    if starts:
                        noten.append((starts.pop(0), tick, hoehe))
            elif hoch in (0xA0, 0xB0, 0xE0):
                j += 2
            elif hoch in (0xC0, 0xD0):
                j += 1
        if noten:
            spuren.append(sorted(noten))
    return teilung, spuren, takte


def zahl(x):
    return int(x) if abs(x - round(x)) < 1e-9 else round(x, 6)


def main():
    pfad, je_viertel = sys.argv[1], int(sys.argv[2])
    auftakt_v = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
    teilung, spuren, taktangaben = lies(pfad)
    zaehler, nenner = (taktangaben[0][1], taktangaben[0][2]) if taktangaben else (4, 4)
    assert all((z, n) == (zaehler, nenner) for _, z, n in taktangaben), f"Taktwechsel: {taktangaben}"
    takt_v = zaehler * 4 / nenner
    takt_s = takt_v * je_viertel
    schritt = teilung / je_viertel  # Ticks je Schritt
    versatz = (takt_v - auftakt_v) * je_viertel if auftakt_v else 0.0
    takte = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    for n, spur in enumerate(spuren, 1):
        for start, ende, hoehe in spur:
            s = start / schritt + versatz
            t = int(s // takt_s) + (0 if auftakt_v else 1)
            if not auftakt_v:
                s += takt_s
            anfang = s - (s // takt_s) * takt_s
            takte[t][f"spur{n}"][(zahl(anfang), zahl((ende - start) / schritt))].append(hoehe)
    print(f'"""Aus {pfad.replace(chr(92), "/").split("/")[-1]} gelesen von midi_takte.py: {zaehler}/{nenner}, '
          f'{je_viertel} Schritte je Viertel, Auftakt {auftakt_v} Viertel."""')
    print()
    print("TAKTE = {")
    for t in sorted(takte):
        felder = []
        for stimme in sorted(takte[t]):
            eintraege = ", ".join(f"({a}, {d}, {[tonname(h) for h in sorted(hs)]})"
                                  for (a, d), hs in sorted(takte[t][stimme].items()))
            felder.append(f"{stimme}=[{eintraege}]")
        print(f"    {t}: dict({', '.join(felder)}, ped=[], dyn=[]),")
    print("}")


if __name__ == "__main__":
    main()
