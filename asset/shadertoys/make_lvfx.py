#!/usr/bin/env python3
"""Generates .lvfx templates from the portable Shadertoy .glsl files (S65).

The SSOT are the .glsl files in this folder (pure Shadertoy code,
standard uniforms). This script wraps them into one-node chains under
asset/effectchain/shadertoys/ — there double-click them in the Import Browser or
measure them with AvsStandalone --auto. Do NOT edit generated .lvfx by hand.

Conventions:
  NN_name.glsl                       single pass, iChannel0 = audio
  NN_name.image.glsl + .bufferA.glsl multipass: buffer A reads itself on
                                     iChannel0 + audio on iChannel1; image
                                     reads buffer A on iChannel0

Usage (repo root or here): python asset/shadertoys/make_lvfx.py
"""

from __future__ import annotations

import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "effectchain" / "shadertoys"

# Channel encoding of the Shadertoy node (EffectChain.hpp): -1 nothing,
# 0..3 = buffer A..D, 4 = audio.
AUDIO = 4
NONE = -1


def chain_doc(name: str, description: str, image_code: str,
              image_input: list[int], buffers: list[dict]) -> dict:
    node: dict = {
        "type": "shadertoy",
        "name": name,
        "description": description,
        "imageInput": image_input,
        "blend": 0,
        "code": image_code,
    }
    if buffers:
        node["buffers"] = buffers
    return {
        "header": {"formatVersion": 1, "generator": "LumiViz make_lvfx (S65)"},
        "root": {"type": "list", "clearEveryFrame": False, "children": [node]},
    }


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    singles = sorted(p for p in HERE.glob("*.glsl")
                     if ".image." not in p.name and ".bufferA." not in p.name)
    images = sorted(HERE.glob("*.image.glsl"))
    count = 0

    for src in singles:
        stem = src.stem
        doc = chain_doc(
            stem,
            "Generiert aus asset/shadertoys/%s (SSOT dort; Shadertoy-portabel)."
            % src.name,
            src.read_text(encoding="utf-8"),
            [AUDIO, NONE, NONE, NONE], [])
        (OUT / (stem + ".lvfx")).write_text(
            json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
        count += 1

    for img in images:
        stem = img.name.replace(".image.glsl", "")
        buf = HERE / (stem + ".bufferA.glsl")
        if not buf.exists():
            print(f"WARNING: {img.name} without {stem}.bufferA.glsl — skipped")
            continue
        doc = chain_doc(
            stem,
            "Generiert aus asset/shadertoys/%s.{image,bufferA}.glsl (Multipass)."
            % stem,
            img.read_text(encoding="utf-8"),
            [0, NONE, NONE, NONE],
            [{"code": buf.read_text(encoding="utf-8"),
              "input": [0, AUDIO, NONE, NONE]}])
        (OUT / (stem + ".lvfx")).write_text(
            json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
        count += 1

    print(f"[make_lvfx] {count} templates -> {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
