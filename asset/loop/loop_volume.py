"""Overall volume of the loops with a core (S185; decision Patrik LV1 a).

Every loop under `modelled_instruments/` (the loops of nuances, the ensemble and the examples per family, without
`full/nocturne_demo` — NP2 a) gets the highest volume up to 1.0 at which its peak does not exceed −1 dBFS: the limiter
at the output (ceiling −0.1 dBFS, LL7 a) then does not act, and the loop sounds bit for bit as the
sound generator computes it — like every other bundled loop. The guard `Loop Peak LV1 a` in
`test_LoopValues.cpp` checks this for all bundled loops.

`VOLUMES` holds the measured volume per loop; the scripts `make_modelled_loops.py`, `make_grand_piano_loops.py`,
`make_tonebar_loops.py`, `make_membrane_loops.py`, `make_family1_loops.py` read it with `loudness()`. A loop that is not
in the table yet gets the default value of the script.

Procedure — after a change in sound of an instrument with a core, or for a new loop there:

1. measure (from the project root, Release-clang):
       LUMIVIZ_LOOP_PEAKS_FILE=<file.tsv> LumiViz.ReferenceTests --test-case="Loop peak LV1*"
2. ``python asset/loop/loop_volume.py --measurement <file.tsv>``
   computes per loop of the table ``new = min(1, volume today * 10^((TARGET - peak) / 20))``, rounded down to four digits,
   writes `VOLUMES` in here and the volume into the loop files (only this field).
3. update ``loop_werte.txt`` only in the lines of the changed loops.

`TARGET` lies 0.05 dB below the limit of the guard: two compilers do not round alike. The peak grows linearly with the
volume (it acts after the effects of the clips, `Loop::loudness`), so one measurement is enough.

Do runs that write in a copy first: ``--root <copy of asset/loop>``.
"""

import argparse
import json
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

TARGET_DBFS = -1.05
VOLUME_MAX = 1.0

# --- VOLUME: written by --measurement; loop (without .lvloop, relative to asset/loop): volume ---
VOLUMES = {
    "modelled_instruments/accordion": 1.0,
    "modelled_instruments/alphorn": 1.0,  # S274 (34m-10): peak -20.884 dBFS at 0.3
    "modelled_instruments/alphorn_demo": 1.0,  # S274 (34m-10): peak -25.338 dBFS at 0.3
    "modelled_instruments/alphorn_breath_demo": 1.0,  # S283 (A2 a): like alphorn_demo, with breathing and lip
    "modelled_instruments/bars_demo": 1.0,
    "modelled_instruments/bass_drum": 0.7543,
    "modelled_instruments/brass_demo": 1.0,  # S273 (34m-10): peak -18.37 dBFS at 0.3
    "modelled_instruments/alto_saxophone": 1.0,  # S326 (37-9): peak -13.594 dBFS at 0.3
    "modelled_instruments/bassoon": 1.0,  # S326 (37-9): peak -17.370 dBFS at 0.3
    "modelled_instruments/clarinet": 1.0,  # S326 (37-9): peak -11.610 dBFS at 0.3
    "modelled_instruments/oboe": 1.0,  # S326 (37-9): peak -22.626 dBFS at 0.3
    "modelled_instruments/soprano_saxophone": 1.0,  # S326 (37-9): peak -15.229 dBFS at 0.3
    "modelled_instruments/tenor_saxophone": 1.0,  # S326 (37-9): peak -16.372 dBFS at 0.3
    "modelled_instruments/woodwinds_demo": 1.0,  # S326 (37-9): peak -12.768 dBFS at 0.3
    "modelled_instruments/alto_flute": 1.0,  # S331 (38-9): peak -22.243 dBFS at 0.3
    "modelled_instruments/flute": 1.0,  # S331 (38-9): peak -20.689 dBFS at 0.3
    "modelled_instruments/flutes_demo": 1.0,  # S331 (38-9): peak -19.766 dBFS at 0.3
    "modelled_instruments/pipe_organ": 1.0,  # S331 (38-9): peak -19.144 dBFS at 0.3
    "modelled_instruments/shakuhachi": 1.0,  # S331 (38-9): peak -21.107 dBFS at 0.3
    "modelled_instruments/bowed_strings_demo": 0.8203,  # S323 (36-10e): peak -9.788 dBFS at 0.3
    "modelled_instruments/bongo": 0.6082,
    "modelled_instruments/cello": 0.6696,  # S323 (36-10e): peak -8.024 dBFS at 0.3
    "modelled_instruments/cello_section": 1.0,  # S323 (36-10e): peak -13.738 dBFS at 0.3
    "modelled_instruments/celesta": 1.0,
    "modelled_instruments/classical_guitar": 1.0,
    "modelled_instruments/clavinet_modal": 0.4262,
    "modelled_instruments/concert_harp": 1.0,
    "modelled_instruments/conga": 0.5184,
    "modelled_instruments/electric_grand_piano": 1.0,
    "modelled_instruments/free_reeds_demo": 1.0,
    "modelled_instruments/glockenspiel": 1.0,
    "modelled_instruments/grand_piano": 1.0,
    "modelled_instruments/grand_piano_demo": 1.0,
    "modelled_instruments/half_pedal_demo": 1.0,  # S306 (31f): measured, peak below -9 dBFS
    "modelled_instruments/harmonica": 1.0,
    "modelled_instruments/harmonium": 1.0,
    "modelled_instruments/harpsichord": 0.7139,
    "modelled_instruments/honky_tonk_piano": 1.0,
    "modelled_instruments/kalimba": 1.0,
    "modelled_instruments/keys_demo": 0.759,
    "modelled_instruments/low_tom": 0.617,
    "modelled_instruments/lute": 0.5026,
    "modelled_instruments/marimba": 1.0,
    "modelled_instruments/melodica": 1.0,
    "modelled_instruments/membrane_demo": 0.3475,
    "modelled_instruments/modelled_ensemble": 0.2706,
    "modelled_instruments/oud": 0.3633,
    "modelled_instruments/plucked_strings_demo": 0.6365,
    "modelled_instruments/reed_electric_piano": 1.0,
    "modelled_instruments/snare_drum": 0.6729,
    "modelled_instruments/tabla": 0.7114,
    "modelled_instruments/timpani": 0.8465,
    "modelled_instruments/tine_electric_piano": 1.0,
    "modelled_instruments/trombone": 1.0,  # S273 (34m-10): peak -21.05 dBFS at 0.3
    "modelled_instruments/trumpet": 1.0,  # S273 (34m-10): peak -14.58 dBFS at 0.3
    "modelled_instruments/tubular_bells": 1.0,
    "modelled_instruments/upright_piano": 1.0,
    "modelled_instruments/vibraphone": 1.0,
    "modelled_instruments/viola": 1.0,  # S323 (36-10e): peak -15.052 dBFS at 0.3
    "modelled_instruments/viola_section": 1.0,  # S323 (36-10e): peak -17.334 dBFS at 0.3
    "modelled_instruments/violin": 1.0,  # S323 (36-10e): peak -14.439 dBFS at 0.3
    "modelled_instruments/violin_section": 1.0,  # S323 (36-10e): peak -19.26 dBFS at 0.3
    "modelled_instruments/xylophone": 1.0,
}
# --- end of VOLUME ---


def loudness(name, default_value):
    """The volume of the loop `name` (e.g. ``modelled_instruments/kalimba``): from `VOLUMES`, otherwise `defaultValue`."""
    return VOLUMES.get(name, default_value)


def read_measurement(tsv):
    value_list = {}
    for row in Path(tsv).read_text(encoding="utf-8").splitlines():
        if row.startswith("#") or not row.strip():
            continue
        name, peak, volume = row.split("\t")
        value_list[name.removesuffix(".lvloop")] = (float(peak), float(volume))
    return value_list


def belongs_to_it(name):
    """The loops with a core according to LV1 a: everything under modelled_instruments/, without the whole pieces (full/)."""
    return name.startswith("modelled_instruments/") and not name.startswith("modelled_instruments/full/")


def write_volumes(parameter_table, file=Path(__file__)):
    text = file.read_text(encoding="utf-8")
    rows = "".join(f"    {json.dumps(n)}: {v!r},\n" for n, v in sorted(parameter_table.items()))
    fresh, count = re.subn(r"(# --- LAUT: [^\n]*\nLAUT = \{\n).*?(\}\n# --- Ende LAUT ---)",
                          lambda m: m.group(1) + rows + m.group(2), text, flags=re.S)
    if count != 1:
        raise SystemExit("Marks of VOLUMES not found")
    file.write_text(fresh, encoding="utf-8", newline="\n")


def set_in_file(file_path, number_value):
    """Only the field `volume` at the top level; the rest of the file stays character for character."""
    text = file_path.read_text(encoding="utf-8")
    fresh, count = re.subn(r'^(    "volume": )[-0-9.eE+]+(,?)$', lambda m: f"{m.group(1)}{json.dumps(number_value)}{m.group(2)}", text,
                          flags=re.M)
    if count != 1:
        raise SystemExit(f"{file_path}: volume of the loop found {count} times, expected once")
    if json.loads(fresh)["volume"] != number_value:
        raise SystemExit(f"{file_path}: volume not set")
    file_path.write_text(fresh, encoding="utf-8", newline="\n")


def measurement(tsv, root):
    measured = read_measurement(tsv)
    parameter_table = dict(VOLUMES)
    changed = 0
    for name, (peak, volume) in sorted(measured.items()):
        if not belongs_to_it(name):
            continue
        fresh = min(VOLUME_MAX, math.floor(volume * 10 ** ((TARGET_DBFS - peak) / 20) * 10000) / 10000)
        parameter_table[name] = fresh
        if fresh != volume:
            set_in_file(root / (name + ".lvloop"), fresh)
            changed += 1
            print(f"  {name}: {volume} -> {fresh} ({20 * math.log10(fresh / volume):+.2f} dB, peak {peak:.2f} -> "
                  f"{peak + 20 * math.log10(fresh / volume):.2f} dBFS)")
    missing = sorted(n for n in parameter_table if n not in measured)
    if missing:
        raise SystemExit(f"in the table, but not measured: {', '.join(missing)}")
    if root == HERE:
        write_volumes(parameter_table)
    else:
        duplicate = root / Path(__file__).name
        if duplicate.exists():
            write_volumes(parameter_table, duplicate)
    print(len(parameter_table), "loops in the table,", changed, "changed")


def main():
    parts = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parts.add_argument("--measurement", required=True, metavar="TSV", help="the peaks from `Loop peak LV1 a`")
    parts.add_argument("--root", default=str(HERE), help="folder asset/loop (or a copy)")
    arguments = parts.parse_args()
    measurement(arguments.measurement, Path(arguments.root).resolve())


if __name__ == "__main__":
    sys.exit(main())
