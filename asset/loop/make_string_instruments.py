"""Stellt die mitgelieferten Saiteninstrumente auf die Saiten aus Stufe 23 um
(S133, Entscheid Patrik S-G1 a: alle acht umstellen, die alten als "old"
behalten; docs/audio/Saiten_Konzept.md §5l).

    python asset/loop/make_string_instruments.py

Je Instrument in `UMSTELLUNG`:

- `<name>_old.lvinst` ist die Fassung davor, mit "(old)" im Titel. Sie wird nur
  beim ersten Lauf aus der heutigen Datei angelegt und danach nie wieder
  geschrieben.
- `<name>.lvinst` entsteht immer aus `<name>_old.lvinst`: dazu die Tuning
  (`strings`), und jede Schicht *Plucked string* bekommt das Verfahren und die
  Regler aus der Tabelle; die anderen Schichten bleiben. `level` wird mit dem
  Faktor `pegel` angeglichen, damit die Spur im Loop so laut bleibt wie vorher
  (gemessen an den Hoerproben, +-1 dB).

Dazu sechs neue (S-G3 a): Jazz Guitar, Finger Bass, Ukulele, Drop D Guitar,
Pizzicato Violin, Piezo Guitar — gebaut aus `make_examples.schicht`, Werte in
`NEU`.

Seit S136 (Stufe 24f, S-W16 a bis S-W21 a) schreibt es die Instrumente mit Tuning in
Fassung 11 mit den Vorgaben fuer Strum und *Playing* (`SPREAD_MS`, `MUTE`) und gibt zum
Schluss jedem Muster der mitgelieferten Loops mit einem Saiteninstrument dessen Strum
(`strum_in_loops`).

**Reihenfolge:** zuerst `make_string_loops.py` und `make_articulation_loops.py` (die
Beispiel-Loops, aus denen die Genres gezaehlt werden), dann dieses Skript.

Zwei Laeufe ergeben dieselben Dateien. **Wer `make_examples.py` oder
`make_genres.py` neu laufen laesst, laesst danach dieses Skript laufen** —
jene schreiben die acht als Classic.

Die Werte je Instrument sind von Claude gesetzt, nicht gemessen (die Korpusse
dagegen sind belegt, §6/§6b); der Kontrabass hat noch keinen Korpus und
spielt ohne Body mit der Mensur der Vorlage Bass 4.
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


# Name -> (Tuning oder None, was jede Saiten-Schicht bekommt, Faktor fuer `level`)
# und, wo noetig, was eine andere Schicht bekommt (nach ihrem Namen): `ANDERE`
CONVERSION = {
    "guitar": (GUITAR, dict(stringModel="extendedKS", body="parlor", bodyAmount=0.6), 1.0),
    "nylon_guitar": (NYLON, dict(stringModel="extendedKS", body="classical", bodyAmount=0.6, pluck=0.35,
                                 pluckPosition=0.18, highDamping=0.5, stiffness=0.05), 0.851),
    "clean_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=2.5,
                                   pickupNeck=pickup("singleCoil", 160), pickupBridge=pickup("singleCoil", 41),
                                   pickupSelect="both", cable=500), 0.569),
    # an der Grenze `level` 1,0 waere es rund 3,7 dB leiser als vorher (Ring time, Pluck, Both und
    # Extended KS aendern daran nichts — S133 gemessen); S-G2 a: die Schicht Thud von 0,4 auf 0,6
    "muted_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=0.25, highDamping=0.8,
                                   pickupNeck=pickup("none", 160), pickupBridge=pickup("singleCoil", 41),
                                   pickupSelect="bridge", cable=500), 1.25),
    "overdrive_guitar": (GUITAR, dict(stringModel="waveguide", body="none", ringTime=4.0,
                                       pickupNeck=pickup("none", 160), pickupBridge=pickup("humbucker", 41),
                                       pickupSelect="bridge", cable=500), 1.135),
    "upright_bass": (BASS4, dict(stringModel="extendedKS", body="none", pluck=0.3, pluckPosition=0.25, ringTime=2.0,
                                 highDamping=0.6), 1.122),
    # Pegel 1,25 statt 1,349: so bleibt A4 unter der Spitze 0,75, die jedes mitgelieferte Instrument
    # einhaelt (test_LoopInstrument); die Spur ist dafuer rund 0,5 dB leiser als vorher
    "slap_bass": (BASS4, dict(stringModel="waveguide", body="none", pluck=1.0, pluckPosition=0.35, ringTime=1.2,
                              pickupNeck=pickup("none", 160), pickupBridge=pickup("singleCoil", 40),
                              pickupSelect="bridge", cable=500), 1.25),
    # ein Tasteninstrument: eine Saite je Taste, keine Tuning
    "clavinet": (None, dict(stringModel="waveguide", body="none", pluck=0.9, pluckPosition=0.1, ringTime=0.8,
                            pickupNeck=pickup("singleCoil", 120), pickupBridge=pickup("singleCoil", 30),
                            pickupSelect="both", cable=500), 1.175),
}


OTHERS = {
    "muted_guitar": {"Thud": {"level": 0.6}},  # S-G2 a (Patrik S133)
}

# --- neue Saiteninstrumente (S-G3 a, Patrik S133) ------------------------------
# Name -> (Titel, Tuning, Saite, Huelle der Schicht, level). Der Pegel ist so gestellt, dass die Spur
# auf einem Muster so laut ist wie die eines vergleichbaren mitgelieferten Instruments (gemessen S133):
# Jazz und Piezo wie die Nylon, Drop D wie die Overdrive, Ukulele wie die Guitar. Finger Bass (wie der
# Upright, mit dessen Sinus-Schicht) und Pizzicato Violin (wie die Guitar) erreichen ihren Bezug an der
# Grenze 1,0 nicht: −2,6 dB und −4,6 dB — so belassen (S-G4 a, Patrik S133), nachgestellt nach Gehoer
# an den Beispiel-Loops (§5l).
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


# --- Spielweisen, Stufe 24f (S136; docs/audio/Saiten_Konzept.md S-W16 a bis S-W20 a, §6c) -----------
# Spread = 8 ms x Saitenabstand am Anschlagort / 11,17 mm (Freire 2018 an der Yamaha CG182S), je
# Bauart; welche Bauart je Instrument gilt, hat Claude nach Koerper und Tonabnehmern zugeordnet.
SPREAD_MS = {
    "nylon_guitar": 8.0,                                    # Klassik
    "guitar": 7.5, "piezo_guitar": 7.5,                     # Steelstring (Martin)
    "clean_guitar": 7.0, "muted_guitar": 7.0,               # Strat, 2-Punkt-Tremolo (S-W20 a)
    "overdrive_guitar": 7.0, "drop_d_guitar": 7.0,          # Les Paul
    "jazz_guitar": 7.0,                                     # Archtop
    "finger_bass": 12.5, "slap_bass": 12.5,                 # E-Bass
    "upright_bass": 17.5,                                   # Kontrabass (Blog, S-W19 a)
    "ukulele": 9.5,                                         # Konzert
    "pizzicato_violin": 7.0,                                # Violine (Forum, S-W19 a)
}
# Mute: die Baesse nach IDMT-SMT-Bass (S-W17 a; der Upright uebertragen), sonst die Vorgabe
MUTE = {"finger_bass": 0.37, "slap_bass": 0.37, "upright_bass": 0.37}
# die Vorgaben des Programms (include/loop/Instrument.hpp, Spielweise.hpp) — S-W11 a: immer schreiben;
# seit S136 (Stufe 25c, Fassung 12) dazu Slide time und Legato level (S-L10 a, S-L11 a)
PLAYING = {"upLevel": 1.0, "mute": 0.6, "tapLevel": 0.75, "touch": 0.3, "slideTime": 20.0, "legatoLevel": 0.38}
STRUM = {"spread": 8.0, "hand": "halfBeat"}
# ohne Buende (S-L9 a): ein Slide gleitet stetig
FRETLESS = ("upright_bass", "pizzicato_violin")
# die Beispiele der Spielweisen (S-W22 a, `make_articulation_loops.py`) setzen ihr Strum selbst
OWN_STRUM = ("strum_demo", "palm_mute_demo", "harmonics_demo", "tapping_demo")


def articulations(name, data):
    """Fassung 12: `strum` und `fretless` unter `strings`, `playing` an jeder Saite Extended KS /
    Waveguide, `inALegato` an jeder anderen Schicht."""
    data["version"] = max(12, int(data.get("version", 1)))
    if "strings" in data:
        data["strings"] = dict(data["strings"], strum=dict(STRUM, spread=SPREAD_MS[name]), fretless=name in FRETLESS)
    for layer in data["layers"]:
        if layer.get("waveform") == "string" and layer.get("stringModel") in ("extendedKS", "waveguide"):
            layer["playing"] = dict(PLAYING, mute=MUTE.get(name, PLAYING["mute"]))
        else:
            # seit S137 (Stufe 25c-4, S-L12 a): jede andere Schicht spielt im Legato ihre Note
            layer["inALegato"] = layer.get("inALegato", "ownNote")
    return data


def strum_in_loops():
    """S-W21 a: jedes Muster eines mitgelieferten Loops mit Saiteninstrument bekommt dessen Vorgaben
    (String choice und Strum) wie ein neues Muster im Programm (`uebernimmVorgaben`); der Loop dann in
    Fassung 9. Mitgeliefert ist, was `asset/Asset.cmake` nennt: `*_demo`, `genres/`, `vergleich/`."""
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
        # wie Upright und Slap Bass: eine Sinus-Schicht unter der Saite — die des Upright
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
            articulations(name, fresh)  # das Clavinet hat keine Tuning: es bleibt in Fassung 10
        write(INSTRUMENTS / f"{name}.lvinst", complete(name, fresh, genres))
        print(f"{name}: level {old.get('level', 1.0)} -> {fresh['level']}")
    for name, (title, tuning, string_index, envelope_curve, level) in NEW_INSTRUMENTS.items():
        data = articulations(name, build_new(name, title, tuning, string_index, envelope_curve, level))
        write(INSTRUMENTS / f"{name}.lvinst", complete(name, data, genres))
        print(f"{name}: new, level {level}")
    strum_in_loops()


if __name__ == "__main__":
    main()
