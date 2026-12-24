"""Die mitgelieferten Loops des Fluegels (S157, Stufe 31d-8 „Spielbar“, Entscheid Patrik SP1 a;
docs/audio/Spielweisen_Konzept.md §4.1, Teilplan 31d-8, Schritt 8.4).

    python asset/loop/make_grand_piano_loops.py
    python asset/loop/instrument_levels.py --loops

Schreibt `asset/loop/modelled_instruments/grand_piano_demo.lvloop` (seit S182 dort, IL3 a): acht Takte, 72 bpm, linke Hand gebrochene
Akkorde (Grundton, Quinte, Terz eine Oktave hoeher, Oktave als Achtel; C, Am, F, G, C, Am, G,
im letzten Takt C gehalten), rechte Hand eine Melodie aus Vierteln und Halben. Keine Spuren,
kein Pedal (Mitschwingen kommt mit 31e). Selbst gesetzt, kein fremdes Werk.

Ein Fluegel spielt in **einem** Muster mit beiden Haenden, in einem Kanal, Pan 0 (HD1 a, S157):
ein Daempfersystem, eine Pedal-Spur; den Raum gibt der Boden. Die Lautstaerke ist fuer den
Pegel des Instruments auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt = neu, DL1 a).

Danach `instrument_levels.py --loops` (zieht den Loop auf den Pegel der Instrumente nach, wie
jeden anderen) und `instrument_catalog.py` (das Genre des Loops wird das Genre von
`grand_piano`). 31d-9 und 31h-3 bauen dieses Skript fuer die Chopin-Loops aus (CH1 a, CH2 a).
Kein Zufall: zwei Laeufe ergeben dieselbe Datei.

Schreibt dazu `asset/loop/modelled_instruments/half_pedal_demo.lvloop` (S306, HP7-3 a): das halbe Pedal am Fluegel —
G3 und danach ein Dreiklang, je eine Sekunde gehalten, je einmal mit *Sustain* 0, 0,25, 0,5, 0,75 und 1; ein Takt je
Stellung (4 s), das Pedal kommt vor dem Loslassen und geht kurz vor dem naechsten Takt zurueck. Fassung 14 wie die
Nocturne (Punkte als Spruenge), der Pegel steht in `loop_lautstaerke.LAUT` (LV1 a).

Schreibt dazu `asset/loop/modelled_instruments/full/nocturne_demo.lvloop` (31d-9, S158; seit S182 unter full/): die Nocturne Op. 9 Nr. 2 ganz, aus den Daten in
`nocturne_op9_2.py` — ein Muster *Piano* mit beiden Haenden (HD1 a), Stimmen *Right hand* / *Left hand* nach System
(N5 a), Pedal-Spur Sustain nach *Ped.* und ✱ (N3 a), Staerke nach der Tafel mit Gabeln (N2 a, DY1 a), festes Tempo
♪ = 132 (N4 a), Auftakt vorn (N7 a), Kadenz und Schlussfermate nach N8 a; Fassung 14, immer alle Felder. Was die
Beschreibung des Loops sagt (Tafel, Tempo-Stellen, Verzierungen, Abweichungen), steht in README.md.
`instrument_levels.py --loops` laesst Fassung 14 unberuehrt — der Pegel steht hier (`NOCTURNE_GAIN_DB`).
"""

import math
from pathlib import Path

import nocturne_op9_2
from whole_piece import PieceSet, Piece, note_with_offset, lane_list, pitch  # noqa: F401 (Namen fuer Proben)
from loop_volume import loudness
from make_examples import BAR, als_text, loop, pattern

HERE = Path(__file__).resolve().parent

EIGHTH = BAR // 8

# je Takt der Grundton der linken Hand (MIDI); der letzte Takt haelt C
CHORDS = [36, 33, 41, 43, 36, 33, 43]


def left_hand():
    notes = []
    for bar, reason in enumerate(CHORDS):
        # Grundton, Quinte, Terz eine Oktave hoeher, Oktave — zweimal je Takt; Dur ausser auf A (Moll)
        third = 15 if reason == 33 else 16
        sequence = [reason, reason + 7, reason + third, reason + 12] * 2
        for i, rise in enumerate(sequence):
            notes.append((bar * BAR + i * EIGHTH, EIGHTH, rise, 0.55 if i == 0 else 0.45))
    ending = len(CHORDS) * BAR
    notes += [(ending, BAR, h, 0.5) for h in (36, 43, 52)]
    return notes


# (Schritt im Takt, Laenge, Hoehe, Anschlag) je Takt; Viertel = 4 Schritte
MELODY = [
    [(0, 4, 76, 0.7), (4, 4, 74, 0.6), (8, 8, 72, 0.65)],
    [(0, 4, 72, 0.6), (4, 4, 76, 0.7), (8, 8, 81, 0.8)],
    [(0, 4, 79, 0.7), (4, 4, 77, 0.6), (8, 4, 76, 0.6), (12, 4, 74, 0.55)],
    [(0, 8, 74, 0.65), (8, 4, 71, 0.55), (12, 4, 67, 0.5)],
    [(0, 4, 72, 0.65), (4, 4, 76, 0.7), (8, 8, 79, 0.75)],
    [(0, 4, 81, 0.8), (4, 4, 79, 0.7), (8, 8, 76, 0.65)],
    [(0, 4, 74, 0.6), (4, 4, 71, 0.55), (8, 4, 74, 0.6), (12, 4, 67, 0.5)],
    [(0, 16, 72, 0.6)],
]


def right_hand():
    return [(bar * BAR + s, l, h, a) for bar, notes in enumerate(MELODY) for s, l, h, a in notes]


def grand_piano_demo():
    bars = len(MELODY)
    return loop(
        "Grand piano demo", "Classical", 72, loudness("modelled_instruments/grand_piano_demo", 0.35),  # LV1 a
        # beide Haende in einem Muster (HD1 a); die Stimmen je Note (HD2 a) kommen mit 31d-9 in die Datei
        [pattern("Piano", "grand_piano", left_hand() + right_hand(), loudness=0.8, pan=0.0, bars=bars)],
        [("Piano", [("Piano", 0, 1)])],
    )


# --- das halbe Pedal (S306) -----------------------------------------------------------------------------------------

PEDAL_POSITIONS = (0.0, 0.25, 0.5, 0.75, 1.0)


def half_pedal_demo():
    notes, sustain = [], []
    for t in range(2 * len(PEDAL_POSITIONS)):
        start = t * BAR
        pedal_position = PEDAL_POSITIONS[t % len(PEDAL_POSITIONS)]
        for rise in ((55,) if t < len(PEDAL_POSITIONS) else (48, 55, 64)):  # G3, dann C3 G3 E4
            notes.append([start, 4, rise, 0.7])  # ein Schlag = 1 s
        if pedal_position > 0.0:
            sustain += [(start + 2, pedal_position), (start + 15, 0.0)]
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 60, "beatsPerBar": 4, "stepsPerBeat": 4, "swing": 0.0,
        "volume": loudness("modelled_instruments/half_pedal_demo", 0.35), "limiter": False,  # LV1 a
        "tags": {"title": "Half pedal demo", "artist": "LumiViz", "genre": "Classical"},
        "patterns": [{
            "name": "Piano", "kind": "instrument", "bars": 2 * len(PEDAL_POSITIONS), "instrument": "grand_piano",
            "volume": 0.8, "pan": 0.0, "mute": False, "notes": notes, "voices": [], "lanes": lane_list([list(p) for p in sustain]),
        }],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}], "gain": 0.0}],
    }


# --- Nocturne Op. 9 Nr. 2 (31d-9, CH1 a; Daten in nocturne_op9_2.py) ---------------------------------------------

NOCTURNE_BAR = 48  # 12/8: zwoelf Achtel zu vier Schritten (Zweiunddreissigstel)
NOCTURNE_PICKUP_BAR = 44  # Schritt des Auftakts in Takt 0 — er liegt im Loop bei 0 (N7 a)
# N2 a: die Tafel in dB der Anschlagstufe (Stufe 0 = 5 m/s Hammer, HK2 a). Seit S160 (DY2 a) auf 21 dB gespreizt:
# gemessene Hammergeschwindigkeiten gespielter Toene reichen von 0,37 bis 4,07 m/s (Goebl, Bresin & Galembo 2004,
# ISMA Nara, §2.2 „Stimuli“; OFAI TR-2004-02, S. 2), die Tafel setzt ppp 0,45 m/s ... ff 5 m/s; das Modell spreizt am Ausgang 0,9-1,4 dB je dB Stufe (S160,
# `spreizung_messen.py`), die alte Tafel (ppp -30 ... ff 0, S157) gab 26-41 dB. Ein Akzent 4 dB ueber der Umgebung.
NOCTURNE_STEPS = {"ppp": -21, "pp": -18, "p": -14, "mp": -11, "mf": -8, "f": -4, "ff": 0}
NOCTURNE_ACCENT_DB = 4
NOCTURNE_GABEL_DB = 4  # eine Gabel ohne Buchstaben an ihrem Ende fuehrt so weit hin (DY1 a)
NOCTURNE_DEFAULT = "p"  # vor dem ersten Zeichen (die Ausgabe: espress. dolce, ohne Buchstaben)
# Fader des Kanals (9.5, S158, NP1 a): die Spitze der gerechneten Nocturne (die Kadenz im ff) bei −1 dBFS; mit +10 dB
# lag sie bei 2,40 (+7,6 dB) und die leisen Stellen so laut wie grand_piano_demo. S160: mit +1,4 dB lag sie bei 0,866
# (−1,25 dBFS), darum +1,65 dB (LUMIVIZ_LOOP_WAV misst sie: „groesster Betrag“); mit dem Boden nach HU4-1 a und dem
# neuen Level des Fluegels (4,2418) lag sie bei 0,938 (−0,55 dBFS), darum +1,2 dB. NP2 a (S161, Hoerurteil Patrik:
# +5 dB mit Limiter noch etwas leise): +7 dB, der Limiter des Loops faengt die Kadenz (rund 0,7 s ueber 0 dBFS, bis 4 dB).
NOCTURNE_GAIN_DB = 7.0
NOCTURNE_LIMITER = True
RIGHT_HAND, LEFT_HAND = 1, 2  # Stimmen nach System (N5 a)
# Der Schreiber liegt seit S255 (GS-2) in whole_piece.py; die Nocturne bleibt Byte fuer Byte gleich.
NOCTURNE_SET = PieceSet(
    bar=NOCTURNE_BAR, pickup_bar=NOCTURNE_PICKUP_BAR, levels=NOCTURNE_STEPS, default_value=NOCTURNE_DEFAULT,
    voices={"rh": RIGHT_HAND, "lh": LEFT_HAND}, accent_db=NOCTURNE_ACCENT_DB, gabel_db=NOCTURNE_GABEL_DB,
    # nieder an jedem Schlag, hoch nach dem zweiten Achtel (N3 a)
    pedal_rules={"schlag": [(s, 1) for s in (0, 12, 24, 36)] + [(s + 8, 0) for s in (0, 12, 24, 36)]},
)


def nocturne_demo():
    piece = Piece(nocturne_op9_2.BARS, NOCTURNE_SET)
    notes = piece.notes()
    bars = math.ceil(max(n[0] + n[1] for n in notes) / NOCTURNE_BAR)
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": bars, "instrument": "grand_piano", "volume": 0.8, "pan": 0.0,
        "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 132, "beatsPerBar": 12, "stepsPerBeat": 4, "swing": 0.0,
        "tempo": piece.tempo(132),  # SPT-6b: Agogik nach Bericht 53 (AG3 a, AG6 a), die Kadenz frei statt N8 a
        "volume": 0.35, "limiter": NOCTURNE_LIMITER,
        "tags": {"title": "Nocturne Op. 9 No. 2", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": NOCTURNE_GAIN_DB}],
    }


# S182 (IL3 a): die Loops des Fluegels liegen bei den Instrumenten mit Kern, ganze Stuecke unter full/
LOOPS = {"modelled_instruments/grand_piano_demo": grand_piano_demo, "modelled_instruments/half_pedal_demo": half_pedal_demo,
         "modelled_instruments/full/nocturne_demo": nocturne_demo}


def main():
    for name, build in LOOPS.items():
        target_path = HERE / (name + ".lvloop")
        target_path.parent.mkdir(parents=True, exist_ok=True)
        target_path.write_text(als_text(build()), encoding="utf-8", newline="\n")
    print(len(LOOPS), "grand piano loop(s)")


if __name__ == "__main__":
    main()
