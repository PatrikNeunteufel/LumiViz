"""Fingerings of the flutes over their range (38-2), checked against the measured impedances where there are any.

Usage: python 2027-01-01_S327_griffe.py <Cfoot.xlsx> [<table.tsv to write>]

Boehm flute: the keywork (which finger closes which hole) is read off the open holes of Wolfe & Smith 2003 Table II for C4 to B4; the
third octave are the usual fingerings of the C flute. Every fingering is compared with the minima measured at UNSW (46 fingerings, local).
Mouth hole as in 2027-01-01_S327_mund_und_griffe.py with the pipe of Wolfe et al. 2001 (6.0 mm, d 7.8 mm), which stands for lips and face.
"""
import importlib.util
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("mouth", HERE / "2027-01-01_S327_mund_und_griffe.py")
M = importlib.util.module_from_spec(spec)
spec.loader.exec_module(M)

# holes in the order of the table; a finger closes: L1, thumb, L2, L3, G# key (opens), R1, R2, R3, D# key (opens), C# and C foot keys
NAMES = ["Tr1", "Tr2", "C#", "C", "B", "A#", "A", "G#", "G# dup.", "G", "F#", "F", "E", "D#", "D", "foot"]
CLOSES = {"1": ["C#"], "T": ["C"], "2": ["B", "A#"], "3": ["A", "G# dup."], "r": ["B", "G", "F#"], "s": ["G", "F"], "t": ["G", "E"], "c": ["D"], "b": ["foot"]}
REST_CLOSED = {"Tr1", "Tr2", "G#", "D#"}
OPENS = {"g": ["G#"], "e": ["D#"], "x": ["Tr2"], "y": ["Tr1"]}
# fingers of the left hand 1 T 2 3, right hand r s t; e D# key, g G# key, c C# key, b C key, x y trill keys
FLUTE = {60: "1T23rstcb", 61: "1T23rstc", 62: "1T23rst", 63: "1T23rste", 64: "1T23rse", 65: "1T23re", 66: "1T23te", 67: "1T23e", 68: "1T23ge", 69: "1T2e",
         70: "1Tre", 71: "1Te", 72: "1e", 73: "e", 74: "T23rst", 75: "T23rste", 76: "1T23rse", 77: "1T23re", 78: "1T23te", 79: "1T23e", 80: "1T23ge", 81: "1T2e",
         82: "1Tre", 83: "1Te", 84: "1e", 85: "e", 86: "T23e", 87: "1T23grste", 88: "1T2rse", 89: "1T3re", 90: "1T3te", 91: "123e", 92: "23ge", 93: "T2re", 94: "1Trx",
         95: "1T3y", 96: "123gr"}
UNSW = {60: "C4", 61: "C#4", 62: "D4", 63: "D#4", 64: "E4-5", 65: "F4-5", 66: "F#4-5", 67: "G4-5", 68: "G#4-5", 69: "A4-5", 70: "A#4-5", 71: "B4-5", 72: "C5-6",
        73: "C#5-6", 74: "D5", 75: "D#5", 86: "D6-C5_covered", 87: "D#6", 88: "E6_nosplit", 89: "F6", 90: "F#6", 91: "G6", 92: "G#6", 93: "A6", 94: "A#6", 95: "B6", 96: "C7"}


def open_holes(fingers):
    closed = set(REST_CLOSED)
    for c in fingers:
        closed |= set(CLOSES.get(c, []))
        closed -= set(OPENS.get(c, []))
    return [n not in closed for n in NAMES]


def main():
    old = M.load(HERE / "2026-12-31_S327_querfloete_impedanz.py")
    f, measured = old.measured(sys.argv[1])
    points, holes = M.flute_table()
    assert [h["name"] for h in holes][:15] == NAMES[:15], [h["name"] for h in holes]
    lab, play = M.Air(25.0, humid=True), M.Air(26.85)
    out = ["# Griffe der Querfloete: Taste, Finger, offene Loecher, Nummer der Resonanz, gerechnete Resonanz bei 26,85 Grad C gegen a' = 440 Hz (Cent)",
           "# Finger: 1 T 2 3 links, r s t rechts, g Gis-Klappe, e Dis-Klappe, c Cis-Fuss, b C-Fuss, x y Trillerklappen",
           "taste\tfinger\toffen\tresonanz\tcent\tguete"]
    first, others, tuned = [], [], []
    for pads in (False, True):
        hs = [dict(h, pad=h["pad"] if pads else None) for h in holes]
        flute, rows = M.Flute(lab, points, hs), []
        for key, name in UNSW.items():
            op = open_holes(FLUTE[key])
            total = lambda g: M.lips(lab, 2 * np.pi * g, M.mouth_hole(lab, 2 * np.pi * g, flute.down(g, op)))
            goal = [g for g in old.minima(f, measured[name], 12) if g < 2600]
            nominal = 440 * 2 ** ((key - 69) / 12)
            cents = [M.resonance(total, g, 150)[1] for g in goal]
            near = int(np.argmin([abs(math.log(g / nominal)) for g in goal]))
            rows.append((key, name, cents, near, goal))
            if pads:
                print(f"{key} {name:14s} played {goal[near]:6.0f} Hz {cents[near]:+4.0f}   all " + " ".join(f"{g:.0f}:{c:+.0f}" for g, c in zip(goal, cents)))
        print("with pads" if pads else "without pads")
        M.summary("the resonance that plays, keys 60 to 75", [r[2][r[3]] for r in rows if r[0] < 80])
        M.summary("the resonance that plays, keys 86 to 96", [r[2][r[3]] for r in rows if r[0] > 80])
        M.summary("all minima below 2600 Hz", [c for r in rows for c in r[2]])
    flute = M.Flute(play, points, holes)
    for key, fingers in FLUTE.items():
        op = open_holes(fingers)
        total = lambda g: M.lips(play, 2 * np.pi * g, M.mouth_hole(play, 2 * np.pi * g, flute.down(g, op)))
        nominal = 440 * 2 ** ((key - 69) / 12)
        f0, cents, q = M.resonance(total, nominal, 150)
        grid = np.arange(200.0, f0 - 15, 3.0)
        a = np.abs(total(grid))
        below = sum(1 for i in range(1, len(a) - 1) if a[i] < a[i - 1] and a[i] <= a[i + 1])
        out.append(f"{key}\t{fingers}\t{' '.join(n for n, o in zip(NAMES, op) if o)}\t{below + 1}\t{cents:+.0f}\t{q:.0f}")
        tuned.append(cents)
    print("\n".join(out[2:]))
    M.summary("resonance against equal temperament", tuned)
    if len(sys.argv) > 2:
        pathlib.Path(sys.argv[2]).write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
