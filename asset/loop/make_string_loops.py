"""Loops zu den Saiteninstrumenten aus Stufe 23 (S133, Wunsch Patrik: Vergleiche
der alten mit den neuen Instrumenten, und Beispiele mit den neuen).

    python asset/loop/make_string_loops.py

Schreibt

- `asset/loop/vergleich/*.lvloop` — je ein mitgelieferter Loop zweimal: zuerst
  mit den Instrumenten „(old)“ (`<name>_old`), danach mit den umgestellten. Die
  anderen Spuren spielen beide Male gleich. Der Ordner zaehlt nicht fuer die
  Genres der Instrumente (`instrument_katalog.genres_aus_loops` liest nur
  `*_demo.lvloop` und `genres/`): die alten bleiben ohne Genre.
- `asset/loop/*_demo.lvloop` — vier Beispiele mit den sechs neuen Instrumenten
  (S-G3 a): Jazz Guitar, Finger Bass, Ukulele, Drop D Guitar, Pizzicato Violin,
  Piezo Guitar.

**Reihenfolge:** zuerst dieses Skript, dann `make_string_instruments.py` (es
zaehlt die Genres aus den Beispielen). Zwei Laeufe ergeben dieselben Dateien.
Alles nach Rechnung gesetzt, nicht nach Gehoer.
"""

import copy
import json

from make_examples import HERE, als_text
from make_genres import Build, run_name, strike

CONVERTED = ("guitar", "nylon_guitar", "clean_guitar", "muted_guitar", "overdrive_guitar", "upright_bass",
              "slap_bass", "clavinet")

# --- Vergleiche: Quelle -> Name der Datei unter vergleich/
COMPARISONS = {
    "genres/bossa.lvloop": "bossa_old_new",
    "genres/funk.lvloop": "funk_old_new",
    "genres/disco.lvloop": "disco_old_new",
    "rock_demo.lvloop": "rock_old_new",
    "instrument_demo.lvloop": "guitar_old_new",
}


def comparison(source):
    """Den Loop zweimal hintereinander: erst mit den alten, dann mit den neuen Instrumenten."""
    loop = json.loads((HERE / source).read_text(encoding="utf-8"))
    bars = {p["name"]: p.get("bars", 4) for p in loop["patterns"]}
    length = max(c["start"] + c["repeat"] * bars[c["pattern"]] for k in loop["channels"] for c in k["clips"])
    old = {}
    for p in list(loop["patterns"]):
        if p.get("kind") == "instrument" and p.get("instrument") in CONVERTED:
            duplicate = copy.deepcopy(p)
            duplicate["name"] = p["name"] + " (old)"
            duplicate["instrument"] = p["instrument"] + "_old"
            loop["patterns"].append(duplicate)
            old[p["name"]] = duplicate["name"]
    for channel in loop["channels"]:
        front = [dict(c, pattern=old.get(c["pattern"], c["pattern"])) for c in channel["clips"]]
        back = [dict(c, start=c["start"] + length) for c in channel["clips"]]
        channel["clips"] = front + back
    tags = loop.setdefault("tags", {})
    tags["title"] = tags.get("title", "Loop") + " — old, then new"
    return loop


# --- Beispiele mit den neuen Instrumenten ---------------------------------------------

def jazz():
    # ii-V-I in C mit Wendung: Dm7 G7 Cmaj7 A7; die Gitarre auf 2 und 4, der Bass laeuft in Vierteln
    b = Build("Blue Room", "Jazz", 132, 0.35, swing=0.3)
    akk = [(50, 53, 57, 60), (55, 59, 62, 65), (48, 52, 55, 59), (45, 49, 52, 55)]
    gang = [(38, 41, 45, 48), (43, 47, 50, 41), (36, 40, 43, 45), (33, 37, 40, 43)]
    beat = b.drums("Swing", [("Kick", "kit:kick", 0.5, 0.0, "x.......x......."),
                             ("Snare", "kit:snare", 0.4, 0.1, "....x.......x..."),
                             ("Hi-Hat", "kit:hat_closed", 0.45, 0.3, "x..ox..ox..ox..o")])
    guitar = b.notes("Guitar", "jazz_guitar", b.bars(akk, lambda t, a: strike((4, 12), 3, a, 0.75) + strike((15,), 1, a[1:], 0.55)), 0.8, 0.25)
    bass = b.notes("Bass", "finger_bass", b.bars(gang, lambda t, g: run_name((0, 4, 8, 12), 4, g, 0.85, emphasized=(0,))), 0.9, -0.1)
    b.channel("Drums", (beat, 0, 2))
    b.channel("Guitar", (guitar, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return b.done()


def island():
    # C G Am F: die Ukulele schlaegt Achtel, die Piezo-Gitarre zupft die Akkorde, der Bass die Grundtoene
    b = Build("Lagoon", "World", 104, 0.35)
    uke = [(60, 64, 67, 72), (62, 67, 71), (64, 69, 72), (65, 69, 72)]
    low = [(48, 52, 55, 60), (43, 47, 50, 55), (45, 48, 52, 57), (41, 45, 48, 53)]
    reason = [36, 31, 33, 29]
    beat = b.drums("Shaker", [("Kick", "kit:kick", 0.6, 0.0, "x.......x......."),
                              ("Clap", "kit:clap", 0.4, 0.0, "....x.......x..."),
                              ("Shaker", "kit:hat_closed", 0.35, 0.3, "o.x.o.x.o.x.o.x.")])
    ukulele = b.notes("Ukulele", "ukulele", b.bars(uke, lambda t, a: strike((0, 3, 6, 8, 10, 14), 2, a, 0.7)), 0.85, 0.3)
    guitar = b.notes("Guitar", "piezo_guitar", b.bars(low, lambda t, a: run_name((0, 2, 4, 6, 8, 10, 12, 14), 2, a, 0.6, emphasized=(0, 8))), 0.6, -0.3)
    bass = b.notes("Bass", "finger_bass", b.bars(reason, lambda t, g: [(0, 6, g + 12, 0.9), (8, 4, g + 12, 0.75), (12, 4, g + 19, 0.7)]), 0.9)
    b.channel("Drums", (beat, 0, 2))
    b.channel("Ukulele", (ukulele, 0, 2))
    b.channel("Guitar", (guitar, 4, 1))
    b.channel("Bass", (bass, 0, 2))
    return b.done()


def low_d():
    # Drop D: Powerchords auf D, F, G, Bb — die tiefe Saite leer; der Bass doppelt den Grundton
    b = Build("Low D", "Rock", 140, 0.3)
    akk = [(38, 45, 50), (41, 48, 53), (43, 50, 55), (46, 53, 58)]
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.9, 0.0, "x.x.....x.x....."),
                            ("Snare", "kit:snare", 0.8, 0.0, "....x.......x..."),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x.x.x.x.x.x.x.x.")])
    riff = b.notes("Riff", "drop_d_guitar", b.bars(akk, lambda t, a: strike((0, 2, 4, 6, 8, 10), 2, a, 0.9) + strike((12, 14), 2, a[:2], 0.7)), 0.8, -0.2)
    bass = b.notes("Bass", "finger_bass", b.bars(akk, lambda t, a: run_name((0, 2, 4, 6, 8, 10, 12, 14), 2, (a[0],), 0.85, emphasized=(0, 8))), 0.9, 0.1)
    b.channel("Drums", (beat, 0, 2))
    b.channel("Riff", (riff, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return b.done()


def pizzicato():
    # G-Dur, zwei Violinen pizzicato: oben eine Melodie in Achteln, unten die Begleitung; der Bass gezupft
    b = Build("Pizzicato", "Classical", 112, 0.4)
    top = [(67, 71, 74, 79, 74, 71, 72, 74), (72, 76, 79, 76, 74, 72, 71, 69), (71, 74, 79, 74, 71, 67, 69, 71),
            (69, 72, 74, 72, 71, 69, 67, 67)]
    bottom = [(55, 59, 62), (60, 64, 67), (55, 59, 62), (62, 66, 69)]
    reason = [43, 48, 43, 50]
    melody = b.notes("Violin I", "pizzicato_violin", b.bars(top, lambda t, m: run_name((0, 2, 4, 6, 8, 10, 12, 14), 2, m, 0.75, emphasized=(0, 8))), 0.9, 0.3)
    accompaniment = b.notes("Violin II", "pizzicato_violin", b.bars(bottom, lambda t, a: strike((0, 4, 8, 12), 2, a, 0.6)), 0.7, -0.3)
    bass = b.notes("Bass", "finger_bass", b.bars(reason, lambda t, g: [(0, 4, g, 0.8), (8, 4, g + 7, 0.7)]), 0.7)
    b.channel("Violin I", (melody, 0, 2))
    b.channel("Violin II", (accompaniment, 0, 2))
    b.channel("Bass", (bass, 0, 2))
    return b.done()


EXAMPLES = {"jazz_guitar_demo": jazz, "ukulele_demo": island, "drop_d_demo": low_d, "pizzicato_demo": pizzicato}


def main():
    folder = HERE / "vergleich"
    folder.mkdir(exist_ok=True)
    for source, name in COMPARISONS.items():
        (folder / (name + ".lvloop")).write_text(als_text(comparison(source)), encoding="utf-8", newline="\n")
    for name, build in EXAMPLES.items():
        (HERE / (name + ".lvloop")).write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(COMPARISONS), "comparisons,", len(EXAMPLES), "examples")


if __name__ == "__main__":
    main()
