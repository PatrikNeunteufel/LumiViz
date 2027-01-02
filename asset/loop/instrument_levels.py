"""Levels of the bundled instruments (S139, stage 27c; docs/audio/Loop_Konzept.md §4n,
Patrik's decisions LL2 a, LL6 a, LL7 a, LL8 a).

Every bundled instrument except the drums (kind `drums` — they come with the kits,
stage 27d) is to measure equally loud with the standard probe (`loop/Level.hpp`): `REFERENCE_LUFS`,
short-term maximum at loop 1. The same value stands as `kInstrumentReferenceLufs` in the program;
`test_LoopLevel.cpp` compares the two.

`LEVELS` holds `(old, new)` per instrument: `old` is the `level` with which the scripts build it
and with which the bundled loops are mixed; `fresh` brings it to the reference.
`instrument_catalog.complete` sets `fresh` — so it stays, even when a script writes the instrument
anew. The file keeps its version: the program reads `level` up to +24 dB in every
version, and a version 13 would claim fields that a file built by a script does not
carry (the program itself always writes 13).

Procedure — whoever changes the sound of an instrument measures anew:

1. measure (from the project root, Release clang):
       LUMIVIZ_LEVEL_FILE=<file.tsv> LumiViz.ReferenceTests --test-case="Loop level: measurement*"
2. ``python asset/loop/instrument_levels.py --measurement <file.tsv>``
   computes ``new = level today * 10^((REFERENCE_LUFS - measured) / 20)``, writes `LEVELS` in here
   and all instruments anew (through `instrument_catalog.main`).
3. ``python asset/loop/instrument_levels.py --loops``
   adjusts every bundled loop that is not adjusted yet (version below 11): per
   instrument pattern ``volume * old / new``; whatever would exceed 1 goes into the fader of the channel
   (`gain` in dB, LL8 a). The loop then sounds as loud as before. A loop script that is run
   again writes a version below 11 — after that run (3) again.

**A new instrument** (S157, `grand_piano`): `--measurement` enters it as `(level before the measurement, new)` —
right for loops that are already mixed with the old level. If its loops are written for the reference (the
rule for every new instrument), set `old = new` by hand afterwards, otherwise (3) makes them quieter by the whole
difference (S157: 12.4 dB).

Runs that write first in a copy: ``--root <copy of asset/loop>``.
"""

import argparse
import json
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

REFERENCE_LUFS = -13.4
LEVEL_MAX = 10 ** (24 / 20)  # +24 dB, `kInstrumentLoudnessMax`

# --- LEVELS: written by --measurement; name: (old, new) ---
LEVELS = {
    "accordion": (0.8904, 0.8904),  # S192 (34j-8): new, -12.392 LUFS at 1.0 -> 0.8904 (old = new, the loops written for
                                    # the reference)
    "acid_bass": (1.0, 2.423),
    "alien_choir": (0.6, 0.4009),
    "sampled_alto_flute": (0.85, 0.4644),
    "sampled_alto_sax": (0.85, 0.5215),
    "angel_harp": (0.75, 0.5827),
    "bass": (1.0, 1.4082),
    "bass_808": (0.8, 0.5325),
    "bass_drum": (4.0235, 4.0235),  # S179 (34h): new, kit drum at the reference like every core instrument (old = new)
    "bell": (0.7, 0.5021),
    "bongo": (4.5714, 4.5714),  # S179 (34h): new, the loops written for the reference (old = new)
    "brass": (0.7, 0.6164),
    "broken_radio": (0.45, 0.3341),
    "cascade": (0.6, 0.5748),
    "cello": (2.9717, 2.9717),  # S323 (36-10b): new, -22.860 LUFS at 1.0 -> 2.9717 (old = new)
    "cello_section": (2.2733, 2.2733),  # S323 (36-10c): new, -20.533 LUFS at 1.0 -> 2.2733 (old = new)
    "celesta": (1.4287, 1.4287),  # S187 (HS-3 a, hammer after Kartofelev & Stulov 2014): -13.201 LUFS at 1.4618 ->
                                  # 1.4287 (old = new); S178 (34g): new, the loops written for the reference
    "chord_stab": (1.0, 2.5293),
    "classical_guitar_6d": (0.1783, 0.1783),  # S262 (GS-4-1 a): new, 1.579 LUFS at 1.0 -> 0.1783 (old = new, the loop
                                              # comes written for the reference)
    "classical_guitar": (0.1829, 0.1829),  # S244 (34k-10): -14.681 LUFS at 0.1578 -> 0.1829 (the velocity level now
                                           # also acts on the core with a string set; old = new); S244 (34k-9-4): new,
                                           # 1.0 -> 0.1578
    "clave": (0.49, 1.012),
    "clavinet": (0.705, 1.1452),
    "clavinet_modal": (0.0951, 0.0951),  # S185 (LV1 a): old = new, the loops are written for the reference; S183 (LP2
                                         # b, CL1 a): diameter per key, pickup with d²: +1.449 LUFS at 0.5258 -> 0.0951;
                                         # S181: -7.817 LUFS at 1.0 -> 0.5258
    "clavinet_old": (0.6, 0.9427),
    "clean_guitar": (0.398, 1.387),
    "clean_guitar_old": (0.7, 2.2392),
    "concert_harp": (5.6481, 5.6481),  # S244 (34k-9-4): new, -28.438 LUFS at 1.0 -> 5.6481 (old = new, the loops come
                                       # with 34k-10 written for the reference)
    "conga": (5.3549, 5.3549),  # S179 (34h): new, the loops written for the reference (old = new)
    "cowbell": (0.64, 1.0833),
    "drop_d_guitar": (0.795, 0.4987),
    "dulcimer": (0.9, 1.0063),
    "electric_grand_piano": (2.6044, 2.6044),  # S187 (HS-3 a, hammer after Kartofelev & Stulov 2014): -13.730 LUFS at
                                               # 2.5073 -> 2.6044 (old = new); S181 (34i): new, -21.384 LUFS at 1.0 ->
                                               # 2.5073 (old = new, the loops written for the reference)
    "female_choir": (0.8, 0.5392),
    "fifth_pad": (0.55, 0.5772),
    "finger_bass": (1.0, 1.1852),
    "synth_flute": (0.8, 0.5298),
    "ghost": (0.7, 0.4897),
    "glockenspiel": (0.6842, 0.6842),  # S178 (34g): new, the loops written for the reference (old = new)
    "grand_piano": (4.8098, 4.8098),  # S310 (31i-6, curves of the search from MIDI 51 on): -13.561 LUFS at 4.7215 ->
                                      # 4.8098 (old = new);
                                      # S225 (VB1 a, pre-roll of the soundboard response): -13.834 LUFS at 4.4916 ->
                                      # 4.7215 (old = new); S187 (HS-3 a, hammer after Kartofelev & Stulov 2014):
                                      # -13.897 LUFS at 4.2418 -> 4.4916 (old = new); S160 (HU4-1 a, soundboard with c =
                                      # 4.5): -13.833 LUFS at 4.0355 -> 4.2418; the loops are written for the reference,
                                      # hence old = new (S159: 4.1788 -> 4.0355)
    "grand_piano_glass": (8.1485, 8.1485),  # S310 (31i-6, curves of the search from MIDI 51 on): -14.341 LUFS at 7.3119 ->
                                            # 8.1485 (old = new);
                                            # S302 (31h-1): new, -17.199 LUFS at 4.7215 -> 7.3119 (old = new)
    "grand_piano_glass_thin": (4.5054, 4.5054),  # S310 (31i-6, curves of the search from MIDI 51 on): -14.335 LUFS at 4.0456 ->
                                                 # 4.5054 (old = new);
                                                 # S302 (31h-1): new, -12.058 LUFS at 4.7215 -> 4.0456 (old = new)
    "growl_bass": (0.55, 0.3081),
    "guitar": (1.0, 2.0941),
    "guitar_old": (1.0, 2.2333),
    "harmonica": (1.0457, 1.0457),  # S192 (34j-8): new, -13.788 LUFS at 1.0 -> 1.0457 (old = new, the loops written for
                                    # the reference)
    "harmonium": (0.7348, 0.7348),  # S192 (34j-8): new, -10.723 LUFS at 1.0 -> 0.7348 (old = new, the loops written for
                                    # the reference)
    "harp": (0.85, 0.6098),
    "harpsichord": (1.6871, 1.6871),  # S244 (34k-9-4): new, -17.943 LUFS at 1.0 -> 1.6871 (old = new, the loops come
                                      # with 34k-10 written for the reference)
    "honky_tonk_piano": (2.4356, 2.4356),  # S187 (HS-3 a, hammer after Kartofelev & Stulov 2014): -13.861 LUFS at
                                           # 2.3097 -> 2.4356 (old = new); S181 (34i): new, -20.671 LUFS at 1.0 ->
                                           # 2.3097 (old = new, the loops written for the reference)
    "hoover": (0.45, 0.346),
    "house_organ": (1.0, 0.802),
    "house_piano": (1.0, 1.2222),
    "hum_pad": (0.85, 0.5331),
    "jazz_guitar": (0.51, 1.3465),
    "kalimba": (2.5457, 2.5457),  # S185 (LV1 a): old = new, the loops are written for the reference; S183 (LP2 b, KA1
                                  # a): pluck force instead of displacement, force at the bridge: -23.869 LUFS at 0.7627
                                  # -> 2.5457; S178 (34g): old = new
    "koto": (0.8, 0.5774),
    "lead": (1.0, 0.7343),
    "low_tom": (4.5087, 4.5087),  # S179 (34h): new, kit drum at the reference like every core instrument (old = new)
    "lute": (0.6557, 0.6557),  # S244 (34k-10): -15.408 LUFS at 0.5204 -> 0.6557 (the velocity level now also acts on
                               # the core with a string set; old = new); S244 (34k-9-4): new, 1.0 -> 0.5204
    "marimba": (0.5296, 0.5296),  # S178 (34g): new, the loops written for the reference (old = new)
    "melodica": (0.5814, 0.5814),  # S192 (34j-8): new, -8.689 LUFS at 1.0 -> 0.5814 (old = new, the loops written for
                                   # the reference)
    "muted_guitar": (1.0, 4.5798),
    "muted_guitar_old": (0.8, 2.7136),
    "nylon_guitar": (0.638, 2.1107),
    "nylon_guitar_old": (0.75, 1.8968),
    "organ": (1.0, 0.539),
    "oud": (0.4818, 0.4818),  # S260 (GS7-3-1 a, 16 frets, reference 5.991 -> 4.191): -7.662 LUFS at 0.9328 -> 0.4818
                              # (old = new); S244 (34k-10): -15.405 LUFS at 0.7405 -> 0.9328 (the velocity level now
                              # also acts on the core with a string set; old = new); S244 (34k-9-4): new, 1.0 -> 0.7405
    "overdrive_guitar": (0.568, 0.3769),
    "overdrive_guitar_old": (0.5, 0.5334),
    "piano": (1.0, 0.6294),
    "piezo_guitar": (0.505, 1.2388),
    "pizzicato_violin": (1.0, 5.559),
    "pluck": (1.0, 2.2722),
    "reed_electric_piano": (0.6153, 0.6153),  # S185 (LV1 a): old = new, the loops are written for the reference; S183
                                              # (LP2 b, WU1 a, WU2 a): reed per key, hard hammer, slot: -3.455 LUFS at
                                              # 1.9335 -> 0.6153; S178 (34g): old = new
    "reese_bass": (0.6, 0.5013),
    "reverse_swell": (0.7, 0.6194),
    "rolling_bass": (0.7, 0.9255),
    "round_bass": (0.85, 0.7313),
    "synth_sax": (0.65, 0.2874),
    "sampled_shakuhachi": (0.85, 0.8518),
    "shape_atom_bell": (0.55, 0.4807),
    "shape_bolt_pluck": (0.9, 3.8578),
    "shape_cat": (0.75, 0.7265),
    "shape_flower_flute": (0.7, 0.6216),
    "shape_gear_bass": (0.6, 0.3551),
    "shape_heart_pad": (0.55, 0.6922),
    "shape_infinity_drone": (0.5, 0.7073),
    "shape_moon_bass": (0.65, 1.0065),
    "shape_rings_choir": (0.5, 0.7216),
    "shape_smiley_keys": (0.5, 0.5651),
    "shape_star_lead": (0.5, 0.4385),
    "siren": (0.5, 0.3268),
    "slap_bass": (0.938, 0.9635),
    "slap_bass_old": (0.75, 0.8127),
    "snare_drum": (4.9619, 4.9619),  # S179 (34h): new, kit drum at the reference like every core instrument (old = new)
    "steel_drum": (0.7, 0.8557),
    "synth_strings": (1.0, 0.9377),
    "sub_bass": (1.0, 0.4745),
    "super_saw": (0.5, 0.3773),
    "synth_conga": (0.85, 1.5773),
    "synth_kalimba": (0.8, 0.9013),
    "synth_marimba": (0.85, 1.0858),
    "synth_vibraphone": (0.8, 0.6336),
    "tabla": (4.0425, 4.0425),  # S179 (34h): new, the loops written for the reference (old = new)
    "thumb_piano": (0.8, 0.3443),
    "timpani": (2.0289, 2.0289),  # S179 (34h): new, the loops written for the reference (old = new)
    "tine_electric_piano": (1.0763, 1.0763),  # S178 (34g): new, the loops written for the reference (old = new)
    "tine_piano": (0.75, 0.4932),
    "trance_lead": (0.5, 0.4769),
    "trance_pluck": (0.75, 1.8557),
    "trombone": (0.4261, 0.4261),  # S293 (34m-10g-3, algorithm version 4): -13.150 LUFS at 0.4386 -> 0.4261 (old =
                                   # new); S273 (RT1 a, filter per rate): -8.511 LUFS at 0.77 -> 0.4386; S273 (34m-9):
                                   # new, measured at 44.1 kHz still with the error of the rate, -11.130 LUFS at 1.0 ->
                                   # 0.77 (old = new)
    "alphorn": (0.5851, 0.5851),  # S293 (34m-10g-3, algorithm version 4): -14.112 LUFS at 0.5391 -> 0.5851 (old = new);
                                  # S274 (34m-9 after LR11-2 a, RT3 e): new, -8.034 LUFS at 1.0 -> 0.5391 (old = new)
    "trumpet": (0.7070, 0.7070),  # S293 (34m-10g-3, algorithm version 4): -8.188 LUFS at 1.2887 -> 0.7070 (old = new);
                                  # S273 (RT1 a, filter per rate): -10.375 LUFS at 1.8256 -> 1.2887; S273 (34m-9): new,
                                  # measured at 44.1 kHz still with the error of the rate, -18.628 LUFS at 1.0 -> 1.8256
                                  # (old = new)
    "tubular_bells": (0.7476, 0.7476),  # S178 (34g): new, the loops written for the reference (old = new)
    "ukulele": (0.878, 2.8112),
    "upright_bass": (0.954, 0.9867),
    "upright_bass_old": (0.85, 0.9781),
    "upright_piano": (1.9779, 1.9779),  # S187 (HS-3 a, hammer after Kartofelev & Stulov 2014): -13.847 LUFS at 1.8787
                                        # -> 1.9779 (old = new); S181 (34i): new, -18.877 LUFS at 1.0 -> 1.8787 (old =
                                        # new, the loops written for the reference)
    "vibraphone": (0.6094, 0.6094),  # S178 (34g): new, the loops written for the reference (old = new)
    "synth_violin": (1.0, 0.7915),
    "viola": (1.5997, 1.5997),  # S323 (36-10b): new, -17.481 LUFS at 1.0 -> 1.5997 (old = new)
    "viola_section": (1.1529, 1.1529),  # S323 (36-10c): new, -14.636 LUFS at 1.0 -> 1.1529 (old = new)
    # S326 (37-9): the core `reedPipe`, new (old = new)
    "clarinet": (0.686, 0.686),  # -12.701 LUFS at 0.7435 -> 0.686 (S326, 37-10: with the third register)
    "soprano_saxophone": (0.5117, 0.5117),  # -7.581 LUFS at 1.0 -> 0.5117
    "alto_saxophone": (0.6202, 0.6202),  # -9.250 LUFS at 1.0 -> 0.6202
    "tenor_saxophone": (0.6263, 0.6263),  # -9.336 LUFS at 1.0 -> 0.6263
    "oboe": (0.454, 0.454),  # -6.541 LUFS at 1.0 -> 0.454
    "bassoon": (0.9539, 0.9539),  # -12.990 LUFS at 1.0 -> 0.9539
    # S331 (38-9): the core `jetPipe`, new (old = new)
    "flute": (0.4754, 0.4754),  # -6.942 LUFS at 1.0 -> 0.4754
    "alto_flute": (0.4079, 0.4079),  # -5.611 LUFS at 1.0 -> 0.4079
    "shakuhachi": (0.4726, 0.4726),  # -6.890 LUFS at 1.0 -> 0.4726
    "pipe_organ": (0.3669, 0.3669),  # -4.691 LUFS at 1.0 -> 0.3669
    "violin": (1.2937, 1.2937),  # S323 (36-10b): new, -15.637 LUFS at 1.0 -> 1.2937 (old = new)
    "violin_section": (0.8186, 0.8186),  # S323 (36-10c): new, -11.661 LUFS at 1.0 -> 0.8186 (old = new)
    "vocal_chop": (0.9, 1.1367),
    "vocal_lead": (0.85, 0.5367),
    "warm_pad": (1.0, 1.3063),
    "wind_voices": (0.8, 0.526),
    "xylophone": (1.3981, 1.3981),  # S178 (34g): new, the loops written for the reference (old = new)
}
# --- End of LEVELS ---


def level(name, built):
    """The `level` of a bundled instrument: from `LEVELS`, otherwise as built."""
    entry = LEVELS.get(name)
    return entry[1] if entry else built


def revision(level_value, version):
    """The version stays as built (see above) — even above 1."""
    return version


def read_measurement(tsv):
    value_list = {}
    for row in Path(tsv).read_text(encoding="utf-8").splitlines():
        parts = row.split("\t")
        if len(parts) < 5 or parts[0] != "instrument" or parts[4] == "drums":
            continue
        value_list[parts[1]] = (float(parts[2]), float(parts[3]))  # measured, volume included
    return value_list


def write_levels(loudness_level, file=Path(__file__)):
    text = file.read_text(encoding="utf-8")
    rows = "".join(f"    {json.dumps(n)}: ({a!r}, {b!r}),\n" for n, (a, b) in sorted(loudness_level.items()))
    fresh, count = re.subn(r"(# --- LEVELS: [^\n]*\nLEVELS = \{\n).*?(\}\n# --- End of LEVELS ---)",
                          lambda m: m.group(1) + rows + m.group(2), text, flags=re.S)
    if count != 1:
        raise SystemExit("Marks of LEVELS not found")
    file.write_text(fresh, encoding="utf-8", newline="\n")


def measurement(tsv):
    measured = read_measurement(tsv)
    loudness_level = dict(LEVELS)
    for name, (lufs, volume) in sorted(measured.items()):
        old = loudness_level[name][0] if name in loudness_level else volume
        fresh = volume * 10 ** ((REFERENCE_LUFS - lufs) / 20)
        if fresh > LEVEL_MAX:
            raise SystemExit(f"{name}: would need {fresh:.2f}, more than +24 dB")
        loudness_level[name] = (old, round(fresh, 4))
    write_levels(loudness_level)
    LEVELS.clear()
    LEVELS.update(loudness_level)
    print(len(measured), "instruments measured;", sum(1 for _, n in loudness_level.values() if n > 1.0), "above 1")
    # write all instruments anew: `complete` reads LEVELS fresh from this file
    sys.path.insert(0, str(HERE))
    from instrument_catalog import main as catalog
    catalog()


def bundled_loops(root):
    # the same patterns as `lumi_asset(loop …)` in asset/Asset.cmake (S182: modelled_instruments/, …/full/)
    pattern = ("genres/*.lvloop", "vergleich/*.lvloop", "modelled_instruments/*.lvloop", "modelled_instruments/full/*.lvloop",
              "*_demo.lvloop")
    return sorted({p for m in pattern for p in root.glob(m)})


def bring_up_to_date(data):
    """Adjust one loop (see above, 3); returns how many channels got a fader."""
    factor = {name: old / fresh for name, (old, fresh) in LEVELS.items() if fresh > 0}
    needed = {}
    for m in data.get("patterns", []):
        if m.get("kind") == "instrument" and m.get("instrument") in factor:
            needed[m["name"]] = m.get("volume", 1.0) * factor[m["instrument"]]
        for lane in m.get("tracks", []):
            # S179 (34h): a drum track with an instrument at the reference (old = new, the kit drums of the core
            # membrane) needs nothing; the script cannot adjust a drum track
            if lane.get("instrument") in factor and factor[lane["instrument"]] != 1.0:
                raise SystemExit(f"Drum track with instrument {lane['instrument']}: not supported")
    fader_of = {}
    with_fader = 0
    for k in data.get("channels", []):
        names = {c["pattern"] for c in k.get("clips", [])}
        largest = max([needed.get(n, 0.0) for n in names] + [1.0])
        # rounded up to two digits, so that no volume exceeds 1
        gain = math.ceil(20 * math.log10(largest) * 100) / 100 if largest > 1.0 else 0.0
        k["gain"] = gain  # always written (version 11)
        if gain > 0.0:
            with_fader += 1
        for n in names:
            if fader_of.setdefault(n, gain) != gain:
                raise SystemExit(f"Pattern {n} in channels with different faders")
    for m in data.get("patterns", []):
        if m["name"] in needed:
            fader = 10 ** (fader_of.get(m["name"], 0.0) / 20)
            m["volume"] = min(1.0, round(needed[m["name"]] / fader, 4))
    data["version"] = 11
    return with_fader


def loops(root):
    sys.path.insert(0, str(HERE))
    from make_examples import as_text
    dragged = remaining = 0
    for file_path in bundled_loops(root):
        data = json.loads(file_path.read_text(encoding="utf-8"))
        if int(data.get("version", 1)) >= 11:
            remaining += 1
            continue
        with_fader = bring_up_to_date(data)
        file_path.write_text(as_text(data), encoding="utf-8", newline="\n")
        dragged += 1
        if with_fader:
            print(f"  {file_path.relative_to(root).as_posix()}: {with_fader} channels with fader")
    print(dragged, "loops updated,", remaining, "were already up to date")


def main():
    parts = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parts.add_argument("--measurement", help="TSV from test_LoopPegel (LUMIVIZ_LEVEL_FILE)")
    parts.add_argument("--loops", action="store_true", help="update the bundled loops")
    parts.add_argument("--root", default=str(HERE), help="folder asset/loop (or a copy)")
    args = parts.parse_args()
    if args.measurement:
        measurement(args.measurement)
    if args.loops:
        loops(Path(args.root))


if __name__ == "__main__":
    main()
