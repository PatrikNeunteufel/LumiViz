"""Schreibt die Nennungen der Quellen in `instruments/CREDITS.md` (Instrumente_IC_Konzept.md IK2-12 a, WZ1 a, WZ2 a;
Stufe 34f-2, S177).

Liest das Register `instrument_quellen.json` und jede mitgelieferte `instruments/*.lvinst`: welche Schluessel die
Kurven einer Kern-Schicht in `sources` nennen und die Werte ohne Kurve in `coreSources` (seit Fassung 23, QM1 a,
S180). Ab der Marke schreibt es die Nennung jeder benutzten Quelle mit
Pflicht zur Nennung, dazu die benutzten ohne Pflicht; was vor der Marke steht, bleibt (von Hand). Bricht ab, wenn ein
Schluessel nicht im Register steht oder aus einer Quelle stammt, deren Werte nicht ausgeliefert werden duerfen — wie
der Waechter `*Instrument Quellen*` in den Unit-Tests.

Aufruf (vom Ordner `asset/loop` aus oder mit Pfad): python make_instrument_credits.py [--pruefe]
`--pruefe` schreibt nichts und meldet nur, ob die Datei so stimmt (Rueckgabe 1, wenn nicht).

Ob jeder Wert der Tafel in `coreSources` steht, prueft der Waechter in C++ (er kennt die Tafel); dieses Skript
nennt, was die Dateien nennen.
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
    """Je Schluessel die Instrumente (und Kurven), die ihn nennen; dazu die Fehler."""
    known = {q["key"]: q for q in register["sources"]}
    usage, error_text = {}, []
    for file in sorted((HERE / "instruments").glob("*.lvinst")):
        data = json.loads(file.read_text(encoding="utf-8"))
        for layer in data.get("layers", []):
            if "core" not in layer:
                continue
            # die Kurven tragen `sources`, die Werte ohne Kurve stehen in `coreSources` (QM1 a)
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
        wo = "; ".join(f"`{inst}` ({', '.join(sorted(curves))})" for inst, curves in sorted(usage[k].items()))
        rows.append(f"| {q['credit']} | {q['license']} | {wo} |")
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
