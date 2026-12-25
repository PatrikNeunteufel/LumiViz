# -*- coding: utf-8 -*-
"""Enriches the field inventory (inventory.json) with operating and documentation knowledge.

The inventory itself comes from the C++ gate (`test_FieldInventory.cpp`) and knows
WHICH fields exist and what their default is. For strand E two things are missing
that are only in the source code:

  1. **Value range** — the generator needs a counter value that has an effect AND
     is permissible. The header names ranges only 13 times; the panel lines
     (`addInt`/`addDouble`/`addRefDouble`) name lo/hi for EVERY number.
  2. **Description + writable script variables** — are given as Doxygen on the
     struct fields in `EffectChain.hpp`. For strand F (§10) this is the
     tooltip source, for strand E the formula source: if the comment says
     "Parameter script (Strang D): `strength` + `b`/`w`/`h`" (in German
     "Parameter-Skript" until S83), then
     `strength = <counter value>` is a formula whose effect can be SEEN.

The mapping field -> panel line deliberately goes through the **setter**, not the
label: `[](ChainNode& n, int v) { std::get<BlurParams>(n.params).strength = v; }`
names struct and field unambiguously, while the label ("Level") is freely translated.

Both harvests first isolate the bracket range and THEN search inside it — a `.*?`
across function boundaries wrote blocks into foreign functions in
session 53.

Output:
  inventory_docs.json  per field: doc, lo/hi, panel kind, script variables
  console              the two gaps: field without a panel line (not operable)
                       and field without a description (§10 cannot explain it)

Usage:  python harvest_field_docs.py [--quiet]
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "projects/apps/LumiViz/include/visualizers/multieffect/EffectChain.hpp"
PANEL = ROOT / "projects/apps/LumiViz/src/UI/panels/MultiEffectPanel.cpp"
SERIALIZER = ROOT / "projects/apps/LumiViz/src/visualizers/ChainSerializer.cpp"
VISUALIZER = ROOT / "projects/apps/LumiViz/src/visualizers/MultiEffectVisualizer.cpp"
# The script carriers to which renderers hand over their slots. Their `number("…")`
# are the variables the effect reads back out of the script — and only those
# can have an effect (see harvest_script_vars, third mechanism).
MODULE_SOURCES = {
    "ScriptGridModule": ROOT / "projects/apps/LumiViz/src/visualizers/modules/ScriptGridModule.cpp",
    "ScriptLutModule": ROOT / "projects/apps/LumiViz/src/visualizers/modules/ScriptLutModule.cpp",
    "SuperscopeModule": ROOT / "projects/apps/LumiViz/src/visualizers/modules/SuperscopeModule.cpp",
}
INVENTORY = Path(__file__).parent / "inventory.json"
OUT = Path(__file__).parent / "inventory_docs.json"
# The tooltip table of the panel (§10) — generated, not maintained by hand.
FIELDDOCS_CPP = ROOT / "projects/apps/LumiViz/src/UI/panels/FieldDocs.cpp"

# Mark of a comment that lists writable script variables:
# "Parameter script (Strang D):", "Script (Block B, S79):", "Script variables:"
# (in German until S83: "Parameter-Skript …", "Skript-Variablen:").
SCRIPT_PATTERN = re.compile(
    r"\bs[ck]ript(?:[-\s]*variab\w*)?\s*(?:\([^)]*\))?\s*:", re.IGNORECASE)

# Panel helpers that carry a value range (arguments 3 and 4 are lo/hi).
RANGED = {"addInt": "int", "addDouble": "double", "addRefDouble": "double"}
# Panel helpers without a range — they only prove THAT the field is operable.
PLAIN = {"addBool": "bool", "addColor": "farbe", "addEnum": "enum",
         "addColorTable": "farbtafel", "addScript": "skript", "addText": "text",
         "addGradient": "gradient", "addLine": "text", "addKernelGrid": "kernel",
         "addImageRow": "bild", "addGradientStops": "stuetzstellen"}

# Collective widgets (S53, way 3 in harvest_panel): member functions that receive
# their fields by reference — the call says `p->filename`, not
# `std::get<PictureParams>(…)`. Evidenced at the call sites in
# MultiEffectPanel.cpp (addGradientStops 2949, addKernelGrid 3016,
# addImageRow 3138/3151/3165/3184).
# Fields that deliberately have NO generic panel line — checked in S54, so that
# the gap report does not present them as a finding again every time:
#   milkdrop.*     the node has its own section view (MultiEffectPanel
#                  branches off before the field list: `milkSection`/`milkElem`)
#   passthrough.*  placeholder for effects not implemented, read-only
#                  (MultiEffectPanel.cpp:4695)
#   importNotes.*  import report, read-only (MultiEffectPanel.cpp:4683)
EXPLAINED_WITHOUT_PANEL = {
    "milkdrop.debugGrid", "milkdrop.debugMotionVectors", "milkdrop.meshX",
    "milkdrop.meshY", "milkdrop.preset", "milkdrop.presetDir",
    "passthrough.note", "passthrough.sourceId", "importNotes.text",
}

COLLECTIVE_WIDGETS = [
    ("ColorMapParams", ["stopPos", "stopColor"], "stuetzstellen"),
    ("ConvolutionParams", ["kernel"], "kernel"),
    ("PictureParams", ["filename", "imageData"], "bild"),
    ("PictureIIParams", ["filename", "imageData"], "bild"),
    ("TexerParams", ["filename", "imageData"], "bild"),
    ("TexerIIParams", ["filename", "imageData"], "bild"),
    # S82: source block of the host group — checkbox "Presetverweis", path row
    # with open/reload or source + "Aus Quelle neu laden"
    ("HostGroupParams", ["sourceFile", "verweis"], "quelle"),
]


def balanced(src: str, open_pos: int) -> str:
    """Content of the bracket that starts at `open_pos` ('(') — with counting.

    Character and string literals are skipped, otherwise a
    `'('` in the text upsets the balance.
    """
    depth, i, n = 0, open_pos, len(src)
    while i < n:
        c = src[i]
        if c in "\"'":
            quote, i = c, i + 1
            while i < n and src[i] != quote:
                i += 2 if src[i] == "\\" else 1
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return src[open_pos + 1:i]
        i += 1
    return ""


def split_args(body: str) -> list[str]:
    """Separate arguments at the top level (mind parentheses/brackets/literals)."""
    out, depth, cur, i, n = [], 0, [], 0, len(body)
    while i < n:
        c = body[i]
        if c in "\"'":
            quote, cur = c, cur + [c]
            i += 1
            while i < n and body[i] != quote:
                if body[i] == "\\":
                    cur.append(body[i]); i += 1
                cur.append(body[i]); i += 1
            cur.append(quote)
        elif c in "([{":
            depth += 1; cur.append(c)
        elif c in ")]}":
            depth -= 1; cur.append(c)
        elif c == "," and depth == 0:
            out.append("".join(cur).strip()); cur = []
        else:
            cur.append(c)
        i += 1
    if cur:
        out.append("".join(cur).strip())
    return out


def harvest_panel() -> dict[tuple[str, str], dict]:
    """(StructName, field) -> {kind, lo, hi} from the panel lines.

    Three ways, deliberately in this order:
      1. `addXxx(...)` lambda with `std::get<X>(n.params).field` in the setter — only
         here are lo/hi available too.
      2. any other `std::get<X>(n.params).field` in the panel — this is how
         bit fields are operated (`mirror.mode` is spread over four check boxes,
         so there is no single-field setter).
      3. the collective widgets (`addImageRow`, `addKernelGrid`, `addGradientStops`)
         are member functions and receive their fields by REFERENCE
         (`addImageRow(form, path, p->filename, p->imageData, …)`) — there is
         no `std::get` there, yet the field is operable. This mapping is
         the only place maintained by hand; the reasons are given below.
    """
    src = PANEL.read_text(encoding="utf-8")
    found: dict[tuple[str, str], dict] = {}
    helpers = {**RANGED, **PLAIN}
    for m in re.finditer(r"\b(add[A-Za-z]+)\s*\(", src):
        name = m.group(1)
        if name not in helpers:
            continue
        body = balanced(src, m.end() - 1)
        if not body:
            continue
        # The target is in the setter: std::get<XParams>(n.params).field
        tgt = re.search(r"std::get<\s*(\w+Params)\s*>\s*\(\s*\w+\.params\s*\)\s*\.\s*(\w+)", body)
        if not tgt:
            continue
        key = (tgt.group(1), tgt.group(2))
        entry = {"panel": helpers[name], "helfer": name}
        if name == "addEnum":
            # The selection list IS the value range: without it the generator
            # picks "default times three" and ends up outside, where the
            # renderer clamps back to the default — the probe then measures
            # two identical images (finding timescope.channel, S54).
            list_ = re.search(r"\{([^{}]*)\}", body)
            if list_:
                entry["enumWerte"] = len(re.findall(r'"[^"]*"', list_.group(1)))
            # Some lines show an OFFSET: `addEnum(…, p->strength - 1,
            # {"Light","Normal","Heavy"}, … strength = v + 1)`. The selection index
            # is then not the field value. Without this offset the generator
            # creates `strength = 2` where it means "Heavy" (3) (finding S54).
            offset = re.search(r"->\s*" + re.escape(tgt.group(2)) + r"\s*-\s*(\d+)", body)
            if offset:
                entry["enumVersatz"] = int(offset.group(1))
        if name in RANGED:
            # Since S56 argument 0 is the FIELD NAME (§10), so lo/hi are at
            # positions 3 and 4 instead of 2 and 3. Until that was followed up, the
            # harvester found NO range AT ALL any more — every number fell to the rule
            # "0 -> 1, otherwise triple", and the counter values silently got
            # worse (noticed with `text.normSpeed`).
            args = split_args(body)
            if len(args) >= 5:
                lo, hi = args[3], args[4]
                if re.fullmatch(r"-?[\d.]+f?", lo) and re.fullmatch(r"-?[\d.]+f?", hi):
                    entry["lo"] = float(lo.rstrip("f"))
                    entry["hi"] = float(hi.rstrip("f"))
        # The first line wins: a field can appear in several branches,
        # the first match is that of its own node type.
        found.setdefault(key, entry)

    # (2) everything else that is written somewhere in the panel
    for sm in re.finditer(r"std::get<\s*(\w+Params)\s*>\s*\(\s*\w+\.params\s*\)\s*\.\s*(\w+)", src):
        found.setdefault((sm.group(1), sm.group(2)), {"panel": "sonderzeile"})

    # (3) collective widgets that receive their field by reference
    for struct, fields, widget in COLLECTIVE_WIDGETS:
        for f in fields:
            found.setdefault((struct, f), {"panel": widget})
    return found


def cpp_literal(text: str) -> str:
    """A C++ string literal that means the same on EVERY compiler.

    Non-ASCII is written as an OCTAL escape of the UTF-8 bytes, not as
    `\\x`: a hex escape in C++ keeps eating any number of digits, so `"\\xE4z"`
    would be one single (far too large) character. Octal ends after three
    digits. This way the file needs neither /utf-8 nor a BOM.
    """
    out = []
    for b in text.encode("utf-8"):
        c = chr(b)
        if c == '"':
            out.append('\\"')
        elif c == "\\":
            out.append("\\\\")
        elif b < 0x20 or b >= 0x7F:
            out.append(f"\\{b:03o}")
        else:
            out.append(c)
    return '"' + "".join(out) + '"'


def write_fielddocs(types_out: list[dict]) -> int:
    """Generate the tooltip table as C++ (node parameter concept §10).

    Generated, not maintained by hand: the source is the Doxygen comment on the
    struct field. If the text were copied into the panel, comment and tooltip
    would drift apart — exactly what the table is meant to prevent.
    """
    entries = sorted((f"{t['typkey']}.{f['name']}", f["doc"])
                       for t in types_out for f in t["felder"] if f.get("doc"))
    rows = "".join(f"    {{{cpp_literal(k)},\n     {cpp_literal(v)}}},\n"
                     for k, v in entries)
    FIELDDOCS_CPP.write_text(
        "// GENERATED by asset/calibration/fields/harvest_field_docs.py — do not\n"
        "// edit by hand. The source is the Doxygen comments at the fields\n"
        "// of the `…Params` structs in EffectChain.hpp; to change a text,\n"
        "// change it there and run the harvester again.\n"
        "//\n"
        "// Knoten-Parameter-Konzept §10 — tooltip at every field.\n"
        "\n"
        '#include "UI/panels/FieldDocs.hpp"\n'
        '#include "core/Language.hpp"\n'
        "\n"
        "#include <algorithm>\n"
        "#include <array>\n"
        "#include <string_view>\n"
        "#include <utility>\n"
        "\n"
        "namespace lumi::multieffect::fielddocs\n"
        "{\n"
        "namespace\n"
        "{\n"
        "// Sorted by key — the search below relies on that.\n"
        "constexpr std::array<std::pair<std::string_view, std::string_view>,\n"
        f"                     {len(entries)}>\n"
        "    kDocs{{\n"
        f"{rows}"
        "}};\n"
        "}  // namespace\n"
        "\n"
        "QString tooltip(const QString& typeKey, const QString& field)\n"
        "{\n"
        "    const std::string key = (typeKey + QLatin1Char('.') + field).toStdString();\n"
        "    const std::string_view needle{key};\n"
        "    const auto it = std::lower_bound(\n"
        "        kDocs.begin(), kDocs.end(), needle,\n"
        "        [](const auto& e, std::string_view n) { return e.first < n; });\n"
        "    if (it == kDocs.end() || it->first != needle) return {};\n"
        "    return lumi::core::language::trTable(\n"
        "        QString::fromUtf8(it->second.data(), static_cast<int>(it->second.size())));\n"
        "}\n"
        "\n"
        "QStringList documentedKeys()\n"
        "{\n"
        "    QStringList out;\n"
        "    out.reserve(static_cast<int>(kDocs.size()));\n"
        "    for (const auto& [key, text] : kDocs)\n"
        "        out << QString::fromUtf8(key.data(), static_cast<int>(key.size()));\n"
        "    return out;\n"
        "}\n"
        "\n"
        "}  // namespace lumi::multieffect::fielddocs\n",
        encoding="utf-8", newline="")
    return len(entries)


# --- Block F, stage F1: field table (docs/visuals/Feldsteuerung_Konzept.md) -----
#
# Which fields trigger expensive work when changed (stocktaking
# S84, evidence in the concept §2). Default for all others: live. The keys are
# the JSON names as in the inventory. An unknown key is an error —
# otherwise the list would silently be orphaned when a field is renamed.
CLASSES = {
    # create buffer, mesh, FBO, tables anew
    "movement.rectCoords": "Structure", "movement.wrap": "Structure",
    "movement.subpixel": "Structure",
    "dynamicMovement.xres": "Structure", "dynamicMovement.yres": "Structure",
    "terrain3d.resolution": "Structure",
    "meshWarp.gridX": "Structure", "meshWarp.gridY": "Structure",
    "isfFilter.geometrie": "Structure", "isfFilter.gridX": "Structure",
    "isfFilter.gridY": "Structure",
    "gpuParticles.count": "Structure",
    "bloom.downsample": "Structure",
    "videoDelay.delay": "Structure", "videoDelay.useBeats": "Structure",
    "starfield.maxStars": "Structure",
    "videoSource.source": "Structure", "videoSource.streaming": "Structure",
    # is read from the chain before the frame and rebuilds the buffers (S86)
    "renderScale.divisor": "Structure",
    # the text is rasterized anew on each of these changes
    "text.color": "Structure", "text.fontHeight": "Structure",
    "text.fontWeight": "Structure", "text.italic": "Structure",
    "text.underline": "Structure", "text.hAlign": "Structure",
    "text.vAlign": "Structure", "text.xShift": "Structure", "text.yShift": "Structure",
    "text.outline": "Structure", "text.outlineColor": "Structure",
    "text.outlineSize": "Structure", "text.shadow": "Structure",
    "text.randomPos": "Structure",
    # Lyrics: since S90 (B2 a, word masks on the graphics card) size,
    # position and colors no longer cost any rasterizing and follow the script from every field.
    # Only what changes the masks themselves is still rasterized anew:
    "lyrics.fontWeight": "Structure", "lyrics.italic": "Structure",
    "lyrics.outlineSize": "Structure", "lyrics.previewWeight": "Structure",
    # S92: the word spacing is part of the font with which the masks are rasterized
    "lyrics.wordSpacing": "Structure",
    # Lyrics Trail (S87): the same rule
    "lyricsTrail.color": "Structure", "lyricsTrail.useOwnColor": "Structure",
    "lyricsTrail.xShift": "Structure", "lyricsTrail.yShift": "Structure",
    # initial value: cheap, but resets runtime state
    "interferences.rotation": "State",
    "dotPlane.startRotation": "State", "dotFountain.startRotation": "State",
    "channelShift.mode": "State", "movement.sourceMapped": "State",
    "hostSwitcher.startIndex": "State",  # only read at the start (S86)
}

# Previous script names that do NOT follow the scheme "JSON name in lower case" and are
# in circulation in presets (decision E2a: they stay valid). Value: (alias, scale)
# with script value = field value * scale.
ALIASES = {
    "fractal2D.centerX": ("cx", 1.0), "fractal2D.centerY": ("cy", 1.0),
    "fractal2D.rotation": ("rot", 1.0),
    "fractal2D.juliaX": ("jx", 1.0), "fractal2D.juliaY": ("jy", 1.0),
    "fractalZoomer.centerX": ("cx", 1.0), "fractalZoomer.centerY": ("cy", 1.0),
    "fractalZoomer.rotationSpeed": ("rotspeed", 1.0),
    "domainWarp.offsetX": ("ox", 1.0), "domainWarp.offsetY": ("oy", 1.0),
    "kleinian.rotation": ("rot", 1.0),
    "superScope3d.pointCount": ("n", 1.0),
    "glowOrbs.orbCount": ("n", 1.0),
    "terrain3d.resolution": ("res", 1.0), "terrain3d.ringAmp": ("rings", 1.0),
    "fyrewurx.lifeSeconds": ("life", 1.0),
    "gpuParticles.spawnSpread": ("spread", 1.0),
    "gpuParticles.direction": ("dir", 1.0),
    "gpuParticles.gravityX": ("gravx", 1.0), "gpuParticles.gravityY": ("gravy", 1.0),
    "gpuParticles.lifeSeconds": ("life", 1.0), "gpuParticles.sizePx": ("size", 1.0),
    "list.inAdjustAlpha": ("alphain", 1.0 / 255.0),
    "list.outAdjustAlpha": ("alphaout", 1.0 / 255.0),
}

# Scalar fields that sit in a special row in the editor (no panel kind of
# their own) — scriptable nevertheless: (kind, lo, hi).
EXTRA_FIELDS = {
    "mirror.mode": ("Integer", 0, 15),  # direction bits (4 check boxes in the editor)
    # S121: the id of a contour (list from the file, no addEnum); 0 = all
    "shape.contour": ("Integer", 0, 4096),
}

# Panel kind -> kind of the table (scalar fields only).
PANEL_KIND = {"int": "Integer", "double": "Decimal", "bool": "Switch",
             "enum": "Enumeration", "farbe": "Color"}
FIELDBINDINGS_CPP = ROOT / "projects/apps/LumiViz/src/visualizers/FieldBindings.cpp"


def braced_block(src: str, open_pos: int) -> str:
    """Content of the `{` bracket at `open_pos` (literals and comments skipped)."""
    depth, i, n = 0, open_pos, len(src)
    while i < n:
        c = src[i]
        if src.startswith("//", i):
            i = src.find("\n", i)
            if i < 0:
                return ""
            continue
        if src.startswith("/*", i):
            i = src.find("*/", i) + 2
            continue
        if c in "\"'":
            quote, i = c, i + 1
            while i < n and src[i] != quote:
                i += 2 if src[i] == "\\" else 1
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return src[open_pos + 1:i]
        i += 1
    return ""


def harvest_carriers() -> dict[str, str]:
    """Struct -> carrier: who runs the node's parameter script today?"""
    src = VISUALIZER.read_text(encoding="utf-8")
    out: dict[str, str] = {}
    # renderList/renderHostGroup (S86): Effect List and host group bind their
    # fields in the list host and via the parameter script of the group, respectively
    for m in re.finditer(
            r"void\s+MultiEffectVisualizer::(?:run\w+|renderList|renderHostGroup)"
            r"\s*\(([^)]*)\)\s*\{", src):
        sm = re.search(r"const\s+(\w+Params)\s*&", m.group(1))
        if not sm:
            continue
        body = braced_block(src, m.end() - 1)
        if "runParamScript(" in body:
            kind = "ParamScript"
        elif ("setNumber(" in body or "ScriptSlotHost" in body or "paramHost" in body
              or "fieldHostBefore(" in body):
            kind = "OwnHost"
        else:
            kind = "None"
        # Several run* functions per struct: the strongest statement wins.
        rank = {"ParamScript": 2, "OwnHost": 1, "None": 0}
        if rank[kind] >= rank.get(out.get(sm.group(1), "None"), 0):
            out[sm.group(1)] = kind
    # The Host Switcher runs beforehand in runHostSwitchers() (without a Params argument)
    # and binds its fields to its own host there (S86).
    out["HostSwitcherParams"] = "OwnHost"
    return out


def number_cpp(x) -> str:
    if x is None:
        return "kNaN"
    return repr(float(x))


def write_fieldbindings(types_out: list[dict]) -> tuple[int, int, list[str]]:
    """Generate the field table as C++ (block F, F1). -> (types, fields, errors)."""
    carrier = harvest_carriers()
    error_text: list[str] = []
    known = {f"{t['typkey']}.{f['name']}" for t in types_out for f in t["felder"]}
    for k in list(CLASSES) + list(ALIASES) + list(EXTRA_FIELDS):
        if k not in known:
            error_text.append(f"Klassen-/Alias-Liste nennt unbekanntes Feld {k}")

    blocks, n_fields = [], 0
    for t in sorted(types_out, key=lambda t: t["typkey"]):
        struct = t["struct"]
        if not struct:
            continue
        rows = []
        for f in sorted(t["felder"], key=lambda f: f["name"]):
            filled = f"{t['typkey']}.{f['name']}"
            kind = PANEL_KIND.get(f.get("panel"))
            extra_part = EXTRA_FIELDS.get(filled)
            if extra_part:
                kind = extra_part[0]
            if kind is None or f.get("art") not in ("zahl", "bool"):
                continue
            if extra_part:
                lo, hi = extra_part[1], extra_part[2]
            elif kind == "Enumeration":
                lo = f.get("enumVersatz", 0)
                hi = lo + max(1, f.get("enumWerte", 1)) - 1
            elif kind == "Switch":
                lo, hi = 0, 1
            elif kind == "Color":
                lo = hi = None
            else:
                lo, hi = f.get("lo"), f.get("hi")
            alias, scale = ALIASES.get(filled, ("", 1.0))
            rows.append(
                f"        LV_FIELD({struct}, {f.get('feld', f['name'])}, "
                f"{cpp_literal(f['name'])}, {cpp_literal(f['name'].lower())}, "
                f"{cpp_literal(alias)}, {scale!r}, {kind}, "
                f"{CLASSES.get(filled, 'Live')}, {number_cpp(lo)}, {number_cpp(hi)}),\n")
        if not rows:
            continue
        n_fields += len(rows)
        blocks.append(
            f"    out.push_back({{ix<{struct}>(), Type{{{cpp_literal(t['typkey'])}, "
            f"Carrier::{carrier.get(struct, 'None')}, {{\n" + "".join(rows) + "    }}});\n")

    FIELDBINDINGS_CPP.write_text(
        "// GENERATED by asset/calibration/fields/harvest_field_docs.py — do not\n"
        "// change by hand. Source: inventory (fields), panel (kind, range),\n"
        "// CLASSES/ALIASES in the harvester. Block F, stage F1\n"
        "// (docs/visuals/Feldsteuerung_Konzept.md).\n"
        "\n"
        '#include "visualizers/multieffect/FieldBindings.hpp"\n'
        "\n"
        "#include <limits>\n"
        "#include <utility>\n"
        "#include <variant>\n"
        "\n"
        "namespace lumi::multieffect::fieldtable\n"
        "{\n"
        "namespace\n"
        "{\n"
        "constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();\n"
        "\n"
        "// Access via std::get<T>(p).member: a renamed field breaks the build.\n"
        "#define LV_FIELD(T, member, json, name, alias, scale, kind, fieldClass, lo, hi)      \\\n"
        "    Field{json, name, alias, scale, Kind::kind, FieldClass::fieldClass, lo, hi,           \\\n"
        "         [](const EffectParams& p) { return read(std::get<T>(p).member); },   \\\n"
        "         [](EffectParams& p, double v) { set(std::get<T>(p).member, v); }}\n"
        "\n"
        "template <typename T>\n"
        "std::size_t ix()\n"
        "{\n"
        "    return EffectParams(std::in_place_type<T>).index();\n"
        "}\n"
        "\n"
        "std::vector<std::pair<std::size_t, Type>> build()\n"
        "{\n"
        "    std::vector<std::pair<std::size_t, Type>> out;\n"
        + "".join(blocks) +
        "    return out;\n"
        "}\n"
        "#undef LV_FIELD\n"
        "\n"
        "struct Table\n"
        "{\n"
        "    std::vector<std::pair<std::size_t, Type>> data;\n"
        "    std::vector<const Type*> byIndex;\n"
        "    std::vector<const Type*> all;\n"
        "};\n"
        "\n"
        "const Table& table()\n"
        "{\n"
        "    static const Table t = [] {\n"
        "        Table x;\n"
        "        x.data = build();\n"
        "        x.byIndex.assign(std::variant_size_v<EffectParams>, nullptr);\n"
        "        for (const auto& [index, type] : x.data)\n"
        "        {\n"
        "            x.byIndex[index] = &type;\n"
        "            x.all.push_back(&type);\n"
        "        }\n"
        "        return x;\n"
        "    }();\n"
        "    return t;\n"
        "}\n"
        "}  // namespace\n"
        "\n"
        "const Type* type(std::size_t index)\n"
        "{\n"
        "    const auto& t = table().byIndex;\n"
        "    return index < t.size() ? t[index] : nullptr;\n"
        "}\n"
        "\n"
        "const std::vector<const Type*>& all()\n"
        "{\n"
        "    return table().all;\n"
        "}\n"
        "\n"
        "}  // namespace lumi::multieffect::fieldtable\n",
        encoding="utf-8", newline="")
    return len(blocks), n_fields, error_text


def check_default_literals() -> list[str]:
    """Default literals in the deserializer — the abolished second source.

    Until S56 every default existed twice: as an initializer in the `…Params` struct
    and as the third parameter in the reader (`getInt(o, "x", 5)`). If they
    diverged, the value depended on WHERE the node came from — a freshly
    inserted one carried the struct value, a loaded one that of the reader. Exactly
    this was behind the Kleinian finding: the struct default was corrected and built, the
    probes still did not see it, because they load from a preset.

    Since the rework the reader takes the default from the target itself
    (`getInt(o, "x", p.x)`). This check enforces that: a literal in
    this place is a new second source.

    Still ALLOWED where the value deliberately stands for OLD FILES and is not the
    default of the node — then the line carries its reason in the code.
    """
    allowed = {("StarfieldParams", "blend")}  # legacy files rendered additively
    src = SERIALIZER.read_text(encoding="utf-8")
    limits = [(m.group(1), m.start())
               for m in re.finditer(r"\b(\w+Params)\s+p;", src)]
    limits.append((None, len(src)))
    # The default value is checked AFTER the match, not by lookahead: a
    #  can take zero spaces, and then the space still stands before
    # the  — the lookahead missed and reported every converted line.
    pattern = re.compile(r'p(?:\.\w+)+\s*=\s*(?:static_cast<[^>]+>\s*\(\s*)?'
                        r'get(?:Int|Double|Bool|Color|Str)\s*\(\s*o\s*,\s*'
                        r'"(\w+)"\s*,\s*([^),]+)\)')
    out: list[str] = []
    for (struct, a), (_, b) in zip(limits, limits[1:]):
        for m in pattern.finditer(src[a:b]):
            number_value = m.group(2).strip()
            # Takes the default from the struct — that is correct. The cast before it
            # is arbitrary (`static_cast<double>(p.spinStep)`).
            if re.match(r"^(?:static_cast<[^>]+>\s*\(\s*)?p\.", number_value):
                continue
            if (struct, m.group(1)) in allowed:
                continue
            row = src[:a + m.start()].count("\n") + 1
            out.append(f"{struct}.{m.group(1)} = {m.group(2).strip()} "
                       f"(ChainSerializer.cpp:{row})")
    return out


def check_panel_keys(fields_per_struct: dict[str, set[str]]) -> list[str]:
    """Panel lines whose field key points to NO field (§10).

    Since S56 every `add*` line names its field name as the first argument; it is
    the key into the tooltip table. Otherwise a wrong key is noticed
    NOWHERE — the panel simply shows no hint, and the watchdog in
    C++ checks only the table against `fieldNames()`, not the lines.

    This was seen on the five fields whose JSON name deviates from the field
    name (`o["ftype"] = p.type`, `o["overrideBlend"] = p.enabled`): the
    key inserted by machine was the struct name and hit nothing.

    Only what can be assigned to a struct is checked — the
    Milkdrop preset and sprite lines write into substructures and rightly
    have no entry in the field inventory.
    """
    src = PANEL.read_text(encoding="utf-8")
    helper_names = "|".join(("addInt", "addDouble", "addRefDouble", "addBool", "addColor",
                       "addEnum", "addColorTable", "addScript", "addGradient",
                       "addText"))
    worst: list[str] = []
    for m in re.finditer(r"\b(?:" + helper_names + r")\s*\(\s*\"(\w+)\"", src):
        body = balanced(src, src.index("(", m.start()))
        tgt = re.search(r"std::get<\s*(\w+Params)\s*>\s*\(\s*\w+\.params\s*\)", body)
        if not tgt:
            continue
        struct, key = tgt.group(1), m.group(1)
        known = fields_per_struct.get(struct)
        if known and key not in known:
            row = src[:m.start()].count("\n") + 1
            worst.append(f"{struct}.{key} (MultiEffectPanel.cpp:{row})")
    return worst


def join_declarations(body: str) -> list[str]:
    """Lines of a struct body, multi-line declarations joined.

    The field search below works LINE BY LINE. A declaration that extends over
    several lines — `std::array<int, 49> kernel = {0, 0, …};` takes
    four — was therefore not recognized as a field at all: no range, no
    description, and the gap report listed it as "without a comment",
    although there was one right next to it (finding S56).

    Lines are joined up to the `;` at the top level; comment lines stay
    separate, so that `pending` keeps working.
    """
    out: list[str] = []
    buffer, nesting = "", 0
    for line in body.splitlines():
        s = line.strip()
        if not buffer and (not s or s.startswith("//") or s.startswith("/*")
                           or s.startswith("*")):
            out.append(line)
            continue
        buffer = f"{buffer} {s}" if buffer else s
        nesting += s.count("{") + s.count("(") - s.count("}") - s.count(")")
        if nesting <= 0 and ";" in s:
            out.append(buffer)
            buffer, nesting = "", 0
    if buffer:
        out.append(buffer)
    return out


def harvest_header() -> dict[tuple[str, str], dict]:
    """(StructName, field) -> {doc, scriptvars} from the Doxygen comments."""
    src = HEADER.read_text(encoding="utf-8")
    out: dict[tuple[str, str], dict] = {}

    for sm in re.finditer(r"\bstruct\s+(\w+Params)\s*\{", src):
        struct = sm.group(1)
        i, depth = sm.end(), 1
        while depth and i < len(src):
            if src[i] == "{":
                depth += 1
            elif src[i] == "}":
                depth -= 1
            i += 1
        body = src[sm.end():i - 1]           # <- isolate first, then search

        pending: list[str] = []              # `///` lines BEFORE the field
        in_block = False                     # inside a Doxygen block comment above the field
        for line in join_declarations(body):
            s = line.strip()
            if s.startswith("///<"):
                continue                     # belongs to the field line, fetched below
            if s.startswith("///"):
                pending.append(s.lstrip("/").strip())
                continue
            # A Doxygen block comment above the field counts just as much — until S56 it was
            # lumped together with every other comment here and was
            # discarded, although it often carries the MOST DETAILED description
            # (`timescope.useChannel` explains there in ten lines why the
            # control is dead in the original). The first paragraph is taken over:
            # the rest is reasoning for the reader of the code, not a tooltip.
            if s.startswith("/**"):
                in_block, pending = True, []
                s = s[3:].strip()
                if s and not s.startswith("*/"):
                    pending.append(s)
                continue
            if in_block:
                if s.startswith("*/"):
                    in_block = False
                    continue
                cleaned = s.lstrip("*").strip()
                if cleaned.startswith("@"):     # @brief/@param … does not belong in the panel
                    continue
                if not cleaned:                 # End of paragraph — the first one is enough
                    if pending:
                        in_block = False
                    continue
                pending.append(cleaned)
                continue
            if s.startswith("//") or s.startswith("/*") or s.startswith("*"):
                continue
            # The initializer part may contain ANYTHING, even a `;` — in
            # `std::string pointCode = "x=(i*2)-1; y=0;";` it is in the middle of the
            # string and made the line fail until S56. And a field
            # may carry a field length (`uint32_t colors[5]`), otherwise the
            # color tables of Dot Plane, Dot Grid, Osc Ring/Star … are missing. The
            # comment group at the end has been dropped; `trail` does its own search anyway.
            # The brace initializer without `=` belongs here too
            # (`std::vector<uint32_t> colors{0xFFFFFF};` — that is how the
            # color tables of Dot Grid, Osc Ring/Star, Rotating Stars,
            # Simple Scope are written).
            fm = re.match(r"^[\w:<>,\s\*&]+?\b(\w+)\s*(?:\[[^\]]*\])?"
                          r"\s*(?:\{[^;]*\})?\s*(?:=.*)?;", s)
            if not fm:
                if s:
                    pending = []
                continue
            field = fm.group(1)
            trail = re.search(r"///<\s*(.*)$", line)
            doc = trail.group(1).strip() if trail else " ".join(pending).strip()
            entry: dict = {}
            if doc:
                entry["doc"] = doc
            # Writable variables of the strand D comment: "…: `a`, `b` + `w`/`h`"
            # English since S84 ("Parameter script (Strang D): …", decision 1a);
            # "Skript" is still recognized in case an old comment was left behind.
            # Only the PATTERN form "script (…):" / "Script variables:" counts —
            # otherwise a casual "the script's alpha" listed flags as
            # script variables (dynamicMovement.blend, S84).
            vars_ = re.findall(r"`(\w+)`", doc)
            if vars_ and SCRIPT_PATTERN.search(doc):
                entry["skriptvars"] = [v for v in vars_ if v not in ("b", "w", "h")]
            if entry:
                out[(struct, field)] = entry
            # A `///` block above SEVERAL fields applies to all of them: the
            # strand D comment is written once above `initCode` and covers
            # `frameCode`/`beatCode` as well. If `pending` were cleared here,
            # two thirds of the 141 script fields would find no description.
            if not (doc and field.endswith("Code") and pending):
                pending = []
    return out


def harvest_script_vars() -> dict[str, dict]:
    """Struct -> {"vars": [...], "tot": [...]} from the `runParamScript` calls.

    The writable variables are NOT named like the fields: `fadeLen` is
    `fadelen` in the script, `faderR` is `faderr` — AVS lower case. The
    Doxygen comment names now one, now the other spelling; the
    only binding source is the ParamVar list in the call itself.

    "tot" are the variables whose frame copy is NEVER read after the call
    — the script may write to them, it just no longer changes anything.
    """
    src = VISUALIZER.read_text(encoding="utf-8")
    out: dict[str, dict] = {}
    for m in re.finditer(r"\bvoid\s+MultiEffectVisualizer::\w+\s*\(([^)]*)\)\s*\{", src, re.S):
        sig = m.group(1)
        sm = re.search(r"const\s+(\w+Params)\s*&", sig)
        if not sm:
            continue
        i, depth = m.end(), 1
        while depth and i < len(src):
            if src[i] == "{":
                depth += 1
            elif src[i] == "}":
                depth -= 1
            i += 1
        body = src[m.end():i - 1]  # <- isolate first, then search

        call = re.search(r"runParamScript\s*\(", body)
        if not call:
            continue
        j, depth = call.end() - 1, 0
        while j < len(body):
            if body[j] == "(":
                depth += 1
            elif body[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        args, rest = body[call.end():j], body[j:]
        pairs = re.findall(r'\{\s*"(\w+)"\s*,\s*&(\w+)\s*\}', args)
        if not pairs:
            continue
        out[sm.group(1)] = {
            "vars": [n for n, _ in pairs],
            "tot": [n for n, v in pairs if not re.search(r"\b" + re.escape(v) + r"\b", rest)],
        }

    # Second mechanism: nodes with their own ScriptSlotHost (Fractal 2D/3D,
    # Flame, Domain Warp …) do not call `runParamScript` but set their
    # quantities directly — `e.setNumber("cx", cx)` … `e.number("cx")`. The same
    # semantics, different notation; without it 104 script fields would have no
    # probe that can be generated (S54).
    for m in re.finditer(r"\bvoid\s+MultiEffectVisualizer::\w+\s*\(([^)]*)\)\s*\{", src, re.S):
        sm = re.search(r"const\s+(\w+Params)\s*&", m.group(1))
        if not sm or sm.group(1) in out:
            continue
        i, depth = m.end(), 1
        while depth and i < len(src):
            if src[i] == "{":
                depth += 1
            elif src[i] == "}":
                depth -= 1
            i += 1
        body = src[m.end():i - 1]
        is_set = re.findall(r'\.setNumber\s*\(\s*"(\w+)"', body)
        # `w`/`h` and the audio set are INPUTS from the host, not targets.
        # `b` is AMBIGUOUS: in the AVS hosts the beat flag (input), but in the
        # Attractor the De Jong/Clifford PARAMETER — the renderer reads
        # it back after the slot run. The blanket exception swallowed exactly
        # this `b` (S62 finding via the chain lint: the
        # example template morphed `b` by audio, the contract did not know it).
        # `b` is an input only if the host itself assigns the beat flag to
        # it.
        inputs = {"w", "h", "bass", "mid", "treb", "vol", "beat", "time"}
        if re.search(r'setNumber\s*\(\s*"b"\s*,\s*m_frameBeat', body):
            inputs.add("b")
        # The truth is what the effect READS OUT after the slot run (same
        # rule as mechanism 3). Looking only at the seeds swallows
        # read-only targets: Texer II reads out `x`/`y` per point without ever
        # setting them — so the contract did not know them (S62 finding of the
        # chain lint, false alarm on alien alloy).
        loaded = set(re.findall(r'\.number\s*\(\s*"(\w+)"', body))
        loaded |= set(re.findall(r'->number\s*\(\s*"(\w+)"', body))
        vars_ = [v for v in dict.fromkeys(is_set + sorted(loaded - set(is_set)))
                 if v not in inputs]
        if not vars_:
            continue
        out[sm.group(1)] = {
            "vars": vars_,
            "tot": [v for v in vars_ if v not in loaded],
        }

    # Third mechanism (S55): EFFECT scripts. Superscope, Color Modifier,
    # Dynamic Movement & co. do not compute their fields but the effect
    # itself — per point, per grid point, per table entry. They SET the
    # inputs (i, v, n …) in the script and then READ the result out.
    # That is why the two mechanisms above do not apply: they start from
    # `setNumber`, but here the truth lies in the reading.
    #
    # The rule is the same as in the S54 finding "43 dead frame copies":
    #   A variable has an effect exactly when the effect READS IT OUT
    #   after the slot run.
    # So `number("…")` is the source — in the renderer itself (its own
    # ScriptSlotHost) and, where it hands the work over to a module, in that
    # module's source. Without this the slots of the largest nodes would have no probe
    # and would have to be maintained by hand in HANDCRAFTED (39 fields, S55).
    module_vars: dict[str, list[str]] = {}
    for module, file in MODULE_SOURCES.items():
        if file.exists():
            module_vars[module] = sorted(set(
                re.findall(r'number\s*\(\s*"(\w+)"', file.read_text(encoding="utf-8"))))

    for m in re.finditer(r"\bvoid\s+MultiEffectVisualizer::\w+\s*\(([^)]*)\)\s*\{", src, re.S):
        sm = re.search(r"const\s+(\w+Params)\s*&", m.group(1))
        if not sm or sm.group(1) in out:
            continue
        i, depth = m.end(), 1
        while depth and i < len(src):
            if src[i] == "{":
                depth += 1
            elif src[i] == "}":
                depth -= 1
            i += 1
        body = src[m.end():i - 1]  # <- isolate first, then search

        loaded = set(re.findall(r'->number\s*\(\s*"(\w+)"', body))
        loaded |= set(re.findall(r'\.number\s*\(\s*"(\w+)"', body))
        for module, vars_ in module_vars.items():
            if re.search(r"\b" + re.escape(module) + r"\b", body):
                loaded |= set(vars_)
        # The audio set and the image dimensions come FROM the host, a script cannot
        # set them meaningfully.
        loaded -= {"b", "w", "h", "bass", "mid", "treb", "vol", "beat", "time",
                    "sw", "sh", "i", "v"}
        if not loaded:
            continue
        # No "tot": this set IS that of the variables read.
        out[sm.group(1)] = {"vars": sorted(loaded), "tot": []}
    return out


def harvest_aliases() -> dict[tuple[str, str], str]:
    """(Struct, JSON name) -> struct field name, from the WriteVisitor.

    The JSON name is NOT always the field name: `o["ftype"] = p.type` (the
    node type already occupies `type`), `o["overrideBlend"] = p.enabled`. Without
    this table the harvest reports such fields as not operable although they
    have a panel line — five phantom findings in the first version.
    """
    src = SERIALIZER.read_text(encoding="utf-8")
    out: dict[tuple[str, str], str] = {}
    for m in re.finditer(r"\boperator\(\)\s*\(\s*const\s+(\w+Params)\s*&\s*(\w+)\s*\)", src):
        struct, var = m.group(1), m.group(2)
        brace = src.find("{", m.end())
        if brace < 0:
            continue
        i, depth = brace + 1, 1
        while depth and i < len(src):
            if src[i] == "{":
                depth += 1
            elif src[i] == "}":
                depth -= 1
            i += 1
        body = src[brace + 1:i - 1]  # <- isolate first, then search
        for am in re.finditer(r'o\s*\[\s*"(\w+)"\s*\]\s*=\s*' + re.escape(var) + r"\.(\w+)", body):
            if am.group(1) != am.group(2):
                out[(struct, am.group(1))] = am.group(2)
    return out


def struct_by_typekey() -> dict[str, str]:
    """typkey -> struct name, harvested from the `effectTypeKey` table.

    Not guessed from the display name: "AVI" is called `AviParams`, "Camera 3D"
    is called `Camera3DParams`, "Global Variables" is called `JherikoGlobalParams` —
    15 of the 85 types break any naming rule. The visitor table in the
    ChainSerializer is the only place that connects both reliably.
    """
    src = SERIALIZER.read_text(encoding="utf-8")
    m = re.search(r"QString\s+effectTypeKey\s*\([^)]*\)\s*\{", src)
    if not m:
        return {}
    i, depth = m.end(), 1
    while depth and i < len(src):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
        i += 1
    body = src[m.end():i - 1]  # <- isolate first, then search
    return {key: struct for struct, key in
            re.findall(r"operator\(\)\s*\(\s*const\s+(\w+Params)\s*&[^)]*\)\s*const\s*"
                       r"\{\s*return\s+\"([^\"]+)\"", body)}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--quiet", action="store_true", help="only print the summary")
    args = ap.parse_args()

    if not INVENTORY.exists():
        print("ERROR: inventory.json is missing — run LumiViz.UnitTests with "
              "LUMIVIZ_UPDATE_FIELD_INVENTORY=1 first")
        return 2

    inv = json.loads(INVENTORY.read_text(encoding="utf-8"))
    panel = harvest_panel()
    header = harvest_header()
    structs = struct_by_typekey()
    aliases = harvest_aliases()
    script = harvest_script_vars()

    without_panel: list[str] = []
    without_doc: list[str] = []
    without_struct: list[str] = []
    types_out = []

    for t in inv["typen"]:
        struct = structs.get(t["typkey"], "")
        if not struct:
            without_struct.append(t["typkey"])
        field_list = []
        for f in t["felder"]:
            # JSON name first, then the struct field name behind the alias.
            key = (struct, f["name"])
            alias = aliases.get(key)
            keys = [key] + ([(struct, alias)] if alias else [])
            e = dict(f)
            if alias:
                e["feld"] = alias
            for k in keys:
                e.update(panel.get(k, {}))
                e.update(header.get(k, {}))
            # Script slots get the REAL variable names (lower case
            # in AVS style) — the Doxygen name carries them only approximately.
            # S55: the point/curve slots too. They are the same case — they just
            # run per point instead of per frame, and their variables are found by the
            # third harvest mechanism (what the effect reads out).
            # "code" is the ONE script field of Movement (AVS heritage: the
            # expression is simply called `code` there) — it was missing from this list,
            # and movement.code had an empty contract (S62 finding of the
            # chain lint: a linted `y` was wrongly considered mute).
            if (f["name"] in ("initCode", "frameCode", "beatCode", "pointCode",
                              "levelCode", "pixelCode", "code")
                    and struct in script):
                e["skriptvars"] = script[struct]["vars"]
                if script[struct]["tot"]:
                    e["skriptvars_wirkungslos"] = script[struct]["tot"]
            filled = f"{t['typkey']}.{f['name']}"
            if "panel" not in e and filled not in EXPLAINED_WITHOUT_PANEL:
                without_panel.append(filled)
            if "doc" not in e:
                without_doc.append(f"{t['typkey']}.{f['name']}")
            field_list.append(e)
        types_out.append({"typkey": t["typkey"], "name": t["name"],
                          "struct": struct, "felder": field_list})

    doc = {"schema": 1,
           "quelle": {"inventar": "inventory.json (C++-Gate)",
                      "bereiche": "MultiEffectPanel.cpp (Setter-Zuordnung)",
                      "beschreibung": "EffectChain.hpp (Doxygen)"},
           "summe": {"typen": len(types_out),
                     "felder": sum(len(t["felder"]) for t in types_out),
                     "ohne_panel": len(without_panel),
                     "ohne_doc": len(without_doc)},
           "typen": types_out}
    OUT.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    n_cpp = write_fielddocs(types_out)
    n_bind_types, n_bind_fields, bind_errors = write_fieldbindings(types_out)
    fields_per_struct = {t["struct"]: {f["name"] for f in t["felder"]}
                        for t in types_out if t["struct"]}
    wrong_keys = check_panel_keys(fields_per_struct)
    literals = check_default_literals()

    print(f"Inventory enriched: {doc['summe']['typen']} types, "
          f"{doc['summe']['felder']} fields -> {OUT.name}")
    print(f"  Tooltip table: {n_cpp} entries -> {FIELDDOCS_CPP.name}")
    print(f"  Field table (block F): {n_bind_fields} fields in {n_bind_types} types "
          f"-> {FIELDBINDINGS_CPP.name}")
    for x in bind_errors:
        print(f"    ERROR: {x}")
    print(f"  without panel row (not operable):   {len(without_panel)}")
    print(f"  without description (§10 gap):      {len(without_doc)}")
    print(f"  panel keys without field:           {len(wrong_keys)}")
    print(f"  default literals in the reader:     {len(literals)}")
    for x in literals:
        print(f"    SECOND SOURCE: {x}")
    for x in wrong_keys:
        print(f"    WRONG: {x}")
    if without_struct:
        print(f"  type without struct assignment ({len(without_struct)}): "
              f"{', '.join(without_struct[:8])}")
    if not args.quiet:
        if without_panel:
            print("\n-- without panel row --")
            for x in without_panel:
                print("   ", x)
        if without_doc:
            print("\n-- without description --")
            for x in without_doc:
                print("   ", x)
    return 1 if bind_errors else 0


if __name__ == "__main__":
    sys.exit(main())
