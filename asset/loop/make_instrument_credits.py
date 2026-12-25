"""Writes the credits of the sources into `instruments/CREDITS.md` (Instrumente_IC_Konzept.md IK2-12 a, WZ1 a, WZ2 a;
stage 34f-2, S177).

Reads the register `instrument_quellen.json` and every bundled `instruments/*.lvinst`: which keys the
curves of a core layer name in `sources` and the values without a curve in `coreSources` (since version 23, QM1 a,
S180). From the marker on it writes the credit of every used source that
requires attribution, plus the used ones that do not; what stands before the marker stays (written by hand). Aborts when a
key is not in the register or comes from a source whose values must not be shipped — like
the guard `*Instrument sources*` in the unit tests.

Usage (from the folder `asset/loop` or with a path): python make_instrument_credits.py [--pruefe]
`--pruefe` writes nothing and only reports whether the file is right as it is (return value 1 if not).

Whether every value of the table is in `coreSources` is checked by the guard in C++ (it knows the table); this script
names what the files name.
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REGISTER = HERE / "instrument_quellen.json"
TARGET = HERE / "instruments" / "CREDITS.md"
MARKER = "<!-- Instrument sources: from here on written by make_instrument_credits.py -->"
HEADER = """# Instruments — sources and credits

The built-in instruments under `instruments/` are LumiViz's own work. Some of their values are taken from published
measurements and models, or were set by measuring recordings through LumiViz's own model. The recordings themselves are
not shipped — only the values. Each value names its sources in the file (`sources`); the register of all sources is
`asset/loop/instrument_quellen.json` in the source tree.

"""


def used_sources(register):
    """Per key the instruments (and curves) that name it; plus the errors."""
    known = {q["key"]: q for q in register["sources"]}
    usage, error_text = {}, []
    for file in sorted((HERE / "instruments").glob("*.lvinst")):
        data = json.loads(file.read_text(encoding="utf-8"))
        for layer in data.get("layers", []):
            if "core" not in layer:
                continue
            # the curves carry `sources`, the values without a curve are in `coreSources` (QM1 a)
            per_value = [(name, number_value.get("sources", [])) for name, number_value in layer.get("coreParams", {}).items()
                      if isinstance(number_value, dict) and "points" in number_value]
            per_value += list(layer.get("coreSources", {}).items())
            for name, sources in sorted(per_value):
                if not sources:
                    error_text.append(f"{file.stem}: {name} nennt keine Quelle")
                for key in sources:
                    if key not in known:
                        error_text.append(f"{file.stem}: {name} nennt {key!r}, das nicht im Register steht")
                    elif not known[key]["shippable"]:
                        error_text.append(f"{file.stem}: {name} stammt aus {key!r} — daraus darf nichts ausgeliefert werden")
                    usage.setdefault(key, {}).setdefault(file.stem, []).append(name)
    return known, usage, error_text


def text(known, usage):
    required = [k for k in sorted(usage) if known.get(k, {}).get("creditRequired")]
    free = [k for k in sorted(usage) if k in known and not known[k].get("creditRequired")]
    rows = [MARKER, "", "## Credits", "", "| Source | License | Used in |", "|---|---|---|"]
    for k in required:
        q = known[k]
        where = "; ".join(f"`{inst}` ({', '.join(sorted(curves))})" for inst, curves in sorted(usage[k].items()))
        rows.append(f"| {q['credit']} | {q['license']} | {where} |")
    if free:
        rows += ["", "Also used, no credit required: " + ", ".join(f"{known[k]['credit']} ({known[k]['license']})" for k in free) + "."]
    return "\n".join(rows) + "\n"


def main():
    register = json.loads(REGISTER.read_text(encoding="utf-8"))
    known, usage, error_text = used_sources(register)
    if error_text:
        raise SystemExit("Sources do not match:\n  " + "\n  ".join(error_text))
    old = TARGET.read_text(encoding="utf-8") if TARGET.exists() else HEADER
    front = old.split(MARKER, 1)[0] if MARKER in old else old
    fresh = front + text(known, usage)
    if "--pruefe" in sys.argv:
        if fresh != old:
            print(f"{TARGET.name} is out of date — run make_instrument_credits.py again")
            return 1
        print(f"{TARGET.name} is up to date")
        return 0
    TARGET.write_text(fresh, encoding="utf-8", newline="\n")
    print(f"{TARGET.name}: {len(usage)} sources used")
    return 0


if __name__ == "__main__":
    sys.exit(main())
