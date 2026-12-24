"""Creates the six computed drum instruments beside the kit (S117, stage 11f;
decision Patrik K1 a, S115).

    python asset/loop/make_drums.py

Writes to `asset/loop/instruments/drum_*.lvinst` (version 6: noise, pitch
sweep, kind of filter; **kick and clap since S118, stage 16e, in version 7** with
the chain `path` — Signal path). No randomness: two runs give the same
files. The files in the repo are authoritative, not a new run.

The model is the six sounds of the kit (`kit/make_kit.py`); they are built only
from what one layer of the Instrument Creator can do. The settings are
set by calculation and measured against the kit, not set by ear.

**All six are built for the note C2** — the note a drum track presets for an
instrument of the kind Drums. Where the strike belongs is given as
Transpose in the layer: the filter of a layer follows the pitch (Cutoff is
a multiple of the tone), and at C2 itself it would reach only up to 4.2 kHz.

    Kick     sine at F#1 (46 Hz), falls from 22 semitones, Drive AFTER the Envelope;
             a click of noise
    Tom      sine at A2 (110 Hz), falls from 10 semitones; a click of noise
    Snare    sine at 185 Hz, a second one at 165 Hz with its second partial
             (330 Hz), noise above 1.8 kHz
    Clap     four layers of noise through a high-pass (520 Hz) and a band-pass (1.2 kHz),
             each 10 ms later, the last one rings out
    Hi-hats  noise above 5.8 kHz, short and long

Different from the kit because one layer cannot do it: the 330 Hz of the snare come
as a partial of a sine at 165 Hz, which sounds along (Transpose reaches up to +24, that is
up to 262 Hz); the hi-hats are noise alone, without the six square waves; the click
of kick and tom lasts 10 ms (the control does not go shorter). The values are chosen from
series that the program computed and
`.claude/handover/hoerproben_11f/vergleich.py` measured against the kit (S117) —
numbers, no ear.

Since stage 16e (S118) kick and clap use what the chain of a layer can do: in the
kick Drive sits after the Envelope (it fades with the tone, like the `tanh`
of the kit), the clap has two filters in series (high-pass, then band-pass, like
the kit). Again chosen from series (kick 42 variants, clap 173) and measured against
the kit: kick 0.9 / 1.6 dB in the bands (before 4.9 / 15.2), clap
1.1 / 3.5 dB (before 4.7 / 12.5).

Softer than the kit: a layer at full level has a peak around 0.55, a
sound of the kit 0.9.
"""

from pathlib import Path

from make_examples import als_text, layer

HERE = Path(__file__).resolve().parent


def strike(name, waveform, decay, release, **value_list):
    """A layer without attack and without hold; plus the fields since versions 5 and 6."""
    fresh = {"pitchStart": 0, "pitchTime": 100, "filterType": "lowpass", "filterResonance": 0}
    extra = {k: value_list.pop(k) for k in list(value_list) if k in fresh}
    s = layer(name, waveform, attack=0, decay=decay, sustain=0, release=release, **value_list)
    s.update(fresh)
    s.update(extra)
    return s


def instrument(title, level, *layers, revision=6):
    return {"format": "lumiviz-instrument", "version": revision, "title": title, "level": level, "layers": list(layers)}


# --- the chain of a layer (version 7, Signal path): Filter and Drive any number of times, Envelope once

ENVELOPE = {"type": "envelope"}


def filt(art, cutoff, resonance=0.0):
    return {"type": "filter", "filterType": art, "cutoff": cutoff, "envelope": 0, "resonance": resonance}


def drive(amount):
    return {"type": "drive", "amount": amount}


def strike_with_chain(name, waveform, decay, release, series, **value_list):
    """Like `strike`, in version 7: the list `path` instead of the flat fields for filter and drive."""
    s = strike(name, waveform, decay, release, **value_list)
    for field in ("drive", "filterCutoff", "filterEnvelope", "filterType", "filterResonance"):
        del s[field]
    s["path"] = list(series)
    return s


def clap_layers():
    # High-pass, then band-pass — like the kit (600 Hz, then 1.2 kHz with Q 1.2); seen from C4 these are
    # the multiples 2.0 and 4.6. Drive after the Envelope raises the level: little noise gets through the
    # band-pass. The release tail at 190 ms is a little shorter than in the kit (210): Drive holds it longer.
    series = [filt("highpass", 2.0), filt("bandpass", 4.6, 0.19), ENVELOPE, drive(0.4)]
    return [strike_with_chain(name, "noise", decay, 200, series, transpose=24, startOffset=start)
            for name, start, decay in (("Hit 1", 0, 10), ("Hit 2", 10, 10), ("Hit 3", 20, 10), ("Tail", 30, 190))]


def layer_without_onset(name, waveform, attack, decay, release, **value_list):
    """Like `strike`, but with an attack: a sound that swells (the brush that circles)."""
    s = strike(name, waveform, decay, release, **value_list)
    s["attack"] = attack
    return s


# Release is large for the long strikes: a drum track plays the note for 250 ms (Length),
# after that the strike should ring out like its decay, not break off.
INSTRUMENTS = {
    # Drive after the Envelope: it distorts the loud onset and fades with the tone (the kit:
    # tanh(1.5 * tone), that is Drive 0.19). Sweep time 105 ms: three times the 35 ms of the kit.
    "drum_kick": instrument(
        "Kick", 1.0,
        strike_with_chain("Body", "sine", 480, 1000, [ENVELOPE, drive(0.19)], transpose=-6, pitchStart=22, pitchTime=105),
        strike_with_chain("Click", "noise", 10, 30, [ENVELOPE], level=0.25),
        revision=7),
    "drum_tom": instrument(
        "Tom", 1.0,
        strike("Body", "sine", 420, 700, transpose=9, pitchStart=10, pitchTime=120),
        strike("Click", "noise", 10, 30, level=0.15)),
    # Level 0.6: three layers together would otherwise be almost twice as loud as the other five
    "drum_snare": instrument(
        "Snare", 0.6,
        strike("Drum", "sine", 180, 200, transpose=18, level=0.6),
        strike("Ring", "sine", 110, 120, transpose=16, level=0.2, harmonics=[1.0]),
        strike("Wires", "noise", 250, 250, transpose=18, level=0.9, filterType="highpass", filterCutoff=9.7)),
    "drum_clap": instrument("Clap", 1.0, *clap_layers(), revision=7),
    "drum_hat_closed": instrument(
        "Hi-Hat Closed", 1.0,
        strike("Noise", "noise", 70, 60, transpose=24, filterType="highpass", filterCutoff=22)),
    "drum_hat_open": instrument(
        "Hi-Hat Open", 1.0,
        strike("Noise", "noise", 450, 1000, transpose=24, filterType="highpass", filterCutoff=22)),
    # --- S123: six more, for the kits (decision 3 a); by calculation, not measured against a template
    # The 808 kick: lower and longer than Kick, the pitch falls faster, more drive
    "drum_kick_808": instrument(
        "808 Kick", 1.0,
        strike_with_chain("Body", "sine", 900, 1300, [ENVELOPE, drive(0.3)], transpose=-5, pitchStart=12, pitchTime=60),
        strike_with_chain("Click", "noise", 10, 30, [ENVELOPE], level=0.15),
        revision=7),
    "drum_tom_low": instrument(
        "Low Tom", 1.0,
        strike("Body", "sine", 520, 800, transpose=3, pitchStart=8, pitchTime=150),
        strike("Click", "noise", 10, 30, level=0.12)),
    "drum_tom_high": instrument(
        "High Tom", 1.0,
        strike("Body", "sine", 340, 600, transpose=14, pitchStart=8, pitchTime=100),
        strike("Click", "noise", 10, 30, level=0.12)),
    # two short bursts of noise, the second 25 ms later: the grain slides after
    "drum_shaker": instrument(
        "Shaker", 1.0,
        strike("Shake", "noise", 90, 80, transpose=24, filterType="highpass", filterCutoff=12),
        strike("Grain", "noise", 60, 60, transpose=24, startOffset=25, level=0.6, filterType="highpass", filterCutoff=12)),
    # Ride: long, high noise and two square waves a fourth apart above it as the bell
    "drum_ride": instrument(
        "Ride", 0.8,
        strike("Wash", "noise", 1400, 1500, transpose=24, level=0.5, filterType="highpass", filterCutoff=16),
        strike("Bell", "square", 1200, 1200, transpose=24, level=0.25, filterType="highpass", filterCutoff=8),
        strike("Bell 2", "square", 900, 900, transpose=19, level=0.15, filterType="highpass", filterCutoff=10)),
    "drum_crash": instrument(
        "Crash", 0.8,
        strike("Wash", "noise", 1800, 1800, transpose=24, filterType="highpass", filterCutoff=8),
        strike("Sizzle", "noise", 900, 900, transpose=24, level=0.5, filterType="highpass", filterCutoff=20)),
    # --- S124, stage 21d: three brushes for the kit Jazz Brushes (decision K6c a); by calculation, not listened to.
    # A brush is noise without a hard onset: many wires brushing the membrane. The filter follows the
    # pitch — at Transpose 24 (C4, 262 Hz) Cutoff 11 lies at 2.9 kHz, 6 at 1.6 kHz.
    # Tap: a short stroke on the snare — noise above 1.6 kHz, a band-pass around 2.9 kHz on it, a touch of
    # membrane below. The band-pass alone was 7.5 dB softer than the other snares (measured S124).
    "drum_brush_tap": instrument(
        "Brush Tap", 1.0,
        strike("Wires", "noise", 110, 140, transpose=24, filterType="highpass", filterCutoff=6),
        strike("Bristle", "noise", 80, 100, transpose=24, level=0.7, filterType="bandpass", filterCutoff=11,
               filterResonance=0.1),
        strike("Head", "sine", 70, 80, transpose=18, level=0.2)),
    # Slap: the accent — louder, brighter, with more membrane and a short click
    "drum_brush_slap": instrument(
        "Brush Slap", 1.0,
        strike("Wires", "noise", 220, 250, transpose=24, filterType="highpass", filterCutoff=8),
        strike("Head", "sine", 120, 140, transpose=18, level=0.35),
        strike("Click", "noise", 15, 20, transpose=24, level=0.3, filterType="highpass", filterCutoff=20)),
    # Sweep: the brush circles on the membrane — noise swells and fades, without an onset; in a
    # drum track with a long Length (the kit sets 500 ms) it sounds for half a bar
    "drum_brush_sweep": instrument(
        "Brush Sweep", 1.0,
        layer_without_onset("Swish", "noise", 180, 420, 500, transpose=24, filterType="bandpass", filterCutoff=6,
                              filterResonance=0.05),
        layer_without_onset("Air", "noise", 260, 380, 450, transpose=24, level=0.4, filterType="highpass",
                              filterCutoff=14)),
}


def main():
    from instrument_catalog import complete, genres_from_loops
    genres = genres_from_loops()
    for name, data in INSTRUMENTS.items():
        (HERE / "instruments" / (name + ".lvinst")).write_text(als_text(complete(name, data, genres)),
                                                               encoding="utf-8", newline="\n")
    print(len(INSTRUMENTS), "drum instruments")


if __name__ == "__main__":
    main()
