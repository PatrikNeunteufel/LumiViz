"""Write the bundled kits (S123, stage 21a; Patrik's decisions K3 a, K5 a, K6 a, K6b a).

    python asset/loop/kits/make_kits.py

Writes one `.lvkit` per kit next to this script (version 1, `loop/DrumKit.hpp`). The
file name is the name in the loop: `808.lvkit` is the kit `808`. No randomness: two runs
yield the same files.

One sound per role: `kit:` (the computed kit), `lib:` (the samples under `../samples`)
or an instrument of the kind Drums (`drum_*`, built on C2; note 36, length 250). Since version 2
(S179, stage 34h-5, TM2 a) an instrument role always carries `coreTracks`, the articulation of its
core — written as `snare_drum:kstroke=4` like the suffix `:k` in the name of a tone; under
the same name it stands in `LEVELS`.

**Volume** is measured, not judged by ear — since stage 27d (S139, Patrik's decisions LL4 a, LL9 a,
LL10 a, LL11 a; docs/audio/Loop_Konzept.md §4n) after EBU R128: the **kick** of every kit is brought
with the drum probe (`loop/Level.hpp`, short-term maximum, like the instruments) to
`DRUM_ANCHOR_LUFS`; every other role is brought as a **strike** (momentary maximum) to the kick
of its kit plus `DISTANCE_DB` of its kind — the way the kits sounded before 27d. Volume is
at most 1; whatever would have to be above that is capped and named at the end (LL11 a).

`LEVELS` is what the case "Loop Kits: levels" in `test_LoopKits.cpp` measured per sound at
volume 1. Whoever swaps or changes a sound:

    LUMIVIZ_KIT_LEVEL_FILE=<file.tsv> LumiViz.IntegrationTests --test-case="Loop Kits: levels*"
    python asset/loop/kits/make_kits.py --measurement <file.tsv>

`--measurement` enters the values here (on the first run also the anchor: the median of the
kicks as they stood before 27d) and writes the kits. Without an argument the script writes the
kits from the table.

Since stage 21d (S124) also Rock'n'Roll, Hardrock, Heavy Metal and Jazz Brushes: acoustic
recordings from DrumGizmo (`lib:drs_*`, `lib:crocell_*`, `../samples/make_drumgizmo.py`, stereo) and
three computed brushes (`drum_brush_*`, `../make_drums.py`). A stereo sample already carries its place in
the room (the overheads): hats and cymbals stand at pan 0 there, only the toms are spread.
"""
import argparse
import json
import math
import pathlib
import re
import statistics

FOLDER = pathlib.Path(__file__).parent

# The anchor (LL10 a): how loud the kick of every kit measures on the drum probe (LUFS S max) — the median
# of the kicks before stage 27d; `--measurement` sets it on the first run and leaves it alone afterwards.
DRUM_ANCHOR_LUFS = -21.89

# The distance per kind to the kick of the kit, as a strike (LU, M max; LL9 a): the median over the kits
# as they sounded before stage 27d (measured S139, Release-clang).
DISTANCE_DB = {
    "kick": 0.0, "snare": 1.0, "clap": -1.2, "rim": -2.9, "hat": -2.4, "open hat": 4.0,
    "ride": -1.6, "crash": 6.4, "tom": 3.6, "perc": 0.5, "fx": 2.6,
}

# --- LEVELS: written by --measurement; sound: (strike M max, probe S max), at volume 1 ---
LEVELS = {
    "bass_drum": (-13.4, -14.37),
    "bongo": (-16.5, -17.47),
    "conga": (-16.51, -17.48),
    "drum_beatbox_kick": (-20.4, -21.37),
    "drum_brush_slap": (-14.89, -15.86),
    "drum_brush_sweep": (-16.71, -17.61),
    "drum_brush_tap": (-17.35, -18.32),
    "drum_clap": (-18.37, -19.34),
    "drum_clap_stack": (-20.93, -21.9),
    "drum_crash": (-7.18, -7.93),
    "drum_hat_closed": (-21.3, -22.27),
    "drum_hat_open": (-13.13, -14.07),
    "drum_hat_shake": (-23.61, -24.58),
    "drum_kick": (-13.49, -14.43),
    "drum_kick_808": (-10.89, -11.64),
    "drum_kick_punch": (-19.0, -19.97),
    "drum_ride": (-16.61, -17.37),
    "drum_shaker": (-18.55, -19.52),
    "drum_snare_fat": (-18.07, -19.04),
    "drum_tom_high": (-15.57, -16.53),
    "drum_tom_low": (-14.74, -15.69),
    "kit:clap": (-14.66, -15.63),
    "kit:hat_closed": (-18.72, -19.69),
    "kit:hat_open": (-10.74, -11.69),
    "kit:kick": (-8.69, -9.64),
    "kit:snare": (-13.6, -14.56),
    "kit:tom": (-10.23, -11.2),
    "lib:beatbox_hat_closed": (-12.17, -13.14),
    "lib:beatbox_hat_open": (-4.52, -5.49),
    "lib:beatbox_snare": (-14.71, -15.67),
    "lib:clap_707": (-17.52, -18.49),
    "lib:clave": (-15.96, -16.93),
    "lib:conga_high": (-20.47, -21.44),
    "lib:cowbell": (-17.34, -18.31),
    "lib:crocell_china": (-12.14, -13.0),
    "lib:crocell_crash1": (-10.39, -11.08),
    "lib:crocell_crash2": (-8.5, -9.07),
    "lib:crocell_crash3": (-7.73, -8.23),
    "lib:crocell_hat": (-15.52, -16.48),
    "lib:crocell_hat_open": (-10.31, -11.09),
    "lib:crocell_kick_left": (-18.27, -19.24),
    "lib:crocell_kick_right": (-18.94, -19.91),
    "lib:crocell_ride": (-20.82, -21.68),
    "lib:crocell_snare": (-18.2, -19.16),
    "lib:crocell_splash": (-10.46, -11.24),
    "lib:crocell_tom1": (-12.57, -13.47),
    "lib:crocell_tom2": (-14.3, -15.19),
    "lib:crocell_tom3": (-17.06, -17.97),
    "lib:crocell_tom4": (-15.86, -16.74),
    "lib:darbuka_doom": (-12.25, -13.16),
    "lib:darbuka_tak": (-18.02, -18.98),
    "lib:djembe_low": (-13.26, -14.2),
    "lib:djembe_slap": (-13.84, -14.8),
    "lib:drs_crash_left": (-20.02, -20.58),
    "lib:drs_crash_left_hard": (-14.31, -14.79),
    "lib:drs_crash_right_shank_hard": (-8.46, -9.1),
    "lib:drs_hat": (-14.43, -15.39),
    "lib:drs_hat_foot": (-16.07, -17.04),
    "lib:drs_hat_hard": (-14.17, -15.14),
    "lib:drs_hat_open": (-9.42, -9.93),
    "lib:drs_hat_open_hard": (-10.69, -11.36),
    "lib:drs_kick": (-19.03, -19.99),
    "lib:drs_kick_hard": (-18.79, -19.75),
    "lib:drs_kick_soft": (-17.52, -18.47),
    "lib:drs_ride": (-12.2, -12.87),
    "lib:drs_ride_soft": (-12.42, -13.14),
    "lib:drs_rim": (-21.77, -22.74),
    "lib:drs_snare": (-18.47, -19.44),
    "lib:drs_snare_hard": (-19.73, -20.7),
    "lib:drs_tom1": (-14.94, -15.85),
    "lib:drs_tom1_hard": (-16.04, -16.96),
    "lib:drs_tom2": (-16.64, -17.45),
    "lib:drs_tom2_hard": (-15.22, -16.05),
    "lib:drs_tom3": (-17.28, -18.15),
    "lib:drs_tom3_hard": (-17.16, -18.07),
    "lib:hat_707_open": (-10.87, -11.84),
    "lib:hat_808_closed": (-20.13, -21.1),
    "lib:kick_909": (-14.02, -14.99),
    "lib:kick_deep": (-12.58, -13.44),
    "lib:rim": (-19.7, -20.67),
    "lib:snap": (-25.36, -26.33),
    "lib:snare_808": (-15.15, -16.12),
    "lib:snare_909": (-11.38, -12.35),
    "lib:tambourine": (-16.75, -17.72),
    "lib:voice_female_gliss": (-5.42, -6.35),
    "lib:voice_male_hey": (-11.3, -12.27),
    "low_tom": (-13.4, -14.36),
    "shape_atom_bell": (-15.56, -16.16),
    "shape_cat": (-14.24, -15.09),
    "snare_drum": (-13.4, -14.37),
    "snare_drum:kstroke=3": (-21.57, -22.53),
    "snare_drum:kstroke=4": (-28.68, -29.65),
    "tabla": (-16.21, -17.17),
}
# --- end of LEVELS ---

TRUNCATED = []  # (kit, role, missing dB) — listed at the end
UNMEASURED = []  # kits with a sound without a measurement — listed at the end

PAN = {"hat": 0.2, "open hat": 0.2, "ride": 0.25, "crash": -0.15}
PAN_NUMBERED = {"tom": (-0.25, 0.25, 0.0, 0.1), "perc": (0.3, -0.3, 0.15, -0.15)}


def kind_of(role):
    parts = role.split(" ")
    return " ".join(parts[:-1]) if parts[-1].isdigit() else role


def is_stereo(sound):
    """The acoustic recordings from DrumGizmo: stereo with the image of the overheads."""
    return sound.startswith(("lib:drs_", "lib:crocell_"))


def instrument_and_articulation(sound):
    """`snare_drum:kstroke=4` -> ("snare_drum", {"stroke": 4}) — like the suffix `:k` in the name of a tone (stage 34h-5)."""
    if ":k" not in sound:
        return sound, {}
    name, value_list = sound.split(":k", 1)
    articulation = {}
    for part in value_list.split(","):
        entry_key, number_value = part.split("=")
        articulation[entry_key] = float(number_value) if "." in number_value else int(number_value)
    return name, dict(sorted(articulation.items()))


def entry(role, sound, volume):
    kind = kind_of(role)
    r = {"role": role}
    if sound.startswith(("kit:", "lib:")):
        r["sound"] = sound
    else:  # an instrument of the kind Drums
        instrument, articulation = instrument_and_articulation(sound)
        r["sound"] = ""
        r["instrument"] = instrument
        r["note"] = 36
        r["length"] = 250
        r["coreTracks"] = articulation  # since version 2 (stage 34h-5, TM2 a), always written
    r["volume"] = round(volume, 3)
    if kind in PAN_NUMBERED:
        number = int(role.split(" ")[-1])
        r["pan"] = PAN_NUMBERED[kind][(number - 1) % 4]
    else:
        r["pan"] = 0.0 if is_stereo(sound) else PAN.get(kind, 0.0)
    return r


def volumes(name, roles):
    """The volume per role (see above): the kick to the anchor, the others to the kick plus distance."""
    if DRUM_ANCHOR_LUFS is None or not LEVELS:
        return {role: 0.8 for role, _ in roles}  # not measured yet
    if any(sound not in LEVELS for _, sound in roles):
        UNMEASURED.append(name)  # a new kit (S179): provisionally 0.8 until its sounds are measured
        return {role: 0.8 for role, _ in roles}
    kick = dict(roles)["kick"]
    kick_volume = min(1.0, 10 ** ((DRUM_ANCHOR_LUFS - LEVELS[kick][1]) / 20))
    if kick_volume >= 1.0 and LEVELS[kick][1] < DRUM_ANCHOR_LUFS:
        TRUNCATED.append((name, "kick", DRUM_ANCHOR_LUFS - LEVELS[kick][1]))
    kick_strike = LEVELS[kick][0] + 20 * math.log10(kick_volume)
    result = {}
    for role, sound in roles:
        if role == "kick":
            result[role] = kick_volume
            continue
        target_path = kick_strike + DISTANCE_DB[kind_of(role)]
        volume = 10 ** ((target_path - LEVELS[sound][0]) / 20)
        if volume > 1.0:
            TRUNCATED.append((name, role, 20 * math.log10(volume)))
        result[role] = min(1.0, volume)
    return result


def kit(name, title, description_text, roles):
    vol = volumes(name, roles)
    return {"format": "lumiviz-kit", "version": 2, "title": title, "description": description_text,
            "roles": [entry(role, sound, vol[role]) for role, sound in roles]}


def build_kits():
    return {
        "classic": kit("classic", "Classic", "The six computed sounds of the original kit.", [
            ("kick", "kit:kick"), ("snare", "kit:snare"), ("clap", "kit:clap"), ("hat", "kit:hat_closed"),
            ("open hat", "kit:hat_open"), ("tom 1", "kit:tom")]),
        "808": kit("808", "808", "A long 808-style kick, 808 snare and hat, computed toms and crash.", [
            ("kick", "drum_kick_808"), ("snare", "lib:snare_808"), ("clap", "drum_clap"), ("hat", "lib:hat_808_closed"),
            ("open hat", "drum_hat_open"), ("tom 1", "drum_tom_low"), ("tom 2", "drum_tom_high"), ("crash", "drum_crash")]),
        "909_house": kit("909_house", "909 House", "909-style kick and snare, a 707 clap and open hat, ride and tambourine.", [
            ("kick", "lib:kick_909"), ("snare", "lib:snare_909"), ("clap", "lib:clap_707"), ("hat", "drum_hat_closed"),
            ("open hat", "lib:hat_707_open"), ("ride", "drum_ride"), ("crash", "drum_crash"), ("perc 1", "lib:tambourine")]),
        "electro": kit("electro", "Electro", "Layered drums: punch kick, fat snare, clap stack and hat shake.", [
            ("kick", "drum_kick_punch"), ("snare", "drum_snare_fat"), ("clap", "drum_clap_stack"), ("hat", "drum_hat_shake"),
            ("open hat", "drum_hat_open"), ("tom 1", "drum_tom_low"), ("tom 2", "drum_tom_high"), ("crash", "drum_crash")]),
        # S128 (decision Patrik C2 a): Hand drums with the clave as perc 4, Reggaeton with the cowbell as perc 3
        "hand_drums": kit("hand_drums", "Hand drums", "Djembe, conga, darbuka, claves, tambourine and shaker; kick and snare are the low and the bright stroke.", [
            ("kick", "lib:djembe_low"), ("snare", "lib:djembe_slap"), ("hat", "drum_shaker"), ("open hat", "lib:tambourine"),
            ("perc 1", "lib:conga_high"), ("perc 2", "lib:darbuka_doom"), ("perc 3", "lib:darbuka_tak"), ("perc 4", "lib:clave")]),
        "beatbox": kit("beatbox", "Beatbox", "A recorded human beatbox with a sine sub under the kick, and a shouted hey.", [
            ("kick", "drum_beatbox_kick"), ("snare", "lib:beatbox_snare"), ("hat", "lib:beatbox_hat_closed"),
            ("open hat", "lib:beatbox_hat_open"), ("fx", "lib:voice_male_hey")]),
        "lo_fi": kit("lo_fi", "Lo-fi", "A deep kick, 808 snare, rim shot and finger snap, with tambourine.", [
            ("kick", "lib:kick_deep"), ("snare", "lib:snare_808"), ("rim", "lib:rim"), ("clap", "lib:snap"),
            ("hat", "lib:hat_808_closed"), ("open hat", "drum_hat_open"), ("perc 1", "lib:tambourine")]),
        "reggae": kit("reggae", "Reggae", "For the one drop: kick and rim shot together on the three.", [
            ("kick", "drum_kick"), ("snare", "kit:snare"), ("rim", "lib:rim"), ("hat", "lib:hat_808_closed"),
            ("open hat", "drum_hat_open"), ("perc 1", "lib:tambourine"), ("tom 1", "drum_tom_high")]),
        "reggaeton": kit("reggaeton", "Reggaeton", "For the dembow: 808 kick and snare, a 707 clap, conga, rim and cowbell.", [
            ("kick", "drum_kick_808"), ("snare", "lib:snare_808"), ("clap", "lib:clap_707"), ("hat", "drum_hat_closed"),
            ("open hat", "lib:hat_707_open"), ("perc 1", "lib:conga_high"), ("perc 2", "lib:rim"), ("perc 3", "lib:cowbell")]),
        "strange": kit("strange", "Strange", "Beatbox, snaps, a gliding voice, a cat and a bell made of shapes.", [
            ("kick", "drum_beatbox_kick"), ("snare", "lib:snap"), ("hat", "lib:beatbox_hat_closed"), ("open hat", "drum_crash"),
            ("perc 1", "shape_cat"), ("perc 2", "lib:voice_female_gliss"), ("fx", "lib:voice_male_hey"),
            ("tom 1", "shape_atom_bell")]),
        # --- S124, stage 21d (K6b a, K6c a)
        "rock_n_roll": kit("rock_n_roll", "Rock'n'Roll", "An acoustic kit (DRSKit, DrumGizmo), played medium: cross-stick, three toms, ride and crash.", [
            ("kick", "lib:drs_kick"), ("snare", "lib:drs_snare"), ("rim", "lib:drs_rim"), ("hat", "lib:drs_hat"),
            ("open hat", "lib:drs_hat_open"), ("ride", "lib:drs_ride"), ("crash", "lib:drs_crash_left"),
            ("tom 1", "lib:drs_tom1"), ("tom 2", "lib:drs_tom2"), ("tom 3", "lib:drs_tom3")]),
        "hardrock": kit("hardrock", "Hardrock", "The same acoustic kit (DRSKit, DrumGizmo), hit hard, with two crashes.", [
            ("kick", "lib:drs_kick_hard"), ("snare", "lib:drs_snare_hard"), ("hat", "lib:drs_hat_hard"),
            ("open hat", "lib:drs_hat_open_hard"), ("ride", "lib:drs_ride"), ("crash", "lib:drs_crash_left_hard"),
            ("crash 2", "lib:drs_crash_right_shank_hard"), ("tom 1", "lib:drs_tom1_hard"), ("tom 2", "lib:drs_tom2_hard"),
            ("tom 3", "lib:drs_tom3_hard")]),
        "heavy_metal": kit("heavy_metal", "Heavy Metal", "A metal band's kit (CrocellKit, DrumGizmo): double pedal, four toms, three crashes, china and splash.", [
            ("kick", "lib:crocell_kick_left"), ("kick 2", "lib:crocell_kick_right"), ("snare", "lib:crocell_snare"),
            ("hat", "lib:crocell_hat"), ("open hat", "lib:crocell_hat_open"), ("ride", "lib:crocell_ride"),
            ("crash", "lib:crocell_crash1"), ("crash 2", "lib:crocell_crash2"), ("crash 3", "lib:crocell_crash3"),
            ("tom 1", "lib:crocell_tom1"), ("tom 2", "lib:crocell_tom2"), ("tom 3", "lib:crocell_tom3"),
            ("tom 4", "lib:crocell_tom4"), ("perc 1", "lib:crocell_splash"), ("fx", "lib:crocell_china")]),
        "jazz_brushes": kit("jazz_brushes", "Jazz Brushes", "Computed brushes on the snare (tap, slap, sweep) with a soft acoustic kick, hi-hat foot and ride (DRSKit).", [
            ("kick", "lib:drs_kick_soft"), ("snare", "drum_brush_tap"), ("snare 2", "drum_brush_slap"),
            ("hat", "lib:drs_hat_foot"), ("ride", "lib:drs_ride_soft"), ("perc 1", "drum_brush_sweep")]),
        # --- S179, stage 34h-6 (TM3 a): only family 5 (core `membrane`, unmeasured); hats and cymbals join this
        # kit with family 6 — until then a track keeps them when the kit changes (K2 a). The role rim is the snare with
        # cross-stick, snare 2 the snare with rimshot (articulation as `coreTracks`, TM2 a)
        "modelled_drums": kit("modelled_drums", "Modelled drums",
                              "Drums computed from their heads, shell and stick (class 5, unmeasured): bass drum, snare with "
                              "cross-stick and rimshot, low tom, conga, bongo and tabla. Hats and cymbals stay as they are.", [
            ("kick", "bass_drum"), ("snare", "snare_drum"), ("rim", "snare_drum:kstroke=4"), ("snare 2", "snare_drum:kstroke=3"),
            ("tom 1", "low_tom"), ("perc 1", "conga"), ("perc 2", "bongo"), ("perc 3", "tabla")]),
    }


# Where an instrument is not built on C2, the note is given here (MIDI)
NOTES = {("strange", "perc 1"): 64, ("strange", "tom 1"): 48}
# Where an instrument is held longer than 250 ms (Length, ms): the brush circles for half a bar
LENGTHS = {("jazz_brushes", "perc 1"): 500}


def read_measurement(tsv):
    """The TSV from test_LoopKits: per sound (strike M max, probe S max) and per kit the kick with volume."""
    loudness_level, kicks = {}, []
    for row in pathlib.Path(tsv).read_text(encoding="utf-8").splitlines():
        if row.startswith("#") or not row.strip():
            continue
        kit_name, role, sound, volume, strike, probe = row.split("\t")
        loudness_level[sound] = (round(float(strike), 2), round(float(probe), 2))
        if role == "kick":
            kicks.append(float(probe) + 20 * math.log10(float(volume)))
    return loudness_level, kicks


def write_tables(loudness_level, anchor):
    file = pathlib.Path(__file__)
    text = file.read_text(encoding="utf-8")
    rows = "".join(f"    {json.dumps(k)}: {v!r},\n" for k, v in sorted(loudness_level.items()))
    text, n = re.subn(r"(# --- PEGEL: [^\n]*\nPEGEL = \{\n).*?(\}\n# --- Ende PEGEL ---)",
                      lambda m: m.group(1) + rows + m.group(2), text, flags=re.S)
    text, n2 = re.subn(r"\nDRUM_ANKER_LUFS = [^\n]*\n", f"\nDRUM_ANKER_LUFS = {anchor!r}\n", text, count=1)
    if n != 1 or n2 != 1:
        raise SystemExit("Marks not found")
    file.write_text(text, encoding="utf-8", newline="\n")


def main():
    global DRUM_ANCHOR_LUFS
    parts = argparse.ArgumentParser(description="Write the bundled kits")
    parts.add_argument("--measurement", help="TSV from test_LoopKits (LUMIVIZ_KIT_LEVEL_FILE)")
    parts.add_argument("--folder", default=str(FOLDER), help="where the .lvkit files go (for a copy)")
    args = parts.parse_args()
    if args.measurement:
        loudness_level, kicks = read_measurement(args.measurement)
        if DRUM_ANCHOR_LUFS is None:
            DRUM_ANCHOR_LUFS = round(statistics.median(kicks), 2)
        LEVELS.clear()
        LEVELS.update(loudness_level)
        write_tables(LEVELS, DRUM_ANCHOR_LUFS)
    kits = build_kits()
    folder = pathlib.Path(args.folder)
    for name, data in kits.items():
        for r in data["roles"]:
            if (name, r["role"]) in NOTES:
                r["note"] = NOTES[(name, r["role"])]
                r["length"] = 400
            if (name, r["role"]) in LENGTHS:
                r["length"] = LENGTHS[(name, r["role"])]
        (folder / f"{name}.lvkit").write_text(json.dumps(data, indent=4) + "\n", encoding="utf-8", newline="\n")
    missing = sorted({k for d in kits.values() for k in (r.get("instrument") or r["sound"] for r in d["roles"])} - set(LEVELS))
    print(len(kits), "kits; anchor", DRUM_ANCHOR_LUFS, "LUFS;", "without measurement:", ", ".join(missing) if missing else "none")
    for name, role, missing_db in TRUNCATED:
        print(f"  capped: {name}, {role} — short by {missing_db:.1f} dB")
    print(len(TRUNCATED), "roles capped")
    if UNMEASURED:
        print("provisionally 0.8 (sounds without measurement):", ", ".join(UNMEASURED))


if __name__ == "__main__":
    main()
