# -*- coding: utf-8 -*-
"""Script lint for asset chains: written but never read? (S62)

The reason was domain.lvfx: the preset built a direction reversal on the beat via
`dx`/`dy` — variables that the domainWarp contract does not read at all. The flip
was a silent no-op for years (MAE with/without beats: exactly 0.0000). The
field probes cannot find this: they check the MODULES, not the
handwritten chains in asset/.

The question of this lint, per node of a chain:

> Is every variable that a script slot WRITES also READ somewhere —
> by the module (skriptvars contract from inventory_docs.json) or by a
> script slot of the same node?

If not, the assignment is a silent write: either dead or —
as with domain.lvfx — a contract mistake (vocabulary of a different node type).

Limits (deliberate):
- NO transitive analysis: `a=...; b=a;` with b unread reports only b.
- `reg00..reg99` / `q1..` are globals across nodes — never a finding.
- Read means: the token occurs outside the LEFT side of an
  assignment. `x=x+1` reads x.
- EEL is CASE-INSENSITIVE: `X` and `x` are the same variable — everything is
  converted to lower case before comparing (source of false alarms in the first run).

Usage:
  python lint_chain_scripts.py                      # effectchain+examples+composits
  python lint_chain_scripts.py path/to/file.lvfx    # individual files/folders

Exit 1 on findings.
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).parent
REPO = HERE.parents[2]
INVENTORY = HERE / "inventory_docs.json"
DEFAULT_DIRS = [REPO / "asset/effectchain", REPO / "asset/examples",
                REPO / "asset/composits"]

# Globals across nodes (ScriptContext): never report as mute.
GLOBAL_RE = re.compile(r"^(reg\d{2}|q\d+)$")

IDENT_RE = re.compile(r"\$?[A-Za-z_][A-Za-z0-9_]*")
# Assignment: ident at the start of an expression, then '=' (not '==', '<=', '>=', '!=').
ASSIGN_RE = re.compile(r"(?:^|[;(])\s*(\$?[A-Za-z_][A-Za-z0-9_]*)\s*=(?![=])")


def contract_vars() -> dict[str, tuple[set[str], set[str]]]:
    """typkey -> (script field names, variables read by the module)."""
    data = json.loads(INVENTORY.read_text(encoding="utf-8"))
    result: dict[str, tuple[set[str], set[str]]] = {}
    for type_ in data["typen"]:
        slots: set[str] = set()
        loaded: set[str] = set()
        for field in type_["felder"]:
            if field.get("helfer") == "addScript" or (
                    field.get("panel") == "skript" and field.get("art") == "text"):
                slots.add(field["name"])
                loaded.update(v.lower() for v in (field.get("skriptvars") or []))
        result[type_["typkey"]] = (slots, loaded)
    return result


def strip_comments(code: str) -> str:
    code = re.sub(r"/\*.*?\*/", " ", code, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", code)


def written_and_read(code: str) -> tuple[set[str], set[str]]:
    """(written, read) variables of an EEL text.

    Function calls (`sin(`) count neither as a write nor as a
    variable read; an ident on the right side reads.
    """
    code = strip_comments(code)
    written = {m.group(1).lower() for m in ASSIGN_RE.finditer(code)}
    read: set[str] = set()
    for m in IDENT_RE.finditer(code):
        name = m.group(0).lower()
        rest = code[m.end():]
        if re.match(r"\s*\(", rest):
            continue  # function name
        if re.match(r"\s*=(?![=])", rest):
            # left side of an assignment? Only if at the start of an expression.
            before = code[:m.start()].rstrip()
            if before == "" or before.endswith((";", "(")):
                continue
        read.add(name)
    return written, read


def walk_nodes(node: dict, path: str = "root"):
    yield path, node
    for i, child in enumerate(node.get("children") or []):
        name = child.get("name") or child.get("type") or str(i)
        yield from walk_nodes(child, f"{path}/{name}")


def lint_file(lvfx: Path, contracts) -> list[str]:
    try:
        doc = json.loads(lvfx.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as e:
        return [f"UNLESBAR: {e}"]
    root = doc.get("root")
    if not isinstance(root, dict):
        return []

    findings = []
    for path, node in walk_nodes(root):
        type_ = node.get("type", "")
        slots, module_reads = contracts.get(type_, (set(), set()))
        if type_ not in contracts:
            # Unknown type: generically lint all *Code string fields.
            slots = {k for k, v in node.items()
                     if isinstance(v, str) and k.endswith("Code")}
        written_all: set[str] = set()
        read_all: set[str] = set()
        where: dict[str, list[str]] = {}
        for slot in sorted(slots):
            code = node.get(slot)
            if not isinstance(code, str) or code.strip() == "":
                continue
            w, r = written_and_read(code)
            for name in w:
                where.setdefault(name, []).append(slot)
            written_all |= w
            read_all |= r
        muted = {name for name in written_all
                 if name not in read_all
                 and name not in module_reads
                 and not GLOBAL_RE.match(name)}
        for name in sorted(muted):
            findings.append(f"{path} [{type_}]: '{name}' geschrieben "
                            f"({', '.join(where[name])}), nie gelesen")
    return findings


def main() -> int:
    contracts = contract_vars()
    args = [Path(a) for a in sys.argv[1:]]
    roots = args or DEFAULT_DIRS
    files: list[Path] = []
    for r in roots:
        if r.is_dir():
            files += sorted(r.rglob("*.lvfx"))
        elif r.suffix == ".lvfx":
            files.append(r)
    if not files:
        print("ERROR: no .lvfx found")
        return 2

    total = 0
    for f in files:
        findings = lint_file(f, contracts)
        if findings:
            total += len(findings)
            rel = f.relative_to(REPO) if f.is_relative_to(REPO) else f
            print(f"\n{rel}")
            for row in findings:
                print(f"  FINDING  {row}")
    print(f"\n{len(files)} files checked, {total} finding(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
