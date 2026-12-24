"""Switches the bundled string instruments to the strings from stage 23
(S133, decision Patrik S-G1 a: switch all eight, keep the old ones as "old";
docs/audio/Saiten_Konzept.md §5l).

    python asset/loop/make_string_instruments.py

Per instrument in `CONVERSION`:

- `<name>_old.lvinst` is the version before, with "(old)" in the title. It is created
  only on the first run from the file of that day and never written
  again.
- `<name>.lvinst` is always made from `<name>_old.lvinst`: with the tuning
  (`strings`) added, and every layer *Plucked string* gets the method and the
  controls from the table; the other layers stay. `level` is matched with the
  factor `loudness_level`, so that the track in the loop stays as loud as before
  (measured on the audio probes, +-1 dB).

Plus six new ones (S-G3 a): Jazz Guitar, Finger Bass, Ukulele, Drop D Guitar,
Pizzicato Violin, Piezo Guitar — built from `make_examples.layer`, values in
`NEW_INSTRUMENTS`.

Since S136 (stage 24f, S-W16 a to S-W21 a) it writes the instruments with a tuning in
version 11 with the defaults for Strum and *Playing* (`SPREAD_MS`, `MUTE`) and at the
end gives every pattern of the bundled loops that has a string instrument that instrument's Strum
(`strum_in_loops`).

**Order:** first `make_string_loops.py` and `make_articulation_loops.py` (the
example loops from which the genres are counted), then this script.

Two runs give the same files. **Whoever runs `make_examples.py` or
`make_genres.py` again runs this script afterwards** —
those write the eight as Classic.

The values per instrument were set by Claude, not measured (the bodies, by
contrast, are sourced, §6/§6b); the double bass has no body yet and
plays without Body with the scale length of the preset Bass 4.
"""

import copy
import json

from instrument_catalog import HERE, complete, genres_from_loops
from make_examples import als_text, instrument, layer

INSTRUMENTS = HERE / "instruments"

GUITAR = {"open": [40, 45, 50, 55, 59, 64], "capo": 0, "stringChoice": "perChord", "scale": 648}
NYLON = dict(GUITAR, scale=650)
BASS4 = {"open": [28, 33, 38, 43], "capo": 0, "stringChoice": "perChord", "scale": 864}


def pickup(art, mm):
    return {"type": art, "position": mm}


# Name -> (tuning or None, what every string layer gets, factor for `level`)
# and, where needed, what another layer gets (by its name): `OTHERS`
CONVERSION = {
    "guitar": (GUITAR, dict(stringModel="extendedKS", body="parlor", bodyAmount=0.6), 1.0),
    "nylon_guitar": (NYLON, dict(stringModel="extendedKS", body="classical", bodyAmount=0.6, pluck=0.35,
                                 pluckPosition=0.18, highDamping=0.5, stiffness=0.05), 0.851),
    "clean_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=2.5,
                                   pickupNeck=pickup("singleCoil", 160), pickupBridge=pickup("singleCoil", 41),
                                   pickupSelect="both", cable=500), 0.569),
    # at the limit `level` 1.0 it would be about 3.7 dB softer than before (Ring time, Pluck, Both and
    # Extended KS change nothing about that — measured S133); S-G2 a: the layer Thud from 0.4 to 0.6
    "muted_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=0.25, highDamping=0.8,
                                   pickupNeck=pickup("none", 160), pickupBridge=pickup("singleCoil", 41),
                                   pickupSelect="bridge", cable=500), 1.25),
    "overdrive_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=4.0,
                                       pickupNeck=pickup("none", 160), pickupBridge=pickup("humbucker", 41),
                                       pickupSelect="bridge", cable=500), 1.135),
    "upright_bass": (BASS4, dict(stringModel="extendedKS", body="none", pluck=0.3, pluckPosition=0.25, ringTime=2.0,
                                 highDamping=0.6), 1.122),
    # Level 1.25 instead of 1.349: this keeps A4 below the peak 0.75 that every bundled instrument
    # respects (test_LoopInstrument); in return the track is about 0.5 dB softer than before
    "slap_bass": (BASS4, dict(stringModel="waveguide", body="none", pluck=1.0, pluckPosition=0.35, ringTime=1.2,
                              pickupNeck=pickup("none", 160), pickupBridge=pickup("singleCoil", 40),
                              pickupSelect="bridge", cable=500), 1.25),
    # a keyboard instrument: one string per key, no tuning
    "clavinet": (None, dict(stringModel="waveguide", body="none", pluck=0.9, pluckPosition=0.1, ringTime=0.8,
                            pickupNeck=pickup("singleCoil", 120), pickupBridge=pickup("singleCoil", 30),
                            pickupSelect="both", cable=500), 1.175),
}


OTHERS = {
    "muted_guitar": {"Thud": {"level": 0.6}},  # S-G2 a (Patrik S133)
}

# --- new string instruments (S-G3 a, Patrik S133) -----------------------------
# Name -> (title, tuning, string, envelope of the layer, level). The level is set so that the track
# on a pattern is as loud as that of a comparable bundled instrument (measured S133):
# Jazz and Piezo like the Nylon, Drop D like the Overdrive, Ukulele like the Guitar. Finger Bass (like the
# Upright, with its sine layer) and Pizzicato Violin (like the Guitar) do not reach their reference at the
# limit 1.0: −2.6 dB and −4.6 dB — left as they are (S-G4 a, Patrik S133), to be readjusted by ear
# on the example loops (§5l).
UKULELE = {"open": [67, 60, 64, 69], "capo": 0, "stringChoice": "perChord", "scale": 381}
VIOLIN = {"open": [55, 62, 69, 76], "capo": 0, "stringChoice": "perChord", "scale": 327}
DROP_D = dict(GUITAR, open=[38, 45, 50, 55, 59, 64])

NEW_INSTRUMENTS = {
    "jazz_guitar": ("Jazz Guitar", GUITAR,
                    dict(stringModel="waveguide", body="none", pluck=0.45, pluckPosition=0.2, ringTime=2.5,
                         highDamping=0.55, pickupNeck=pickup("humbucker", 160), pickupBridge=pickup("none", 41),
                         pickupSelect="neck", cable=700),
                    dict(attack=2, release=150), 0.51),
    "finger_bass": ("Finger Bass", BASS4,
                    dict(stringModel="waveguide", body="none", pluck=0.4, pluckPosition=0.2, ringTime=2.0,
                         highDamping=0.5, pickupNeck=pickup("singleCoil", 150), pickupBridge=pickup("singleCoil", 40),
                         pickupSelect="both", cable=500),
                    dict(attack=2, release=80), 1.0),
    "ukulele": ("Ukulele", UKULELE,
                dict(stringModel="extendedKS", body="none", pluck=0.4, pluckPosition=0.25, ringTime=1.2,
                     highDamping=0.4, stiffness=0.05),
                dict(attack=2, release=100), 0.878),
    "drop_d_guitar": ("Drop D Guitar", DROP_D,
                      dict(stringModel="waveguide", body="none", ringTime=4.0, pickupNeck=pickup("none", 160),
                           pickupBridge=pickup("humbucker", 41), pickupSelect="bridge", cable=500, drive=0.6),
                      dict(attack=2, release=120), 0.795),
    "pizzicato_violin": ("Pizzicato Violin", VIOLIN,
                         dict(stringModel="extendedKS", body="none", pluck=0.5, pluckPosition=0.3, ringTime=0.8,
                              highDamping=0.6),
                         dict(attack=1, release=80), 1.0),
    "piezo_guitar": ("Piezo Guitar", GUITAR,
                     dict(stringModel="waveguide", body="none", pluck=0.5, ringTime=3.0,
                          pickupNeck=pickup("none", 160), pickupBridge=pickup("piezo", 0), pickupSelect="bridge",
                          cable=500),
                     dict(attack=2, release=120), 0.505),
}


# --- Articulations, stage 24f (S136; docs/audio/Saiten_Konzept.md S-W16 a to S-W20 a, §6c) ----------
# Spread = 8 ms x string spacing at the pluck point / 11.17 mm (Freire 2018 on the Yamaha CG182S), per
# construction; Claude assigned which construction applies per instrument, by body and pickups.
SPREAD_MS = {
    "nylon_guitar": 8.0,                                    # Classical
    "guitar": 7.5, "piezo_guitar": 7.5,                     # Steel string (Martin)
    "clean_guitar": 7.0, "muted_guitar": 7.0,               # Strat, 2-point tremolo (S-W20 a)
    "overdrive_guitar": 7.0, "drop_d_guitar": 7.0,          # Les Paul
    "jazz_guitar": 7.0,                                     # Archtop
    "finger_bass": 12.5, "slap_bass": 12.5,                 # E-Bass
    "upright_bass": 17.5,                                   # Double bass (blog, S-W19 a)
    "ukulele": 9.5,                                         # Concert
    "pizzicato_violin": 7.0,                                # Violine (Forum, S-W19 a)
}
# Mute: the basses after IDMT-SMT-Bass (S-W17 a; transferred for the Upright), otherwise the default
MUTE = {"finger_bass": 0.37, "slap_bass": 0.37, "upright_bass": 0.37}
# the defaults of the program (include/loop/Instrument.hpp, Articulation.hpp) — S-W11 a: always write;
# since S136 (stage 25c, version 12) also Slide time and Legato level (S-L10 a, S-L11 a)
PLAYING = {"upLevel": 1.0, "mute": 0.6, "tapLevel": 0.75, "touch": 0.3, "slideTime": 20.0, "legatoLevel": 0.38}
STRUM = {"spread": 8.0, "hand": "halfBeat"}
# without frets (S-L9 a): a slide glides continuously
FRETLESS = ("upright_bass", "pizzicato_violin")
# the examples of the articulations (S-W22 a, `make_articulation_loops.py`) set their Strum themselves
OWN_STRUM = ("strum_demo", "palm_mute_demo", "harmonics_demo", "tapping_demo")


def articulations(name, data):
    """Version 12: `strum` and `fretless` under `strings`, `playing` on every string Extended KS /
    Waveguide, `inALegato` on every other layer."""
    data["version"] = max(12, int(data.get("version", 1)))
    if "strings" in data:
        data["strings"] = dict(data["strings"], strum=dict(STRUM, spread=SPREAD_MS[name]), fretless=name in FRETLESS)
    for layer in data["layers"]:
        if layer.get("waveform") == "string" and layer.get("stringModel") in ("extendedKS", "waveguide"):
            layer["playing"] = dict(PLAYING, mute=MUTE.get(name, PLAYING["mute"]))
        else:
            # since S137 (stage 25c-4, S-L12 a): every other layer plays its note in legato
            layer["inALegato"] = layer.get("inALegato", "ownNote")
    return data


def strum_in_loops():
    """S-W21 a: every pattern of a bundled loop with a string instrument gets that instrument's defaults
    (String choice and Strum) like a new pattern in the program (`applyDefaults`); the loop is then
    version 9. Bundled is what `asset/Asset.cmake` names: `*_demo`, `genres/`, `vergleich/`."""
    defaults = {}
    for file in INSTRUMENTS.glob("*.lvinst"):
        strings = read_in(file).get("strings")
        if strings and "strum" in strings:
            defaults[file.stem] = (strings.get("stringChoice", "perChord"), strings["strum"])
    files = (sorted(HERE.glob("*_demo.lvloop")) + sorted((HERE / "genres").glob("*.lvloop"))
               + sorted((HERE / "vergleich").glob("*.lvloop")))
    count = 0
    for file in files:
        if file.stem in OWN_STRUM:
            continue
        loop = read_in(file)
        changed = False
        for pattern in loop.get("patterns", []):
            default_value = defaults.get(pattern.get("instrument")) if pattern.get("kind") == "instrument" else None
            if default_value is not None:
                pattern["stringChoice"], pattern["strum"] = default_value[0], copy.deepcopy(default_value[1])
                changed = True
        if changed:
            loop["version"] = max(9, int(loop.get("version", 2)))
            write(file, loop)
            count += 1
    print(count, "loops with strum of the instruments")


def build_new(name, title, tuning, string_index, envelope_curve, level):
    layers = [layer("String", "string", **envelope_curve)]
    layers[0].update(copy.deepcopy(string_index))
    if name == "finger_bass":
        # like Upright and Slap Bass: a sine layer below the string — that of the Upright
        upright = read_in(INSTRUMENTS / "upright_bass_old.lvinst")
        layers.append(copy.deepcopy([s for s in upright["layers"] if s.get("waveform") == "sine"][0]))
    data = instrument(title, level, *layers)
    data["version"] = 10
    data["strings"] = tuning
    return data


def read_in(file_path):
    return json.loads(file_path.read_text(encoding="utf-8"))


def write(file_path, data):
    file_path.write_text(als_text(data), encoding="utf-8", newline="\n")


def main():
    genres = genres_from_loops()
    for name, (tuning, string_index, loudness_level) in CONVERSION.items():
        old_path = INSTRUMENTS / f"{name}_old.lvinst"
        if not old_path.exists():
            old = read_in(INSTRUMENTS / f"{name}.lvinst")
            old["title"] = old["title"] + " (old)"
            write(old_path, complete(f"{name}_old", old, genres))
        old = read_in(old_path)
        fresh = copy.deepcopy(old)
        fresh["title"] = old["title"].removesuffix(" (old)")
        fresh["version"] = max(10, int(old.get("version", 1)))
        fresh["level"] = round(min(1.0, old.get("level", 1.0) * loudness_level), 3)
        if tuning is not None:
            fresh["strings"] = tuning
        for layer in fresh["layers"]:
            if layer.get("waveform") == "string":
                layer.update(copy.deepcopy(string_index))
            elif layer.get("name") in OTHERS.get(name, {}):
                layer.update(copy.deepcopy(OTHERS[name][layer["name"]]))
        if tuning is not None:
            articulations(name, fresh)  # the clavinet has no tuning: it stays in version 10
        write(INSTRUMENTS / f"{name}.lvinst", complete(name, fresh, genres))
        print(f"{name}: level {old.get('level', 1.0)} -> {fresh['level']}")
    for name, (title, tuning, string_index, envelope_curve, level) in NEW_INSTRUMENTS.items():
        data = articulations(name, build_new(name, title, tuning, string_index, envelope_curve, level))
        write(INSTRUMENTS / f"{name}.lvinst", complete(name, data, genres))
        print(f"{name}: new, level {level}")
    strum_in_loops()


if __name__ == "__main__":
    main()
