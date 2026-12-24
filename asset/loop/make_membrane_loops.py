"""The bundled example of the core `membrane` (S179, stage 34h; docs/audio/Instrumente_IC_Konzept.md 34h-6, IK2-8 a:
"one example <name>_demo per family"; TM2 a, TM3 a).

    python asset/loop/make_membrane_loops.py
    python asset/loop/instrument_levels.py --loops
    python asset/loop/instrument_catalog.py

Writes `asset/loop/modelled_instruments/membrane_demo.lvloop` (there since S182, IL3 a): eight bars, 100 bpm. A drum pattern with the kit `modelled_drums` (TM3 a):
bass drum, snare, cross-stick (*rim*), rimshot (*snare 2*), low tom, conga, bongo — plus a roll of the snare as a
track of its own (`coreTracks` roll 1 over 750 ms; the articulation of a track, TM2 a). The timpani play C3 and G3 as an
instrument (their key range C3–G3), the tabla as an instrument with changing strength (TM1 a: the velocity level is the volume in
dB). The second half adds the hands. Our own composition, no third-party work.

The volumes are set for the level of the instruments at the reference (`instrument_levels.LEVELS`: old = new) and for
the volumes of the kit (`kits/make_kits.py`). No bundled loop is switched to the new instruments (IK2-8 a).
No randomness: two runs give the same file.
"""

from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, loop, pattern

HERE = Path(__file__).resolve().parent
KIT = HERE / "kits" / "modelled_drums.lvkit"


def kit_roles():
    """Role -> entry of the kit (instrument, note, length, articulation, volume, pan), from the written file."""
    import json
    data = json.loads(KIT.read_text(encoding="utf-8"))
    return {r["role"]: r for r in data["roles"]}


def lane(name, role, kit, **different):
    r = dict(kit[role]) if role in kit else {}
    r.update(different)
    entry = {"name": name, "sound": r.get("sound", ""), "volume": r.get("volume", 1.0), "pan": r.get("pan", 0.0), "mute": False,
               "instrument": r["instrument"], "note": r.get("note", 36), "length": r.get("length", 250),
               "coreTracks": r.get("coreTracks", {}), "role": role}
    return entry


def row(beats, bars):
    """schlaege: {step in the bar: strength} or {(bar, step): strength}."""
    z = [0] * (BAR * bars)
    for bar in range(bars):
        for s, w in beats.items():
            if isinstance(s, tuple):
                if s[0] == bar:
                    z[bar * BAR + s[1]] = w
            else:
                z[bar * BAR + s] = w
    return z


def drumming(kit, with_hands):
    bars = 4
    lane_list = [
        (lane("Bass drum", "kick", kit), {0: 1.0, 7: 0.6, 8: 0.9, (3, 14): 0.7}),
        (lane("Snare", "snare", kit), {4: 1.0, 12: 1.0}),
        (lane("Cross-stick", "rim", kit), {2: 0.6, 10: 0.6, 14: 0.5}),
        (lane("Rimshot", "snare 2", kit), {(1, 12): 1.0, (3, 12): 1.0}),
        (lane("Snare roll", "snare 3", kit, instrument="snare_drum", note=38, length=750, coreTracks={"roll": 1},
              sound="", volume=kit["snare"]["volume"] * 0.7, pan=0.0), {(3, 4): 0.8}),
        (lane("Low tom", "tom 1", kit), {(1, 14): 0.8, (3, 15): 0.9}),
    ]
    if with_hands:
        lane_list += [
            (lane("Conga", "perc 1", kit), {3: 0.7, 6: 0.9, 11: 0.7, 14: 0.9}),
            (lane("Bongo", "perc 2", kit), {1: 0.6, 5: 0.5, 9: 0.6, 13: 0.5, 15: 0.7}),
        ]
    tracks = [s for s, _ in lane_list]
    rows = [row(z, bars) for _, z in lane_list]
    name = "Hands" if with_hands else "Kit"
    return {"name": name, "kind": "drumkit", "bars": bars, "tracks": tracks, "rows": rows, "kit": "modelled_drums"}


def timpani():
    # C3 and G3 on beats one and three, at the end a small roll of eighths
    notes = []
    for bar in range(4):
        notes += [(bar * BAR, 8, 48, 0.9), (bar * BAR + 8, 8, 55, 0.7)]
    notes[-1] = (3 * BAR + 8, 2, 55, 0.6)
    notes += [(3 * BAR + 10, 2, 55, 0.7), (3 * BAR + 12, 2, 55, 0.8), (3 * BAR + 14, 2, 48, 1.0)]
    return pattern("Timpani", "timpani", notes, loudness=0.7, pan=-0.2)


def tabla():
    # a theka feel in sixteenths, the strength changes (TM1 a)
    strengths = (1.0, 0.35, 0.55, 0.35, 0.8, 0.35, 0.55, 0.45)
    notes = [(bar * BAR + 2 * i, 1, 62, strengths[i]) for bar in range(4) for i in range(8)]
    return pattern("Tabla", "tabla", notes, loudness=0.6, pan=0.35)


def membrane_demo():
    kit = kit_roles()
    first, second = drumming(kit, False), drumming(kit, True)
    patterns = [first, second, timpani(), tabla()]
    channels = [("Kit", [("Kit", 0, 1), ("Hands", 4, 1)]), ("Timpani", [("Timpani", 0, 2)]), ("Tabla", [("Tabla", 4, 1)])]
    return loop("Membrane demo", "World", 100, loudness("modelled_instruments/membrane_demo", 0.3), patterns, channels)  # LV1 a


def main():
    (HERE / "modelled_instruments" / "membrane_demo.lvloop").write_text(als_text(membrane_demo()), encoding="utf-8", newline="\n")
    print("1 drum loop")


if __name__ == "__main__":
    main()
