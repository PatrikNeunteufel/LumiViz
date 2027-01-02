"""Creates example loops for what was added in S123: instruments from shapes, from
bundled samples (`lib:`), the new drums (Patrik's request S123).

    python asset/loop/make_showcase.py

Writes to `asset/loop/genres/*.lvloop` (ten loops; Brush Swing since S124, stage 21d) — the test checks every file
there automatically. Afterwards `python asset/loop/instrument_catalog.py`: the genres of the instruments
are counted from the loops. No randomness: two runs give the same files.

Everything is set by calculation, not by ear — whether it sounds like it has to be heard by a human.
Drum tracks name a bundled sample (`lib:<name>`), a sound of the kit or an
instrument of the kind Drums (version 4: `instrument`, note C2, length 250 ms; `sound` stays
beside it for an older program).
"""

from make_examples import as_text
from make_genres import HERE, Build, run_name, strike

# --- Chords as MIDI tuples
def dur(reason):
    return (reason, reason + 4, reason + 7)


def moll(reason):
    return (reason, reason + 3, reason + 7)


EMPTY = "................"


def drums(b, name, lane_list):
    """Like `Build.drums`, plus tracks with an instrument: (name, sound, volume, pan, bars[, instrument])."""
    b.drums(name, [s[:5] for s in lane_list])
    pattern = b.patterns[-1]
    for lane, entry in zip(pattern["tracks"], lane_list):
        if len(entry) > 5:
            lane.update({"instrument": entry[5], "note": 36, "length": 250})
    return name


def effects(loop, per_channel):
    """Version 5 and effects on the clip: one chain (`path`) per channel for all its clips."""
    loop["version"] = 5
    for channel in loop["channels"]:
        series = per_channel.get(channel["name"])
        if series:
            for clip in channel["clips"]:
                clip["path"] = series
    return loop


def hall(mix=0.25, image_size=0.6, seconds=2.2):
    return {"type": "reverb", "on": True, "size": image_size, "decay": seconds, "damping": 0.4, "mix": mix}


def echo(time="1/8d", mix=0.3, feedback=0.4):
    return {"type": "echo", "on": True, "time": time, "feedback": feedback, "damping": 0.4, "mix": mix}


# --- Voices ----------------------------------------------------------------

def vocal_house():
    b = Build("Vocal House", "House", 124, 0.24)
    akk = [moll(57), dur(53), dur(48), dur(55)]  # Am F C G
    beat = drums(b, "Beat", [("Kick", "lib:kick_909", 1.0, 0.0, "x...x...x...x..."),
                             ("Clap", "lib:clap_707", 0.7, 0.0, "....x.......x..."),
                             ("Hi-Hat", "lib:hat_808_closed", 0.45, 0.25, "..x...x...x...x."),
                             ("Open Hat", "lib:hat_707_open", 0.3, -0.25, ["................"] * 3 + ["..............x."]),
                             ("Tambourine", "lib:tambourine", 0.3, 0.4, "x-o-x-o-x-o-x-o-")])
    bass = b.notes("Bass", "shape_moon_bass", b.bars(akk, lambda t, a: strike((0, 3, 6, 10), 2, a[0] - 24, 0.9)), 0.85)
    chops = b.notes("Chops", "vocal_chop", b.bars(akk, lambda t, a: strike((2, 7, 10), 1, a[2] + 12, 0.8)
                                                   + strike((14,), 1, a[1] + 12, 0.7)), 0.6, 0.15)
    course = b.notes("Choir", "female_choir", b.bars(akk, lambda t, a: [(0, 16, h, 0.6) for h in a]), 0.45)
    lead = b.notes("Lead", "vocal_lead", [(0, 6, 76, 0.8), (8, 4, 74, 0.7), (12, 4, 72, 0.7), (16, 12, 72, 0.8),
                                           (32, 6, 72, 0.8), (40, 4, 71, 0.7), (44, 4, 69, 0.7), (48, 14, 67, 0.8)], 0.5, -0.1)
    b.channel("Drums", (beat, 0, 6))
    b.channel("Bass", (bass, 4, 5))
    b.channel("Chops", (chops, 4, 5))
    b.channel("Choir", (course, 0, 2), (course, 16, 2))
    b.channel("Lead", (lead, 12, 3))
    return effects(b.done(), {"Chops": [echo("1/8d", 0.3)], "Choir": [hall(0.35)], "Lead": [hall(0.25)]})


def angel_steps():
    b = Build("Angel Steps", "Chillout", 90, 0.31)
    akk = [dur(53), moll(57), dur(48), dur(55)]  # F Am C G
    beat = drums(b, "Beat", [("Kick", "lib:kick_deep", 0.9, 0.0, "x.........x....."),
                             ("Rim", "lib:rim", 0.5, 0.1, "....x.......x..."),
                             ("Snap", "lib:snap", 0.4, -0.2, ".......x.......x"),
                             ("Shaker", "kit:hat_closed", 0.35, 0.3, "x-o-x-o-x-o-x-o-", "drum_shaker")])
    harp = b.notes("Harp", "angel_harp", b.bars(akk, lambda t, a: run_name(range(0, 16, 2), 2, (a[0], a[1], a[2], a[0] + 12,
                                                                                            a[2], a[1], a[0] + 12, a[1] + 12), 0.7)), 0.55)
    sums = b.notes("Hum", "hum_pad", b.bars(akk, lambda t, a: [(0, 16, a[0] - 12, 0.6), (0, 16, a[1], 0.5)]), 0.5)
    bass = b.notes("Bass", "round_bass", b.bars(akk, lambda t, a: [(0, 6, a[0] - 24, 0.8), (10, 4, a[0] - 17, 0.6)]), 0.8)
    b.channel("Drums", (beat, 4, 4))
    b.channel("Harp", (harp, 0, 5))
    b.channel("Hum", (sums, 0, 5))
    b.channel("Bass", (bass, 4, 4))
    return effects(b.done(), {"Harp": [echo("1/4", 0.25, 0.35), hall(0.3)], "Hum": [hall(0.3)]})


def beatbox_groove():
    b = Build("Beatbox Groove", "Hip-Hop", 92, 0.26, swing=0.12)
    akk = [moll(50), moll(50), dur(46), dur(45)]  # Dm Dm Bb A
    beat = drums(b, "Beat", [("Kick", "lib:beatbox_kick", 1.0, 0.0, "x.....x...x....."),
                             ("Sub", "kit:kick", 0.5, 0.0, "x.........x.....", "drum_beatbox_kick"),
                             ("Snare", "lib:beatbox_snare", 0.9, 0.0, "....x.......x..."),
                             ("Hat", "lib:beatbox_hat_closed", 0.5, 0.2, "x.x.x.x.x.x.xx.x"),
                             ("Open Hat", "lib:beatbox_hat_open", 0.4, -0.2, ["................"] * 3 + ["..............x."]),
                             ("Hey", "lib:voice_male_hey", 0.5, 0.0, ["................"] * 3 + ["............x..."])])
    bass = b.notes("Bass", "shape_moon_bass", b.bars(akk, lambda t, a: [(0, 4, a[0] - 12, 0.9), (6, 2, a[0] - 12, 0.7),
                                                                         (10, 4, a[0], 0.8)]), 0.85)
    keys = b.notes("Keys", "shape_smiley_keys", b.bars(akk, lambda t, a: strike((0, 6), 4, a, 0.6)), 0.5, 0.2)
    hook = b.notes("Hook", "vocal_chop", [(4, 2, 69, 0.8), (6, 2, 67, 0.7), (8, 4, 65, 0.8), (36, 2, 69, 0.8),
                                          (38, 2, 70, 0.8), (40, 4, 69, 0.8)], 0.55, -0.15)
    b.channel("Drums", (beat, 0, 5))
    b.channel("Bass", (bass, 4, 4))
    b.channel("Keys", (keys, 4, 4))
    b.channel("Hook", (hook, 8, 3))
    return effects(b.done(), {"Keys": [hall(0.2)], "Hook": [echo("1/8", 0.3)]})


# --- Welt ------------------------------------------------------------------

def desert_caravan():
    b = Build("Desert Caravan", "World", 100, 0.26)
    # D-Hijaz: D Eb F# G A Bb C
    ladder = (62, 63, 66, 67, 69, 70, 72, 74)
    beat = drums(b, "Beat", [("Doum", "lib:darbuka_doom", 1.0, 0.0, "x.....x...x....."),
                             ("Tak", "lib:darbuka_tak", 0.7, 0.15, "...x....x..x.x.."),
                             ("Djembe", "lib:djembe_slap", 0.5, -0.25, "..x...x.......x."),
                             ("Tambourine", "lib:tambourine", 0.4, 0.35, "x.o.x.o.x.o.x.oo")])
    drone = b.notes("Drone", "dulcimer", [(s, 8, h, 0.7) for s in range(0, 64, 8) for h in (38, 50)], 0.5)
    sequence = (0, 1, 2, 1, 3, 4, 3, 2, 4, 5, 6, 5, 4, 3, 2, 1)
    melody = b.notes("Flute", "sampled_shakuhachi", [(s * 4, 4, ladder[sequence[s]], 0.8) for s in range(16)], 0.55, 0.1)
    koto = b.notes("Koto", "koto", [(s, 2, ladder[(s // 2 * 3) % 8] - 12, 0.7) for s in range(0, 62, 3)], 0.5, -0.2)
    b.channel("Drums", (beat, 0, 5))
    b.channel("Drone", (drone, 0, 5))
    b.channel("Koto", (koto, 4, 4))
    b.channel("Flute", (melody, 8, 3))
    return effects(b.done(), {"Flute": [hall(0.3, 0.7)], "Koto": [echo("1/8d", 0.2)]})


def zen_garden():
    b = Build("Zen Garden", "Ambient", 70, 0.62)
    penta = (62, 64, 67, 69, 71, 74, 76)  # D major pentatonic
    beat = drums(b, "Beat", [("Rim", "lib:rim", 0.35, 0.3, "x.......x......."),
                             ("Tom", "kit:tom", 0.4, -0.3, ["................", "............x...", "................",
                                                           "........x...x..."], "drum_tom_low")])
    koto = b.notes("Koto", "koto", [(0, 4, 62, 0.8), (6, 2, 69, 0.6), (8, 6, 67, 0.7), (16, 4, 64, 0.7), (22, 2, 71, 0.6),
                                    (24, 8, 69, 0.7), (32, 4, 74, 0.8), (38, 2, 71, 0.6), (40, 6, 69, 0.7), (48, 4, 67, 0.7),
                                    (52, 4, 64, 0.6), (56, 8, 62, 0.7)], 0.55, -0.15)
    wind = b.notes("Wind", "wind_voices", [(0, 32, 50, 0.6), (0, 32, 57, 0.5), (32, 32, 55, 0.6), (32, 32, 62, 0.5)], 0.45)
    drop = b.notes("Drops", "thumb_piano", [(s, 2, penta[(s * 5) % 7] + 12, 0.6) for s in (3, 11, 19, 27, 35, 43, 51, 59)],
                      0.45, 0.3)
    flute = b.notes("Shakuhachi", "sampled_shakuhachi", [(8, 12, 74, 0.7), (24, 6, 71, 0.6), (40, 16, 69, 0.7)], 0.5, 0.1)
    b.channel("Wind", (wind, 0, 6))
    b.channel("Koto", (koto, 4, 4))
    b.channel("Drops", (drop, 0, 6))
    b.channel("Shakuhachi", (flute, 12, 3))
    b.channel("Drums", (beat, 8, 3))
    return effects(b.done(), {"Koto": [hall(0.35, 0.8, 3.0)], "Drops": [echo("1/4", 0.35, 0.5), hall(0.3)],
                                "Shakuhachi": [hall(0.4, 0.8, 3.5)], "Wind": [hall(0.3, 0.8, 3.0)]})


def flute_tropics():
    b = Build("Flute Tropics", "Afrobeat", 108, 0.25)
    akk = [dur(48), moll(57), dur(53), dur(55)]  # C Am F G
    beat = drums(b, "Beat", [("Kick", "lib:kick_909", 0.9, 0.0, "x.....x...x....."),
                             ("Djembe", "lib:djembe_low", 0.7, -0.2, "...x......x..x.."),
                             ("Slap", "lib:djembe_slap", 0.6, 0.2, "....x..x....x..."),
                             ("Conga", "lib:conga_high", 0.5, 0.35, "..x...x.x...x.x."),
                             ("Shaker", "kit:hat_closed", 0.4, -0.35, "xoxoxoxoxoxoxoxo", "drum_shaker")])
    bass = b.notes("Bass", "bass_808", b.bars(akk, lambda t, a: [(0, 3, a[0] - 24, 0.9), (6, 2, a[0] - 24, 0.7),
                                                                   (10, 3, a[2] - 24, 0.8)]), 0.8)
    thumb = b.notes("Thumb", "thumb_piano", b.bars(akk, lambda t, a: run_name((0, 3, 6, 8, 11, 14), 2, (a[0] + 12, a[2] + 12,
                                                                                                    a[1] + 12, a[2] + 12), 0.7)), 0.5, 0.2)
    flute = b.notes("Flute", "sampled_alto_flute", [(0, 4, 76, 0.8), (4, 2, 74, 0.7), (6, 2, 72, 0.7), (8, 8, 69, 0.8),
                                            (16, 4, 72, 0.8), (20, 4, 74, 0.7), (24, 8, 76, 0.8), (32, 4, 77, 0.8),
                                            (36, 4, 76, 0.7), (40, 8, 72, 0.8), (48, 6, 74, 0.8), (54, 2, 72, 0.7), (56, 8, 71, 0.8)],
                    0.55, -0.1)
    steel = b.notes("Steel", "steel_drum", b.bars(akk, lambda t, a: strike((2, 10), 2, a, 0.6)), 0.4, 0.3)
    b.channel("Drums", (beat, 0, 6))
    b.channel("Bass", (bass, 4, 5))
    b.channel("Thumb", (thumb, 0, 6))
    b.channel("Steel", (steel, 8, 4))
    b.channel("Flute", (flute, 12, 3))
    return effects(b.done(), {"Flute": [hall(0.25)], "Thumb": [echo("1/8d", 0.2)]})


def sax_after_dark():
    b = Build("Sax After Dark", "Jazz", 84, 0.32, swing=0.2)
    akk = [(50, 53, 57, 60), (55, 59, 62, 65), (48, 52, 55, 59), (48, 52, 55, 59)]  # Dm7 G7 Cmaj7 Cmaj7
    beat = drums(b, "Beat", [("Kick", "lib:kick_deep", 0.7, 0.0, "x.........x....."),
                             ("Rim", "lib:rim", 0.5, 0.1, "....x.......x..."),
                             ("Ride", "kit:hat_open", 0.45, 0.3, "x..x.xx..x.xx..x", "drum_ride")])
    bass = b.notes("Bass", "upright_bass", b.bars(akk, lambda t, a: run_name((0, 4, 8, 12), 4, (a[0] - 12, a[1] - 12, a[2] - 12,
                                                                                            a[1] - 12), 0.8)), 0.85)
    harp = b.notes("Harp", "harp", b.bars(akk, lambda t, a: strike((0,), 6, a, 0.55) + strike((10,), 4, a[1:], 0.45)), 0.45, 0.2)
    sax = b.notes("Sax", "sampled_alto_sax", [(0, 6, 72, 0.8), (6, 2, 69, 0.7), (8, 4, 67, 0.7), (12, 4, 65, 0.7), (16, 10, 67, 0.8),
                                      (28, 4, 71, 0.7), (32, 6, 72, 0.8), (38, 2, 74, 0.7), (40, 8, 76, 0.8), (48, 12, 72, 0.8)],
                  0.55, -0.15)
    b.channel("Drums", (beat, 0, 5))
    b.channel("Bass", (bass, 0, 5))
    b.channel("Harp", (harp, 4, 4))
    b.channel("Sax", (sax, 8, 3))
    return effects(b.done(), {"Sax": [hall(0.3, 0.6, 2.0)], "Harp": [hall(0.25)]})


def brush_swing():
    """S124, stage 21d (K6c a): the kit Jazz Brushes. Swing in triplets: twelve steps per bar.
    Ride "ding, ding-a", foot hi-hat on 2 and 4, the brush circles on 1 and 3, taps and in the
    fourth bar a slap as an accent, the kick feathered."""
    b = Build("Brush Swing", "Jazz", 132, 0.4, beats=4, per_beat=3)
    akk = [(50, 53, 57, 60), (55, 59, 62, 65), (48, 52, 55, 59), (57, 61, 64, 67)]  # Dm7 G7 Cmaj7 A7
    t = "...o.-...o.-"
    beat = drums(b, "Brushes", [
        ("Kick", "lib:drs_kick_soft", 0.5, 0.0, "-..-..-..-.."),
        ("Brush", "kit:snare", 0.7, 0.0, [t, t, "...o.-..-o.-", t], "drum_brush_tap"),
        ("Accent", "kit:snare", 0.8, 0.0, ["............", "............", "............", ".........x.."], "drum_brush_slap"),
        ("Sweep", "kit:hat_open", 0.6, 0.0, "x.....o.....", "drum_brush_sweep"),
        ("Hat", "lib:drs_hat_foot", 0.7, 0.0, "...x.....x.."),
        ("Ride", "lib:drs_ride_soft", 0.6, 0.0, "x..o.-x..o.-")])
    pattern = b.patterns[-1]
    pattern["kit"] = "jazz_brushes"  # decision K4 a: the kit the tracks are set by
    for lane, role in zip(pattern["tracks"], ("kick", "snare", "snare 2", "perc 1", "hat", "ride")):
        lane["role"] = role
    pattern["tracks"][3]["length"] = 500  # the brush circles for half a bar, as in the kit
    bass = b.notes("Bass", "upright_bass", b.bars(akk, lambda t, a: run_name((0, 3, 6, 9), 3, (a[0] - 12, a[1] - 12, a[2] - 12,
                                                                                          a[3] - 24), 0.8)), 0.85)
    b.channel("Drums", (beat, 0, 4))
    b.channel("Bass", (bass, 4, 3))
    return b.done()


# --- Shapes ----------------------------------------------------------------

def shape_synthwave():
    b = Build("Shape Synthwave", "Synthwave", 110, 0.24)
    akk = [moll(57), dur(53), dur(48), dur(55)]  # Am F C G
    beat = drums(b, "Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x...", "drum_kick_808"),
                             ("Snare", "kit:snare", 0.8, 0.0, "....x.......x...", "drum_snare_fat"),
                             ("Hat", "kit:hat_closed", 0.4, 0.25, "x-x-x-x-x-x-x-x-", "drum_hat_shake"),
                             ("Crash", "kit:hat_open", 0.4, -0.2, ["x...............", EMPTY, EMPTY, EMPTY], "drum_crash")])
    bass = b.notes("Bass", "shape_gear_bass", b.bars(akk, lambda t, a: strike(range(0, 16, 2), 2, a[0] - 24, 0.85)), 0.8)
    pad = b.notes("Pad", "shape_heart_pad", b.bars(akk, lambda t, a: [(0, 16, h, 0.6) for h in a]), 0.45)
    arp = b.notes("Arp", "shape_bolt_pluck", b.bars(akk, lambda t, a: run_name(range(16), 1, (a[0] + 12, a[1] + 12, a[2] + 12,
                                                                                        a[1] + 12), 0.7, (0, 8))), 0.45, 0.25)
    lead = b.notes("Lead", "shape_star_lead", [(0, 8, 76, 0.85), (8, 4, 77, 0.8), (12, 4, 76, 0.8), (16, 8, 72, 0.85),
                                               (24, 8, 74, 0.8), (32, 12, 76, 0.85), (44, 4, 79, 0.8), (48, 16, 74, 0.85)], 0.5, -0.1)
    b.channel("Drums", (beat, 4, 5))
    b.channel("Bass", (bass, 4, 5))
    b.channel("Pad", (pad, 0, 6))
    b.channel("Arp", (arp, 8, 4))
    b.channel("Lead", (lead, 12, 3))
    return effects(b.done(), {"Arp": [echo("1/8d", 0.3)], "Lead": [hall(0.25), echo("1/4", 0.15)], "Pad": [hall(0.25)]})


def geometry():
    b = Build("Geometry", "Electronica", 122, 0.24)
    akk = [moll(52), dur(48), dur(55), dur(50)]  # Em C G D
    beat = drums(b, "Beat", [("Kick", "kit:kick", 1.0, 0.0, "x...x...x...x...", "drum_kick_punch"),
                             ("Clap", "kit:clap", 0.7, 0.0, "....x.......x...", "drum_clap_stack"),
                             ("Ride", "kit:hat_open", 0.35, 0.3, "..x...x...x...x.", "drum_ride"),
                             ("Toms", "kit:tom", 0.6, -0.25, [EMPTY, EMPTY, EMPTY, "........x.x.x.x."], "drum_tom_high")])
    low = b.notes("Low toms", "drum_tom_low", [(60, 2, 36, 0.8), (62, 2, 36, 0.9)], 0.6, 0.25)
    harmonics_pattern = b.notes("Bell", "shape_atom_bell", b.bars(akk, lambda t, a: run_name((0, 6, 10), 4, (a[2] + 12, a[1] + 12, a[0] + 12), 0.7)),
                     0.45, 0.2)
    keys = b.notes("Keys", "shape_smiley_keys", b.bars(akk, lambda t, a: strike((2, 6, 10, 14), 2, a, 0.6)), 0.45, -0.2)
    course = b.notes("Rings", "shape_rings_choir", b.bars(akk, lambda t, a: [(0, 16, a[0], 0.6), (0, 16, a[2], 0.5)]), 0.45)
    drone = b.notes("Drone", "shape_infinity_drone", [(0, 64, 40, 0.6)], 0.4)
    cat = b.notes("Cat", "shape_cat", [(28, 4, 72, 0.7), (60, 4, 74, 0.7)], 0.4, 0.3)
    bass = b.notes("Bass", "shape_gear_bass", b.bars(akk, lambda t, a: strike((0, 3, 8, 11), 2, a[0] - 24, 0.85)), 0.8)
    b.channel("Drone", (drone, 0, 7))
    b.channel("Rings", (course, 0, 7))
    b.channel("Bell", (harmonics_pattern, 4, 6))
    b.channel("Drums", (beat, 8, 5))
    b.channel("Low toms", (low, 8, 5))
    b.channel("Bass", (bass, 8, 5))
    b.channel("Keys", (keys, 12, 4))
    b.channel("Cat", (cat, 16, 3))
    return effects(b.done(), {"Bell": [echo("1/8d", 0.3), hall(0.3)], "Rings": [hall(0.3)], "Cat": [hall(0.3)],
                                "Drone": [hall(0.25)]})


LOOPS = {
    "vocal_house": vocal_house,
    "angel_steps": angel_steps,
    "beatbox_groove": beatbox_groove,
    "desert_caravan": desert_caravan,
    "zen_garden": zen_garden,
    "flute_tropics": flute_tropics,
    "sax_after_dark": sax_after_dark,
    "shape_synthwave": shape_synthwave,
    "geometry": geometry,
    "brush_swing": brush_swing,
}


def main():
    for name, build in LOOPS.items():
        loop = build()
        (HERE / "genres" / (name + ".lvloop")).write_text(as_text(loop), encoding="utf-8", newline="\n")
        bars = max(c["start"] + 4 * c["repeat"] for k in loop["channels"] for c in k["clips"])
        print(f"{name}.lvloop: {len(loop['patterns'])} patterns, {bars} bars")
    # the genres of the instruments are counted from the loops
    from instrument_catalog import main as catalog
    catalog()


if __name__ == "__main__":
    main()
