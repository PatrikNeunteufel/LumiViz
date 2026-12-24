"""Das mitgelieferte Beispiel des Kerns `membrane` (S179, Stufe 34h; docs/audio/Instrumente_IC_Konzept.md 34h-6, IK2-8 a:
„je Klasse ein Beispiel <name>_demo“; TM2 a, TM3 a).

    python asset/loop/make_membrane_loops.py
    python asset/loop/instrument_levels.py --loops
    python asset/loop/instrument_catalog.py

Schreibt `asset/loop/modelled_instruments/membrane_demo.lvloop` (seit S182 dort, IL3 a): acht Takte, 100 bpm. Ein Drum-Muster mit dem Kit `modelled_drums` (TM3 a):
Bassdrum, Snare, Cross-Stick (*rim*), Randschlag (*snare 2*), Low tom, Conga, Bongo — dazu ein Wirbel der Snare als
eigene Spur (`coreTracks` roll 1 ueber 750 ms; die Spielweise einer Spur, TM2 a). Die Pauke spielt C3 und G3 als
Instrument (ihr Umfang C3–G3), die Tabla als Instrument mit wechselnder Staerke (TM1 a: die Stufe ist die Lautstaerke in
dB). Die zweite Haelfte nimmt die Haende dazu. Selbst gesetzt, kein fremdes Werk.

Die Lautstaerken sind fuer den Pegel der Instrumente auf dem Bezug gesetzt (`instrument_pegel.PEGEL`: alt = neu) und fuer
die Volumes des Kits (`kits/make_kits.py`). Kein mitgelieferter Loop wird auf die neuen Instrumente umgestellt (IK2-8 a).
Kein Zufall: zwei Laeufe ergeben dieselbe Datei.
"""

from pathlib import Path

from loop_volume import loudness
from make_examples import BAR, als_text, loop, pattern

HERE = Path(__file__).resolve().parent
KIT = HERE / "kits" / "modelled_drums.lvkit"


def kit_roles():
    """Rolle -> Eintrag des Kits (Instrument, Note, Laenge, Spielweise, Volume, Pan), aus der geschriebenen Datei."""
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
    """schlaege: {Schritt im Takt: Staerke} oder {(Takt, Schritt): Staerke}."""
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
    # C3 und G3 auf der Eins und der Drei, am Ende ein kleiner Wirbel aus Achteln
    notes = []
    for bar in range(4):
        notes += [(bar * BAR, 8, 48, 0.9), (bar * BAR + 8, 8, 55, 0.7)]
    notes[-1] = (3 * BAR + 8, 2, 55, 0.6)
    notes += [(3 * BAR + 10, 2, 55, 0.7), (3 * BAR + 12, 2, 55, 0.8), (3 * BAR + 14, 2, 48, 1.0)]
    return pattern("Timpani", "timpani", notes, loudness=0.7, pan=-0.2)


def tabla():
    # ein Theka-Gefuehl in Sechzehnteln, die Staerke wechselt (TM1 a)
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
