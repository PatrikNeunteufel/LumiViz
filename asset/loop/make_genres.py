"""Erzeugt Beispiel-Loops fuer viele Genres und die Instrumente, die dafuer
fehlten (S111, Wunsch Patrik: Loops fuer Trance, Funk, Reggaeton, Reggae und
viele mehr; fehlende Instrumente dazu).

    python asset/loop/make_genres.py

Schreibt nach `asset/loop/instruments/*.lvinst` (siebzehn Instrumente; Cowbell
und Clave kommen seit S128 aus Samples, `make_sample_instruments.py`) und
`asset/loop/genres/*.lvloop` (neunzehn Loops). Kein Zufall: zwei Laeufe ergeben
dieselben Dateien. Massgebend sind die Dateien im Repo, nicht ein neuer Lauf.
**Seit S133 (Stufe 23g):** Clavinet, Slap Bass, Clean, Muted und Nylon Guitar und
Upright Bass schreibt dieses Skript als Classic — danach
`make_string_instruments.py` laufen lassen, das sie auf die Saiten umstellt.

Alles ist nach Rechnung gesetzt, nicht nach Gehoer: Rhythmus, Tonart und
Besetzung folgen dem, was das Genre ueblicherweise ausmacht — ob es so klingt,
muss ein Mensch hoeren.
"""

from make_examples import HERE, als_text, instrument, layer

# --- Instrumente -------------------------------------------------------------

INSTRUMENTS = {
    # Trance
    "trance_lead": instrument(
        "Trance Lead", 0.5,
        layer("Main", "saw", voices=3, detune=22, attack=4, decay=250, sustain=0.75, release=320, filterCutoff=10),
        layer("Octave", "saw", transpose=12, voices=3, detune=16, attack=4, decay=250, sustain=0.75, release=320,
                filterCutoff=8, level=0.5),
        layer("Bite", "square", drive=0.3, attack=2, decay=120, sustain=0.3, release=200, filterCutoff=6, level=0.3)),
    "trance_pluck": instrument(
        "Trance Pluck", 0.75,
        layer("Pluck", "saw", voices=2, detune=10, attack=1, decay=160, sustain=0, release=260, filterCutoff=1.5,
                filterEnvelope=10),
        layer("Shine", "saw", transpose=12, voices=2, detune=14, attack=1, decay=110, sustain=0, release=220,
                filterCutoff=2, filterEnvelope=8, level=0.45),
        layer("Body", "sine", attack=1, decay=200, sustain=0, release=200, level=0.4)),
    "rolling_bass": instrument(
        "Rolling Bass", 0.7,
        layer("Roll", "saw", drive=0.3, attack=1, decay=90, sustain=0.15, release=40, filterCutoff=2, filterEnvelope=6),
        layer("Sub", "sine", attack=1, decay=110, sustain=0.3, release=40, level=0.7)),
    "hoover": instrument(
        "Hoover", 0.45,
        layer("Howl", "saw", drive=0.4, voices=3, detune=45, attack=40, decay=300, sustain=0.8, release=250,
                filterCutoff=7, vibratoRate=5.5, vibratoDepth=20, vibratoDelay=100),
        layer("High", "saw", transpose=12, voices=3, detune=30, attack=40, decay=300, sustain=0.8, release=250,
                filterCutoff=5, level=0.5),
        layer("Edge", "square", attack=40, decay=300, sustain=0.7, release=250, filterCutoff=4, level=0.3)),
    # Funk, Disco, Reggae
    "clavinet": instrument(
        "Clavinet", 0.6,
        layer("String", "string", damping=0.99, attack=1, release=50, drive=0.35),
        layer("Bark", "square", attack=1, decay=90, sustain=0, release=50, filterCutoff=3, filterEnvelope=8, drive=0.3,
                level=0.5)),
    "slap_bass": instrument(
        "Slap Bass", 0.75,
        layer("String", "string", damping=0.994, attack=1, release=60, drive=0.2),
        layer("Thump", "sine", harmonics=[0.3], attack=1, decay=160, sustain=0.2, release=60, level=0.8),
        layer("Pop", "square", transpose=12, attack=1, decay=35, sustain=0, release=30, filterCutoff=4, level=0.25)),
    "clean_guitar": instrument(
        "Clean Guitar", 0.7,
        layer("String", "string", damping=0.995, attack=2, release=90),
        layer("Shimmer", "string", transpose=12, startOffset=10, damping=0.993, attack=2, release=90, level=0.3)),
    "muted_guitar": instrument(
        "Muted Guitar", 0.8,
        layer("Mute", "string", damping=0.965, attack=1, release=30),
        layer("Thud", "triangle", attack=1, decay=50, sustain=0, release=30, level=0.4)),
    "round_bass": instrument(
        "Round Bass", 0.85,
        layer("Round", "sine", harmonics=[0.25, 0.08], attack=4, decay=400, sustain=0.5, release=90),
        layer("Finger", "triangle", attack=2, decay=70, sustain=0, release=40, filterCutoff=3, level=0.3)),
    # Hip-Hop, Trap, Drum and Bass
    "bass_808": instrument(
        "808 Bass", 0.8,
        layer("Boom", "sine", drive=0.45, attack=2, decay=900, sustain=0.3, release=180),
        layer("Click", "triangle", transpose=12, attack=1, decay=30, sustain=0, release=20, level=0.3)),
    "reese_bass": instrument(
        "Reese Bass", 0.6,
        layer("Reese", "saw", voices=3, detune=40, attack=10, decay=300, sustain=0.9, release=120, filterCutoff=2.5),
        layer("Sub", "sine", attack=10, decay=300, sustain=0.9, release=120, level=0.6)),
    # Jazz, Bossa, Blues, Lo-Fi
    "upright_bass": instrument(
        "Upright Bass", 0.85,
        layer("String", "string", damping=0.995, attack=3, release=80),
        layer("Wood", "sine", harmonics=[0.2], attack=5, decay=350, sustain=0.3, release=80, level=0.7)),
    "nylon_guitar": instrument(
        "Nylon Guitar", 0.75,
        layer("String", "string", damping=0.994, attack=3, release=110),
        layer("Warmth", "triangle", attack=3, decay=300, sustain=0.1, release=110, filterCutoff=3, level=0.4)),
    "sax": instrument(
        "Sax", 0.65,
        layer("Reed", "square", drive=0.25, attack=35, decay=200, sustain=0.85, release=110, filterCutoff=3,
                filterEnvelope=3, vibratoRate=5.5, vibratoDepth=14, vibratoDelay=250),
        layer("Breath", "saw", attack=50, decay=200, sustain=0.7, release=110, filterCutoff=5, level=0.35,
                vibratoRate=5.5, vibratoDepth=14, vibratoDelay=250)),
    "synth_vibraphone": instrument(
        "Synth Vibraphone", 0.8,
        layer("Bar", "sine", harmonics=[0, 0, 0.18], attack=1, decay=1400, sustain=0.05, release=600,
                vibratoRate=4.5, vibratoDepth=5, vibratoDelay=0),
        layer("Strike", "sine", transpose=24, attack=1, decay=60, sustain=0, release=40, level=0.2)),
    "steel_drum": instrument(
        "Steel Drum", 0.7,
        layer("Pan", "sine", harmonics=[0.5, 0, 0.3], attack=1, decay=420, sustain=0.05, release=260),
        layer("Ring", "sine", transpose=12, voices=2, detune=18, attack=1, decay=260, sustain=0, release=200, level=0.4),
        layer("Hit", "triangle", transpose=24, attack=1, decay=30, sustain=0, release=20, level=0.2)),
    # Schlagwerk als Instrument: die Tonhoehe der Note ist die Tonhoehe des Schlags
    # (Cowbell und Clave waren bis S128 hier gerechnet — Entscheid Patrik C2 a)
    "synth_conga": instrument(
        "Synth Conga", 0.85,
        layer("Skin", "sine", harmonics=[0.15], attack=1, decay=150, sustain=0, release=60),
        layer("Slap", "string", transpose=12, damping=0.94, attack=1, release=30, level=0.35)),
}

# --- Bausteine ---------------------------------------------------------------

_STRENGTH = {"x": 1.0, "o": 0.7, "-": 0.4}


class Build:
    """Ein Loop im Bau: `schritte` je Takt (4 Schlaege mal 4, oder 3 mal 4, oder 4 mal 3)."""

    def __init__(self, title, genre, bpm, loudness, beats=4, per_beat=4, swing=0.0):
        self.header = (title, genre, bpm, loudness, beats, per_beat, swing)
        self.steps = beats * per_beat
        self.patterns = []
        self.channels = []

    def drums(self, name, lane_list):
        """spuren: (Name, Klang, Lautstaerke, Panorama, Takte) — Takte ist eine Zeichenkette fuer jeden der vier
        Takte oder eine Liste von vier; x laut, o mittel, - leise, sonst nichts."""
        tracks, rows = [], []
        for title, sound, loudness, pan, bars in lane_list:
            if isinstance(bars, str):
                bars = [bars] * 4
            assert len(bars) == 4 and all(len(t) == self.steps for t in bars), (name, title)
            tracks.append({"name": title, "sound": sound, "volume": loudness, "pan": pan, "mute": False})
            rows.append([_STRENGTH.get(z, 0) for t in bars for z in t])
        self.patterns.append({"name": name, "kind": "drumkit", "bars": 4, "tracks": tracks, "rows": rows})
        return name

    def notes(self, name, inst, notes, loudness=0.8, pan=0.0):
        for step, length, rise, strength in notes:
            assert 0 <= step and length >= 1 and step + length <= self.steps * 4, (name, step, length)
            assert 24 <= rise <= 96 and 0 < strength <= 1, (name, rise, strength)
        self.patterns.append({"name": name, "kind": "instrument", "bars": 4, "instrument": inst, "volume": loudness,
                              "pan": pan, "mute": False, "notes": [list(n) for n in sorted(set(notes))]})
        return name

    def bars(self, sequence, tu):
        """tu(takt, eintrag) -> Noten mit Schritten im Takt; `folge` hat vier Eintraege."""
        assert len(sequence) == 4
        return [(t * self.steps + s, l, h, v) for t, e in enumerate(sequence) for s, l, h, v in tu(t, e)]

    def channel(self, name, *clips):
        """clips: (Muster, Start-Takt, Wiederholungen)"""
        self.channels.append((name, clips))

    def done(self):
        title, genre, bpm, loudness, beats, per_beat, swing = self.header
        return {
            "format": "lumiviz-loop", "version": 2, "bpm": bpm, "beatsPerBar": beats, "stepsPerBeat": per_beat,
            "swing": swing, "volume": loudness, "tags": {"title": title, "artist": "LumiViz", "genre": genre},
            "patterns": self.patterns,
            "channels": [{"name": name, "enabled": True,
                          "clips": [{"pattern": m, "start": start, "repeat": times} for m, start, times in clips]}
                         for name, clips in self.channels],
        }


def strike(steps, length, pitches, strength=0.8):
    """Dieselben Tonhoehen an mehreren Schritten."""
    if isinstance(pitches, int):
        pitches = (pitches,)
    return [(s, length, h, strength) for s in steps for h in pitches]


def run_name(steps, length, pitches, strength=0.8, emphasized=()):
    """Je Schritt eine Tonhoehe aus der Folge (wiederholt sich)."""
    return [(s, length, pitches[i % len(pitches)], 1.0 if s in emphasized else strength) for i, s in enumerate(steps)]


# --- Trance ------------------------------------------------------------------

def trance_uplifting():
    b = Build("Sunrise", "Trance", 138, 0.24)
    akk = [(57, 60, 64), (53, 57, 60), (48, 52, 55), (55, 59, 62)]  # Am F C G
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Clap", "kit:clap", 0.6, 0.0, "....x.......x..."),
                            ("Open Hat", "kit:hat_open", 0.4, 0.2, "..x...x...x...x."),
                            ("Hi-Hat", "kit:hat_closed", 0.35, -0.2, "-o--.o---o--.o--")])
    roll = b.drums("Roll", [("Snare", "kit:snare", 0.7, 0.0, ["-.......-.......", "-...-...-...-...", "-.-.-.o.o.o.o.o.", "ooooooooxxxxxxxx"]),
                            ("Open Hat", "kit:hat_open", 0.4, 0.2, ["................"] * 3 + ["............x..."])])
    bass = b.notes("Bass", "rolling_bass", b.bars(akk, lambda t, a: strike((2, 6, 10, 14), 2, a[0] - 24, 0.9)), 0.9)
    pluck = b.notes("Pluck", "trance_pluck", b.bars(akk, lambda t, a: run_name(range(16), 1, (a[0] + 12, a[1] + 12, a[2] + 12, a[0] + 24, a[2] + 12, a[1] + 12, a[0] + 24, a[1] + 24), 0.7, (0, 8))), 0.7, 0.3)
    gate = b.notes("Gate", "super_saw", b.bars(akk, lambda t, a: strike((0, 3, 6, 8, 11, 14), 2, a, 0.7)), 0.6, -0.2)
    pad = b.notes("Pad", "warm_pad", b.bars(akk, lambda t, a: [(0, 16, a[0], 0.7), (0, 16, a[2], 0.6)]), 0.6)
    lead = b.notes("Lead", "trance_lead", [(0, 6, 76, 0.9), (6, 2, 74, 0.7), (8, 8, 72, 0.9), (16, 6, 72, 0.9), (22, 2, 74, 0.7), (24, 8, 77, 0.9),
                                           (32, 4, 79, 0.9), (36, 4, 76, 0.8), (40, 8, 72, 0.9), (48, 6, 74, 0.9), (54, 2, 76, 0.7), (56, 8, 79, 0.9)], 0.7, 0.1)
    b.channel("Drums", (beat, 0, 4), (roll, 20, 1), (beat, 24, 2))
    b.channel("Bass", (bass, 0, 4), (bass, 24, 2))
    b.channel("Pluck", (pluck, 4, 7))
    b.channel("Chords", (gate, 8, 2), (gate, 24, 2))
    b.channel("Pad", (pad, 16, 4))
    b.channel("Lead", (lead, 16, 4))
    return b.done()


def trance_acid():
    b = Build("Acid line", "Acid Trance", 140, 0.24)
    reason = [45, 45, 43, 41]  # A A G F
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Clap", "kit:clap", 0.6, 0.0, "....x.......x..."),
                            ("Open Hat", "kit:hat_open", 0.4, 0.2, "..x...x...x...x."),
                            ("Hi-Hat", "kit:hat_closed", 0.4, -0.2, ["x-o-x-o-x-o-x-o-"] * 3 + ["x-o-x-o-x-o-xoxo"])])
    roll = b.notes("Roll", "rolling_bass", b.bars(reason, lambda t, g: strike((1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15), 1, g - 12, 0.8)), 0.9)
    line_shape = (0, 0, 12, 0, 3, 0, 12, 7, 0, 0, 10, 0, 12, 0, 7, 3)
    acid = b.notes("Acid", "acid_bass", b.bars(reason, lambda t, g: [(s, 1, g + line_shape[s], 1.0 if s in (2, 6, 12) else 0.7) for s in range(16)]), 0.8, 0.15)
    hoover = b.notes("Hoover", "hoover", b.bars(reason, lambda t, g: [(0, 6, g + 12, 0.8), (0, 6, g + 19, 0.7)] if t % 2 else [(10, 4, g + 24, 0.7)]), 0.6, -0.2)
    siren = b.notes("Riser", "siren", [(32, 30, 69, 0.7)], 0.4, 0.3)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (roll, 0, 4))
    b.channel("Acid", (acid, 4, 3))
    b.channel("Hoover", (hoover, 8, 2))
    b.channel("FX", (siren, 12, 1))
    return b.done()


def trance_psy():
    b = Build("Full on", "Psytrance", 145, 0.24)
    reason = [40, 40, 40, 41]  # E E E F — phrygisch
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Snare", "kit:snare", 0.4, 0.0, "....o.......o..."),
                            ("Open Hat", "kit:hat_open", 0.4, 0.2, "..x...x...x...x."), ("Hi-Hat", "kit:hat_closed", 0.4, -0.2, "-o-o-o-o-o-o-o-o")])
    bass = b.notes("Bass", "rolling_bass", b.bars(reason, lambda t, g: strike((1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15), 1, g - 12, 0.9)), 1.0)
    ladder = (0, 1, 3, 5, 7, 8, 10, 12)
    sequence = (0, 2, 1, 3, 2, 4, 3, 5, 7, 5, 4, 2, 3, 1, 2, 0)
    lead = b.notes("Lead", "acid_bass", b.bars(reason, lambda t, g: [(s, 1, 52 + ladder[sequence[(s + 3 * t) % 16]], 0.9 if s % 4 == 0 else 0.65) for s in range(16)]), 0.7, 0.2)
    radio = b.notes("Radio", "broken_radio", b.bars(reason, lambda t, g: strike((2, 10), 1, g + 12, 0.8) + strike((7, 15), 1, g + 19, 0.6)), 0.5, -0.35)
    course = b.notes("Choir", "alien_choir", [(0, 30, 64, 0.7), (0, 30, 71, 0.5), (32, 30, 65, 0.7), (32, 30, 72, 0.5)], 0.6)
    cascade = b.notes("Cascade", "cascade", [(8, 8, 76, 0.8), (40, 8, 77, 0.8)], 0.6, 0.35)
    siren = b.notes("Riser", "siren", [(32, 30, 76, 0.7)], 0.35, 0.3)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Lead", (lead, 4, 3))
    b.channel("Radio", (radio, 8, 2))
    b.channel("Choir", (course, 8, 2))
    b.channel("Cascade", (cascade, 4, 3))
    b.channel("FX", (siren, 12, 1))
    return b.done()


# --- Funk, Disco -------------------------------------------------------------

def funk():
    b = Build("Pocket", "Funk", 104, 0.26, swing=0.15)
    reason = [40, 40, 45, 45]  # Em7 Em7 A7 A7
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x.....x...x....."), ("Snare", "kit:snare", 0.9, 0.0, "....x..-.-..x..-"),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x-o-x-o-x-o-x-o-"),
                            ("Open Hat", "kit:hat_open", 0.4, 0.25, ["................"] * 3 + ["..............x."])])
    bass = b.notes("Bass", "slap_bass", b.bars(reason, lambda t, g: [(0, 2, g, 1.0), (3, 1, g, 0.7), (6, 1, g + 12, 0.9), (8, 2, g, 0.9), (11, 1, g + 3, 0.7),
                                                                     (12, 1, g + 5, 0.8), (14, 1, g + 7, 0.8), (15, 1, g + 10, 0.7)]), 0.9)
    clav = b.notes("Clav", "clavinet", b.bars(reason, lambda t, g: strike((2, 3, 7, 10, 11, 15), 1, (g + 27, g + 31) if g == 40 else (g + 28, g + 34), 0.8)), 0.7, -0.3)
    guitar = b.notes("Scratch", "muted_guitar", b.bars(reason, lambda t, g: run_name((0, 1, 4, 5, 6, 9, 12, 13, 14), 1, (g + 36, g + 36, g + 39, g + 36, g + 34), 0.7, (4, 12))), 0.7, 0.35)
    horns = b.notes("Horns", "brass", [(40, 2, 64, 0.9), (40, 2, 67, 0.8), (40, 2, 71, 0.8), (43, 2, 64, 0.8), (43, 2, 67, 0.7), (43, 2, 71, 0.7), (46, 2, 66, 0.9), (46, 2, 69, 0.8), (46, 2, 74, 0.8),
                                       (56, 1, 69, 0.9), (56, 1, 73, 0.8), (58, 1, 69, 0.8), (58, 1, 73, 0.7), (60, 4, 71, 1.0), (60, 4, 76, 0.9)], 0.7, 0.1)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (guitar, 0, 4))
    b.channel("Clav", (clav, 4, 3))
    b.channel("Horns", (horns, 8, 2))
    return b.done()


def disco():
    b = Build("Mirror ball", "Disco", 120, 0.24)
    akk = [(57, 60, 64), (50, 53, 57), (55, 59, 62), (48, 52, 55)]  # Am Dm G C
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Clap", "kit:clap", 0.7, 0.0, "....x.......x..."),
                            ("Open Hat", "kit:hat_open", 0.45, 0.2, "..x...x...x...x."), ("Hi-Hat", "kit:hat_closed", 0.4, -0.2, "x-.-x-.-x-.-x-.-"),
                            ("Tom", "kit:tom", 0.5, -0.3, ["................"] * 3 + ["..........x.xx.."])])
    bass = b.notes("Bass", "bass", b.bars(akk, lambda t, a: run_name(range(0, 16, 2), 2, (a[0] - 24, a[0] - 12), 0.85)), 0.9)
    strings = b.notes("Strings", "strings", b.bars(akk, lambda t, a: [(0, 16, a[2] + 12, 0.7), (0, 16, a[1] + 12, 0.6)]), 0.6, -0.25)
    guitar = b.notes("Guitar", "clean_guitar", b.bars(akk, lambda t, a: strike((2, 3, 6, 10, 11, 14), 1, (a[1] + 12, a[2] + 12), 0.7)), 0.6, 0.35)
    keys = b.notes("Keys", "tine_piano", b.bars(akk, lambda t, a: strike((0, 6, 12), 3, a, 0.7)), 0.6, 0.1)
    melody = b.notes("Melody", "brass", [(0, 3, 76, 0.9), (4, 2, 72, 0.8), (6, 6, 69, 0.9), (16, 3, 77, 0.9), (20, 2, 74, 0.8), (22, 6, 69, 0.9),
                                          (32, 3, 79, 0.9), (36, 2, 74, 0.8), (38, 6, 71, 0.9), (48, 4, 76, 0.9), (52, 4, 79, 0.9), (56, 8, 84, 0.9)], 0.6)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (guitar, 4, 3))
    b.channel("Keys", (keys, 0, 4))
    b.channel("Strings", (strings, 8, 2))
    b.channel("Melody", (melody, 8, 2))
    return b.done()


# --- Reggae, Ska, Reggaeton --------------------------------------------------

def reggae():
    b = Build("One drop", "Reggae", 76, 0.3, swing=0.3)
    akk = [(57, 60, 64), (57, 60, 64), (50, 53, 57), (50, 53, 57)]  # Am Am Dm Dm
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "........x......."), ("Rim", "kit:snare", 0.5, 0.1, "........x......."),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x.o.x.o.x.o.x.o."),
                            ("Tom", "kit:tom", 0.5, -0.3, ["................"] * 3 + ["............o.x."])])
    bass = b.notes("Bass", "round_bass", b.bars(akk, lambda t, a: [(0, 3, a[0] - 12, 1.0), (4, 2, a[0] - 12, 0.8), (6, 2, a[1] - 12, 0.8), (8, 3, a[2] - 12, 0.9),
                                                                    (12, 2, a[1] - 12, 0.8), (14, 2, a[0] - 12, 0.8)]), 1.0)
    skank = b.notes("Skank", "clean_guitar", b.bars(akk, lambda t, a: strike((4, 12), 2, (a[0] + 12, a[1] + 12, a[2] + 12), 0.8)), 0.7, 0.35)
    bubble = b.notes("Bubble", "organ", b.bars(akk, lambda t, a: strike((2, 6, 10, 14), 1, (a[1], a[2]), 0.6)), 0.5, -0.3)
    horns = b.notes("Horns", "brass", [(0, 6, 69, 0.8), (6, 2, 72, 0.7), (8, 8, 76, 0.8), (16, 4, 74, 0.8), (20, 4, 72, 0.7), (24, 8, 69, 0.8),
                                       (32, 6, 74, 0.8), (38, 2, 77, 0.7), (40, 8, 81, 0.8), (48, 4, 77, 0.8), (52, 4, 76, 0.7), (56, 8, 74, 0.8)], 0.5, 0.1)
    siren = b.notes("Dub siren", "siren", [(48, 14, 81, 0.6)], 0.35, -0.4)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (skank, 0, 4))
    b.channel("Organ", (bubble, 4, 3))
    b.channel("Horns", (horns, 8, 2))
    b.channel("FX", (siren, 12, 1))
    return b.done()


def ska():
    b = Build("Rude step", "Ska", 152, 0.26)
    akk = [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62)]  # C Am F G
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x.......x......."), ("Snare", "kit:snare", 0.9, 0.0, ["....x.......x..."] * 3 + ["....x.......x.xx"]),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x.x.x.x.x.x.x.x.")])
    bass = b.notes("Walking", "upright_bass", b.bars(akk, lambda t, a: [(0, 4, a[0] - 24, 0.9), (4, 4, a[1] - 24, 0.8), (8, 4, a[2] - 24, 0.8), (12, 4, a[1] - 24 + 1, 0.8)]), 1.0)
    skank = b.notes("Skank", "clean_guitar", b.bars(akk, lambda t, a: strike((2, 6, 10, 14), 1, (a[0] + 12, a[1] + 12, a[2] + 12), 0.8)), 0.7, 0.35)
    piano = b.notes("Piano", "piano", b.bars(akk, lambda t, a: strike((2, 6, 10, 14), 1, a, 0.6)), 0.5, -0.3)
    horns = b.notes("Horns", "brass", [(0, 2, 72, 0.9), (2, 2, 76, 0.8), (4, 4, 79, 0.9), (10, 2, 76, 0.8), (12, 4, 72, 0.9), (16, 2, 69, 0.9), (18, 2, 72, 0.8), (20, 4, 76, 0.9), (28, 4, 72, 0.8),
                                       (32, 2, 77, 0.9), (34, 2, 76, 0.8), (36, 4, 72, 0.9), (42, 2, 69, 0.8), (44, 4, 72, 0.9), (48, 2, 74, 0.9), (50, 2, 79, 0.8), (52, 4, 83, 0.9), (58, 6, 79, 0.9)], 0.6, 0.1)
    sax = b.notes("Sax", "sax", [(0, 8, 64, 0.7), (8, 8, 67, 0.7), (16, 8, 64, 0.7), (24, 8, 60, 0.7), (32, 8, 65, 0.7), (40, 8, 69, 0.7), (48, 8, 67, 0.7), (56, 8, 71, 0.7)], 0.5, -0.1)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (skank, 0, 4))
    b.channel("Piano", (piano, 4, 3))
    b.channel("Horns", (horns, 8, 2))
    b.channel("Sax", (sax, 8, 2))
    return b.done()


def reggaeton():
    b = Build("Dembow", "Reggaeton", 94, 0.28)
    akk = [(57, 60, 64), (53, 57, 60), (48, 52, 55), (55, 59, 62)]  # Am F C G
    beat = b.drums("Dembow", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Snare", "kit:snare", 0.8, 0.0, "...x..x....x..x."),
                              ("Hi-Hat", "kit:hat_closed", 0.4, 0.25, "x.x.x.x.x.x.x.x."),
                              ("Clap", "kit:clap", 0.5, -0.1, ["................"] * 3 + ["..............x."])])
    bass = b.notes("Bass", "bass_808", b.bars(akk, lambda t, a: [(0, 3, a[0] - 24, 1.0), (6, 2, a[0] - 24, 0.8), (8, 4, a[0] - 24, 0.9), (14, 2, a[2] - 24, 0.8)]), 0.9)
    guitar = b.notes("Guitar", "nylon_guitar", b.bars(akk, lambda t, a: run_name((0, 3, 6, 8, 11, 14), 2, (a[0], a[2], a[1] + 12, a[0] + 12, a[2], a[1] + 12), 0.75)), 0.7, 0.3)
    pan = b.notes("Steel", "steel_drum", [(0, 3, 76, 0.9), (3, 3, 72, 0.8), (6, 2, 69, 0.8), (8, 6, 72, 0.9), (16, 3, 77, 0.9), (19, 3, 72, 0.8), (22, 2, 69, 0.8), (24, 6, 72, 0.9),
                                          (32, 3, 79, 0.9), (35, 3, 76, 0.8), (38, 2, 72, 0.8), (40, 6, 76, 0.9), (48, 3, 74, 0.9), (51, 3, 71, 0.8), (54, 2, 67, 0.8), (56, 8, 74, 0.9)], 0.7, -0.2)
    pad = b.notes("Pad", "warm_pad", b.bars(akk, lambda t, a: [(0, 16, a[0], 0.6), (0, 16, a[2], 0.5)]), 0.5)
    perc = b.notes("Perc", "cowbell", b.bars(akk, lambda t, a: strike((2, 10), 1, 79, 0.6) + strike((7, 15), 1, 84, 0.5)), 0.4, 0.4)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (guitar, 4, 3))
    b.channel("Pad", (pad, 4, 3))
    b.channel("Lead", (pan, 8, 2))
    b.channel("Perc", (perc, 8, 2))
    return b.done()


# --- Hip-Hop, Trap, Drum and Bass, Techno ------------------------------------

def hiphop():
    b = Build("Boom bap", "Hip-Hop", 90, 0.3, swing=0.35)
    akk = [(62, 65, 69, 72), (55, 59, 62, 65), (60, 64, 67, 71), (57, 61, 64, 67)]  # Dm7 G7 Cmaj7 A7
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, ["x......x..x.....", "x......x..x..x.."] * 2), ("Snare", "kit:snare", 0.9, 0.0, "....x.......x..."),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.2, "x.o.x.o.x.o.x.oo")])
    bass = b.notes("Bass", "upright_bass", b.bars(akk, lambda t, a: [(0, 4, a[0] - 24, 1.0), (7, 1, a[0] - 24, 0.7), (10, 3, a[2] - 24, 0.8), (14, 2, a[1] - 24, 0.7)]), 1.0)
    keys = b.notes("Keys", "tine_piano", b.bars(akk, lambda t, a: strike((0,), 6, a, 0.7) + strike((10,), 4, a[1:], 0.6)), 0.7, -0.2)
    vibes = b.notes("Vibes", "synth_vibraphone", [(4, 4, 81, 0.8), (10, 6, 77, 0.7), (22, 2, 74, 0.7), (24, 8, 79, 0.8), (36, 4, 83, 0.8), (42, 6, 79, 0.7), (52, 4, 76, 0.8), (58, 6, 73, 0.7)], 0.7, 0.25)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Keys", (keys, 0, 4))
    b.channel("Vibes", (vibes, 8, 2))
    return b.done()


def trap():
    b = Build("Half time", "Trap", 140, 0.28)
    reason = [41, 41, 37, 39]  # F F Db Eb
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, ["x.....x...x.....", "x.....x......x.."] * 2), ("Clap", "kit:clap", 0.8, 0.0, "........x......."),
                            ("Snare", "kit:snare", 0.6, 0.0, ["........x......."] * 3 + ["........x....xxx"]),
                            ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, ["x.x.x.x.x.x.x.x.", "x.x.xxx.x.x.x-o-", "x.x.x.x.x.x.x.x.", "x.xxx.x.xoxoxoxo"]),
                            ("Open Hat", "kit:hat_open", 0.35, 0.25, ["..............x.", "................"] * 2)])
    bass = b.notes("808", "bass_808", b.bars(reason, lambda t, g: [(0, 6, g - 12, 1.0), (6, 4, g - 12, 0.9), (10, 6, g - 12 if t % 2 == 0 else g - 5, 0.9)]), 1.0)
    harmonics_pattern = b.notes("Bells", "bell", b.bars(reason, lambda t, g: run_name((0, 3, 6, 8, 11, 14), 2, (g + 36, g + 39, g + 43, g + 36, g + 44, g + 43), 0.7)), 0.5, 0.25)
    kalimba = b.notes("Keys", "synth_kalimba", b.bars(reason, lambda t, g: run_name((0, 2, 4, 6, 8, 10, 12, 14), 2, (g + 24, g + 31, g + 27, g + 31), 0.6)), 0.5, -0.3)
    ghost = b.notes("Pad", "ghost", [(0, 30, 65, 0.7), (32, 30, 61, 0.7)], 0.6)
    b.channel("Drums", (beat, 4, 3))
    b.channel("808", (bass, 4, 3))
    b.channel("Bells", (harmonics_pattern, 0, 4))
    b.channel("Keys", (kalimba, 8, 2))
    b.channel("Pad", (ghost, 0, 4))
    return b.done()


def dnb():
    b = Build("Roller", "Drum and Bass", 174, 0.24)
    akk = [(57, 60, 64), (57, 60, 64), (53, 57, 60), (52, 55, 59)]  # Am Am F Em
    beat = b.drums("Break", [("Kick", "kit:kick", 1.0, 0.0, ["x.........x.....", "x.........x..x.."] * 2), ("Snare", "kit:snare", 0.9, 0.0, ["....x.......x...", "....x..-.-..x..."] * 2),
                             ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x.x.x.x.x.x.x.x."),
                             ("Open Hat", "kit:hat_open", 0.35, 0.25, ["................"] * 3 + ["..............x."])])
    bass = b.notes("Reese", "reese_bass", b.bars(akk, lambda t, a: [(0, 6, a[0] - 24, 1.0), (6, 4, a[0] - 24, 0.8), (10, 3, a[0] - 21, 0.9), (13, 3, a[0] - 26, 0.9)]), 0.9)
    pad = b.notes("Pad", "warm_pad", b.bars(akk, lambda t, a: [(0, 16, a[1], 0.6), (0, 16, a[2], 0.6)]), 0.6, -0.2)
    keys = b.notes("Keys", "tine_piano", b.bars(akk, lambda t, a: strike((3, 10), 3, (a[0] + 12, a[1] + 12, a[2] + 12), 0.7)), 0.6, 0.3)
    harmonics_pattern = b.notes("Lead", "synth_vibraphone", [(0, 8, 76, 0.8), (8, 8, 72, 0.7), (16, 12, 69, 0.8), (32, 8, 77, 0.8), (40, 8, 72, 0.7), (48, 8, 71, 0.8), (56, 8, 76, 0.8)], 0.6, 0.15)
    b.channel("Drums", (beat, 4, 3))
    b.channel("Bass", (bass, 4, 3))
    b.channel("Pad", (pad, 0, 4))
    b.channel("Keys", (keys, 0, 4))
    b.channel("Lead", (harmonics_pattern, 8, 2))
    return b.done()


def techno():
    b = Build("Warehouse", "Techno", 130, 0.24)
    reason = [38, 38, 38, 36]  # D D D C
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Clap", "kit:clap", 0.5, 0.0, "....o.......o..."),
                            ("Open Hat", "kit:hat_open", 0.45, 0.2, "..x...x...x...x."), ("Hi-Hat", "kit:hat_closed", 0.4, -0.2, "-o-o-o-o-o-o-o-o"),
                            ("Tom", "kit:tom", 0.5, -0.35, "...o..o....o..o.")])
    bass = b.notes("Bass", "rolling_bass", b.bars(reason, lambda t, g: run_name((1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15), 1, (g - 12, g - 12, g), 0.9)), 1.0)
    tone_bar = b.notes("Stab", "chord_stab", b.bars(reason, lambda t, g: strike((2, 5, 10, 13), 1, (g + 24, g + 27, g + 31), 0.8)), 0.7, 0.25)
    radio = b.notes("Noise", "broken_radio", b.bars(reason, lambda t, g: strike((6, 14), 1, g + 36, 0.6)), 0.4, -0.35)
    hoover = b.notes("Hoover", "hoover", [(48, 14, 62, 0.8), (48, 14, 69, 0.6)], 0.5)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Stab", (tone_bar, 4, 3))
    b.channel("Noise", (radio, 8, 2))
    b.channel("Hoover", (hoover, 4, 1), (hoover, 12, 1))
    return b.done()


# --- Bossa, Blues, Walzer, Lo-Fi ---------------------------------------------

def bossa():
    b = Build("Praia", "Bossa Nova", 132, 0.3)
    akk = [(57, 60, 64, 67), (50, 54, 57, 60), (55, 59, 62, 66), (52, 56, 59, 62)]  # Am7 D7 Gmaj7 E7
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.7, 0.0, "x.....x.x.....x."), ("Hi-Hat", "kit:hat_closed", 0.4, 0.25, "o.o.o.o.o.o.o.o.")])
    clave = b.notes("Clave", "clave", b.bars(akk, lambda t, a: strike((0, 6, 12), 1, 84, 0.8) if t % 2 == 0 else strike((4, 10), 1, 84, 0.8)), 0.6, -0.3)
    bass = b.notes("Bass", "upright_bass", b.bars(akk, lambda t, a: [(0, 6, a[0] - 24, 0.9), (6, 2, a[2] - 24, 0.7), (8, 6, a[2] - 24, 0.8), (14, 2, a[0] - 24, 0.7)]), 1.0)
    guitar = b.notes("Guitar", "nylon_guitar", b.bars(akk, lambda t, a: strike((0, 4, 10) if t % 2 == 0 else (2, 6, 12), 3, a[1:], 0.7) + [(0, 4, a[0] - 12, 0.7), (8, 4, a[0] - 12, 0.6)]), 0.8, 0.3)
    flute = b.notes("Flute", "flute", [(0, 6, 76, 0.8), (6, 2, 79, 0.7), (8, 8, 72, 0.8), (16, 6, 74, 0.8), (22, 2, 72, 0.7), (24, 8, 69, 0.8),
                                        (32, 6, 71, 0.8), (38, 2, 74, 0.7), (40, 8, 78, 0.8), (48, 4, 76, 0.8), (52, 4, 74, 0.7), (56, 8, 71, 0.8)], 0.7, -0.1)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Clave", (clave, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (guitar, 0, 4))
    b.channel("Flute", (flute, 8, 2))
    return b.done()


def blues():
    # Zwoelf Takte in A, im Dreier-Raster: drei Schritte je Schlag, der Shuffle liegt auf dem ersten und dritten
    b = Build("Twelve bars", "Blues", 96, 0.3, beats=4, per_beat=3)
    form = [[45, 45, 45, 45], [50, 50, 45, 45], [52, 50, 45, 52]]  # I I I I | IV IV I I | V IV I V
    beat = b.drums("Shuffle", [("Kick", "kit:kick", 0.9, 0.0, "x.....x....."), ("Snare", "kit:snare", 0.8, 0.0, ["...x.....x.."] * 3 + ["...x.....x.x"]),
                               ("Hi-Hat", "kit:hat_closed", 0.5, 0.25, "x.ox.ox.ox.o")])
    boogie = (0, 4, 7, 9)
    for i, reason in enumerate(form):
        bass = b.notes("Bass %d" % (i + 1), "upright_bass", b.bars(reason, lambda t, g: [(3 * s, 2, g - 12 + boogie[s], 0.9) for s in range(4)] + [(3 * s + 2, 1, g - 12 + boogie[s], 0.6) for s in range(4)]), 1.0)
        guitar = b.notes("Guitar %d" % (i + 1), "clean_guitar", b.bars(reason, lambda t, g: [n for s in range(4) for n in ((3 * s, 2, g, 0.8), (3 * s, 2, g + (7 if s % 2 == 0 else 9), 0.8),
                                                                                                                (3 * s + 2, 1, g, 0.6), (3 * s + 2, 1, g + (7 if s % 2 == 0 else 9), 0.6))]), 0.7, 0.3)
        organ = b.notes("Organ %d" % (i + 1), "organ", b.bars(reason, lambda t, g: [(0, 12, g + 16, 0.6), (0, 12, g + 22, 0.5)]), 0.4, -0.3)
        b.channels.append(("Bass" if i == 0 else None, bass, i))
        b.channels.append(("Guitar" if i == 0 else None, guitar, i))
        b.channels.append(("Organ" if i == 0 else None, organ, i))
    # a-Moll-Pentatonik passt ueber alle drei Stufen
    sax = b.notes("Sax", "sax", [(0, 5, 69, 0.9), (5, 1, 72, 0.7), (6, 6, 74, 0.9), (12, 3, 76, 0.9), (15, 2, 74, 0.8), (17, 1, 72, 0.7), (18, 6, 69, 0.9),
                                 (24, 2, 72, 0.8), (26, 1, 74, 0.7), (27, 3, 76, 0.9), (30, 6, 79, 0.9), (36, 3, 76, 0.9), (39, 3, 74, 0.8), (42, 6, 69, 0.9)], 0.7, -0.1)
    # die Kanaele aus den drei Abschnitten zusammensetzen
    series = {}
    for name, pattern, section in b.channels:
        art = pattern.split(" ")[0]
        series.setdefault(art, []).append((pattern, 4 * section, 1))
    b.channels = []
    b.channel("Drums", (beat, 0, 3))
    for art in ("Bass", "Guitar", "Organ"):
        b.channel(art, *series[art])
    b.channel("Sax", (sax, 4, 2))
    return b.done()


def waltz():
    # Drei Schlaege je Takt
    b = Build("Three steps", "Jazz Waltz", 138, 0.3, beats=3, per_beat=4)
    akk = [(60, 64, 67), (57, 60, 64), (50, 53, 57), (55, 59, 62)]  # C Am Dm G
    beat = b.drums("Brushes", [("Kick", "kit:kick", 0.7, 0.0, "x..........."), ("Hi-Hat", "kit:hat_closed", 0.45, 0.25, "....o...o.-."),
                               ("Snare", "kit:snare", 0.3, 0.0, ["............"] * 3 + ["........-.o."])])
    bass = b.notes("Bass", "upright_bass", b.bars(akk, lambda t, a: [(0, 4, a[0] - 24, 0.9), (8, 4, a[2] - 24, 0.6)] if t % 2 else [(0, 8, a[0] - 24, 0.9)]), 1.0)
    guitar = b.notes("Guitar", "nylon_guitar", b.bars(akk, lambda t, a: strike((4, 8), 3, a, 0.7)), 0.7, 0.3)
    vibes = b.notes("Vibes", "synth_vibraphone", [(0, 8, 76, 0.8), (8, 4, 79, 0.7), (12, 12, 81, 0.8), (24, 4, 77, 0.8), (28, 4, 76, 0.7), (32, 4, 74, 0.7), (36, 12, 71, 0.8)], 0.7, -0.2)
    flute = b.notes("Flute", "flute", [(0, 12, 84, 0.7), (12, 8, 81, 0.7), (20, 4, 79, 0.6), (24, 12, 77, 0.7), (36, 8, 79, 0.7), (44, 4, 83, 0.6)], 0.6, 0.1)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Guitar", (guitar, 0, 4))
    b.channel("Vibes", (vibes, 4, 3))
    b.channel("Flute", (flute, 8, 2))
    return b.done()


def lofi():
    b = Build("Rainy window", "Lo-Fi", 78, 0.32, swing=0.3)
    akk = [(53, 57, 60, 64), (52, 55, 59, 62), (50, 53, 57, 60), (48, 52, 55, 59)]  # Fmaj7 Em7 Dm7 Cmaj7
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.9, 0.0, ["x.....x...x.....", "x.....x..x......"] * 2), ("Snare", "kit:snare", 0.6, 0.0, "....x.......x..."),
                            ("Hi-Hat", "kit:hat_closed", 0.4, 0.2, "o.-.o.-.o.-.o.--")])
    bass = b.notes("Bass", "round_bass", b.bars(akk, lambda t, a: [(0, 6, a[0] - 24, 0.9), (6, 2, a[0] - 24, 0.6), (10, 4, a[2] - 24, 0.7)]), 1.0)
    keys = b.notes("Keys", "tine_piano", b.bars(akk, lambda t, a: strike((0,), 7, a, 0.7) + strike((10,), 5, a[1:], 0.55)), 0.7, -0.2)
    vibes = b.notes("Vibes", "synth_vibraphone", [(2, 4, 76, 0.7), (8, 6, 72, 0.7), (20, 2, 74, 0.6), (22, 8, 71, 0.7), (34, 4, 72, 0.7), (40, 6, 69, 0.7), (52, 2, 71, 0.6), (54, 8, 67, 0.7)], 0.7, 0.25)
    kalimba = b.notes("Kalimba", "synth_kalimba", b.bars(akk, lambda t, a: [(14, 2, a[3] + 12, 0.6)] if t % 2 == 0 else [(12, 2, a[2] + 12, 0.6), (14, 2, a[3] + 12, 0.5)]), 0.5, 0.4)
    b.channel("Drums", (beat, 4, 3))
    b.channel("Bass", (bass, 4, 3))
    b.channel("Keys", (keys, 0, 4))
    b.channel("Vibes", (vibes, 8, 2))
    b.channel("Kalimba", (kalimba, 0, 4))
    return b.done()


# --- Synth-Pop, Afrobeat, Metal ----------------------------------------------

def synthpop():
    b = Build("Neon heart", "Synth-Pop", 118, 0.24)
    akk = [(60, 64, 67), (55, 59, 62), (57, 60, 64), (53, 57, 60)]  # C G Am F
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x..."), ("Snare", "kit:snare", 0.9, 0.0, "....x.......x..."),
                            ("Hi-Hat", "kit:hat_closed", 0.45, 0.2, "x.x.x.x.x.x.x.x."),
                            ("Tom", "kit:tom", 0.6, -0.3, ["................"] * 3 + ["..........xxx.x."])])
    bass = b.notes("Bass", "bass", b.bars(akk, lambda t, a: strike(range(0, 16, 2), 2, a[0] - 24, 0.85)), 0.9)
    chords = b.notes("Chords", "super_saw", b.bars(akk, lambda t, a: strike((0,), 14, a, 0.7)), 0.6, -0.15)
    arp = b.notes("Arp", "pluck", b.bars(akk, lambda t, a: run_name(range(16), 1, (a[0] + 12, a[1] + 12, a[2] + 12, a[1] + 12), 0.6, (0, 4, 8, 12))), 0.5, 0.35)
    lead = b.notes("Lead", "lead", [(0, 4, 79, 0.9), (4, 2, 76, 0.8), (6, 2, 79, 0.8), (8, 8, 84, 0.9), (16, 4, 83, 0.9), (20, 2, 79, 0.8), (22, 2, 74, 0.8), (24, 8, 79, 0.9),
                                    (32, 4, 76, 0.9), (36, 2, 72, 0.8), (38, 2, 76, 0.8), (40, 8, 81, 0.9), (48, 4, 77, 0.9), (52, 4, 76, 0.8), (56, 8, 72, 0.9)], 0.5, 0.1)
    hook = b.notes("Hook", "brass", b.bars(akk, lambda t, a: strike((0, 3, 6), 2, (a[0] + 12, a[2] + 12), 0.8)), 0.5, -0.3)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 0, 4))
    b.channel("Chords", (chords, 4, 3))
    b.channel("Arp", (arp, 0, 4))
    b.channel("Lead", (lead, 8, 2))
    b.channel("Hook", (hook, 12, 1))
    return b.done()


def afrobeat():
    b = Build("Lagos night", "Afrobeat", 108, 0.28)
    reason = [45, 45, 43, 45]  # Am Am G Am
    beat = b.drums("Beat", [("Kick", "kit:kick", 1.0, 0.0, "x..x..x...x..x.."), ("Snare", "kit:snare", 0.6, 0.0, "....x..o....x..o"),
                            ("Hi-Hat", "kit:hat_closed", 0.45, 0.25, "x-x-x-x-x-x-x-x-"),
                            ("Open Hat", "kit:hat_open", 0.35, 0.25, "......x.......x.")])
    harmonics_pattern = b.notes("Bell", "cowbell", b.bars(reason, lambda t, g: run_name((0, 2, 4, 5, 7, 9, 11, 12, 14), 1, (81, 81, 84), 0.7, (0, 5, 12))), 0.5, 0.35)
    conga = b.notes("Congas", "synth_conga", b.bars(reason, lambda t, g: run_name((2, 3, 6, 8, 10, 11, 14, 15), 1, (60, 60, 65, 57, 60, 60, 65, 65), 0.75, (6, 14))), 0.7, -0.35)
    bass = b.notes("Bass", "round_bass", b.bars(reason, lambda t, g: [(0, 2, g - 12, 1.0), (3, 2, g - 12, 0.8), (6, 2, g - 5, 0.8), (8, 2, g - 2, 0.9), (11, 2, g - 5, 0.8), (14, 2, g - 9, 0.8)]), 1.0)
    guitar = b.notes("Guitar", "clean_guitar", b.bars(reason, lambda t, g: run_name((0, 2, 3, 5, 6, 8, 10, 11, 13, 14), 1, (g + 24, g + 27, g + 24, g + 31, g + 29, g + 27), 0.7)), 0.6, 0.2)
    organ = b.notes("Organ", "organ", b.bars(reason, lambda t, g: strike((2, 10), 2, (g + 12, g + 15 if g == 45 else g + 16, g + 19), 0.6)), 0.4, -0.2)
    horns = b.notes("Horns", "brass", [(0, 3, 69, 0.9), (0, 3, 72, 0.8), (3, 3, 69, 0.8), (3, 3, 72, 0.7), (6, 6, 71, 0.9), (6, 6, 76, 0.8), (16, 3, 69, 0.9), (16, 3, 72, 0.8), (19, 3, 67, 0.8), (22, 6, 69, 0.9), (22, 6, 64, 0.8),
                                       (32, 3, 67, 0.9), (32, 3, 71, 0.8), (35, 3, 67, 0.8), (35, 3, 71, 0.7), (38, 6, 74, 0.9), (48, 4, 72, 0.9), (52, 4, 71, 0.8), (56, 8, 69, 0.9), (56, 8, 64, 0.8)], 0.6)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bell", (harmonics_pattern, 0, 4))
    b.channel("Congas", (conga, 0, 4))
    b.channel("Bass", (bass, 4, 3))
    b.channel("Guitar", (guitar, 4, 3))
    b.channel("Organ", (organ, 8, 2))
    b.channel("Horns", (horns, 8, 2))
    return b.done()


def metal():
    b = Build("Iron road", "Metal", 160, 0.22)
    reason = [40, 40, 36, 38]  # E E C D
    beat = b.drums("Beat", [("Kick", "kit:kick", 0.9, 0.0, ["xoxoxoxoxoxoxoxo"] * 3 + ["xoxoxoxox.x.xxxx"]), ("Snare", "kit:snare", 1.0, 0.0, ["....x.......x..."] * 3 + ["....x.......xxxx"]),
                            ("Open Hat", "kit:hat_open", 0.45, 0.25, "x...x...x...x..."), ("Tom", "kit:tom", 0.6, -0.3, ["................"] * 3 + ["..........x.x..."])])
    riff = b.notes("Riff", "overdrive_guitar", b.bars(reason, lambda t, g: [(s, 1, g + 12 + (3 if s in (6, 14) else 5 if s == 11 else 0), 1.0 if s in (0, 6, 11, 14) else 0.7) for s in range(16)]), 0.8, -0.3)
    bass = b.notes("Bass", "growl_bass", b.bars(reason, lambda t, g: strike(range(0, 16, 2), 2, g, 0.9)), 0.8)
    harm = (0, 2, 3, 5, 7, 8, 11, 12)  # harmonisch Moll
    solo = b.notes("Solo", "lead", b.bars(reason, lambda t, g: [(s, 1, 76 + harm[(s * (3 if t % 2 else 1) + 2 * t) % 8], 0.85) for s in range(12)] + [(12, 4, 76 + harm[(7 - t) % 8], 0.9)]), 0.5, 0.25)
    course = b.notes("Choir", "strings", b.bars(reason, lambda t, g: [(0, 16, g + 24, 0.6), (0, 16, g + 31, 0.5)]), 0.5)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Guitar", (riff, 0, 4))
    b.channel("Bass", (bass, 4, 3))
    b.channel("Strings", (course, 8, 2))
    b.channel("Lead", (solo, 8, 2))
    return b.done()


LOOPS = {
    "trance_uplifting": trance_uplifting, "trance_acid": trance_acid, "trance_psy": trance_psy,
    "funk": funk, "disco": disco, "reggae": reggae, "ska": ska, "reggaeton": reggaeton,
    "hiphop": hiphop, "trap": trap, "dnb": dnb, "techno": techno,
    "bossa": bossa, "blues": blues, "waltz": waltz, "lofi": lofi,
    "synthpop": synthpop, "afrobeat": afrobeat, "metal": metal,
}


def main():
    # erst die Loops: die Genres eines Instruments werden aus ihnen gezaehlt
    folder = HERE / "genres"
    folder.mkdir(exist_ok=True)
    for name, build in LOOPS.items():
        (folder / (name + ".lvloop")).write_text(als_text(build()), encoding="utf-8", newline="\n")
    from instrument_catalog import complete, genres_from_loops
    genres = genres_from_loops()
    for name, data in INSTRUMENTS.items():
        (HERE / "instruments" / (name + ".lvinst")).write_text(als_text(complete(name, data, genres)),
                                                               encoding="utf-8", newline="\n")
    print(len(INSTRUMENTS), "instruments,", len(LOOPS), "Loops")


if __name__ == "__main__":
    main()
