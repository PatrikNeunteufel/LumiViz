# -*- coding: utf-8 -*-
"""Building blocks for .lvfx chains from Python — and the background contract (§9).

Why .lvfx at all and not .avs as with the module probes: the fields that
strand E is about are largely NEW (S53) and have no AVS
counterpart. An .avs container cannot carry them. `AvsStandalone` loads
both formats (main.cpp:246), so the measuring tool stays the same.

------------------------------------------------------------------ background
Transformations (Movement, Blur, Bump, Mirror, Water …) cannot be judged on
black: without an image it is impossible to tell whether the effect works
or nothing was there. For this §9 demands a "clearly defined static image".

This image is NOT newly invented: it is the replica of the reference image from
`../avs/make_module_probes.py` (S50) — four color fields plus diagonal on
`0x101010`. The color fields separate channel and mirroring errors, the diagonal
shows warps. Proven, and a finding can be compared between both probe
families.

Static is meant literally here: no `t`, no `rim`, no audio, no beat.
Two runs of the same preset must deliver the same pixel by pixel, otherwise
the verdict measures noise instead of effect.
"""
from __future__ import annotations

import json
from pathlib import Path

FORMAT_VERSION = 1
GENERATOR = "LumiViz MultiEffect"

# Base color of the background — dark, but not black: `drawn()` in
# run_module_probes.py takes the most frequent color value as the background, a
# real black would swallow every dark effect.
BACKGROUND_COLOR = 0x101010


def node(type_: str, name: str = "", **params) -> dict:
    """One node. `enabled` is always true — disabled nodes measure nothing."""
    n = {"type": type_, "enabled": True, "name": name or type_}
    n.update(params)
    return n


def chain(*children, **listparams) -> dict:
    """A whole chain document with a root list."""
    root = node("list", "Root", children=list(children), clearEveryFrame=False)
    root.update(listparams)
    return {"header": {"formatVersion": FORMAT_VERSION, "generator": GENERATOR},
            "root": root}


def write(path: Path, doc: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n",
                    encoding="utf-8")


def _beam(y: float, r: int, g: int, b: int) -> dict:
    """A horizontal color field — thick line, fixed color, no time dependence."""
    return node("superScope", f"Feld {r}{g}{b}",
                initCode="n=2",
                pointCode=f"x=-0.9+i*0.6; y={y}; red={r}; green={g}; blue={b};",
                pointCount=2, renderMode=1, lineWidth=18, colors=[0xFFFFFF],
                spectrumSource=False, colorCycleFrames=0)


def background(clear_only_first: bool = False) -> list[dict]:
    """The nodes of the static background, in drawing order.

    `clear_only_first` clears only in the FIRST frame. This is needed by whatever draws
    only a fraction of the image per frame and relies on it
    staying there — otherwise the probe measures only the last frame
    (see BACKGROUND_PER_TYPE in make_field_probes.py).
    """
    return [
        node("clear", "Grund", color=BACKGROUND_COLOR, onlyFirst=clear_only_first,
             blend=0),
        _beam(-0.6, 1, 0, 0),
        _beam(-0.2, 0, 1, 0),
        _beam(0.2, 0, 0, 1),
        _beam(0.6, 1, 1, 1),
        node("superScope", "Diagonale",
             initCode="n=40",
             pointCode="x=i*1.8-0.9; y=i*1.6-0.8; red=1; green=1; blue=0;",
             pointCount=40, renderMode=1, lineWidth=2, colors=[0xFFFFFF],
             spectrumSource=False, colorCycleFrames=0),
    ]
