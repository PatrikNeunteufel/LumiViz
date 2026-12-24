"""Creates the bundled instruments from shapes (S123; sound from a shape,
`projects/apps/LumiViz/docs/audio/Shape_Konzept.md`).

    python asset/loop/make_shapes.py

Writes to `asset/loop/instruments/shape_*.lvinst`, **version 9** (the
shape layer). Every shape layer names a bundled shape from
`asset/contours` by its file name; `shapeContour` 0 means "All, one path",
otherwise the id of a contour. No randomness: two runs give the same
files. The files in the repo are authoritative, not a new run.

Like all bundled instruments set by calculation, not by
ear: the number of Harmonics sets the brightness (few: soft like a
sine, many: the corners of the shape audible), Harmonics envelope acts like the
envelope of a filter — positive opens the onset, negative closes it.
"""

from pathlib import Path

from make_examples import als_text, layer

HERE = Path(__file__).resolve().parent

ENVELOPE = {"type": "envelope"}


def filt(art, cutoff, envelope=0.0, resonance=0.0):
    return {"type": "filter", "filterType": art, "cutoff": cutoff, "envelope": envelope, "resonance": resonance}


def drive(amount):
    return {"type": "drive", "amount": amount}


def placement(name, waveform, series=None, pan=0.0, **value_list):
    """A layer in version 7 and later: the chain `path` instead of the flat fields for filter and drive."""
    s = layer(name, waveform, **value_list)
    for field in ("drive", "filterCutoff", "filterEnvelope"):
        del s[field]
    s.update({"pan": pan, "pitchStart": 0, "pitchTime": 100, "path": list(series or [ENVELOPE])})
    return s


def form(name, file, contour=0, harmonics=24.0, envelope_curve=0.0, angle_value=0.0, start=0.0, xy=False, backward=False,
         series=None, pitch=None, **value_list):
    """A shape layer (version 9)."""
    s = placement(name, "shape", series, **value_list)
    if pitch:
        s["pitchStart"], s["pitchTime"] = pitch
    s.update({
        "shape": file, "shapeContour": contour, "shapeHarmonics": harmonics, "shapeHarmonicsEnvelope": envelope_curve,
        "shapeAngle": angle_value, "shapeStart": start, "shapeStereoXY": xy, "shapeReverse": backward,
    })
    return s


def instrument(title, level, *layers):
    return {"format": "lumiviz-instrument", "version": 9, "title": title, "level": level, "layers": list(layers)}


INSTRUMENTS = {
    # --- Pads
    "shape_heart_pad": instrument(
        "Heart Pad", 0.55,
        form("Heart", "heart", harmonics=10, envelope_curve=10, voices=3, detune=12, attack=450, decay=800, sustain=0.85,
             release=1100, vibratoRate=4.5, vibratoDepth=5, vibratoDelay=600),
        placement("Sub", "sine", transpose=-12, attack=400, decay=600, sustain=1.0, release=900, level=0.3)),
    "shape_rings_choir": instrument(
        "Rings Choir", 0.5,
        # Stereo XY: left x, right y — the five rings as one path draw themselves in the XY scope
        form("Rings", "rings", harmonics=20, xy=True, voices=2, detune=9, attack=600, decay=900, sustain=0.8,
             release=1300, vibratoRate=5.5, vibratoDepth=14, vibratoDelay=300),
        form("Air", "rings", transpose=12, harmonics=6, voices=2, detune=16, attack=900, decay=900, sustain=0.7,
             release=1300, level=0.25)),
    "shape_infinity_drone": instrument(
        "Infinity Drone", 0.5,
        form("Eight", "infinity", harmonics=14, envelope_curve=18, xy=True, attack=1200, decay=2500, sustain=0.9,
             release=2500, vibratoRate=0.4, vibratoDepth=10),
        form("Fifth", "infinity", transpose=7, harmonics=8, angle_value=90, attack=1600, decay=2500, sustain=0.8,
             release=2500, level=0.4)),
    # --- Bass
    "shape_gear_bass": instrument(
        "Gear Bass", 0.6,
        # the teeth are heard only with many partials: the onset opens up to 52, then back to 6
        form("Gear", "gear", harmonics=6, envelope_curve=46, attack=3, decay=260, sustain=0.5, release=160,
             series=[ENVELOPE, drive(0.25)]),
        placement("Sub", "sine", attack=3, decay=400, sustain=0.9, release=160, level=0.45)),
    "shape_moon_bass": instrument(
        "Moon Bass", 0.65,
        form("Moon", "moon", harmonics=4, envelope_curve=12, attack=4, decay=500, sustain=0.75, release=200),
        placement("Sub", "sine", transpose=-12, attack=4, decay=500, sustain=0.9, release=200, level=0.35)),
    # --- Lead and pluck
    "shape_star_lead": instrument(
        "Star Lead", 0.5,
        form("Star", "star", harmonics=40, voices=2, detune=10, attack=12, decay=300, sustain=0.85, release=220,
             vibratoRate=5.5, vibratoDepth=12, vibratoDelay=250, series=[ENVELOPE, drive(0.2)]),
        form("Octave", "star", transpose=12, harmonics=16, attack=12, decay=300, sustain=0.7, release=220, level=0.3)),
    "shape_bolt_pluck": instrument(
        "Bolt Pluck", 0.9,
        # negative envelope: the onset has all 64, then it closes like a filter
        form("Bolt", "bolt", harmonics=64, envelope_curve=-58, attack=1, decay=320, sustain=0, release=200),
        placement("Body", "sine", attack=1, decay=380, sustain=0, release=200, level=0.35)),
    "shape_flower_flute": instrument(
        "Flower Flute", 0.7,
        form("Flower", "flower", harmonics=8, attack=80, decay=250, sustain=0.85, release=180,
             vibratoRate=5.2, vibratoDepth=11, vibratoDelay=380),
        placement("Breath", "noise", transpose=24, attack=30, decay=120, sustain=0.15, release=120, level=0.12,
             series=[filt("bandpass", 1.5, resonance=0.3), ENVELOPE])),
    # --- several contours as layers
    "shape_smiley_keys": instrument(
        "Smiley Keys", 0.5,
        # one layer per contour: the face on the note, the eyes an octave and a twelfth higher, the mouth as a fifth
        form("Face", "smiley", contour=1, harmonics=12, attack=2, decay=1100, sustain=0.2, release=400),
        form("Left eye", "smiley", contour=2, transpose=12, harmonics=8, attack=2, decay=600, sustain=0, release=300,
             level=0.35, pan=-0.4),
        form("Right eye", "smiley", contour=3, transpose=19, harmonics=8, attack=2, decay=500, sustain=0, release=300,
             level=0.25, pan=0.4),
        form("Mouth", "smiley", contour=4, transpose=7, harmonics=16, attack=2, decay=800, sustain=0.1, release=350,
             level=0.3)),
    "shape_atom_bell": instrument(
        "Atom Bell", 0.55,
        form("Core", "atom", contour=1, harmonics=4, attack=1, decay=2200, sustain=0, release=1200),
        form("Orbit 1", "atom", contour=2, transpose=12, harmonics=10, attack=1, decay=1400, sustain=0, release=900,
             level=0.4, pan=-0.5),
        form("Orbit 2", "atom", contour=3, transpose=19, harmonics=10, attack=1, decay=900, sustain=0, release=600,
             level=0.3, pan=0.5, detune=8, voices=2),
        form("Orbit 3", "atom", contour=4, transpose=24, harmonics=10, attack=1, decay=500, sustain=0, release=400,
             level=0.2)),
    # --- Unusual
    "shape_cat": instrument(
        "Cat", 0.75,
        # a meow: the pitch comes from below, the vibrato sets in late, the ears make it bright;
        # the onset has 32 harmonics, then it closes to 12 like a mouth
        form("Meow", "cat", harmonics=12, envelope_curve=20, pitch=(-5, 110), attack=40, decay=500, sustain=0.6, release=260,
             vibratoRate=6.5, vibratoDepth=25, vibratoDelay=220)),
}

def main():
    from instrument_catalog import complete, genres_from_loops
    genres = genres_from_loops()
    for name, data in INSTRUMENTS.items():
        (HERE / "instruments" / (name + ".lvinst")).write_text(als_text(complete(name, data, genres)),
                                                               encoding="utf-8", newline="\n")
    print(len(INSTRUMENTS), "instruments from shapes")


if __name__ == "__main__":
    main()
